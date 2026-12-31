// Look up our private assets by logical name. Never change the desktop icon
// theme or use file names supplied by a directory listing as resource paths.
static QString designIconStyle()
{
    return designPreferences().value("iconStyle").toString("fluent");
}

static bool designLightIcons()
{
    return QApplication::palette().base().color().lightnessF() > .5;
}

class DesignIconEngine final : public QIconEngine
{
    QIcon full, small;
    const QIcon &variant(const QSize &s) const
    {
        return s.width() <= 32 && !small.isNull() ? small : full;
    }
public:
    DesignIconEngine(const QIcon &icon, const QIcon &compact) : full(icon), small(compact) {}
    QIconEngine *clone() const override { return new DesignIconEngine(full, small); }
    void paint(QPainter *p, const QRect &r, QIcon::Mode m, QIcon::State s) override
    {
        variant(r.size()).paint(p,r,Qt::AlignCenter,m,s);
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        return variant(size).pixmap(size,1.,mode,state);
    }
    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state, qreal dpr) override
    {
        return variant(size).pixmap(size,dpr,mode,state);
    }
};

static QIcon designArtwork(const QString &key, const QString &requested = {}, bool light = false)
{
    if (key.isEmpty()) return {};
    QString style = requested.isEmpty() ? designIconStyle() : requested;
    if (style == "classic") {
        static const QHash<QString, QString> names{
            {"pc","computer"}, {"drive","drive-harddisk"}, {"system","drive-harddisk"},
            {"usb","drive-removable-media-usb"}, {"server","network-server"}, {"phone","phone"},
            {"trash","user-trash"}, {"network","network-workgroup"}, {"folder","folder"},
            {"desktop","folder-desktop"}, {"home","user-home"}, {"downloads","folder-download"},
            {"docs","folder-documents"}, {"images","folder-pictures"}, {"music","folder-music"},
            {"videos","folder-videos"}, {"pdf","application-pdf"}, {"docx","x-office-document"},
            {"xlsx","x-office-spreadsheet"}, {"zip","application-zip"}, {"txt","text-x-generic"}};
        return names.contains(key) ? QIcon::fromTheme(names.value(key)) : QIcon();
    }
    const bool symbolic = style == "symbols";
    if (!symbolic && style != "minimal" && style != "fluent") return {};
    if (style != "fluent" && (requested.isEmpty() ? designLightIcons() : light))
        style += "-light";
    static const auto root = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
        QStringLiteral("icons/DolphinColorIcons/design"), QStandardPaths::LocateDirectory);
    if (root.isEmpty()) return {};
    static QHash<QString,QIcon> cache;
    const auto id = style + '/' + key;
    if (const auto it = cache.constFind(id); it != cache.cend()) return *it;
    if (key.contains('/') || key.contains("..")) return {};
    const auto path = root + '/' + id;
    QIcon result;
    if (QFileInfo::exists(path + ".svg")) {
        const QIcon icon(path + ".svg");
        result = symbolic ? icon : QIcon(new DesignIconEngine(icon,QIcon(path + "-small.svg")));
    }
    cache.insert(id,result);
    return result;
}

static QIcon designSymbol(const QString &name, const QIcon &fallback)
{
    if (designIconStyle()=="classic") return fallback;
    const auto icon=designArtwork(name,"symbols",designLightIcons());
    return icon.isNull() ? fallback : icon;
}

// No stat, MIME sniffing or content reads during a paint. Retain the native
// icon for application launchers, special entries and unsupported formats.
static QIcon designFileIcon(const QString &name, const QString &iconName = {})
{
    if (designIconStyle()=="classic" || iconName.startsWith('/') || name.endsWith(".desktop",Qt::CaseInsensitive))
        return {};
    static const auto types = [] {
        QHash<QString,QString> map;
        for (const auto &group : {
            "pdf", "docx doc docm", "odt ott", "txt log nfo rtf", "xlsx xls xlsm", "ods ots", "csv tsv",
            "pptx ppt pps ppsx", "odp otp", "md markdown", "xml xsl", "json jsonc", "html htm", "css scss sass",
            "py pyw", "js jsx mjs cjs", "sh bash zsh fish", "cpp cc cxx h hpp", "c",
            "code rs go java kt php rb lua toml ini yaml yml sql tsx", "tar tbz tgz gz xz bz2 zst",
            "zip", "archive rar 7z iso", "deb", "rpm", "appimage", "exe msi", "font ttf otf woff woff2",
            "mp4 m4v", "video mkv mov avi webm mpg mpeg", "mp3", "audio flac m4a ogg wav aac opus",
            "jpg jpeg", "svg svgz", "webp", "png", "gif", "image bmp tiff tif heic avif raw"})
        {
            const auto extensions = QString::fromLatin1(group).split(' ');
            for (const auto &ext : extensions) map.insert(ext,extensions.first());
        }
        return map;
    }();
    const int dot = name.lastIndexOf('.');
    if (dot>0 && dot+12>=name.size()) {
        const auto key = types.value(name.mid(dot+1).toLower());
        if (!key.isEmpty()) return designArtwork(key);
    }
    static const QHash<QString,QString> generic{
        {"application-pdf","pdf"}, {"application-zip","zip"}, {"application-x-archive","archive"},
        {"text-x-generic","txt"}, {"text-markdown","md"}, {"x-office-document","document"},
        {"x-office-presentation","presentation"}, {"x-office-spreadsheet","sheet"},
        {"package-x-generic","package"}, {"application-octet-stream","generic"},
        {"image-x-generic","image"}, {"video-x-generic","video"}, {"audio-x-generic","audio"}};
    return designArtwork(generic.value(iconName));
}

static QString designPlaceKey(const QString &native)
{
    static const QHash<QString,QString> keys{
        {"user-home","home"}, {"folder-home","home"}, {"folder-desktop","desktop"},
        {"folder-documents","docs"}, {"folder-download","downloads"}, {"folder-downloads","downloads"},
        {"folder-pictures","images"}, {"folder-music","music"}, {"folder-videos","videos"},
        {"user-trash","trash"}, {"user-trash-full","trash"}, {"network-workgroup","network"},
        {"network-server","server"}, {"folder-remote","network"}, {"folder","folder"},
        {"inode-directory","folder"}};
    return keys.value(native);
}
