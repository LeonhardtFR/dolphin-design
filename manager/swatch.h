// SPDX-License-Identifier: GPL-2.0-or-later
// Keyboard and screen readers see a regular checkable button. The preview
// uses the installed icon art so it also works offline on a first install.
class Swatch final : public QAbstractButton {
public:
    Swatch(QString title, const QString &id, QColor accent, QColor ink, QColor base,
           QColor surface, QColor divider, QColor selected, bool reduced)
        : tint(accent), foreground(ink), paper(base), card(surface), edge(divider), choice(selected)
    {
        setText(title);
        setAccessibleName(title);
        setProperty("action",id);
        setCursor(Qt::PointingHandCursor);
        setCheckable(true);
        setAutoExclusive(true);
        setFocusPolicy(Qt::StrongFocus);
        setFixedHeight(90);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        fade.setDuration(reduced?0:115);
        fade.setEasingCurve(QEasingCurve::OutCubic);
        connect(&fade,&QVariantAnimation::valueChanged,this,[this](const QVariant &v){ glow=v.toReal(); update(); });
    }
    QSize sizeHint() const override { return {104,90}; }
    QSize minimumSizeHint() const override { return {80,90}; }
    QList<QIcon> art;
    QColor chrome, panel, highlight;
protected:
    void enterEvent(QEnterEvent *e) override { QAbstractButton::enterEvent(e); animate(1.); }
    void leaveEvent(QEvent *e) override { QAbstractButton::leaveEvent(e); animate(0.); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto bounds=QRectF(rect()).adjusted(1.5,1.5,-1.5,-1.5);
        p.setPen(QPen(hasFocus()?foreground:isChecked()?tint:edge,hasFocus() || isChecked()?1.65:1));
        p.setBrush(isChecked()?choice:card);
        p.drawRoundedRect(bounds,12,12);
        p.setPen(Qt::NoPen);
        if (glow>0 || isDown()) {
            auto wash=tint;
            wash.setAlphaF(isDown()?.17:.085*glow);
            p.setBrush(wash);p.drawRoundedRect(bounds,12,12);
        }
        p.save();
        p.translate(width()/2.,34.-1.5*glow);
        if (art.isEmpty()) {
            // Miniature toolbar, breadcrumb, sidebar and file grid.
            const qreal w=qMin(102.,width()-37.);
            p.setPen(QPen(QColor(132,146,164,125),.95));
            p.setBrush(chrome);p.drawRoundedRect(QRectF(-w/2,-21,w,43),5,5);
            p.setPen(Qt::NoPen);p.setBrush(panel);
            p.drawRoundedRect(QRectF(-w*.26,-10,w*.73,30),2,2);
            p.setBrush(highlight);
            p.drawRoundedRect(QRectF(-w*.44,-17,w*.24,3),1.5,1.5);
            p.drawRoundedRect(QRectF(-w*.45,-5,w*.14,3),1.5,1.5);
            p.setBrush(QColor(140,153,173,165));
            for(int i=0;i<2;++i)p.drawRoundedRect(QRectF(-w*.45,2+i*7,w*.12,2),1,1);
            for (int i=0;i<3;i++) {
                p.setBrush(i==0?QColor("#fbc45a"):i==1?highlight:QColor("#6cd7b5"));
                const auto x=w*(-.18+i*.22);
                p.drawRoundedRect(QRectF(x,-2,w*.13,9),1.6,1.6);
                p.setBrush(QColor(142,150,166,135));
                p.drawRoundedRect(QRectF(x,10,w*.12,2),1,1);
            }
        } else {
            const int s=qMin(35,(width()-45)/3);
            for (int i=0;i<3;++i)
                art.at(i).paint(&p,QRect((i-1)*(s+5)-s/2,-s/2,s,s));
        }
        p.restore();
        if (isChecked()) {
            p.setBrush(tint); p.drawEllipse(QPointF(width()-15,15),8,8);
            p.setPen(QPen(paper,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p.drawPolyline(QPolygonF{QPointF(width()-18.5,15.),QPointF(width()-16.,17.5),QPointF(width()-11.5,12.5)});
        }
        auto f=font(); f.setPixelSize(13);f.setWeight(QFont::DemiBold);p.setFont(f);
        p.setPen(foreground);
        p.drawText(QRect(3,56,width()-6,26),Qt::AlignCenter,
                   p.fontMetrics().elidedText(text(),Qt::ElideRight,width()-7));
    }
private:
    QColor tint,foreground,paper,card,edge,choice;
    QVariantAnimation fade;
    qreal glow=0.;
    void animate(qreal to)
    {
        fade.stop();
        if (!fade.duration()) {glow=to;update();return;}
        fade.setStartValue(glow);
        fade.setEndValue(to);
        fade.start();
    }
};
