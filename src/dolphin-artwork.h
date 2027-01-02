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

// Only the two compact action rows use this palette. Keep the main toolbar,
// system actions and the user's desktop icon theme independent.
static bool coloredQuickActions()
{
    return designIconStyle()=="fluent" && designFlag("quickActionColors");
}

enum class QuickGlyph { Cut, Copy, Paste, Rename, Trash, Collection, Collect };

static QColor quickInk(QuickGlyph glyph, bool light)
{
    switch (glyph) {
    case QuickGlyph::Collection:
    case QuickGlyph::Collect: return light ? QColor("#7051c9") : QColor("#bdacff");
    case QuickGlyph::Cut:    return light ? QColor("#7142ba") : QColor("#c5a5ff");
    case QuickGlyph::Copy:   return light ? QColor("#135fb4") : QColor("#7abdff");
    case QuickGlyph::Paste:  return light ? QColor("#007563") : QColor("#62d9bc");
    case QuickGlyph::Rename: return light ? QColor("#935405") : QColor("#ffca70");
    case QuickGlyph::Trash:  return light ? QColor("#bf3444") : QColor("#ff8995");
    }
    return {};
}

// Draw once at the requested scale, including fractional Wayland scales.
// Both sizes use the same silhouettes and subdued fill behind each stroke.
class QuickGlyphEngine final : public QIconEngine
{
    const QuickGlyph glyph;
    const bool light, colored;
public:
    QuickGlyphEngine(QuickGlyph glyph, bool light, bool colored) : glyph(glyph), light(light), colored(colored) {}
    QIconEngine *clone() const override { return new QuickGlyphEngine(glyph,light,colored); }

    void paint(QPainter *p, const QRect &box, QIcon::Mode mode, QIcon::State) override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const auto side=qMin(box.width(),box.height());
        p->translate(box.x()+(box.width()-side)*.5,box.y()+(box.height()-side)*.5);
        p->scale(side/20.,side/20.);
        const auto ink=mode==QIcon::Disabled ? (light?QColor("#9599a3"):QColor("#767d8b")) :
            colored ? quickInk(glyph,light) : (light?QColor("#313844"):QColor("#e4e9f2"));
        QColor wash=ink;
        wash.setAlpha(mode==QIcon::Disabled?15:light?33:47);
        p->setPen(QPen(ink,1.65,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p->setBrush(wash);
        const auto line=[p](double x,double y,double u,double v){p->drawLine(QLineF(x,y,u,v));};
        switch (glyph) {
        case QuickGlyph::Collection:
        case QuickGlyph::Collect: {
            // Stacked sheets seen from above distinguish Collect from Copy.
            // Draw the plus only while the selection can be added.
            const bool fluent = colored && mode != QIcon::Disabled;
            QPainterPath sheet;
            sheet.moveTo(1.9,6.1);
            sheet.lineTo(8.9,1.9);
            sheet.quadTo(10,1.25,11.1,1.9);
            sheet.lineTo(18.1,6.1);
            sheet.quadTo(19.65,7,18.1,7.9);
            sheet.lineTo(11.1,12.1);
            sheet.quadTo(10,12.75,8.9,12.1);
            sheet.lineTo(1.9,7.9);
            sheet.quadTo(.35,7,1.9,6.1);
            sheet.closeSubpath();
            QPainterPath bottom;
            bottom.moveTo(1.9,12.1);
            bottom.lineTo(8.9,16.3);
            bottom.quadTo(10,16.95,11.1,16.3);
            bottom.lineTo(18.1,12.1);
            if (fluent) {
                QLinearGradient depth(2,12,18,16);
                depth.setColorAt(0, light ? QColor("#5848bb") : QColor("#7ca4ff"));
                depth.setColorAt(1, light ? QColor("#8542c4") : QColor("#ab79f5"));
                p->strokePath(bottom, QPen(QBrush(depth), 2.8, Qt::SolidLine, Qt::RoundCap));
                QLinearGradient face(5,2,14,12);
                face.setColorAt(0,light ? QColor("#9669de") : QColor("#e6cbff"));
                face.setColorAt(1,ink);
                p->fillPath(sheet,face);
            } else {
                p->strokePath(bottom,p->pen());
                p->drawPath(sheet);
            }
            if (glyph == QuickGlyph::Collect) {
                if (fluent)
                    p->setPen(QPen(light ? Qt::white : QColor("#302451"),1.7,Qt::SolidLine,Qt::RoundCap));
                line(7.7,7,12.3,7);
                line(10,4.7,10,9.3);
            }
            break;
        }
        case QuickGlyph::Cut:
            p->drawEllipse(QPointF(5,5),2.65,2.65);
            p->drawEllipse(QPointF(5,15),2.65,2.65);
            line(7,6.8,17.4,17);
            line(7,13.2,17.4,3);
            break;
        case QuickGlyph::Copy: {
            QPainterPath back;
            back.moveTo(4,13.6);back.quadTo(2.5,13,2.5,11.4);
            back.lineTo(2.5,4.7);back.quadTo(2.5,2.5,4.7,2.5);
            back.lineTo(11.4,2.5);back.quadTo(13,2.5,13.6,4);
            p->strokePath(back,p->pen());
            p->drawRoundedRect(QRectF(6.5,6.5,11,11),2.2,2.2);
            break;
        }
        case QuickGlyph::Paste:
            p->drawRoundedRect(QRectF(3.5,4,13,13.8),2.1,2.1);
            line(7,10,13,10);
            line(7,13.4,11.5,13.4);
            p->setBrush(ink);
            p->drawRoundedRect(QRectF(7,2,6,3.8),1.2,1.2);
            break;
        case QuickGlyph::Rename:
            p->drawRoundedRect(QRectF(2,5.5,16,9),1.6,1.6);
            line(10,2.5,10,17.5);
            line(7.7,2.5,12.3,2.5);
            line(7.7,17.5,12.3,17.5);
            break;
        case QuickGlyph::Trash: {
            QPainterPath bin;
            bin.moveTo(4,5.5);bin.lineTo(4.9,15.8);bin.quadTo(5,17.5,6.8,17.5);
            bin.lineTo(13.2,17.5);bin.quadTo(15,17.5,15.1,15.8);bin.lineTo(16,5.5);
            p->drawPath(bin);
            line(2.5,5.4,17.5,5.4);
            line(7.6,2.5,12.4,2.5);
            line(8,8.7,8.25,14);
            line(12,8.7,11.75,14);
            break;
        }
        }
        p->restore();
    }
    QPixmap pixmap(const QSize &size,QIcon::Mode mode,QIcon::State state) override
    {
        QPixmap icon(size);
        icon.fill(Qt::transparent);
        QPainter painter(&icon);
        paint(&painter,icon.rect(),mode,state);
        return icon;
    }
    QPixmap scaledPixmap(const QSize &size,QIcon::Mode mode,QIcon::State state,qreal scale) override
    {
        auto result=pixmap(size*scale,mode,state);
        result.setDevicePixelRatio(scale);
        return result;
    }
};

static QIcon quickSymbol(QuickGlyph glyph, const QIcon &fallback)
{
    const bool fluent=designIconStyle()=="fluent";
    // The collection is specific to Dolphin Design and has no KDE equivalent.
    if (!fluent && glyph!=QuickGlyph::Collection && glyph!=QuickGlyph::Collect) return fallback;
    const bool colored=fluent && designFlag("quickActionColors");
    const bool light=designLightIcons();
    static QHash<int,QIcon> icons;
    const int key=4*static_cast<int>(glyph)+2*int(light)+int(colored);
    if (const auto it=icons.constFind(key);it!=icons.cend()) return *it;
    return *icons.insert(key,QIcon(new QuickGlyphEngine(glyph,light,colored)));
}

static QIcon collectionSymbol(bool add = false)
{
    return quickSymbol(add ? QuickGlyph::Collect : QuickGlyph::Collection, {});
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
