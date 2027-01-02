#include "dolphin-basket-shortcut.h"
#include "dolphin-studio-options.h"

// Store only the design's preferences. Never export recent paths, credentials,
// bookmarks or the native Dolphin configuration in a shareable preset.
struct DesignToggle { const char *key; const char *title; };
constexpr DesignToggle designToggles[] = {
    {"tabs", "Pinned tabs and groups"}, {"recents", "Recent folders"},
    {"search", "Filtered search and batch actions"},
    {"pdf", "Interactive PDF preview"}, {"images", "Image inspector"},
    {"folderColors", "Custom folder colors"}, {"swipe", "Swipe through history"},
    {"durations", "Video duration badges"}, {"animations", "Interface animations"}
};

QString designConfigPath(const char *file)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QLatin1Char('/') + QString::fromLatin1(file);
}

bool designColorValid(const QString &hex)
{
    return hex.size() == 7 && hex.startsWith(QLatin1Char('#')) && QColor::isValidColorName(hex);
}

// A missing speed key denotes a pre-2.4 preset. The existing switch remains
// authoritative, including when a 2.4 preset is loaded in an older version.
const QStringList motionSpeeds{QStringLiteral("fast"), QStringLiteral("normal"),
                               QStringLiteral("soft"), QStringLiteral("slow")};

bool designValidPreset(const QJsonObject &preset)
{
    if (!validStudioOptions(preset) || preset.value("format") != QJsonValue("dolphin-design-2"))
        return false;
    const auto density = preset.value("density").toString();
    if (density != "auto" && density != "compact" && density != "comfortable")
        return false;
    if (!preset.value("accent").isString() || (!preset.value("accent").toString().isEmpty()
            && !designColorValid(preset.value("accent").toString())))
        return false;
    // 2.0 and 2.1 presets have no unifiedHeader key.
    if (preset.contains("unifiedHeader") && !preset.value("unifiedHeader").isBool())
        return false;
    if (preset.contains("classicMenus") && !preset.value("classicMenus").isBool())
        return false;
    if (preset.contains("motionSpeed") && !motionSpeeds.contains(preset.value("motionSpeed").toString()))
        return false;
    if (preset.contains("fileSizeFormat") && preset.value("fileSizeFormat") != QJsonValue("auto")
        && preset.value("fileSizeFormat") != QJsonValue("kilobytes"))
        return false;
    const int padding = preset.value("padding").toInt(-1);
    if (padding < 0 || padding > 12)
        return false;
    for (const auto &toggle : designToggles) {
        if (!preset.value(QLatin1String(toggle.key)).isBool())
            return false;
    }
    return true;
}

QJsonObject designDefaults()
{
    QJsonObject settings{{"format", "dolphin-design-2"}, {"density", "auto"}, {"padding", 0}, {"accent", ""}};
    settings.insert("unifiedHeader", false);
    settings.insert("classicMenus", false);
    settings.insert("quickActionColors", true);
    settings.insert("selectionBubble", true);
    settings.insert("clipboardFeedback", true);
    settings.insert("removalFeedback", true);
    settings.insert("fileSizeFormat", "auto");
    settings.insert("basketMode", "always");
    settings.insert("basketShortcut", BasketShortcut::defaultText());
    settings.insert("organizer", true);
    settings.insert("richTips", true);
    settings.insert("groupDownloads", true);
    settings.insert("performanceMode", "auto");
    settings.insert("iconCacheMB", 64);
    settings.insert("localDiagnostics", false);
    settings.insert("transferPosition", "bottom");
    settings.insert("transferTransparency", defaultTransferTransparency);
    settings.insert("transferGraph", true);
    settings.insert("transferPinned", true);
    settings.insert("transferAutoFold", false);
    settings.insert("iconStyle", "fluent");
    settings.insert("folderPreviews", true);
    settings.insert("gridIconSize", 0);
    settings.insert("motionSpeed", "normal");
    for (const auto &toggle : designToggles)
        settings.insert(QLatin1String(toggle.key), true);
    return settings;
}

QJsonObject &designPreferences()
{
    static QJsonObject settings = [] {
        const auto saved = designReadJson(designConfigPath("dolphin-design.json"));
        return designValidPreset(saved) ? saved : designDefaults();
    }();
    return settings;
}

bool designFlag(const char *key, bool fallback = true)
{
    return designPreferences().value(QLatin1String(key)).toBool(fallback);
}

// Missing keys in older profiles use the status bar and the speed graph.
bool designTransfersEnabled()
{
    return designPreferences().value("transferPosition").toString() != QLatin1String("hidden");
}

bool designTransfersOnTop()
{
    return designPreferences().value("transferPosition").toString() == QLatin1String("top");
}

bool designSizeInKB()
{
    return designPreferences().value("fileSizeFormat").toString() == QLatin1String("kilobytes");
}

bool designCompact()
{
    return designPreferences().value("density").toString() == QLatin1String("compact");
}

bool designSlim(const QWidget *widget)
{
    const auto *window = widget->window();
    return designCompact() || (designPreferences().value("density").toString() == QLatin1String("auto") &&
        (window->width() < 700 || window->height() < 720));
}

static QKeySequence designBasketShortcut()
{
    const auto text=designPreferences().value("basketShortcut").toString(BasketShortcut::defaultText());
    return QKeySequence::fromString(text,QKeySequence::PortableText);
}

static int designBasketMode()
{
    return qMax(0, int(basketModes.indexOf(designPreferences().value("basketMode").toString())));
}

static bool designEconomy()
{
    return designPreferences().value("performanceMode").toString()=="economy";
}

// Shared memory ceiling for three pixel caches. No allocation until an image is used.
static int designCacheBytes()
{
    const int mb = designPreferences().value("iconCacheMB").toInt(64);
    return qBound(16, designEconomy() ? qMin(mb, 24) : mb, 128) * 1024 * 1024;
}

#include "dolphin-artwork.h"

QJsonObject &designFolderColors()
{
    static auto colors = designReadJson(designConfigPath("dolphin-folder-colors.json"));
    return colors;
}

QColor designFolderColor(const QUrl &url)
{
    if (!url.isLocalFile() || !designFlag("folderColors") || designFolderColors().isEmpty())
        return {};
    const auto hex = designFolderColors().value(QDir::cleanPath(url.toLocalFile())).toString();
    return designColorValid(hex) ? QColor(hex) : QColor();
}

// The older reader only looks up absolute paths. Separate, non-path keys
// keep all legacy color entries valid, including on rollback.
static const QStringList designEmblems{"star","image","music","video","cube","drive","archive","list","home"};
static QString designFolderEmblem(const QUrl &url)
{
    if (!url.isLocalFile() || !designFlag("folderColors") || designFolderColors().isEmpty()) return {};
    const auto value=designFolderColors().value("emblem:"+QDir::cleanPath(url.toLocalFile())).toString();
    return designEmblems.contains(value) ? value : QString();
}

static QPixmap designFolderPixmap(QColor color, QSize size, qreal scale, const QString &emblem = {},
                                  const QPixmap &peek = {}, qreal opening = 0.)
{
    static QCache<QString, QPixmap> cache;
    const auto limit = designCacheBytes() / 2;
    if (cache.maxCost()!=limit) cache.setMaxCost(limit);
    const auto style=designIconStyle();
    const int frame=qBound(0,qRound(opening*12),12);
    const auto key = style + color.name(QColor::HexArgb) + emblem + QStringLiteral("/%1/%2").arg(peek.cacheKey()).arg(frame) +
        QStringLiteral("/%1/%2/%3/%4/%5").arg(size.width()).arg(size.height()).arg(scale).arg(designLightIcons()).arg(color.isValid());
    if (const auto *icon = cache.object(key)) return *icon;
    QPixmap result(size);
    result.setDevicePixelRatio(scale);
    result.fill(Qt::transparent);
    QPainter p(&result);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const auto logical = result.deviceIndependentSize();
    const auto side = qMin(logical.width(), logical.height());
    p.translate((logical.width() - side) / 2., (logical.height() - side) / 2.);
    p.scale(side / 64., side / 64.);
    const bool minimal = style=="minimal";
    const qreal t=frame/12.;
    const bool paper=style=="fluent" && !peek.isNull() && emblem.isEmpty();
    if (!color.isValid() && style=="fluent" && (frame || paper))
        color=QColor("#ffbb2f");
    if (!color.isValid()) {
        designArtwork("folder").paint(&p,QRect(0,0,64,64));
        color=QColor("#ffbc39");
    } else {
        const QColor edge = minimal && designLightIcons() ? color.darker(155) : color;
        QPainterPath back;
        back.moveTo(3,48);
        back.lineTo(3,15);
        back.quadTo(3,9,9,9);
        back.lineTo(23,9);
        back.cubicTo(28,9,30,16,34,16);
        back.lineTo(55,16);
        back.quadTo(61,16,61,22);
        back.lineTo(61,49);
        back.quadTo(61,55,55,55);
        back.lineTo(9,55);
        back.quadTo(3,55,3,48);
        if (minimal) {
            auto wash=edge;
            wash.setAlpha(32);
            p.setPen(QPen(edge,side<=32?4.:2.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p.setBrush(wash);
            p.drawPath(back);
            p.drawLine(4,23,26,23);
        } else {
            p.fillPath(back,color.darker(145));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255,255,255,200));
            p.drawRoundedRect(QRectF(8,20,47,19),2,2);
            if (paper) {
                // Use the centre of KIO's already-composed folder thumbnail.
                // Keep the content visible while the front cover opens.
                p.save();
                p.translate(32,26-3*t);
                p.rotate(6);
                p.drawRoundedRect(QRectF(-23,-14,46,32),2,2);
                p.rotate(-12+4*t);
                p.setBrush(Qt::white);
                p.drawRoundedRect(QRectF(-22,-17,44,31),2,2);
                const auto source=QRectF(peek.rect());
                p.drawPixmap(QRectF(-20,-15,40,22),peek,
                    QRectF(.19*source.width(),.385*source.height(),.62*source.width(),.34*source.height()));
                p.restore();
            }
            QPainterPath flap;
            if (paper) {
                flap.moveTo(3,31);
                flap.quadTo(3,26,8,26);
                flap.lineTo(23,26);
                flap.cubicTo(30,26,30,33,37,33);
                flap.lineTo(56,33);
                flap.quadTo(61,33,61,38);
            } else {
                flap.moveTo(3,30);
                flap.quadTo(3,24,9,24);
                flap.lineTo(29,24);
                flap.cubicTo(35,24,36,18,42,18);
                flap.lineTo(55,18);
                flap.quadTo(61,18,61,24);
            }
            flap.lineTo(61,50);
            flap.quadTo(61,56,55,56);
            flap.lineTo(9,56);
            flap.quadTo(3,56,3,50);
            flap.closeSubpath();
            QLinearGradient cover(3,22,10,56);
            cover.setColorAt(0,dolphinMixColor(color,Qt::white,.33));
            cover.setColorAt(1,color);
            p.setPen(QPen(QColor(255,255,255,75),.7));
            p.setBrush(cover);
            p.save();
            p.translate(0,56);
            p.shear(-.045*t,0);
            p.scale(1.,1.-.12*t);
            p.translate(0,-56);
            p.drawPath(flap);
            p.restore();
        }
    }
    if (!emblem.isEmpty() && designEmblems.contains(emblem)) {
        const bool darkInk=minimal ? designLightIcons() : qGray(color.rgb())>108;
        const int edge=side<=32?30:26;
        const QRectF slot(32-edge/2.,39-edge/2.,edge,edge);
        const auto mark=designArtwork(emblem,"symbols",darkInk).pixmap(QSize(edge,edge),qMax(1.,side*scale/64.));
        p.drawPixmap(slot,mark,QRectF(QPointF(),mark.size()));
    }
    p.end();
    cache.insert(key,new QPixmap(result),qMax(1,result.width()*result.height()*4));
    return result;
}

static QIcon designFolderIcon(const QColor &color, const QString &emblem = {})
{
    static QHash<QString,QIcon> icons;
    const auto id=designIconStyle()+color.name()+emblem+QString::number(designLightIcons())+QString::number(color.isValid());
    if (icons.size()>128) icons.clear();
    if (!icons.contains(id)) {
        QIcon icon;
        for (const int side : {16,22,32,48,64,96})
            icon.addPixmap(designFolderPixmap(color,{side,side},1.,emblem));
        icons.insert(id,icon);
    }
    return icons.value(id);
}

static bool designSetFolderAppearance(const QList<QUrl> &folders, const QColor &color, const QString &emblem)
{
    if (folders.isEmpty() || (!emblem.isEmpty() && !designEmblems.contains(emblem))) return false;
    const auto path = designConfigPath("dolphin-folder-colors.json");
    QLockFile lock(path + ".lock");
    if (!lock.tryLock(200)) return false;
    auto current = designDocument(path);
    if (!current) return false;
    auto &next = *current;
    for (const auto &folder : folders) {
        if (!folder.isLocalFile() || !QDir::isAbsolutePath(folder.toLocalFile())) return false;
        const auto key=QDir::cleanPath(folder.toLocalFile());
        if (color.isValid()) next.insert(key,color.name());
        else next.remove(key);
        if (!emblem.isEmpty()) next.insert("emblem:"+key,emblem);
        else next.remove("emblem:"+key);
    }
    if (!designWriteJson(path,next)) return false;
    designFolderColors()=next;
    for (auto *window : QApplication::topLevelWidgets()) {
        if (window->inherits("DolphinMainWindow"))
            QCoreApplication::postEvent(window,new QEvent(studioChangedEvent()));
    }
    return true;
}

static bool designSetFolderColor(const QUrl &folder, const QColor &color)
{
    return designSetFolderAppearance({folder},color,color.isValid()?designFolderEmblem(folder):QString());
}
