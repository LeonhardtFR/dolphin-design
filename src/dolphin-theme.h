constexpr auto graphiteScheme = "DolphinGraphiteV3";
// KDE uses the .colors file stem in dolphinrc and exported profiles.
// Keep this identifier stable across the Onyx rename.
constexpr auto onyxScheme = "DolphinExplorer11";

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

bool onyxTheme()
{
    // The manager changes immediately, while dolphinrc can lag behind a live switch.
    // Comparing the ID also handles a custom accent or an identical system palette.
    return activeDolphinTheme() == QLatin1String(onyxScheme);
}

QColor dolphinActiveTabColor(const QPalette &palette)
{
    return palette.window().color();
}

// Keep the command's glyph and text readable even with a custom system accent.
QColor dolphinCommandInk(const QPalette &palette)
{
    const auto custom = designPreferences().value("accent").toString();
    const QColor fill = custom.isEmpty() ? palette.link().color() : QColor(custom);
    const auto linear = [](qreal c) {
        return c <= .04045 ? c / 12.92 : std::pow((c + .055) / 1.055, 2.4);
    };
    const qreal luminance = .2126 * linear(fill.redF()) + .7152 * linear(fill.greenF()) + .0722 * linear(fill.blueF());
    if (luminance >= .32)
        return QColor(16, 39, 64);
    return luminance > .179 ? QColor(Qt::black) : QColor(Qt::white);
}

QIcon dolphinNewIcon(const QColor &ink, qreal scale)
{
    const int extent = qRound(scale * 16);
    QPixmap icon(extent, extent);
    icon.setDevicePixelRatio(scale);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(ink, 1.55, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(QPointF(3, 8), QPointF(13, 8));
    painter.drawLine(QPointF(8, 3), QPointF(8, 13));
    painter.end();
    return QIcon(icon);
}

QString dolphinAccentStyle(const QPalette &palette)
{
    const bool dark = palette.base().color().lightnessF() < .5;
    const auto custom = designPreferences().value("accent").toString();
    const auto accentFill = custom.isEmpty() ? palette.link().color() : QColor(custom);
    const auto ink = dolphinCommandInk(palette);
    const auto accentHover = dolphinMixColor(accentFill, ink.lightnessF() < .5 ? Qt::white : Qt::black, .16);
    const auto chrome = dolphinActiveTabColor(palette);
    const auto field = palette.base().color();
    const auto activeRow = dolphinMixColor(palette.highlight().color(), palette.link().color(), dark ? .07 : .025);
    // Keep the idle thumb distinguishable from the sidebar in every scheme.
    const auto thumb = dolphinMixColor(palette.alternateBase().color(), palette.text().color(), dark ? .39 : .53);
    return QStringLiteral(
        "QToolBar#DolphinCommands > QToolButton#DolphinNew:enabled { background: %1; color: %7; }"
        "QToolButton#DolphinComputerRail:checked { background: %5; }"
        "QToolBar#DolphinCommands > QToolButton#DolphinNew:enabled:hover { background: %2; }"
        "KToolBar#mainToolBar, QToolBar#DolphinCommands { background: %3; }"
        "QToolBar#DolphinTabBand,"
        "KToolBar#mainToolBar KUrlNavigator, KToolBar#mainToolBar QLineEdit#DolphinSearchInput,"
        "KToolBar#mainToolBar QToolButton#DolphinCompactSearch, QWidget#DolphinLocationTrail { background: %4; }"
        "QWidget#DolphinComputerHeader[active=\"true\"] { background: %5; }"
        "QScrollBar#DolphinSidebarScrollbar::handle:vertical { background: %6; }"
        "QToolButton#DolphinTabClose:hover { background: %8; color: white; }"
        "QToolButton#DolphinTabClose:pressed { background: #93202f; color: white; }")
        .arg(accentFill.name(), accentHover.name(), chrome.name(), field.name(), activeRow.name(), thumb.name(),
             ink.name(), dark ? QStringLiteral("#b4313e") : QStringLiteral("#bd3643"));
}

// Keep the user's choice on the primary button. For text and focus rings,
// move very faint accents towards the theme's text color until legible.
static double designLuminance(QColor c)
{
    const auto linear = [](double x) { return x <= .04045 ? x / 12.92 : std::pow((x + .055) / 1.055, 2.4); };
    return .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) + .0722 * linear(c.blueF());
}

static QColor designReadableAccent(QColor requested, QColor base, QColor text)
{
    const auto background = designLuminance(base);
    for (int step = 0; step < 20; ++step) {
        const auto candidate = dolphinMixColor(requested, text, step / 20.);
        const auto lum = designLuminance(candidate);
        if ((qMax(lum, background) + .05) / (qMin(lum, background) + .05) >= 4.5)
            return candidate;
    }
    return text;
}

void refreshDolphinStyle()
{
    static std::optional<QPalette> paintedPalette;
    static QPalette basePalette;
    static QString lastColor;
    static int lastRadius = -1;
    static bool lastOnyx = false;
    const auto native = qApp->palette();
    const auto requested = designPreferences().value("accent").toString();
    const bool onyx = onyxTheme();
    const int radius = designPreferences().value("radius").toInt(8);
    if (native == paintedPalette && lastColor == requested && lastOnyx == onyx && lastRadius == radius)
        return;
    if (native != paintedPalette)
        basePalette = native;
    auto palette = basePalette;
    if (designColorValid(requested)) {
        const auto color = QColor(requested);
        for (auto group : {QPalette::Active, QPalette::Inactive}) {
            const auto background = basePalette.color(group, QPalette::Base);
            const auto foreground = basePalette.color(group, QPalette::Text);
            const auto ink = designReadableAccent(color, background, foreground);
            palette.setColor(group, QPalette::Link, ink);
            palette.setColor(group, QPalette::Accent, color);
            palette.setColor(group, QPalette::Highlight, dolphinMixColor(background, ink, .31));
            palette.setColor(group, QPalette::HighlightedText, foreground);
        }
    }
    lastRadius = radius;
    lastColor = requested;
    if (palette != native)
        qApp->setPalette(palette);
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
    const auto paper = palette.window().color();
    const auto ink = palette.windowText().color();
    const auto panel = QStringLiteral(
        "QFrame#DolphinDrivePanel { border-left: 1px solid %1; }"
        "QFrame#DolphinDriveNote { border-top: 1px solid %1; }"
        "QFrame#DolphinDriveRow { border-bottom: 1px solid %1; }"
        "QLabel#DolphinDriveHint { color: %2; }"
        "QLabel#DolphinDriveNumber { color: %2; background: %3; }"
        "QFrame#DolphinDrivePanel QToolButton#DolphinDriveRestore { border-color: %1; }")
        .arg(dolphinMixColor(paper, ink, .12).name(),
             dolphinMixColor(paper, ink, paper.lightnessF() < .5 ? .75 : .72).name(),
             dolphinMixColor(paper, ink, .08).name());
    paintedPalette = palette;
    lastOnyx = onyx;
    qApp->setStyleSheet(base + marker + hover + panel + dolphinAccentStyle(palette)
                        + (onyx ? onyxStyle(palette) : QString())
                        + QStringLiteral("QToolBar#DolphinCommands > QToolButton, QWidget#DolphinLocationTrail,"
                          "QLineEdit#DolphinSearchInput, QMenu, QMenu::item { border-radius: %1px; }").arg(radius));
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
        if (event->type() == QEvent::Polish && watched->inherits("QMenu")) {
            // Apply the radius to the popup surface before Qt creates its
            // native window. Leave placement and keyboard handling to Qt.
            if (auto *menu = qobject_cast<QMenu *>(watched); menu && !menu->testAttribute(Qt::WA_WState_Created))
                menu->setAttribute(Qt::WA_TranslucentBackground);
        }
        return false;
    }

private:
    QTimer update;
};

// Older Frameworks expose the same schemes through model indexes. Keep
// previews temporary and use that version's public save method on commit.
struct DolphinSchemeApi
{
    QModelIndex (*find)(const QObject *, const QString &) = symbol<decltype(find)>(
        "_ZNK19KColorSchemeManager16indexForSchemeIdERK7QString");
    void (*activate)(QObject *, const QString &) = symbol<decltype(activate)>(
        "_ZN19KColorSchemeManager16activateSchemeIdERK7QString");
    void (*byIndex)(QObject *, const QModelIndex &) = symbol<decltype(byIndex)>(
        "_ZN19KColorSchemeManager14activateSchemeERK11QModelIndex");
    void (*autosave)(QObject *, bool) = symbol<decltype(autosave)>(
        "_ZN19KColorSchemeManager18setAutosaveChangesEb");
    void (*write)(const QObject *, const QString &) = symbol<decltype(write)>(
        "_ZNK19KColorSchemeManager24saveSchemeIdToConfigFileERK7QString");
    void (*writeName)(const QObject *, const QString &) = symbol<decltype(writeName)>(
        "_ZNK19KColorSchemeManager22saveSchemeToConfigFileERK7QString");

    bool available() const
    {
        return find && (activate || byIndex) && autosave && (write || writeName)
            && symbol<void *>("_ZNK19KColorSchemeManager14activeSchemeIdEv") && dolphinThemeManager();
    }
};

static const DolphinSchemeApi &dolphinSchemes()
{
    static const DolphinSchemeApi api;
    return api;
}

static bool designActivateScheme(const QString &id, bool commit)
{
    const auto &api = dolphinSchemes();
    auto *manager = dolphinThemeManager();
    if (!api.available()) return false;
    const auto entry = api.find(manager, id);
    if (!entry.isValid() && !id.isEmpty()) return false;
    if (activeDolphinTheme() != id) {
        api.autosave(manager, false);
        if (api.activate)
            api.activate(manager, id);
        else
            api.byIndex(manager, entry);
        api.autosave(manager, true);
        refreshDolphinStyle();
        for (auto *w : QApplication::topLevelWidgets())
            if (w->inherits("DolphinMainWindow") && w->isVisible()) {
                auto *center = static_cast<QMainWindow *>(w)->centralWidget();
                if (center && !center->graphicsEffect())
                    DolphinReveal::play(center, DolphinReveal::Scheme, 240);
            }
    }
    if (activeDolphinTheme() != id) return false;
    if (commit) {
        if (api.write)
            api.write(manager, id);
        else
            api.writeName(manager, id);
    }
    return true;
}

void addDolphinThemeMenu(QMenu *appearance)
{
    // KF6 releases before activateSchemeId() read a localized display
    // name from dolphinrc. Our installer and profiles store portable IDs.
    // Resolve only the four owned IDs, once, without rewriting the profile.
    static const bool initialized = [] {
        const auto &api = dolphinSchemes();
        if (api.available() && !api.activate && activeDolphinTheme().isEmpty()) {
            const QSettings rc(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                               + QStringLiteral("/dolphinrc"), QSettings::IniFormat);
            const auto id = rc.value("UiSettings/ColorScheme").toString();
            if (id == onyxScheme || id == graphiteScheme || id == "DolphinArdoise" || id == "DolphinPorcelaine")
                designActivateScheme(id, false);
        }
        return true;
    }();
    Q_UNUSED(initialized)
    static const auto *watcher = new DolphinPaletteWatcher;
    Q_UNUSED(watcher)
    const auto &api = dolphinSchemes();
    auto *manager = dolphinThemeManager();
    if (!api.available() || !api.find(manager, QString::fromLatin1(graphiteScheme)).isValid())
        return;

    auto *menu = appearance->addMenu(QIcon::fromTheme(QStringLiteral("preferences-desktop-color")), label("Theme"));
    menu->setObjectName(QStringLiteral("DolphinThemeMenu"));
    auto *group = new QActionGroup(menu);
    for (const auto &[id, title] : std::array<std::pair<const char *, const char *>, 5>{
             {{onyxScheme, "Onyx"}, {graphiteScheme, "Graphite dark"}, {"DolphinArdoise", "Slate"},
              {"DolphinPorcelaine", "Porcelain"}, {"", "System"}}}) {
        const auto scheme = QString::fromLatin1(id);
        const auto entry = api.find(manager, scheme);
        if (!entry.isValid())
            continue;
        auto *choice = menu->addAction(qvariant_cast<QIcon>(entry.data(Qt::DecorationRole)), label(title));
        choice->setCheckable(true);
        choice->setData(scheme);
        group->addAction(choice);
    }
    QObject::connect(group, &QActionGroup::triggered, menu, [](QAction *choice) {
        designActivateScheme(choice->data().toString(), true);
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
