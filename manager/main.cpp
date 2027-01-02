// SPDX-License-Identifier: GPL-2.0-or-later
#include <QtWidgets/QtWidgets>
#include "swatch.h"
#include "../src/dolphin-basket-shortcut.h"

namespace {
QLabel *text(const QString &value, const char *style, bool wrap = false)
{
    auto *w = new QLabel;
    w->setTextFormat(Qt::PlainText);
    w->setObjectName(style);
    w->setWordWrap(wrap);
    w->setText(value);
    w->setAttribute(Qt::WA_TransparentForMouseEvents);
    return w;
}

// Some widget styles compute an empty bevel for buttons whose content
// is drawn by child widgets. The entire visible row must be clickable.
class FullButton final : public QPushButton {
public:
    using QPushButton::QPushButton;
protected:
    bool hitButton(const QPoint &point) const override { return rect().contains(point); }
};

// Use the label's actual (bold) font and the space left by the row actions.
class BackupName final : public QLabel {
    const QString fullName;
public:
    explicit BackupName(const QString &name) : fullName(name.simplified())
    {
        setObjectName("strong");
        setTextFormat(Qt::PlainText);
        setAccessibleName(fullName);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        setText(fullName);
    }
protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        setText(fontMetrics().elidedText(fullName,Qt::ElideRight,contentsRect().width()));
    }
};

QPushButton *button(const QString &title, const char *style, const QString &id)
{
    auto *w = new FullButton(title);
    w->setAccessibleName(title);
    w->setObjectName(style);
    w->setProperty("action", id);
    w->setCursor(Qt::PointingHandCursor);
    return w;
}

// Keep the indicator legible across native Qt styles and all four palettes.
class Choice final : public QComboBox {
public:
    using QComboBox::QComboBox;
protected:
    void paintEvent(QPaintEvent *event) override
    {
        QComboBox::paintEvent(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(palette().color(QPalette::WindowText),1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        const int x=isRightToLeft()?16:width()-16, y=height()/2;
        p.drawPolyline(QPolygon{QPoint(x-4,y-2),QPoint(x,y+2),QPoint(x+4,y-2)});
    }
};

void clearBox(QBoxLayout *box)
{
    while (auto *item = box->takeAt(0)) {
        if (auto *w = item->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete item;
    }
}

class Picture final : public QAbstractButton {
public:
    QPixmap wallpaper, preview;
    Picture()
    {
        setMinimumHeight(190);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setCursor(Qt::PointingHandCursor);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        clip.addRoundedRect(rect(),11,11);
        p.setClipPath(clip);
        p.fillRect(rect(),QColor("#495a8c"));
        if (!wallpaper.isNull())
            p.drawPixmap(rect(),wallpaper);
        QRect frame(QPoint(),preview.size().scaled(width()*.82,height()*.84,Qt::KeepAspectRatio));
        frame.moveCenter(rect().center());
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0,0,0,60));
        p.drawRoundedRect(frame.adjusted(-3,0,3,6),7,7);
        p.save();
        QPainterPath path;
        path.addRoundedRect(frame,6,6);
        p.setClipPath(path);
        p.drawPixmap(frame,preview);
        p.restore();
        if (hasFocus() || underMouse()) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor("#acd2ff"),2));
            p.drawRoundedRect(rect().adjusted(1,1,-1,-1),10,10);
        }
    }
};


using Action = std::function<void()>;

QVBoxLayout *column(QWidget *w, int pad=0, int gap=8)
{
    auto *box = new QVBoxLayout(w);
    box->setContentsMargins(pad,pad,pad,pad);
    box->setSpacing(gap);
    return box;
}

QHBoxLayout *line(int gap=10)
{
    auto *box = new QHBoxLayout;
    box->setContentsMargins(0,0,0,0);
    box->setSpacing(gap);
    return box;
}

QWidget *copyBlock(const QString &title, const QString &subtitle, const char *role="strong")
{
    auto *w = new QWidget;
    auto *b = column(w,0,3);
    b->addWidget(text(title,role,true));
    if (!subtitle.isEmpty()) b->addWidget(text(subtitle,"sub",true));
    w->setAttribute(Qt::WA_TransparentForMouseEvents);
    w->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    return w;
}

class Switch final : public QCheckBox {
    QColor tint, foreground;
    qreal value=0;
    QVariantAnimation movement;
public:
    Switch(const QString &label, QColor color, QColor fg, bool reduced)
        : QCheckBox(label), tint(color), foreground(fg)
    {
        setMinimumHeight(36);
        movement.setDuration(reduced?0:145);
        movement.setEasingCurve(QEasingCurve::OutCubic);
        connect(&movement,&QVariantAnimation::valueChanged,this,[this](const QVariant &v){value=v.toReal();update();});
        connect(this,&QCheckBox::toggled,this,[this](bool on){
            movement.stop();
            if (!isVisible() || !movement.duration()) { value=on?1:0;update();return; }
            movement.setStartValue(value);
            movement.setEndValue(on?1.:0.);
            movement.start();
        });
    }
    bool hitButton(const QPoint &p) const override { return rect().contains(p); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal cy=height()/2.;
        QFont label=font();
        label.setPixelSize(13);
        label.setWeight(QFont::DemiBold);
        p.setFont(label);
        p.setPen(foreground);
        p.drawText(rect().adjusted(2,0,-42,0),Qt::AlignVCenter|Qt::AlignLeft,text());
        p.setPen(hasFocus()?QPen(foreground,1):QPen(Qt::NoPen));
        p.setBrush(isChecked()?tint:QColor("#767f90"));
        p.drawRoundedRect(QRectF(width()-36,cy-10,34,20),10,10);
        p.setPen(Qt::NoPen);
        p.setBrush(tint.lightness()>150 && isChecked()?QColor("#182a40"):QColor("#ffffff"));
        p.drawEllipse(QPointF(width()-26+value*14,cy),7.,7.);
    }
};

class Manager final : public QWidget {
    const QString python, script, root;
    const bool fr;
    bool removing, running=false, english;
    int page=0;
    QString theme="onyx", job, detail, message, log, accent, ink, muted, positive;
    QByteArray pending;
    QStringList retry;
    QJsonObject data, icons, release;
    const QStringList keys{"onyx","graphite","slate","porcelain"};
    struct ThemeColors {
        const char *base, *side, *chrome, *panel, *accent;
    };
    static ThemeColors colorsFor(const QString &key)
    {
        if (key=="onyx") return {"#181818","#283c5a","#252b36","#171819","#82bdff"};
        if (key=="slate") return {"#171f2b","#435c74","#304458","#182233","#92def3"};
        if (key=="porcelain") return {"#ffffff","#d5ddef","#e4e9f2","#ffffff","#2365ab"};
        return {"#1a1b1e","#41454c","#343941","#181a1d","#adcffc"};
    }
    QString initialTheme() const
    {
        const auto current=field("theme");
        return keys.contains(current) ? current : installed() ? QStringLiteral("graphite") : keys.first();
    }
    QVBoxLayout *rail, *panel;
    QScrollArea *scroll=new QScrollArea;
    QFrame *side=new QFrame;
    QProcess *process=new QProcess(this);
    QProgressBar *meter=new QProgressBar;
    QLabel *status=text({},"status",true);
    QWidget *content=nullptr;
    QTimer toast;
    QTimer monitor;
    QProcess *probe=new QProcess(this);
    #include "customization.h"

    QString t(const char *en, const char *french) const { return QString::fromUtf8(fr ? french : en); }
    QString field(const char *name) const { return data.value(QLatin1String(name)).toString(); }
    bool flag(const char *name) const { return data.value(QLatin1String(name)).toBool(); }
    QString asset(const QString &p) const { return root + "/resources/" + p; }
    QJsonObject prefs() const { return data["preferences"].toObject(); }
    bool installed() const { return !field("installed").isEmpty(); }
    bool broken() const { return !data["damaged"].toArray().isEmpty(); }
    bool isOpen() const { return field("code")=="open"; }
    bool blocked() const { return !field("error").isEmpty() && !isOpen(); }
    bool beta() const { return prefs()["channel"].toString()=="beta"; }
    bool reduced() const
    {
        const auto dir=QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        const QSettings kde(dir+"/kdeglobals",QSettings::IniFormat);
        return prefs()["reduced"].toBool() || kde.value("KDE/AnimationDurationFactor",1).toDouble()==0;
    }
    bool localUpdate() const { return installed() && !flag("olderKit") && field("installed")!=field("version"); }
    QJsonObject scheduledCheck() const { return data.value("scheduledCheck").toObject(); }
    QString onlineVersion() const
    {
        if (release.contains("checked"))
            return release.value("available").toBool() ? release.value("version").toString() : QString();
        const auto cached=scheduledCheck();
        return cached.value("available").toBool() ? cached.value("latest").toString() : QString();
    }
    QString name(const QString &key) const
    {
        if (key=="onyx") return "Onyx";
        if (key=="graphite") return "Graphite";
        if (key=="slate") return t("Slate","Ardoise");
        if (key=="porcelain") return t("Porcelain","Porcelaine");
        return t("System","Système");
    }
    QString read(const QString &p) const
    {
        QFile f(asset(p));
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }
    QIcon icon(const QString &id, const QString &color={}) const
    {
        if (id.isEmpty() || icons.value(id).toString().isEmpty()) return {};
        const QString svg = QStringLiteral("<svg xmlns='http://www.w3.org/2000/svg' width='48' height='48' viewBox='0 0 24 24'>"
            "<path stroke='%1' stroke-width='1.8' fill='none' stroke-linecap='round' stroke-linejoin='round' d='%2'/></svg>")
            .arg(color.isEmpty()?muted:color,icons[id].toString());
        QPixmap pm;
        pm.loadFromData(svg.toUtf8(),"SVG");
        QIcon result(pm);
        result.addPixmap(pm,QIcon::Active);
        return result;
    }
    QIcon sample(const QString &key)
    {
        const auto colors=colorsFor(key);
        QPixmap pm(90,60);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(QColor(colors.side));
        p.setPen(QColor("#737d8e"));
        p.drawRoundedRect(QRectF(1,1,88,58),8,8);
        p.fillRect(25,14,61,42,QColor(colors.base));
        const QColor dots[]{"#eac161","#81bdff","#ae93ef","#74d7be","#ef9262","#e989b4"};
        for (int n=0;n<6;n++) p.fillRect(34+n%3*16,22+n/3*15,11,9,dots[n]);
        p.fillRect(9,6,11,3,QColor("#cfd8e9"));
        return QIcon(pm);
    }
    void skin()
    {
        const auto look=prefs()["follow"].toBool(true)?theme:"graphite";
        const bool light=look=="porcelain", slate=look=="slate", onyx=look=="onyx";
        ink=light?"#202532":"#f2f5fa";
        muted=light?"#56647a":"#bec9d8";
        accent=light?"#2365ab":slate?"#9ddcff":onyx?"#89c4ff":"#abcefb";
        positive=light?"#09764f":"#96e0c3";
        paper=light?"#fafafa":slate?"#171f2b":onyx?"#191919":"#1b1c20";
        surface=light?"#ffffff":slate?"#203044":onyx?"#252932":"#25272d";
        divider=light?"#dce1ea":slate?"#38495d":"#393c44";
        chosen=light?"#d8e8fd":slate?"#2f5069":onyx?"#34465e":"#334455";
        auto css=read("manager.qss");
        css.replace("@ink",ink).replace("@sub",muted).replace("@accent",accent).replace("@green",positive)
           .replace("@base",paper)
           .replace("@rail",light?"#eff0f3":slate?"#1b2838":onyx?"#202328":"#212328")
           .replace("@surface",surface)
           .replace("@edge",divider)
           .replace("@hover",light?"#e1ebf7":slate?"#384f67":"#393e47")
           .replace("@chosen",chosen)
           .replace("@button",light?"#ebeff4":slate?"#2c425c":"#33363e")
           .replace("@contrast",light?"#ffffff":"#11283e").replace("@red",light?"#a93932":"#ffb1b5");
        if (styleSheet()!=css) setStyleSheet(css);
    }
    QPushButton *control(const QString &title, const char *role, const QString &id, Action fn,
                         const QString &symbol={})
    {
        auto *b=button(title,role,id);
        if (!symbol.isEmpty()) {
            b->setIcon(icon(symbol,QString(role)=="primary"?(accent=="#2365ab"?"#ffffff":"#11283e"):ink));
            b->setIconSize(QSize(18,18));
        }
        connect(b,&QPushButton::clicked,this,[this,fn]{if (!running) fn();});
        return b;
    }
    QPushButton *tool(const QString &title, const QString &id, const QString &symbol, Action fn, bool active=false)
    {
        auto *b=control({},active?"selected":"flat",id,fn,symbol);
        b->setToolTip(title);
        b->setAccessibleName(title);
        b->setFixedSize(38,36);
        return b;
    }
    void info(const QString &title, const QString &body, const QString &extra={})
    {
        QMessageBox d(this);
        d.setWindowTitle(title);
        d.setTextFormat(Qt::PlainText);
        d.setText(body);
        if (!extra.isEmpty()) d.setDetailedText(extra);
        d.exec();
    }
    bool confirm(const QString &title, const QString &body, const QString &yes, bool danger=false)
    {
        QDialog d(this);
        d.setWindowTitle("Dolphin Design");
        auto *b=column(&d,24,18);
        b->addWidget(text(title,"section",true));
        auto *detailLabel=text(body,"body",true);
        detailLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        detailLabel->setAttribute(Qt::WA_TransparentForMouseEvents,false);
        b->addWidget(detailLabel);
        auto *buttons=line();
        auto *cancel=button(t("Cancel","Annuler"),"normal","cancel");
        auto *accept=button(yes,danger?"danger":"primary","confirm");
        buttons->addStretch();
        buttons->addWidget(cancel);
        buttons->addWidget(accept);
        connect(accept,&QPushButton::clicked,&d,&QDialog::accept);
        connect(cancel,&QPushButton::clicked,&d,&QDialog::reject);
        cancel->setDefault(true);
        b->addLayout(buttons);
        d.setFixedWidth(480);
        d.ensurePolished();
        detailLabel->setMinimumHeight(detailLabel->heightForWidth(431)+6);
        d.adjustSize();
        return d.exec()==QDialog::Accepted;
    }
    void header(const QString &title, const QString &sub, QPushButton *action=nullptr)
    {
        auto *h=line(14);
        h->addWidget(copyBlock(title,sub,"heading"),1);
        if (action) h->addWidget(action);
        panel->addLayout(h);
        panel->addSpacing(4);
    }
    QHBoxLayout *card(const QString &title, const QString &body, const QString &symbol={})
    {
        auto *w=new QFrame;
        w->setObjectName("card");
        auto *h=line(13);
        h->setContentsMargins(16,14,16,14);
        w->setLayout(h);
        if (!symbol.isEmpty()) {
            auto *badge=text({},"chip");
            badge->setAlignment(Qt::AlignCenter);
            badge->setFixedSize(40,40);
            badge->setPixmap(icon(symbol,accent).pixmap(23));
            h->addWidget(badge);
        }
        h->addWidget(copyBlock(title,body),1);
        panel->addWidget(w);
        return h;
    }
    void row(const QString &symbol, const QString &title, const QString &sub, const QString &id, Action fn)
    {
        auto *b=control({},"row",id,fn);
        b->setAccessibleName(title);
        auto *h=line(14);
        h->setContentsMargins(17,12,17,12);
        b->setLayout(h);
        auto *badge=text({},"chip");
        badge->setFixedSize(39,39);
        badge->setAlignment(Qt::AlignCenter);
        badge->setPixmap(icon(symbol,symbol=="trash"?"#e4a178":symbol=="archive"?"#ef8080":
                              symbol=="clock"?positive:accent).pixmap(21));
        h->addWidget(badge);
        h->addWidget(copyBlock(title,sub),1);
        auto *next=text({},"sub");
        next->setPixmap(icon("next").pixmap(16));
        h->addWidget(next);
        b->setMinimumHeight(69);
        b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Minimum);
        panel->addWidget(b);
    }
    void nav()
    {
        clearBox(rail);
        auto *brand=new QWidget;
        auto *h=line(6);
        brand->setLayout(h);
        auto *logo=text({},"logo");
        logo->setPixmap(QIcon(asset("manager-icon.svg")).pixmap(34,28));
        h->addWidget(logo);
        h->addWidget(text("Dolphin Design","brand"),1);
        if (side->width()>=210) h->addWidget(text("2.13.5","tag"));
        rail->addWidget(brand);
        rail->addSpacing(17);
        const QStringList titles{t("Home","Accueil"), t("Updates","Mises à jour"),t("Backups","Sauvegardes"),t("Maintenance","Maintenance"),t("Customize","Personnaliser")};
        const QStringList symbols{"home","updates","clock","tool","sliders"};
        // Preserve the established Alt+1…4 shortcuts.
        for (int i:{0,4,1,2,3}) {
            QString title=titles[i];
            if (i==1 && (localUpdate() || !onlineVersion().isEmpty())) title+="    1";
            if (i==3 && (broken()||blocked())) title+="    !";
            auto *b=control("  "+title,"nav",symbols[i],[this,i]{showPage(i);},symbols[i]);
            b->setCheckable(true);
            b->setChecked(page==i);
            b->setShortcut(QKeySequence(QString("Alt+%1").arg(i+1)));
            rail->addWidget(b);
        }
        rail->addStretch();
        rail->addWidget(control("  "+t("Preferences","Préférences"),"nav","settings",[this]{preferences();},"gear"));
        auto *s=control({},"nav","system",[this]{systemInfo();});
        auto *box=line(10);
        box->setContentsMargins(11,7,9,7);
        s->setLayout(box);
        auto *pc=text({},"sub");
        pc->setPixmap(icon("pc",accent).pixmap(24));
        box->addWidget(pc);
        QString os=field("distribution");
        if (os.contains("Kinoite")) os="Fedora Kinoite";
        box->addWidget(copyBlock(fontMetrics().elidedText(os,Qt::ElideRight,side->width()-86),
                  field("desktop").remove("KDE ")+" · "+field("session"),"system"),1);
        s->setToolTip(field("distribution"));
        s->setAccessibleName(t("System","Système"));
        s->setMinimumHeight(70);
        rail->addWidget(s);
    }


    void showPage(int n, bool animate=true)
    {
        if (running) return;
        page=n;
        if (auto *old=scroll->takeWidget()) {old->hide();old->deleteLater();}
        editorBar->setVisible(n==4 && !flag("pending"));
        skin();
        nav();
        content=new QWidget;
        content->setObjectName("content");
        panel=column(content,width()<945?16:26,page==4?11:14);
        if (page==4) panel->setContentsMargins(width()<945?16:26,18,width()<945?16:26,14);
        if (flag("pending")) {
            header(t("Recovery required","Récupération nécessaire"),field("error"));
            panel->addWidget(control(t("Recover transaction","Récupérer l’opération"),"primary","recover",
                                       [this]{run({"recover"});},"clock"));
        } else if (page==0) home();
        else if (page==1) updates();
        else if (page==2) backups();
        else if (page==4) customize();
        else maintenance();
        panel->addStretch();
        scroll->setWidget(content);
        if (animate && !reduced()) {
            auto *effect=new QGraphicsOpacityEffect(content);
            content->setGraphicsEffect(effect);
            auto *a=new QPropertyAnimation(effect,"opacity",content);
            a->setDuration(190);
            a->setStartValue(.45);
            a->setEndValue(1.);
            a->setEasingCurve(QEasingCurve::OutCubic);
            connect(a,&QPropertyAnimation::finished,content,[w=content]{w->setGraphicsEffect(nullptr);});
            a->start(QAbstractAnimation::DeleteWhenStopped);
        }
    }
    void savePrefs(const QString &key, const QString &value)
    {
        run({"preferences","--"+key,value});
    }
    QStringList updateModes() const
    {
        return {t("Manual","Manuel"),t("Check and notify","Vérifier et me prévenir"),
                t("Install automatically","Installer automatiquement")};
    }
    int updateMode() const
    {
        const auto mode=prefs()["updates"].toString();
        return mode=="auto"?2:mode=="notify"?1:0;
    }
    void preferences(bool installing=false)
    {
        QDialog d(this);
        d.setMinimumWidth(490);
        const auto title=installing?(installed()?t("Apply local kit","Appliquer le kit local"):
            t("Install Dolphin Design","Installer Dolphin Design")):t("Preferences","Préférences");
        d.setWindowTitle(title);
        auto *box=column(&d,24,14);
        if (installing) {
            box->addWidget(text("Dolphin Design "+field("version")+"  ·  "+field("distribution"),"section"));
            auto *summary=copyBlock(name(installed() && !selected?field("theme"):theme)+"  ·  "+styleTitle(),
                installed()?t("Automatic backup before updating.","Sauvegarde automatique avant la mise à jour."):
                    t("This account only. Native settings will be saved.","Pour ce compte. Les réglages natifs seront sauvegardés."));
            box->addWidget(summary);
        }
        box->addWidget(text(t("Updates","Mises à jour"),"section"));
        auto *mode=new Choice;
        mode->addItems(updateModes());
        mode->setCurrentIndex(updateMode());
        auto *when=new Choice;
        when->addItems({t("Daily","Tous les jours"),t("Weekly","Toutes les semaines")});
        when->setCurrentIndex(prefs()["frequency"].toString()=="daily"?0:1);
        auto *channel=new Choice;
        channel->addItems({"Stable",t("Beta","Bêta")});
        channel->setCurrentIndex(beta()?1:0);
        auto *form=new QFormLayout;
        form->setSpacing(10);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->addRow(t("&Mode","&Mode"),mode);
        form->addRow(t("&Frequency","&Fréquence"),when);
        form->addRow(t("&Channel","&Canal"),channel);
        box->addLayout(form);
        auto *note=text("","notes",true);
        note->setMinimumHeight(78);
        box->addWidget(note);
        auto explain=[=,this]{
            int n=mode->currentIndex();
            form->setRowVisible(when,n!=0);
            form->setRowVisible(channel,!installing || n!=0 || channel->currentIndex()!=0);
            auto message=n==0?t("No background checks. Use Check now in Updates whenever you want.",
                 "Aucune vérification en arrière-plan. Utilise le bouton Vérifier dans Mises à jour quand tu veux."):
                n==1?t("Check GitHub from Plasma and notify you of new versions. You decide when to install.",
                 "Plasma vérifie les versions sur GitHub et te prévient. Tu choisis quand les installer."):
                 t("After Dolphin closes, verify the kit, build locally if needed, back up and install.",
                 "Après fermeture de Dolphin, le gestionnaire vérifie le kit, compile si nécessaire, sauvegarde puis installe.");
            if (channel->currentIndex()) message+=t(" Beta releases may be unstable."," Les versions bêta peuvent être instables.");
            note->setText(message);
            if (note->isVisible()) note->window()->adjustSize();
        };
        connect(mode,&QComboBox::currentIndexChanged,&d,explain);
        connect(channel,&QComboBox::currentIndexChanged,&d,explain);
        explain();
        auto *follow=new QCheckBox(t("Match the Dolphin theme","Suivre le thème de Dolphin"),&d);
        auto *reduce=new QCheckBox(t("Reduce animations","Réduire les animations"),&d);
        auto *keep=new Choice(&d);
        follow->setChecked(prefs()["follow"].toBool(true));
        reduce->setChecked(prefs()["reduced"].toBool());
        keep->addItems({"1","3","5"});
        keep->setCurrentText(QString::number(prefs()["retention"].toInt(3)));
        if (!installing) {
            auto *manager=new QFormLayout;
            manager->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
            manager->addRow(t("Unpinned backups","Copies non épinglées"),keep);
            manager->addRow(follow,reduce);
            box->addLayout(manager);
        } else {
            follow->hide();
            reduce->hide();
            keep->hide();
        }
        auto *buttons=new QDialogButtonBox;
        buttons->addButton(t("Cancel","Annuler"),QDialogButtonBox::RejectRole);
        auto *ok=buttons->addButton(installing?(installed()?t("Apply","Appliquer"):t("Install","Installer")):
                                    t("Save","Enregistrer"),QDialogButtonBox::AcceptRole);
        ok->setObjectName("primary");
        ok->setDefault(true);
        box->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
        if (!d.exec() || (!installing && !allowRetention(keep->currentText().toInt()))) return;
        if (channel->currentIndex() && mode->currentIndex()==2 && (!beta() || updateMode()!=2)
            && !confirm(t("Automatic beta updates?","Mises à jour bêta automatiques ?"),
                        t("Beta releases may be unstable.","Les versions bêta peuvent être instables."),t("Enable","Activer"))) return;
        if (channel->currentIndex()!=int(beta())) release={};
        QStringList args{installing?"install":"preferences","--updates",QStringList{"manual","notify","auto"}.at(mode->currentIndex()),
                         "--channel",channel->currentIndex()?"beta":"stable","--frequency",when->currentIndex()?"weekly":"daily"};
        if (installing) {
            if (!installed() || pendingTheme()) args<<"--theme"<<theme;
            if (!changes.isEmpty()) args<<"--design-stdin";
            act(args);
        } else {
            args<<"--follow"<<(follow->isChecked()?"yes":"no")<<"--reduced"<<(reduce->isChecked()?"yes":"no")
                <<"--retention"<<keep->currentText();
            run(args);
        }
    }
    void systemInfo()
    {
        QStringList details{field("distribution")+"  ·  "+field("arch"),field("desktop")+"  ·  "+field("session"),
           "Dolphin  "+field("dolphin"),field("packageManager")+(flag("immutable")?t("  ·  Immutable","  ·  Immuable"):""),
           "Qt "+QString(qVersion()), t("Local kit  ","Kit local  ")+field("version")};
        if (!field("error").isEmpty()) details<<field("error");
        info(t("System","Système"),details.join("\n"));
    }
    void home()
    {
        const QString label=flag("protected")?t("Protected mode","Mode protégé"):blocked()?t("Action required","À vérifier"):broken()?t("Repair needed","À réparer"):
            !installed()?t("Not installed","À installer"):flag("safe")?t("Native mode","Mode natif"):
            isOpen()?t("Dolphin is open","Dolphin ouvert"):t("Active","Actif");
        QPushButton *cta;
        if (blocked() || broken() || flag("protected"))
            cta=control(t("Diagnostics","Diagnostic"),"primary","care",[this]{showPage(3);},"pulse");
        else if (outdated())
            cta=control(t("Review changes","Vérifier les réglages"),"primary","review",[this]{showPage(4);},"sliders");
        else if (!installed() || localUpdate())
            cta=control(!installed()?t("Install","Installer"):t("Update","Mettre à jour"),
                        "primary","install",[this]{install();},"updates");
        else if (dirty())
            cta=control(t("Apply","Appliquer"),"primary","apply",[this]{saveDesign();},"check");
        else
            cta=control(t("Open Dolphin","Ouvrir Dolphin"),"primary","open",[this]{
                const auto launcher=QDir::homePath()+"/.local/bin/dolphin";
                if (!QProcess::startDetached(launcher,QStringList{"--new-window"}))
                    info("Dolphin",t("Cannot open Dolphin.","Dolphin ne peut pas démarrer."));
            },"folder");
        header(t("Home","Accueil"),"Dolphin Design "+field(installed()?"installed":"version")+"    ·    "+label,cta);
        auto *showcase=line(22);
        auto *art=new Picture;
        art->setMinimumWidth(224);
        art->setMinimumHeight(275);
        art->wallpaper=QPixmap(asset("manager-wall.svg"));
        art->preview=QPixmap(root+"/docs/"+field("version")+"/"+theme+(fr?"-fr.png":"-en.png"));
        if (art->preview.isNull()) art->preview=sample(theme).pixmap(90,60);
        art->setAccessibleName(t("Enlarge preview","Agrandir l’aperçu"));
        art->setToolTip(art->accessibleName());
        connect(art,&QAbstractButton::clicked,this,[this,art]{
            QDialog d(this);
            d.setWindowTitle(name(theme));
            auto *layout=column(&d,10);
            auto *img=new QLabel;
            const auto max=screen()->availableGeometry().size()*.86;
            img->setPixmap(art->preview.scaled(art->preview.size().boundedTo(max),Qt::KeepAspectRatio,Qt::SmoothTransformation));
            layout->addWidget(img);
            d.exec();
        });
        showcase->addWidget(art,2);
        auto *choice=new QWidget;
        auto *stack=column(choice,0,9);
        choice->setMinimumWidth(264);
        choice->setMaximumWidth(305);
        stack->addWidget(text(installed()?t("Appearance","Apparence"):t("Initial theme","Thème de départ"),"section"));
        stack->addSpacing(3);
        for (const auto &key:keys) {
            auto *b=control({},"theme",key,[this,key]{theme=key;selected=true;showPage(0);});
            b->setCheckable(true);
            b->setChecked(key==theme && (selected || !installed() || !field("theme").isEmpty()));
            b->setAccessibleName(name(key));
            auto *h=line(6);
            h->setContentsMargins(10,6,10,6);
            b->setLayout(h);
            auto *swatch=text({},"sample");
            swatch->setPixmap(sample(key).pixmap(45,30));
            auto *check=text({},"green");
            check->setFixedSize(18,18);
            if (b->isChecked()) check->setPixmap(icon("check",accent).pixmap(18));
            h->addWidget(swatch);
            h->addWidget(text(name(key),"strong"),1);
            if (key=="onyx") {
                const auto caption=t("Recommended","Recommandé");
                b->setAccessibleDescription(caption);
                auto *badge=text(caption,"recommended");
                badge->setAlignment(Qt::AlignCenter);
                badge->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
                h->addWidget(badge,0,Qt::AlignVCenter);
            }
            h->addWidget(check);
            b->setFixedHeight(49);
            stack->addWidget(b);
        }
        auto *match=new Switch(t("Match manager to theme","Assortir le gestionnaire"),accent,ink,reduced());
        match->setCursor(Qt::PointingHandCursor);
        match->setChecked(prefs()["follow"].toBool(true));
        connect(match,&QCheckBox::clicked,this,[this](bool on){savePrefs("follow",on?"yes":"no");});
        stack->addWidget(match);
        if (selected && installed() && theme!=field("theme"))
            stack->addWidget(text(t("Preview only","Aperçu avant application"),"sub"));
        else if (installed() && field("theme").isEmpty())
            stack->addWidget(text(t("Current theme · System","Thème actuel · Système"),"sub"));
        showcase->addWidget(choice,1);
        panel->addLayout(showcase);
        row("sliders",t("Customize Dolphin","Personnaliser Dolphin"),
            dirty()?t("Preview · changes not applied","Aperçu · modifications en attente"):
            styleTitle()+t(" icons  ·  Startup, transfers and animations","  ·  Démarrage, transferts et animations"),
            "customize",[this]{showPage(4);});
        if (blocked() || broken() || flag("protected")) {
            row("warn",t("Check installation","Vérifier l’installation"),
                flag("protected")?t("Native mode after repeated crashes","Mode natif après plusieurs plantages"):broken()?t("Modified or missing files","Fichiers modifiés ou absents"):field("error").section('\n',0,0),
                "diagnostic",[this]{showPage(3);});
        } else if (isOpen() && !installed()) {
            row("refresh",t("Dolphin is open","Dolphin est ouvert"),
                t("Close Dolphin after transfers. The checks will resume automatically.",
                  "Ferme Dolphin après tes transferts. Les contrôles reprendront automatiquement."),
                "refresh",[this]{run({"diagnose"});});
        } else if (!installed()) {
            row("shield",t("All checks passed","Tous les contrôles sont passés"),
                field("desktop")+"  ·  Dolphin "+field("dolphin"),"install-row",[this]{install();});
        } else if (flag("safe")) {
            row("native",t("Enable design","Réactiver le design"),t("Preferences retained","Tes préférences sont conservées"),
                "enable",[this]{mode("enable");});
        } else if (isOpen()) {
            row("refresh",t("Dolphin is open","Dolphin ouvert"),t("Automatic check after closing","Vérification automatique à la fermeture"),
                "refresh",[this]{run({"diagnose"});});
        } else {
            const auto found=onlineVersion();
            const bool available=localUpdate() || !found.isEmpty();
            row("updates",available?t("Update available","Mise à jour disponible"):t("Updates","Mises à jour"),
                available?"Dolphin Design "+(found.isEmpty()?field("version"):found):
                t("Check GitHub Releases on demand","Vérifier les versions GitHub sur demande"),"news",[this]{showPage(1);});
        }
        if (!installed() || isOpen() || blocked() || broken()) return;
        auto history=data["backups"].toArray();
        if (!history.isEmpty()) {
            const auto obj=history.first().toObject();
            const auto summary=obj["invalid"].toBool()?t("Unreadable backup","Copie illisible"):
                stamp(obj)+"  ·  "+obj["version"].toString();
            row("clock",t("Latest backup","Dernière sauvegarde"),summary,
                "last",[this]{showPage(2);});
        } else if (installed()) {
            row("clock",t("Create backup","Créer une sauvegarde"),t("Save your current design","Conserver le design actuel"),
                "create",[this]{create();});
        } else {
            row("pc",field("distribution"),field("desktop")+"  ·  "+field("session"),"details",[this]{systemInfo();});
        }
    }
    bool selected=false;

    QString styleTitle() const
    {
        const auto pack=value("iconStyle").toString();
        return pack=="minimal"?t("Minimal","Minimaliste"):pack=="classic"?t("Classic","Classique"):QString("Fluent");
    }

    void install()
    {
        if (outdated()) {showPage(4);return;}
        preferences(true);
    }

    void updates()
    {
        // The scheduled summary has no URLs or credentials. Only a fresh
        // explicit check can expose a download action in this window.
        const bool cached=!release.contains("checked");
        const auto last=cached?scheduledCheck():release;
        const bool failed=last.value("failed").toBool();
        const bool available=last.value("available").toBool();
        const auto checked=last.value("checked").toInteger();
        const auto local=field(installed()?"installed":"version");
        const auto stamp=QLocale(fr?QLocale::French:QLocale::English)
            .toString(QDateTime::fromSecsSinceEpoch(checked),QLocale::ShortFormat);
        const auto checkLabel=failed?t("Retry","Réessayer"):t("Check now","Vérifier");
        header(t("Updates","Mises à jour"),"GitHub Releases  ·  "+
               (installed()?t("Installed version","Version installée"):t("Local kit","Kit local"))+" "+local,
               control(checkLabel,"primary","check",[this]{run({"releases"});},"refresh"));
        QString policy=updateModes().at(updateMode());
        if (updateMode()) policy+="  ·  "+(prefs()["frequency"].toString()=="daily"?t("Daily","Tous les jours"):
                                          t("Weekly","Toutes les semaines"));
        auto *h=card(policy,beta()?t("Beta channel","Canal bêta"):t("Stable channel","Canal stable"));
        h->addWidget(control(t("Preferences","Préférences"),"normal","policy",[this]{preferences();},"gear"));
        if (flag("olderKit")) {
            card(t("Older local kit","Ancien kit local"),field("version")+"  ·  "+
                 t("Open the installed manager to check for updates.",
                   "Ouvre le gestionnaire installé pour rechercher les mises à jour."),"info");
        } else if (!blocked() && (localUpdate() || !installed() || flag("replacement"))) {
            auto *kit=card(t("Local kit","Kit local"),"Dolphin Design "+field("version"),"cube");
            kit->addWidget(control(t("Apply","Appliquer"),"normal","local",[this]{install();}));
        }
        const auto kind=release.value("kind").toString();
        const bool source=kind=="source";
        const QString problem=release.value("reason").toString();
        const bool canUpdate=!cached && release.contains("digest") && problem.isEmpty()
            && (!blocked() || field("code")=="build") && !broken();
        QString title, desc, symbol="updates";
        if (!checked) {
            title=t("No check yet","Vérification en attente");
            desc=updateMode()?t("Check now or wait for the next scheduled check.",
                               "Vérifie maintenant ou attends le prochain contrôle planifié."):
                t("Click Check now to query GitHub. Background checks are off.",
                  "Clique sur Vérifier pour interroger GitHub. Les contrôles en arrière-plan sont désactivés.");
        } else if (failed) {
            title=t("Check failed","Vérification impossible");
            desc=last.value("error").toString(t("Unable to check GitHub. Retry when connected.",
                "Impossible de vérifier le catalogue GitHub. Réessaie une fois connecté."));
            symbol="warn";
        } else if (available) {
            title="Dolphin Design "+onlineVersion()+"  ·  "+t("Update available","Mise à jour disponible");
            if (cached) {
                desc=last.value("waiting").toBool()?
                    t("The scheduled update is waiting for Dolphin to close.",
                      "La mise à jour automatique attend la fermeture de Dolphin."):
                    t("Click Check now to verify this release for your system.",
                      "Clique sur Vérifier pour contrôler la compatibilité avec ton système.");
            } else {
                const auto method=source?t("Build from source","Compilation locale"):
                    kind=="linux"?t("Linux kit","Kit Linux"):t("Native kit","Kit natif");
                desc=release.value("target").toString();
                if (release.contains("digest"))
                    desc+="  ·  "+method+"  ·  "+sizeLabel(release["size"].toInteger());
                if (!problem.isEmpty()) desc+="\n"+problem;
                else if (!canUpdate) desc+="\n"+t("Check Maintenance before updating.",
                                                  "Consulte Maintenance avant la mise à jour.");
                else if (isOpen()) desc+="\n"+t("Finish transfers and close Dolphin before installing.",
                                                "Termine les transferts et ferme Dolphin avant l’installation.");
            }
        } else {
            const auto newest=last.value("latest").toString();
            title=newest==local?t("Up to date","Version à jour"):
                t("No newer release found","Aucune version plus récente");
            if (!newest.isEmpty())
                desc=(beta()?t("Latest release","Dernière publication"):
                             t("Latest stable release","Dernière version stable"))+"  ·  "+newest;
            symbol="check";
        }
        if (checked) {
            if (!desc.isEmpty()) desc+="\n";
            desc+=(cached?t("Scheduled check","Contrôle planifié"):t("Last check","Dernière vérification"))+"  ·  "+stamp;
        }
        auto *releaseRow=card(title,desc,symbol);
        if (available && canUpdate)
            releaseRow->addWidget(control(source?t("Build and update","Compiler et installer"):
                t("Update","Mettre à jour"),"primary","update",[this]{
                if (confirm(t("Install this release?","Installer cette version ?"),release["version"].toString()+
                    "\n"+QUrl(release["download"].toString()).fileName()+"\n\nSHA-256\n"+release["digest"].toString()+
                    "\n\n"+t("The manager checks the signature and local compatibility. If needed, it builds and tests the source code before installation. No system packages will be installed.",
                    "Le gestionnaire vérifie la signature et la compatibilité. Si nécessaire, il compile et teste les sources avant l’installation. Aucun paquet système ne sera installé."),t("Install","Installer")))
                    act({"update","--channel",beta()?"beta":"stable","--confirm",release["digest"].toString()});
            }));
        else if (available && !cached)
            releaseRow->addWidget(control(t("Release page","Voir sur GitHub"),"normal","github",[this]{
                QDesktopServices::openUrl(QUrl(release["url"].toString()));},"external"));
        if (available && source)
            panel->addWidget(text(t("Requires CMake, C/C++, Qt 6.8+ with PDF and KF6 KIO and Solid development files.",
                "Prévoir CMake, C/C++ et les fichiers de développement Qt 6.8+ avec PDF, KF6 KIO et Solid."),"sub",true));
        else if (available && kind=="linux")
            panel->addWidget(text(t("The kit checks your Dolphin installation and builds locally if needed.",
                "Le kit vérifie ta version de Dolphin et compile les sources localement si nécessaire."),"sub",true));
        auto *notes=line();
        notes->addWidget(text(t("Release notes","Nouveautés"),"section"),1);
        for (bool en:{false,true}) notes->addWidget(control(en?"EN":"FR",english==en?"selected":"flat",en?"en":"fr",
                  [this,en]{english=en;showPage(1,false);}));
        panel->addLayout(notes);
        QString body=release.value("notes").toString();
        if (cached && available)
            body=english?QStringLiteral("Check now to read the release notes."):
                QStringLiteral("Clique sur Vérifier pour lire les nouveautés de cette version.");
        else if (!available)
            body=english?QStringLiteral("•  Monitor file transfers in the status bar across all four themes.\n•  Check when updates were last verified and retry if the catalogue is unavailable."):
                QStringLiteral("•  Suis les transferts de fichiers dans la barre d’état des quatre thèmes.\n•  Consulte la date du dernier contrôle et relance la vérification si le catalogue est indisponible.");
        else {
            auto re=QRegularExpression("(?ims)^#{1,4}[ \\t]*"+QString(english?"(?:EN|English)":"(?:FR|Français)")+
                                       "[ \\t]*\\n(.*?)(?=^#{1,4}[ \\t]*(?:EN|English|FR|Français)[ \\t]*$|\\z)");
            auto m=re.match(body);
            if (m.hasMatch()) body=m.captured(1).trimmed();
            else body=t("Original release notes","Notes dans la langue de publication")+"\n"+body;
        }
        body.remove(QRegularExpression("(?m)^#{1,6}[ \\t]+"));
        if (body.trimmed().isEmpty()) body=t("No release notes.","Aucune note de version.");
        panel->addWidget(text(body.left(5000),"notes",true));
        panel->addWidget(text(beta()?t("Beta releases may be unstable.","Les versions bêta peuvent être instables."):
                   t("A startup failure restores the previous installation.","En cas d’échec au démarrage, l’installation précédente est rétablie."),"sub",true));
        panel->addWidget(control(t("View backups","Voir les sauvegardes"),"flat","history",[this]{showPage(2);}),0,Qt::AlignLeft);
    }


    QString sizeLabel(qint64 bytes) const
    {
        return QLocale(fr?QLocale::French:QLocale::English).formattedDataSize(bytes,2,QLocale::DataSizeSIFormat);
    }
    QString stamp(const QJsonObject &o) const
    {
        const auto dt=QDateTime::fromMSecsSinceEpoch(o["created"].toInteger()/1000000);
        return QLocale(fr?QLocale::French:QLocale::English).toString(dt,QLocale::ShortFormat);
    }
    bool allowRetention(int limit, int delta=0)
    {
        int count=delta;
        for (auto v:data["backups"].toArray()) if (!v.toObject()["pinned"].toBool()) ++count;
        if (count<=limit) return true;
        return confirm(t("Reduce retention?","Réduire la conservation ?"),
            t("Oldest unpinned backups to remove: ","Anciennes copies non épinglées à supprimer · ")+QString::number(count-limit),
            t("Confirm","Confirmer"),true);
    }
    void create()
    {
        QDialog d(this);
        d.setWindowTitle(t("Create backup","Créer une sauvegarde"));
        auto *box=column(&d,24,16);
        box->addWidget(text(t("Backup name","Nom de la sauvegarde"),"strong"));
        auto *label=new QLineEdit(name(field("theme"))+" · "+field("installed"));
        label->setMaxLength(64);
        label->selectAll();
        box->addWidget(label);
        auto *pin=new QCheckBox(t("Pin this backup","Épingler cette sauvegarde"));
        box->addWidget(pin);
        box->addWidget(text(t("Design files and preferences only. No documents.",
                             "Fichiers du design et préférences. Aucun document."),"sub",true));
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        box->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&d,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&d,&QDialog::reject);
        d.setFixedWidth(420);
        if (d.exec()) {
            QStringList args{"backup","--name="+label->text().trimmed()};
            if (pin->isChecked()) args<<"--pinned";
            act(args);
        }
    }
    void backups()
    {
        const auto items=data["backups"].toArray();
        int pinned=0;
        qint64 bytes=0;
        for (auto v:items) {
            if (v.toObject()["pinned"].toBool() && !v.toObject()["invalid"].toBool()) ++pinned;
            bytes+=v.toObject()["size"].toInteger();
        }
        header(t("Backups","Sauvegardes"),QString::number(items.size())+t(" local  ·  "," en local  ·  ")+
               QString::number(pinned)+(fr?(pinned>1?" épinglées":" épinglée"):" pinned"),
               installed()?control(t("Create backup","Créer une sauvegarde"),"primary","create",[this]{create();},"plus"):nullptr);
        int limit=prefs()["retention"].toInt(3);
        auto *h=card(t("Retention","Conservation"),t("Recent versions, excluding pinned copies","Copies récentes, hors sauvegardes épinglées"));
        for (int n:{1,3,5}) {
            h->addWidget(control(QString::number(n),n==limit?"selected":"normal","keep"+QString::number(n),[this,n]{
                if (allowRetention(n)) savePrefs("retention",QString::number(n));}));
        }
        if (items.isEmpty()) panel->addWidget(text(t("No restore points yet.","Aucune sauvegarde pour le moment."),"notes"));
        for (auto v:items) {
            const auto o=v.toObject();
            const QString key=o["id"].toString(), reason=o["reason"].toString(), version=o["version"].toString();
            const bool pin=o["pinned"].toBool();
            QString label=o["name"].toString();
            if (label.isEmpty()) label=reason=="manual"?t("Manual backup","Sauvegarde manuelle"):
                reason=="restore"?t("Before restore","Avant restauration"):
                reason=="repair"?t("Before repair","Avant réparation"):t("Before upgrade","Avant la mise à jour");
            const bool invalid=o["invalid"].toBool();
            if (invalid) label=t("Unreadable backup","Copie illisible");
            auto *w=new QFrame;
            w->setObjectName("card");
            auto *r=line(8);
            r->setContentsMargins(12,9,12,9);
            w->setLayout(r);
            if (invalid) {
                r->addWidget(text(label+"  ·  "+key.left(8)+"\n"+
                    t("Excluded from automatic cleanup. Cannot be restored.",
                      "Exclue du nettoyage automatique. Restauration impossible."),"notes",true),1);
            } else {
                auto *swatch=text({},"sample");
                swatch->setPixmap(sample(o["theme"].toString()).pixmap(45,30));
                r->addWidget(swatch);
                auto *details=control({},"flat","inspect",[this,key,version,label,o]{
                    if (confirm(label,version+"  ·  "+name(o["theme"].toString())+"\n"+stamp(o)+
                        "\n"+sizeLabel(o["size"].toInteger()),t("Verify backup","Vérifier la copie")))
                        run({"verify-backup","--id",key});
                });
                details->setAccessibleName(label);
                details->setToolTip(Qt::convertFromPlainText(label));
                auto *inside=column(details,5,4);
                inside->addWidget(new BackupName(label));
                inside->addWidget(text(stamp(o)+"  ·  "+version+"  ·  "+name(o["theme"].toString()),"sub",true));
                details->setMinimumHeight(57);
                r->addWidget(details,1);
                r->addWidget(tool(pin?t("Unpin","Désépingler"):t("Pin","Épingler"),"pin","pin",[this,key,pin,limit]{
                    if (!pin || allowRetention(limit,1)) run({pin?"unpin":"pin","--id",key});
                },pin));
                r->addWidget(control(t("Restore","Restaurer"),"normal","restore",[this,key,label,version]{
                    if (confirm(t("Restore this backup?","Restaurer cette sauvegarde ?"),label+" · "+version+
                        t("\n\nReplace the design and its preferences. An intact current design is backed up first. The manager stays installed.",
                          "\n\nLe design et ses préférences seront remplacés. Une copie du design actuel sera créée s’il est intact. Le gestionnaire reste installé."),
                        t("Restore","Restaurer"))) act({"restore","--id",key});
                }));
            }
            r->addWidget(tool(t("Delete","Supprimer"),"delete","trash",[this,key,label]{
                if (confirm(t("Delete this backup?","Supprimer cette sauvegarde ?"),label,
                           t("Delete","Supprimer"),true)) run({"delete","--id",key});
            }));
            panel->addWidget(w);
        }
        panel->addWidget(text(sizeLabel(bytes)+t("  ·  These copies contain design settings, including saved locations. Keep them private.",
              "  ·  Ces copies incluent les préférences et les emplacements enregistrés. Garde-les privées."),"sub",true));
        if (!field("previous").isEmpty() && field("previous")!=field("installed"))
            panel->addWidget(control(t("Rollback modules to ","Rétablir les modules ")+field("previous"),
                "flat","rollback",[this]{
                if (confirm(t("Restore modules only?","Restaurer seulement les modules ?"),
                    t("Current settings and manager will be kept.","Tes préférences et le gestionnaire seront conservés."),
                    t("Restore","Restaurer"))) act({"rollback"});
            }),0,Qt::AlignLeft);
    }
    void mode(const QString &action)
    {
        const bool remove=action=="uninstall", enable=action=="enable";
        if (confirm(remove?t("Uninstall the design?","Désinstaller le design ?"):enable?
                     t("Enable the design?","Réactiver le design ?"):t("Use native Dolphin?","Repasser à Dolphin natif ?"),
            remove?t("Restore the original launcher and settings. The manager, design preferences and backups stay available.",
                     "Le lanceur et les réglages natifs seront rétablis. Le gestionnaire, les préférences et les sauvegardes resteront disponibles."):
            enable?t("Check the installed modules and restore your theme.","Vérifier les modules et rétablir ton thème."):
            t("Restore the native palette and icons without removing the design.","Retrouver la palette et les icônes natives en conservant le design."),
            remove?t("Uninstall","Désinstaller"):t("Continue","Continuer"),remove)) act({action});
    }
    void report()
    {
        // Explicit allowlist. No paths, usernames, environment, logs or backup names.
        QStringList lines{"Dolphin Design "+field("version"),"Qt "+QString(qVersion())};
        for (auto key:{"installed","session","arch","dolphin","packageManager","stage","code","style","recovery"}) {
            const auto val=field(key);
            if (QRegularExpression("^[A-Za-z0-9._-]{1,28}$").match(val).hasMatch()) lines<<QString(key)+" = "+val;
        }
        lines<<QString("protected = ")+(flag("protected")?"yes":"no");
        lines<<QString("safe = ")+(flag("safe")?"yes":"no")<<QString("integrity = ")+
              (broken()?"modified":!installed()||!field("error").isEmpty()?"unchecked":"ok");
        if (!confirm(t("Anonymous report","Rapport anonymisé"),lines.join("\n"),
                     t("Save as…","Enregistrer sous…"))) return;
        auto path=QFileDialog::getSaveFileName(this,"Dolphin Design","Dolphin-Design.txt","Text (*.txt)",
                                              nullptr,QFileDialog::DontUseNativeDialog);
        if (path.isEmpty()) return;
        QSaveFile f(path);
        auto bytes=lines.join("\n").toUtf8()+"\n";
        if (!f.open(QIODevice::WriteOnly)||f.write(bytes)!=bytes.size()||!f.commit())
            info("Dolphin Design",f.errorString());
    }
    void compatibilityPanel()
    {
        const auto mode = field("style")=="Union" ? QStringLiteral("Union") : t("System style","Style système");
        QStringList summary;
        if (!field("dolphin").isEmpty()) summary<<("Dolphin "+field("dolphin"));
        summary<<("Qt "+QString(qVersion()))<<mode;
        auto *line = card(t("Compatibility","Compatibilité"),summary.join("  ·  "),"pc");
        auto *badge=text(flag("protected")?t("Protected","Protégé"):
            isOpen()?t("To check","À vérifier"):blocked()||broken()?t("Check required","À vérifier"):
            !data["limited"].toArray().isEmpty()?t("Partial","Partielle"):t("Verified","Vérifiée"),
            blocked()||broken()||isOpen()||flag("protected")||!data["limited"].toArray().isEmpty()?"warning":"green");
        badge->setObjectName("compatibilityState");
        line->addWidget(badge,0,Qt::AlignVCenter);
        if (flag("protected"))
            panel->addWidget(text(t("Two startup crashes detected. Dolphin opens in native mode. Use Repair to test and enable the design again.",
                "Deux plantages au démarrage. Dolphin s’ouvre en mode natif. Utilise Réparer pour tester et réactiver le design."),"warning",true));
        QStringList limits;
        for (const auto v:data["limited"].toArray()) {
            if (v.toString()=="items") limits<<t("custom file sizes and hover effects","tailles de fichiers personnalisées et effets de survol");
            if (v.toString()=="selection") limits<<t("selection toolbar","barre de sélection");
            if (v.toString()=="preview") limits<<t("interactive previews","aperçus interactifs");
            if (v.toString()=="search") limits<<t("filtered search","recherche filtrée");
        }
        if (!limits.isEmpty())
            panel->addWidget(text(t("Unavailable with this Dolphin version — ","Indisponible avec cette version de Dolphin — ")+limits.join(", "),"notes",true));
        const auto state=field("recovery");
        QString note;
        if (state=="tools") note=t("Local build tools are missing. Use a compatible release or install the development packages.",
            "Outils de compilation manquants. Utilise une version compatible ou installe les paquets de développement.");
        else if (state=="building") note=t("Rebuilding and testing privately…","Compilation et tests isolés en cours…");
        else if (state=="waiting" || state=="open") note=t("Close Dolphin after transfers to finish the repair.",
            "Ferme Dolphin après tes transferts pour terminer la réparation.");
        else if (state=="failed") note=t("Local repair failed. Your previous files were kept.",
            "La réparation locale a échoué. Les fichiers précédents sont conservés.");
        if (!note.isEmpty()) panel->addWidget(text(note,"notes",true));
        if (flag("canRebuild") && (field("code")=="build" || field("code")=="probe" || state=="failed"))
            panel->addWidget(control(t("Rebuild and test","Recompiler et tester"),"normal","rebuild",[this]{
                if (confirm(t("Local repair","Réparation locale"),
                            t("Rebuild from the installed sources and apply only after all tests pass? No downloads.",
                              "Recompiler les sources installées et appliquer après validation de tous les tests ? Aucun téléchargement."),
                            t("Rebuild","Recompiler"))) act({"rebuild"});
            },"tool"),0,Qt::AlignLeft);
    }

    void maintenance()
    {
        header("Maintenance",t("Diagnostics and recovery","Diagnostic et récupération"),
               control(t("System","Système"),"normal","system",[this]{systemInfo();},"pc"));
        auto *state=card(t("Installation status","État de l’installation"),
            blocked()?t("Action required","Intervention nécessaire"):
            broken()?t("Modified or missing files","Fichiers modifiés ou absents"):
            isOpen()?t("Dolphin is running","Dolphin est ouvert"):
            installed()?flag("protected")?t("Native mode","Mode natif"):t("Design installed","Design installé"):t("Not installed","Non installé"),"pulse");
        state->addWidget(control(t("Analyze","Analyser"),"primary","audit",[this]{run({"audit"});},"search"));
        if (!field("error").isEmpty()) panel->addWidget(text(field("error"),"warning",true));
        compatibilityPanel();
        if (field("code")=="tools") {
            QString pkg=field("package");
            panel->addWidget(text(field("packageManager")+(pkg.isEmpty()?"":"  ·  "+pkg)+
                t("\nUse your distribution’s package manager to install the missing tools. Then analyze again.",
                  "\nInstalle les outils manquants avec le gestionnaire de ta distribution, puis relance l’analyse."),"notes",true));
        }
        if (field("code")=="tools" && !field("package").isEmpty()) {
            auto *prepare=control(t("Prepare package command","Préparer la commande"),"normal","packages",[this]{
                const QMap<QString,QString> commands{{"apt","sudo apt install "},{"dnf","sudo dnf install "},
                    {"pacman","sudo pacman -S "},{"zypper","sudo zypper install "},{"rpm-ostree","rpm-ostree install "}};
                const auto cmd=commands.value(field("packageManager"))+field("package");
                if (confirm(t("KDE tools","Outils KDE"),cmd+"\n\n"+
                    t("Suggested KConfig package. Review it in your terminal. No command will be run here.",
                      "Paquet KConfig proposé. Vérifie-le dans ton terminal. Aucune commande ne sera exécutée ici.")+
                    (flag("immutable")?t(" Restart after layering."," Redémarre après ajout du paquet."):""),
                    t("Copy command","Copier la commande"))) QApplication::clipboard()->setText(cmd);
            },"tool");
            panel->addWidget(prepare,0,Qt::AlignLeft);
        }
        auto *tools=line();
        tools->addWidget(control(t("Anonymous report","Rapport anonymisé"),"flat","report",[this]{report();},"file"));
        tools->addStretch();
        if (flag("build")) tools->addWidget(control(t("Build and test","Compiler et tester"),"normal","build",[this]{
            if (confirm(t("Local build","Compilation locale"),t("Build the source kit and run all tests?","Compiler le kit source et exécuter les tests ?"),
                        t("Build","Compiler"))) run({"build"});
        },"tool"));
        if (isOpen()) tools->addWidget(control(t("Close Dolphin","Fermer Dolphin"),"normal","close",[this]{askClose({});}));
        if (installed() && (!blocked() || field("code")=="probe") && field("version")==field("installed")) tools->addWidget(control(t("Repair","Réparer"),"normal","repair",[this]{
            if (confirm(t("Repair design?","Réparer le design ?"),
               t("Reinstall from the local kit. Modified files are archived separately.",
                 "Réinstaller depuis le kit local. Les fichiers modifiés sont archivés séparément."),
               t("Repair","Réparer"))) act({"repair"});
        },"tool"));
        panel->addLayout(tools);
        panel->addSpacing(4);
        if (!installed() && !flag("origin")) {
            panel->addWidget(text(t("Compatibility","Compatibilité"),"section"));
            card(t("Desktop session","Session de bureau"),field("desktop")+"  ·  "+field("session"),"pc");
            card(t("Local kit","Kit local"),"Dolphin Design "+field("version")+"  ·  "+field("arch"),"cube");
            panel->addWidget(text(blocked()?
                t("Installation blocked. No changes were made to Dolphin.",
                  "Installation bloquée. Dolphin n’a pas été modifié."):
                t("Choose a theme on the home page to get started.","Choisis un thème sur la page d’accueil pour commencer."),"sub",true));
            return;
        }
        panel->addWidget(text(installed()?t("Mode and removal","Mode et désinstallation"):
                              t("Manager removal","Désinstallation du gestionnaire"),"section"));
        if (installed()) {
            row("native",flag("safe")?t("Enable design","Réactiver le design"):t("Use native Dolphin","Repasser à Dolphin natif"),
                t("Keep preferences and backups","Conserver les préférences et les sauvegardes"),"mode",
                [this]{mode(flag("safe")?"enable":"safe");});
            row("trash",t("Uninstall design","Désinstaller le design"),t("Keep the manager and restore points",
                "Conserver le gestionnaire et les points de restauration"),"uninstall",[this]{mode("uninstall");});
        }
        if (installed() || flag("origin"))
            row("archive",t("Remove everything","Tout supprimer"),t("Remove the manager, design preferences and restore points",
                "Supprimer le gestionnaire, les préférences du design et les sauvegardes"),"purge",[this]{
                bool ok=false;
                auto input=QInputDialog::getText(this,t("Permanent removal","Suppression définitive"),
                   t("Remove the design, its manager, settings, saved tab layouts and all restore points, including pinned copies.\nType SUPPRIMER to confirm.",
                     "Supprimer le design, le gestionnaire, les réglages, les dispositions d’onglets enregistrées et toutes les copies, même épinglées.\nSaisis SUPPRIMER pour confirmer."),
                    QLineEdit::Normal,{},&ok);
                if (ok && input=="SUPPRIMER") act({"purge","--confirm",input});
            });
    }


    void askClose(QStringList next)
    {
        if (confirm(t("Dolphin is running","Dolphin est ouvert"),
            t("Finish any transfers first. Ask Dolphin to close normally and continue? No process will be forcibly stopped.",
              "Termine les transferts en cours. Demander à Dolphin de se fermer puis continuer ? Aucun arrêt forcé."),
            t("Close and continue","Fermer et continuer"))) {
            retry=next;
            run({"close-dolphin"});
        }
    }
    void act(QStringList args)
    {
        if (isOpen()) askClose(args);
        else run(args);
    }
    void run(QStringList args)
    {
        if (running) return;
        if (dirty() && QStringList{"uninstall","update","restore","recover","rollback","purge"}.contains(args.first())) {
            if (!confirm(t("Discard changes?","Abandonner les modifications ?"),
                    t("The pending customization will be discarded.","La personnalisation en attente sera abandonnée."),
                    t("Continue","Continuer"))) return;
            clearDraft();
        }
        running=true;
        side->setDisabled(true);
        scroll->setDisabled(true);
        log.clear();
        detail.clear();
        pending.clear();
        job=args.first();
        toast.stop();
        status->setText(job=="releases"?t("Checking GitHub Releases…","Recherche sur GitHub Releases…"):
                        (job=="build" || job=="rebuild")?t("Building and testing…","Compilation et tests…"):
                        t("Checking…","Vérification en cours…"));
        meter->setRange(0,0);
        meter->show();
        status->show();
        editorBar->setDisabled(true);
        monitor.stop();
        process->start(python,QStringList{"-B",script}+args);
        if (args.contains("--design-stdin")) {
            const QJsonObject patch{{"revision",editedRevision},{"changes",changes}};
            process->write(QJsonDocument(patch).toJson(QJsonDocument::Compact));
            process->closeWriteChannel();
        }
    }
    void readOutput(bool flush)
    {
        pending+=process->readAllStandardOutput();
        while (pending.contains('\n') || (flush && !pending.isEmpty())) {
            int idx=pending.indexOf('\n');
            const auto part=QString::fromUtf8(idx<0?pending:pending.left(idx));
            pending.remove(0,idx<0?pending.size():idx+1);
            if (part.startsWith("DDSTEP ")) {
                meter->setRange(0,100);
                meter->setValue(part.section(' ',1,1).toInt());
                status->setText(part.section(' ',2));
            } else log+=part+"\n";
        }
    }
    void completed(int code)
    {
        if (!running) return;
        readOutput(true);
        detail+=QString::fromUtf8(process->readAllStandardError());
        running=false;
        side->setEnabled(true);
        scroll->setEnabled(true);
        editorBar->setEnabled(true);
        const bool restored=meter->maximum()==100 && meter->value()==100;
        meter->hide();
        status->hide();
        const bool inspection=job=="diagnose"||job=="audit", online=job=="releases";
        QJsonDocument doc;
        // An online check does not refresh the local process state. Resume
        // watching after both successful and failed release checks.
        if (online && isOpen()) monitor.start();
        if (inspection || online) doc=QJsonDocument::fromJson(log.toUtf8());
        if (code || ((inspection||online) && !doc.isObject())) {
            retry.clear();
            const auto reason=(detail.trimmed().isEmpty()?log:detail).trimmed();
            if (online) {
                release={{"checked",QDateTime::currentSecsSinceEpoch()},{"failed",true}};
                if (!reason.isEmpty()) release["error"]=reason.right(360);
                showPage(1,false);
                return;
            }
            info("Dolphin Design",(restored?t("Previous state restored.\n","État précédent restauré.\n"):"")+
                 (reason.isEmpty()?t("Operation failed.","Échec de l’opération."):reason.right(540)),
                 (log+detail).right(9000));
            if (!inspection) run({"diagnose"});
            else if (data.isEmpty()) close();
            return;
        }
        if (online) {
            release=doc.object();
            release["checked"]=QDateTime::currentSecsSinceEpoch();
            showPage(1,false);
            return;
        }
        if (inspection) {
            const bool initial=data.isEmpty();
            const auto oldVersion=field("installed");
            data=doc.object();
            if (isOpen()) monitor.start();
            if (initial || oldVersion!=field("installed")) clearDraft();
            if (oldVersion!=field("installed") || scheduledCheck().value("checked").toInteger()>release.value("checked").toInteger())
                release={};
            if (initial || !selected) theme=initialTheme();
            if (initial && (blocked()||broken()||flag("protected")||removing)) page=3;
            showPage(page,initial);
            if (removing && installed() && !flag("pending")) {
                removing=false;
                mode("uninstall");
            }
            removing=false;
            if (job=="audit") {
                const bool ok=!blocked() && !broken() && !isOpen() && !flag("protected") && data["limited"].toArray().isEmpty();
                info(t("Diagnostic results","Résultats du diagnostic"),
                    field("desktop")+"  ·  "+field("session")+"\nDolphin "+field("dolphin")+"  ·  Qt "+qVersion()+
                    "\n\n"+(ok?t("Integrity and isolated startup checks passed.","Intégrité et démarrage isolé vérifiés."):
                        flag("protected")?t("Protected mode. Use Repair.","Mode protégé. Utilise Réparer."):
                        !data["limited"].toArray().isEmpty()?t("See Compatibility for details.","Consulte la rubrique Compatibilité."):
                        broken()?t("Files changed or missing. Use Repair.","Fichiers absents ou modifiés. Utilise Réparer."):field("error")));
            }
            if (!message.isEmpty() && !running) {
                status->setText(message);
                message.clear();
                status->show();
                toast.start(5200);
            }
            return;
        }
        if (job=="purge") {close();return;}
        if (job=="close-dolphin" && !retry.isEmpty()) {
            auto next=retry;
            retry.clear();
            run(next);
            return;
        }
        if (job=="preferences") release={};
        if (QStringList{"theme","customize","install","restore","uninstall","rollback","recover"}.contains(job))
            clearDraft();
        if (QStringList{"install","restore","repair","rebuild","enable","safe","rollback","update","uninstall","recover"}.contains(job)) {
            release={};
            page=0;
        }
        message=log.trimmed().section('\n',-1);
        if (job=="update") {
            info("Dolphin Design",message+"\n"+t("Reopen the manager to load the new version.",
                "Rouvre le gestionnaire pour charger la nouvelle version."));
            close();
            return;
        }
        run({"diagnose"});
    }

public:
    explicit Manager(const QStringList &args)
        : python(args[1]),script(args[2]),root(QFileInfo(script).absolutePath()),fr(args[3]=="fr"),
          removing(args[4]=="remove"),english(!fr)
    {
        setObjectName("wall");
        setWindowTitle("Dolphin Design");
        setWindowIcon(QIcon(asset("manager-icon.svg")));
        icons=QJsonDocument::fromJson(read("manager-icons.json").toUtf8()).object();
        skin();
        auto *outer=column(this,0,0);
        auto *split=line(0);
        side->setObjectName("rail");
        rail=column(side,14,7);
        rail->setContentsMargins(13,23,13,16);
        side->setFixedWidth(224);
        split->addWidget(side);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto *right=new QWidget;
        auto *body=column(right,0,0);
        body->addWidget(scroll,1);
        editorBar->setObjectName("editorBar");
        editorLine=line(10);
        editorLine->setContentsMargins(22,11,22,11);
        editorBar->setLayout(editorLine);
        editorBar->hide();
        body->addWidget(editorBar);
        split->addWidget(right,1);
        outer->addLayout(split,1);
        meter->setTextVisible(false);
        outer->addWidget(status);
        outer->addWidget(meter);
        toast.setSingleShot(true);
        connect(&toast,&QTimer::timeout,status,&QWidget::hide);
        auto env=QProcessEnvironment::systemEnvironment();
        env.insert("DOLPHIN_DESIGN_TERMINAL","1");
        env.insert("DOLPHIN_MANAGER_PROGRESS","1");
        process->setProcessEnvironment(env);
        // Only while the compatibility check is waiting for Dolphin. Keep
        // disk integrity checks, network access and GUI work out of the poll.
        probe->setProcessEnvironment(env);
        monitor.setInterval(2000);
        connect(&monitor,&QTimer::timeout,this,[this] {
            if (running || !isOpen() || probe->state()!=QProcess::NotRunning ||
                QApplication::activeModalWidget() || QApplication::activePopupWidget()) return;
            probe->start(python,{"-B",script,"busy"});
        });
        connect(probe,&QProcess::finished,this,[this](int code,QProcess::ExitStatus exit) {
            const auto response=probe->readAllStandardOutput().trimmed();
            probe->readAllStandardError();
            if (exit==QProcess::NormalExit && !code && response=="closed" && !running && isOpen() &&
                !QApplication::activeModalWidget() && !QApplication::activePopupWidget())
                run({"diagnose"});
        });
        connect(process,&QProcess::readyReadStandardOutput,this,[this]{readOutput(false);});
        connect(process,&QProcess::readyReadStandardError,this,[this]{detail=(detail+QString::fromUtf8(process->readAllStandardError())).right(20000);});
        connect(process,&QProcess::finished,this,[this](int code,QProcess::ExitStatus exit){
            completed(exit==QProcess::NormalExit?code:-1);
        });
        connect(process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
            if (e==QProcess::FailedToStart) completed(-1);
        });
        auto *help=new QShortcut(QKeySequence::HelpContents,this);
        connect(help,&QShortcut::activated,this,[this]{
            info("Dolphin Design 2.13.5",t("Alt+1 to Alt+4 switch sections. Alt+5 opens Customize. Select a theme to preview it, then apply it. "
                "Choose an update mode in Preferences. Pin a backup to keep it outside automatic rotation.",
                "Alt+1 à Alt+4 changent de section. Alt+5 ouvre Personnaliser. Sélectionne un thème pour le prévisualiser puis applique-le. "
                "Choisis le mode de mise à jour dans Préférences. Épingle une copie pour la conserver sans limite de durée."));
        });
        resize(QSize(1110,665).boundedTo(screen()->availableGeometry().size()-QSize(48,85)));
        setMinimumSize(780,480);
        run({"diagnose"});
    }
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        const int before=side->width();
        side->setFixedWidth(width()<945?204:224);
        if (before!=side->width() && !data.isEmpty() && !running) nav();
    }
    void closeEvent(QCloseEvent *e) override
    {
        if (running || (dirty() && !confirm(t("Discard changes?","Abandonner les modifications ?"),
                    t("Your edits have not been applied.","Les réglages en attente ne sont pas appliqués."),
                    t("Discard","Abandonner")))) { e->ignore();return; }
        monitor.stop();
        QWidget::closeEvent(e);
    }
};
}

#ifndef DOLPHIN_MANAGER_EDITOR_TEST
int main(int argc, char **argv)
{
    QApplication app(argc,argv);
    app.setApplicationName("Dolphin Design");
    const auto args=app.arguments();
    if (args.size()==2 && args[1]=="--probe-manager") return 0;
    if (args.size()==6 && args[1]=="--watch") {
        app.setQuitOnLastWindowClosed(false);
        QLockFile lock(args[5]+"/watch.lock");
        lock.setStaleLockTime(0);
        if (!lock.tryLock(0)) return 0;
        QFileSystemWatcher files;
        files.addPath(QFileInfo(args[4]).absolutePath());
        QProcess check;
        QTimer poll;
        poll.setInterval(10*60*1000);
        auto stop=[&]{
            if (!QFileInfo::exists(args[4]) && check.state()==QProcess::NotRunning)
                app.quit();
        };
        auto tick=[&]{
            if (!QFileInfo::exists(args[4])) return stop();
            if (check.state()==QProcess::NotRunning)
                check.start(args[2],{"-B",args[3],"scheduled"});
        };
        QObject::connect(&files,&QFileSystemWatcher::directoryChanged,&app,stop);
        QObject::connect(&check,&QProcess::finished,&app,stop);
        QObject::connect(&poll,&QTimer::timeout,&app,tick);
        QTimer::singleShot(30000,&app,tick);
        poll.start();
        return app.exec();
    }
    if (args.size()!=5) return 2;
    QTranslator qt;
    if (qt.load(QLocale(app.arguments()[3]),"qtbase","_",QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        app.installTranslator(&qt);
    Manager manager(app.arguments());
    manager.show();
    return app.exec();
}
#endif
