// Window-local presentation of the process-wide KIO and Ark jobs. This child
// surface never grabs the mouse, runs a nested event loop or owns a job.
namespace TransferUI {
inline constexpr int panelGap=8;
using Job = DolphinTransfer;

QString sizeText(quint64 n)
{
    return QLocale().formattedDataSize(qint64(qMin(n,quint64(INT64_MAX))),1,QLocale::DataSizeSIFormat);
}

QString duration(quint64 seconds)
{
    if (seconds >= 3600) return label("%1 h %2 min").arg(seconds/3600).arg(seconds%3600/60);
    if (seconds >= 60) return label("%1 min %2 s").arg(seconds/60).arg(seconds%60);
    return label("%1 s").arg(qMax<quint64>(1,seconds));
}

QColor tone(const QPalette &pal, Job::State state)
{
    const bool light=pal.window().color().lightness()>145;
    switch (state) {
    case Job::Failed: return light ? QColor("#b62d41") : QColor("#ff969c");
    case Job::Paused: return light ? QColor("#905209") : QColor("#ffc577");
    case Job::Cancelled: return pal.windowText().color();
    case Job::Running: case Job::Done: return light ? QColor("#087769") : QColor("#63dcc2");
    }
    return pal.link().color();
}

struct Totals {
    int active=0, running=0, paused=0, failed=0, cancelled=0;
    int extractions=0, runningCopies=0, reported=-1;
    bool unknown=false, suspendable=false, resumable=false;
    quint64 bytes=0, total=0, speed=0;
    explicit Totals(const QList<Job> &jobs)
    {
        for (const auto &j:jobs) {
            // Unresolved failures outlive a batch. Do not mix byte counts
            // or cancellations from earlier batches into the current one.
            if (j.state==Job::Failed) { ++failed; continue; }
            if (j.batch!=jobs.first().batch) continue;
            if (j.state==Job::Cancelled) { ++cancelled; continue; }
            if (j.active()) {
                ++active;
                if (j.extracting) ++extractions;
                if (!j.total && j.percent>0) reported=j.percent;
                if (!j.total) unknown=true;
                if (j.state==Job::Paused) {
                    ++paused;
                    resumable|=j.canPause;
                } else {
                    ++running;
                    if (!j.extracting) ++runningCopies;
                    speed+=j.speed;
                    suspendable|=j.canPause;
                }
            }
            total+=j.total;
            bytes+=qMin(j.bytes,j.total);
        }
    }
    int percent() const
    {
        if (unknown || !total) return active==1 ? reported : -1;
        return int(100.*bytes/total);
    }
    QString caption() const
    {
        if (active && extractions==active)
            return active==1 ? label("Extracting") : label("%1 extractions").arg(active);
        if (active) return active==1 ? label("1 transfer") : label("%1 transfers").arg(active);
        if (failed) return failed==1?label("Transfer failed"):label("%1 failed transfers").arg(failed);
        return cancelled ? label("Transfers stopped") : label("Completed");
    }
};

enum Glyph { Pause, Resume, Close, Stop, Retry, Folder, Clear, Up, Down, Check, Warning, Transfer, Pin, Keep, Confirm };

void glyph(QPainter &p, Glyph id, QPointF center, QColor color, qreal scale=1.)
{
    p.save();
    p.translate(center);
    p.scale(scale,scale);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color,1.65,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    switch (id) {
    case Pause:
        p.drawLine(-3,-5,-3,5); p.drawLine(3,-5,3,5); break;
    case Resume:
        p.setBrush(color); p.drawPolygon(QPolygonF{{-3,-5},{5,0},{-3,5}}); break;
    case Stop:
        p.setPen(Qt::NoPen); p.setBrush(color);
        p.drawRoundedRect(QRectF(-5,-5,10,10),1.6,1.6); break;
    case Clear:
        p.drawLine(-6,-5,5,-5); p.drawLine(-6,-1,0,-1); p.drawLine(-6,3,-3,3);
        p.drawPolyline(QPolygonF{{0,3},{2,5},{7,0}}); break;
    case Close:
        p.drawLine(-5,-5,5,5); p.drawLine(-5,5,5,-5); break;
    case Check:
        p.drawPolyline(QPolygonF{{-5,0},{-1,4},{6,-4}}); break;
    case Warning:
        p.drawLine(0,-6,0,1); p.drawPoint(0,5); break;
    case Retry:
        p.drawArc(QRectF(-6,-6,12,12),95*16,292*16);
        p.drawPolyline(QPolygonF{{5,-6},{5,-2},{1,-2}}); break;
    case Folder:
        p.drawPolyline(QPolygonF{{1,-6},{6,-6},{6,-1}});
        p.drawLine(6,-6,-1,1);
        p.drawPolyline(QPolygonF{{-2,-5},{-6,-5},{-6,6},{5,6},{5,2}}); break;
    case Up: case Down: {
        const int s=id==Up?1:-1;
        p.drawLine(-5,2*s,0,-3*s); p.drawLine(0,-3*s,5,2*s); break;
    }
    case Pin:
        p.drawPolygon(QPolygonF{{2,-7},{7,-2},{4,-1},{1,2},{1,6},{-6,-1},{-2,-1},{1,-4}});
        p.drawLine(-6,6,-2,2);
        break;
    case Transfer:
        p.drawPolyline(QPolygonF{{-6,-2.5},{6,-2.5},{2.5,-6}});
        p.drawPolyline(QPolygonF{{6,2.5},{-6,2.5},{-2.5,6}}); break;
    case Keep: case Confirm:
        break; // Text-only confirmation buttons.
    }
    p.restore();
}

class Control final : public QAbstractButton {
    DolphinTransition hover;
public:
    Glyph shape;
    QString caption; // Keep painted text separate from KDE shortcut mnemonics.
    Control(QWidget *parent, const char *name, Glyph value, const QString &hint)
        :QAbstractButton(parent),hover(this,115,[this](qreal){update();}),shape(value)
    {
        setObjectName(QLatin1String(name));
        setFixedSize(30,30);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        configure(value,hint);
    }
    void configure(Glyph value, const QString &hint)
    {
        shape=value;
        setToolTip(Qt::convertFromPlainText(hint));
        setAccessibleName(hint);
        update();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto pal=palette();
        const auto bg=pal.window().color(),ink=pal.windowText().color();
        const auto fg=shape==Stop ? tone(pal,Job::Failed) :
            isChecked()?designReadableAccent(pal.link().color(),bg,ink):ink;
        const bool choice=shape==Keep || shape==Confirm;
        const qreal level=isDown()?1.:qMax(hasFocus()?.6:0.,hover.value());
        if (choice || isChecked() || level>0.) {
            const auto focus=designReadableAccent(pal.link().color(),bg,ink);
            p.setPen(hasFocus()?QPen(focus,1.5):QPen(Qt::NoPen));
            p.setBrush(shape==Confirm ? QColor("#b62d41").darker(100+qRound(16*level)) :
                dolphinMixColor(bg,fg,(choice||isChecked()?.12:.03)+level*.09));
            p.drawRoundedRect(QRectF(rect()).adjusted(1,1,-1,-1),7,7);
        }
        if (choice) {
            p.setPen(shape==Confirm?QColor(Qt::white):ink);
            p.drawText(rect(),Qt::AlignCenter,text());
            return;
        }
        glyph(p,shape,QPointF(15,height()/2.),fg);
        if (!caption.isEmpty()) {
            p.setPen(fg);
            if (width()<=36) return;
            const auto r=rect().adjusted(29,0,-6,0);
            p.drawText(r,Qt::AlignVCenter|Qt::AlignLeft,fontMetrics().elidedText(caption,Qt::ElideRight,r.width()));
        }
    }
    void enterEvent(QEnterEvent *e) override { QAbstractButton::enterEvent(e); hover.move(1.,designFlag("fxPanel")); }
    void leaveEvent(QEvent *e) override { QAbstractButton::leaveEvent(e); hover.move(0.,designFlag("fxPanel")); }
    void hideEvent(QHideEvent *e) override { QAbstractButton::hideEvent(e); hover.move(0.,false); }
};

// Only animate indeterminate jobs while their indicator is on screen.
// No guessed percentage, timer while idle or motion when effects are off.
class Activity final : public QVariantAnimation {
public:
    explicit Activity(QWidget *target):QVariantAnimation(target)
    {
        setStartValue(0.);
        setEndValue(1.);
        setLoopCount(-1);
        connect(this,&QVariantAnimation::valueChanged,target,[target]{ target->update(); });
    }
    void sync(QWidget *target, bool busy)
    {
        if (!busy || !target->isVisible() || !designFlag("fxPanel") || !dolphinMotionEnabled(target)) {
            stop();
        } else if (state()!=Running) {
            setDuration(qBound(850,dolphinDuration(1400),3200));
            start();
        }
    }
    qreal phase() const { return state()==Running ? currentValue().toReal() : .25; }
};

class Badge final : public QAbstractButton {
    Totals info{QList<Job>{}};
    bool top, expanded=false, idle=false;
    QString caption,detail;
    Activity activity{this};
    DolphinTransition progress;
    qreal value=0, lastTarget=-1;
public:
    Badge(QWidget *owner,bool atTop): QAbstractButton(owner),top(atTop),
        progress(this,180,[this](qreal v){value=v;update();})
    {
        setObjectName(atTop?"DolphinTransferTop":"DolphinTransferBadge");
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(32,29);
        setProperty("transferCount",0);
        setProperty("transferFailures",0);
        hide();
    }
    void sync(const Totals &t, int room, bool open, bool resting)
    {
        expanded=open;
        info=t;
        if (property("transferCount").toInt()!=t.active) setProperty("transferCount",t.active);
        if (property("transferFailures").toInt()!=t.failed) setProperty("transferFailures",t.failed);
        idle=resting;
        caption=idle?label("No transfers"):t.caption();
        detail=t.active && t.failed?label("Alert"):t.percent()>=0 && t.active?QString::number(t.percent())+" %":QString();
        auto hint=caption+(detail.isEmpty()?QString():" · "+detail);
        if (idle) hint=label("Transfers")+" · "+caption;
        if (t.speed) hint+=" · "+label("%1/s").arg(sizeText(t.speed));
        if (accessibleName()!=hint) {
            setToolTip(Qt::convertFromPlainText(hint));
            setAccessibleName(hint);
        }
        auto fm=fontMetrics();
        // Keep the hit area stable across percentage changes.
        const int full=55+fm.horizontalAdvance(caption)+qMax(fm.horizontalAdvance(detail),fm.horizontalAdvance("100 %"))+12;
        const int reduced=55+fm.horizontalAdvance(caption);
        if (room<full) detail.clear();
        if (room<reduced) caption.clear();
        const int w=caption.isEmpty()?32:detail.isEmpty()?reduced:full;
        if(width()!=w)setFixedWidth(w);
        activity.sync(this,t.running && t.percent()<0 && !t.failed);
        const double target=t.percent()<0?.22:t.percent()/100.;
        if (!qFuzzyCompare(1.+target,1.+lastTarget)) {
            lastTarget=target;
            progress.move(target,t.active && qAbs(value-target)<.05 && designFlag("fxPanel"));
        }
        update();
    }
    void showEvent(QShowEvent *e) override
    {
        QAbstractButton::showEvent(e);
        activity.sync(this,info.running && info.percent()<0 && !info.failed);
    }
    void hideEvent(QHideEvent *e) override { activity.stop(); QAbstractButton::hideEvent(e); }
    void enterEvent(QEnterEvent *e) override { QAbstractButton::enterEvent(e);update(); }
    void leaveEvent(QEvent *e) override { QAbstractButton::leaveEvent(e);update(); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const auto pal=palette();
        const bool paused=info.paused && !info.running;
        const QColor fg=pal.windowText().color(),base=pal.window().color();
        const auto signal=idle?designReadableAccent(pal.link().color(),base,fg):info.failed?tone(pal,Job::Failed):paused?tone(pal,Job::Paused):
            !info.active?tone(pal,info.cancelled?Job::Cancelled:Job::Done):designReadableAccent(pal.link().color(),base,fg);
        p.setBrush(dolphinMixColor(base,signal,underMouse()||isDown()?.22:expanded?.18:idle?.105:.14));
        p.setPen(hasFocus()?QPen(signal):QPen(Qt::NoPen));
        p.drawRoundedRect(QRectF(rect()).adjusted(.5,.5,-.5,-.5),8,8);
        const QRectF ring(6,height()/2.-9.5,19,19);
        if (idle) {
            glyph(p,Transfer,ring.center(),signal,1.08);
        } else {
        p.setPen(QPen(dolphinMixColor(base,signal,.32),2));
        p.setBrush(Qt::NoBrush);p.drawEllipse(ring);
        p.setPen(QPen(signal,2.1,Qt::SolidLine,Qt::RoundCap));
        if (info.running && info.percent()<0 && !info.failed)
            p.drawArc(ring,90*16-qRound(5760*activity.phase()),-90*16);
        else p.drawArc(ring,90*16,-qRound(qMax(.025,value)*5760));
        glyph(p,info.failed?Warning:paused?Pause:info.active?Transfer:info.cancelled?Stop:Check,ring.center(),signal,.82);
        }
        if (caption.isEmpty())return;
        const int d=detail.isEmpty()?0:fontMetrics().horizontalAdvance(detail)+8;
        p.setPen(fg);
        p.drawText(QRect(31,0,width()-d-51,height()),Qt::AlignLeft|Qt::AlignVCenter,caption);
        p.setPen(signal);
        if(d)p.drawText(QRect(width()-d-20,0,d,height()),Qt::AlignVCenter|Qt::AlignRight,detail);
        glyph(p,top!=expanded?Down:Up,QPointF(width()-11,height()/2.),idle?signal:fg,.75);
    }
};

class Row final : public QWidget {
    Job job{};
    Control *primary,*stop;
    QLabel *question=nullptr;
    Control *keep=nullptr,*confirm=nullptr;
    bool confirming=false;
    QIcon art;
    QString artStyle;
    Activity activity{this};
    DolphinTransition progress;
    qreal fraction=0, lastRatio=-1;
    int baseHeight() const { return qMax(98,fontMetrics().height()*3+47); }
    void layoutControls()
    {
        stop->move(width()-34,10);
        primary->move(width()-67,10);
        int h=baseHeight();
        if (confirming) {
            const int w=width(),gap=6;
            const int bh=qMax(32,fontMetrics().height()+12);
            const int left=keep->fontMetrics().horizontalAdvance(keep->text())+22;
            const int right=confirm->fontMetrics().horizontalAdvance(confirm->text())+22;
            const int available=w-left-right-2*gap;
            const bool wrap=available<question->fontMetrics().horizontalAdvance(question->text())+4;
            const int qw=qMax(1,wrap?w:available);
            const int qh=wrap?question->heightForWidth(qw):bh;
            question->setGeometry(0,h,qw,qh);
            if (wrap) h+=qh+gap;
            const bool stack=left+right+gap>w;
            keep->setFixedSize(stack?w:left,bh);
            keep->move(stack?0:w-left-right-gap,h);
            if (stack) h+=bh+gap;
            confirm->setFixedSize(stack?w:right,bh);
            confirm->move(stack?0:w-right,h);
            h+=bh+8;
        }
        if (minimumHeight()!=h)setFixedHeight(h);
    }
    void createConfirmation()
    {
        question=new QLabel(this);
        question->setObjectName("DolphinTransferQuestion");
        question->setWordWrap(true);
        question->setTextFormat(Qt::PlainText);
        keep=new Control(this,"DolphinTransferContinue",Keep,label("Continue"));
        confirm=new Control(this,"DolphinTransferConfirm",Confirm,label("Stop"));
        keep->setText(label("Continue"));
        confirm->setText(label("Stop"));
        connect(keep,&QAbstractButton::clicked,this,[this]{ resetConfirmation(true); });
        connect(confirm,&QAbstractButton::clicked,this,[this]{
            if (!confirming || !job.active() || !job.canCancel)return;
            const auto id=job.id;
            resetConfirmation();
            DolphinTransferJobs::instance()->cancel(id);
        });
    }
    void configure()
    {
        primary->setObjectName(job.active()?"DolphinTransferPause":job.state==Job::Failed?"DolphinTransferRetry":"DolphinTransferOpen");
        bool enabled=true;
        if(job.active()) {
            const bool paused=job.state==Job::Paused;
            primary->configure(paused?Resume:Pause,paused?label("Resume"):label("Pause"));
            enabled=job.canPause;
        } else if(job.state==Job::Failed && job.canRetry)
            primary->configure(Retry,label("Retry copy"));
        else {
            enabled=job.destUrl.isValid() && job.state==Job::Done;
            primary->configure(Folder,label("Open destination"));
        }
        primary->setVisible(enabled && !confirming);
        stop->configure(job.active()?Stop:Close,job.active()?label("Stop transfer"):label("Dismiss"));
        stop->setVisible(!confirming && (!job.active() || job.canCancel));
        if (confirming) {
            if (!question)createConfirmation();
            question->setText(label(job.extracting?"Stop this extraction?":job.moving?"Stop this move?":"Stop this copy?"));
            confirm->setAccessibleDescription(question->text()+" "+job.name);
        }
        layoutControls();
        if (question) {
            question->setVisible(confirming);
            keep->setVisible(confirming);
            confirm->setVisible(confirming);
        }
        update();
    }
public:
    std::function<void(const QUrl &)> open;
    std::function<void()> resizePanel;
    explicit Row(QWidget *parent):QWidget(parent),
        progress(this,190,[this](qreal v){fraction=v;update();})
    {
        setObjectName("DolphinTransferRow");
        primary=new Control(this,"DolphinTransferPause",Pause,{});
        stop=new Control(this,"DolphinTransferStop",Stop,{});
        connect(stop,&QAbstractButton::clicked,this,[this]{
            if (!job.active()) {
                DolphinTransferJobs::instance()->dismiss(job.id);
                return;
            }
            if (confirming || !job.canCancel)return;
            confirming=true;
            configure();
            resizePanel();
            keep->setFocus();
        });
        connect(primary,&QAbstractButton::clicked,this,[this]{
            auto *jobs=DolphinTransferJobs::instance();
            const auto id=job.id;
            if (confirming)return;
            if(job.active()) jobs->pause(id,job.state!=Job::Paused);
            else if(job.state==Job::Failed && job.canRetry) jobs->retry(id);
            else if(job.state==Job::Done && open) open(job.destUrl);
        });
    }
    bool resetConfirmation(bool restoreFocus=false)
    {
        if (!confirming)return false;
        confirming=false;
        configure();
        resizePanel();
        if (restoreFocus)stop->setFocus();
        return true;
    }
    bool awaitingConfirmation() const { return confirming; }
    void refreshArt()
    {
        artStyle=designIconStyle();
        const auto mime=QMimeDatabase().mimeTypeForFile(job.name,QMimeDatabase::MatchExtension);
        const bool folder=job.sourceCount>1 || mime.isDefault();
        const auto icon=folder?QStringLiteral("folder"):mime.iconName();
        art=folder?designArtwork(icon):designFileIcon(job.name,icon);
        if (art.isNull())art=QIcon::fromTheme(icon,QIcon::fromTheme(QStringLiteral("text-x-generic")));
        update();
    }
    void apply(const Job &value)
    {
        const bool fresh=!job.id || value.id!=job.id;
        const bool stateChange=fresh || job.state!=value.state || job.canPause!=value.canPause ||
            job.canCancel!=value.canCancel || job.canRetry!=value.canRetry;
        const bool sourceChange=fresh || value.name!=job.name || value.sourceCount!=job.sourceCount;
        const bool identity=sourceChange || job.error!=value.error || job.destination!=value.destination;
        job=value;
        if (fresh || !job.active() || !job.canCancel)confirming=false;
        if (stateChange) {
            const auto state=job.state==Job::Running?"running":job.state==Job::Paused?"paused":
                job.state==Job::Failed?"failed":job.state==Job::Done?"done":"cancelled";
            setProperty("state",state);
            configure();
        }
        if(identity) {
            setProperty("sourceName",job.name);
            auto text=job.name+" · "+job.destination;
            if (job.extracting) text=label("Extraction")+" · "+text;
            if (!job.error.isEmpty()) text+="\n"+job.error;
            setToolTip(Qt::convertFromPlainText(text));
            setAccessibleName(text);
        }
        if (sourceChange || artStyle!=designIconStyle())refreshArt();
        activity.sync(this,job.extracting && job.state==Job::Running && !job.total && !job.percent);
        const auto ratio=job.state==Job::Done?1.:job.total?double(job.bytes)/job.total:job.percent/100.;
        const qreal target=qBound(0.,ratio,1.);
        if (stateChange || !qFuzzyCompare(1.+target,1.+lastRatio)) {
            lastRatio=target;
            progress.move(target,!stateChange && qAbs(fraction-target)<.03 && designFlag("fxPanel"));
        }
        update();
    }
    void showEvent(QShowEvent *e) override
    {
        QWidget::showEvent(e);
        activity.sync(this,job.extracting && job.state==Job::Running && !job.total && !job.percent);
    }
    void hideEvent(QHideEvent *e) override { activity.stop(); QWidget::hideEvent(e); }
    void resizeEvent(QResizeEvent *) override { layoutControls(); }
    void changeEvent(QEvent *event) override
    {
        QWidget::changeEvent(event);
        if (event->type()==QEvent::FontChange)layoutControls();
        if (event->type()==QEvent::PaletteChange && job.id)refreshArt();
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto pal=palette();
        const auto fg=pal.windowText().color(),bg=pal.window().color();
        const auto sub=dolphinMixColor(bg,fg,.76);
        const auto color=tone(pal,job.state);
        const int w=width(),line=fontMetrics().height(),y=baseHeight()-line-21;
        art.paint(&p,QRect(2,11,34,34));
        const int span=qMax(1,w-(confirming?47:117));
        auto draw=[&](QRect rect,const QString &s,QColor ink,bool right=false) {
            p.setPen(ink);
            p.drawText(rect,Qt::AlignVCenter|(right?Qt::AlignRight:Qt::AlignLeft),
                       p.fontMetrics().elidedText(s,Qt::ElideMiddle,rect.width()));
        };
        auto f=font();f.setWeight(QFont::DemiBold);p.setFont(f);
        draw({45,8,span,line+1},job.sourceCount>1 ? label("%1 items").arg(job.sourceCount) : job.extracting && job.name.isEmpty()?label("Archive"):job.name,fg);
        f=font();f.setPointSizeF(qMax(8.,fontInfo().pointSizeF()-.75));p.setFont(f);
        const auto detail=job.extracting && job.destination.isEmpty()?label("Extraction"):
            label(job.extracting?"Extract to %1":job.moving?"Moving to %1":"Copying to %1").arg(job.destination);
        draw({45,10+line,span,line},detail,sub);
        const auto track=QRectF(1,y,w-2,5);
        p.setPen(Qt::NoPen);
        p.setBrush(dolphinMixColor(bg,fg,.11));p.drawRoundedRect(track,2.5,2.5);
        QLinearGradient fill(track.topLeft(),track.topRight());
        fill.setColorAt(0,job.state==Job::Running?dolphinMixColor(color,pal.link().color(),.6):color);
        fill.setColorAt(1,color);
        p.setBrush(fill);
        if (job.extracting && job.state==Job::Running && !job.total && !job.percent) {
            const auto part=(w-2)*.24;
            const auto phase=1.-qAbs(2.*activity.phase()-1.);
            p.drawRoundedRect(QRectF(1+phase*(w-2-part),y,part,5),2.5,2.5);
        } else p.drawRoundedRect(QRectF(1,y,(w-2)*fraction,5),2.5,2.5);
        const auto percent=job.state==Job::Done?100:job.total?qMin(100,int(100.*job.bytes/job.total)):job.percent;
        const bool known=job.total || job.state==Job::Done || percent>0;
        const QString mark=known && job.state!=Job::Failed?QString::number(percent)+" %":QString();
        const int left=p.fontMetrics().horizontalAdvance(mark);
        const int dy=baseHeight()-line-9;
        if (left)draw({1,dy,left,line},mark,color);
        QString hint;
        if (job.state==Job::Failed)hint=job.error.isEmpty()?label("Transfer failed"):job.error;
        else if (job.state==Job::Cancelled)hint=label("Cancelled");
        else if (job.state==Job::Paused)hint=label("Paused");
        else if (job.state==Job::Done)hint=label("Completed");
        else if (job.speed) {
            hint=label("%1/s").arg(sizeText(job.speed));
            if (job.total>job.bytes)hint+=" · "+duration((job.total-job.bytes)/job.speed);
        } else hint=job.extracting?label("Extracting…"):job.bytes || job.percent ? label("In progress") : label("Preparing…");
        if (job.state==Job::Failed) {
            draw({1,dy,w-3,line},hint,color);
        } else {
            const int right=qMin(w/2,p.fontMetrics().horizontalAdvance(hint)+1);
            draw({w-right-2,dy,right,line},hint,sub,true);
            const auto sizes=job.total?label("%1 of %2").arg(sizeText(job.bytes),sizeText(job.total)):sizeText(job.bytes);
            if((!job.extracting || job.total || job.bytes) && w-right-left>60)draw({left+10,dy,w-right-left-19,line},sizes,sub);
        }
        p.setPen(dolphinMixColor(bg,fg,.12)); p.drawLine(0,height()-1,w,height()-1);
    }
};

class Panel final : public QWidget {
    DolphinTransferJobs *jobs;
    QPointer<Badge> bottom,top;
    QPointer<QAction> topAction;
    QAction *history;
    QMainWindow *const owner;
    QWidget *const footer;
    Control *fold,*pin,*batch,*clear;
    QScrollArea *area;
    QWidget *list;
    QVBoxLayout *stack;
    QHash<quint64,Row*> views;
    Totals info{QList<Job>{}};
    // Pinning controls availability of the badge, never the popup.
    bool expanded=false,atTop=false,shown=false,pinned=false;
    int lastBarWidth=-1, lastOwnerWidth=-1;
    QFont lastFont;
    QTimer autoFold;
    QLabel *empty;
    int header=80,foot=45;
    quint64 latest=0, firstError=0;
    QTimer expire,sample;
    QList<quint64> speeds;
    QGraphicsOpacityEffect *alpha;
    DolphinTransition flight;
    std::function<void()> changed;
    std::function<void(const QUrl &)> navigate;

    Badge *anchor() const { return atTop?top.data():bottom.data(); }
    void transition(qreal v)
    {
        if (v<=0 && !expanded) {
            hide();
            releaseRows();
            return;
        }
        alpha->setEnabled(v<1.);
        if (v<1.)alpha->setOpacity(v);
        position();
    }
    void paintGraph(QPainter &p,int end,int bottomY,const QPalette &pal)
    {
        const auto peak=*std::max_element(speeds.cbegin(),speeds.cend());
        const qreal step=98./qMax<qsizetype>(7,speeds.size()-1);
        QPainterPath curve;
        for (int i=0;i<speeds.size();++i) {
            const QPointF point(end-(speeds.size()-1-i)*step,
                    bottomY-20.*speeds.at(i)/qMax<quint64>(1,peak));
            if(i==0)curve.moveTo(point);else curve.lineTo(point);
        }
        p.setPen(QPen(tone(pal,Job::Running),1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);p.drawPath(curve);
    }
    bool showVolume() const
    {
        return (!info.failed || info.active) && (clear->isHidden() || batch->isHidden()) &&
               (info.unknown || info.total) && !(info.extractions && info.unknown);
    }
    void position()
    {
        auto *win=owner;
        auto *b=anchor();
        if (!win || !b || !isVisible())return;
        const int room=qMax(0,win->width()-20);
        const int w=qMin(room,qMax(418,fontMetrics().averageCharWidth()*51));
        const int pad=panelGap;
        const auto bar=b->parentWidget();
        const int edge=bar && b->isVisible()?bar->mapTo(win,atTop?QPoint(0,bar->height()):QPoint()).y():
            atTop?0:win->height();
        const int limit=qMax(1,(atTop?win->height()-edge:edge)-2*pad);
        foot=(!batch->isHidden() || !clear->isHidden() || showVolume())?45:0;
        int contentHeight=stack->count()?0:qMax(58,2*fontMetrics().height()+16);
        for (int i=0;i<qMin(4,stack->count());++i)
            contentHeight+=stack->itemAt(i)->widget()->minimumHeight();
        header=qMax(76,2*fontMetrics().height()+39);
        const int h=qMin(limit,header+foot+contentHeight);
        const int slide=qRound((1.-flight.value())*11)*(atTop?-1:1);
        const int right=bar && b->isVisible()?bar->mapTo(win,QPoint(bar->width(),0)).x():win->width();
        const int left=qBound(10,right-w-10,qMax(10,win->width()-w-10));
        setGeometry(left,(atTop?edge+pad:edge-pad-h)+slide,w,h);
        area->setGeometry(12,header,w-24,qMax(0,h-header-foot));
        empty->setGeometry(area->geometry());
        fold->move(w-46,11);
        pin->move(w-81,11);
        const int maxButton=qMax(0,(w-26)/2);
        const int bw=qMin(maxButton,fontMetrics().horizontalAdvance(batch->caption)+42);
        batch->setFixedWidth(bw);
        batch->move(w-11-bw,h-foot+7);
        const int cw=qMin(maxButton,fontMetrics().horizontalAdvance(clear->caption)+40);
        clear->setFixedWidth(cw);
        clear->move(batch->isVisible()?10:w-11-cw,h-foot+7);
    }

    void updatePin()
    {
        pin->setChecked(pinned);
        pin->configure(Pin,pinned?label("Unpin transfer indicator"):label("Pin transfer indicator"));
        pin->setVisible(designTransfersEnabled());
    }

    void savePin()
    {
        const auto path=designConfigPath("dolphin-design.json");
        QLockFile lock(path+".lock");
        // Patch just this flag on the latest saved profile. Never serialize
        // an in-progress preview or overwrite a damaged settings file.
        const auto change=[&] {
            if (!lock.tryLock(0) || QFileInfo(path).isSymLink()) return false;
            const auto doc=designDocument(path);
            if (!doc || (QFileInfo::exists(path) && !designValidPreset(*doc))) return false;
            auto next=doc->isEmpty()?designDefaults():*doc;
            next["transferPinned"]=!pinned;
            if (!designWriteJson(path,next)) return false;
            designPreferences()["transferPinned"]=!pinned;
            return true;
        };
        if (!change()) {
            updatePin();
            QToolTip::showText(pin->mapToGlobal(QPoint(0,0)),label("Could not save the pin setting."),pin);
            return;
        }
        // Keep the page in other Dolphin windows in sync without forcing
        // the settings dialog to save unrelated changes.
        for (auto *w : QApplication::topLevelWidgets())
            if (w->inherits("DolphinMainWindow"))
                QCoreApplication::postEvent(w,new QEvent(studioChangedEvent()));
        layoutChanged(atTop);
    }

    void setExpanded(bool showPanel)
    {
        if (showPanel==expanded) return;
        autoFold.stop();
        expanded=showPanel;
        if (expanded) {
            transition(flight.value());
            show();
            raise();
            qApp->installEventFilter(this);
            syncRows();
            area->verticalScrollBar()->setValue(0);
        } else {
            qApp->removeEventFilter(this);
            sample.stop();
            for(auto *r:std::as_const(views)) r->resetConfirmation();
        }
        updateBadges();
        flight.move(expanded?1.:0.,designFlag("fxPanel"));
    }

    void toggle() { setExpanded(!expanded); }
    void releaseRows()
    {
        for (auto *r:std::as_const(views)) {
            stack->removeWidget(r);
            r->hide();
            r->deleteLater();
        }
        views.clear();
    }
    void syncRows()
    {
        if (!expanded)return;
        QSet<quint64> present;
        int n=0;
        // Keep errors and ongoing work above old results. Maintain the
        // tracker order within each group and reuse widgets on progress ticks.
        const auto snapshot=jobs->items();
        QList<const Job *> ordered;
        ordered.reserve(snapshot.size());
        for (const auto &j:snapshot) if (j.state==Job::Failed) ordered.append(&j);
        for (const auto &j:snapshot) if (j.active()) ordered.append(&j);
        for (const auto &j:snapshot) if (!j.active() && j.state!=Job::Failed) ordered.append(&j);
        const auto error=info.failed && !ordered.isEmpty()?ordered.first()->id:0;
        if (error && error!=firstError) area->verticalScrollBar()->setValue(0);
        firstError=error;
        for (const auto *entry:std::as_const(ordered)) {
            const auto &j=*entry;
            present.insert(j.id);
            auto *row=views.value(j.id);
            if (!row) {
                row=new Row(list);
                views.insert(j.id,row);
                row->resizePanel=[this,row]{
                    if (!expanded)return;
                    if (row->awaitingConfirmation()) {
                        for (auto *other:std::as_const(views))
                            if (other!=row) other->resetConfirmation();
                        // Wait for the scroll layout to update before revealing both buttons.
                        QTimer::singleShot(0,row,[this,row]{
                            if (expanded && row->awaitingConfirmation() && row->isVisible())
                                area->ensureWidgetVisible(row,0,0);
                        });
                    }
                    position();
                };
                row->open=[this](const QUrl &url){
                    const QUrl location=url;
                    setExpanded(false);
                    navigate(location);
                };
            }
            if (n>=stack->count() || stack->itemAt(n)->widget()!=row) {
                if (!row->isHidden()) stack->removeWidget(row);
                stack->insertWidget(n,row);
                row->show();
            }
            row->apply(j);
            ++n;
        }
        for (auto i=views.begin();i!=views.end();) {
            if(present.contains(i.key())){++i;continue;}
            auto *r=i.value();
            stack->removeWidget(r);r->hide();r->deleteLater();
            i=views.erase(i);
        }
        empty->setVisible(n==0);
        area->setVisible(n!=0);
        clear->setVisible(n>info.active+info.failed);
        const auto caption=info.suspendable?label("Pause all"):label("Resume all");
        batch->configure(info.suspendable?Pause:Resume,caption);
        batch->caption=caption;
        // Ark can cancel an extraction but cannot always pause it. Do not
        // offer "Pause all" for a group only partially supporting the action.
        const bool allControllable=std::none_of(snapshot.cbegin(),snapshot.cend(),[](const Job &j){
            return j.active() && !j.canPause;
        });
        batch->setVisible(allControllable && (info.suspendable || info.resumable));
        if ((!info.runningCopies && !info.speed) || !designFlag("transferGraph")) {
            sample.stop();
            speeds.clear();
        }
        else if (!sample.isActive())sample.start();
        position();
        update();
    }
    void sync()
    {
        const auto &items=jobs->items();
        const quint64 first=items.isEmpty()?0:items.first().id;
        const bool fresh=first>latest;
        if (fresh && items.first().batch==first) speeds.clear();
        latest=qMax(latest,first);
        const bool wasActive=info.active;
        info=Totals(items);
        history->setEnabled(!items.isEmpty() || (pinned && designTransfersEnabled()));
        if (info.active || info.failed || items.isEmpty()) autoFold.stop();
        // Changes only refresh the badge. Only a user action opens details.
        if (items.isEmpty()) {
            expire.stop();speeds.clear();shown=false;
            if (!pinned) setExpanded(false);
        } else if (info.active || info.failed) {
            expire.stop();shown=true;
        } else if (fresh || wasActive || (shown && !expire.isActive())) {
            shown=true;
            expire.start(3600);
        }
        if (expanded && designFlag("transferAutoFold",false) && !info.failed && !info.active &&
            (wasActive || fresh) && !items.isEmpty()) autoFold.start(3600);
        updateBadges();
        syncRows();
    }
    void updateBadges()
    {
        if (!bottom || !topAction || !top)return;
        const bool showIndicator=(shown || pinned || expanded) && designTransfersEnabled();
        const bool idle=jobs->items().isEmpty() || (!shown && !info.active && !info.failed);
        auto *bar=bottom->parentWidget();
        lastBarWidth=bar->width();
        lastOwnerWidth=owner->width();
        lastFont=bottom->font();
        const int room=lastBarWidth-(lastBarWidth>510?236:188);
        const bool previous=!bottom->isHidden();
        const bool beforeTop=topAction->isVisible();
        const int lastTop=top->width();
        if (showIndicator) {
            if (atTop) top->sync(info,lastOwnerWidth>=1060?220:32,expanded,idle);
            else bottom->sync(info,qMax(0,room),expanded,idle);
        }
        bottom->setVisible(showIndicator && !atTop);
        topAction->setVisible(showIndicator&&atTop);
        if (previous!=!bottom->isHidden() || beforeTop!=topAction->isVisible() ||
            (topAction->isVisible() && lastTop!=top->width()))changed();
        if (expanded) QTimer::singleShot(0,this,[this]{position();});
    }
public:
    Panel(QMainWindow *win, QWidget *status, QHBoxLayout *row, QToolBar *bar, QAction *tail,
          QAction *entry, std::function<void()> refresh, std::function<void(const QUrl &)> go)
        :QWidget(win),jobs(DolphinTransferJobs::instance()),history(entry),owner(win),footer(status),
         flight(this,195,[this](qreal v){transition(v);}),changed(std::move(refresh)),navigate(std::move(go))
    {
        setObjectName("DolphinTransferPanel");
        setAccessibleName(label("Transfers"));
        hide();
        bottom=new Badge(status,false);
        row->addWidget(bottom);
        top=new Badge(bar,true);
        topAction=bar->insertWidget(tail,top);
        topAction->setVisible(false);
        connect(bottom,&QAbstractButton::clicked,this,[this]{toggle();});
        connect(top,&QAbstractButton::clicked,this,[this]{toggle();});
        connect(history,&QAction::triggered,this,[this]{setExpanded(true);});
        alpha=new QGraphicsOpacityEffect(this);
        setGraphicsEffect(alpha);alpha->setEnabled(false);
        fold=new Control(this,"DolphinTransferFold",Down,label("Collapse transfers"));
        connect(fold,&QAbstractButton::clicked,this,[this]{setExpanded(false);});
        pin=new Control(this,"DolphinTransferPin",Pin,{});
        pin->setCheckable(true);
        connect(pin,&QAbstractButton::clicked,this,[this]{savePin();});
        empty=new DolphinElidedLabel(Qt::ElideRight,this);
        empty->setText(label("Copies, moves and extractions will appear here."));
        empty->setObjectName("DolphinTransferEmpty");
        empty->setAlignment(Qt::AlignCenter);
        empty->setWordWrap(true);
        empty->hide();
        area=new QScrollArea(this);
        area->setFrameShape(QFrame::NoFrame);
        area->setWidgetResizable(true);
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        area->setStyleSheet("QScrollArea {border: none; background: transparent;}");
        list=new QWidget;
        stack=new QVBoxLayout(list);
        stack->setContentsMargins(5,0,5,0);
        stack->setAlignment(Qt::AlignTop);stack->setSpacing(0);
        area->setWidget(list);
        list->setAutoFillBackground(false);
        area->viewport()->setAutoFillBackground(false);
        batch=new Control(this,"DolphinTransferBatch",Pause,label("Pause all"));
        clear=new Control(this,"DolphinTransferClear",Clear,label("Clear finished transfers"));
        clear->caption=label("Clear finished");
        connect(clear,&QAbstractButton::clicked,jobs,&DolphinTransferJobs::clearFinished);
        connect(batch,&QAbstractButton::clicked,this,[this]{
            const bool suspend=info.suspendable;
            const auto snapshot=jobs->items();
            for (const auto &item:snapshot) {
                if (item.canPause && item.state==(suspend?Job::Running:Job::Paused))
                    jobs->pause(item.id,suspend);
            }
        });
        autoFold.setSingleShot(true);
        connect(&autoFold,&QTimer::timeout,this,[this]{
            if (!info.active && !info.failed && designFlag("transferAutoFold",false))setExpanded(false);
        });
        expire.setSingleShot(true);
        connect(&expire,&QTimer::timeout,this,[this]{
            if (!info.active && !info.failed) { shown=false;updateBadges(); }
        });
        sample.setInterval(600);
        connect(&sample,&QTimer::timeout,this,[this]{
            if (!isVisible() || !expanded || !info.running || !designFlag("transferGraph")) {
                sample.stop();return;
            }
            speeds.append(info.speed);
            if (speeds.size()>36)speeds.removeFirst();
            update();
        });
        // A newly attached window inherits live jobs and unresolved errors,
        // without replaying old completion notifications.
        if (!jobs->items().isEmpty()) latest=jobs->items().first().id;
        pinned=designFlag("transferPinned");
        atTop=designTransfersOnTop() && !bar->isHidden();
        updatePin();
        fold->configure(atTop?Up:Down,label("Collapse transfers"));
        jobs->watch(this,[this]{sync();});
        sync();
    }
    bool inFooter() const { return bottom && !bottom->isHidden(); }
    int toolbarWidth() const { return topAction && topAction->isVisible() && top?top->width()+8:0; }
    void layoutChanged(bool topAvailable)
    {
        const bool next=designTransfersOnTop() && topAvailable;
        const bool wasPinned=pinned;
        pinned=designFlag("transferPinned");
        if (!designFlag("transferAutoFold",false)) autoFold.stop();
        if (!designTransfersEnabled() && expanded && !pin->isHidden()) setExpanded(false);
        const bool changedSettings=pinned!=wasPinned || pin->isHidden()==designTransfersEnabled();
        const bool moved=next!=atTop;
        if (changedSettings) {
            updatePin();
            history->setEnabled(!jobs->items().isEmpty() || (pinned && designTransfersEnabled()));
        }
        if (next!=atTop) {
            atTop=next;
            fold->configure(atTop?Up:Down,label("Collapse transfers"));
        }
        // Selection changes also request layout. Only measure and repaint
        // the indicator when its available space, font or settings changed.
        if (changedSettings || moved || lastBarWidth!=footer->width() ||
            lastOwnerWidth!=owner->width() || (bottom && lastFont!=bottom->font()))
            updateBadges();
        if(expanded)position();
    }
protected:
    bool eventFilter(QObject *watched,QEvent *event) override
    {
        if (!expanded)return false;
        if ((event->type()==QEvent::ShortcutOverride || event->type()==QEvent::KeyPress) &&
            static_cast<QKeyEvent*>(event)->key()==Qt::Key_Escape) {
            auto *w=qobject_cast<QWidget *>(watched);
            if (w && w->window()==owner){
                if (event->type()==QEvent::ShortcutOverride) {
                    event->accept();
                    return true;
                }
                for (auto *r:std::as_const(views)) if (r->resetConfirmation(true))return true;
                setExpanded(false);
                if(anchor() && anchor()->isVisible())anchor()->setFocus();
                return true;
            }
        } else if(event->type()==QEvent::MouseButtonPress) {
            const auto pt=static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
            auto *b=anchor();
            if (!rect().contains(mapFromGlobal(pt)) && (!b || !b->isVisible() || !b->rect().contains(b->mapFromGlobal(pt))))
                setExpanded(false);
        } else if (watched==owner && event->type()==QEvent::WindowDeactivate) {
            // Without Plasma's notification service KDE may auto-show a
            // progress widget. This must not close a manually opened list.
            QTimer::singleShot(0,this,[this] {
                auto *front=QApplication::activeWindow();
                if (front && front->inherits("KWidgetJobTrackerPrivate::ProgressWidget")) return;
                setExpanded(false);
            });
        } else if (watched==owner && event->type()==QEvent::Hide)
            setExpanded(false);
        return false;
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const auto pal=palette();
        const auto bg=pal.window().color(),fg=pal.windowText().color(),accent=pal.link().color();
        const auto base=dolphinMixColor(bg,fg,.028);
        const auto sub=dolphinMixColor(base,fg,.74);
        const auto edge=dolphinMixColor(base,fg,.15);
        const QRectF box=QRectF(rect()).adjusted(.5,.5,-.5,-.5);
        QLinearGradient surface(0,0,0,header);
        // Blend only the background into the view. Keep the text, controls and
        // progress bars solid without capturing the underlying file list.
        const int transparency=designPreferences().value("transferTransparency").toInt(defaultTransferTransparency);
        auto tint=dolphinMixColor(base,accent,.085), body=base;
        const qreal opacity=1.-qBound(0,transparency,maxTransferTransparency)/100.;
        tint.setAlphaF(opacity);
        body.setAlphaF(opacity);
        surface.setColorAt(0,tint);
        surface.setColorAt(1,body);
        p.setPen(edge);p.setBrush(surface);p.drawRoundedRect(box,15,15);
        p.setPen(edge);
        p.drawLine(1,header-1,width()-2,header-1);
        if (foot) p.drawLine(1,height()-foot,width()-2,height()-foot);
        auto f=font(); f.setWeight(QFont::DemiBold);f.setPointSizeF(fontInfo().pointSizeF()+2);
        p.setFont(f);p.setPen(fg);
        const auto title=label("Transfers");
        glyph(p,Transfer,QPointF(26,25.5),designReadableAccent(accent,bg,fg),1.25);
        p.drawText(44,9,width()-133,33,Qt::AlignVCenter|Qt::AlignLeft,p.fontMetrics().elidedText(title,Qt::ElideRight,qMax(0,width()-133)));
        const int x=54+p.fontMetrics().horizontalAdvance(title);
        p.setFont(font());
        if(info.active && x<width()-117) {
            p.setPen(Qt::NoPen);p.setBrush(dolphinMixColor(base,accent,.21));
            p.drawRoundedRect(QRect(x,16,30,20),6,6);
            p.setPen(designReadableAccent(accent,bg,fg));
            p.drawText(x,16,30,20,Qt::AlignCenter,QString::number(info.active));
        }
        auto status=jobs->items().isEmpty()?label("No transfers in progress"):info.failed?label("Action required"):info.running?
            label("%1 active").arg(info.running):info.paused?label("Paused"):info.caption();
        if (!info.failed && info.running && info.paused)
            status+=" · "+label("%1 paused").arg(info.paused);
        const auto summary=info.speed?label("%1/s").arg(sizeText(info.speed))+"   ·   "+status:status;
        const bool graph=designFlag("transferGraph") && (info.runningCopies || info.speed) && width()>340;
        const int avail=width()-(graph?144:36);
        p.setPen(sub);
        p.drawText(18,header-34,avail,24,Qt::AlignVCenter|Qt::AlignLeft,
                   fontMetrics().elidedText(summary,Qt::ElideRight,avail));
        if (graph && speeds.size()>1) paintGraph(p,width()-18,header-12,pal);
        if (showVolume()) {
            const auto text=info.unknown?label("Calculating size…"):label("%1 of %2").arg(sizeText(info.bytes),sizeText(info.total));
            p.setPen(sub);
            p.drawText(17,height()-foot,width()/2-18,foot,Qt::AlignVCenter|Qt::AlignLeft,
                       fontMetrics().elidedText(text,Qt::ElideRight,width()/2-18));
        }
    }
};
} // namespace TransferUI
