// Exercise the real Places scroller without relying on the number of local drives.
static void testSidebarWheel(QMainWindow *window, bool animated)
{
    auto *area = part<QScrollArea>(window, "DolphinSectionScroll");
    auto *bar = area->verticalScrollBar();
    auto *motion = part<QVariantAnimation>(area, "DolphinSidebarWheel");
    const int height = area->widget()->minimumHeight();
    const int saved = bar->value();
    area->widget()->setMinimumHeight(area->height() * 4);
    until([&] { return bar->maximum() >= 2 * bar->pageStep(); }, "scrollable sidebar fixture");
    bar->setValue(0);
    const int step = qMin(bar->pageStep(), QApplication::wheelScrollLines() * bar->singleStep());
    const auto wheel = [](QWidget *target, int angle, int pixels = 0, Qt::ScrollPhase phase = Qt::NoScrollPhase) {
        const auto pos = target->rect().center();
        QWheelEvent event(pos, target->mapToGlobal(pos), QPoint(0, pixels), QPoint(0, angle),
                          Qt::NoButton, Qt::NoModifier, phase, false);
        QApplication::sendEvent(target, &event);
    };
    wheel(area->viewport(), -120);
    require((motion->state() == QAbstractAnimation::Running) == animated, "wheel follows motion policy");
    if (animated) {
        require(bar->value() > 0 && bar->value() < step && motion->endValue().toInt() == step,
                "wheel starts promptly without jumping a full notch");
        wheel(bar, -120);
        require(motion->endValue().toInt() == 2 * step, "fast notches accumulate across the sidebar");
        // Advance the animation explicitly so frame timing cannot change the test.
        motion->setCurrentTime(motion->duration() / 2);
        const int before = bar->value();
        wheel(area->viewport(), 120);
        require(bar->value() < before && motion->endValue().toInt() == before - step,
                "reverse from the visible position, discarding pending steps");
        motion->setCurrentTime(motion->duration());
        require(bar->value() == before - step, "wheel settles at the requested position");
        wheel(area->viewport(), -120);
        wheel(area->viewport(), -10, -3);
        require(motion->state() == QAbstractAnimation::Stopped, "pixel scrolling cancels wheel easing");
        bar->setValue(0);
        wheel(area->viewport(), -180, -15);
        require(motion->state() == QAbstractAnimation::Running && motion->endValue().toInt() == 3 * step / 2,
                "Wayland mixed wheel event retains the whole step");
        wheel(area->viewport(), -180, -15, Qt::ScrollUpdate);
        require(motion->state() == QAbstractAnimation::Stopped, "touchpad gesture stays native");
        bar->setValue(0);
        auto *places = area->findChild<KFilePlacesView *>();
        require(places, "sidebar Places list");
        wheel(places->viewport(), -120);
        require(motion->state() == QAbstractAnimation::Running, "Places rows scroll the outer sidebar");
        bar->setValue(0);
        require(motion->state() == QAbstractAnimation::Stopped, "manual scroll wins over wheel easing");
    }
    area->widget()->setMinimumHeight(height);
    bar->setValue(saved);
    wait(60);
}
