// Exercise the real search editor in a wide, unsplit folder window. Record
// every resize instead of using one sleep at an assumed animation midpoint.
void testSearchMotion(QMainWindow *window)
{
    auto *field = part<QLineEdit>(window, "DolphinSearchInput");
    QGraphicsView *files = nullptr;
    for (auto *view : window->findChildren<QGraphicsView *>())
        if (view->isVisible() && view->scene()) {
            files = view;
            break;
        }
    require(files && field->isVisible() && field->text().isEmpty() && window->width() >= 850,
            "search motion fixture in a wide folder");
    window->activateWindow();
    files->setFocus(Qt::OtherFocusReason);
    wait(260);
    const int base = field->width();
    const int height = field->height();
    const bool animated = !qEnvironmentVariableIsSet("DOLPHIN_QA_REDUCED") &&
        window->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, window) > 0;
    struct Watch final : QObject {
        QList<int> widths;
        bool hidden = false;
        bool eventFilter(QObject *target, QEvent *event) override
        {
            if (event->type() == QEvent::Hide || event->type() == QEvent::HideToParent)
                hidden = true;
            if (event->type() == QEvent::Resize) {
                auto *edit = static_cast<QLineEdit *>(target);
                if (widths.isEmpty() || widths.last() != edit->width())
                    widths.append(edit->width());
            }
            return false;
        }
    } watch;
    field->installEventFilter(&watch);
    for (const bool expand : {true, false}) {
        const int from = expand ? base : base + 48;
        const int to = expand ? base + 48 : base;
        watch.widths = {from};
        if (expand)
            field->setFocus(Qt::ShortcutFocusReason);
        else
            files->setFocus(Qt::OtherFocusReason);
        until([&] { return field->width() == to; }, expand ? "search reaches +48 px" : "search returns to baseline");
        // Account for rounding to the final pixel slightly before animation end.
        wait(80);
        require(!watch.hidden && field->isVisible() && field->hasFocus() == expand &&
                field->height() == height && field->width() == to &&
                field == window->findChild<QLineEdit *>("DolphinSearchInput"),
                "same visible editor with stable focus and height throughout");
        bool monotonic = true;
        for (int i = 1; i < watch.widths.size(); ++i)
            monotonic &= expand ? watch.widths[i] > watch.widths[i-1] : watch.widths[i] < watch.widths[i-1];
        require(monotonic && watch.widths.last() == to, "no width jumps or reversals");
        require(animated ? watch.widths.size() >= 3 : watch.widths.size() == 2,
                animated ? "intermediate width is rendered" : "reduced motion goes straight to the target");
    }
    field->removeEventFilter(&watch);
}
