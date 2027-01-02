// Paint the sample rather than embedding another file view or opening a path.
static QString studioKit()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/dolphin-design-kit";
}
static QIcon designBrand()
{
    const auto logo = studioKit() + "/resources/manager-icon.svg";
    return QFileInfo::exists(logo) ? QIcon(logo) : dolphinSidebarComputerIcon();
}

static QIcon studioCommandIcon(const DesignCommand &tool, const QString &style, bool light)
{
    const QString key = QString::fromLatin1(tool.id);
    if (style!="classic") {
        const auto icon=designArtwork(key=="trash" ? QStringLiteral("delete") : key,"symbols",light);
        if (!icon.isNull()) return icon;
    }
    return key=="design" ? designBrand() : QIcon::fromTheme(tool.icon);
}

// Organize is a conditional folder action, not an item in the saved
// tool order. Mirror its live placement in both toolbar previews.
static constexpr DesignCommand studioOrganize{"organize","Organize","folder-new-symbolic"};
static QStringList studioToolbar(QStringList keys,bool organizer)
{
    if (organizer) {
        const auto i=keys.indexOf("design");
        keys.insert(i>=0 ? i : keys.size()-int(keys.endsWith("preview")),QStringLiteral("organize"));
    }
    return keys;
}

// A high-DPI 1080x702 icon alone can occupy most of Qt's process-wide
// pixmap cache. Keep one banner and four small previews for this dialog
// instead. Reading at the target resolution also avoids an extra DPR scale.
class StudioArtwork
{
public:
    const QPixmap &image(int index, bool banner = false)
    {
        if (banner && index != bannerIndex) {
            bannerIndex = index;
            large = read(index, QSize(1080,702));
            if (!large.isNull() && !small[index])
                small[index] = large.scaled(360,234,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        }
        if (banner) return large;
        if (!small[index]) small[index] = read(index,QSize(360,234));
        return *small[index];
    }

private:
    int bannerIndex = -1;
    QPixmap large;
    std::array<std::optional<QPixmap>, std::size(studioSchemes)> small;

    static QPixmap read(int index, const QSize &pixels)
    {
        const auto name = QString::fromLatin1(studioSchemes[index].image) + ".svg";
        auto path = studioKit() + "/resources/module/" + name;
        if (!QFileInfo::exists(path)) {
            auto dir = QFileInfo(qEnvironmentVariable("DOLPHIN_DESIGN_TRANSLATIONS")).absoluteDir();
            if (dir.dirName()=="i18n") { dir.cdUp(); dir.cd("module"); }
            path = dir.filePath(name);
        }
        if (!QFileInfo::exists(path)) return {};
        QImageReader reader(path, "svg");
        reader.setScaledSize(pixels);
        auto raster = reader.read();
        if (raster.isNull()) return QIcon(path).pixmap(pixels,1.);
        return QPixmap::fromImage(std::move(raster));
    }
};

class DesignScene final : public QPushButton
{
public:
    DesignScene(StudioArtwork &art, int index, bool banner, QWidget *parent)
        : QPushButton(parent), hero(banner), theme(index), artwork(art)
    {
        setAutoDefault(false);
        setCursor(Qt::PointingHandCursor);
        setCheckable(!hero);
        setFixedHeight(hero ? 172 : 112);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setAccessibleName(hero ? label("Customize") : label(studioSchemes[index].name));
        setToolTip(accessibleName());
    }
    bool hero;
    int theme;
    QColor tint;
    QSize minimumSizeHint() const override { return {85, height()}; }
private:
    StudioArtwork &artwork;
    // Reuse the finished illustration across animation frames and page changes.
    // Only one surface per button, replaced on resize or visual changes.
    struct RenderState {
        QSize size;
        qreal dpr;
        int theme;
        QColor tint, paper, text;
        QFont font;
        QString icons, iconStyle;
        int gridSize;
        bool previews;
        bool focus, hover, checked, unified, organizer;
        QJsonValue tools;
        bool operator==(const RenderState &) const = default;
    };
    std::optional<RenderState> painted;
    QPixmap surface;

    void paintEvent(QPaintEvent *) override
    {
        const RenderState state{size(),devicePixelRatioF(),theme,tint,palette().window().color(),
                                palette().windowText().color(),font(),QIcon::themeName(),
                                designIconStyle(),
                                designPreferences().value("gridIconSize").toInt(),designFlag("folderPreviews"),hasFocus(),
                                underMouse(),isChecked(),designFlag("unifiedHeader",false),designFlag("organizer"),
                                designPreferences().value("tools")};
        QPainter target(this);
        if (painted != state) {
            surface = QPixmap(state.size * state.dpr);
            if (surface.isNull()) {
                painted.reset();
                drawScene(target,state);
                return;
            }
            surface.setDevicePixelRatio(state.dpr);
            surface.fill(Qt::transparent);
            QPainter layer(&surface);
            drawScene(layer,state);
            painted = state;
        }
        target.drawPixmap(0,0,surface);
    }

    void drawScene(QPainter &p, const RenderState &state)
    {
        const auto &scheme = studioSchemes[theme];
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        auto color = tint.isValid() ? tint : QColor(scheme.accent);
        const auto paper = palette().window().color(), text = palette().windowText().color();
        const auto accent = designReadableAccent(color, paper, text);
        const auto bounds = QRectF(rect()).adjusted(1,1,-1,-1);
        const auto picture = hero ? bounds : bounds.adjusted(5,5,-5,-33);
        p.setPen((isChecked() || hasFocus()) ? QPen(accent,1.6) : QPen(dolphinMixColor(paper,text,.17)));
        p.setBrush(dolphinMixColor(paper,isChecked()?accent:text,underMouse()?.14:.07));
        p.drawRoundedRect(bounds,11,11);
        QPainterPath clip;
        clip.addRoundedRect(picture,hero?11:7,hero?11:7);
        p.save();
        p.setClipPath(clip);
        const auto &image = artwork.image(theme,hero);
        QLinearGradient sky(picture.topLeft(), picture.bottomRight());
        sky.setColorAt(0,QColor(scheme.chrome));
        sky.setColorAt(1,color);
        p.fillRect(picture,sky);
        if (!image.isNull()) {
            const auto crop = picture.size().scaled(image.size(),Qt::KeepAspectRatio);
            p.drawPixmap(picture,image,QRectF((image.width()-crop.width())/2,(image.height()-crop.height())/2,crop.width(),crop.height()));
        }
        if (hero) {
            QLinearGradient shade(picture.topLeft(),picture.topRight());
            shade.setColorAt(0,QColor(12,19,40,228));
            shade.setColorAt(.7,QColor(12,19,40,12));
            p.fillRect(picture,shade);
            p.setPen(Qt::white);
            QFont f = font();
            f.setPixelSize(13); p.setFont(f);
            p.drawText(27,42,label(theme==3?"Light":"Dark"));
            f.setPixelSize(qBound(17,width()/24,29));f.setWeight(QFont::DemiBold);p.setFont(f);
            p.drawText(26,78,label(scheme.name));
            p.setPen(QColor(255,255,255,120));p.setBrush(QColor(21,28,50,underMouse()?235:160));
            p.drawRoundedRect(QRect(26,99,141,34),8,8);
            f.setPixelSize(13);p.setFont(f);p.setPen(Qt::white);
            p.drawText(QRect(26,99,141,34),Qt::AlignCenter,label("Customize")+"  ›");
        }
        qreal w = hero ? qMin(width()*.51,282.) : qMin(152.,picture.width()*.81);
        p.translate(hero?width()-w-25:picture.center().x()-w/2,hero?16:18);
        p.scale(w/320.,w/320.);
        QColor base(scheme.paper), bar(scheme.chrome), ink(theme==3?Qt::black:Qt::white);
        p.setPen(Qt::NoPen);p.setBrush(base);p.drawRoundedRect(QRect(0,0,320,225),10,10);
        QPainterPath windowClip;
        windowClip.addRoundedRect(QRectF(0,0,320,225),10,10);
        p.setClipPath(windowClip,Qt::IntersectClip);
        p.setBrush(bar);p.drawRoundedRect(QRect(0,0,320,63),9,9);
        p.setBrush(dolphinMixColor(bar,ink,.12));p.drawRoundedRect(QRect(7,5,103,21),5,5);
        p.drawRoundedRect(QRect(42,32,266,21),4,4);

        auto f = font();f.setPixelSize(10);p.setFont(f);p.setPen(ink);
        p.drawText(14,19,label("Documents")+"    ×");p.drawText(260,18,"–    □    ×");
        p.drawText(11,46,"‹   ›       "+label("Home")+"   ›   "+label("Documents"));
        if (theme==0 || designFlag("unifiedHeader",false)) {
            p.fillRect(QRect(0,57,320,22),bar);
            int x=10;
            const auto &settings = designPreferences();
            const auto keys=studioToolbar(settings.contains("tools")?settings["tools"].toVariant().toStringList():designTools(),state.organizer);
            for (auto k:keys) {
                if (x>305) break;
                if (k=="organize") {
                    studioCommandIcon(studioOrganize,state.iconStyle,theme==3).paint(&p,x,60,14,14);
                    x+=qMin(31,296/qMax(1,int(keys.size())));
                    continue;
                }
                for (const auto &tool:designCommands)
                    if (k==QLatin1String(tool.id)) {
                        studioCommandIcon(tool,state.iconStyle,theme==3).paint(&p,x,60,14,14);
                        x+=qMin(31,296/qMax(1,int(keys.size())));
                    }
            }
            p.translate(0,17);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(dolphinMixColor(base,ink,.045));p.drawRect(QRect(0,62,91,180));
        p.setBrush(dolphinMixColor(base,color,.35));p.drawRoundedRect(QRect(4,91,83,21),4,4);
        p.drawRoundedRect(QRect(176,71,58,48),5,5);
        p.setPen(ink);
        const char *places[] = {"This PC","Documents","Pictures","Music"};
        const char *icons[] = {"pc","docs","images","music"};
        const auto art = [&](const char *key) { return designArtwork(key,state.iconStyle,theme==3); };
        for (int i=0;i<4;++i) {
            art(icons[i]).paint(&p,9,71+i*24,13,13);
            p.drawText(26,81+i*24,label(places[i]));
        }
        const char *names[] = {"Archives","Projects","Pictures"};
        const int edge = state.gridSize ? 16 + state.gridSize/8 : 24;
        for (int i=0;i<3;++i) {
            art(i?icons[i]:"folder").paint(&p,134+i*71-edge/2,87-edge/2,edge,edge);
            p.drawText(QRect(99+i*71,103,70,16),Qt::AlignCenter,label(names[i]));
        }
        art("pdf").paint(&p,134-edge/2,137-edge/2,edge,edge);
        art("docx").paint(&p,205-edge/2,137-edge/2,edge,edge);
        if (state.previews && !artwork.image(2).isNull())
            p.drawPixmap(QRect(256,124,40,26),artwork.image(2));
        else
            art("images").paint(&p,276-edge/2,137-edge/2,edge,edge);
        p.restore();
        if (!hero) {
            p.setPen(text);
            const auto title = label(scheme.name);
            p.drawText(10,height()-12,fontMetrics().elidedText(title,Qt::ElideRight,width()-34));
            if (isChecked()) {
                p.setBrush(accent);p.setPen(Qt::NoPen);p.drawEllipse(QPoint(width()-17,height()-17),8,8);
                p.setPen(QPen(paper,1.7));
                p.drawPolyline(QPolygon{QPoint(width()-21,height()-17),QPoint(width()-18,height()-14),QPoint(width()-13,height()-20)});
            }
        }
    }
};

// Two cycles, timed by the same clock as the corresponding native control.
// Synthetic contents keep every preview independent of files and connected media.
class StudioMotionSample final : public QWidget
{
    QString key;
    QVariantAnimation clock;
    qreal t=0;
public:
    StudioMotionSample(QWidget *parent,const DesignEffect &effect) : QWidget(parent),key(effect.key)
    {
        setFixedSize(442,204);
        const int ms=dolphinDuration(effect.milliseconds);
        const int cycle=2*ms+1170;
        clock.setDuration(cycle);
        clock.setLoopCount(2);
        clock.setKeyValues({{0,0.},{250./cycle,0.},{(250.+ms)/cycle,1.},
                            {(950.+ms)/cycle,1.},{(950.+2*ms)/cycle,0.},{1,0.}});
        connect(&clock,&QVariantAnimation::valueChanged,this,[this](const QVariant &v){
            const qreal f=1.-v.toReal();
            t=1.-f*f*f;
            update();
        });
    }
    void replay() {clock.stop();clock.start();}
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool dark=palette().base().color().lightnessF()<.5;
        const auto base=dolphinMixColor(palette().base().color(),dark?QColor("#fafafa"):QColor("#202530"),key=="fxTheme"?t:0.);
        auto text=dolphinMixColor(palette().text().color(),dark?QColor("#16191d"):QColor("#fafafa"),key=="fxTheme"?t:0.);
        auto panel=dolphinMixColor(base,text,.075);
        auto selected=dolphinMixColor(base,palette().link().color(),.34);
        const auto tile=[&](QRect box,QColor fill,QString caption={},const QIcon &icon={}){
            p.setPen(Qt::NoPen);p.setBrush(fill);p.drawRoundedRect(box,7,7);
            p.setPen(text);
            if (!icon.isNull()) icon.paint(&p,box.left()+9,box.center().y()-10,21,21);
            p.drawText(box.adjusted(icon.isNull()?11:38,0,-5,0),Qt::AlignVCenter|Qt::AlignLeft,caption);
        };
        const auto art=[&](const char *key) { return designArtwork(key,designIconStyle(),base.lightnessF()>.5); };
        p.fillRect(rect(),base);
        p.fillRect(0,0,442,43,panel);
        tile({7+qRound(key=="fxTabs"?151*t:0),6,148,33},selected);
        tile({7,6,148,33},Qt::transparent,label("Documents"),art("docs"));
        tile({158,6,145,33},Qt::transparent,label("Pictures"),art("images"));
        p.fillRect(0,43,139,161,panel);
        int delta=key=="fxSection"?qRound(43*t):0;
        tile({6,52+delta,126,39},selected,label("This PC"),art("pc"));
        tile({6,95-delta,126,39},Qt::transparent,label("Music"),art("music"));
        p.save();
        if(key=="fxFolder"){p.setOpacity(.24+t*.76);p.translate(10*(1.-t),0);}
        tile({153,56,272,40},key=="fxHover"?dolphinMixColor(base,selected,t):base,label("Projects"),art("folder"));
        tile({153,100,272,40},Qt::transparent,label("Archives"),art("folder"));
        if(key=="fxUsb") {
            p.setOpacity(t);
            tile({153,145+qRound(10*(1.-t)),272,40},panel,"USB",art("usb"));
        }
        p.restore();
        if(key=="fxMenu") {
            p.setOpacity(t);
            tile({232,76+qRound((1.-t)*5),163,90},panel);
            tile({236,80,155,40},Qt::transparent,label("Copy"),designSymbol("copy",QIcon::fromTheme("edit-copy")));
            tile({236,120,155,40},Qt::transparent,label("Rename"),designSymbol("rename",QIcon::fromTheme("edit-rename")));
        }
        if(key=="fxBasket") {
            tile({260,155,165,36},dolphinMixColor(panel,selected,t),label("Collection")+"  "+QString::number(t>.5),collectionSymbol());
            p.setOpacity(1.-t);
            art("docs").paint(&p,180+qRound(150*t),60+qRound(95*t),30,30);
        }
        if(key=="fxPanel") {
            p.translate((1.-t)*158,0);
            tile({284,48,154,152},panel);
            tile({286,55,150,38},Qt::transparent,label("Preview"),designSymbol("preview",QIcon::fromTheme("document-preview")));
            art("images").paint(&p,328,105,67,67);
        }
    }
};
