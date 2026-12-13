class DolphinDriveTree final : public QTreeWidget
{
public:
    DolphinDriveTree(QAbstractItemModel *places, DolphinDriveAction open, DolphinDriveAction newTab, QWidget *parent)
        : QTreeWidget(parent), places(places), navigate(std::move(open)), openTab(std::move(newTab)), refresh(this)
    {
        setObjectName(QStringLiteral("DolphinDriveTree"));
        setAccessibleName(label("Lecteurs de Ce PC"));
        setHeaderHidden(true);
        setFrameShape(QFrame::NoFrame);
        setIndentation(16);
        setUniformRowHeights(false);
        setIconSize(QSize(17, 17));
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setMouseTracking(true);
        setExpandsOnDoubleClick(false);
        setContextMenuPolicy(Qt::CustomContextMenu);
        header()->setSectionResizeMode(QHeaderView::Stretch);

        connect(this, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *item) {
            if (const auto it = nodes.find(item); it != nodes.end()) {
                expanded.insert(it->id);
                load(item);
            }
            updateSelection();
            fit();
        });
        connect(this, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem *item) {
            if (groups.contains(item)) {
                item->setExpanded(true);
                return;
            }
            if (const auto it = nodes.constFind(item); it != nodes.cend()) {
                expanded.remove(it->id);
                updateSelection();
                fit();
            }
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
                menu->addAction(label("Ouvrir dans un nouvel onglet"), this, [this, url = node.url] { openTab(url); });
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
            const auto *meta = places->metaObject();
            if (const auto reloaded = meta->indexOfSignal("reloaded()"); reloaded >= 0)
                QMetaObject::connect(places, meta->method(reloaded), this, schedule);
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

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && toggleBranch(event->position().toPoint())) {
            event->accept();
            return;
        }
        QTreeWidget::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && branchItem(event->position().toPoint())) {
            event->accept();
            return;
        }
        QTreeWidget::mouseReleaseEvent(event);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            activate(currentItem(), navigate);
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_Left && currentItem() && groups.contains(currentItem()->parent()) &&
            !currentItem()->isExpanded()) {
            event->accept();
            return;
        }
        QTreeWidget::keyPressEvent(event);
    }

    void drawRow(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        auto *item = itemFromIndex(index);
        const auto node = nodes.constFind(item);
        if (node == nodes.cend()) {
            QTreeWidget::drawRow(painter, option, index);
            return;
        }
        // A tree can omit the selected state from the row option while the item is selected.
        const bool current = item->isSelected();
        const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
        if (current || hovered) {
            const auto active = location.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash);
            const auto base = palette().alternateBase().color();
            const auto highlight = palette().highlight().color();
            const auto background = current ? dolphinMixColor(base, highlight, node->url == active ? 1. : .72)
                                            : dolphinMixColor(base, palette().text().color(), .07);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setBrush(background);
            painter->setPen(Qt::NoPen);
            painter->drawRoundedRect(option.rect.adjusted(0, 1, -1, -1), 7, 7);
            painter->restore();
        }
        QTreeWidget::drawRow(painter, option, index);
    }

    void drawBranches(QPainter *painter, const QRect &rect, const QModelIndex &index) const override
    {
        auto *item = itemFromIndex(index);
        if (!nodes.contains(item) || !canExpand(item))
            return;
        const auto glyph = QIcon::fromTheme(QString::fromLatin1(item->isExpanded() ? "go-down-symbolic" : "go-next-symbolic"));
        glyph.paint(painter, QRect(rect.right() - 13, rect.center().y() - 6, 12, 12));
    }

private:
    static constexpr int rowHeight = 29;
    static constexpr int headingHeight = 32;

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
    QSet<QTreeWidgetItem *> groups;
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
        const int edge = visualItemRect(item).left();
        return point.x() >= edge - indentation() && point.x() < edge ? item : nullptr;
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
        item->setToolTip(0, name);
        item->setSizeHint(0, QSize(0, rowHeight));
        item->setChildIndicatorPolicy(QTreeWidgetItem::ShowIndicator);
        nodes.insert(item, std::move(node));
        return item;
    }

    QTreeWidgetItem *addGroup(const char *caption)
    {
        auto *item = new QTreeWidgetItem(this, {label(caption)});
        auto font = this->font();
        font.setWeight(QFont::DemiBold);
        item->setFont(0, font);
        item->setSizeHint(0, QSize(0, headingHeight));
        item->setFlags(Qt::ItemIsEnabled);
        item->setForeground(0, palette().placeholderText());
        groups.insert(item);
        return item;
    }

    QIcon driveIcon(const DolphinDrive &drive) const
    {
        auto image = drive.icon.pixmap(iconSize(), devicePixelRatioF());
        if (image.isNull())
            return drive.icon;
        QPainter painter(&image);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(QRectF(QPointF(), image.deviceIndependentSize()), dolphinDriveInk(drive.kind, palette()));
        painter.end();
        return QIcon(image);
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
        groups.clear();
        clear();
        shown = available;
        const auto appendGroup = [this](const char *name, DolphinDrive::Kind kind) {
            QTreeWidgetItem *group = nullptr;
            for (const auto &drive : std::as_const(shown)) {
                if (drive.kind != kind && !(kind == DolphinDrive::Local && drive.kind == DolphinDrive::System))
                    continue;
                if (!group)
                    group = addGroup(name);
                auto id = drive.root.isValid() ? dolphinDriveKey(drive)
                                               : QStringLiteral("unmounted-%1").arg(drive.index.row());
                auto *item = addNode(group, drive.name, driveIcon(drive), {drive.root, std::move(id), drive});
                if (!drive.needsMount && (expanded.contains(nodes.value(item).id) || (mounting.isValid() && drive.index == mounting)))
                    item->setExpanded(true);
            }
            if (group)
                group->setExpanded(true);
        };
        appendGroup("Disques internes", DolphinDrive::Local);
        appendGroup("Lecteurs réseau", DolphinDrive::Network);
        appendGroup("Clés USB", DolphinDrive::Removable);
        if (mounting.isValid()) {
            for (const auto &drive : shown) {
                if (drive.index == mounting && !drive.needsMount) {
                    mounting = QPersistentModelIndex();
                    break;
                }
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
            height += groups.contains(child) ? headingHeight : rowHeight;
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
        auto *placeholder = new QTreeWidgetItem(item, {label("Chargement…")});
        placeholder->setFlags(Qt::NoItemFlags);
        placeholder->setSizeHint(0, QSize(0, rowHeight));
        auto *job = KIO::listDir(node.url, KIO::HideProgressInfo, KIO::ListJob::ListFlag::ExcludeHidden);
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
                placeholder->setText(0, label("Dossier inaccessible"));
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
