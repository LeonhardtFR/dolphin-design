class DolphinFeatureSwitch : public QCheckBox
{
public:
    DolphinFeatureSwitch(const QString &name, QWidget *parent)
        : QCheckBox(name, parent), slide(this, 145, [this](qreal) { update(); })
    {
        setAccessibleName(name);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        connect(this, &QCheckBox::toggled, this, [this](bool on) { slide.move(on ? 1. : 0.); });
    }

    QSize sizeHint() const override
    {
        return {fontMetrics().horizontalAdvance(accessibleName()) + 74, qMax(48, fontMetrics().height() + 22)};
    }

protected:
    bool hitButton(const QPoint &pos) const override { return rect().contains(pos); }
    void paintEvent(QPaintEvent *) override
    {
        const auto colors = palette();
        const auto ink = colors.windowText().color();
        const auto base = colors.window().color();
        const auto accent = designReadableAccent(colors.link().color(), base, ink);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (underMouse() || hasFocus()) {
            p.setPen(hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange) ? QPen(accent, 1.5) : QPen(Qt::NoPen));
            auto color = ink;
            color.setAlphaF(isDown() ? .11 : .055);
            p.setBrush(color);
            p.drawRoundedRect(QRectF(rect()).adjusted(1, 2, -1, -2), 7, 7);
        }
        p.setPen(ink);
        const auto bounds = rect().adjusted(10, 0, -56, 0);
        p.drawText(bounds, Qt::AlignVCenter | Qt::AlignLeft, fontMetrics().elidedText(accessibleName(), Qt::ElideRight, bounds.width()));

        paintTrack(p, QRectF(width() - 47, qRound((height() - 20) / 2.), 37, 20), base, ink, accent);
    }

    void paintTrack(QPainter &p, const QRectF &track, QColor base, QColor ink, QColor accent) const
    {
        const qreal fraction = slide.value();
        p.setPen(QPen(dolphinMixColor(dolphinMixColor(base, ink, .49), accent, fraction), 1.2));
        p.setBrush(dolphinMixColor(dolphinMixColor(base, ink, .08), accent, fraction));
        p.drawRoundedRect(track, 10, 10);
        p.setPen(Qt::NoPen);
        const auto thumb = accent.lightnessF() < .5 ? QColor(Qt::white) : base;
        p.setBrush(dolphinMixColor(dolphinMixColor(base, ink, .76), thumb, fraction));
        const auto radius = underMouse() ? 7. : 6.;
        p.drawEllipse(QPointF(track.left() + 10 + 17 * fraction, track.center().y()), radius, radius);
    }

    DolphinTransition slide;
};
