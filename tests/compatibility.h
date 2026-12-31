// Alternate between wide and narrow layouts. Union caches tool bar item sizes.
void testCompatibility(QMainWindow *window, QTabWidget *pages)
{
    auto *menu = part<QMenu>(window, "DolphinThemeMenu");
    auto *pc = part<QWidget>(window, "DolphinComputerView");
    auto *grid = part<QToolButton>(window, "DolphinComputerGrid");
    auto *list = part<QToolButton>(window, "DolphinComputerList");
    auto *view = part<QToolButton>(window, "DolphinAppearance");
    pages->setCurrentIndex(0);
    wait(350);
    int themes = 0;
    for (auto *choice : menu->actions()) {
        auto id = choice->data().toString();
        if (id.isEmpty())
            continue;
        choice->trigger();
        wait(310);
        menu->aboutToShow();
        require(choice->isChecked() && pc->isVisible(), "theme applied in This PC");
        ++themes;
        for (int w : {1500, 580, 640, 760}) {
            window->resize(w, 650);
            wait(250);
            auto hit = [](QWidget *widget) {
                return widget->isVisible() && widget->isEnabled()
                    && widget->visibleRegion().contains(widget->rect().center());
            };
            require(id == "DolphinExplorer11" ? hit(view) : hit(grid) && hit(list),
                    "view controls accessible after resizing");
        }
        auto *title = part<QLabel>(pc, "DolphinComputerHeading");
        auto *toggle = title->parentWidget();
        auto origin = title->mapTo(toggle, QPoint(0, 0));
        auto image = toggle->grab().toImage();
        auto sample = [&](int x) {
            return image.pixelColor((origin + QPoint(x, 1)) * image.devicePixelRatio());
        };
        require(title->isVisible() && origin.x() >= 3 && image.width() > origin.x() + 3,
                "drive heading visible");
        require(sample(1) == sample(-2), "drive heading has no opaque label background");
    }
    require(themes == 4, "four themes");
    finish();
}
