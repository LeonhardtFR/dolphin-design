#include "dolphin-studio-options.h"

// Store only the design's preferences. Never export recent paths, credentials,
// bookmarks or the native Dolphin configuration in a shareable preset.
struct DesignToggle { const char *key; const char *title; };
constexpr DesignToggle designToggles[] = {
    {"tabs", "Pinned tabs and groups"}, {"recents", "Recent folders"},
    {"search", "Filtered search and batch actions"}, {"quickLook", "Quick Look with Space"},
    {"pdf", "Interactive PDF preview"}, {"images", "Image inspector"},
    {"folderColors", "Custom folder colors"}, {"swipe", "Swipe through history"},
    {"durations", "Video duration badges"}, {"animations", "Interface animations"}
};

QString designConfigPath(const char *file)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QLatin1Char('/') + QString::fromLatin1(file);
}

QJsonObject designReadJson(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024)
        return {};
    return QJsonDocument::fromJson(file.read(1024 * 1024 + 1)).object();
}

bool designWriteJson(const QString &path, const QJsonObject &obj)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QSaveFile file(path);
    const auto data = QJsonDocument(obj).toJson();
    return data.size() <= 1024 * 1024 && file.open(QIODevice::WriteOnly)
        && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        && file.write(data) == data.size() && file.commit();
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
    settings.insert("fileSizeFormat", "auto");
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

// Cache painted icons by color and display resolution, never by file contents.
QPixmap designFolderPixmap(QColor color, QSize size, qreal scale)
{
    static QCache<QString, QPixmap> cache(4096);
    const auto key = color.name() + QStringLiteral("/%1/%2/%3").arg(size.width()).arg(size.height()).arg(scale);
    if (const auto *icon = cache.object(key))
        return *icon;
    QPixmap result(size);
    result.setDevicePixelRatio(scale);
    result.fill(Qt::transparent);
    QPainter p(&result);
    p.setRenderHint(QPainter::Antialiasing);
    const auto logical = result.deviceIndependentSize();
    const auto side = qMin(logical.width(), logical.height());
    p.translate((logical.width() - side) / 2., (logical.height() - side) / 2.);
    p.scale(side / 64., side / 64.);
    QPainterPath back;
    back.moveTo(6, 32);
    back.lineTo(6, 16);
    back.quadTo(6, 9, 13, 9);
    back.lineTo(26, 9);
    back.cubicTo(32, 9, 32, 15, 36, 15);
    back.lineTo(51, 15);
    back.quadTo(58, 15, 58, 23);
    back.lineTo(58, 32);
    back.closeSubpath();
    p.fillPath(back, color.darker(142));
    QLinearGradient cover(0, 20, 0, 54);
    cover.setColorAt(0, dolphinMixColor(color, Qt::white, .31));
    cover.setColorAt(1, color);
    p.setBrush(cover);
    p.setPen(QPen(QColor(128, 128, 128, 90), .8));
    p.drawRoundedRect(QRectF(5, 20, 54, 34), 7, 7);
    p.end();
    cache.insert(key, new QPixmap(result), qMax(1, size.width() * size.height() / 256));
    return result;
}

QIcon designFolderIcon(const QColor &color)
{
    static QHash<QRgb, QIcon> icons;
    if (icons.size() > 128)
        icons.clear();
    if (!icons.contains(color.rgb())) {
        QIcon icon;
        for (const int side : {16, 22, 32, 48, 64, 96})
            icon.addPixmap(designFolderPixmap(color, {side, side}, 1.));
        icons.insert(color.rgb(), icon);
    }
    return icons.value(color.rgb());
}

bool designSetFolderColor(const QUrl &folder, const QColor &color)
{
    if (!folder.isLocalFile() || !QDir::isAbsolutePath(folder.toLocalFile()))
        return false;
    const auto path = designConfigPath("dolphin-folder-colors.json");
    QLockFile lock(path + ".lock");
    if (!lock.tryLock(200))
        return false;
    auto next = designReadJson(path);
    const auto key = QDir::cleanPath(folder.toLocalFile());
    if (color.isValid())
        next.insert(key, color.name());
    else
        next.remove(key);
    if (!designWriteJson(path, next))
        return false;
    designFolderColors() = next;
    for (auto *window : QApplication::topLevelWidgets()) {
        for (auto *view : window->findChildren<QGraphicsView *>())
            view->viewport()->update();
        window->update();
    }
    return true;
}
