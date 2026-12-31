// One bridge per Dolphin main window. An open popup must never act on another
// window's selection, even if a dialog or a second window takes focus.
class DolphinContextCommands final : public QObject
{
public:
    using Command = std::function<void(const QUrl &)>;
    DolphinContextCommands(QWidget *window, Command open, Command peek, std::function<void()> pasted)
        : QObject(window), open(std::move(open)), peek(std::move(peek)), pasted(std::move(pasted))
    {
        setObjectName(QStringLiteral("DolphinContextCommands"));
    }

    const Command open, peek;
    const std::function<void()> pasted;
};

// Adapt only Dolphin's file-view popup. Retain the original QActions and their
// owners, including service menus, shortcuts and live permissions from KIO.
class DolphinContext final : public QObject
{
public:
    static void watch(QMenu *menu, QWidget *window)
    {
        if (menu->property("dolphinContextBuilt").toBool())
            return;
        auto *adapter = dynamic_cast<DolphinContext *>(menu->findChild<QObject *>(
            QStringLiteral("DolphinContextAdapter"), Qt::FindDirectChildrenOnly));
        if (!adapter)
            adapter = new DolphinContext(menu, window);
        // Run after all native actions and the toolbar filters have
        // been registered, but before Qt calculates the popup geometry.
        disconnect(adapter->prepare);
        adapter->prepare = connect(menu, &QMenu::aboutToShow, adapter, [adapter] {
            adapter->build();
        }, Qt::SingleShotConnection);
    }

private:
    DolphinContext(QMenu *menu, QWidget *window) : QObject(menu), menu(menu), window(window)
    {
        setObjectName(QStringLiteral("DolphinContextAdapter"));
    }

    QMenu *const menu;
    QPointer<QWidget> window;
    QMetaObject::Connection prepare;
    QHash<QString, QPointer<QAction>> entries;
    QPointer<QMenu> more;
    QPointer<QWidgetAction> row;
    QList<QToolButton *> buttons;
    QPointer<QAction> look;
    QPointer<QWidget> selectionView;
    QList<QUrl> selection;

    void add(const char *id)
    {
        if (auto *action = entries.value(QString::fromLatin1(id)).data())
            menu->addAction(action);
    }

    // setfoldericonitemaction creates a QWidgetAction. Its parent and its
    // translated label vary between KDE versions. Leave unrelated actions,
    // service menus and the plugin's own settings untouched.
    static bool nativeFolderPicker(QAction *action)
    {
        if (!qobject_cast<QWidgetAction *>(action)) return false;
        return action->inherits("ButtonsWithSubMenuWidgetAction") ||
               QByteArrayView(typeid(*action).name()).endsWith("ButtonsWithSubMenuWidgetAction");
    }

    void build()
    {
        if (!window) return;
        const bool classic = designFlag("classicMenus", false) || !selectionApiAvailable() || !previewApiAvailable() ||
                             QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
        const auto originals = menu->actions();
        for (auto *action : originals) {
            if (!action->objectName().isEmpty())
                entries.insert(action->objectName(), action);
            // The folder-specific Paste action has no object name and pastes
            // inside that folder. Do not substitute the parent folder action.
            if (action->parent() == menu && action->icon().name() == QLatin1String("edit-paste")) {
                entries.insert(QStringLiteral("edit_paste"), action);
                if (auto *bridge=dynamic_cast<DolphinContextCommands *>(window->findChild<QObject *>(
                        QStringLiteral("DolphinContextCommands"),Qt::FindDirectChildrenOnly)))
                    connect(action,&QAction::triggered,bridge,bridge->pasted,Qt::SingleShotConnection);
            }
            if (action->inherits("DolphinRemoveAction"))
                entries.insert(QStringLiteral("contextTrash"), action);
            if (action->menu() && action->icon().name() == QLatin1String("archive-insert"))
                entries.insert(QStringLiteral("archive"), action);
        }

        const bool background = entries.contains("sort") && entries.contains("view_mode");
        // Keep the native picker on a selected folder in the explicitly
        // requested KDE menu. The background has always suppressed it.
        if (classic) {
            if (background)
                for (auto *action : originals)
                    if (nativeFolderPicker(action)) menu->removeAction(action);
            return;
        }
        if (!background && !(entries.contains("edit_copy") && entries.contains("edit_cut")))
            return; // Leave special views and unknown Dolphin versions intact.

        menu->setProperty("dolphinContextBuilt", true);
        menu->setMinimumWidth(qMax(270, menu->minimumWidth()));
        more = new QMenu(label("Show more options") + QLatin1Char('\t') +
                         QKeySequence(Qt::SHIFT | Qt::Key_F10).toString(QKeySequence::NativeText), menu);
        more->setObjectName(QStringLiteral("DolphinContextMore"));
        more->setIcon(QIcon::fromTheme(QStringLiteral("view-more-horizontal-symbolic"),
                                       QIcon::fromTheme(QStringLiteral("application-menu"))));
        // clear() would destroy actions parented to the popup. Detach first,
        // so single-instance QWidgetActions can also move to the full menu.
        for (auto *action : originals)
            menu->removeAction(action);
        for (auto *action : originals)
            if (!nativeFolderPicker(action)) more->addAction(action);

        if (background)
            buildBackground();
        else
            buildSelection();
        add("properties");
        menu->addSeparator();
        menu->addMenu(more);
        menu->installEventFilter(this);
    }

    QAction *windowAction(const char *id) const
    {
        const auto properties = entries.value(QStringLiteral("properties"));
        auto *collection = properties ? properties->parent() : nullptr;
        static const auto get = symbol<QAction *(*)(const void *, const QString &)>("_ZNK17KActionCollection6actionERK7QString");
        return collection && collection->inherits("KActionCollection") && get
            ? get(collection, QString::fromLatin1(id)) : nullptr;
    }

    void buildBackground()
    {
        for (const char *id : {"edit_undo", "view_redisplay", "edit_select_all"}) {
            if (!entries.contains(id))
                entries.insert(id, windowAction(id));
        }
        add("new_menu");
        if (entries.value("edit_paste"))
            add("edit_paste");
        else
            menu->addAction(QIcon::fromTheme(QStringLiteral("edit-paste")), label("Paste"))->setEnabled(false);
        add("edit_undo");
        menu->addSeparator();
        add("view_mode");
        add("sort");
        add("view_redisplay");
        add("edit_select_all");
        menu->addSeparator();
    }

    QWidget *activeView() const
    {
        static const auto active = symbol<bool (*)(const void *)>("_ZNK11DolphinView8isActiveEv");
        if (active && window) {
            for (auto *view : window->findChildren<QWidget *>()) {
                if (view->inherits("DolphinView") && view->isVisible() && active(view))
                    return view;
            }
        }
        return nullptr;
    }

    static QList<QUrl> selectedUrls(QWidget *view)
    {
        static const auto urls = symbol<QList<QUrl> (*)(const void *)>("_ZNK11DolphinView22simplifiedSelectedUrlsEv");
        return view && urls ? urls(view) : QList<QUrl>();
    }

    void buildSelection()
    {
        static const auto selected = symbol<KFileItemList (*)(const void *)>("_ZNK11DolphinView13selectedItemsEv");
        auto *view = activeView();
        selectionView = view;
        selection = selectedUrls(view);
        const auto items = view && selected ? selected(view) : KFileItemList();
        const bool single = items.size() == 1;
        const bool folder = single && items.first().isDir();
        if (single && !folder && !entries.value("edit_paste"))
            entries.insert(QStringLiteral("edit_paste"), windowAction("edit_paste"));
        buildQuickActions();
        auto *commands = dynamic_cast<DolphinContextCommands *>(window->findChild<QObject *>(
            QStringLiteral("DolphinContextCommands"), Qt::FindDirectChildrenOnly));
        if (folder && commands && entries.value("open_in_new_tab")) {
            auto *open = menu->addAction(QIcon::fromTheme(QStringLiteral("folder-open")), label("Open"));
            open->setObjectName(QStringLiteral("DolphinContextOpenFolder"));
            open->setEnabled(entries.value("open_in_new_tab")->isEnabled());
            connect(open, &QAction::triggered, commands, [commands, url = items.first().url()] { commands->open(url); });
        } else if (entries.value("openwith")) {
            add("openwith");
        } else if (!folder) {
            add("openWith_submenu");
        }
        add("open_in_new_tab");
        add("add_to_places");
        if (designFlag("folderColors") && !items.isEmpty() &&
            std::all_of(items.cbegin(),items.cend(),[](const auto &f) {
                return f.isDir() && f.url().isLocalFile() && f.url()!=dolphinComputerUrl();
            })) {
            auto *customize=menu->addAction(designArtwork("folder"),
                single?label("Customize folder"):label("Customize folders"));
            customize->setObjectName("DolphinContextCustomizeFolder");
            QList<QUrl> folders;
            for (const auto &f : items) folders.append(f.url());
            connect(customize,&QAction::triggered,window,[owner=window,folders]{
                designCustomizeFolders(owner,folders);
            });
        }
        if (single && commands && items.first().isFile() && items.first().url().isLocalFile() && designFlag("quickLook")) {
            look = menu->addAction(QIcon::fromTheme(QStringLiteral("document-preview")), label("Quick Look") +
                                    QLatin1Char('\t') + QKeySequence(Qt::Key_Space).toString(QKeySequence::NativeText));
            look->setObjectName(QStringLiteral("DolphinContextQuickLook"));
            // Match the Space handler. An unreadable or non-regular local
            // item cannot be previewed even when KIO reports a file item.
            const QFileInfo target(items.first().url().toLocalFile());
            look->setEnabled(target.isFile() && target.isReadable());
            connect(look, &QAction::triggered, commands, [commands, url = items.first().url()] { commands->peek(url); });
        }
        menu->addSeparator();
        if (!selection.isEmpty() && entries.value("edit_copy") && entries.value("edit_copy")->isEnabled()) {
            // Use KDE's destination chooser, errors and undo infrastructure.
            // "Send to" always copies, even when the source is writable.
            auto *targets = new KFileCopyToMenu(menu);
            targets->setUrls(selection);
            targets->setReadOnly(true);
            targets->setAutoErrorHandlingEnabled(true);
            const auto before = menu->actions().size();
            targets->addActionsTo(menu);
            if (menu->actions().size() == before + 1) {
                auto *send = menu->actions().last();
                send->setObjectName(QStringLiteral("DolphinContextSendTo"));
                send->setText(label("Send to"));
                send->setIcon(QIcon::fromTheme(QStringLiteral("document-send")));
            }
        }
        add("copy_location");
        add("archive");
    }

    void buildQuickActions()
    {
        row = new QWidgetAction(menu);
        row->setText(label("Quick actions"));
        auto *bar = new QWidget;
        bar->setObjectName(QStringLiteral("DolphinContextQuick"));
        bar->setAccessibleName(row->text());
        auto *layout = new QHBoxLayout(bar);
        layout->setContentsMargins(2, 2, 2, 4);
        layout->setSpacing(4);
        bar->setStyleSheet(QStringLiteral(
            "QToolButton {background: transparent; border: 1px solid transparent; border-radius: 6px; padding: 2px;}"
            "QToolButton:enabled:hover, QToolButton:focus {background: palette(highlight); color: palette(highlighted-text);}"
            "QToolButton:focus {border-color: palette(text);}"
            "QToolButton[fluent=true]:enabled:hover, QToolButton[fluent=true]:focus {background: palette(midlight);}"
            "QToolButton#DolphinContextTrash:enabled:hover {background: rgba(215,65,58,65);}"));
        const auto button = [this, bar, layout](QuickGlyph glyph, const char *name, const QString &title, const char *id, const char *icon) {
            auto *control = new QToolButton(bar);
            buttons.append(control);
            control->setProperty("fluent",designIconStyle()=="fluent");
            control->setObjectName(QStringLiteral("DolphinContext") + QString::fromLatin1(name));
            control->setFocusPolicy(Qt::StrongFocus);
            control->setAccessibleName(title);
            control->setIconSize(QSize(18, 18));
            control->setMinimumSize(32, 34);
            control->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            control->setAutoRaise(true);
            control->installEventFilter(this);
            layout->addWidget(control, 1);
            const auto source = entries.value(QString::fromLatin1(id));
            const auto native=QIcon::fromTheme(QString::fromLatin1(icon),source?source->icon():QIcon());
            const auto key=QString::fromLatin1(name).toLower();
            control->setIcon(quickSymbol(glyph,designSymbol(key=="trash"?"delete":key,native)));
            const bool trash = qstrcmp(id, "contextTrash") == 0;
            // Shift changes DolphinRemoveAction to permanent deletion. Never
            // let that action fire under an icon promising a reversible trash.
            const auto allowed = [source, trash] {
                return source && source->isEnabled() && source->isVisible() &&
                    (!trash || source->icon().name() == QLatin1String("trash-empty"));
            };
            const auto refresh = [source, title, allowed, control] {
                control->setEnabled(allowed());
                const auto key = source ? source->shortcut().toString(QKeySequence::NativeText) : QString();
                control->setToolTip(key.isEmpty() ? title : title + QStringLiteral("  ") + key);
            };
            refresh();
            if (source) {
                connect(source, &QAction::changed, control, refresh);
                connect(source, &QObject::destroyed, control, [control] { control->setEnabled(false); });
                connect(control, &QToolButton::clicked, this, [this, allowed, source, trash] {
                    if (!allowed() || (trash && QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier)))
                        return;
                    // A directory reload can change the selection while the
                    // popup is open. Do not silently act on a different file.
                    if (!selection.isEmpty() && (!selectionView || activeView() != selectionView ||
                                                 selectedUrls(selectionView) != selection)) {
                        const auto owner = window;
                        menu->hide();
                        QToolTip::showText(QCursor::pos(), label("This selection has changed. Open the menu again."), owner);
                        return;
                    }
                    menu->hide();
                    if (allowed())
                        source->trigger();
                });
            }
            if (!bar->focusProxy() && control->isEnabled())
                bar->setFocusProxy(control);
        };
        button(QuickGlyph::Cut,"Cut", label("Cut"), "edit_cut", "edit-cut");
        button(QuickGlyph::Copy,"Copy", label("Copy"), "edit_copy", "edit-copy");
        button(QuickGlyph::Paste,"Paste", label("Paste"), "edit_paste", "edit-paste");
        button(QuickGlyph::Rename,"Rename", label("Rename…"), "renamefile", "edit-rename");
        button(QuickGlyph::Trash,"Trash", label("Move to Trash"), "contextTrash", "trash-empty");
        row->setDefaultWidget(bar);
        menu->addAction(row);
        menu->addSeparator();
    }

    // QMenu can make a QWidgetAction current without focusing its contents.
    // In that state the row has no visual selection and the first Right only
    // reaches Cut. Explicitly enter the first enabled button from either side.
    bool enterQuickRow(int key)
    {
        const auto *active = menu->activeAction();
        bool entering = key == Qt::Key_Home || (key == Qt::Key_Down && !active);
        if (key == Qt::Key_Up && active && active != row) {
            for (auto *action : menu->actions()) {
                if (action == row || action->isSeparator() || !action->isEnabled() || !action->isVisible())
                    continue;
                entering = action == active;
                break;
            }
        }
        if (entering) {
            for (auto *control : buttons) {
                if (control->isEnabled()) {
                    menu->setActiveAction(row);
                    control->setFocus(Qt::TabFocusReason);
                    return true;
                }
            }
        }
        return false;
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Enter && watched != menu) {
            auto *control = qobject_cast<QToolButton *>(watched);
            if (control && control->isEnabled()) {
                auto *ink = control->findChild<QWidget *>(QStringLiteral("DolphinControlFeedback"), Qt::FindDirectChildrenOnly);
                (ink ? static_cast<DolphinInk *>(ink) : new DolphinInk(control))->enter();
            }
        }
        if (event->type() != QEvent::KeyPress)
            return false;
        auto *key = static_cast<QKeyEvent *>(event);
        if (more && key->key() == Qt::Key_F10 && key->modifiers() == Qt::ShiftModifier) {
            menu->setActiveAction(more->menuAction());
            return true;
        }
        // Qt marks keypad Enter and keypad arrows even without Ctrl/Alt/Shift.
        if (key->modifiers() != Qt::NoModifier && key->modifiers() != Qt::KeypadModifier)
            return false;
        if (row && enterQuickRow(key->key()))
            return true;
        auto *current = qobject_cast<QToolButton *>(watched);
        if (row && (current || menu->activeAction() == row)) {
            if (!current)
                current = qobject_cast<QToolButton *>(QApplication::focusWidget());
            const int index = buttons.indexOf(current);
            if (key->key() == Qt::Key_Left || key->key() == Qt::Key_Right) {
                const int step = (key->key() == Qt::Key_Right) != menu->isRightToLeft() ? 1 : -1;
                const int count = buttons.size();
                // Mouse hover can select the QWidgetAction without focusing
                // a button. Start at the correct edge in either direction.
                const int start = index < 0 && step < 0 ? 0 : index;
                for (int i = 1; i <= count; ++i) {
                    auto *next = buttons.at((start + count + i * step) % count);
                    if (next->isEnabled()) {
                        next->setFocus(Qt::TabFocusReason);
                        break;
                    }
                }
                return true;
            }
            if (index >= 0 && (key->key() == Qt::Key_Space || key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)) {
                if (!key->isAutoRepeat())
                    current->click();
                return true;
            }
        }
        if (look && look->isEnabled() && key->key() == Qt::Key_Space && menu->activeAction() == look) {
            const auto action = look;
            menu->hide();
            if (action)
                action->trigger();
            return true;
        }
        return false;
    }
};
