constexpr auto graphiteScheme = "DolphinGraphiteV3";

QObject *dolphinThemeManager()
{
    static const auto instance = symbol<QObject *(*)()>("_ZN19KColorSchemeManager8instanceEv");
    return instance ? instance() : nullptr;
}

QString activeDolphinTheme()
{
    static const auto active = symbol<QString (*)(const QObject *)>("_ZNK19KColorSchemeManager14activeSchemeIdEv");
    const auto *manager = dolphinThemeManager();
    return manager && active ? active(manager) : QString();
}

QColor dolphinActiveTabColor(const QPalette &palette)
{
    return dolphinMixColor(palette.highlight().color(), palette.link().color(), .12);
}

QString dolphinAccentStyle(const QPalette &palette)
{
    const bool dark = palette.base().color().lightnessF() < .5;
    const auto accentFill = dolphinMixColor(palette.highlight().color(), palette.link().color(), dark ? .23 : .12);
    const auto accentHover = dolphinMixColor(accentFill, palette.highlightedText().color(), .105);
    const auto chrome = dolphinMixColor(palette.alternateBase().color(), palette.link().color(), dark ? .025 : .015);
    const auto field = dolphinMixColor(palette.base().color(), palette.button().color(), .16);
    const auto activeRow = dolphinMixColor(palette.highlight().color(), palette.link().color(), dark ? .07 : .025);
    const auto thumb = dolphinMixColor(palette.alternateBase().color(), palette.text().color(), dark ? .25 : .24);
    const auto tab = dolphinActiveTabColor(palette);
    const auto tabHover = dolphinMixColor(tab, palette.windowText().color(), .11);
    const auto tabPressed = dolphinMixColor(tab, palette.windowText().color(), .20);
    return QStringLiteral(
        "QToolBar#DolphinCommands > QToolButton#DolphinNew:enabled,"
        "QToolButton#DolphinComputerRail:checked { background: %1; }"
        "QToolBar#DolphinCommands > QToolButton#DolphinNew:enabled:hover { background: %2; }"
        "QToolBar#DolphinTabBand, KToolBar#mainToolBar, QToolBar#DolphinCommands { background: %3; }"
        "KToolBar#mainToolBar KUrlNavigator, KToolBar#mainToolBar QLineEdit#DolphinSearchInput,"
        "KToolBar#mainToolBar QToolButton#DolphinCompactSearch, QWidget#DolphinLocationTrail { background: %4; }"
        "QWidget#DolphinComputerHeader[active=\"true\"] { background: %5; }"
        "QScrollBar#DolphinSidebarScrollbar::handle:vertical { background: %6; }"
        "QToolButton#DolphinTabClose:hover { background: %7; }"
        "QToolButton#DolphinTabClose:pressed { background: %8; }")
        .arg(accentFill.name(), accentHover.name(), chrome.name(), field.name(), activeRow.name(), thumb.name(),
             tabHover.name(), tabPressed.name());
}

void refreshDolphinStyle()
{
    static std::optional<QPalette> paintedPalette;
    const auto palette = qApp->palette();
    if (palette == paintedPalette)
        return;
    const auto stylesheet = qApp->styleSheet();
    if (stylesheet.isEmpty())
        return;
    const auto tint = [&palette](QPalette::ColorRole background, QPalette::ColorRole foreground) {
        return dolphinMixColor(palette.color(background), palette.color(foreground), .09).name();
    };
    const auto marker = QStringLiteral("\n/* Dolphin palette feedback */\n");
    const auto boundary = stylesheet.indexOf(marker);
    auto base = boundary >= 0 ? stylesheet.left(boundary) : stylesheet;
    if (base.startsWith(QLatin1String("file:///"))) {
        QFile source(QUrl(base).toLocalFile());
        if (!source.open(QIODevice::ReadOnly))
            return;
        base = QString::fromUtf8(source.readAll());
    }
    const auto hover = QStringLiteral(
        "QToolBar#DolphinCommands > QToolButton:enabled:hover,"
        "QToolButton#DolphinRailButton:enabled:hover,"
        "QToolButton#DolphinInspectorTab:enabled:hover,"
        "QToolButton[dolphinInspectorAction=\"true\"]:enabled:hover { background: %1; }"
        "KToolBar#mainToolBar > QToolButton#DolphinCompactSearch:enabled:hover { background: %2; }"
        "QToolBar#DolphinCommands > QToolButton:enabled:checked:hover,"
        "QToolButton#DolphinRailButton:enabled:checked:hover,"
        "QToolButton#DolphinInspectorTab:enabled:checked:hover { background: %3; }"
        "QToolBar#DolphinCommands > QToolButton:enabled:pressed { background: palette(midlight); }")
        .arg(dolphinMixColor(palette.alternateBase().color(), palette.windowText().color(), .14).name(),
             tint(QPalette::Button, QPalette::ButtonText),
             tint(QPalette::Highlight, QPalette::HighlightedText));
    paintedPalette = palette;
    qApp->setStyleSheet(base + marker + hover + dolphinAccentStyle(palette));
}

class DolphinPaletteWatcher final : public QObject
{
public:
    DolphinPaletteWatcher() : QObject(qApp), update(this)
    {
        refreshDolphinStyle();
        update.setSingleShot(true);
        connect(&update, &QTimer::timeout, this, refreshDolphinStyle);
        qApp->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == qApp && event->type() == QEvent::ApplicationPaletteChange && !update.isActive())
            update.start();
        return false;
    }

private:
    QTimer update;
};

void addDolphinThemeMenu(QMenu *appearance)
{
    static const auto find = symbol<QModelIndex (*)(const QObject *, const QString &)>(
        "_ZNK19KColorSchemeManager16indexForSchemeIdERK7QString");
    static const auto activate = symbol<void (*)(QObject *, const QString &)>(
        "_ZN19KColorSchemeManager16activateSchemeIdERK7QString");
    auto *manager = dolphinThemeManager();
    if (!manager || !find || !activate || !find(manager, QString::fromLatin1(graphiteScheme)).isValid())
        return;

    static const auto *watcher = new DolphinPaletteWatcher;
    Q_UNUSED(watcher)
    auto *menu = appearance->addMenu(QIcon::fromTheme(QStringLiteral("preferences-desktop-color")), label("Theme"));
    menu->setObjectName(QStringLiteral("DolphinThemeMenu"));
    auto *group = new QActionGroup(menu);
    for (const auto &[id, title] : std::array<std::pair<const char *, const char *>, 4>{
             {{graphiteScheme, "Graphite dark"}, {"DolphinArdoise", "Slate"},
              {"DolphinPorcelaine", "Porcelain"}, {"", "System"}}}) {
        const auto scheme = QString::fromLatin1(id);
        const auto entry = find(manager, scheme);
        if (!entry.isValid())
            continue;
        auto *choice = menu->addAction(qvariant_cast<QIcon>(entry.data(Qt::DecorationRole)), label(title));
        choice->setCheckable(true);
        choice->setData(scheme);
        group->addAction(choice);
    }
    QObject::connect(group, &QActionGroup::triggered, menu, [manager](QAction *choice) {
        activate(manager, choice->data().toString());
        refreshDolphinStyle();
    });
    QObject::connect(menu, &QMenu::aboutToShow, menu, [group] {
        const auto active = activeDolphinTheme();
        const auto choices = group->actions();
        const QSignalBlocker update(group);
        for (auto *choice : choices)
            choice->setChecked(choice->data().toString() == active);
    });
}
