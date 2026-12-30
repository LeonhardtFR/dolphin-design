// The same geometry on every icon theme and screen. Draw in logical units,
// with a single accent taken from the live preview rather than a baked-in SVG.
enum class StudioGlyph { Home, Palette, Sliders, Toolbar, Motion, Modules, Layers, Info,
                         Search, Preview, Undo, Redo, Density, Height, Radius, Size, Speed };

static void drawStudioGlyph(QPainter &p, StudioGlyph glyph, QRectF box, QColor ink)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(box.topLeft());
    p.scale(box.width()/24., box.height()/24.);
    p.setPen(QPen(ink,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    auto wash=ink;
    wash.setAlphaF(.115);
    p.setBrush(wash);
    const auto dot=[&](qreal x,qreal y, qreal r) {
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawEllipse(QPointF(x,y),r,r);
        p.restore();
    };
    QPainterPath path;
    switch (glyph) {
    case StudioGlyph::Home:
        path.moveTo(3,10);
        path.lineTo(10.7,3.6); path.quadTo(12,2.5,13.3,3.6);
        path.lineTo(21,10); path.lineTo(21,19); path.quadTo(21,21,19,21);
        path.lineTo(15,21); path.lineTo(15,15); path.quadTo(15,14,14,14);
        path.lineTo(10,14); path.quadTo(9,14,9,15); path.lineTo(9,21);
        path.lineTo(5,21); path.quadTo(3,21,3,19); path.closeSubpath();
        p.drawPath(path);
        break;
    case StudioGlyph::Palette:
        path.moveTo(12,21.5);
        path.cubicTo(-1,21.5,-.4,2.5,12,2.5);
        path.cubicTo(23.4,2.5,24.4,16,16,15);
        path.cubicTo(10.8,14.5,17.7,21.5,12,21.5);
        p.drawPath(path);
        dot(7,13.5,1.3); dot(8.5,8.6,1.3); dot(13.2,7,1.3); dot(17.3,10,1.3);
        break;
    case StudioGlyph::Sliders:
        for (int y : {6,12,18}) {
            const int x=y==12?16:8;
            p.drawLine(2,y,x-2,y); p.drawLine(x+2,y,22,y);
            p.drawEllipse(QPointF(x,y),2.3,2.3);
        }
        break;
    case StudioGlyph::Toolbar:
        p.drawRoundedRect(QRectF(2,4,20,16),3,3);
        p.drawLine(2,11,22,11);
        dot(6,7.5,1); dot(9.5,7.5,1); dot(13,7.5,1);
        break;
    case StudioGlyph::Motion:
        path.moveTo(10,4.5);
        path.quadTo(11,3.8,12,4.5); path.lineTo(21.3,10.8);
        path.quadTo(23,12,21.3,13.2); path.lineTo(12,19.5);
        path.quadTo(9.6,21,9.6,18.4); path.lineTo(9.6,5.4); path.closeSubpath();
        p.drawPath(path);
        p.drawLine(4,8,6,8); p.drawLine(2,12,6,12); p.drawLine(4,16,6,16);
        break;
    case StudioGlyph::Modules:
        for (QPointF pt : {QPointF(3,3),QPointF(3,14),QPointF(14,14)})
            p.drawRoundedRect(QRectF(pt,QSizeF(7,7)),1.8,1.8);
        p.drawLine(QLineF(14.5,6.5,20.5,6.5)); p.drawLine(QLineF(17.5,3.5,17.5,9.5));
        break;
    case StudioGlyph::Layers:
        p.drawPolygon(QPolygonF{{2,7.5},{12,2.5},{22,7.5},{12,12.5}});
        for (qreal y : {12.,16.5})
            p.drawPolyline(QPolygonF{{2,y},{12,y+5},{22,y}});
        break;
    case StudioGlyph::Info:
        p.drawEllipse(QPointF(12,12),9.5,9.5);
        dot(12,7.5,1.2);
        p.drawLine(12,11,12,17);
        break;
    case StudioGlyph::Search:
        p.drawEllipse(QPointF(10.5,10.5),7.5,7.5);
        p.drawLine(16,16,21,21);
        break;
    case StudioGlyph::Preview:
        path.moveTo(1.5,12);
        path.cubicTo(7,2,17,2,22.5,12); path.cubicTo(17,22,7,22,1.5,12);
        p.drawPath(path);
        p.drawEllipse(QPointF(12,12),3.2,3.2);
        break;
    case StudioGlyph::Redo:
    case StudioGlyph::Undo:
        if (glyph==StudioGlyph::Redo) { p.translate(24,0); p.scale(-1,1); }
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(QPolygonF{{9,4},{4,9},{9,14}});
        path.moveTo(4,9); path.lineTo(15,9); path.cubicTo(22.5,9,22.5,20,15,20); path.lineTo(11,20);
        p.drawPath(path);
        break;
    case StudioGlyph::Density:
        for (int y : {5,12,19}) { dot(4,y,1.5); p.drawLine(9,y,21,y); }
        break;
    case StudioGlyph::Height:
        p.drawLine(4,3,20,3); p.drawLine(4,21,20,21); p.drawLine(12,7,12,17);
        for (int s : {-1,1})
            p.drawPolyline(QPolygon{QPoint(9,12+s*2),QPoint(12,12+s*5),QPoint(15,12+s*2)});
        break;
    case StudioGlyph::Radius:
        p.setBrush(Qt::NoBrush);
        path.moveTo(4,20); path.lineTo(4,13); path.quadTo(4,4,13,4); path.lineTo(20,4);
        p.drawPath(path);
        dot(4,4,1.5); dot(12,12,1.5);
        break;
    case StudioGlyph::Size:
        p.drawRoundedRect(QRectF(5,2.5,14,19),2,2);
        p.drawLine(9,9,15,9); p.drawLine(9,13,13,13);
        break;
    case StudioGlyph::Speed:
        p.drawArc(QRectF(2.5,4,19,19),-30*16,240*16);
        p.drawLine(12,14,16,9); dot(12,14,2);
        break;
    }
    p.restore();
}

class StudioPageDelegate final : public QStyledItemDelegate
{
public:
    explicit StudioPageDelegate(QListWidget *list) : QStyledItemDelegate(list), view(list)
    {
        hover.setParent(this);
        view->setMouseTracking(true);
        view->viewport()->installEventFilter(this);
        connect(view,&QListWidget::entered,this,[this](const QModelIndex &i){ pointAt(i.row()); });
        connect(view,&QListWidget::viewportEntered,this,[this]{ pointAt(-1); });
    }

    void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const override
    {
        const auto name=index.data().toString();
        const bool compact=name.isEmpty();
        const bool selected=view->currentIndex()==index && !searching;
        const bool keyboard=(opt.state & QStyle::State_HasFocus) && view->testAttribute(Qt::WA_KeyboardFocusChange);
        // QSS gives the transparent list a transparent black Window brush.
        // Contrast must be computed against the dialog behind it.
        const auto palette=view->window()->palette();
        const auto paper=palette.window().color(), ink=palette.windowText().color();
        const auto tint=palette.link().color();
        const qreal glow=index.row()==over?hover.value():index.row()==out?1.-hover.value():0.;
        const auto fill=dolphinMixColor(paper,selected?tint:ink,selected?.16+.05*glow:.07*glow);
        const auto bounds=QRectF(opt.rect).adjusted(1,2,-1,-2);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (selected || keyboard || glow>0.) {
            p->setPen(keyboard ? QPen(tint,1.5) : QPen(Qt::NoPen));
            p->setBrush(fill);
            p->drawRoundedRect(bounds,10,10);
        }
        const auto iconInk=selected ? designReadableAccent(tint,fill,ink) : dolphinMixColor(paper,ink,.76+.22*glow);
        const int x=compact ? opt.rect.x()+(opt.rect.width()-22)/2 : opt.rect.x()+14;
        const QRect icon(x,opt.rect.y()+(opt.rect.height()-22)/2,22,22);
        drawStudioGlyph(*p,StudioGlyph(index.data(Qt::UserRole).toInt()),
                        QStyle::visualRect(opt.direction,opt.rect,icon),iconInk);
        if (!compact) {
            auto font=opt.font;
            if (font.pointSizeF()>0 && font.pointSizeF()<=10) font.setPointSizeF(font.pointSizeF()+.5);
            if (selected) font.setWeight(QFont::DemiBold);
            p->setFont(font);
            p->setPen(selected?ink:dolphinMixColor(paper,ink,.87+.13*glow));
            const auto caption=QStyle::visualRect(opt.direction,opt.rect,opt.rect.adjusted(48,0,-10,0));
            p->drawText(caption,Qt::AlignVCenter|Qt::AlignLeading|Qt::TextSingleLine,
                        p->fontMetrics().elidedText(name,Qt::ElideRight,caption.width()));
        }
        p->restore();
    }

    void setSearching(bool on)
    {
        if (searching==on) return;
        searching=on;
        view->viewport()->update();
    }

protected:
    bool eventFilter(QObject *object,QEvent *event) override
    {
        if (object==view->viewport() && (event->type()==QEvent::Leave || event->type()==QEvent::Hide))
            pointAt(-1);
        return QStyledItemDelegate::eventFilter(object,event);
    }

private:
    QListWidget *const view;
    int over=-1,out=-1;
    bool searching=false;
    DolphinTransition hover{view,110,[this](qreal) {
        for (int i : {over,out})
            if (i>=0) view->viewport()->update(view->visualItemRect(view->item(i)));
    }};
    void pointAt(int row)
    {
        if (row==over) return;
        if (out>=0) view->viewport()->update(view->visualItemRect(view->item(out)));
        out=over;
        over=row;
        if (row<0) view->viewport()->unsetCursor();
        else view->viewport()->setCursor(Qt::PointingHandCursor);
        hover.move(0.,false);
        hover.move(1.,designFlag("fxPanel"));
    }
};

// Small controls use the same strokes as the navigation. Render at the
// widget's actual screen scale, including when the dialog changes monitors.
class StudioSymbol final : public QWidget
{
public:
    StudioSymbol(StudioGlyph glyph,QWidget *parent) : QWidget(parent), glyph(glyph)
    {
        setFixedSize(20,20);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        drawStudioGlyph(p,glyph,rect(),dolphinMixColor(palette().window().color(),palette().windowText().color(),.76));
    }
private:
    StudioGlyph glyph;
};
