class DolphinDriveTree final : public QTreeWidget
{
public:
    DolphinDriveTree(QAbstractItemModel *places, DolphinDriveAction open, DolphinDriveAction newTab, QWidget *parent)
        : QTreeWidget(parent), places(places), navigate(std::move(open)), openTab(std::move(newTab)), refresh(this)
    {
        setObjectName(QStringLiteral("DolphinDriveTree"));
        setAccessibleName(label("Drives on this PC"));
        setHeaderHidden(true);
        setFrameShape(QFrame::NoFrame);
        // Branches are painted below. Native indentation would still shrink
        // visualItemRect() and its hit target to nothing on deeply nested rows.
        setIndentation(0);
        setUniformRowHeights(true);
        // Selection mirrors the open location. Right-click and the disclosure
        // controls may change focus without changing that location.
        setSelectionMode(QAbstractItemView::NoSelection);
        setIconSize(QSize(20, 20));
        // The disclosure target follows the painted chevron, not Qt's default branch gutter.
        setItemsExpandable(false);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setMouseTracking(true);
        setExpandsOnDoubleClick(false);
        setContextMenuPolicy(Qt::CustomContextMenu);
        header()->setSectionResizeMode(QHeaderView::Stretch);

        connect(this, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *item) {
            if (!item || rebuilding || !keyboardNavigation())
                return;
            // The outer sidebar scrolls as a whole; the tree has no scrollbar.
            for (auto *parent = parentWidget(); parent; parent = parent->parentWidget()) {
                if (auto *area = qobject_cast<QScrollArea *>(parent)) {
                    const auto row = visualItemRect(item);
                    const auto point = viewport()->mapTo(area->widget(), row.center());
                    area->ensureVisible(point.x(), point.y(), 0, row.height() / 2 + 2);
                    break;
                }
            }
        });
        connect(this, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *item) {
            if (const auto it = nodes.constFind(item); it != nodes.cend()) {
                expanded.insert(it->id);
                load(item);
            }
            updateSelection();
            fit();
        });
        connect(this, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem *item) {
            if (const auto it = nodes.constFind(item); it != nodes.cend())
                expanded.remove(it->id);
            updateSelection();
            fit();
        });
        connect(this, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item, int) { activate(item, navigate); });
        connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint &point) {
            auto *item = itemAt(point);
            if (!item)
                item = currentItem();
            const auto it = nodes.constFind(item);
            if (it == nodes.cend())
                return;
            const auto &node = it.value();
            const auto global = viewport()->mapToGlobal(point);
            if (node.drive) {
                dolphinDriveMenu(this, global, *node.drive, navigate, openTab);
            } else if (openTab) {
                auto *menu = new QMenu(this);
                menu->setAttribute(Qt::WA_DeleteOnClose);
                menu->addAction(label("Open in new tab"), this, [this, url = node.url] { openTab(url); });
                menu->popup(global);
            }
        });
        refreshFiles.setSingleShot(true);
        refreshFiles.setInterval(125);
        connect(&watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &path) {
            changedDirectories.insert(path);
            refreshFiles.start();
        });
        connect(&refreshFiles, &QTimer::timeout, this, &DolphinDriveTree::refreshChangedDirectories);
        refresh.setSingleShot(true);
        refresh.setInterval(45);
        connect(&refresh, &QTimer::timeout, this, [this] { rebuild(); });
        if (places) {
            const auto schedule = [this] { if (isVisible()) refresh.start(); };
            connect(places, &QAbstractItemModel::dataChanged, this, schedule);
            connect(places, &QAbstractItemModel::rowsInserted, this, schedule);
            connect(places, &QAbstractItemModel::rowsRemoved, this, schedule);
            connect(places, &QAbstractItemModel::rowsMoved, this, schedule);
            connect(places, &QAbstractItemModel::modelReset, this, schedule);
            connect(places, &QAbstractItemModel::layoutChanged, this, schedule);
            if (auto *source = qobject_cast<KFilePlacesModel *>(places))
                connect(source, &KFilePlacesModel::reloaded, this, schedule);
        }
    }

    ~DolphinDriveTree() override
    {
        cancelLists();
    }

    void reload()
    {
        contentsDirty = true;
        if (isVisible())
            rebuild();
    }

    void syncLocation(const QUrl &url)
    {
        location = url;
        updateSelection();
        viewport()->update();
    }

protected:
    void showEvent(QShowEvent *event) override
    {
        QTreeWidget::showEvent(event);
        rebuild();
    }

    void changeEvent(QEvent *event) override
    {
        QTreeWidget::changeEvent(event);
        if (event->type() != QEvent::FontChange)
            return;
        const QSize hint(0, rowHeight());
        for (auto it = nodes.cbegin(); it != nodes.cend(); ++it)
            it.key()->setSizeHint(0, hint);
        fit();
    }

    bool viewportEvent(QEvent *event) override
    {
        if (event->type() == QEvent::MouseMove || event->type() == QEvent::Leave) {
            const QModelIndex next = event->type() == QEvent::Leave ? QModelIndex()
                : indexAt(static_cast<QMouseEvent *>(event)->position().toPoint());
            if (next != hoverIndex) {
                hoverIndex = next;
                viewport()->update();
            }
        }
        return QTreeWidget::viewportEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            branchPressed = toggleBranch(event->position().toPoint());
            if (branchPressed) {
                event->accept();
                return;
            }
        }
        QTreeWidget::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && (std::exchange(branchPressed, false) || branchItem(event->position().toPoint()))) {
            event->accept();
            return;
        }
        QTreeWidget::mouseReleaseEvent(event);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        auto *item = currentItem();
        const int key = event->key();
        if (item && (key == Qt::Key_Menu || (key == Qt::Key_F10 && event->modifiers() == Qt::ShiftModifier))) {
            Q_EMIT customContextMenuRequested(visualItemRect(item).center());
            event->accept();
            return;
        }
        if (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space) {
            activate(item, navigate);
            event->accept();
            return;
        }
        if (item && event->modifiers() == Qt::NoModifier && (key == Qt::Key_Left || key == Qt::Key_Right)) {
            const bool expand = (key == Qt::Key_Right) != isRightToLeft();
            if (expand && item->isExpanded() && item->childCount() && nodes.contains(item->child(0)))
                setCurrentItem(item->child(0), 0, QItemSelectionModel::NoUpdate);
            else if (!expand && !item->isExpanded() && item->parent())
                setCurrentItem(item->parent(), 0, QItemSelectionModel::NoUpdate);
            else if (canExpand(item))
                item->setExpanded(expand);
            event->accept();
            return;
        }
        QTreeWidget::keyPressEvent(event);
    }

    void drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        auto *item = itemFromIndex(index);
        if (!item)
            return;
        const auto node = nodes.constFind(item);
        const bool current = node != nodes.cend() && item->isSelected();
        const bool hovered = node != nodes.cend() && hoverIndex == index;
        const bool focused = item == currentItem() && keyboardNavigation();
        const QRect row(0, option.rect.top(), viewport()->width(), option.rect.height());
        painter->save();
        // Union fills item views with Base. Keep the tree on the sidebar surface.
        const auto base = QApplication::palette().alternateBase().color();
        painter->fillRect(row, base);
        painter->setRenderHint(QPainter::Antialiasing);
        if (current || hovered || focused) {
            QColor fill = Qt::transparent;
            if (current) {
                const auto active = location.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash);
                fill = dolphinMixColor(base, palette().highlight().color(), node->url == active ? 1. : .72);
            } else if (hovered) {
                fill = palette().button().color();
            }
            painter->setBrush(fill);
            painter->setPen(focused ? QPen(palette().link(), 1.) : QPen(Qt::NoPen));
            painter->drawRoundedRect(row.adjusted(1, 1, -1, -1), 7, 7);
        }

        const int center = branchCenter();
        const int y = row.center().y();
        if (canExpand(item)) {
            painter->save();
            painter->translate(center, y);
            if (item->isExpanded())
                painter->rotate(90);
            else if (isRightToLeft())
                painter->rotate(180);
            painter->setPen(QPen(palette().placeholderText(), 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->setBrush(Qt::NoBrush);
            QPainterPath arrow;
            arrow.moveTo(-1.5, -3.5);
            arrow.lineTo(2., 0.);
            arrow.lineTo(-1.5, 3.5);
            painter->drawPath(arrow);
            painter->restore();
        }
        const int left = iconInset(item);
        const auto visual = [this, &row](const QRect &rect) {
            return QStyle::visualRect(layoutDirection(), row, rect);
        };
        const auto iconRect = visual(QRect(left, y - 9, 20, 20));
        item->icon(0).paint(painter, iconRect);
        const int textStart = left + (item->icon(0).isNull() ? 0 : labelOffset);
        const int trailing = canExpand(item) ? disclosureWidth : 6;
        if (row.width() > textStart + trailing) {
            const auto textRect = visual(row.adjusted(textStart, 0, -trailing, 0));
            painter->setFont(font());
            painter->setPen(node == nodes.cend() ? palette().placeholderText().color() : palette().text().color());
            const auto name = fontMetrics().elidedText(item->text(0), Qt::ElideRight, textRect.width());
            painter->drawText(textRect, Qt::AlignLeading | Qt::AlignVCenter | Qt::TextSingleLine, name);
        }
        painter->restore();
    }

private:
    static constexpr int rootInset = 5;
    static constexpr int labelOffset = 25;
    static constexpr int disclosureWidth = 30;

    int rowHeight() const { return qMax(36, fontMetrics().height() + 14); }

    bool keyboardNavigation() const
    {
        return hasFocus() && window()->property("dolphinKeyboardNavigation").toBool();
    }

    // Keep the entire label clickable. The disclosure column stays aligned
    // with the section toggles, independent of the depth of the folder.
    int branchCenter() const
    {
        return isRightToLeft() ? 15 : viewport()->width() - 16;
    }

    int iconInset(const QTreeWidgetItem *item) const
    {
        // Share the remaining space among the first three levels, then cap
        // the inset so folders keep a readable label at any depth.
        const int nameWidth = qMax(72, 4 * fontMetrics().height());
        const int budget = qMax(0, viewport()->width() - rootInset - labelOffset - disclosureWidth - nameWidth);
        const int step = qBound(6, budget / 3, 16);
        int inset = 0;
        for (auto *parent = item->parent(); parent && inset < budget; parent = parent->parent())
            inset += step;
        return rootInset + qMin(inset, budget);
    }

    struct Node {
        QUrl url;
        QString id;
        std::optional<DolphinDrive> drive;
        bool loaded = false;
    };

    const QPointer<QAbstractItemModel> places;
    const DolphinDriveAction navigate;
    const DolphinDriveAction openTab;
    QTimer refresh;
    QFileSystemWatcher watcher;
    QTimer refreshFiles;
    QSet<QString> changedDirectories;
    QUrl location;
    QList<DolphinDrive> shown;
    QHash<QTreeWidgetItem *, Node> nodes;
    QPersistentModelIndex hoverIndex;
    bool branchPressed = false;
    QSet<QString> expanded;
    QHash<QTreeWidgetItem *, QPointer<KIO::ListJob>> lists;
    QPersistentModelIndex mounting;
    bool rebuilding = false;
    bool contentsDirty = false;

    bool canExpand(QTreeWidgetItem *item) const
    {
        return item->childIndicatorPolicy() == QTreeWidgetItem::ShowIndicator || item->childCount() > 0;
    }

    QTreeWidgetItem *branchItem(const QPoint &point) const
    {
        auto *item = itemAt(point);
        if (!item || !nodes.contains(item) || !canExpand(item))
            return nullptr;
        return qAbs(point.x() - branchCenter()) <= 11 ? item : nullptr;
    }

    bool toggleBranch(const QPoint &point)
    {
        auto *item = branchItem(point);
        if (!item)
            return false;
        setCurrentItem(item, 0, QItemSelectionModel::NoUpdate);
        item->setExpanded(!item->isExpanded());
        return true;
    }

    void activate(QTreeWidgetItem *item, const DolphinDriveAction &open)
    {
        const auto it = nodes.constFind(item);
        if (it == nodes.cend())
            return;
        if (it->drive) {
            openDolphinDrive(*it->drive, this, [this, source = location, open](const QUrl &url) {
                if (isVisible() && source == location)
                    open(url);
            });
        } else {
            open(it->url);
        }
    }

    QTreeWidgetItem *addNode(QTreeWidgetItem *parent, const QString &name, const QIcon &icon, Node node)
    {
        auto *item = new QTreeWidgetItem(parent, {name});
        item->setIcon(0, icon);
        const auto path = dolphinDriveLocation(node.url);
        item->setToolTip(0, path.isEmpty() ? name : name + QLatin1Char('\n') + path);
        item->setSizeHint(0, QSize(0, rowHeight()));
        item->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
        nodes.insert(item, std::move(node));
        return item;
    }

    void cancelLists()
    {
        for (const auto &job : std::as_const(lists))
            if (job)
                job->kill();
        lists.clear();
    }

    void discardChildren(QTreeWidgetItem *item)
    {
        if (const auto job = lists.take(item))
            job->kill();
        for (auto *child : item->takeChildren()) {
            discardChildren(child);
            const auto node = nodes.take(child);
            if (node.url.isLocalFile() && watcher.directories().contains(node.url.toLocalFile()))
                watcher.removePath(node.url.toLocalFile());
            delete child;
        }
    }

    void refreshChangedDirectories()
    {
        const auto changed = std::exchange(changedDirectories, {});
        for (auto *item : nodes.keys()) {
            auto found = nodes.find(item);
            if (found == nodes.end() || !found->url.isLocalFile() || !changed.contains(found->url.toLocalFile()))
                continue;
            found->loaded = false;
            discardChildren(item);
            item->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
            if (item->isExpanded())
                load(item);
        }
        fit();
    }

    void rebuild()
    {
        const auto available = dolphinDriveEntries(places);
        if (!contentsDirty && shown.size() == available.size() &&
            std::equal(shown.begin(), shown.end(), available.begin(), [](const DolphinDrive &a, const DolphinDrive &b) {
                return a.index == b.index && a.root == b.root && a.name == b.name && a.kind == b.kind && a.needsMount == b.needsMount;
            }))
            return;
        rebuilding = true;
        contentsDirty = false;
        changedDirectories.clear();
        cancelLists();
        const auto watched = watcher.directories();
        if (!watched.isEmpty())
            watcher.removePaths(watched);
        nodes.clear();
        clear();
        shown = available;
        // Keep the Places order within each kind. Legacy group preferences
        // stay untouched so reverting to a grouped tree remains possible.
        for (auto kind : {DolphinDrive::System, DolphinDrive::Local, DolphinDrive::Network, DolphinDrive::Removable}) {
            for (const auto &drive : std::as_const(shown)) {
                if (drive.kind != kind)
                    continue;
                const auto id = drive.root.isValid() ? dolphinDriveKey(drive)
                                                    : QStringLiteral("unmounted-%1").arg(drive.index.row());
                if (!drive.needsMount && mounting.isValid() && drive.index == mounting) {
                    expanded.insert(id);
                    mounting = QPersistentModelIndex();
                }
                auto *item = addNode(invisibleRootItem(), drive.name, dolphinSidebarDriveIcon(drive), {drive.root, id, drive});
                if (!drive.needsMount && expanded.contains(id))
                    item->setExpanded(true);
            }
        }
        rebuilding = false;
        updateSelection();
        setFixedHeight(visibleHeight(invisibleRootItem()));
    }

    int visibleHeight(const QTreeWidgetItem *parent) const
    {
        int height = 0;
        for (int i = 0; i < parent->childCount(); ++i) {
            auto *child = parent->child(i);
            height += child->sizeHint(0).height();
            if (child->isExpanded())
                height += visibleHeight(child);
        }
        return height;
    }

    void fit()
    {
        if (!rebuilding)
            setFixedHeight(visibleHeight(invisibleRootItem()));
    }

    void updateSelection()
    {
        if (rebuilding)
            return;
        const auto active = location.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash);
        if (active == dolphinComputerUrl()) {
            clearSelection();
            return;
        }
        QTreeWidgetItem *best = nullptr;
        qsizetype bestDepth = -1;
        for (auto it = nodes.cbegin(); it != nodes.cend(); ++it) {
            // The system entry opens Home, which is already selected in Places.
            // It is not the active disk for every directory below Home.
            if (it->drive && it->drive->kind == DolphinDrive::System)
                continue;
            if (!it->url.isValid() || (it->url != active && !it->url.isParentOf(active)))
                continue;
            const auto depth = it->url.path().size();
            if (depth < bestDepth)
                continue;
            auto *parent = it.key()->parent();
            while (parent && parent->isExpanded())
                parent = parent->parent();
            if (parent)
                continue;
            best = it.key();
            bestDepth = depth;
        }
        const auto selection = selectedItems();
        if ((selection.isEmpty() && !best) || (selection.size() == 1 && selection.constFirst() == best))
            return;
        clearSelection();
        if (best)
            best->setSelected(true);
    }

    void load(QTreeWidgetItem *item)
    {
        auto &node = nodes[item];
        if (node.loaded || lists.contains(item))
            return;
        if (node.drive && node.drive->needsMount) {
            mounting = node.drive->index;
            withDolphinDrive(*node.drive, this, [this](const DolphinDrive &) { refresh.start(); });
            return;
        }
        if (!node.url.isValid())
            return;
        if (node.url.isLocalFile() && !watcher.directories().contains(node.url.toLocalFile()))
            watcher.addPath(node.url.toLocalFile());
        if (item->childCount() > 0)
            delete item->takeChild(0);
        auto *placeholder = new QTreeWidgetItem(item, {label("Loading…")});
        placeholder->setFlags(Qt::NoItemFlags);
        placeholder->setSizeHint(0, QSize(0, rowHeight()));
        auto *job = KIO::listDir(node.url, KIO::HideProgressInfo, KIO::ListJob::ListFlags{});
        lists.insert(item, job);
        auto folders = std::make_shared<QSet<QString>>();
        connect(job, &KIO::ListJob::entries, this, [folders](KIO::Job *, const KIO::UDSEntryList &entries) {
            for (const auto &entry : entries) {
                const auto name = entry.stringValue(KIO::UDSEntry::UDS_NAME);
                if (entry.isDir() && !name.isEmpty() && name != QLatin1String(".") && name != QLatin1String("..") &&
                    !name.contains(QLatin1Char('/')))
                    folders->insert(name);
            }
        });
        connect(job, &KJob::result, this, [this, item, placeholder, job, folders] {
            lists.remove(item);
            if (job->error()) {
                placeholder->setText(0, label("Folder unavailable"));
                fit();
                return;
            }
            delete placeholder;
            const auto url = nodes.value(item).url;
            const auto id = nodes.value(item).id;
            nodes[item].loaded = true;
            if (folders->isEmpty()) {
                item->setChildIndicatorPolicy(QTreeWidgetItem::DontShowIndicatorWhenChildless);
                item->setExpanded(false);
            } else {
                QCollator collator;
                collator.setNumericMode(true);
                auto names = folders->values();
                std::ranges::sort(names, [&collator](const QString &a, const QString &b) { return collator(a, b); });
                const auto icon = QIcon::fromTheme(QStringLiteral("folder"));
                for (const auto &name : names) {
                    const auto childId = id + QLatin1Char('/') + name;
                    auto *child = addNode(item, name, icon, {dolphinDriveChild(url, name), childId, {}, false});
                    if (expanded.contains(childId))
                        child->setExpanded(true);
                }
            }
            updateSelection();
            fit();
        });
    }
};
