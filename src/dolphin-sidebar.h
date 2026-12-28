static QString dolphinFavoriteName(const QString &path)
{
    if (path == QDir::homePath())
        return label("Home");
    const auto name = QFileInfo(path).fileName();
    return name.isEmpty() ? path : name;
}

class DolphinFavoriteButton final : public QPushButton
{
public:
    using QPushButton::QPushButton;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QStyleOptionButton option;
        initStyleOption(&option);
        const auto bounds = style()->subElementRect(QStyle::SE_PushButtonContents, &option, this);
        const int room = qMax(0, bounds.width() - (option.icon.isNull() ? 0 : option.iconSize.width() + 6));
        // Elide the literal name before quoting Qt's mnemonic marker.
        const auto name = accessibleName();
        if (fontMetrics().horizontalAdvance(name) > room)
            option.text = fontMetrics().elidedText(name, Qt::ElideMiddle, room).replace("&", "&&");
        QPainter painter(this);
        style()->drawControl(QStyle::CE_PushButton, &option, &painter, this);
    }
};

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
            const auto destination = dolphinLocationIcon(url);
            if (!destination.isNull())
                button->setIcon(destination);
            buttons->addWidget(button, 0, Qt::AlignHCenter);
            button->setCheckable(true);
            railLinks.append({url, button});
            connect(button, &QToolButton::clicked, this, [this, open, url, button] {
                open(url);
                button->setChecked(location == url);
            });
            return button;
        };
        computerRail = addLink("computer-symbolic", "This PC", dolphinComputerUrl());
        computerRail->setObjectName(QStringLiteral("DolphinComputerRail"));
        computerRail->setIcon(dolphinSidebarComputerIcon());
        auto *star = railButton(railTools, "starred-symbolic", "Favorites");
        auto *menu = new QMenu(star);
        connect(menu, &QMenu::aboutToShow, this, [menu, favorites, open] {
            menu->clear();
            for (const auto &path : favorites()) {
                const auto icon = dolphinLocationIcon(QUrl::fromLocalFile(path));
                auto *item = menu->addAction(icon.isNull() ? QIcon::fromTheme(QStringLiteral("folder")) : icon,
                                             dolphinFavoriteName(path).replace("&", "&&"));
                item->setToolTip(path);
                connect(item, &QAction::triggered, menu, [open, path] { open(QUrl::fromLocalFile(path)); });
            }
            if (menu->isEmpty())
                menu->addAction(label("No pinned folders"))->setEnabled(false);
        });
        star->setMenu(menu);
        star->setPopupMode(QToolButton::InstantPopup);
        buttons->addWidget(star, 0, Qt::AlignHCenter);
        addLink("user-home-symbolic", "Home", home);
        addLink("folder-documents-symbolic", "Documents", documents);
        addLink("folder-pictures-symbolic", "Pictures",
                QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)));
        addLink("folder-download-symbolic", "Downloads", downloads);
        addLink("user-trash-symbolic", "Trash", QUrl(QStringLiteral("trash:/")));
        buttons->addStretch(1);
        navigationLayout->addWidget(railTools, 1);
        railTools->hide();
        auto *footer = new QWidget(navigation);
        footer->setObjectName(QStringLiteral("DolphinSidebarFooter"));
        auto *footerLayout = new QHBoxLayout(footer);
        footerLayout->setContentsMargins(7, 3, 7, 4);
        railToggle = railButton(footer, "sidebar-collapse-symbolic", "Collapse sidebar");
        railToggle->setObjectName(QStringLiteral("DolphinSidebarToggle"));
        railToggle->setFixedHeight(28);
        railToggle->setIconSize(QSize(16, 16));
        footerLayout->addWidget(railToggle);
        footerLayout->addStretch(1);
        navigationLayout->addWidget(footer);
        QSettings prefs(settingsPath(), QSettings::IniFormat);
        const auto preference = prefs.value(QStringLiteral("Sidebar/expanded"));
        if (preference.isValid())
            expandedOverride = preference.toBool();
        updateRailToggle();
        connect(railToggle, &QToolButton::clicked, this, [this, dock, update] {
            if (dock->isHidden())
                dock->show();
            else {
                // A manual choice survives resize and restart. Return to automatic
                // sizing when the user selects the mode suggested at this width.
                QSettings prefs(settingsPath(), QSettings::IniFormat);
                if (railVisible != automaticRail.value_or(false)) {
                    expandedOverride.reset();
                    prefs.remove(QStringLiteral("Sidebar/expanded"));
                } else {
                    expandedOverride = railVisible;
                    prefs.setValue(QStringLiteral("Sidebar/expanded"), railVisible);
                }
            }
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

    int preferredWidth() const
    {
        // Leave the full label visible even while the header controls are shown.
        int width = qMax(194, original->fontMetrics().horizontalAdvance(label("Downloads")) + 60);
        for (auto *section : sections) {
            if (section->frame->isHidden() || section->title->isHidden())
                continue;
            const auto *title = section->title;
            const int controls = section->heading->count() - 1;
            const auto caption = title->text().remove(QLatin1Char('&'));
            width = qMax(width, title->fontMetrics().horizontalAdvance(caption) + 52 + controls * 29);
        }
        return qMin(width, 300);
    }

    bool useRail(int width, int preferred)
    {
        const int room = width - preferred;
        if (!automaticRail || room < 410 || room >= 480)
            automaticRail = room < 445;
        const bool compact = !expandedOverride.value_or(!*automaticRail);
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
        auto *section = createSection(favoritesId(), label("Favorites"));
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
        const bool shared = unifiedNavigation();
        if (location != url || unified != shared) {
            unified = shared;
            location = url;
            for (const auto &[link, button] : railLinks)
                button->setChecked(location == link);
            if (computerPlace) {
                // The overview already shows every drive. Allow the tree to be
                // expanded here without changing its state in normal folders.
                auto *section = sections.value(computerId());
                if (!unified && location == dolphinComputerUrl()) {
                    computerCollapsedBefore = section->collapsed;
                    section->toggle->setChecked(true);
                } else if (computerCollapsedBefore.has_value()) {
                    section->toggle->setChecked(*computerCollapsedBefore);
                    computerCollapsedBefore.reset();
                }
                syncComputerHeader();
                updateComputerSeparator();
            }
            if (driveTree)
                driveTree->syncLocation(location);
            for (auto *section : sections) {
                if (section->view && section->view != original)
                    section->view->setUrl(location);
            }
            schedule();
        }
        // Rows can be rebuilt in place (including when the last pin is
        // removed). Count the rows, not their visibility in a folded group.
        // Outside This PC the empty heading still offers "Pin current folder".
        if (auto *favorites = sections.value(favoritesId()); favorites && favorites->sectionRows) {
            const auto *rows = favorites->sectionRows->layout();
            const bool show = unified || location != dolphinComputerUrl() || (rows && rows->count() > 0);
            if (favorites->frame->isHidden() == show) {
                favorites->frame->setVisible(show);
                updateComputerSeparator();
            }
        }
    }

    void linkDrives(DolphinComputerView *view)
    {
        if (driveTree)
            driveTree->link(view);
    }

    void setComputerCount(int count)
    {
        if (count == computerCount)
            return;
        computerCount = count;
        syncComputerCount();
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
            const auto type = event->type();
            if ((type == QEvent::Resize || type == QEvent::Show || type == QEvent::StyleChange)
                && watched->property("dolphinSectionViewport").toBool()) {
                // Union can restore its own opaque base when polishing a list.
                // Let the Places panel behind it supply the common sidebar color.
                if (type != QEvent::Resize && watched != scroll->viewport()) {
                    auto *viewport = static_cast<QWidget *>(watched);
                    viewport->setAutoFillBackground(false);
                    viewport->setAttribute(Qt::WA_StyledBackground, false);
                }
                schedule();
            }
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
    // Keep the icon aligned with the tree independently of the QStyle's
    // icon/text insets. The style still supplies the keyboard focus frame.
    class ComputerButton final : public QToolButton
    {
    public:
        using QToolButton::QToolButton;

        QSize sizeHint() const override
        {
            const auto size = fontMetrics().size(Qt::TextSingleLine | Qt::TextShowMnemonic, text());
            return QSize(33 + size.width(), qMax(36, size.height() + 14));
        }

    protected:
        void paintEvent(QPaintEvent *) override
        {
            QStyleOptionToolButton option;
            initStyleOption(&option);
            option.text.clear();
            option.icon = {};
            QPainter painter(this);
            style()->drawComplexControl(QStyle::CC_ToolButton, &option, &painter, this);
            const auto direction = layoutDirection();
            const auto iconRect = QStyle::visualRect(direction, rect(), QRect(5, (height() - 20) / 2, 20, 20));
            icon().paint(&painter, iconRect);
            const auto area = QStyle::visualRect(direction, rect(), rect().adjusted(30, 0, -3, 0));
            painter.setPen(isChecked() ? palette().highlightedText().color() : palette().windowText().color());
            // KDE may add a keyboard mnemonic after the button is shown.
            int flags = QStyle::visualAlignment(direction, Qt::AlignLeading | Qt::AlignVCenter);
            flags |= Qt::TextSingleLine | Qt::TextShowMnemonic;
            if (!style()->styleHint(QStyle::SH_UnderlineShortcut, &option, this))
                flags |= Qt::TextHideMnemonic;
            painter.drawText(area, flags, fontMetrics().elidedText(text(), Qt::ElideRight, area.width(), flags));
        }
    };

    // Keep the disclosure visible, even when This PC is active. The count
    // remains in the breadcrumb and in the accessible description.
    class ComputerToggle final : public QToolButton
    {
    public:
        explicit ComputerToggle(QWidget *parent) : QToolButton(parent),
            turn(this, 155, [this](qreal) { update(); })
        {
            connect(this, &QToolButton::toggled, this, [this](bool closed) {
                turn.move(closed ? 1. : 0.);
            });
        }

    protected:
        void paintEvent(QPaintEvent *) override
        {
            QPainter painter(this);
            if (underMouse() || hasFocus()) {
                auto fill = palette().link().color();
                fill.setAlpha(32);
                painter.setPen(hasFocus() && window()->property("dolphinKeyboardNavigation").toBool()
                    ? QPen(palette().link(), 1.) : QPen(Qt::NoPen));
                painter.setBrush(fill);
                painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 5, 5);
            }
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(underMouse() ? palette().link() : palette().windowText(), 1.4,
                                Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            dolphinChevron(painter, QRectF(rect()).center(), isRightToLeft(), 1. - turn.value());
        }

    private:
        DolphinTransition turn;
    };

    class ComputerGrip final : public QToolButton
    {
    public:
        using QToolButton::QToolButton;

    protected:
        void paintEvent(QPaintEvent *event) override
        {
            QToolButton::paintEvent(event);
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(underMouse() || hasFocus() ? palette().windowText() : palette().placeholderText());
            painter.translate(QRectF(rect()).center());
            for (const int x : {-2, 2})
                for (const int y : {-5, 0, 5})
                    painter.drawEllipse(QPointF(x, y), 1.15, 1.15);
        }
    };

    QMultiHash<QWidget *, QToolButton *> headerControls;
    QWidget *railTools = nullptr;
    QToolButton *railToggle = nullptr;
    QList<QPair<QUrl, QToolButton *>> railLinks;
    std::optional<bool> expandedOverride;
    std::optional<bool> automaticRail;
    bool railVisible = false;

    void updateRailToggle()
    {
        const auto title = label(railVisible ? "Expand sidebar" : "Collapse sidebar");
        railToggle->setIcon(QIcon::fromTheme(QString::fromLatin1(railVisible ?
            "sidebar-expand-symbolic" : "sidebar-collapse-symbolic")));
        railToggle->setAccessibleName(title);
        railToggle->setToolTip(title);
        railToggle->setText(railVisible ? QString() : label("Collapse"));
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
        QPushButton *title;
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
    DolphinFold *driveFold = nullptr;
    QPointer<QToolButton> computerPlace;
    QPointer<QToolButton> computerRail;
    bool unified = false;
    std::optional<bool> computerCollapsedBefore;
    int computerCount = -1;
    QFrame *computerSeparator = nullptr;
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
        body->setContentsMargins(0, 0, 0, 8);
        body->setSpacing(0);
        auto *header = new QWidget(frame);
        header->setObjectName(QStringLiteral("DolphinSectionHeader"));
        auto *heading = new QHBoxLayout(header);
        heading->setContentsMargins(5, 0, 3, 0);
        heading->setSpacing(3);
        auto *grip = id == computerId() ? new ComputerGrip(header) : new QToolButton(header);
        grip->setObjectName(QStringLiteral("DolphinSectionGrip"));
        grip->setProperty("dolphinSection", id);
        if (id != computerId())
            grip->setIcon(QIcon::fromTheme(QStringLiteral("drag-handle-symbolic")));
        grip->setIconSize(QSize(14, 14));
        grip->setFixedSize(26, 26);
        grip->setAutoRaise(true);
        grip->setFocusPolicy(Qt::StrongFocus);
        grip->setCursor(Qt::OpenHandCursor);
        grip->setContextMenuPolicy(Qt::CustomContextMenu);
        grip->installEventFilter(this);
        connect(grip, &QWidget::customContextMenuRequested, this, [this, grip, id](const QPoint &point) {
            QMenu menu(grip);
            auto *up = menu.addAction(label("Move section up"));
            auto *down = menu.addAction(label("Move section down"));
            const auto visible = visibleIds();
            up->setEnabled(visible.indexOf(id) > 0);
            down->setEnabled(visible.indexOf(id) < visible.size() - 1);
            const auto *selected = menu.exec(grip->mapToGlobal(point));
            if (selected == up || selected == down)
                moveStep(id, selected == up ? -1 : 1);
        });
        auto *title = new QPushButton(text, header);
        title->setFlat(true);
        title->setCursor(Qt::PointingHandCursor);
        title->setFocusPolicy(Qt::StrongFocus);
        title->setMinimumHeight(qMax(30, title->fontMetrics().height() + 12));
        title->setObjectName(QStringLiteral("DolphinSectionTitle"));
        title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        title->setToolTip(text);
        heading->addWidget(title, 1);
        heading->addWidget(grip);
        auto *toggle = id == computerId() ? new ComputerToggle(header) : new QToolButton(header);
        toggle->setObjectName(QStringLiteral("DolphinSectionToggle"));
        toggle->setIconSize(QSize(12, 12));
        toggle->setFixedSize(26, 26);
        toggle->setAutoRaise(true);
        toggle->setFocusPolicy(id == computerId() ? Qt::StrongFocus : Qt::ClickFocus);
        connect(title, &QPushButton::clicked, toggle, &QToolButton::click);
        toggle->setCheckable(true);
        heading->addWidget(toggle);
        revealOnInteraction(header, grip);
        if (id != computerId())
            revealOnInteraction(header, toggle);
        body->addWidget(header);
        grip->setAccessibleName(label("Move section %1").arg(text));
        grip->setToolTip(label("Move section %1").arg(text));
        auto *section = new Section{frame, body, heading, title, toggle};
        QSettings settings(settingsPath(), QSettings::IniFormat);
        section->collapsed = settings.value(collapseKey(id), false).toBool();
        toggle->setChecked(section->collapsed);
        describeToggle(section);
        connect(toggle, &QToolButton::toggled, this, [this, section, id](bool collapsed) {
            section->collapsed = collapsed;
            if (id != computerId() || !computerCollapsedBefore.has_value()) {
                QSettings prefs(settingsPath(), QSettings::IniFormat);
                prefs.setValue(collapseKey(id), collapsed);
                prefs.sync();
            }
            QWidget *focus = QApplication::focusWidget();
            describeToggle(section);
            updateSectionPresentation(section);
            if (focus == section->toggle || focus == section->title)
                focus->setFocus(Qt::OtherFocusReason);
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

    void syncComputerCount()
    {
        if (!computerPlace || !computerRail)
            return;
        auto *toggle = sections.value(computerId())->toggle;
        const bool show = location == dolphinComputerUrl() && computerCount >= 0;
        const auto count = show ? QLocale().toString(computerCount) : QString();
        const auto description = !show ? QString() : computerCount == 1
            ? label("1 drive") : label("%1 drives").arg(count);
        toggle->setAccessibleDescription(description);
        const auto title = label("This PC");
        const auto hint = show ? title + QStringLiteral(" · ") + description : title;
        for (auto *button : {computerPlace.data(), computerRail.data()}) {
            button->setAccessibleDescription(description);
            button->setToolTip(hint);
        }
    }

    void syncComputerHeader()
    {
        const bool active = location == dolphinComputerUrl();
        computerPlace->setChecked(active);
        syncComputerCount();
        auto *header = computerPlace->parentWidget();
        if (header->property("active").toBool() == active)
            return;
        header->setProperty("active", active);
        header->style()->unpolish(header);
        header->style()->polish(header);
        header->update();
    }

    void addComputer(DolphinDriveAction open, DolphinDriveAction newTab)
    {
        auto *section = createSection(computerId(), label("This PC"));
        auto *header = section->title->parentWidget();
        header->setObjectName(QStringLiteral("DolphinComputerHeader"));
        header->setProperty("active", false);
        header->setAttribute(Qt::WA_StyledBackground);
        header->setAttribute(Qt::WA_Hover);
        header->setMinimumHeight(36);
        auto *heading = section->heading;
        // Use the same icon and label columns as Places and the drive tree.
        // The trailing toggle keeps a fixed hit target when the grip appears.
        heading->setContentsMargins(0, 0, 3, 0);
        heading->setSpacing(0);
        section->title->hide();

        computerPlace = new ComputerButton(header);
        computerPlace->setObjectName(QStringLiteral("DolphinComputerPlace"));
        computerPlace->setAutoRaise(true);
        computerPlace->setIcon(dolphinSidebarComputerIcon());
        computerPlace->setIconSize(QSize(20, 20));
        computerPlace->setText(label("This PC"));
        computerPlace->setToolTip(computerPlace->text());
        computerPlace->setAccessibleName(computerPlace->text());
        computerPlace->setFocusPolicy(Qt::StrongFocus);
        computerPlace->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        computerPlace->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        computerPlace->setCheckable(true);
        heading->insertWidget(0, computerPlace, 1);
        connect(computerPlace, &QToolButton::clicked, this, [this, open] {
            open(dolphinComputerUrl());
            syncComputerHeader();
        });
        QWidget::setTabOrder(computerPlace, headerControls.value(header));
        QWidget::setTabOrder(headerControls.value(header), section->toggle);
        driveFold = new DolphinFold(section->frame);
        auto *clip = new QVBoxLayout(driveFold);
        clip->setContentsMargins(0, 0, 0, 0);
        clip->setSizeConstraint(QLayout::SetNoConstraint);
        driveTree = new DolphinDriveTree(original->model(), std::move(open), std::move(newTab), driveFold);
        clip->addWidget(driveTree, 0, Qt::AlignTop);
        section->sectionRows = driveFold;
        section->layout->addWidget(driveFold);
        section->layout->setContentsMargins(0, 0, 0, 4);
        section->layout->addSpacing(4);
        computerSeparator = new QFrame(section->frame);
        computerSeparator->setObjectName(QStringLiteral("DolphinComputerSeparator"));
        computerSeparator->setFixedHeight(1);
        section->layout->addWidget(computerSeparator);
        updateSectionPresentation(section);
        section->frame->show();
        arrange();
    }

    void describeToggle(Section *section)
    {
        section->toggle->setIcon(QIcon::fromTheme(QString::fromLatin1(section->collapsed ?
            "arrow-right-symbolic" : "arrow-down-symbolic")));
        const auto text = label(section->collapsed ? "Expand %1" : "Collapse %1").arg(section->title->text().remove(QLatin1Char('&')));
        section->title->setAccessibleName(text);
        section->title->setToolTip(text);
        section->toggle->setToolTip(text);
        section->toggle->setAccessibleName(text);
    }

    void updateSectionPresentation(Section *section)
    {
        if (driveFold && section->sectionRows == driveFold)
            driveFold->setClosed(section->collapsed, true);
        else if (section->sectionRows)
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
        else
            updateComputerSeparator();
    }

    void updateComputerSeparator()
    {
        const auto visible = visibleIds();
        computerSeparator->setVisible((unified || location != dolphinComputerUrl()) && !visible.isEmpty()
                                      && visible.constLast() != computerId());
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
        updateComputerSeparator();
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
