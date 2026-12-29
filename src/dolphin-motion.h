// Retarget from the current value when the pointer or a disclosure reverses.
// No timer remains active at rest. The callback owns paint/geometry only.
class DolphinTransition final : public QVariantAnimation
{
public:
    DolphinTransition(QWidget *owner, int ms, std::function<void(qreal)> apply)
        : QVariantAnimation(owner), target(owner), durationMs(ms), render(std::move(apply))
    {
        setEasingCurve(QEasingCurve::OutCubic);
        connect(this, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            position = value.toReal();
            render(position);
        });
    }

    void move(qreal end, bool animate = true)
    {
        stop();
        if (!animate || qFuzzyCompare(1. + position, 1. + end) || !dolphinMotionEnabled(target)) {
            position = end;
            render(position);
            return;
        }
        const qreal from = position;
        {
            QSignalBlocker block(this);
            setStartValue(from);
            setEndValue(end);
            setDuration(dolphinDuration(durationMs));
            setCurrentTime(0);
        }
        start();
    }

    qreal value() const { return position; }

private:
    QWidget *target;
    const int durationMs;
    const std::function<void(qreal)> render;
    qreal position = 0.;
};

// Wayland can deliver the next pointer enter without a leave for the old
// control, for example when a pointer device is replaced. Watch only while
// hovered. Never poll the cursor or consume input belonging to another view.
class DolphinHoverGuard final : public QObject
{
public:
    DolphinHoverGuard(QWidget *area, std::function<void()> reset)
        : area(area), reset(std::move(reset)) {}

    void begin()
    {
        if (!tracking) {
            tracking = true;
            qApp->installEventFilter(this);
        }
    }

    void end()
    {
        if (tracking) {
            tracking = false;
            qApp->removeEventFilter(this);
            reset();
        }
    }

    bool active() const { return tracking; }

protected:
    bool eventFilter(QObject *receiver, QEvent *event) override
    {
        if (!tracking)
            return false;
        const auto type = event->type();
        if (type == QEvent::Enter || type == QEvent::MouseMove || type == QEvent::MouseButtonPress) {
            const auto pos = static_cast<QSinglePointEvent *>(event)->globalPosition();
            if (!area->rect().contains(area->mapFromGlobal(pos).toPoint()))
                end();
        } else if ((type == QEvent::WindowDeactivate && receiver == area->window()) ||
                   (type == QEvent::Hide && receiver == area)) {
            end();
        }
        return false;
    }

private:
    QWidget *const area;
    const std::function<void()> reset;
    bool tracking = false;
};

static void dolphinChevron(QPainter &painter, QPointF center, bool rtl, qreal progress)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(center);
    if (rtl)
        painter.scale(-1., 1.);
    painter.rotate(90. * progress);
    QPainterPath arrow;
    arrow.moveTo(-1.75, -3.5);
    arrow.lineTo(1.75, 0.);
    arrow.lineTo(-1.75, 3.5);
    painter.drawPath(arrow);
    painter.restore();
}

// Clip rather than shrink the contents. A changing height must never cause a
// new file listing, a grid reflow or a change to the user's selection.
class DolphinFold final : public QWidget
{
public:
    explicit DolphinFold(QWidget *parent) : QWidget(parent),
        reveal(this, 185, [this](qreal value) {
            setMaximumHeight(qMax(0, qRound(value)));
        })
    {
        connect(&reveal, &QVariantAnimation::finished, this, [this] { settle(); });
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }

    void setClosed(bool closed, bool animate)
    {
        if (closed == folded && (isHidden() == closed || reveal.state() == QAbstractAnimation::Running))
            return;
        folded = closed;
        const int from = isHidden() ? 0 : height();
        reveal.stop();
        if (!animate || !dolphinMotionEnabled(parentWidget())) {
            settle();
            return;
        }
        setMaximumHeight(from);
        show();
        layout()->activate();
        const int to = closed ? 0 : layout()->sizeHint().height();
        if (from == to || !dolphinMotionEnabled(this)) {
            settle();
            return;
        }
        reveal.move(from, false);
        reveal.move(to);
        if (reveal.state() != QAbstractAnimation::Running)
            settle();
    }

private:
    DolphinTransition reveal;
    bool folded = false;

    void settle()
    {
        setVisible(!folded);
        setMaximumHeight(QWIDGETSIZE_MAX);
    }
};
