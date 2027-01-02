static QEvent::Type studioChangedEvent()
{
    static const auto type = static_cast<QEvent::Type>(QEvent::registerEventType());
    return type;
}

// Stable keys shared by the editor, toolbar and preset reader.
struct DesignEffect { const char *key; const char *caption; int milliseconds; };
constexpr DesignEffect designEffects[] = {
    {"fxHover","File hover",100}, {"fxFolder","Folder navigation",165},
    {"fxMenu","Opening menus",130}, {"fxTabs","Switching tabs",160},
    {"fxSection","Moving sections",165}, {"fxUsb","Connecting and removing drives",220},
    {"fxTheme","Theme changes",240}, {"fxPanel","Panels and settings",180},
    {"fxBasket","Adding to the collection",180}
};
struct DesignCommand { const char *id; const char *title; const char *icon; };
constexpr DesignCommand designCommands[] = {
    {"new","New","list-add"}, {"cut","Cut","edit-cut"}, {"copy","Copy","edit-copy"},
    {"paste","Paste","edit-paste"}, {"rename","Rename","edit-rename"},
    {"trash","Move to Trash","user-trash"}, {"sort","Sort","view-sort-ascending"},
    {"view","View","view-grid"}, {"design","Design","preferences-desktop-theme"},
    {"preview","Preview","document-preview"}, {"terminal","Open terminal","utilities-terminal"},
    {"split","Split view","view-split-left-right"}, {"hidden","Show hidden files","view-hidden"}
};
static QStringList designTools(int limit = 10)
{
    QStringList tools;
    for (const auto &entry : designCommands) {
        if (limit-- <= 0) break;
        tools << QLatin1String(entry.id);
    }
    return tools;
}
struct StudioScheme { const char *id; const char *name; const char *image; const char *paper; const char *chrome; const char *accent; };
constexpr StudioScheme studioSchemes[] = {
    {"DolphinExplorer11","Onyx","fjord","#191b20","#242a36","#81beff"},
    {"DolphinGraphiteV3","Graphite","dunes","#19191b","#2d3035","#abcfff"},
    {"DolphinArdoise","Slate","aurora","#162130","#293f54","#9ddcff"},
    {"DolphinPorcelaine","Porcelain","coast","#ffffff","#eceff4","#205b99"}
};
static int studioScheme(const QString &id)
{
    for (int i=0; i<4; ++i)
        if (id == QLatin1String(studioSchemes[i].id)) return i;
    return -1;
}
constexpr int defaultTransferTransparency = 5;
constexpr int maxTransferTransparency = 12;
const QStringList basketModes{"always","auto","off"};
const QStringList performanceModes{"auto","fluid","economy"};
const QStringList transferPositions{QStringLiteral("bottom"), QStringLiteral("top"), QStringLiteral("hidden")};
const QStringList studioIconStyles{QStringLiteral("fluent"), QStringLiteral("minimal"), QStringLiteral("classic")};
// Zero keeps Dolphin's own zoom level. Presets store pixels, never slider positions.
const QList<int> studioIconSizes{0,32,48,64,80,96,112,128};

static bool validStudioOptions(const QJsonObject &obj)
{
    for (auto key : {"singleClick","largeText","tabPeek","updateBadge","navigationHistory","trashSummary","transferGraph","transferPinned","transferAutoFold","folderPreviews",
                     "quickActionColors","selectionBubble","clipboardFeedback","removalFeedback",
                     "organizer","groupDownloads","richTips","localDiagnostics"})
        if (obj.contains(key) && !obj[key].isBool()) return false;
    for (const auto &fx : designEffects)
        if (obj.contains(fx.key) && !obj[fx.key].isBool()) return false;
    if (obj.contains("transferTransparency") && (obj["transferTransparency"].toInt(-1) < 0 ||
                                                obj["transferTransparency"].toInt() > maxTransferTransparency)) return false;
    if (obj.contains("basketShortcut") && !BasketShortcut::valid(obj["basketShortcut"].toString())) return false;
    if (obj.contains("basketMode") && !basketModes.contains(obj["basketMode"].toString())) return false;
    if (obj.contains("performanceMode") && !performanceModes.contains(obj["performanceMode"].toString())) return false;
    if (obj.contains("iconCacheMB") && (obj["iconCacheMB"].toInt(-1)<16 || obj["iconCacheMB"].toInt()>128)) return false;
    if (obj.contains("transferPosition") && !transferPositions.contains(obj["transferPosition"].toString())) return false;
    if (obj.contains("iconStyle") && !studioIconStyles.contains(obj["iconStyle"].toString())) return false;
    if (obj.contains("gridIconSize") && !studioIconSizes.contains(obj["gridIconSize"].toInt(-1))) return false;
    if (obj.contains("scheme") && studioScheme(obj["scheme"].toString()) < 0) return false;
    if (obj.contains("radius") && (obj["radius"].toInt(-1) < 0 || obj["radius"].toInt() > 16)) return false;
    if (obj.contains("toolStyle") && !QStringList{"auto","icons","full"}.contains(obj["toolStyle"].toString())) return false;
    if (obj.contains("tools")) {
        if (!obj["tools"].isArray()) return false;
        auto available = designTools(100);
        for (const auto &v : obj["tools"].toArray())
            if (!available.removeOne(v.toString())) return false;
    }
    return true;
}
