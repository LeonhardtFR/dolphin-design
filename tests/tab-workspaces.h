// Included by interactions.cpp in its anonymous namespace. The motion profile
// has two local folders, This PC and Documents, in a disposable home.
void middleButton(QTabBar *tabs, QPoint point, QEvent::Type type)
{
    QMouseEvent event(type, point, tabs->mapToGlobal(point), Qt::MiddleButton,
                      type == QEvent::MouseButtonPress ? Qt::MiddleButton : Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(tabs, &event);
}

void testTabArrival(QMainWindow *window, QTabWidget *pages, bool animated)
{
    auto *tabs = part<QTabBar>(window, "DolphinHeaderTabs");
    auto *add = part<QToolButton>(window, "DolphinAddTab");
    auto *entry = part<QVariantAnimation>(tabs, "DolphinTabArrival");
    auto *slide = part<QVariantAnimation>(tabs, "DolphinTabActivation");
    auto *original = pages->currentWidget();
    const auto previous = tabs->tabRect(tabs->currentIndex());
    const int count = tabs->count();
    gesture(add, add->rect().center(), true);
    until([&] {
        return tabs->count() == count + 1 && pages->currentWidget() != original &&
               tabs->currentIndex() == pages->currentIndex() && tabs->rect().contains(tabs->tabRect(tabs->currentIndex()));
    }, "new tab reaches its final slot");
    const int index = tabs->currentIndex();
    auto *close = part<QToolButton>(tabs->tabButton(index, QTabBar::RightSide), "DolphinTabClose");
    auto *effect = qobject_cast<QGraphicsOpacityEffect *>(close->graphicsEffect());
    require(effect && close->isVisible(), "new close button available");
    if (animated) {
        require(slide->state() == QAbstractAnimation::Running && entry->state() == QAbstractAnimation::Running,
                "new tab runs both transitions");
        entry->setCurrentTime(entry->duration()/4);
        const auto opacity = effect->opacity();
        entry->setCurrentTime(entry->duration());
        // At the last millisecond of an OutCubic slide the difference should
        // be subpixel. A stale pre-layout target makes the background jump.
        slide->setCurrentTime(slide->duration()-1);
        const auto before = tabs->grab().toImage();
        slide->setCurrentTime(slide->duration());
        const auto after = tabs->grab().toImage();
        require(before.size() == after.size() && !after.isNull(), "stable tab strip dimensions");
        int changed = 0;
        for (int y=0; y<after.height(); ++y)
            for (int x=0; x<after.width(); ++x)
                changed += before.pixel(x,y) != after.pixel(x,y);
        require(changed < after.width(), "no last-frame jump on new tab");
        require(opacity > 0. && opacity < 1., "close button fades with its tab");
    } else {
        require(slide->state() == QAbstractAnimation::Stopped && entry->state() == QAbstractAnimation::Stopped,
                "new tab respects reduced motion");
    }
    require(effect->opacity() == 1. && tabs->tabRect(pages->indexOf(original)) == previous,
            "opening a tab leaves the previous caption in place");
    close->click();
    until([&] { return tabs->count() == count && pages->currentWidget() == original; }, "close returns to the original page");
    wait(animated ? slide->duration()+60 : 60);
}

void testTabPointer(QMainWindow *window, QTabWidget *pages)
{
    auto *tabs = part<QTabBar>(window, "DolphinHeaderTabs");
    const int active = pages->currentIndex();
    const int other = 1 - active;
    const auto point = tabs->tabRect(other).center();
    const auto preview = [&] {
        for (auto *panel : window->findChildren<QWidget *>("DolphinTabPreview"))
            if (panel->isVisible())
                return true;
        return false;
    };
    auto enter = [&](QPoint p) {
        QEnterEvent event(p, tabs->mapTo(window, p), tabs->mapToGlobal(p));
        QApplication::sendEvent(tabs, &event);
    };
    auto *focus = QApplication::focusWidget();
    enter(point);
    require(!preview(), "enter does not show a tab preview immediately");
    until(preview, "enter without MouseMove shows a tab preview");
    require(pages->currentIndex() == active && QApplication::focusWidget() == focus, "preview preserves focus and tab");
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(tabs, &leave);
    require(!preview(), "leave dismisses tab preview");
    auto *close = part<QToolButton>(tabs->tabButton(other, QTabBar::RightSide), "DolphinTabClose");
    enter(close->mapTo(tabs, close->rect().center()));
    wait(500);
    require(!preview(), "enter over the close button skips tab preview");
    QApplication::sendEvent(tabs, &leave);

    middleButton(tabs, point, QEvent::MouseButtonPress);
    middleButton(tabs, tabs->tabRect(active).center(), QEvent::MouseButtonRelease);
    require(pages->count() == 2, "releasing on a different tab cancels the middle click");
    for (auto type : {QEvent::UngrabMouse, QEvent::WindowDeactivate}) {
        middleButton(tabs, point, QEvent::MouseButtonPress);
        QEvent interruption(type);
        QApplication::sendEvent(tabs, &interruption);
        middleButton(tabs, point, QEvent::MouseButtonRelease);
        wait();
        require(pages->count() == 2 && pages->currentIndex() == active, "interrupted middle click leaves tabs alone");
    }
}

void testTabWorkspaces(QMainWindow *window, QTabWidget *pages)
{
    using Location = QUrl (*)(const void *);
    const auto location = reinterpret_cast<Location>(dlsym(RTLD_DEFAULT, "_ZNK11DolphinView3urlEv"));
    require(location && pages->count() == 2, "workspace fixture");
    auto folder = [&](int index) {
        for (auto *view : pages->widget(index)->findChildren<QWidget *>())
            if (view->inherits("DolphinView"))
                return location(view).adjusted(QUrl::StripTrailingSlash);
        return QUrl();
    };
    const auto first = folder(0), second = folder(1);
    require(first.isLocalFile() && second.isLocalFile() && first != second, "two distinct workspace folders");
    const int active = pages->currentIndex();
    auto *original = pages->widget(1 - active);
    original->setProperty("designTabPinned", true);
    original->setProperty("designTabGroup", QStringLiteral("Album"));
    original->setProperty("designTabColor", 2);
    original->setProperty("designTabFolded", true);
    pages->currentWidget()->setProperty("designTabGroup", QStringLiteral("Reading"));
    pages->currentWidget()->setProperty("designTabFolded", true);

    auto *controls = part<QToolButton>(window, "DolphinAllTabs");
    auto *menu = part<QMenu>(window, "DolphinAllTabsMenu");
    auto spaces = [&] {
        controls->click();
        wait();
        menu->hide();
        auto *submenu = part<QMenu>(menu, "DolphinWorkspaces");
        submenu->aboutToShow();
        return submenu;
    };
    auto *save = part<QAction>(spaces(), "DolphinWorkspaceSave");
    QTimer::singleShot(60, [] {
        auto *input = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
        require(input, "workspace name dialog");
        input->setTextValue(QStringLiteral("WorkspaceQA"));
        input->accept();
    });
    // A native tooltip can still describe a previous location.
    const auto tip = pages->tabToolTip(1 - active);
    pages->setTabToolTip(1 - active, folder(active).toLocalFile());
    save->trigger();
    pages->setTabToolTip(1 - active, tip);
    QAction *restore = nullptr;
    for (auto *action : spaces()->actions())
        if (action->text().remove(QLatin1Char('&')) == QStringLiteral("WorkspaceQA"))
            restore = action;
    require(restore && restore->isEnabled(), "saved workspace available in rebuilt menu");
    restore->trigger();
    until([&] {
        return pages->count() == 4 && pages->currentIndex() == active + 2 &&
               folder(2) == first && folder(3) == second;
    }, "workspace appended in order with correct active page and paths");
    require(pages->widget(1 - active) == original && original->property("designTabGroup").toString() == "Album" &&
            folder(0) == first && folder(1) == second, "original tabs and group preserved");
    auto *copy = pages->widget(3 - active);
    require(copy->property("designTabPinned").toBool() && copy->property("designTabGroup").toString() == "Album (2)" &&
            copy->property("designTabColor").toInt() == 2 && copy->property("designTabFolded").toBool(),
            "restored tab retains pin, color and fold in a separate group");
    auto *selected = pages->currentWidget();
    require(selected->property("designTabGroup").toString() == "Reading (2)" &&
            selected->property("designTabFolded").toBool() && !selected->property("designTabPinned").toBool(),
            "restoring the selected page preserves its collapsed group");
    auto *tabs = part<QTabBar>(window, "DolphinHeaderTabs");
    until([&] { return tabs->count() == 4 && tabs->currentIndex() == active + 2; }, "restored header");
    const int index = tabs->currentIndex();
    auto *slot = tabs->tabButton(index, QTabBar::RightSide);
    require(!part<QToolButton>(slot, "DolphinTabClose")->isEnabled(), "hidden close cannot receive focus");
    const auto point = tabs->tabRect(index).center();
    middleButton(tabs, point, QEvent::MouseButtonPress);
    middleButton(tabs, point, QEvent::MouseButtonRelease);
    wait();
    require(pages->count() == 4 && pages->currentWidget() == selected, "middle-click on heading preserves tab");
    gesture(tabs, point, true);
    until([&] { return !selected->property("designTabFolded").toBool() && slot->isEnabled() &&
                       slot->focusProxy()->isEnabled(); }, "heading expands the restored group");
    const auto tab = tabs->tabRect(index);
    const QPoint label(tab.right() - 48, tab.center().y());
    middleButton(tabs, label, QEvent::MouseButtonPress);
    require(pages->count() == 4, "middle press alone never closes a tab");
    middleButton(tabs, label, QEvent::MouseButtonRelease);
    until([&] { return pages->count() == 3 && tabs->count() == 3; }, "middle release closes one ordinary tab");
}
