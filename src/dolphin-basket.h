// SPDX-License-Identifier: GPL-2.0-or-later
// Window-scoped references only. The clipboard, filesystem and profile remain
// untouched until a user explicitly starts a copy, move or archive operation.
namespace BasketUI {
using Urls = QList<QUrl>;

// Dolphin's item view can accept ShortcutOverride before a window QShortcut
// gets a chance to fire. Claim only this chord inside a live file selection.
// Keep ordinary Space, text entry, dialogs and other windows entirely native.
class Keys final : public QObject
{
    QWidget *const owner;
    std::function<bool(QWidget *,bool)> handle;
public:
    Keys(QObject *parent,QWidget *owner,std::function<bool(QWidget *,bool)> handler)
        :QObject(parent),owner(owner),handle(std::move(handler))
    {
        setObjectName("DolphinBasketShortcut");
        qApp->installEventFilter(this);
    }
protected:
    bool eventFilter(QObject *watched,QEvent *event) override
    {
        if (event->type()!=QEvent::KeyPress && event->type()!=QEvent::ShortcutOverride) return false;
        auto *key=static_cast<QKeyEvent *>(event);
        if (key->modifiers()==Qt::NoModifier && key->key()!=Qt::Key_Pause &&
            (key->key()<Qt::Key_F13 || key->key()>Qt::Key_F24)) return false;
        auto *focus=QApplication::focusWidget();
        auto *receiver=qobject_cast<QWidget *>(watched);
        if (!focus || !receiver || focus->window()!=owner || receiver->window()!=owner ||
            (receiver!=focus && !focus->isAncestorOf(receiver)) || !focus->isVisible() ||
            QApplication::activeModalWidget() || QApplication::activePopupWidget() ||
            qobject_cast<QLineEdit *>(focus) || qobject_cast<QPlainTextEdit *>(focus) ||
            qobject_cast<QTextEdit *>(focus) || qobject_cast<QKeySequenceEdit *>(focus)) return false;
        const auto binding=designBasketShortcut();
        const auto pressed=key->keyCombination();
        if (binding.isEmpty() || (pressed!=binding[0] &&
            !(binding[0]==(Qt::SHIFT|Qt::Key_Space) && pressed==(Qt::ALT|Qt::Key_B)))) return false;
        if (auto *graphics=qobject_cast<QGraphicsView *>(focus);graphics && graphics->scene()) {
            auto *item=graphics->scene()->focusItem();
            if (item && item->flags().testFlag(QGraphicsItem::ItemIsFocusable) &&
                !dynamic_cast<QGraphicsWidget *>(item)) return false;
        }
        if (!handle(focus,event->type()==QEvent::KeyPress && !key->isAutoRepeat())) return false;
        event->accept();
        return true;
    }
};


QUrl normalized(const QUrl &input)
{
    static const QStringList schemes{"file","smb","sftp","ftp","fish","webdav","webdavs","mtp","afc","kdeconnect","nfs"};
    if (!input.isValid() || !schemes.contains(input.scheme()) || !input.path().startsWith('/')
        || input.hasQuery() || input.hasFragment() || input.path().contains(QChar::Null) || input.path().split('/').contains("..")
        || (input.isLocalFile() && !input.host().isEmpty()))
        return {};
    return input.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash | QUrl::RemovePassword);
}

QUrl parentOf(const QUrl &url)
{
    return url.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
}

QString displayPath(const QUrl &url)
{
    return url.toDisplayString(QUrl::PreferLocalFile | QUrl::RemoveUserInfo);
}

bool ancestorIn(const QSet<QUrl> &paths, QUrl url)
{
    for (;;) {
        const auto up = parentOf(url);
        if (!up.isValid() || up == url) return false;
        if (paths.contains(up)) return true;
        url = up;
    }
}

struct Entry {
    dev_t device = 0;
    ino_t inode = 0;
    qint64 bytes = 0;
    bool available = false, directory = false;
    static Entry inspect(const QUrl &url)
    {
        if (!url.isLocalFile()) return {0,0,0,true,false}; // Resolve through KIO when used.
        struct stat st {};
        if (::lstat(QFile::encodeName(url.toLocalFile()).constData(), &st)
            || !(S_ISREG(st.st_mode) || S_ISLNK(st.st_mode) || S_ISDIR(st.st_mode))) return {};
        return {st.st_dev,st.st_ino,st.st_size,true,S_ISDIR(st.st_mode)};
    }
};
using Entries = QHash<QUrl,Entry>;

// Don't traverse directories or query file metadata on the GUI thread.
struct Inspection {
    Entries entries;
    bool valid = true, recursive = false;
};

void inspect(QObject *owner, Urls urls, QUrl dest, Entries known, std::function<void(Inspection)> apply)
{
    auto *watcher = new QFutureWatcher<Inspection>(owner);
    QObject::connect(watcher, &QFutureWatcher<Inspection>::finished,owner,[watcher,apply] {
        watcher->deleteLater();
        if (!watcher->isCanceled()) apply(watcher->result());
    });
    QPromise<Inspection> promise;
    watcher->setFuture(promise.future());
    QThreadPool::globalInstance()->start([urls,dest,known,p=std::move(promise)]() mutable {
        p.start();
        Inspection out;
        QString real;
        if (dest.isLocalFile()) {
            const QFileInfo dir(dest.toLocalFile());
            real = dir.canonicalFilePath();
            if (real.isEmpty() || !dir.isDir()) out.valid = false;
        }
        for (const auto &url : urls) {
            const auto info = Entry::inspect(url);
            const auto old = known.value(url);
            // A previously missing local source is not proof of identity.
            // Require a fresh explicit add before acting on a replacement.
            if (!info.available || (!known.isEmpty() && (!old.available ||
                old.inode != info.inode || old.device != info.device))) out.valid = false;
            if (info.directory && !real.isEmpty()) {
                const auto path = QFileInfo(url.toLocalFile()).canonicalFilePath();
                if (path.isEmpty()) out.valid = false;
                else if (path == real || real.startsWith(path + '/')) out.recursive = true;
            }
            out.entries.insert(url,info);
        }
        p.addResult(std::move(out));
        p.finish();
    });
}

static QColor basketInk(const QPalette &pal)
{
    const auto bg=pal.window().color(), fg=pal.windowText().color();
    return designReadableAccent(bg.lightness()>145 ? QColor("#7042ae") : QColor("#c1a8ff"),bg,fg);
}

static QIcon folderArt(const QUrl &url)
{
    auto image=dolphinLocationIcon(url);
    if (image.isNull()) image=designArtwork("folder");
    return image.isNull() ? QIcon::fromTheme("folder") : image;
}

static QString folderName(const QUrl &url)
{
    if (url.isLocalFile() && url.toLocalFile()==QDir::homePath()) return label("Home");
    if (url.isLocalFile() && url.path()=="/") return "/";
    return url.fileName().isEmpty() ? url.host() : url.fileName();
}

static QFont smallFont(QFont f)
{
    if (f.pointSizeF()>0) f.setPointSizeF(qMax(8.,f.pointSizeF()*.925));
    else if (f.pixelSize()>0) f.setPixelSize(qMax(11,f.pixelSize()-1));
    return f;
}

// Keep native focus, accessible names, shortcuts and button states. Draw the
// glyphs independently of the desktop style, as in the transfer surface.
class Action final : public QPushButton {
public:
    enum Kind { Link, Add, Copy, Move, Archive, Quick };
    Action(QWidget *parent,Kind kind,const char *name,const QString &caption)
        :QPushButton(caption,parent),kind(kind),hover(this,115,[this](qreal){update();})
    {
        setObjectName(QLatin1String(name));
        setAutoDefault(false);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(kind==Link||kind==Quick ? QSizePolicy::Maximum : QSizePolicy::Ignored,QSizePolicy::Fixed);
        setFixedHeight(kind==Link || kind==Quick ? 29 : qMax(36,fontMetrics().height()+12));
    }
    QFont captionFont() const
    {
        auto f=smallFont(font());
        if (kind!=Link) f.setWeight(kind==Copy ? QFont::DemiBold : QFont::Medium);
        return f;
    }
    QSize sizeHint() const override
    {
        return {QFontMetrics(captionFont()).horizontalAdvance(text())+(kind==Link?14:42),height()};
    }
    QSize minimumSizeHint() const override { return {kind==Quick?sizeHint().width():32,height()}; }
protected:
    void enterEvent(QEnterEvent *e) override { QPushButton::enterEvent(e);hover.move(1.,designFlag("fxBasket")); }
    void leaveEvent(QEvent *e) override { QPushButton::leaveEvent(e);hover.move(0.,designFlag("fxBasket")); }
    void hideEvent(QHideEvent *e) override { QPushButton::hideEvent(e);hover.move(0.,false); }
    void paintEvent(QPaintEvent *) override
    {
        const auto pal=palette();
        const auto bg=pal.window().color(), fg=pal.windowText().color(), accent=basketInk(pal);
        const auto link=designReadableAccent(pal.link().color(),bg,fg);
        const bool primary=kind==Copy, flat=kind==Link, colored=kind==Quick || kind==Add;
        const auto shine=primary || colored ? accent : fg;
        const auto ink=primary ? (accent.lightness()>145 ? QColor("#17152a") : QColor(Qt::white))
                     : flat ? link : colored ? accent : fg;
        const qreal level=isDown()?1.:hover.value()*.65;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (!isEnabled()) p.setOpacity(.48);
        p.setPen(hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange) ? QPen(link,1.5) : QPen(Qt::NoPen));
        if (flat && !level) p.setBrush(Qt::NoBrush);
        else p.setBrush(primary ? dolphinMixColor(accent,bg,.16*level)
                              : dolphinMixColor(bg,shine,(colored?.15:flat?0.:.07)+.12*level));
        p.drawRoundedRect(QRectF(rect()).adjusted(.75,.75,-.75,-.75),8,8);
        p.setFont(captionFont());
        const auto fm=p.fontMetrics();
        const int space=flat?0:22;
        const auto caption=fm.elidedText(text(),Qt::ElideRight,qMax(0,width()-space-10));
        const int left=(width()-fm.horizontalAdvance(caption)-space)/2;
        p.setPen(ink);
        p.drawText(QRect(left+space,0,width()-left-space,height()),Qt::AlignVCenter|Qt::AlignLeft|Qt::TextSingleLine,caption);
        if (flat) return;
        p.translate(left+8,height()/2.);
        const auto detail=kind==Move ? QColor(bg.lightness()>145?"#0b7963":"#53d4b8")
                         :kind==Archive ? QColor(bg.lightness()>145?"#94590a":"#f2c67b") : ink;
        p.setPen(QPen(detail,1.4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        switch (kind) {
        case Move:
            p.drawLine(-6,-3,-2,-3); p.drawLine(-6,3,-2,3);
            p.drawPolyline(QPolygonF{{2,-4},{6,0},{2,4}}); p.drawLine(-6,0,6,0);
            break;
        case Archive:
            p.drawRoundedRect(QRectF(-6.5,-5.5,13,3.5),.8,.8);
            p.drawPolyline(QPolygonF{{-5,-2},{-5,5},{5,5},{5,-2}}); p.drawLine(-1,1,1,1);
            break;
        case Add: collectionSymbol(true).paint(&p,QRect(-9,-9,18,18)); break;
        case Quick: case Copy:
            p.drawRoundedRect(QRectF(-3,-3,9,10),1.6,1.6);
            p.drawPolyline(QPolygonF{{-5,3},{-6,3},{-6,-6},{3,-6},{3,-5}});
            break;
        case Link: break;
        }
    }
private:
    Kind kind;
    DolphinTransition hover;
};

class Badge final : public QAbstractButton {
    int count = 0;
    bool hot = false, opened = false;
    DolphinTransition glow,hover;
    void highlight(bool on)
    {
        hot = on;
        glow.move(on ? 1. : 0., designFlag("fxBasket"));
    }
public:
    static bool accepts(QDropEvent *e)
    {
        // Never tell an external drag source that we moved or consumed its data.
        if (!e->possibleActions().testFlag(Qt::CopyAction) || !e->mimeData()->hasUrls()) return false;
        for (const auto &url : e->mimeData()->urls())
            if (normalized(url).fileName().isEmpty()) return false;
        return true;
    }
    std::function<void(const Urls &)> collect;
    explicit Badge(QWidget *footer) : QAbstractButton(footer),
        glow(this,210,[this](qreal){update();}),hover(this,120,[this](qreal){update();})
    {
        setObjectName("DolphinBasketBadge");
        setFixedHeight(29);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setAcceptDrops(true);
        hide();
    }
    void sync(int size, bool open, bool wide)
    {
        const int full=55+fontMetrics().horizontalAdvance(label("Collection"))+(size?30:0);
        const int w=wide ? full : size?39:32;
        if (width()!=w) setFixedWidth(w);
        if (count==size && open==opened && !accessibleName().isEmpty()) return;
        const bool pulse = size>count;
        count=size;
        opened=open;
        setProperty("basketCount",count);
        const auto tip = count ? label("Collection")+" · "+(count==1?label("1 item"):label("%1 items").arg(count))
                               : label("Empty collection");
        setAccessibleName(tip);setToolTip(tip);
        if (pulse) {
            glow.move(1.,false);
            glow.move(0.,designFlag("fxBasket"));
        }
        update();
    }
protected:
    void dragEnterEvent(QDragEnterEvent *e) override
    {
        if (!accepts(e)) {e->ignore();return;}
        e->setDropAction(Qt::CopyAction);e->accept();highlight(true);
    }
    void dragMoveEvent(QDragMoveEvent *e) override
    {
        if (hot) {e->setDropAction(Qt::CopyAction);e->accept();}
    }
    void dragLeaveEvent(QDragLeaveEvent *e) override { highlight(false);e->accept(); }
    void dropEvent(QDropEvent *e) override
    {
        highlight(false);
        if (!accepts(e) || !collect) return;
        e->setDropAction(Qt::CopyAction);e->accept();
        collect(e->mimeData()->urls());
    }
    void enterEvent(QEnterEvent *e) override { QAbstractButton::enterEvent(e);hover.move(1.,designFlag("fxBasket")); }
    void leaveEvent(QEvent *e) override { QAbstractButton::leaveEvent(e);hover.move(0.,designFlag("fxBasket")); }
    void hideEvent(QHideEvent *e) override { QAbstractButton::hideEvent(e);hot=false;hover.move(0.,false);glow.move(0.,false); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto bg=palette().window().color(),fg=palette().windowText().color();
        const auto ink=basketInk(palette());
        const qreal level=glow.value();
        const auto signal=count || hot || opened || level>0 ? ink : dolphinMixColor(bg,fg,.80);
        p.setBrush(dolphinMixColor(bg,signal,(opened || isDown() ? .20 : count ? .13 : .065)+.13*level+.08*hover.value()));
        p.setPen(hot || (hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange)) ? QPen(signal,1.25) : QPen(Qt::NoPen));
        p.drawRoundedRect(QRectF(rect()).adjusted(.5,.5,-.5,-.5),8,8);
        const auto yc=height()/2.;
        const bool wide=width()>40;
        p.save();
        p.translate(wide?15.5:count?11.:width()/2.,yc);
        const qreal scale=(wide?.96:count?.8:.9)+.06*level;
        p.scale(scale,scale);
        collectionSymbol().paint(&p,QRect(-10,-10,20,20));
        p.restore();
        if (wide) {
            p.setPen(fg);
            p.drawText(rect().adjusted(30,0,-12,0),Qt::AlignVCenter|Qt::AlignLeft,label("Collection"));
            TransferUI::glyph(p,opened?TransferUI::Down:TransferUI::Up,{width()-10.,yc},fg,.75);
        }
        if (count) {
            const auto n=count>99 ? QStringLiteral("99+") : QString::number(count);
            auto f=font(); f.setWeight(QFont::DemiBold); f.setPixelSize(wide?12:10); p.setFont(f);
            const qreal edge=wide?qMax(18,p.fontMetrics().horizontalAdvance(n)+6):18;
            p.translate(wide?width()-34.:width()-10.,yc);
            p.scale(1.+.18*level,1.+.18*level);
            const QRectF marker(-edge/2,-9,edge,18);
            p.setPen(Qt::NoPen);p.setBrush(dolphinMixColor(bg,ink,.23));
            p.drawRoundedRect(marker,5,5);
            p.setPen(ink);p.drawText(marker,Qt::AlignCenter,wide||count<100?n:QStringLiteral("+"));
        }
    }
};

// One delegate for all rows, with cached artwork and metadata. No file reads in paint().
class ItemPainter final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    bool keyboard=false;
    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &) const override
    {
        return {10, qMax(54,opt.fontMetrics.height()*2+14)};
    }
    void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const auto r=opt.rect;
        const auto pal=opt.widget && opt.widget->parentWidget() ? opt.widget->parentWidget()->palette() : opt.palette;
        const auto ink=pal.windowText().color(),paper=pal.window().color();
        const bool focused=keyboard && opt.state.testFlag(QStyle::State_HasFocus);
        if (focused || opt.state.testFlag(QStyle::State_MouseOver)) {
            p->setBrush(dolphinMixColor(paper,ink,.1));
            p->setPen(focused ? QPen(basketInk(pal),1.) : QPen(Qt::NoPen));
            p->drawRoundedRect(r.adjusted(1,1,-1,-1),8,8);
        }
        const int y=r.center().y();
        const auto url=index.data(Qt::UserRole).toUrl();
        qvariant_cast<QIcon>(index.data(Qt::DecorationRole)).paint(p,QRect(r.left()+6,y-17,34,34));
        const auto detail=dolphinMixColor(paper,ink,.71);
        const auto secondary=index.data(Qt::UserRole+1).toString();
        const auto small=smallFont(opt.font);
        p->setFont(small);
        const auto sf=p->fontMetrics();
        const auto size=sf.elidedText(index.data(Qt::UserRole+2).toString(),Qt::ElideRight,qMax(0,r.width()/3));
        p->setPen(detail);
        if (!size.isEmpty()) p->drawText(r.adjusted(0,0,-35,0),Qt::AlignVCenter|Qt::AlignRight,size);
        const int length=qMax(0,r.width()-86-(size.isEmpty()?0:sf.horizontalAdvance(size)+8));
        if (length>20) {
            const int py=y+sf.height()/2+2;
            p->setPen(QPen(detail,1.15,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p->setBrush(Qt::NoBrush);
            p->drawPolyline(QPolygonF{{0,-4},{4,-4},{6,-2},{11,-2},{11,4},{0,4},{0,-4}}.translated(r.left()+50,py));
            p->drawLine(r.left()+50,py-1,r.left()+61,py-1);
            p->drawText(QRect(r.left()+66,y+2,length-16,sf.height()),Qt::AlignVCenter|Qt::TextSingleLine,
                        sf.elidedText(secondary,Qt::ElideMiddle,length-16));
        }
        auto f=opt.font; f.setWeight(QFont::Medium);
        p->setPen(ink);p->setFont(f);
        const auto fm=p->fontMetrics();
        p->drawText(QRect(r.left()+50,y-fm.height(),length,fm.height()),Qt::AlignVCenter|Qt::TextSingleLine,
                    fm.elidedText(url.fileName(),Qt::ElideMiddle,length));
        if (index.flags().testFlag(Qt::ItemIsEnabled))
            TransferUI::glyph(*p,TransferUI::Close,{r.right()-14.,double(y)},detail,.85);
        p->restore();
    }
};

class ItemList final : public QListWidget {
public:
    using QListWidget::QListWidget;
    QSize sizeHint() const override { return {180,maximumHeight()}; }
    QSize minimumSizeHint() const override { return {0,0}; }
};

// Keep the fade on the same pixel grid as the live widgets. At fractional
// scale the usual panel-local pixmap rounds the text and artwork differently
// when Qt returns to painting them directly at the end of the animation.
class CollectionFade final : public QGraphicsOpacityEffect {
public:
    explicit CollectionFade(QWidget *panel) : QGraphicsOpacityEffect(panel),panel(panel)
    {
        setOpacity(0.);
    }
protected:
    QRectF boundingRectFor(const QRectF &bounds) const override
    {
        const auto scale=panel->devicePixelRatioF();
        const auto inset=[scale](int origin) {
            // Extend only the transparent part of the buffer back to a whole
            // device pixel. Up to three logical pixels at quarter-step scales.
            for (int pad=0;pad<=origin && pad<120;++pad) {
                const auto px=(origin-pad)*scale;
                if (qAbs(px-qRound(px))<1e-6) return pad;
            }
            return 0;
        };
        return bounds.adjusted(-inset(panel->x()),-inset(panel->y()),0,0);
    }
    void draw(QPainter *painter) override
    {
        if (opacity()<=0.) return;
        QPoint offset;
        const auto surface=sourcePixmap(Qt::LogicalCoordinates,&offset,PadToEffectiveBoundingRect);
        painter->save();
        painter->setOpacity(painter->opacity()*opacity());
        painter->drawPixmap(offset,surface);
        painter->restore();
    }
private:
    QWidget *const panel;
};

class Panel final : public QWidget {
    QMainWindow *const owner;
    QPointer<Badge> badge;
    QPointer<QPushButton> here;
    QListWidget *list;
    ItemPainter *painter;
    QPushButton *clear,*addSelection,*copy,*moveFiles,*zip;
    QLabel *subtitle,*message,*destination,*destinationIcon,*mark;
    QWidget *targetRow,*top,*actions,*emptyArt;
    QUrl current;
    int mode=0;
    bool expanded=false,busy=false,watching=false,dragging=false,quick=false;
    Urls items,removed;
    QSet<QUrl> contents;
    Entries metadata,undoMetadata;
    QString notice;
    const QString ark=QStandardPaths::findExecutable("ark");
    std::function<void()> changed;
    std::function<Urls()> selected;
    DolphinTransition flight;
    QTimer autoHide;
    QGraphicsOpacityEffect *fade;
    QUrl pressedRemove;
    int rowHeight() const { return qMax(54,list->fontMetrics().height()*2+14); }

    bool availableHere() const
    {
        if (!current.isValid() || busy || items.isEmpty() || metadata.size()!=items.size()) return false;
        for (const auto &url : items) {
            if (!metadata.value(url).available || url==current || url.isParentOf(current) || parentOf(url)==current)
                return false;
        }
        return true;
    }

    void updateBadge()
    {
        if (!badge || !here) return;
        const int room=badge->parentWidget()->width();
        const bool show=enabled() && (mode==0 || !items.isEmpty() || dragging || expanded);
        const bool before=!badge->isHidden(), beforeHere=!here->isHidden();
        const int beforeCount=badge->property("basketCount").toInt();
        badge->sync(int(items.size()),expanded,room>=565);
        badge->setAcceptDrops(!busy);
        badge->setVisible(show);
        here->setVisible(show && quick && room>=760);
        if (before!=show || beforeHere!=!here->isHidden() || beforeCount!=items.size()) changed();
        const bool watch=expanded || (mode==1 && items.isEmpty());
        if (watch!=watching) {
            watching=watch;
            if (watch) qApp->installEventFilter(this);
            else qApp->removeEventFilter(this);
        }
    }

    void align()
    {
        if (!badge || (!expanded && !isVisible())) return;
        const auto pt=badge->mapTo(owner,QPoint(badge->width(),0));
        // Preserve the full localised action captions with 10 px either side.
        const int idealWidth=actions->isHidden()?396:qMax(396,actions->sizeHint().width()+24);
        const int w=qMax(1,qMin(idealWidth,owner->width()-14));
        // Measure from the status bar, not from its vertically centred button.
        const auto *bar=badge->parentWidget();
        const int edge=bar && badge->isVisible()?bar->mapTo(owner,QPoint()).y():owner->height();
        const int limit=qMax(1,edge-2*TransferUI::panelGap);
        const int ideal=layout()->hasHeightForWidth()?layout()->totalHeightForWidth(w):sizeHint().height();
        const int h=qMin(limit,ideal);
        const int x=qBound(7,pt.x()+w/2-w,qMax(7,owner->width()-w-7));
        setGeometry(x,edge-TransferUI::panelGap-h,w,h);
    }

    void popup(bool on)
    {
        if (!badge || on==expanded || (on && !enabled())) return;
        expanded=on;
        setAttribute(Qt::WA_TransparentForMouseEvents,!on);
        if (on) {
            painter->keyboard=owner->testAttribute(Qt::WA_KeyboardFocusChange);
            rebuild();
            show();
            // The first show polishes the child fonts, changing heightForWidth.
            // Settle the layout before the first visible frame of the fade.
            layout()->activate();
            align();
            raise();
            if (!list->isHidden()) {
                if (list->currentRow()<0) list->setCurrentRow(0);
                list->setFocus(Qt::OtherFocusReason);
            } else setFocus(Qt::OtherFocusReason);
        }
        flight.move(on?1.:0.,designFlag("fxBasket"));
        if (!on && flight.state()!=QAbstractAnimation::Running) hide();
        updateBadge();
    }

    void sync()
    {
        quick=availableHere();
        updateBadge();
        if (expanded) rebuild();
    }

    static QString summary(int count)
    {
        return count==1?label("1 item"):label("%1 items").arg(count);
    }

    void rebuild()
    {
        const int previous=list->verticalScrollBar()->value(), row=list->currentRow();
        list->clear();
        const bool empty=items.isEmpty();
        const bool local=std::all_of(items.cbegin(),items.cend(),[](const QUrl &u){return u.isLocalFile();});
        const auto fallback=QIcon::fromTheme("text-x-generic");
        QMimeDatabase mime;
        QHash<QString,QIcon> icons;
        quint64 total=0;
        bool exact=metadata.size()==items.size() && local;
        bool missingAny=false;
        for (const auto &url : std::as_const(items)) {
            const bool nested=ancestorIn(contents,url);
            const auto entry=metadata.value(url);
            const bool missing=metadata.contains(url) && !entry.available;
            missingAny|=missing;
            const auto detail=folderName(parentOf(url));
            if (!nested) {
                if (missing || entry.directory) exact=false;
                else total+=quint64(qMax<qint64>(0,entry.bytes));
            }
            auto picture=entry.directory ? folderArt(url) : designFileIcon(url.fileName());
            if (picture.isNull()) {
                const auto type=mime.mimeTypeForFile(url.fileName(),QMimeDatabase::MatchExtension).iconName();
                if (!icons.contains(type)) {
                    const auto themed=designFileIcon(url.fileName(),type);
                    icons.insert(type,themed.isNull()?QIcon::fromTheme(type,fallback):themed);
                }
                picture=icons.value(type);
            }
            auto *item=new QListWidgetItem(picture,url.fileName(),list);
            item->setFlags(busy?Qt::NoItemFlags:Qt::ItemIsEnabled|Qt::ItemIsSelectable);
            item->setData(Qt::UserRole,url);
            item->setData(Qt::UserRole+1,detail);
            const auto status=missing ? label("Unavailable") : nested ? label("Already included") :
                entry.directory ? label("Folder") : entry.available && url.isLocalFile() ?
                TransferUI::sizeText(quint64(qMax<qint64>(0,entry.bytes))) : QString();
            item->setData(Qt::UserRole+2,status);
            item->setData(Qt::AccessibleDescriptionRole,detail+" · "+status);
            item->setToolTip(Qt::convertFromPlainText(displayPath(url)+"\n"+label("Remove from collection")));
        }
        subtitle->setText(empty?label("Empty collection"):summary(int(items.size()))+(exact?" · "+TransferUI::sizeText(total):QString()));
        subtitle->setVisible(!empty);
        list->setVisible(!empty);
        list->setMaximumHeight(int(qMin<qsizetype>(items.size(),5))*rowHeight());
        if (!empty && row>=0) list->setCurrentRow(qMin(row,list->count()-1));
        list->verticalScrollBar()->setValue(previous);
        clear->setText(empty?label("Undo"):label("Clear collection"));
        clear->setVisible(!busy && (!empty || !removed.isEmpty()));
        emptyArt->setVisible(empty && removed.isEmpty());
        mark->setPixmap(collectionSymbol().pixmap(QSize(20,20),devicePixelRatioF()));
        const auto choices=selected();
        const auto fresh=std::count_if(choices.cbegin(),choices.cend(),[this](const QUrl &url) {
            const auto u=normalized(url);
            return !u.fileName().isEmpty() && !contents.contains(u);
        });
        addSelection->setVisible(!busy && fresh>0);
        addSelection->setText(label("Add selection (%1)").arg(fresh));
        actions->setVisible(!empty && !busy);
        actions->setEnabled(!missingAny && metadata.size()==items.size());
        zip->setVisible(local && !ark.isEmpty());
        copy->setVisible(!quick);
        hereInPanel->setVisible(quick);
        targetRow->setVisible(quick);
        if (quick) {
            destination->setText(folderName(current));
            destination->setToolTip(Qt::convertFromPlainText(displayPath(current)));
            destinationIcon->setPixmap(folderArt(current).pixmap(QSize(18,18),devicePixelRatioF()));
        }
        const auto status=busy?label("Transfer in progress"):!notice.isEmpty()?notice:
            missingAny?label("An item changed or is unavailable. Check your collection."):
            empty?label("Drag files into the collection. Open another folder and choose Copy here."):QString();
        message->setText(status);
        message->setVisible(!status.isEmpty());
        message->setContentsMargins(10,empty?0:4,10,empty?10:4);
        setAcceptDrops(!busy);
        layout()->activate();
        align();
    }

    void forget()
    {
        removed.clear();
        undoMetadata.clear();
        notice.clear();
    }

    void remove(int i)
    {
        if (busy || i<0 || i>=items.size()) return;
        forget();
        const auto url=items.takeAt(i);
        contents.remove(url);
        metadata.remove(url);
        sync();
    }

    void clearItems()
    {
        if (busy) return;
        items.swap(removed);
        contents=QSet<QUrl>(items.cbegin(),items.cend());
        metadata.swap(undoMetadata);
        notice=items.isEmpty()?label("Collection cleared. Files unchanged."):QString();
        sync();
    }

    void choose(bool moving)
    {
        if (busy || items.isEmpty()) return;
        popup(false);
        auto *dialog=new QFileDialog(owner,moving?label("Move to…"):label("Copy to…"));
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setFileMode(QFileDialog::Directory);
        dialog->setOption(QFileDialog::ShowDirsOnly);
        if (current.isValid()) dialog->setDirectoryUrl(current);
        // Native and Qt's widget file dialogs do not emit the same URL
        // signals. Read the accepted selection before the dialog is deleted
        // and let its focus handoff finish before presenting validation errors.
        const auto snapshot=items;
        connect(dialog,&QDialog::accepted,this,[this,dialog,moving,snapshot]{
            const auto destination=dialog->selectedUrls().value(0);
            QTimer::singleShot(0,this,[this,destination,moving,snapshot]{
                if (items==snapshot) start(destination,moving);
            });
        });
        dialog->open();
    }

    void failed(const QString &reason)
    {
        busy=false;
        notice=reason;
        sync();
        if (enabled()) popup(true);
    }

    void start(const QUrl &target,bool moving,bool archive=false)
    {
        if (!enabled() || busy || items.isEmpty() || metadata.size()!=items.size()) return;
        const auto dest=normalized(target);
        if (!archive && !dest.isValid()) return failed(label("Folder unavailable"));
        Urls roots;
        for (const auto &url : std::as_const(items)) {
            if (archive && !url.isLocalFile()) return;
            if (!archive && (url==dest || url.isParentOf(dest))) return failed(label("Choose a folder outside the selection."));
            if (ancestorIn(contents,url) || (moving && parentOf(url)==dest)) continue;
            roots.append(url);
        }
        if (roots.isEmpty()) return failed(label("Already in this folder."));
        forget();
        busy=true;
        popup(false);
        sync();
        inspect(this,items,dest,metadata,[this,dest,roots,moving,archive](const Inspection &check){
            if (check.recursive) return failed(label("Choose a folder outside the selection."));
            if (!check.valid) return failed(label("An item changed or is unavailable. Check your collection."));
            if (archive) {
                // Ark owns its save dialog, format, conflict handling and cancel.
                // Launching a dialog is not a successful archive completion.
                QStringList args{"--add","--"};
                for (const auto &url : roots) args.append(url.toLocalFile());
                if (ark.isEmpty() || !QProcess::startDetached(ark,args)) return failed(label("Cannot open Ark."));
                busy=false;
                sync();
                return;
            }
            auto *job=moving ? KIO::move(roots,dest) : KIO::copy(roots,dest);
            job->setAutoRename(true);
            KIO::FileUndoManager::self()->recordCopyJob(job);
            // A tracker can also cancel quietly, without emitting result().
            connect(job,&KJob::finished,this,[this](KJob *done){
                if (done->error()) return failed(label("Transfer interrupted. Check your collection."));
                busy=false;
                items.clear();
                contents.clear();
                metadata.clear();
                sync();
            });
        });
    }

    QPushButton *hereInPanel=nullptr;
public:
    Panel(QMainWindow *window,QWidget *footer,QHBoxLayout *row,std::function<void()> refresh,std::function<Urls()> selection)
        :QWidget(window),owner(window),changed(std::move(refresh)),selected(std::move(selection)),
         flight(this,175,[this](qreal value){
             fade->setEnabled(value<1.);
             if (value<1.) fade->setOpacity(value);
         })
    {
        setObjectName("DolphinBasketPanel");
        flight.setObjectName("DolphinBasketMotion");
        fade=new CollectionFade(this);
        setGraphicsEffect(fade);
        setAccessibleName(label("Collection"));
        hide();
        badge=new Badge(footer);
        badge->collect=[guard=QPointer<Panel>(this)](const Urls &urls){if(guard)guard->add(urls);};
        connect(badge,&QAbstractButton::clicked,this,[this]{popup(!expanded);});
        row->addWidget(badge);
        here=new Action(footer,Action::Quick,"DolphinBasketHere",label("Copy here"));
        here->setToolTip(label("Files with the same name are renamed automatically."));
        here->hide();
        row->addWidget(here);
        connect(here,&QPushButton::clicked,this,[this]{if(quick)start(current,false);});
        setFocusPolicy(Qt::StrongFocus);
        setAcceptDrops(true);
        auto *column=new QVBoxLayout(this);
        column->setSizeConstraint(QLayout::SetNoConstraint);
        column->setContentsMargins(12,10,12,12);
        column->setSpacing(6);
        top=new QWidget(this);
        auto *header=new QHBoxLayout(top);
        header->setContentsMargins(5,4,0,13);
        header->setSpacing(8);
        mark=new QLabel(top);
        mark->setAlignment(Qt::AlignCenter);
        mark->setFixedSize(38,38);
        header->addWidget(mark);
        auto *headline=new QVBoxLayout;
        headline->setContentsMargins(3,0,0,0);
        headline->setSpacing(1);
        auto *title=new DolphinElidedLabel(Qt::ElideRight,top);
        title->setText(label("Collection"));
        auto f=font();
        if (f.pointSizeF()>0) f.setPointSizeF(f.pointSizeF()+1.);
        f.setWeight(QFont::DemiBold);
        title->setFont(f);
        headline->addWidget(title);
        subtitle=new DolphinElidedLabel(Qt::ElideRight,top);
        subtitle->setFont(smallFont(font()));
        headline->addWidget(subtitle);
        header->addLayout(headline,1);
        clear=new Action(top,Action::Link,"DolphinBasketClear",label("Clear collection"));
        connect(clear,&QPushButton::clicked,this,[this]{clearItems();});
        header->addWidget(clear);
        auto *close=new TransferUI::Control(top,"DolphinBasketClose",TransferUI::Close,label("Close"));
        header->addWidget(close);
        column->addWidget(top);
        connect(close,&QAbstractButton::clicked,this,[this]{popup(false);badge->setFocus();});
        emptyArt=new QWidget(this);
        emptyArt->setObjectName("DolphinBasketIllustration");
        emptyArt->setFixedHeight(68);
        column->addWidget(emptyArt);
        list=new ItemList(this);
        list->setObjectName("DolphinBasketItems");
        painter=new ItemPainter(list);
        list->setItemDelegate(painter);
        list->setUniformItemSizes(true);
        list->setMouseTracking(true);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list->setFrameShape(QFrame::NoFrame);
        list->setStyleSheet("QListWidget#DolphinBasketItems { background: transparent; border: 0; outline: none; }");
        list->viewport()->setAutoFillBackground(false);
        list->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Expanding);
        list->setMinimumHeight(0);
        list->setAccessibleName(label("Collection"));
        column->addWidget(list,1);
        message=new QLabel(this);
        message->setWordWrap(true);
        message->setTextFormat(Qt::PlainText);
        message->setAlignment(Qt::AlignCenter);
        message->setFont(smallFont(font()));
        column->addWidget(message);
        addSelection=new Action(this,Action::Add,"DolphinBasketAdd",label("Add to collection"));
        connect(addSelection,&QPushButton::clicked,this,[this]{add(selected());});
        column->addWidget(addSelection);
        targetRow=new QWidget(this);
        auto *dest=new QHBoxLayout(targetRow);
        dest->setContentsMargins(4,4,0,0);
        dest->setSpacing(7);
        destinationIcon=new QLabel(targetRow);
        dest->addWidget(destinationIcon);
        destination=new DolphinElidedLabel(Qt::ElideMiddle,targetRow);
        destination->setObjectName("DolphinBasketDestination");
        destination->setFont(smallFont(font()));
        dest->addWidget(destination,1);
        auto *other=new Action(targetRow,Action::Link,"DolphinBasketOther",label("Another folder…"));
        connect(other,&QPushButton::clicked,this,[this]{choose(false);});
        dest->addWidget(other);
        column->addWidget(targetRow);
        actions=new QWidget(this);
        auto *buttons=new QHBoxLayout(actions);
        buttons->setContentsMargins(0,5,0,0);
        buttons->setSpacing(6);
        column->addWidget(actions);
        const auto button=[this,buttons](Action::Kind kind,const char *name,const char *text){
            auto *b=new Action(actions,kind,name,label(text));
            b->setToolTip(label(text));
            b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            buttons->addWidget(b);
            return b;
        };
        hereInPanel=button(Action::Copy,"DolphinBasketCopyHere","Copy here");
        connect(hereInPanel,&QPushButton::clicked,this,[this]{if(quick)start(current,false);});
        copy=button(Action::Copy,"DolphinBasketCopy","Copy to…");
        moveFiles=button(Action::Move,"DolphinBasketMove","Move to…");
        zip=button(Action::Archive,"DolphinBasketZip","Compress…");
        for (auto *b : {hereInPanel,copy,moveFiles})
            b->setToolTip(b->text()+" · "+label("Files with the same name are renamed automatically."));
        connect(copy,&QPushButton::clicked,this,[this]{choose(false);});
        connect(moveFiles,&QPushButton::clicked,this,[this]{choose(true);});
        connect(zip,&QPushButton::clicked,this,[this]{start({},false,true);});
        connect(&flight,&QVariantAnimation::finished,this,[this]{if(!expanded)hide();});
        autoHide.setSingleShot(true);
        connect(&autoHide,&QTimer::timeout,this,[this]{dragging=false;updateBadge();});
    }

    bool enabled() const { return mode!=2; }
    bool busyNow() const { return busy; }
    int itemCount() const { return int(contents.size()); }
    bool inFooter() const { return badge && !badge->isHidden(); }
    bool contains(const QUrl &url) const { return contents.contains(normalized(url)); }
    void layoutChanged(const QUrl &url,int option)
    {
        const auto dest=normalized(url);
        const bool different=current!=dest;
        current=dest;mode=option;
        if (!enabled()) popup(false);
        if (different) {
            quick=availableHere();
            if (expanded) popup(false);
        }
        updateBadge();
        if (expanded) align();
    }

    void add(const Urls &urls)
    {
        if (!enabled() || urls.isEmpty()) return;
        if (busy) { popup(true); return; }
        bool duplicate=false;
        Urls fresh;
        for(const auto &candidate : urls) {
            const auto url=normalized(candidate);
            if (url.fileName().isEmpty()) continue;
            if (contents.contains(url)) { duplicate=true; continue; }
            contents.insert(url);
            fresh.append(url);
        }
        if (fresh.isEmpty()) { if (duplicate) popup(true); return; }
        forget();
        items.append(fresh);
        sync();
        inspect(this,fresh,{},{},[this](const Inspection &result){
            const QSet<QUrl> undo(removed.cbegin(),removed.cend());
            for(auto it=result.entries.cbegin();it!=result.entries.cend();++it) {
                if (contents.contains(it.key())) metadata.insert(it.key(),it.value());
                else if (undo.contains(it.key())) undoMetadata.insert(it.key(),it.value());
            }
            sync();
        });
    }
protected:
    bool eventFilter(QObject *watched,QEvent *event) override
    {
        if (!badge) return false;
        const auto type=event->type();
        if (mode==1 && items.isEmpty()) {
            if (type==QEvent::DragEnter || type==QEvent::DragMove) {
                auto *w=qobject_cast<QWidget *>(watched);
                if (w && w->window()==owner && static_cast<QDropEvent *>(event)->mimeData()->hasUrls()) {
                    autoHide.stop();
                    if (!dragging) {dragging=true;updateBadge();}
                }
            } else if (dragging && (type==QEvent::DragLeave || type==QEvent::Drop)) autoHide.start(180);
        }
        if (!expanded) return false;
        if ((type==QEvent::KeyPress || type==QEvent::MouseButtonPress) && watched->isWidgetType()
            && static_cast<QWidget *>(watched)->window()==owner && painter->keyboard!=(type==QEvent::KeyPress)) {
            painter->keyboard=type==QEvent::KeyPress;
            list->viewport()->update();
        }
        if (watched==list->viewport() && (type==QEvent::MouseButtonPress || type==QEvent::MouseButtonRelease)) {
            const auto *eventAt=static_cast<QMouseEvent *>(event);
            const auto pos=eventAt->position().toPoint();
            const auto *item=list->itemAt(pos);
            const auto url=item && pos.x()>=list->viewport()->width()-30 ? item->data(Qt::UserRole).toUrl() : QUrl();
            if (eventAt->button()==Qt::LeftButton) {
                if (type==QEvent::MouseButtonPress) pressedRemove=url;
                else {
                    if (url.isValid() && url==pressedRemove)
                        QTimer::singleShot(0,this,[this,url]{remove(int(items.indexOf(url)));});
                    pressedRemove=QUrl();
                }
            }
        }
        if (type==QEvent::MouseButtonPress) {
            const auto pt=static_cast<QMouseEvent *>(event)->globalPosition().toPoint();
            if (!rect().contains(mapFromGlobal(pt)) && !badge->rect().contains(badge->mapFromGlobal(pt)))
                popup(false);
        } else if (type==QEvent::ShortcutOverride || type==QEvent::KeyPress) {
            const auto key=static_cast<QKeyEvent *>(event)->key();
            auto *w=qobject_cast<QWidget *>(watched);
            if (!w || w->window()!=owner) return false;
            // Do not let Dolphin dispatch a global delete shortcut to the
            // file view while the user is operating the basket.
            if (key==Qt::Key_Escape || key==Qt::Key_Delete) {
                if (type==QEvent::ShortcutOverride) event->accept();
                else if (key==Qt::Key_Escape) {popup(false);badge->setFocus();}
                else if (list->hasFocus() && static_cast<QKeyEvent *>(event)->modifiers()==Qt::NoModifier)
                    remove(list->currentRow());
                return true;
            }
        } else if (watched==owner && (type==QEvent::WindowDeactivate || type==QEvent::Hide)) popup(false);
        return false;
    }
    void dragEnterEvent(QDragEnterEvent *e) override
    {
        if (!busy && Badge::accepts(e)) { e->setDropAction(Qt::CopyAction);e->accept(); }
        else e->ignore();
    }
    void dropEvent(QDropEvent *e) override
    {
        if (!busy && Badge::accepts(e)) {
            e->setDropAction(Qt::CopyAction);e->accept();
            add(e->mimeData()->urls());
        } else e->ignore();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const auto bg=palette().window().color(),fg=palette().windowText().color();
        const auto accent=basketInk(palette());
        QLinearGradient surface(0,0,0,height());
        surface.setColorAt(0,dolphinMixColor(bg,fg,.028));
        surface.setColorAt(1,bg);
        p.setPen(dolphinMixColor(bg,fg,.15));p.setBrush(surface);
        p.drawRoundedRect(QRectF(rect()).adjusted(.5,.5,-.5,-.5),15,15);
        p.setPen(Qt::NoPen);
        p.setBrush(dolphinMixColor(bg,accent,.15));
        p.drawRoundedRect(mark->geometry().translated(top->pos()),11,11);
        p.setPen(dolphinMixColor(bg,fg,.11));
        p.drawLine(1,top->geometry().bottom(),width()-2,top->geometry().bottom());
        if (!actions->isHidden()) {
            const int y=(quick?targetRow:actions)->y()-2;
            p.drawLine(1,y,width()-2,y);
        }
        if (!emptyArt->isHidden()) paintEmpty(p);
    }

private:
    QPixmap illustration;
    QString illustrationStyle;
    void paintEmpty(QPainter &p)
    {
        const auto dpr=devicePixelRatioF();
        const auto style=designIconStyle()+QChar('/')+QIcon::themeName()+(designLightIcons()?"/light":"/dark");
        if (illustration.isNull() || illustration.devicePixelRatio()!=dpr || style!=illustrationStyle) {
            // Rotate the full-size vectors on an oversampled surface, then
            // reduce once at the screen's physical resolution. Reuse it for
            // every frame of the popup, including fractional display scales.
            constexpr int samples=3;
            const QSize target=QSize(100,68)*dpr;
            QImage canvas(target*samples,QImage::Format_ARGB32_Premultiplied);
            canvas.fill(Qt::transparent);
            QPainter art(&canvas);
            art.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
            art.translate(canvas.width()*.5,canvas.height()*.5);
            const auto draw=[&](QIcon icon,int x,int y,int size,qreal angle) {
                const int px=qRound(size*dpr*samples);
                const auto source=icon.pixmap(QSize(px,px),1.0);
                if (source.isNull()) return;
                art.save();
                art.translate(x*dpr*samples,y*dpr*samples);
                art.rotate(angle);
                art.drawPixmap(QRectF(-px*.5,-px*.5,px,px),source,QRectF(source.rect()));
                art.restore();
            };
            auto folder=designArtwork("docs");
            if (folder.isNull()) folder=QIcon::fromTheme("folder-documents");
            auto pdf=designFileIcon("example.pdf");
            if (pdf.isNull()) pdf=QIcon::fromTheme("application-pdf");
            draw(folder,-16,1,52,-8.);
            draw(pdf,18,0,48,8.);
            art.end();
            illustration=QPixmap::fromImage(canvas.scaled(target,Qt::IgnoreAspectRatio,Qt::SmoothTransformation));
            illustration.setDevicePixelRatio(dpr);
            illustrationStyle=style;
        }
        const auto center=QRectF(emptyArt->geometry()).center();
        p.drawPixmap(center-0.5*QPointF(illustration.width()/dpr,illustration.height()/dpr),illustration);
    }
};
} // namespace BasketUI
