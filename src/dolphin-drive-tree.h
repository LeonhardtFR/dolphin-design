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
        // A folded linear path keeps its model indexes and file watchers.
        // Only intervening ancestors have a zero-height row in that state.
        setUniformRowHeights(false);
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
            revealed.remove(item);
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
            if (folded.contains(item)) {
                reveal(item);
                return;
            }
            const auto &node = it.value();
            const auto drive = rootDrive(item);
            if (!drive || !dolphinDriveCurrent(*drive))
                return;
            const auto global = viewport()->mapToGlobal(point);
            if (node.drive) {
                dolphinDriveMenu(this, global, *node.drive, navigate, openTab);
            } else if (openTab) {
                auto *menu = new QMenu(this);
                menu->setAttribute(Qt::WA_DeleteOnClose);
                const QPersistentModelIndex row(indexFromItem(item));
                menu->addAction(label("Open in new tab"), this, [this, url = node.url, row, drive] {
                    if (row.isValid() && dolphinDriveCurrent(*drive))
                        openTab(url);
                });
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
        mountWatch.setInterval(3000);
        connect(&mountWatch, &QTimer::timeout, this, [this] {
            if (isVisible() && mounts != readDolphinMounts())
                rebuild();
        });
        if (places) {
            const auto schedule = [this] { if (isVisible() && !refresh.isActive()) refresh.start(); };
            connect(places, &QAbstractItemModel::dataChanged, this, schedule);
            connect(places, &QAbstractItemModel::rowsInserted, this, schedule);
            connect(places, &QAbstractItemModel::rowsRemoved, this, schedule);
            connect(places, &QAbstractItemModel::rowsMoved, this, schedule);
            connect(places, &QAbstractItemModel::modelReset, this, schedule);
            connect(places, &QAbstractItemModel::layoutChanged, this, schedule);
            connect(places, &QObject::destroyed, this, schedule);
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
        mountWatch.start();
        rebuild();
    }

    void hideEvent(QHideEvent *event) override
    {
        mountWatch.stop();
        refresh.stop();
        QTreeWidget::hideEvent(event);
    }

    void changeEvent(QEvent *event) override
    {
        QTreeWidget::changeEvent(event);
        if (event->type() != QEvent::FontChange)
            return;
        const QSize hint(0, rowHeight());
        for (auto it = nodes.cbegin(); it != nodes.cend(); ++it) {
            if (!skipped.contains(it.key()))
                it.key()->setSizeHint(0, hint);
        }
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
            const auto point = event->position().toPoint();
            auto *item = itemAt(point);
            if (folded.contains(item)) {
                branchPressed = true;
                reveal(item);
            } else {
                branchPressed = toggleBranch(point);
            }
            if (branchPressed) {
                event->accept();
                return;
            }
        }
        QTreeWidget::mousePressEvent(event);
    }

    QModelIndex moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers) override
    {
        const auto candidate = QTreeWidget::moveCursor(action, modifiers);
        auto *item = itemFromIndex(candidate);
        if (!skipped.contains(item))
            return candidate;
        const bool backwards = action == MoveUp || action == MovePageUp || action == MovePrevious;
        while (item && skipped.contains(item))
            item = backwards ? itemAbove(item) : itemBelow(item);
        return item ? indexFromItem(item) : currentIndex();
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
            if (folded.contains(item)) {
                if (expand)
                    reveal(item);
                else
                    setCurrentItem(item->parent(), 0, QItemSelectionModel::NoUpdate);
            } else if (expand && item->isExpanded() && item->childCount() && nodes.contains(item->child(0)))
                setCurrentItem(item->child(0), 0, QItemSelectionModel::NoUpdate);
            else if (!expand && !item->isExpanded() && item->parent()) {
                auto *parent = item->parent();
                setCurrentItem(skipped.value(parent, parent), 0, QItemSelectionModel::NoUpdate);
            } else if (canExpand(item))
                item->setExpanded(expand);
            event->accept();
            return;
        }
        QTreeWidget::keyPressEvent(event);
    }

    void drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        auto *item = itemFromIndex(index);
        if (!item || skipped.contains(item))
            return;
        const int parentCount = folded.value(item);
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
        if (current || hovered || focused || parentCount) {
            QColor fill = Qt::transparent;
            if (parentCount) {
                fill = dolphinMixColor(base, palette().link().color(), hovered ? .18 : .08);
            } else if (current) {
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
            if (item->isExpanded() && !parentCount)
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
        if (parentCount) {
            painter->setPen(palette().link().color());
            painter->drawText(iconRect, Qt::AlignCenter, QStringLiteral("…"));
        } else {
            item->icon(0).paint(painter, iconRect);
        }
        const int textStart = left + (item->icon(0).isNull() ? 0 : labelOffset);
        const int trailing = canExpand(item) ? disclosureWidth : 6;
        if (row.width() > textStart + trailing) {
            const auto textRect = visual(row.adjusted(textStart, 0, -trailing, 0));
            painter->setFont(font());
            painter->setPen(node == nodes.cend() ? palette().placeholderText().color() : palette().text().color());
            if (parentCount)
                painter->setPen(palette().link().color());
            const auto text = parentCount ? label("%1 parents").arg(parentCount) : item->text(0);
            const auto name = fontMetrics().elidedText(text, Qt::ElideRight, textRect.width());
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
        // The parent summary is a disclosure, not another folder level.
        const int nameWidth = qMax(72, 4 * fontMetrics().height());
        const int budget = qMax(0, viewport()->width() - rootInset - labelOffset - disclosureWidth - nameWidth);
        const int step = qBound(5, budget / 4, 10);
        int inset = 0;
        for (auto *parent = item->parent(); parent && inset < budget; parent = parent->parent()) {
            if (!folded.contains(parent) && !skipped.contains(parent))
                inset += step;
        }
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
    QTimer mountWatch;
    DolphinMounts mounts;
    QFileSystemWatcher watcher;
    QTimer refreshFiles;
    QSet<QString> changedDirectories;
    QUrl location;
    QList<DolphinDrive> shown;
    QHash<QTreeWidgetItem *, Node> nodes;
    QPersistentModelIndex hoverIndex;
    bool branchPressed = false;
    QSet<QString> expanded;
    QHash<QTreeWidgetItem *, int> folded;
    QHash<QTreeWidgetItem *, QTreeWidgetItem *> skipped;
    QSet<QTreeWidgetItem *> revealed;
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

    std::optional<DolphinDrive> rootDrive(QTreeWidgetItem *item) const
    {
        while (item && item->parent())
            item = item->parent();
        return nodes.value(item).drive;
    }

    void activate(QTreeWidgetItem *item, const DolphinDriveAction &open)
    {
        if (folded.contains(item)) {
            reveal(item);
            return;
        }
        const auto it = nodes.constFind(item);
        if (it == nodes.cend())
            return;
        if (it->drive) {
            openDolphinDrive(*it->drive, this, [this, source = location, open](const QUrl &url) {
                if (isVisible() && source == location)
                    open(url);
            });
        } else if (const auto drive = rootDrive(item); drive && dolphinDriveCurrent(*drive)) {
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
            revealed.remove(child);
            skipped.remove(child);
            folded.remove(child);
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
        mounts = readDolphinMounts();
        const auto available = dolphinDriveEntries(places, mounts);
        if (!contentsDirty && shown == available)
            return;
        rebuilding = true;
        contentsDirty = false;
        changedDirectories.clear();
        cancelLists();
        const auto watched = watcher.directories();
        if (!watched.isEmpty())
            watcher.removePaths(watched);
        nodes.clear();
        skipped.clear();
        folded.clear();
        revealed.clear();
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
                item->setDisabled(drive.busy);
                if (!drive.busy && !drive.needsMount && expanded.contains(id))
                    item->setExpanded(true);
            }
        }
        rebuilding = false;
        updateSelection();
        fit();
    }

    void reveal(QTreeWidgetItem *item)
    {
        revealed.insert(item);
        fit();
        setCurrentItem(item, 0, QItemSelectionModel::NoUpdate);
    }

    int measure(QTreeWidgetItem *item, int &rows, QHash<QTreeWidgetItem *, int> &runs) const
    {
        ++rows;
        if (!item->isExpanded() || !item->childCount())
            return 0;
        int depth = 0;
        for (int i = 0; i < item->childCount(); ++i) {
            auto *child = item->child(i);
            depth = qMax(depth, measure(child, rows, runs) + (nodes.contains(child) ? 1 : 0));
        }
        // Compress only a straight run, never the drive or a branching folder.
        // Keep at least the last four levels and all parallel branches available.
        auto *parent = item->parent();
        if (depth < 5 || !parent || (parent->parent() && parent->childCount() == 1) || revealed.contains(item))
            return depth;
        int length = 0;
        auto *next = item;
        while (length < depth - 3 && next->isExpanded() && next->childCount() == 1 &&
               !next->isSelected() && (!keyboardNavigation() || next != currentItem())) {
            ++length;
            next = next->child(0);
        }
        if (length > 1)
            runs.insert(item, length);
        return depth;
    }

    void fit()
    {
        if (rebuilding)
            return;
        int rows = 0;
        QHash<QTreeWidgetItem *, int> runs;
        for (int i = 0; i < topLevelItemCount(); ++i)
            measure(topLevelItem(i), rows, runs);
        if (folded != runs) {
            for (auto *item : skipped.keys())
                item->setSizeHint(0, QSize(0, rowHeight()));
            skipped.clear();
            for (auto *item : folded.keys()) {
                item->setData(0, Qt::AccessibleTextRole, QVariant());
                const auto path = dolphinDriveLocation(nodes.value(item).url);
                item->setToolTip(0, item->text(0) + QLatin1Char('\n') + path);
            }
            folded = runs;
            for (auto it = folded.cbegin(); it != folded.cend(); ++it) {
                auto *item = it.key();
                QStringList names{item->text(0)};
                for (int i = 1; i < it.value(); ++i) {
                    item = item->child(0);
                    names.append(item->text(0));
                    skipped.insert(item, it.key());
                    item->setSizeHint(0, QSize(0, 0));
                }
                const auto text = label("Show %1 parent folders").arg(it.value()) + QLatin1Char('\n') +
                                  names.join(QStringLiteral(" › "));
                it.key()->setToolTip(0, text);
                it.key()->setData(0, Qt::AccessibleTextRole, text);
            }
            viewport()->update();
        }
        setFixedHeight((rows - skipped.size()) * rowHeight());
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
        if (best) {
            best->setSelected(true);
            // A tab switch or breadcrumb can target a grouped ancestor directly.
            if (folded.contains(best) || skipped.contains(best))
                fit();
        }
    }

    void load(QTreeWidgetItem *item)
    {
        const auto drive = rootDrive(item);
        if (!drive || !dolphinDriveCurrent(*drive))
            return;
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
        if (drive->kind != DolphinDrive::Network && node.url.isLocalFile() && !watcher.directories().contains(node.url.toLocalFile()))
            watcher.addPath(node.url.toLocalFile());
        if (item->childCount() > 0)
            delete item->takeChild(0);
        auto *placeholder = new QTreeWidgetItem(item, {label("Loading…")});
        placeholder->setFlags(Qt::NoItemFlags);
        placeholder->setSizeHint(0, QSize(0, rowHeight()));
        auto *job = KIO::listDir(node.url, KIO::HideProgressInfo, KIO::ListJob::ListFlags{});
        lists.insert(item, job);
        if (drive->kind == DolphinDrive::Network || drive->kind == DolphinDrive::Removable) {
            QTimer::singleShot(15000, job, [job] { job->kill(KJob::EmitResult); });
        }
        auto folders = std::make_shared<QSet<QString>>();
        connect(job, &KIO::ListJob::entries, this, [folders](KIO::Job *, const KIO::UDSEntryList &entries) {
            for (const auto &entry : entries) {
                const auto name = entry.stringValue(KIO::UDSEntry::UDS_NAME);
                if (entry.isDir() && !name.isEmpty() && name != QLatin1String(".") && name != QLatin1String("..") &&
                    !name.contains(QLatin1Char('/')))
                    folders->insert(name);
            }
        });
        connect(job, &KJob::result, this, [this, item, placeholder, job, folders, drive] {
            if (lists.value(item) != job || !nodes.contains(item))
                return;
            lists.remove(item);
            if (!dolphinDriveCurrent(*drive)) {
                contentsDirty = true;
                refresh.start();
                return;
            }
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
