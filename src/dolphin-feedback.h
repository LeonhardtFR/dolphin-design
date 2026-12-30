// Effects are transient. Geometry, keyboard focus and the target of an
// in-progress click always belong to the live Qt control.
class DolphinReveal final : public QGraphicsEffect
{
public:
    enum Kind { Menu, Filters, DockSide, DockBelow, QuickLook, NextFile, PreviousFile, Actions, Empty, Studio, Devices, Scheme };
    static void play(QWidget *widget, Kind kind, int ms, bool reverse = false,
                     std::function<void()> done = {})
    {
        auto *old = dynamic_cast<DolphinReveal *>(widget->graphicsEffect());
        const auto *effectKey = kind == Menu ? "fxMenu" : kind == Scheme ? "fxTheme" : kind == Devices ? "fxUsb" :
            (kind == NextFile || kind == PreviousFile || kind == Empty) ? "fxFolder" : "fxPanel";
        if (!designFlag(effectKey) || !dolphinMotionEnabled(widget) || (widget->graphicsEffect() && !old)) {
            if (old)
                widget->setGraphicsEffect(nullptr);
            if (done)
                done();
            return;
        }
        const auto start = old ? old->progress : reverse ? 1. : 0.;
        auto *effect = new DolphinReveal(kind, start);
        effect->parentWidgetRTL = widget->isRightToLeft();
        widget->setGraphicsEffect(effect);
        auto &run = effect->run;
        run.setDuration(dolphinDuration(ms));
        run.setStartValue(start);
        run.setEndValue(reverse ? 0. : 1.);
        run.setEasingCurve(reverse ? QEasingCurve::InCubic : QEasingCurve::OutCubic);
        connect(&run, &QVariantAnimation::finished, effect, [widget, done] {
            // Detach after the animation has unwound; this deletes the effect.
            const auto finish = done;
            widget->setGraphicsEffect(nullptr);
            if (finish)
                finish();
        }, Qt::QueuedConnection);
        run.start();
    }

protected:
    void draw(QPainter *painter) override
    {
        const qreal left = 1. - progress;
        const auto area = sourceBoundingRect();
        painter->save();
        painter->setClipRect(area, Qt::IntersectClip);
        painter->setOpacity(painter->opacity() * (1. - .76 * left));
        switch (kind) {
        case Scheme: break;
        case Studio: case Devices:
            painter->translate(0, (kind == Devices ? 11. : 6.) * left);
            break;
        case QuickLook:
            painter->setRenderHint(QPainter::SmoothPixmapTransform);
            painter->translate(area.center());
            painter->scale(1. - .05 * left, 1. - .05 * left);
            painter->translate(-area.center());
            break;
        case DockSide:
            painter->translate((parentWidgetRTL ? -1 : 1) * area.width() * left, 0);
            break;
        case DockBelow: painter->translate(0, area.height() * left); break;
        case Filters: painter->translate(0, -area.height() * left); break;
        case Menu:
            painter->setRenderHint(QPainter::SmoothPixmapTransform);
            painter->translate(area.center());
            painter->scale(1. - .02 * left, 1. - .02 * left);
            painter->translate(-area.center());
            break;
        case NextFile: case PreviousFile:
            painter->translate((parentWidgetRTL != (kind == PreviousFile) ? -1 : 1) * 10. * left, 0.);
            break;
        case Actions: painter->translate(0, 4. * left); break;
        case Empty: painter->translate(0, 10. * left); break;
        }
        QPoint offset;
        const auto surface = sourcePixmap(Qt::LogicalCoordinates, &offset, NoPad);
        painter->drawPixmap(offset, surface);
        painter->restore();
    }
private:
    DolphinReveal(Kind kind, qreal start) : kind(kind), progress(start)
    {
        setObjectName(QStringLiteral("DolphinReveal"));
        run.setObjectName(QStringLiteral("DolphinRevealMotion"));
        connect(&run, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            progress = v.toReal();
            update();
        });
    }
    const Kind kind;
    qreal progress;
    bool parentWidgetRTL = false;
    QVariantAnimation run{this};
};

// A small, transparent ink layer on top of a button or search field.
// Never adjust icon, text, menu arrow or layout margins when pressing it.
class DolphinInk final : public QWidget
{
public:
    explicit DolphinInk(QWidget *owner) : QWidget(owner), field(qobject_cast<QLineEdit *>(owner))
    {
        setObjectName(QStringLiteral("DolphinControlFeedback"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setGeometry(owner->rect());
        owner->installEventFilter(this);
        if (auto *button = qobject_cast<QAbstractButton *>(owner)) {
            connect(button, &QAbstractButton::pressed, this, [this] { pressure.move(1.); });
            connect(button, &QAbstractButton::released, this, [this] { pressure.move(0.); });
        }
        show();
        raise();
    }

    void enter()
    {
        if (!field)
            guard.begin();
        glow.move(1.);
    }

protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::Resize)
            setGeometry(parentWidget()->rect());
        if (event->type() == QEvent::Leave && !field)
            guard.end();
        if (event->type() == QEvent::FocusOut && field)
            glow.move(0.);
        if (event->type() == QEvent::Hide || event->type() == QEvent::EnabledChange) {
            guard.end();
            glow.move(0., false);
            pressure.move(0., false);
        }
        return false;
    }

    void paintEvent(QPaintEvent *) override
    {
        if (glow.value() <= 0. && pressure.value() <= 0.)
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        auto accent = palette().link().color();
        p.setPen(Qt::NoPen);
        if (field) {
            accent.setAlphaF(.055 * glow.value());
            p.setBrush(accent);
            p.drawRoundedRect(QRectF(rect()).adjusted(1., 1., -1., -1.), 5., 5.);
            return;
        }
        const auto inset = 1. + 1.5 * pressure.value();
        accent.setAlphaF(.09 * glow.value() + .14 * pressure.value());
        p.setBrush(accent);
        accent.setAlphaF(.16 * glow.value() + .27 * pressure.value());
        p.setPen(accent);
        p.drawRoundedRect(QRectF(rect()).adjusted(inset, inset, -inset, -inset), 6, 6);
    }
private:
    const bool field;
    DolphinTransition glow{this, field ? 180 : 100, [this](qreal) { update(); }};
    DolphinTransition pressure{this, 100, [this](qreal) { update(); }};
    DolphinHoverGuard guard{parentWidget(), [this] { glow.move(0.); pressure.move(0.); }};
};

// Use the native style's slider rectangle. Only the paint width changes,
// so the page step, dragging and full-size hit area remain untouched.
class DolphinScrollFeedback final : public QObject
{
public:
    explicit DolphinScrollFeedback(QScrollBar *bar) : QObject(bar), bar(bar)
    {
        setObjectName(QStringLiteral("DolphinScrollFeedback"));
        amount.setParent(this);
        amount.setObjectName(QStringLiteral("DolphinScrollWidth"));
        bar->installEventFilter(this);
        connect(bar, &QScrollBar::sliderReleased, this, [this] { amount.move(guard.active() ? 1. : 0.); });
    }
protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::Enter) {
            guard.begin();
            amount.move(1.);
        } else if (event->type() == QEvent::Leave) {
            guard.end();
        } else if (event->type() == QEvent::Paint && bar->orientation() == Qt::Vertical &&
                   bar->maximum() > bar->minimum() && bar->isEnabled()) {
            QStyleOptionSlider option;
            option.initFrom(bar);
            option.orientation = Qt::Vertical;
            option.upsideDown = bar->invertedAppearance();
            option.minimum = bar->minimum();
            option.maximum = bar->maximum();
            option.pageStep = bar->pageStep();
            option.singleStep = bar->singleStep();
            option.sliderPosition = bar->sliderPosition();
            option.sliderValue = bar->value();
            auto *style = bar->style();
            const auto handle = style->subControlRect(QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarSlider, bar);
            if (handle.isEmpty())
                return false;
            QPainter p(bar);
            p.fillRect(bar->rect(), bar->palette().base());
            option.subControls = QStyle::SC_ScrollBarAddLine | QStyle::SC_ScrollBarSubLine;
            style->drawComplexControl(QStyle::CC_ScrollBar, &option, &p, bar);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            auto ink = bar->palette().text().color();
            ink.setAlphaF(.36 + .26 * amount.value());
            p.setBrush(ink);
            const auto w = qMin(qreal(bar->width()), 4. + amount.value() * 4.);
            p.drawRoundedRect(QRectF((bar->width() - w) / 2., handle.y(), w, handle.height()), w / 2., w / 2.);
            return true;
        }
        return false;
    }
private:
    QScrollBar *bar;
    DolphinTransition amount{bar, 120, [this](qreal) { bar->update(); }};
    DolphinHoverGuard guard{bar, [this] { if (!bar->isSliderDown()) amount.move(0.); }};
};

class DolphinEmptyArt final : public QWidget
{
public:
    explicit DolphinEmptyArt(QWidget *owner) : QWidget(owner)
    {
        setFixedSize(136, 82);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto base = palette().base().color();
        const auto ink = palette().link().color();
        const auto blend = [&](qreal amount) { return dolphinMixColor(base, ink, amount); };
        p.setPen(Qt::NoPen);
        p.setBrush(blend(.13));
        p.drawEllipse(QRectF(21, 70, 94, 8));
        QPainterPath back;
        back.moveTo(29, 66);
        back.lineTo(26, 22);
        back.quadTo(26, 17, 32, 17);
        back.lineTo(52, 17);
        back.quadTo(56, 17, 61, 24);
        back.lineTo(98, 24);
        back.quadTo(105, 24, 104, 31);
        back.lineTo(101, 66);
        p.fillPath(back, blend(.78));
        p.save();
        p.translate(66, 35);
        p.rotate(-8);
        p.setBrush(blend(.09));
        p.setPen(QPen(blend(.5), 1.2));
        p.drawRoundedRect(QRectF(-23, -25, 52, 51), 5, 5);
        p.setPen(QPen(blend(.42), 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(-14, -15, 7, -15);
        p.drawLine(-14, -8, 18, -8);
        p.restore();
        QLinearGradient front(0, 35, 0, 73);
        front.setColorAt(0., blend(.48));
        front.setColorAt(1., blend(.29));
        p.setBrush(front);
        p.setPen(QPen(ink, 1.2));
        p.drawRoundedRect(QRectF(30, 35, 81, 37), 7, 7);
        p.setPen(QPen(ink, 2., Qt::SolidLine, Qt::RoundCap));
        for (auto point : {QPoint(15, 40), QPoint(113, 15), QPoint(123, 58)}) {
            const int r = point.x() == 113 ? 5 : 3;
            p.drawLine(point - QPoint(r, 0), point + QPoint(r, 0));
            p.drawLine(point - QPoint(0, r), point + QPoint(0, r));
        }
    }
};
