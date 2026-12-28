class DolphinHistorySwipeHint final : public QWidget
{
public:
    explicit DolphinHistorySwipeHint(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFixedHeight(38);
        hide();
    }

    void display(const QRect &pane, bool back, qreal amount, qreal opacity, bool armed, const QString &destination)
    {
        if (previous != back || objectName().isEmpty()) {
            setObjectName(back ? QStringLiteral("DolphinSwipeBack") : QStringLiteral("DolphinSwipeForward"));
            previous = back;
        }
        alpha = opacity;
        confirmed = armed;
        const auto text = armed ? destination : QString();
        if (caption != text) {
            caption = text;
            setAccessibleName(caption);
        }
        const int labelWidth = qMin(125, fontMetrics().horizontalAdvance(caption));
        resize(qMin(pane.width(), qRound(15 + (22 + (labelWidth ? labelWidth + 9 : 0)) * amount)), height());
        move(back ? pane.left() : pane.right() - width() + 1,
             pane.center().y() - height() / 2);
        if (isHidden())
            show();
        raise();
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setOpacity(alpha);
        const auto colors = palette();
        const QRectF frame = QRectF(rect()).adjusted(previous ? -12 : .5, .5, previous ? -.5 : 12, -.5);
        painter.setPen(QPen(colors.mid().color()));
        painter.setBrush(confirmed ? colors.highlight() : colors.window());
        painter.drawRoundedRect(frame, 12, 12);
        painter.setBrush(Qt::NoBrush);
        const auto color = confirmed ? colors.highlightedText().color() : colors.windowText().color();
        painter.setPen(QPen(color,
                            2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const qreal sign = previous ? -1 : 1;
        const qreal x = caption.isEmpty() ? width() / 2. : previous ? 16. : width() - 16.;
        const QPointF tip(x + sign * 3, height() / 2.);
        painter.drawPolyline(QPolygonF{tip - QPointF(sign * 5, 5), tip, tip - QPointF(sign * 5, -5)});
        const auto textRect = rect().adjusted(previous ? 29 : 9, 0, previous ? -9 : -29, 0);
        if (!caption.isEmpty() && textRect.width() > 0) {
            painter.setPen(color);
            painter.drawText(textRect, Qt::AlignVCenter | (previous ? Qt::AlignLeft : Qt::AlignRight) | Qt::TextSingleLine,
                             fontMetrics().elidedText(caption, Qt::ElideMiddle, textRect.width()));
        }
    }

private:
    bool previous = true;
    bool confirmed = false;
    qreal alpha = 1;
    QString caption;
};

class DolphinHistorySwipeMotion final : public QWidget
{
public:
    explicit DolphinHistorySwipeMotion(QWidget *parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("DolphinSwipeMotion"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_OpaquePaintEvent);
        hide();
    }

    void capture(QWidget *viewport, const QRect &outline)
    {
        still = viewport->grab();
        setGeometry(outline);
    }

    void nudge(int offset)
    {
        if (offset == 0 || still.isNull()) {
            hide();
            return;
        }
        travel = offset;
        if (isHidden()) {
            show();
            raise();
        }
        update();
    }

    void reset()
    {
        hide();
        still = {};
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), palette().base());
        painter.drawPixmap(travel, 0, still);
    }

private:
    QPixmap still;
    int travel = 0;
};

class DolphinHistorySwipe final : public QObject
{
public:
    using ActiveArea = std::function<QAbstractScrollArea *()>;
    using Destination = std::function<QString(bool)>;

    DolphinHistorySwipe(QWidget *content, QTabWidget *tabs, QAction *previous, QAction *next,
                        ActiveArea activeArea, Destination destination)
        : QObject(content), content(content), activeArea(std::move(activeArea)), back(previous), forward(next),
          destination(std::move(destination)), motion(new DolphinHistorySwipeMotion(content)),
          hint(new DolphinHistorySwipeHint(content)), expiry(this), dismissal(this)
    {
        expiry.setSingleShot(true);
        expiry.setInterval(1100);
        connect(&expiry, &QTimer::timeout, this, [this] { clearGesture(); });
        dismissal.setEasingCurve(QEasingCurve::OutCubic);
        connect(&dismissal, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            const auto remaining = value.toReal();
            motion->nudge(activated ? 0 : qRound(direction * 12 * releaseProgress * remaining));
            hint->display(outline, direction > 0, releaseProgress * remaining, releaseAlpha * remaining, activated, caption);
        });
        connect(&dismissal, &QVariantAnimation::finished, this, [this] {
            hint->hide();
            motion->reset();
        });
        if (tabs)
            connect(tabs, &QTabWidget::currentChanged, this, [this] { clearGesture(); });
        qApp->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Wheel)
            return wheel(qobject_cast<QWidget *>(watched), *static_cast<QWheelEvent *>(event));
        if (state != State::Idle && watched == content->window() &&
            (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::Hide))
            clearGesture();
        if ((state != State::Idle || dismissal.state() == QAbstractAnimation::Running) &&
            event->type() == QEvent::Resize && (watched == content || (pane && watched == pane->viewport())))
            clearGesture();
        if (state != State::Idle && (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::KeyPress)) {
            const auto *widget = qobject_cast<QWidget *>(watched);
            if (widget && widget->window() == content->window())
                clearGesture();
        }
        return false;
    }

private:
    enum class State { Idle, Pending, PassThrough, Tracking };
    static constexpr int axisThreshold = 12;
    static constexpr int activationDistance = 70;

    QWidget *const content;
    const ActiveArea activeArea;
    const QPointer<QAction> back;
    const QPointer<QAction> forward;
    const Destination destination;
    DolphinHistorySwipeMotion *const motion;
    DolphinHistorySwipeHint *const hint;
    QTimer expiry;
    QVariantAnimation dismissal;
    QPointer<QWidget> receiver;
    QPointer<QAbstractScrollArea> pane;
    State state = State::Idle;
    QPointF movement;
    int direction = 0;
    QRect outline;
    QString caption;
    qreal releaseProgress = 0;
    qreal releaseAlpha = 0;
    bool activated = false;
    bool reducedMotion = false;

    static bool horizontalScrollAvailable(QAbstractScrollArea *area)
    {
        const auto *bar = area->horizontalScrollBar();
        return bar->maximum() > bar->minimum() && area->horizontalScrollBarPolicy() != Qt::ScrollBarAlwaysOff;
    }

    void clearGesture()
    {
        expiry.stop();
        dismissal.stop();
        hint->hide();
        motion->reset();
        receiver.clear();
        pane.clear();
        state = State::Idle;
        movement = {};
        direction = 0;
    }

    void begin(QWidget *target, const QWheelEvent &event)
    {
        if (!target || !content->isAncestorOf(target) || !content->window()->isActiveWindow() ||
            QApplication::activePopupWidget() || event.modifiers() != Qt::NoModifier || event.buttons() != Qt::NoButton)
            return;
        auto *area = activeArea();
        if (!area || !area->isVisible() || horizontalScrollAvailable(area))
            return;
        const auto point = event.globalPosition().toPoint();
        auto *viewport = area->viewport();
        if (!viewport->rect().contains(viewport->mapFromGlobal(point)) ||
            (target != viewport && target != content->childAt(content->mapFromGlobal(point))))
            return;
        clearGesture();
        pane = area;
        receiver = target;
        state = State::Pending;
        expiry.start();
    }

    qreal distance() const { return direction * movement.x(); }
    qreal progress() const { return qBound(0., distance() / activationDistance, 1.); }
    QPointer<QAction> action() const { return direction > 0 ? back : forward; }

    void dismiss(bool commit)
    {
        expiry.stop();
        state = State::Idle;
        receiver.clear();
        pane.clear();
        activated = commit;
        releaseProgress = progress();
        releaseAlpha = 0.3 + 0.7 * releaseProgress;
        const int duration = !designFlag("animations") ? 0 : hint->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, hint);
        if (commit)
            motion->reset();
        if (!hint->isVisible() || duration <= 0) {
            hint->hide();
            motion->reset();
            return;
        }
        dismissal.setDuration(qMin(duration, 165));
        dismissal.setStartValue(1.);
        dismissal.setEndValue(0.);
        dismissal.start();
    }

    bool wheel(QWidget *target, const QWheelEvent &event)
    {
        if (event.phase() == Qt::ScrollBegin) {
            begin(target, event);
            return false;
        }
        if (!target || target != receiver || !pane)
            return false;

        if (event.modifiers() != Qt::NoModifier || event.buttons() != Qt::NoButton || horizontalScrollAvailable(pane)) {
            clearGesture();
            return false;
        }
        if (event.phase() == Qt::ScrollEnd || event.phase() == Qt::ScrollMomentum) {
            if (state != State::Tracking) {
                clearGesture();
                return false;
            }
            const auto history = action();
            const bool commit = distance() >= activationDistance && history && history->isEnabled() &&
                pane->isVisible() && activeArea() == pane;
            dismiss(commit);
            if (commit) {
                QTimer::singleShot(0, this, [history] {
                    if (history && history->isEnabled())
                        history->trigger();
                });
            }
            return true;
        }
        if (event.phase() != Qt::ScrollUpdate || state == State::PassThrough || event.pixelDelta().isNull() ||
            (event.source() != Qt::MouseEventSynthesizedBySystem && event.deviceType() != QInputDevice::DeviceType::TouchPad))
            return false;

        expiry.start();
        // Qt Wayland wheel deltas have the opposite sign to surface coordinates.
        // Account for natural scrolling so the arrow still follows the fingers.
        const auto delta = event.pixelDelta();
        movement += event.inverted() ? QPointF(delta) : -QPointF(delta);
        const auto x = qAbs(movement.x());
        const auto y = qAbs(movement.y());
        if (state == State::Pending) {
            if (y >= axisThreshold && y * 1.6 >= x) {
                state = State::PassThrough;
                return false;
            }
            if (x < axisThreshold || x < y * 1.6)
                return false;
            direction = movement.x() > 0 ? 1 : -1;
            const auto history = action();
            if (!history || !history->isEnabled()) {
                state = State::PassThrough;
                return false;
            }
            state = State::Tracking;
            auto *viewport = pane->viewport();
            outline = QRect(viewport->mapTo(content, QPoint()), viewport->size());
            caption = destination(direction > 0);
            reducedMotion = !designFlag("animations") || hint->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, hint) <= 0;
            if (!reducedMotion)
                motion->capture(viewport, outline);
        } else if (y >= axisThreshold && y > x) {
            dismiss(false);
            return false;
        }
        const auto amount = progress();
        motion->nudge(reducedMotion ? 0 : qRound(direction * 12 * amount));
        if (amount <= 0) {
            hint->hide();
        } else {
            hint->display(outline, direction > 0, amount, 0.3 + 0.7 * amount, distance() >= activationDistance, caption);
        }
        return true;
    }
};
