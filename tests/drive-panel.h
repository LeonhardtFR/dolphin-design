// Runs only in the interaction driver's disposable offscreen profile.
void testDrivePanel(QMainWindow *window, QTabWidget *pages)
{
    require(pages->count() == 2, "isolated PC and folder tabs");
    auto *page = part<QWidget>(window, "DolphinComputerView");
    auto *panel = part<QWidget>(page, "DolphinDrivePanel");
    auto *themes = part<QMenu>(window, "DolphinThemeMenu");
    auto *classic = part<QToolButton>(window, "DolphinManageClassic");
    auto *unified = part<QToolButton>(window, "DolphinManageDrives");
    auto *tree = part<QTreeWidget>(window, "DolphinDriveTree");
    auto *hideAbsent = part<QCheckBox>(panel, "DolphinDriveAuto");
    auto *undo = part<QToolButton>(window, "DolphinDriveUndo");
    auto *close = part<QToolButton>(panel, "DolphinDrivePanelClose");
    auto *motion = part<QVariantAnimation>(page, "DolphinDrivePanelMotion");
    auto *backdrop = part<QPushButton>(page, "DolphinDriveBackdrop");
    auto *area = part<QAbstractScrollArea>(page, "DolphinDriveScroll");
    const auto stopped = [&] { return motion->state() == QAbstractAnimation::Stopped; };
    const auto animated = [&] {
        return !qEnvironmentVariableIsSet("DOLPHIN_QA_REDUCED") &&
               panel->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, panel) > 0;
    };
    KFilePlacesView *native = nullptr;
    for (auto *view : window->findChildren<KFilePlacesView *>())
        if (view->inherits("PlacesPanel"))
            native = view;
    auto *places = native ? qobject_cast<KFilePlacesModel *>(native->model()) : nullptr;
    require(places && qEnvironmentVariable("XDG_DATA_HOME") == QDir::homePath() + "/.local/share", "isolated Places");
    const auto card = [&](QString name) -> QPushButton * {
        for (auto *b : page->findChildren<QPushButton *>("DolphinComputerCard"))
            if (b->isVisible() && b->accessibleName() == name)
                return b;
        return nullptr;
    };
    const auto buttons = [&](const char *name) {
        auto list = panel->findChildren<QToolButton *>(QString::fromLatin1(name));
        list.removeIf([](QToolButton *button) { return !button->isVisible(); });
        return list;
    };
    const auto row = [&](QString name) { return !tree->findItems(name, Qt::MatchExactly).isEmpty(); };
    const auto capture = [&](QString name) {
        if (qEnvironmentVariableIsSet("DOLPHIN_QA_DRIVE_CAPTURE")) {
            wait(200);
            require(window->isVisible() && window->grab().save(QDir::homePath() + "/" + name + ".png"), "isolated screenshot");
        }
    };
    pages->setCurrentIndex(0);
    window->resize(1370, 795);
    const QUrl phone("kdeconnect://qa-phone");
    places->addPlace("Demo phone", phone, "smartphone");
    for (const auto &name : {QStringLiteral("Studio"), QStringLiteral("Archives"), QStringLiteral("Photos")})
        places->addPlace(name, QUrl("webdav://127.0.0.1/" + name), "folder-remote");
    until([&] { return page->isVisible() && card("Studio") && row("Studio"); }, "places, tree and cards synchronized");
    require(!panel->isVisible(), "manager closed at startup");
    for (const auto &id : {"DolphinExplorer11", "DolphinPorcelaine", "DolphinArdoise", "DolphinGraphiteV3"}) {
        const auto scheme = QString::fromLatin1(id);
        QAction *theme = nullptr;
        for (auto *a : themes->actions())
            if (a->data().toString() == scheme)
                theme = a;
        require(theme && theme->isEnabled(), id);
        theme->trigger();
        wait(350);
        auto *section = part<QToolButton>(part<QWidget>(window,"DolphinComputerHeader"),"DolphinSectionToggle");
        if (section->isChecked()) section->click();
        until([&] { return tree->isVisible() && row("Studio"); }, "expanded tree synchronized");
        const auto home = QUrl::fromLocalFile(QDir::homePath());
        auto *system = tree->topLevelItem(0);
        const auto expanded = system->isExpanded();
        middleTab(pages, tree->viewport(), tree->visualItemRect(system).center(), home);
        require(tree->topLevelItem(0)->isExpanded() == expanded, "middle click preserves the drive branch");
        auto *volume = card("System drive");
        require(volume, "system card available");
        middleTab(pages, volume, volume->rect().center(), home);
        checkToolbarMenu(window);
        require(unified->isVisible() != classic->isVisible(), "one visible manager button");
        auto *toggle = unified->isVisible() ? unified : classic;
        require(toggle->visibleRegion().contains(toggle->rect().center()), "toolbar button not clipped");
        const int wide = area->viewport()->width();
        toggle->click();
        toggle->click();
        require(stopped() && panel->isHidden() && area->viewport()->width() == wide,
                "same-frame double toggle leaves no overlay");
        toggle->click();
        require(!stopped() == animated() && (stopped() || motion->duration() == 170), "opening motion policy");
        until([&] { return stopped() && panel->isVisible() && hideAbsent->isChecked(); }, "open manager, automatic by default");
        const int docked = panel->x(), narrow = area->viewport()->width();
        require(narrow < wide && docked + panel->width() == page->width() &&
                area->geometry().right() + 1 == docked, "grid and its scrollbar stay beside the docked panel");
        toggle->click();
        require(!stopped() == animated() && !toggle->isChecked(), "toolbar requests closure immediately");
        if (animated()) {
            require(motion->duration() == 150 && panel->isVisible(), "150 ms outgoing slide");
            motion->pause();
            motion->setCurrentTime(75);
            wait(20);
            const int halfway = panel->x();
            const auto *fade = qobject_cast<QGraphicsOpacityEffect *>(panel->graphicsEffect());
            require(halfway > docked && halfway < page->width() && fade &&
                    fade->opacity() > .5 && fade->opacity() < 1., "rightward slide and subtle fade");
            require(area->viewport()->width() > narrow && area->viewport()->width() < wide &&
                    area->geometry().right() + 1 == halfway,
                    "panel and live grid move together");
            require(card("Studio") && card("Photos") && card("Archives"), "no drive is removed during a slide");
            toggle->click();
            require(!stopped() && panel->x() == halfway && toggle->isChecked(), "reverse in place");
            until(stopped, "reopen settled");
            require(panel->isVisible() && !panel->graphicsEffect() && panel->x() == docked, "no stale dismissal");
            toggle->click();
        }
        until([&] { return stopped() && !panel->isVisible(); }, "toolbar closes panel");
        require(!panel->graphicsEffect() && area->viewport()->width() == wide, "full grid restored");
        for (auto *c : page->findChildren<QPushButton *>("DolphinComputerCard"))
            if (c->isVisible())
                require(!c->graphicsEffect() && c->geometry().right() < c->parentWidget()->width(),
                        "resting cards have no residual clipping or opacity");
        toggle->click();
        until(stopped, "ready for keyboard dismissal");
        panel->setFocus(Qt::ShortcutFocusReason);
        key(panel, Qt::Key_Escape);
        require(!stopped() == animated(), "Escape uses the same motion policy");
        until([&] { return stopped() && panel->isHidden() && !toggle->isChecked(); }, "Escape dismisses manager");
        toggle->click();
        until(stopped, "open for drive actions");
        auto *help = part<QLabel>(hideAbsent, "DolphinDriveHint");
        auto *heading = part<QLabel>(hideAbsent, "DolphinDriveHeading");
        require(!help->text().isEmpty() && !heading->text().isEmpty() &&
                help->geometry().top() > heading->geometry().bottom() &&
                hideAbsent->rect().contains(help->geometry()) && hideAbsent->rect().contains(heading->geometry()),
                "rule text fits the whole card");
        capture(scheme + "-empty");
        const auto pos = help->geometry().center();
        QMouseEvent down(QEvent::MouseButtonPress, pos, hideAbsent->mapToGlobal(pos), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent up(QEvent::MouseButtonRelease, pos, hideAbsent->mapToGlobal(pos), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(hideAbsent, &down);
        QApplication::sendEvent(hideAbsent, &up);
        until([&] { return !hideAbsent->isChecked(); }, "description toggles automatic hiding");
        capture(scheme + "-manual");
        hideAbsent->setFocus(Qt::TabFocusReason);
        key(hideAbsent, Qt::Key_Space);
        until([&] { return hideAbsent->isChecked(); }, "keyboard restores automatic hiding");
        wait(180);
        for (auto *c : page->findChildren<QPushButton *>("DolphinComputerCard"))
            if (c->property("driveKind") == "system")
                require(!part<QToolButton>(c,"DolphinComputerOptions")->isEnabled(), "system protected");
        part<QToolButton>(card("Studio"), "DolphinComputerOptions")->click();
        until([&] { return !card("Studio") && !row("Studio") && undo->isVisible(); }, "hidden in both views with undo");
        close->click();
        require(!stopped() == animated() && undo->isVisible(), "close button respects motion and keeps undo");
        until([&] { return !panel->isVisible() && stopped() && undo->isVisible(); }, "undo survives closing the panel");
        undo->click();
        until([&] { return card("Studio") && row("Studio") && !undo->isVisible(); }, "undo restores both views");
        toggle->click();
        wait(220);
        for (const auto &name : {QStringLiteral("Studio"),QStringLiteral("Photos")}) {
            part<QToolButton>(card(name), "DolphinComputerOptions")->click();
            until([&] { return !card(name) && !row(name); }, "manual choice");
        }
        wait(120);
        capture(scheme);
        require(buttons("DolphinDriveRestore").size()==2, "two hidden drives");
        require(buttons("DolphinDriveRestoreAll").size()==1, "one group action");
        buttons("DolphinDriveRestoreAll").first()->click();
        until([&] { return card("Photos") && card("Studio") && row("Studio"); }, "group restore");
        wait();
        part<QToolButton>(card("Studio"), "DolphinComputerOptions")->click();
        until([&] { return !card("Studio") && buttons("DolphinDriveRestore").size()==1; }, "single hide");
        wait();
        buttons("DolphinDriveRestore").first()->click();
        until([&] { return card("Studio") && row("Studio"); }, "single restore");
        window->resize(630, 640);
        wait(250);
        require(close->isVisible() && close->visibleRegion().contains(close->rect().center()), "compact close reachable");
        capture(scheme+"-compact");
        const int overlayWidth = area->viewport()->width();
        require(backdrop->isVisible() && !area->viewport()->isEnabled(), "compact backdrop shields the grid");
        backdrop->click();
        require(!stopped() == animated(), "backdrop uses same motion policy");
        if (animated()) {
            motion->pause();
            motion->setCurrentTime(75);
            const auto *fade = qobject_cast<QGraphicsOpacityEffect *>(backdrop->graphicsEffect());
            require(fade && fade->opacity() < 1. && fade->opacity() > 0. &&
                    area->viewport()->width() == overlayWidth, "compact backdrop fades over a stationary grid");
            motion->resume();
        }
        until([&] { return stopped() && !backdrop->isVisible() && !panel->isVisible(); }, "compact close settles");
        require(area->viewport()->isEnabled() && !backdrop->graphicsEffect() &&
                area->viewport()->width() == overlayWidth, "compact input restored without resizing the grid");
        toggle->click();
        until(stopped, "reopen compact panel");
        close->click();
        window->resize(1370,795);
        pages->setCurrentIndex(1);
        until([&] { return !page->isVisible() && !unified->isVisible() && !classic->isVisible(); }, "folder toolbar restored");
        capture(scheme+"-folder");
        pages->setCurrentIndex(0);
        until([&] { return page->isVisible() && card("Studio"); }, "This PC restored");
    }
    require(stopped() && panel->isHidden() && !panel->graphicsEffect() && area->viewport()->isEnabled(),
            "resize and tab switch during close leave no overlay");
    if (!qEnvironmentVariableIsSet("DOLPHIN_QA_REDUCED")) {
        const QList<int> durations{98, 150, 218, 450};
        for (int i = 0; i <= durations.size(); ++i) {
            auto *prefs = openDesignSettings(window);
            if (i < durations.size())
                part<QComboBox>(prefs, "DesignMotionSpeed")->setCurrentIndex(i);
            else
                part<QCheckBox>(prefs, "Design_animations")->setChecked(false);
            prefs->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
            wait();
            (unified->isVisible() ? unified : classic)->click();
            until(stopped, "motion setting applied");
            require(panel->isVisible(), "manager shown at selected speed");
            close->click();
            if (animated() && i < durations.size())
                require(!stopped() && motion->duration() == durations.at(i), "speed scales panel close");
            else
                require(stopped() && panel->isHidden(), "instant close with interface animations disabled");
            until(stopped, "speed test settled");
        }
    }
    auto *studio = card("Studio");
    require(studio != nullptr, "drive available for context menu");
    studio->customContextMenuRequested(studio->rect().center());
    auto *menu = part<QMenu>(page, "DolphinDriveMenu");
    auto *hide = part<QAction>(menu, "DolphinHideDrive");
    require(hide->isEnabled(), "hide available without opening manager");
    hide->trigger();
    menu->close();
    until([&] { return !card("Studio") && undo->isVisible(); }, "hide via context menu");
    undo->click();
    until([&] { return card("Studio") && !undo->isVisible(); }, "undo context menu");
    // Observe the actual Places request without launching a KIO worker or
    // contacting a device. This profile has a private, unreachable session bus.
    until([&] { return card("Demo phone") && row("Demo phone"); }, "simulated phone available");
    QObject::disconnect(native, &KFilePlacesView::tabRequested, nullptr, nullptr);
    QList<QUrl> requests;
    QObject observer;
    QObject::connect(native, &KFilePlacesView::tabRequested, &observer, [&](const QUrl &url) { requests.append(url); });
    auto *device = card("Demo phone");
    middleGesture(device, device->rect().center());
    require(requests == QList<QUrl>{phone}, "phone card requests one background tab");
    auto *disclosure = part<QToolButton>(part<QWidget>(window, "DolphinComputerHeader"), "DolphinSectionToggle");
    if (disclosure->isChecked())
        disclosure->click();
    until([&] {
        const auto rows = tree->findItems("Demo phone", Qt::MatchExactly);
        return tree->isVisible() && !rows.isEmpty() && tree->viewport()->rect().contains(tree->visualItemRect(rows.first()).center());
    }, "phone row visible");
    auto *item = tree->findItems("Demo phone", Qt::MatchExactly).first();
    middleGesture(tree->viewport(), tree->visualItemRect(item).center());
    require(requests == QList<QUrl>{phone, phone} && page->isVisible(), "phone row requests one background tab");
    QPushButton *system = nullptr;
    for (auto *c : page->findChildren<QPushButton *>("DolphinComputerCard"))
        if (c->isVisible() && c->property("driveKind") == "system")
            system = c;
    require(system && system->property("driveUrl").toUrl().toLocalFile() == QDir::homePath(), "system card points to disposable home");
    system->click();
    until([&] { return !page->isVisible() && !panel->isVisible() && !QApplication::activeModalWidget(); },
          "single click on connected card navigates directly");
    finish();
}
