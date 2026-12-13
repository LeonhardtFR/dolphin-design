class DolphinSidebar : public QObject
{
public:
    DolphinSidebar(QDockWidget *dock, KFilePlacesView *native,
                   DolphinDriveAction open, DolphinDriveAction newTab, std::function<QStringList()> favorites,
                   std::function<void()> update)
        : QObject(dock), original(native), scroll(new QScrollArea(dock)), contents(new QWidget),
          layout(new QVBoxLayout(contents)), groupTimer(this), autoScroll(this),
          ghost(new QLabel(dock->window())), insertion(new QFrame(scroll->viewport()))
    {
        order = readOrder();
        scroll->setObjectName(QStringLiteral("DolphinSectionScroll"));
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->verticalScrollBar()->setObjectName(QStringLiteral("DolphinSidebarScrollbar"));
        scroll->setWidget(contents);
        layout->setContentsMargins(8, 6, 8, 8);
        layout->setSpacing(0);
        layout->addStretch(1);
        scroll->viewport()->setProperty("dolphinSectionViewport", true);
        scroll->viewport()->installEventFilter(this);
        ghost->setObjectName(QStringLiteral("DolphinSectionGhost"));
        ghost->setAttribute(Qt::WA_TransparentForMouseEvents);
        ghost->hide();
        insertion->setObjectName(QStringLiteral("DolphinSectionInsertion"));
        insertion->setAttribute(Qt::WA_TransparentForMouseEvents);
        insertion->hide();

        groupTimer.setSingleShot(true);
        connect(&groupTimer, &QTimer::timeout, this, [this] { refreshGroups(); });
        autoScroll.setInterval(32);
        connect(&autoScroll, &QTimer::timeout, this, [this] {
            const QPoint point = scroll->viewport()->mapFromGlobal(QCursor::pos());
            const int height = scroll->viewport()->height();
            if (point.y() < 27 || point.y() > height - 27) {
                auto *bar = scroll->verticalScrollBar();
                bar->setValue(bar->value() + (point.y() < 27 ? -9 : 9));
                placeDrag(QCursor::pos());
            }
        });

        // Keep Dolphin's real PlacesPanel as the Emplacements section. The other
        // views share the same native model and relay their actions to that panel.
        auto *navigation = new QWidget(dock);
        navigation->setObjectName(QStringLiteral("DolphinNavigation"));
        auto *navigationLayout = new QVBoxLayout(navigation);
        navigationLayout->setContentsMargins(0, 0, 0, 0);
        navigationLayout->setSpacing(0);
        navigationLayout->addWidget(scroll, 1);
        railTools = new QWidget(navigation);
        auto *buttons = new QVBoxLayout(railTools);
        buttons->setContentsMargins(5, 4, 5, 5);
        buttons->setSpacing(6);
        const auto home = QUrl::fromLocalFile(QDir::homePath());
        const auto documents = QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
        const auto downloads = QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
        const auto addLink = [&](const char *icon, const char *title, const QUrl &url) {
            if (url.isEmpty())
                return static_cast<QToolButton *>(nullptr);
            auto *button = railButton(railTools, icon, title);
            buttons->addWidget(button, 0, Qt::AlignHCenter);
            button->setCheckable(true);
            railLinks.append({url, button});
            connect(button, &QToolButton::clicked, this, [this, open, url, button] {
                open(url);
                button->setChecked(location == url);
            });
            return button;
        };
        auto *computerRail = addLink("computer-symbolic", "Ce PC", dolphinComputerUrl());
        computerRail->setObjectName(QStringLiteral("DolphinComputerRail"));
        auto *star = railButton(railTools, "starred-symbolic", "Favoris");
        auto *menu = new QMenu(star);
        connect(menu, &QMenu::aboutToShow, this, [menu, favorites, open] {
            menu->clear();
            for (const auto &path : favorites()) {
                auto *item = menu->addAction(QIcon::fromTheme(QStringLiteral("folder")), QFileInfo(path).fileName());
                item->setToolTip(path);
                connect(item, &QAction::triggered, menu, [open, path] { open(QUrl::fromLocalFile(path)); });
            }
            if (menu->isEmpty())
                menu->addAction(label("Aucun dossier épinglé"))->setEnabled(false);
        });
        star->setMenu(menu);
        star->setPopupMode(QToolButton::InstantPopup);
        buttons->addWidget(star, 0, Qt::AlignHCenter);
        addLink("user-home-symbolic", "Dossier personnel", home);
        addLink("folder-documents-symbolic", "Documents", documents);
        addLink("folder-pictures-symbolic", "Images",
                QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)));
        addLink("folder-download-symbolic", "Téléchargements", downloads);
        addLink("user-trash-symbolic", "Corbeille", QUrl(QStringLiteral("trash:/")));
        buttons->addStretch(1);
        navigationLayout->addWidget(railTools, 1);
        railTools->hide();
        auto *footer = new QWidget(navigation);
        footer->setObjectName(QStringLiteral("DolphinSidebarFooter"));
        auto *footerLayout = new QHBoxLayout(footer);
        footerLayout->setContentsMargins(7, 3, 7, 4);
        railToggle = railButton(footer, "sidebar-collapse-symbolic", "Réduire la barre latérale");
        railToggle->setObjectName(QStringLiteral("DolphinSidebarToggle"));
        railToggle->setFixedHeight(28);
        railToggle->setIconSize(QSize(16, 16));
        footerLayout->addWidget(railToggle);
        footerLayout->addStretch(1);
        navigationLayout->addWidget(footer);
        updateRailToggle();
        connect(railToggle, &QToolButton::clicked, this, [this, dock, update] {
            if (dock->isHidden())
                dock->show();
            else
                expandedOverride = railVisible;
            update();
        });
        dock->setWidget(navigation);
        addComputer(std::move(open), std::move(newTab));
        const auto names = original->model()->roleNames();
        hiddenRole = names.key("isHidden", -1);
        groupHiddenRole = names.key("isGroupHidden", -1);
        groupRole = names.key("group", -1);
        connect(original->model(), &QAbstractItemModel::rowsInserted, this, [this] { schedule(); });
        connect(original->model(), &QAbstractItemModel::rowsRemoved, this, [this] { schedule(); });
        connect(original->model(), &QAbstractItemModel::rowsMoved, this, [this] { schedule(); });
        connect(original->model(), &QAbstractItemModel::modelReset, this, [this] { schedule(); });
        connect(original->model(), &QAbstractItemModel::layoutChanged, this, [this] { schedule(); });
        connect(original->model(), &QAbstractItemModel::dataChanged, this, [this] { schedule(); });
        connect(original->model(), SIGNAL(reloaded()), &groupTimer, SLOT(start()));
        connect(original, &KFilePlacesView::allPlacesShownChanged, this, [this] { schedule(); });
        connect(original, &QListView::iconSizeChanged, this, [this] { schedule(); });
        schedule();
    }

    bool useRail(bool narrow)
    {
        const bool compact = !expandedOverride.value_or(!narrow);
        if (compact != railVisible) {
            railVisible = compact;
            scroll->setVisible(!compact);
            railTools->setVisible(compact);
            updateRailToggle();
        }
        return railVisible;
    }

    void revealOnInteraction(QWidget *header, QToolButton *button)
    {
        auto *effect = new QGraphicsOpacityEffect(button);
        effect->setOpacity(0);
        button->setGraphicsEffect(effect);
        header->installEventFilter(this);
        headerControls.insert(header, button);
        connect(header, &QObject::destroyed, this, [this, header] { headerControls.remove(header); });
        connect(qApp, &QApplication::focusChanged, button, [header, effect](QWidget *, QWidget *focus) {
            effect->setOpacity(header->underMouse() || (focus && header->isAncestorOf(focus)) ? 1.0 : 0.0);
        });
    }

    QWidget *addFavorites()
    {
        auto *section = createSection(favoritesId(), label("Favoris"));
        section->frame->show();
        arrange();
        return section->frame;
    }

    QHBoxLayout *favoritesHeading() const
    {
        return sections.value(favoritesId())->heading;
    }

    void attachFavoritesRows(QWidget *rows)
    {
        auto *section = sections.value(favoritesId());
        section->sectionRows = rows;
        section->layout->addWidget(rows);
        rows->setVisible(!section->collapsed);
    }

    void syncLocation(const QUrl &url)
    {
        if (location != url) {
            location = url;
            for (const auto &[link, button] : railLinks)
                button->setChecked(location == link);
            if (computerPlace)
                computerPlace->setChecked(location == dolphinComputerUrl());
            if (driveTree)
                driveTree->syncLocation(location);
            for (auto *section : sections) {
                if (section->view && section->view != original)
                    section->view->setUrl(location);
            }
            schedule();
        }
    }

    void reloadDrives()
    {
        if (driveTree)
            driveTree->reload();
    }

    void schedule()
    {
        if (!groupTimer.isActive())
            groupTimer.start();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Enter || event->type() == QEvent::Leave) {
            if (auto *header = qobject_cast<QWidget *>(watched); header) {
                const auto focused = QApplication::focusWidget();
                const bool show = event->type() == QEvent::Enter || (focused && header->isAncestorOf(focused));
                for (auto *control : headerControls.values(header)) {
                    if (auto *effect = qobject_cast<QGraphicsOpacityEffect *>(control->graphicsEffect()))
                        effect->setOpacity(show ? 1.0 : 0.0);
                }
            }
        }
        auto *grip = qobject_cast<QToolButton *>(watched);
        if (activeGrip && (event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonRelease ||
                           event->type() == QEvent::KeyPress)) {
            auto *widget = qobject_cast<QWidget *>(watched);
            if (widget && widget->window() == scroll->window())
                grip = activeGrip;
        }
        const QString id = grip ? grip->property("dolphinSection").toString() : QString();
        if (id.isEmpty()) {
            if ((event->type() == QEvent::Resize || event->type() == QEvent::Show) &&
                watched->property("dolphinSectionViewport").toBool())
                schedule();
            return QObject::eventFilter(watched, event);
        }

        switch (event->type()) {
        case QEvent::MouseButtonPress: {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() != Qt::LeftButton)
                break;
            pressed = id;
            activeGrip = grip;
            qApp->installEventFilter(this);
            startPoint = mouse->globalPosition().toPoint();
            grip->setFocus(Qt::MouseFocusReason);
            grip->grabMouse();
            return true;
        }
        case QEvent::MouseMove: {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (pressed != id || !(mouse->buttons() & Qt::LeftButton))
                break;
            const QPoint global = mouse->globalPosition().toPoint();
            if (!dragging && (global - startPoint).manhattanLength() >= QApplication::startDragDistance()) {
                dragging = true;
                grip->setCursor(Qt::ClosedHandCursor);
                auto *section = sections.value(id);
                auto image = section->frame->grab();
                if (image.deviceIndependentSize().height() > 94) {
                    const QRect crop(0, 0, image.width(), qRound(94 * image.devicePixelRatio()));
                    image = image.copy(crop);
                }
                ghost->setPixmap(image);
                ghost->resize(image.deviceIndependentSize().toSize().boundedTo(QSize(scroll->viewport()->width() - 9, 94)));
                auto *fade = new QGraphicsOpacityEffect(section->frame);
                fade->setOpacity(0.40);
                section->frame->setGraphicsEffect(fade);
                ghost->show();
                autoScroll.start();
            }
            if (dragging)
                placeDrag(global);
            return true;
        }
        case QEvent::MouseButtonRelease: {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (pressed != id || mouse->button() != Qt::LeftButton)
                break;
            if (dragging) {
                placeDrag(mouse->globalPosition().toPoint());
                if (targetValid)
                    move(id, before, after);
            }
            stopDrag(grip);
            return true;
        }
        case QEvent::KeyPress: {
            const auto *key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Escape && pressed == id) {
                stopDrag(grip);
                return true;
            }
            if (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down) {
                moveStep(id, key->key() == Qt::Key_Up ? -1 : 1);
                return true;
            }
            break;
        }
        case QEvent::UngrabMouse:
            if (pressed == id)
                stopDrag(grip);
            break;
        default:
            break;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QMultiHash<QWidget *, QToolButton *> headerControls;
    QWidget *railTools = nullptr;
    QToolButton *railToggle = nullptr;
    QList<QPair<QUrl, QToolButton *>> railLinks;
    std::optional<bool> expandedOverride;
    bool railVisible = false;

    void updateRailToggle()
    {
        const auto title = label(railVisible ? "Développer la barre latérale" : "Réduire la barre latérale");
        railToggle->setIcon(QIcon::fromTheme(QString::fromLatin1(railVisible ?
            "sidebar-expand-symbolic" : "sidebar-collapse-symbolic")));
        railToggle->setAccessibleName(title);
        railToggle->setToolTip(title);
        railToggle->setText(railVisible ? QString() : label("Réduire"));
        railToggle->setToolButtonStyle(railVisible ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
        railToggle->setMinimumWidth(32);
        railToggle->setMaximumWidth(railVisible ? 32 : QWIDGETSIZE_MAX);
    }

    static QToolButton *railButton(QWidget *parent, const char *icon, const char *description)
    {
        auto *button = new QToolButton(parent);
        button->setObjectName(QStringLiteral("DolphinRailButton"));
        button->setIcon(QIcon::fromTheme(QString::fromLatin1(icon), QIcon::fromTheme(QStringLiteral("view-list-symbolic"))));
        button->setIconSize(QSize(18, 18));
        button->setToolTip(label(description));
        button->setAccessibleName(label(description));
        button->setFixedSize(33, 32);
        button->setFocusPolicy(Qt::StrongFocus);
        button->setAutoRaise(true);
        return button;
    }

    struct Section {
        QWidget *frame;
        QVBoxLayout *layout;
        QHBoxLayout *heading;
        QLabel *title;
        QToolButton *toggle;
        KFilePlacesView *view = nullptr;
        QWidget *sectionRows = nullptr;
        bool collapsed = false;
    };

    KFilePlacesView *const original;
    QScrollArea *const scroll;
    QWidget *const contents;
    QVBoxLayout *const layout;
    QMap<QString, Section *> sections;
    QPointer<DolphinDriveTree> driveTree;
    QPointer<QToolButton> computerPlace;
    QTimer groupTimer;
    QTimer autoScroll;
    QLabel *const ghost;
    QFrame *const insertion;
    QStringList order;
    QUrl location;
    int hiddenRole = -1;
    int groupHiddenRole = -1;
    int groupRole = -1;
    QString pressed;
    QPointer<QToolButton> activeGrip;
    QPoint startPoint;
    bool dragging = false;
    bool targetValid = false;
    QString before;
    QString after;

    static QString computerId() { return QStringLiteral("ce-pc"); }
    static QString favoritesId() { return QStringLiteral("favoris"); }
    static QString placesId() { return QStringLiteral("emplacements"); }

    static QString groupId(int group)
    {
        // KFilePlacesModel::GroupType, whose values are stable across KF6.
        switch (group) {
        case 0: return placesId();
        case 1: return QStringLiteral("reseau");
        case 2: return QStringLiteral("recents");
        case 3: return QStringLiteral("recherche");
        case 4: return QStringLiteral("peripheriques");
        case 5: return QStringLiteral("amovibles");
        case 7: return QStringLiteral("etiquettes");
        default: return QStringLiteral("autres");
        }
    }

    static QString settingsPath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/dolphin-sections.ini");
    }

    static QString collapseKey(const QString &id)
    {
        return QStringLiteral("Replie/") + id;
    }

    static QStringList readOrder()
    {
        const QStringList defaults{computerId(), favoritesId(), placesId(), groupId(1), groupId(2), groupId(3),
                                   groupId(4), groupId(5), groupId(7), groupId(6)};
        QSettings settings(settingsPath(), QSettings::IniFormat);
        QStringList ordered;
        for (const auto &id : settings.value(QStringLiteral("ordre")).toStringList()) {
            if (defaults.contains(id) && !ordered.contains(id))
                ordered.append(id);
        }
        if (!ordered.contains(computerId()))
            ordered.prepend(computerId());
        for (const auto &id : defaults) {
            if (!ordered.contains(id))
                ordered.append(id);
        }
        return ordered;
    }

    Section *createSection(const QString &id, const QString &text)
    {
        auto *frame = new QWidget(contents);
        frame->setObjectName(QStringLiteral("DolphinSection"));
        frame->hide();
        auto *body = new QVBoxLayout(frame);
        body->setContentsMargins(0, 0, 0, 12);
        body->setSpacing(0);
        auto *header = new QWidget(frame);
        header->setObjectName(QStringLiteral("DolphinSectionHeader"));
        auto *heading = new QHBoxLayout(header);
        heading->setContentsMargins(9, 0, 3, 0);
        heading->setSpacing(3);
        auto *grip = new QToolButton(header);
        grip->setObjectName(QStringLiteral("DolphinSectionGrip"));
        grip->setProperty("dolphinSection", id);
        grip->setIcon(QIcon::fromTheme(QStringLiteral("drag-handle-symbolic")));
        grip->setIconSize(QSize(14, 14));
        grip->setFixedSize(21, 25);
        grip->setAutoRaise(true);
        grip->setFocusPolicy(Qt::StrongFocus);
        grip->setCursor(Qt::OpenHandCursor);
        grip->setContextMenuPolicy(Qt::CustomContextMenu);
        grip->installEventFilter(this);
        connect(grip, &QWidget::customContextMenuRequested, this, [this, grip, id](const QPoint &point) {
            QMenu menu(grip);
            auto *up = menu.addAction(label("Monter la section"));
            auto *down = menu.addAction(label("Descendre la section"));
            const auto visible = visibleIds();
            up->setEnabled(visible.indexOf(id) > 0);
            down->setEnabled(visible.indexOf(id) < visible.size() - 1);
            const auto *selected = menu.exec(grip->mapToGlobal(point));
            if (selected == up || selected == down)
                moveStep(id, selected == up ? -1 : 1);
        });
        auto *title = new QLabel(text, header);
        title->setObjectName(QStringLiteral("DolphinSectionTitle"));
        title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        title->setToolTip(text);
        heading->addWidget(title, 1);
        heading->addWidget(grip);
        auto *toggle = new QToolButton(header);
        toggle->setObjectName(QStringLiteral("DolphinSectionToggle"));
        toggle->setIconSize(QSize(12, 12));
        toggle->setFixedSize(21, 25);
        toggle->setAutoRaise(true);
        toggle->setFocusPolicy(Qt::StrongFocus);
        toggle->setCheckable(true);
        heading->addWidget(toggle);
        revealOnInteraction(header, grip);
        if (id != computerId())
            revealOnInteraction(header, toggle);
        body->addWidget(header);
        grip->setAccessibleName(label("Déplacer la section %1").arg(text));
        grip->setToolTip(label("Déplacer la section %1").arg(text));
        auto *section = new Section{frame, body, heading, title, toggle};
        QSettings settings(settingsPath(), QSettings::IniFormat);
        section->collapsed = settings.value(collapseKey(id), false).toBool();
        toggle->setChecked(section->collapsed);
        describeToggle(section);
        connect(toggle, &QToolButton::toggled, this, [this, section, id](bool collapsed) {
            section->collapsed = collapsed;
            QSettings prefs(settingsPath(), QSettings::IniFormat);
            prefs.setValue(collapseKey(id), collapsed);
            prefs.sync();
            QWidget *focus = QApplication::focusWidget();
            describeToggle(section);
            updateSectionPresentation(section);
            if (focus == section->toggle)
                section->toggle->setFocus(Qt::OtherFocusReason);
            schedule();
        });
        sections.insert(id, section);
        return section;
    }

    void createGroup(const QString &id, const QString &text, int group)
    {
        auto *section = createSection(id, text);
        auto *view = id == placesId() ? original : new KFilePlacesView(section->frame);
        section->view = view;
        view->setProperty("dolphinSidebarGroup", group);
        if (view != original) {
            view->setObjectName(QStringLiteral("DolphinGroupView"));
            view->setAutoResizeItemsEnabled(false);
            view->setDropOnPlaceEnabled(true);
            view->setModel(original->model());
            view->setShowAll(original->allPlacesShown());
            view->setUrl(location);
            connect(view, &KFilePlacesView::placeActivated, original, &KFilePlacesView::placeActivated);
            connect(view, &KFilePlacesView::tabRequested, original, &KFilePlacesView::tabRequested);
            connect(view, &KFilePlacesView::activeTabRequested, original, &KFilePlacesView::activeTabRequested);
            connect(view, &KFilePlacesView::newWindowRequested, original, &KFilePlacesView::newWindowRequested);
            connect(view, SIGNAL(urlsDropped(QUrl,QDropEvent*,QWidget*)), original, SLOT(slotUrlsDropped(QUrl,QDropEvent*,QWidget*)));
            view->setTeardownFunction([this](const QModelIndex &index) {
                QMetaObject::invokeMethod(original, "slotTearDownRequested", Qt::DirectConnection, Q_ARG(QModelIndex, index));
            });
            connect(view, &KFilePlacesView::contextMenuAboutToShow, this, [this](const QModelIndex &index, QMenu *menu) {
                original->setCurrentIndex(index);
                QMetaObject::invokeMethod(original, "slotContextMenuAboutToShow", Qt::DirectConnection,
                                          Q_ARG(QModelIndex, index), Q_ARG(QMenu *, menu));
                for (auto *action : original->actions()) {
                    if (action->isVisible())
                        menu->addAction(action);
                }
            });
            connect(view, &KFilePlacesView::allPlacesShownChanged, original, &KFilePlacesView::setShowAll);
        }
        connect(view, &KFilePlacesView::urlChanged, this, [this] { schedule(); });
        view->setFrameShape(QFrame::NoFrame);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        view->viewport()->setProperty("dolphinSectionViewport", true);
        view->viewport()->installEventFilter(this);
        section->layout->addWidget(view);
        updateSectionPresentation(section);
    }

    void addComputer(DolphinDriveAction open, DolphinDriveAction newTab)
    {
        auto *section = createSection(computerId(), label("Ce PC"));
        auto *header = section->title->parentWidget();
        auto *heading = section->heading;
        heading->setContentsMargins(2, 0, 3, 0);
        heading->removeWidget(section->toggle);
        heading->insertWidget(0, section->toggle);
        section->title->hide();

        computerPlace = railButton(header, "computer-symbolic", "Ce PC");
        computerPlace->setObjectName(QStringLiteral("DolphinComputerPlace"));
        computerPlace->setText(label("Ce PC"));
        computerPlace->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        computerPlace->setFixedHeight(31);
        computerPlace->setMinimumWidth(0);
        computerPlace->setMaximumWidth(QWIDGETSIZE_MAX);
        computerPlace->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        computerPlace->setCheckable(true);
        heading->insertWidget(1, computerPlace, 1);
        connect(computerPlace, &QToolButton::clicked, this, [this, open] {
            open(dolphinComputerUrl());
            computerPlace->setChecked(location == dolphinComputerUrl());
        });
        driveTree = new DolphinDriveTree(original->model(), std::move(open), std::move(newTab), section->frame);
        section->sectionRows = driveTree;
        section->layout->addWidget(driveTree);
        updateSectionPresentation(section);
        section->frame->show();
        arrange();
    }

    void describeToggle(Section *section)
    {
        section->toggle->setIcon(QIcon::fromTheme(QString::fromLatin1(section->collapsed ?
            "arrow-right-symbolic" : "arrow-down-symbolic")));
        const auto text = label(section->collapsed ? "Déplier %1" : "Replier %1").arg(section->title->text());
        section->toggle->setToolTip(text);
        section->toggle->setAccessibleName(text);
    }

    void updateSectionPresentation(Section *section)
    {
        if (section->sectionRows)
            section->sectionRows->setVisible(!section->collapsed);
        auto *view = section->view;
        if (!view)
            return;
        // When open, use the rectangle already reserved by the native delegate.
        // When folded, keep the same header and remove the list from the layout.
        auto *header = section->title->parentWidget();
        if (section->collapsed) {
            if (header->parentWidget() != section->frame) {
                header->setParent(section->frame);
                section->layout->insertWidget(0, header);
            }
            view->hide();
        } else {
            if (header->parentWidget() != view->viewport()) {
                section->layout->removeWidget(header);
                header->setParent(view->viewport());
            }
            view->show();
        }
        header->show();
    }

    void refreshGroups()
    {
        auto *model = original->model();
        static const auto groupFor = symbol<int (*)(const void *, const QModelIndex &)>(
            "_ZNK16KFilePlacesModel9groupTypeERK11QModelIndex");
        static const auto closest = symbol<QModelIndex (*)(const void *, const QUrl &)>(
            "_ZNK16KFilePlacesModel11closestItemERK4QUrl");
        if (!groupFor || !closest || !model || hiddenRole < 0 || groupHiddenRole < 0 || groupRole < 0)
            return;
        const QModelIndex current = closest(model, location);
        QStringList ids;
        QList<bool> visibleRows;
        const bool showAll = original->allPlacesShown();
        bool rearrange = false;
        for (int row = 0; row < model->rowCount(); ++row) {
            const auto index = model->index(row, 0);
            const auto group = groupFor(model, index);
            const auto id = groupId(group);
            const bool visible = showAll || index == current ||
                (!index.data(hiddenRole).toBool() && !index.data(groupHiddenRole).toBool());
            ids.append(id);
            visibleRows.append(visible);
            if (group != 4 && group != 5 && !sections.contains(id) && (visible || id == placesId())) {
                createGroup(id, index.data(groupRole).toString(), group);
                rearrange = true;
            }
        }
        for (auto it = sections.cbegin(); it != sections.cend(); ++it) {
            auto *section = it.value();
            if (!section->view)
                continue;
            auto *view = section->view;
            const QString &id = it.key();
            if (view != original) {
                if (view->allPlacesShown() != showAll)
                    view->setShowAll(showAll);
                if (view->iconSize() != original->iconSize())
                    view->setIconSize(original->iconSize());
                view->setDragAutoActivationDelay(original->dragAutoActivationDelay());
            }
            QList<int> visible;
            for (int row = 0; row < ids.size(); ++row) {
                if (ids[row] == id && visibleRows[row])
                    visible.append(row);
            }
            const bool displayed = !visible.isEmpty();
            if (section->frame->isHidden() == displayed)
                section->frame->setVisible(displayed);
            for (int row = 0; row < ids.size(); ++row) {
                const bool hidden = ids[row] != id || !visibleRows[row];
                if (view->isRowHidden(row) != hidden)
                    view->setRowHidden(row, hidden);
            }
            if (!displayed || section->collapsed)
                continue;

            int height = 0;
            for (int row : visible)
                height += qMax(0, view->sizeHintForRow(row)) + view->spacing() * 2;
            const int headerHeight = view->fontMetrics().height() + 3 * (4 + view->spacing());
            auto *header = section->title->parentWidget();
            header->setGeometry(0, 0, view->viewport()->width(), headerHeight);
            header->raise();
            if (view->height() != height)
                view->setFixedHeight(height);
            if (view->verticalScrollMode() != QAbstractItemView::ScrollPerPixel)
                view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        }
        if (rearrange)
            arrange();
    }

    void arrange()
    {
        int position = 0;
        for (const auto &id : order) {
            if (auto *section = sections.value(id)) {
                layout->removeWidget(section->frame);
                layout->insertWidget(position++, section->frame);
            }
        }
    }

    QStringList visibleIds() const
    {
        QStringList visible;
        for (const auto &id : order) {
            if (auto *section = sections.value(id); section && !section->frame->isHidden())
                visible.append(id);
        }
        return visible;
    }

    void placeDrag(const QPoint &global)
    {
        auto *viewport = scroll->viewport();
        const QPoint point = viewport->mapFromGlobal(global);
        targetValid = viewport->rect().contains(point);
        insertion->setVisible(targetValid);
        ghost->setVisible(targetValid);
        if (!targetValid)
            return;

        auto candidates = visibleIds();
        candidates.removeAll(pressed);
        before.clear();
        after.clear();
        int lineY = 0;
        for (const auto &id : candidates) {
            auto *frame = sections.value(id)->frame;
            const int top = frame->mapTo(viewport, QPoint()).y();
            if (point.y() < top + frame->height() / 2) {
                before = id;
                lineY = top;
                break;
            }
            after = id;
            lineY = top + frame->height();
        }
        insertion->setGeometry(4, qBound(0, lineY - 1, viewport->height() - 3), qMax(1, viewport->width() - 8), 3);
        auto *screenArea = ghost->parentWidget();
        const auto dockOrigin = viewport->mapTo(screenArea, QPoint());
        const QPoint mouse = screenArea->mapFromGlobal(global);
        ghost->move(qBound(0, qMax(dockOrigin.x() + viewport->width() * 3 / 5, mouse.x() + 16),
                           screenArea->width() - ghost->width()),
                    qBound(dockOrigin.y(), mouse.y() - ghost->height() - 12, screenArea->height() - ghost->height()));
        ghost->raise();
        insertion->raise();
    }

    void stopDrag(QToolButton *grip)
    {
        if (auto *section = sections.value(pressed); section && dragging)
            section->frame->setGraphicsEffect(nullptr);
        pressed.clear();
        activeGrip.clear();
        qApp->removeEventFilter(this);
        dragging = false;
        targetValid = false;
        autoScroll.stop();
        ghost->hide();
        insertion->hide();
        if (QWidget::mouseGrabber() == grip)
            grip->releaseMouse();
        grip->setCursor(Qt::OpenHandCursor);
    }

    void moveStep(const QString &id, int step)
    {
        const auto visible = visibleIds();
        const auto next = visible.indexOf(id) + step;
        if (next < 0 || next >= visible.size())
            return;
        move(id, step < 0 ? visible[next] : QString(), step > 0 ? visible[next] : QString());
    }

    void move(const QString &id, const QString &beforeId, const QString &afterId)
    {
        if (beforeId.isEmpty() && afterId.isEmpty())
            return;
        QSettings settings(settingsPath(), QSettings::IniFormat);
        auto next = readOrder();
        next.removeAll(id);
        const auto position = beforeId.isEmpty() ? next.indexOf(afterId) + 1 : next.indexOf(beforeId);
        next.insert(qBound<qsizetype>(0, position, next.size()), id);
        settings.setValue(QStringLiteral("ordre"), next);
        settings.sync();
        order = next;
        arrange();
    }

public:
    ~DolphinSidebar() override { qDeleteAll(sections); }
};
