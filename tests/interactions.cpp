#include <QStandardPaths>
#include <QListWidget>
#include <QWidgetAction>
#include <QWindow>
#include <typeinfo>
#include <QPixmapCache>
// Test-only Qt startup callback. CMake does not install this target.
// Keep all events inside the offscreen process and its disposable home.
#include <QApplication>
#include <KFileItem>
#include <KFilePlacesModel>
#include <KFilePlacesView>
#include <kio/storedtransferjob.h>
#include <QCheckBox>
#include <QClipboard>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QInputDialog>
#include <QGraphicsView>
#include <QGraphicsEffect>
#include <QGraphicsOpacityEffect>
#include <QDockWidget>
#include <QScrollArea>
#include <QSet>
#include <QScrollBar>
#include <QSlider>
#include <QShortcut>
#include <QSpinBox>
#include <QGraphicsWidget>
#include <QTabBar>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QLayout>
#include <QListView>
#include <QMainWindow>
#include <QMessageBox>
#include <QTreeWidget>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QVariantAnimation>
#include <QMap>
#include <QMenu>
#include <QMimeData>
#include <QTextDocumentFragment>
#include <QDrag>
#include <QDragMoveEvent>
#include <QPainter>
#include <QPdfWriter>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QStyle>
#include <QStyleOptionButton>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <dlfcn.h>
#include <cstdio>
#include <memory>

namespace {
void require(bool ok, const char *test)
{
    if (!ok) {
        std::fprintf(stderr, "FAILED: %s\n", test);
        std::fflush(stderr);
        std::_Exit(10);
    }
    std::fprintf(stderr, "OK: %s\n", test);
}

template<class T> T *part(QObject *parent, const char *name)
{
    auto *object = parent ? parent->findChild<T *>(QString::fromLatin1(name)) : nullptr;
    require(object != nullptr, name);
    return object;
}

void wait(int ms = 100)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

template<class Check> void until(Check check, const char *name)
{
    QElapsedTimer elapsed;
    elapsed.start();
    while (!check() && elapsed.elapsed() < 4500)
        wait(50);
    require(check(), name);
}

void key(QWidget *widget, int code, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QKeyEvent press(QEvent::KeyPress, code, modifiers);
    QApplication::sendEvent(widget, &press);
    QKeyEvent release(QEvent::KeyRelease, code, modifiers);
    QApplication::sendEvent(widget, &release);
}

void finish()
{
    QFile success(QDir::homePath() + "/.success");
    require(success.open(QIODevice::WriteOnly), "complete");
    success.close();
    QCoreApplication::exit(0);
}

void testNetwork(QTabWidget *pages)
{
    using Items = KFileItemList (*)(const void *);
    using Location = QUrl (*)(const void *);
    const auto items = reinterpret_cast<Items>(dlsym(RTLD_DEFAULT, "_ZNK11DolphinView5itemsEv"));
    const auto location = reinterpret_cast<Location>(dlsym(RTLD_DEFAULT, "_ZNK11DolphinView3urlEv"));
    require(items && location && pages->count() == 2, "two native tabs for WebDAV");
    QPointer<QWidget> remote;
    int index = -1;
    for (int i = 0; i < pages->count(); ++i) {
        for (auto *view : pages->widget(i)->findChildren<QWidget *>()) {
            if (view->inherits("DolphinView") && location(view).scheme() == "webdav") {
                index = i;
                remote = view;
                break;
            }
        }
    }
    require(remote && location(remote).host() == "127.0.0.1", "loopback share in Dolphin");
    pages->setCurrentIndex(index);
    QString expected = "Remote.txt";
    const auto hasFile = [&] {
        if (!remote)
            return false;
        const auto files = items(remote);
        return files.size() == 1 && files.first().url().fileName() == expected;
    };
    until(hasFile, "KIO read remote file listing");
    const auto reload = reinterpret_cast<void (*)(void *)>(dlsym(RTLD_DEFAULT, "_ZN11DolphinView6reloadEv"));
    require(reload, "native view reload");
    QFile offline(QDir::homePath() + "/.offline");
    require(offline.open(QIODevice::WriteOnly), "simulate service outage");
    offline.close();
    reload(remote);
    wait(650);
    pages->setCurrentIndex(1 - index);
    wait(150);
    require(pages->currentIndex() != index && !QApplication::activeModalWidget(), "local tab usable during WebDAV outage");
    expected = "Recovered.txt";
    require(offline.remove(), "resume service");
    pages->setCurrentIndex(index);
    wait(150);
    reload(remote);
    wait(600);
    until(hasFile, "remote listing recovered");
    const auto file = items(remote).first().url();
    require(file.host() == "127.0.0.1" && file.port() == location(remote).port(), "local test endpoint only");
    auto *read = KIO::storedGet(file, KIO::Reload, KIO::HideProgressInfo);
    read->setAutoDelete(false);
    require(read->exec() && read->data() == "example", "read test document after reconnection");
    delete read;
    finish();
}

void testSessions(QMainWindow *window, QTabWidget *pages)
{
    const auto name = qEnvironmentVariable("DOLPHIN_QA_WINDOW");
    const auto phase = qEnvironmentVariable("DOLPHIN_QA_PHASE");
    require(pages->count() == 3, "three native tabs shared between windows");
    auto *page = pages->widget(0);
    if (phase == "save") {
        pages->setCurrentIndex(0);
        wait(150);
        auto *controls = part<QToolButton>(window, "DolphinAllTabs");
        auto *menu = part<QMenu>(window, "DolphinAllTabsMenu");
        controls->click();
        wait();
        auto *pin = part<QAction>(menu, "DolphinToggleTabPin");
        menu->hide();
        pin->trigger();
        wait();
        controls->click();
        wait();
        auto *group = part<QMenu>(menu, "DolphinTabGroups");
        menu->hide();
        QTimer::singleShot(60, [name] {
            auto *input = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            require(input, "name session group");
            input->setTextValue(name);
            input->accept();
        });
        group->actions().first()->trigger();
        wait(300);
    }
    require(page->property("designTabPinned").toBool(), "first tab pinned");
    require(page->property("designTabGroup").toString() == name, "group belongs to this window");
    for (int i = 1; i < 3; ++i)
        require(!pages->widget(i)->property("designTabPinned").toBool() &&
                pages->widget(i)->property("designTabGroup").toString().isEmpty(), "other pages untouched");
    const auto prefix = QDir::homePath() + "/." + phase + "-";
    QFile marker(prefix + name);
    require(marker.open(QIODevice::WriteOnly), "session marker");
    marker.close();
    until([&] { return QFile::exists(prefix + (name == "A" ? "B" : "A")); }, "both windows alive");
    QCoreApplication::exit(0);
}

// Read visual order, independent of QObject creation order or asynchronous card rebuilds.
QMap<QPair<int, int>, QString> computerCards(QWidget *page)
{
    QMap<QPair<int, int>, QString> visible;
    for (auto *card : page->findChildren<QPushButton *>("DolphinComputerCard")) {
        if (!card->isVisible())
            continue;
        const auto point = card->mapTo(page, QPoint());
        visible.insert({point.y(), point.x()}, card->accessibleName());
    }
    return visible;
}

void testDriveMotion(QMainWindow *, QWidget *, QLineEdit *, bool);

void testComputer(QMainWindow *window, QToolBar *commands)
{
    auto *page = part<QWidget>(window, "DolphinComputerView");
    auto *filter = part<QLineEdit>(window, "DolphinComputerFilter");
    auto *total = part<QLabel>(window, "DolphinComputerTotal");
    auto *grid = part<QToolButton>(window, "DolphinComputerGrid");
    auto *list = part<QToolButton>(window, "DolphinComputerList");
    auto *sort = part<QToolButton>(window, "DolphinComputerSort");
    const auto checkControls = [&] {
        require(page->isVisible() && !commands->isVisible(), "This PC replaces file commands");
        for (auto *control : QList<QWidget *>{filter, total, grid, list, sort})
            require(control->isVisible() && control->isEnabled() && control->visibleRegion().contains(control->rect().center()),
                    "This PC controls fit and are accessible");
        require(!total->text().isEmpty(), "This PC shows drive count");
    };
    checkControls();

    // Only add bookmarks to the disposable profile. No drive or remote URL is opened.
    KFilePlacesModel *places = nullptr;
    for (auto *view : window->findChildren<KFilePlacesView *>())
        if (view->inherits("PlacesPanel"))
            places = qobject_cast<KFilePlacesModel *>(view->model());
    require(places && qEnvironmentVariable("XDG_DATA_HOME") == QDir::homePath() + "/.local/share",
            "disposable Places model");
    const QStringList names{"QAStorage Alpha", "QAStorage Beta", "QAStorage Gamma"};
    for (int i : {1, 2, 0})
        places->addPlace(names.at(i), QUrl(QStringLiteral("webdav://127.0.0.1/qa-%1").arg(i)), "folder-remote");

    const auto cards = [&] { return computerCards(page); };
    until([&] {
        const auto all = cards().values();
        return all.size() >= 4 && all.contains(names.at(0)) && all.contains(names.at(1)) && all.contains(names.at(2));
    }, "This PC updates after adding places");
    filter->setFocus();
    filter->insert("qastorage beta");
    until([&] { return cards().values() == QStringList{names.at(1)} && total->text() == "1 drive"; },
          "case-insensitive drive filter updates the count");
    filter->insert(" missing");
    until([&] { return cards().isEmpty(); }, "no unrelated cards for unmatched drive filter");
    require(part<QLabel>(page, "DolphinComputerEmpty")->isVisible() && total->text() == "0 drives",
            "explicit empty result and count");
    key(filter, Qt::Key_Escape);
    until([&] { return filter->text().isEmpty() && cards().size() >= 4; }, "Escape clears just the drive filter");
    filter->insert("qastorage");
    until([&] {
        const auto cells = cards();
        return cells.size() == 3 && total->text().contains('3') && cells.firstKey().first < cells.lastKey().first;
    }, "narrow grid wraps the three matching drives");

    window->resize(1500, 850);
    wait(200);
    checkControls();
    const auto original = cards().values();
    list->click();
    until([&] {
        const auto rows = cards().keys();
        return rows.size() == 3 && rows.at(0).first < rows.at(1).first && rows.at(1).first < rows.at(2).first
            && rows.at(0).second == rows.at(1).second && rows.at(1).second == rows.at(2).second;
    }, "list displays one drive per row");
    require(sort->menu() && sort->menu()->actions().size() == 3, "three drive sort options");
    sort->menu()->actions().at(1)->trigger();
    until([&] { return cards().values() == names; }, "sort visible drives A-Z");
    sort->menu()->actions().at(2)->trigger();
    const QStringList reversed{names.at(2), names.at(1), names.at(0)};
    until([&] { return cards().values() == reversed; }, "sort visible drives Z-A");
    grid->click();
    until([&] {
        const auto cells = cards();
        return cells.values() == reversed && cells.firstKey().first == cells.lastKey().first;
    }, "wide grid keeps sort and filter");
    sort->menu()->actions().first()->trigger();
    until([&] { return cards().values() == original; }, "restore default drive order");
    filter->setFocus();
    filter->selectAll();
    key(filter, Qt::Key_Backspace);
    until([&] { return filter->text().isEmpty() && cards().size() >= 4; }, "clearing filter restores drives");
    testDriveMotion(window, page, filter, false);
    window->resize(580, 650);
    wait(200);
    checkControls();
}

void testDriveMotion(QMainWindow *window, QWidget *page, QLineEdit *filter, bool enabled)
{
    auto *tree = part<QTreeWidget>(window, "DolphinDriveTree");
    auto *root = part<QWidget>(window, "DolphinComputerHeader");
    auto *toggle = part<QToolButton>(root, "DolphinSectionToggle");
    if (toggle->isChecked())
        toggle->click();
    wait(300);
    require(tree->isVisible() && tree->topLevelItemCount(), "This PC sidebar expanded");
    const auto systemRow = tree->visualItemRect(tree->topLevelItem(0));
    auto *surface = tree->viewport();
    const auto cardForSystem = [page]() -> QPushButton * {
        for (auto *button : page->findChildren<QPushButton *>("DolphinComputerCard"))
            if (button->property("driveKind").toString() == "system")
                return button;
        return nullptr;
    };
    auto *button = cardForSystem();
    require(button && button->isVisible(), "system volume visible");
    const auto bounds = button->geometry();
    auto *hover = part<QVariantAnimation>(tree, "DolphinTreeHover");
    auto *glow = part<QVariantAnimation>(button, "DolphinVolumeHover");
    const auto move = [&](const QPoint &p) {
        QMouseEvent mouse(QEvent::MouseMove, p, surface->mapToGlobal(p), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(surface, &mouse);
    };
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(surface, &leave);
    wait(175);
    move(systemRow.center());
    // Fusion and some proxy styles return different durations for a
    // tree and a push button. Query the actual receiver of each effect.
    const auto animated = [enabled](QWidget *target) {
        return enabled && target->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, target) > 0;
    };
    require((hover->state() == QAbstractAnimation::Running) == animated(tree), "tree respects motion preference");
    require((glow->state() == QAbstractAnimation::Running) == animated(button), "linked card respects motion preference");
    wait(185);
    require(button == cardForSystem() && button->geometry() == bounds, "hover does not rebuild or move a card");
    auto color = [](QWidget *w, QPoint p) {
        const auto pix = w->grab();
        return pix.toImage().pixelColor((QPointF(p) * pix.devicePixelRatio()).toPoint());
    };
    const auto sample = QPoint(button->width() / 2, 4);
    const auto lit = color(button, sample);
    QApplication::sendEvent(surface, &leave);
    wait(190);
    require(color(button, sample) != lit, "hovering the tree alone highlights the matching card");
    const auto rowSample = QPoint(systemRow.width() / 2, systemRow.y() + 4);
    const auto unlit = color(surface, rowSample);
    const auto pt = button->rect().center();
    QEnterEvent enter(pt, button->mapTo(button->window(), pt), button->mapToGlobal(pt));
    QApplication::sendEvent(button, &enter);
    wait(185);
    require(color(surface, rowSample) != unlit, "hovering the card highlights the matching row");
    QApplication::sendEvent(button, &leave);
    auto *heading = part<QPushButton>(page, "DolphinVolumeHeading");
    auto *headingHover = part<QVariantAnimation>(heading, "DolphinHeadingHover");
    QApplication::sendEvent(heading, &leave);
    wait(180);
    const auto headingSample = QPoint(heading->width() / 2, 4);
    const auto background = color(heading, headingSample);
    const auto hp = heading->rect().center();
    QEnterEvent overHeading(hp, heading->mapTo(window, hp), heading->mapToGlobal(hp));
    QApplication::sendEvent(heading, &overHeading);
    require((headingHover->state() == QAbstractAnimation::Running) == animated(heading), "heading respects motion preference");
    wait(180);
    require(color(heading, headingSample) != background, "heading highlights on entry");
    QApplication::sendEvent(heading, &leave);
    wait(180);
    require(color(heading, headingSample) == background, "heading clears after pointer leaves");
    QApplication::sendEvent(heading, &overHeading);
    wait(180);
    QEnterEvent jump(pt, button->mapTo(window, pt), button->mapToGlobal(pt));
    QApplication::sendEvent(button, &jump);
    wait(180);
    require(color(heading, headingSample) == background, "entering a card clears a heading even without a leave");
    QApplication::sendEvent(button, &leave);
    heading->click();
    wait(250);
    require(heading->isChecked() && !button->isVisible(), "collapse internal volumes");
    filter->setText("System drive");
    wait(250);
    require(!heading->isChecked() && button->isVisible(), "filter reveals a folded match");
    filter->clear();
    wait(250);
    require(heading->isChecked() && !button->isVisible(), "filter restores folded state");
    heading->click();
    wait(40);
    heading->click();
    wait(40);
    heading->click();
    wait(300);
    require(button->isVisible() && button->visibleRegion().contains(button->rect().center()),
            "reversing a disclosure leaves no clipped grid");
    toggle->click();
    wait(250);
    require(!tree->isVisible(), "root closed");
    toggle->click();
    wait(300);
    require(tree->isVisible() && tree->height() >= systemRow.height(), "root restored");
    auto *system = tree->topLevelItem(0);
    require(system && system->text(0) == "System drive", "test expansion only targets temporary home");
    tree->setCurrentItem(system);
    key(tree, Qt::Key_Right);
    until([&] {
        return tree->topLevelItem(0) == system && system->isExpanded() && system->childCount() > 2;
    }, "expanding a drive loads local folders");
    wait(260);
    const auto childRow = tree->visualItemRect(system->child(0));
    const auto childSample = QPoint(childRow.width() / 2, childRow.y() + 4);
    const auto childIdle = color(surface, childSample);
    move(childRow.center());
    wait(180);
    require(color(surface, childSample) != childIdle, "nested folder hover without a click");
    QApplication::sendEvent(surface, &leave);
    key(tree, Qt::Key_Left);
    wait(320);
    require(!system->isExpanded(), "cached subtree collapses from keyboard");
    key(tree, Qt::Key_Right);
    wait(320);
    require(system->isExpanded() && tree->visualItemRect(system->child(0)) == childRow,
            "cached subtree reopens at the same position");
    key(tree, Qt::Key_Left);
    wait(320);
    for (auto *group : page->findChildren<QPushButton *>("DolphinVolumeHeading")) {
        if (!group->isVisible() || group->accessibleName() != "Unmounted volumes")
            continue;
        require(group->isChecked(), "unmounted volumes start closed");
        group->click();
        wait(240);
        require(!page->findChild<QTimer *>("DolphinDriveMount"), "expansion never requests a mount");
        group->click();
        wait(240);
    }
}

QDialog *openDesignSettings(QMainWindow *window)
{
    // A previous dialog can still be awaiting deferred deletion in a nested event loop.
    part<QAction>(window, "DolphinDesignPreferences")->trigger();
    auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
    require(dialog && dialog->isVisible() && dialog->parentWidget() == window &&
            dialog->objectName() == "DolphinDesignSettings", "active design settings dialog");
    return dialog;
}

// Verify rendered grid cells, not just the saved preset or the native zoom
// index. The default 60 px layout shares its index with explicit 48 px.
void testIconSizes(QMainWindow *window)
{
    auto *menu=part<QMenu>(window,"DolphinAppearanceMenu");
    menu->aboutToShow();
    part<QToolButton>(menu,"DolphinGridMode")->click();
    const auto sizeOf=reinterpret_cast<int (*)(const void *)>(
        dlsym(RTLD_DEFAULT,"_ZNK15KItemListWidget8iconSizeEv"));
    require(sizeOf,"native cell icon size");
    const auto rendered=[&] {
        for (auto *canvas:window->findChildren<QGraphicsView *>()) {
            if (!canvas->isVisible() || !canvas->scene()) continue;
            for (auto *item:canvas->scene()->items()) {
                auto *cell=item->toGraphicsObject();
                if (cell && cell->isVisible() && cell->inherits("KFileItemListWidget"))
                    return sizeOf(cell);
            }
        }
        return -1;
    };
    const int automatic = qEnvironmentVariableIsSet("DOLPHIN_QA_NATIVE_ITEMS") ? 48 : 60;
    until([&]{return rendered()==automatic;},"native automatic grid layout");
    for (int step:{2,0,1,7,5,4,6,3,2,0}) {
        auto *dialog=openDesignSettings(window);
        part<QSlider>(dialog,"DesignGridIconSize")->setValue(step);
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        const int expected=step?16*step+16:automatic;
        until([&]{return rendered()==expected;},"saved icon size applied to visible cells");
    }
    finish();
}

void checkToolbarMenu(QMainWindow *window)
{
    std::unique_ptr<QMenu> menu(window->createPopupMenu());
    require(menu != nullptr, "native toolbar menu available");
    const auto actions = menu->actions();
    auto *main = part<QToolBar>(window, "mainToolBar")->toggleViewAction();
    require(actions.contains(main) && main->isVisible() && main->isEnabled() && !main->text().isEmpty(),
            "native main toolbar remains configurable");
    for (const auto *name : {"DolphinTabBand", "DolphinCommands"}) {
        auto *toggle = part<QToolBar>(window, name)->toggleViewAction();
        require(!actions.contains(toggle) || !toggle->isVisible(), "internal row absent from visible toolbar menu");
    }
    for (auto *action : actions)
        if (action->isVisible() && action->isCheckable())
            require(!action->text().trimmed().isEmpty(), "visible panel and toolbar toggles are labelled");
}

void testOnyx(QMainWindow *window, QTabWidget *pages, QToolBar *commands)
{
    // Locate the actual Documents tab. Pinning and restoring tabs may change its index.
    auto *computer = pages->currentWidget();
    QWidget *documents = nullptr;
    const auto location = reinterpret_cast<QUrl (*)(const void *)>(dlsym(RTLD_DEFAULT, "_ZNK11DolphinView3urlEv"));
    const auto target = QUrl::fromLocalFile(QDir::homePath() + "/Documents");
    for (int i = 0; location && i < pages->count(); ++i)
        for (auto *view : pages->widget(i)->findChildren<QWidget *>())
            if (view->inherits("DolphinView") && location(view).matches(target, QUrl::StripTrailingSlash))
                documents = pages->widget(i);
    require(documents && documents != computer, "Documents tab available for theme test");

    auto *tabs = part<QToolBar>(window, "DolphinTabBand");
    auto *navigation = part<QToolBar>(window, "mainToolBar");
    auto *page = part<QWidget>(window, "DolphinComputerView");
    auto *filter = part<QLineEdit>(window, "DolphinComputerFilter");
    auto *search = part<QLineEdit>(window, "DolphinSearchInput");
    auto *sort = part<QToolButton>(commands, "DolphinSort");
    auto *driveSort = part<QToolButton>(window, "DolphinComputerSort");
    auto *appearance = part<QToolButton>(commands, "DolphinAppearance");
    auto *create = part<QToolButton>(commands, "DolphinNew");
    auto *themes = part<QMenu>(window, "DolphinThemeMenu");
    const auto selectTheme = [themes](const char *id) {
        QAction *choice = nullptr;
        for (auto *action : themes->actions())
            if (action->data().toString() == QLatin1String(id))
                choice = action;
        require(choice && choice->isEnabled(), id);
        choice->trigger();
        until([&] {
            themes->aboutToShow(); // re-read the manager's actual choice
            return choice->isChecked();
        }, "live theme selection applied");
    };
    const auto graphite = [&] {
        return page->isVisible() && !commands->isVisible() && tabs->isAncestorOf(filter) &&
            filter->isVisible() && !search->isVisible() && driveSort->isVisible();
    };
    // Compact density was exercised earlier. Restore automatic density so the
    // test would catch the different tab and navigation heights used by Graphite.
    window->resize(1120, 800);
    auto *prefs = openDesignSettings(window);
    part<QComboBox>(prefs, "DesignDensity")->setCurrentIndex(0);
    auto *speed = part<QComboBox>(prefs, "DesignMotionSpeed");
    require(speed->currentIndex() == 0, "remember speed while disabled");
    part<QCheckBox>(prefs, "Design_animations")->setChecked(true);
    require(speed->isEnabled(), "re-enable animations");
    speed->setCurrentIndex(1);
    prefs->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    wait(200);
    require(graphite(), "Graphite starts with two header rows on This PC");
    // Simulate a saved toolbar layout applied after the frameless window has
    // been shown. A native navigation row above the window buttons is invalid.
    const auto checkRestoredRows = [&] {
        const auto good = window->saveState();
        window->insertToolBar(tabs, navigation);
        window->insertToolBarBreak(tabs);
        const auto reversed = window->saveState();
        require(window->restoreState(good) && window->restoreState(reversed), "restore reversed header state");
        window->layout()->activate();
        require(navigation->y() < tabs->y(), "regression fixture places navigation above the tabs");
        until([&] {
            return tabs->isVisible() && navigation->isVisible() &&
                tabs->geometry().bottom() < navigation->y() &&
                (!commands->isVisible() || navigation->geometry().bottom() < commands->y());
        }, "window controls stay above navigation after session restore");
        for (auto *id : {"DolphinWindowMinimize", "DolphinWindowMaximize", "DolphinWindowClose"}) {
            auto *control = part<QToolButton>(window, id);
            require(control->isVisible() && tabs->geometry().contains(QRect(control->mapTo(window, QPoint()), control->size())),
                    "window button remains in the first header row");
        }
    };
    checkRestoredRows();
    const auto edges = window->findChildren<QWidget *>(QStringLiteral("DolphinResizeEdge"));
    const auto chrome = [&](bool rounded) {
        return edges.size() == 8 && std::all_of(edges.begin(), edges.end(),
            [rounded](QWidget *edge) { return edge->isVisible() == rounded; });
    };
    require(window->testAttribute(Qt::WA_TranslucentBackground) && chrome(true),
            "normal window prepares transparent corners and keeps resize handles");
    auto *maximize = part<QToolButton>(window, "DolphinWindowMaximize");
    maximize->click();
    until([&] { return window->isMaximized() && chrome(false); }, "square maximized window");
    maximize->click();
    until([&] { return !window->isMaximized() && chrome(true); }, "restore rounded corners");
    window->showFullScreen();
    until([&] { return window->isFullScreen() && chrome(false); }, "square fullscreen window");
    window->showNormal();
    window->resize(1120, 800);
    until([&] { return !window->isFullScreen() && chrome(true); }, "resize handles after fullscreen");
    selectTheme("DolphinExplorer11");
    until([&] { return commands->isVisible() && navigation->isAncestorOf(filter) && filter->isVisible(); },
          "Onyx moves the drive filter into navigation without changing tabs");

    const auto rect = [window](QWidget *widget) { return QRect(widget->mapTo(window, QPoint()), widget->size()); };
    const auto header = [&](QLineEdit *field) {
        wait(150); // allow QMainWindow to lay out all three toolbars after the switch
        require(tabs->isVisible() && navigation->isVisible() && commands->isVisible() &&
                rect(tabs).bottom() < rect(navigation).top() && rect(navigation).bottom() < rect(commands).top(),
                "Onyx has three separate header rows");
        require(field->isVisible() && field->isEnabled() && rect(navigation).contains(rect(field)),
                "search field stays in the navigation row");
        for (auto *button : {sort, appearance})
            require(button->isVisible() && button->isEnabled() && button->menu() &&
                    rect(commands).contains(rect(button)), "Sort and View available in the command row");
        return QList<QRect>{rect(tabs), rect(navigation), rect(commands), rect(field), rect(sort), rect(appearance)};
    };
    testDriveMotion(window, page, filter, true);
    checkRestoredRows();
    const auto driveHeader = header(filter);
    tabs->hide();
    commands->hide();
    const auto hiddenRows = window->saveState();
    tabs->show();
    commands->show();
    require(window->restoreState(hiddenRows), "load session with previously unchecked internal rows");
    until([&] { return tabs->isVisible() && commands->isVisible(); }, "recover both internal rows");
    require(header(filter) == driveHeader, "restored header retains normal geometry");
    checkToolbarMenu(window);
    const auto canSplit = [window] {
        for (auto *action : window->actions())
            if (action->objectName() == QLatin1String("split_view_menu"))
                return action->isEnabled();
        return false;
    };
    require(!canSplit(), "no split shortcut on the whole-window dashboard");
    const auto createRect = rect(create);
    require(driveHeader.at(2).contains(createRect), "New stays in the drive toolbar");
    require(pages->currentWidget() == computer && page->isVisible() && !search->isVisible() && !driveSort->isVisible(),
            "only one active search and sort control on This PC");
    auto edits = commands->findChildren<QToolButton *>("DolphinClipboard");
    QStringList editNames;
    for (auto *button : edits)
        if (button->defaultAction())
            editNames.append(button->defaultAction()->objectName());
    for (auto *name : {"edit_cut", "edit_copy", "edit_paste"})
        require(editNames.contains(QLatin1String(name)), name);
    edits.append(create);
    for (auto *button : edits) {
        require((!button->isVisible() || !button->isEnabled()) && button->defaultAction() &&
                !button->defaultAction()->isEnabled(), "This PC blocks file operations and their shortcuts");
    }

    filter->setFocus();
    filter->insert("qastorage");
    until([&] { return computerCards(page).size() == 3; }, "Onyx filters the saved test drives");
    require(sort->menu()->actions().size() == 3, "Sort targets drives");
    sort->menu()->actions().at(2)->trigger();
    const QStringList reversed{"QAStorage Gamma", "QAStorage Beta", "QAStorage Alpha"};
    until([&] { return computerCards(page).values() == reversed; }, "Onyx sorts filtered drives");
    appearance->menu()->aboutToShow();
    part<QToolButton>(appearance->menu(), "DolphinListMode")->click();
    until([&] {
        const auto rows = computerCards(page);
        const auto positions = rows.keys();
        return rows.values() == reversed && positions.at(0).second == positions.at(1).second &&
            positions.at(1).second == positions.at(2).second && positions.at(0).first < positions.at(1).first &&
            positions.at(1).first < positions.at(2).first;
    }, "View switches filtered drives to a list");
    appearance->menu()->aboutToShow();
    part<QToolButton>(appearance->menu(), "DolphinGridMode")->click();
    until([&] {
        const auto cells = computerCards(page);
        return cells.values() == reversed && cells.firstKey().first == cells.keys().at(1).first;
    }, "View restores the grid with the same drive sort");
    sort->menu()->actions().first()->trigger();

    pages->setCurrentWidget(documents);
    until([&] { return !page->isVisible() && search->isVisible() && !filter->isVisible(); }, "Onyx Documents");
    const auto folderHeader = header(search);
    const char *checks[] = {"stable tab row", "stable navigation row", "stable command row",
                            "stable search position", "stable Sort position", "stable View position"};
    for (int i = 0; i < driveHeader.size(); ++i) {
        const auto a = driveHeader.at(i);
        const auto b = folderHeader.at(i);
        const auto delta = a.center() - b.center();
        const bool aligned = qAbs(delta.x()) <= 2 && qAbs(delta.y()) <= 2 && a.size() == b.size();
        if (!aligned)
            std::fprintf(stderr, "This PC (%d,%d %dx%d), Documents (%d,%d %dx%d)\n",
                         a.x(), a.y(), a.width(), a.height(), b.x(), b.y(), b.width(), b.height());
        require(aligned, checks[i]);
    }
    require(sort->menu() != driveSort->menu() && create->isVisible() && create->isEnabled(),
            "Documents restores file sorting and creation");
    for (auto *action : window->actions())
        if (action->objectName() == QLatin1String("split_view_menu"))
            require(canSplit(), "restore split shortcut in Documents");
    require(rect(create) == createRect, "New keeps the same geometry when enabled");
    search->setFocus();
    search->insert("unfinished query");
    window->resize(580, 650);
    wait(250);
    require(search->isVisible() && search->text() == "unfinished query", "keep the draft through resize");
    key(search, Qt::Key_Escape);
    until([&] { return !search->isVisible() && search->text().isEmpty(); }, "dismiss compact search");
    window->resize(400, 650);
    wait(200);
    for (auto *item : {create, sort, appearance})
        require(item->isVisible() && item->toolButtonStyle() == Qt::ToolButtonIconOnly &&
                item->size() == create->size(), "all Onyx menu icons use one compact button size");
    window->resize(1120, 800);
    wait(250);
    pages->setCurrentWidget(computer);
    until([&] { return page->isVisible() && filter->isVisible() && filter->text().isEmpty() && commands->isVisible(); },
          "return to This PC with a fresh drive filter");
    selectTheme("DolphinGraphiteV3");
    until(graphite, "Graphite restores the tab-row filter and hides file commands without reopening This PC");
    // The opt-in shared layout must be independently reversible without
    // changing the selected palette or the current tab.
    const auto setShared = [window](bool on) {
        auto *dialog = openDesignSettings(window);
        part<QCheckBox>(dialog, "Design_unifiedHeader")->setChecked(on);
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        wait(180);
    };
    setShared(true);
    until([&] { return page->isVisible() && commands->isVisible() && filter->isVisible(); }, "shared Graphite header");
    const auto sharedHeader = header(filter);
    pages->setCurrentWidget(documents);
    until([&] { return search->isVisible() && !filter->isVisible(); }, "shared Graphite folder");
    require(sharedHeader == header(search), "matching geometry with shared Graphite header");
    pages->setCurrentWidget(computer);
    until([&] { return page->isVisible() && filter->isVisible(); }, "shared Graphite This PC");
    for (auto *scheme : {"DolphinPorcelaine", "DolphinArdoise", "DolphinGraphiteV3"}) {
        selectTheme(scheme);
        checkRestoredRows();
        require(header(filter) == sharedHeader, "same controls after switching color scheme");
    }
    setShared(false);
    until(graphite, "return to original Graphite header");
    window->resize(580, 650);
    wait();
}

// Send both halves of a pointer gesture. Calling button->click() skips Qt's
// hit testing, mouse tracking and pressed-state paint path.
void gesture(QWidget *target, QPoint point, bool click)
{
    const auto global = target->mapToGlobal(point);
    QEnterEvent enter(point, target->mapTo(target->window(), point), global);
    QApplication::sendEvent(target, &enter);
    QMouseEvent move(QEvent::MouseMove, point, global, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(target, &move);
    if (click) {
        QMouseEvent press(QEvent::MouseButtonPress, point, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(target, &press);
        wait(30);
        QMouseEvent release(QEvent::MouseButtonRelease, point, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(target, &release);
    }
}

void middleGesture(QWidget *target, QPoint point)
{
    require(target && target->isVisible() && target->rect().contains(point), "middle click on visible target");
    const auto mouse = [&](QEvent::Type type, QPoint p) {
        QMouseEvent event(type, p, target->mapToGlobal(p), Qt::MiddleButton,
                          type == QEvent::MouseButtonPress ? Qt::MiddleButton : Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(target, &event);
    };
    mouse(QEvent::MouseButtonPress, point);
    mouse(QEvent::MouseButtonRelease, QPoint(-3, -3));
    mouse(QEvent::MouseButtonPress, point);
    mouse(QEvent::MouseButtonRelease, point);
}

void middleTab(QTabWidget *pages, QWidget *target, QPoint point, const QUrl &expected)
{
    auto *active = pages->currentWidget();
    QList<QWidget *> before;
    for (int i = 0; i < pages->count(); ++i)
        before.append(pages->widget(i));
    middleGesture(target, point);
    until([&] { return pages->count() == before.size() + 1; }, "middle release opens one new tab");
    int added = -1;
    for (int i = 0; i < pages->count(); ++i)
        if (!before.contains(pages->widget(i)))
            added = i;
    const auto location = reinterpret_cast<QUrl (*)(const void *)>(dlsym(RTLD_DEFAULT, "_ZNK11DolphinView3urlEv"));
    require(location && added >= 0, "new Dolphin tab");
    until([&] {
        for (auto *view : pages->widget(added)->findChildren<QWidget *>())
            if (view->inherits("DolphinView") && location(view).matches(expected, QUrl::StripTrailingSlash))
                return true;
        return false;
    }, "new tab opens the requested location");
    require(pages->count() == before.size() + 1 && pages->currentWidget() == active,
            "cancelled click ignored and middle click preserves foreground tab");
    Q_EMIT pages->tabCloseRequested(added);
    until([&] { return pages->count() == before.size() && pages->currentWidget() == active; }, "close new tab");
    wait(170);
}

#include "sidebar-wheel.h"

void testSidebarDivider(QMainWindow *window, QTabWidget *pages)
{
    auto *nav = part<QWidget>(window, "DolphinNavigation");
    auto *dock = qobject_cast<QDockWidget *>(nav->parentWidget());
    auto *rail = part<QToolButton>(nav, "DolphinComputerRail");
    auto *list = part<QWidget>(nav, "DolphinSectionScroll");
    require(dock && list->isVisible() && !rail->isVisible(), "initial sidebar");
    require(!nav->findChild<QWidget *>("DolphinSidebarToggle") && !nav->findChild<QWidget *>("DolphinSidebarFooter"),
            "no collapse button or empty footer");
    require(list->height() == nav->height(), "section list takes the full height");
    const auto mouse = [&](QEvent::Type type, QPoint point) {
        QMouseEvent event(type, point, window->mapToGlobal(point),
                          type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(window, &event);
    };
    const auto resize = [&](int width) {
        const auto bounds = dock->geometry();
        const int half = window->style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent) / 2;
        const QPoint start(bounds.right() + 1 + half, bounds.center().y());
        const QPoint end = start + QPoint(width - dock->width(), 0);
        mouse(QEvent::MouseButtonPress, start);
        mouse(QEvent::MouseMove, (start + end) / 2);
        wait(45);
        mouse(QEvent::MouseMove, end);
        wait(70);
        mouse(QEvent::MouseButtonRelease, end);
        wait(265);
    };
    const auto width = dock->width();
    // Send to the widget under the pointer. A rapid gesture may have no
    // intermediate move, or the last move may still be near the press.
    const auto flick = [&](int delta, int offset, int settle = 245) {
        const auto bounds = dock->geometry();
        const int half = window->style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent, nullptr, window) / 2;
        const QPoint start(bounds.right() + 1 + half + offset, bounds.center().y());
        auto *receiver = window->childAt(start);
        if (!receiver)
            receiver = window;
        const auto send = [&](QEvent::Type type, int dx) {
            const auto pt = start + QPoint(dx, 0);
            QMouseEvent event(type, receiver->mapFrom(window, pt), window->mapToGlobal(pt),
                              type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                              type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(receiver, &event);
        };
        send(QEvent::MouseButtonPress, 0);
        if (offset > 0)
            send(QEvent::MouseMove, delta / 4);
        send(QEvent::MouseButtonRelease, delta);
        wait(settle);
    };
    flick(0, 0);
    require(list->isVisible() && dock->width() == width, "simple divider click leaves width alone");
    // A re-layout can send a hover and change the widget under the pointer
    // after only a few pixels. Route subsequent moves through the window.
    auto *handle = window->windowHandle();
    auto *divider = part<QWidget>(window, "DolphinSidebarDivider");
    const auto origin = divider->geometry().center();
    const auto held = [&](int dx) {
        const auto pt = origin + QPoint(dx, 0);
        QMouseEvent move(QEvent::MouseMove, pt, window->mapToGlobal(pt), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(handle, &move);
    };
    mouse(QEvent::MouseButtonPress, origin);
    mouse(QEvent::MouseMove, origin - QPoint(5, 0));
    wait(40);
    QMouseEvent hover(QEvent::MouseMove, origin, window->mapToGlobal(origin), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(divider, &hover);
    QEvent ungrab(QEvent::UngrabMouse);
    QApplication::sendEvent(divider, &ungrab);
    held(90 - width);
    wait(250);
    require(rail->isVisible() && dock->width() <= 56, "continued drag collapses before release after a transient hover");
    held(125 - width);
    wait(55);
    require(rail->isVisible() && dock->width() <= 56, "steady rail while still dragging left of threshold");
    held(30);
    wait(240);
    require(list->isVisible() && qAbs(dock->width() - width - 30) <= 3, "reverse direction without pressing again");
    mouse(QEvent::MouseButtonRelease, origin + QPoint(30, 0));
    resize(width);
    flick(60 - width, -2);
    require(rail->isVisible() && dock->width() <= 56, "rapid collapse from sidebar side");
    const auto computer = QUrl::fromLocalFile(QDir::homePath() + "/.local/share/dolphin/locations/Ce PC");
    middleTab(pages, rail, rail->rect().center(), computer);
    flick(35, 2);
    require(list->isVisible() && dock->width() >= 190, "short pull restores labels");
    flick(158 - dock->width(), 2);
    require(rail->isVisible() && dock->width() <= 56, "release below readable width collapses");
    flick(width - dock->width(), 0);
    auto *title = part<QToolButton>(nav, "DolphinComputerPlace");
    middleTab(pages, title, title->rect().center(), computer);
    resize(82);
    require(rail->isVisible() && !list->isVisible() && dock->width() <= 56, "drag divider to icon rail");
    require(rail->parentWidget()->height() == nav->height(), "rail takes the full height");
    resize(width + 30);
    require(list->isVisible() && !rail->isVisible() && qAbs(dock->width() - width - 30) <= 3,
            "drag divider back to labels at chosen width");
    resize(width);
    require(list->isVisible() && qAbs(dock->width() - width) <= 3, "restore sidebar width");
}

void testSectionMotion(QMainWindow *window, bool animated, bool extended)
{
    auto *lift = part<QWidget>(window, "DolphinSectionLift");
    auto *shift = part<QVariantAnimation>(window, "DolphinSectionShift");
    auto *viewport = lift->parentWidget();
    require(!window->findChild<QWidget *>("DolphinSectionGrip"), "no separate drag handle");
    auto *computer = part<QToolButton>(window, "DolphinComputerPlace");
    QAbstractButton *title = computer;
    auto *frame = title->parentWidget()->parentWidget();
    auto *layout = frame->parentWidget()->layout();
    require(title->isVisible() && layout && layout->isEnabled(), "movable section");
    require(!window->findChild<QWidget *>("DolphinPlaceMarker"), "no extra sidebar marker");
    const auto origin = frame->y();
    const auto dest = viewport->mapToGlobal(QPoint(viewport->width() / 2, viewport->height() - 44));
    const auto mouse = [&](QEvent::Type type, QPoint global) {
        QMouseEvent event(type, title->mapFromGlobal(global), global,
                          type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(title, &event);
    };
    const auto start = [&] {
        mouse(QEvent::MouseButtonPress, title->mapToGlobal(title->rect().center()));
        mouse(QEvent::MouseMove, dest);
        require(lift->isVisible() && !layout->isEnabled(), "drag lifts a title card");
        require((shift->state() == QAbstractAnimation::Running) == animated, "section motion policy");
    };
    const auto settled = [&] {
        until([&] { return layout->isEnabled() && !lift->isVisible() && frame->mask().isEmpty(); },
              "section geometry restored");
    };
    QPushButton *places = nullptr;
    for (auto *caption : window->findChildren<QPushButton *>("DolphinSectionTitle")) {
        if (!caption->isVisible())
            continue;
        QStyleOptionButton opt;
        opt.initFrom(caption);
        const auto text = caption->style()->subElementRect(QStyle::SE_PushButtonContents, &opt, caption);
        require(text.left() >= 10 && caption->width() - text.right() - 1 >= 10, "padded sidebar title");
        const auto id = caption->property("dolphinSection").toString();
        require(!id.isEmpty(), "whole section title is draggable");
        if (id == "emplacements")
            places = caption;
    }
    require(places, "Places section visible");
    title = places;
    auto *toggle = part<QToolButton>(title->parentWidget(), "DolphinSectionToggle");
    require(!toggle->property("dolphinSection").isValid(), "chevron reserved for folding");
    const bool collapsed = toggle->isChecked();
    const auto click = [&] {
        const auto point = title->mapToGlobal(title->rect().center());
        mouse(QEvent::MouseButtonPress, point);
        mouse(QEvent::MouseMove, point + QPoint(1, 0));
        require(!lift->isVisible() && title->isDown(), "small pointer movement leaves click armed");
        mouse(QEvent::MouseButtonRelease, point);
        wait(60);
    };
    const int headingY = title->mapToGlobal(QPoint()).y();
    click();
    require(toggle->isChecked() != collapsed, "click on Places folds the group once");
    require(qAbs(title->mapToGlobal(QPoint()).y() - headingY) <= 3, "fold keeps title under pointer");
    click();
    require(toggle->isChecked() == collapsed, "click restores the group");
    start();
    mouse(QEvent::MouseMove, viewport->mapToGlobal(QPoint(45, 54)));
    key(title, Qt::Key_Escape);
    settled();
    require(toggle->isChecked() == collapsed && !title->isDown(), "drag never folds Places");
    if (extended) {
        const auto initial = title->mapToGlobal(title->rect().center());
        mouse(QEvent::MouseButtonPress, initial);
        until([&] { return lift->isVisible(); }, "hold on title lifts the same card");
        mouse(QEvent::MouseButtonRelease, initial);
        settled();
        require(!title->isDown() && toggle->isChecked() == collapsed && frame->y() == origin,
                "release without moving cancels the hold without a click");
        mouse(QEvent::MouseButtonPress, initial);
        until([&] { return lift->isVisible(); }, "hold to reorder Places");
        const auto top = viewport->mapToGlobal(QPoint(50, 15));
        mouse(QEvent::MouseMove, top);
        mouse(QEvent::MouseButtonRelease, top);
        settled();
        require(frame->y() > origin && toggle->isChecked() == collapsed, "Places moves without folding");
        key(title, Qt::Key_Down, Qt::ShiftModifier);
        settled();
        key(title, Qt::Key_Down, Qt::ShiftModifier);
        settled();
        require(frame->y() == origin, "restore Places and This PC");
    }
    title = computer;
    start();
    wait(45);
    key(title, Qt::Key_Escape);
    settled();
    require(frame->y() == origin, "escape preserves section order");
    if (!extended)
        return;
    start();
    mouse(QEvent::MouseButtonRelease, dest + QPoint(viewport->width(), 0));
    settled();
    require(frame->y() == origin, "outside drop preserves order");
    start();
    wait(200);
    mouse(QEvent::MouseButtonRelease, dest);
    settled();
    require(frame->y() > origin, "drop reorders sections");
    require(!computer->isChecked() && !computer->isDown(), "dragging This PC does not open it");
    const int bottom = frame->y();
    key(title, Qt::Key_Up, Qt::ShiftModifier);
    settled();
    require(frame->y() < bottom, "keyboard reorders sections");
    for (int i = 0; i < 12 && frame->y() > origin; ++i) {
        key(title, Qt::Key_Up, Qt::ShiftModifier);
        settled();
    }
    require(frame->y() == origin, "keyboard restores original order");
}

void testConnectButton(QMainWindow *window)
{
    auto *toolbar = part<QToolBar>(window, "mainToolBar");
    QWidget *pane = nullptr;
    for (auto *widget : toolbar->findChildren<QWidget *>()) {
        if (widget->inherits("KUrlNavigator") && widget->isVisible()) {
            pane = widget->parentWidget();
            break;
        }
    }
    require(pane && pane->property("dolphinNavigatorPane").toBool(), "address bar pane");
    auto *button = pane->findChild<QPushButton *>("KdeConnectButton", Qt::FindDirectChildrenOnly);
    // Dolphin can add the command later, when the first phone is connected.
    // Only trigger a test double. Never launch a real device action.
    const bool simulated = !button;
    if (simulated) {
        button = new QPushButton(pane);
        button->setObjectName("KdeConnectButton");
        button->show();
    }
    until([&] { return button->property("dolphinConnectCommand").toBool(); }, "detect KDE Connect");
    button->show();
    require(button->isHidden(), "native KDE Connect stays out of the address bar");
    auto *proxy = part<QAction>(window, "DolphinConnectCommand");
    auto *menu = qobject_cast<QMenu *>(proxy->parent());
    require(menu, "tools menu owns KDE Connect command");
    menu->aboutToShow();
    require(proxy->isVisible(), "KDE Connect remains accessible from Tools");
    if (simulated) {
        int clicks = 0;
        QObject::connect(button, &QPushButton::clicked, button, [&] { ++clicks; });
        proxy->trigger();
        require(clicks == 1, "Tools forwards exactly once to the active command");
        delete button;
        menu->aboutToShow();
        require(!proxy->isVisible(), "no dangling command after disconnect");
    }
}

#include "file-drag.h"

void testDetailsSelection(QMainWindow *window, QTabWidget *pages)
{
    QWidget *folder = nullptr;
    for (auto *view : pages->currentWidget()->findChildren<QWidget *>())
        if (view->inherits("DolphinView") && view->isVisible())
            folder = view;
    const auto setMode = reinterpret_cast<void (*)(void *, int)>(dlsym(RTLD_DEFAULT, "_ZN11DolphinView11setViewModeENS_4ModeE"));
    const auto mode = reinterpret_cast<int (*)(const void *)>(dlsym(RTLD_DEFAULT, "_ZNK11DolphinView8viewModeEv"));
    const auto clear = reinterpret_cast<void (*)(void *)>(dlsym(RTLD_DEFAULT, "_ZN11DolphinView14clearSelectionEv"));
    const auto count = reinterpret_cast<int (*)(const void *)>(dlsym(RTLD_DEFAULT, "_ZNK11DolphinView18selectedItemsCountEv"));
    const auto band = reinterpret_cast<const void *(*)(const void *)>(dlsym(RTLD_DEFAULT, "_ZNK13KItemListView10rubberBandEv"));
    const auto active = reinterpret_cast<bool (*)(const void *)>(dlsym(RTLD_DEFAULT, "_ZNK19KItemListRubberBand8isActiveEv"));
    const auto textRect = reinterpret_cast<QRectF (*)(const void *)>(dlsym(RTLD_DEFAULT, "_ZNK23KStandardItemListWidget8textRectEv"));
    require(folder && mode && setMode && clear && count && band && active && textRect, "Details test API");
    require(!(QApplication::keyboardModifiers() & (Qt::ShiftModifier | Qt::ControlModifier)), "unmodified drag");
    const auto previous = mode(folder);
    setMode(folder, 1);
    wait(250);
    QGraphicsView *files = nullptr;
    for (auto *view : folder->findChildren<QGraphicsView *>())
        if (view->isVisible() && view->scene())
            files = view;
    require(files && mode(folder) == 1, "Details view");
    const auto sizeLabels = [&] {
        QMap<int, QString> values;
        for (auto *item : files->scene()->items()) {
            auto *cell = dynamic_cast<QGraphicsWidget *>(item);
            if (cell && cell->isVisible() && cell->inherits("KFileItemListWidget"))
                values.insert(files->mapFromScene(cell->sceneBoundingRect().center()).y(),
                              cell->property("dolphinSizeLabel").toString().simplified());
        }
        return values.values();
    };
    const auto changeUnits = [&](int from, int to) {
        auto *prefs = openDesignSettings(window);
        part<QListWidget>(prefs, "DesignPages")->setCurrentRow(0);
        auto *combo = part<QComboBox>(prefs, "DesignFileSize");
        require(combo->isVisible() && combo->currentIndex() == from, "reopen current file size preference");
        combo->setCurrentIndex(to);
        prefs->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    };
    if (qEnvironmentVariableIsSet("DOLPHIN_QA_NATIVE_ITEMS")) {
        auto *prefs = openDesignSettings(window);
        part<QListWidget>(prefs, "DesignPages")->setCurrentRow(0);
        auto *combo = part<QComboBox>(prefs, "DesignFileSize");
        require(combo->isVisible() && !combo->isEnabled() && !combo->toolTip().isEmpty(),
                "native rendering explains unavailable size format");
        prefs->reject();
        until([&] { return sizeLabels().size() == 5; }, "native rows present");
        for (const auto &size : sizeLabels())
            require(size.isEmpty(), "locally bound role text is left to Dolphin");
        // The rejected modal can still own keyboard focus. Exercise
        // Dolphin's selection API directly. testMotion covers Ctrl+A.
        const auto selectAll = reinterpret_cast<void (*)(void *)>(
            dlsym(RTLD_DEFAULT, "_ZN11DolphinView9selectAllEv"));
        require(selectAll, "native select all API");
        selectAll(folder);
        until([&] { return count(folder) == 5; }, "native details selection");
        clear(folder);
        require(count(folder) == 0, "native details clear selection");
        setMode(folder, previous);
        wait(180);
        return;
    }
    const QStringList automatic{"0 B", "1.03 KB", "1.5 MB"};
    until([&] { return sizeLabels().mid(2) == automatic; }, "automatic byte, KB and MB labels");
    changeUnits(0, 1);
    until([&] { return sizeLabels().mid(2) == QStringList{"0 KB", "2 KB", QLocale().toString(1465) + " KB"}; },
          "round up nonempty files to whole KB without reopening the folder");
    require(!sizeLabels().value(0).contains("KB") && !sizeLabels().value(1).contains("KB"),
            "folder counts keep their native format");
    changeUnits(1, 0);
    until([&] { return sizeLabels().mid(2) == automatic; }, "live return to automatic sizes");
    QMap<int, QGraphicsWidget *> rows;
    for (auto *item : files->scene()->items()) {
        auto *cell = dynamic_cast<QGraphicsWidget *>(item);
        if (cell && cell->isVisible() && cell->inherits("KFileItemListWidget"))
            rows.insert(files->mapFromScene(cell->sceneBoundingRect().center()).y(), cell);
    }
    require(rows.size() == 5, "two folders followed by three documents");
    const auto model = reinterpret_cast<const void *(*)(const void *)>(dlsym(RTLD_DEFAULT, "_ZNK13KItemListView5modelEv"));
    const auto expandable = reinterpret_cast<bool (*)(const void *, int)>(dlsym(RTLD_DEFAULT, "_ZNK14KFileItemModel12isExpandableEi"));
    const auto expanded = reinterpret_cast<bool (*)(const void *, int)>(dlsym(RTLD_DEFAULT, "_ZNK14KFileItemModel10isExpandedEi"));
    const auto rect = reinterpret_cast<QRectF (*)(const void *)>(dlsym(RTLD_DEFAULT, "_ZNK23KStandardItemListWidget17selectionRectFullEv"));
    require(model && expandable && expanded && rect, "folder expansion API");
    auto *first = rows.first();
    const auto *items = model(first->parentWidget());
    until([&] { return items && expandable(items, 0) && expandable(items, 1); }, "folders have expandable children");
    const auto edge = files->mapFromScene(first->mapToScene(rect(first).topLeft())).x();
    require(edge > 8, "visible margin before icons");
    auto *surface = files->viewport();
    // A disabled hit target can still be painted. Check what is actually
    // rendered, for both expandable directories and ordinary files. The
    // reference is on the same scanline so alternating rows are fine.
    const auto frame = surface->grab().toImage();
    const qreal factor = frame.devicePixelRatio();
    const int left = qCeil(3 * factor);
    const int right = qFloor((edge - 5) * factor);
    require(!frame.isNull() && right > left + 4 && right < frame.width(), "rendered Details gutter");
    for (auto it = rows.cbegin(); it != rows.cend(); ++it) {
        const auto half = it.value()->sceneBoundingRect().height() * .4;
        const int from = qMax(0, qCeil((it.key() - half) * factor));
        const int to = qMin(frame.height(), qFloor((it.key() + half) * factor));
        require(to > from, "visible Details row");
        for (int y = from; y < to; ++y) {
            const QRgb reference = frame.pixel(left, y);
            for (int x = left + 1; x < right; ++x)
                if (frame.pixel(x, y) != reference)
                    require(false, "Details gutter has no tree connectors or chevrons");
        }
    }
    require(true, "Details gutter is clear beside files and expandable folders");
    auto *selection = band(rows.first()->parentWidget());
    require(selection, "native selection rectangle");
    const auto send = [surface](QEvent::Type type, QPoint p) {
        QMouseEvent event(type, p, surface->mapToGlobal(p), type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                          type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(surface, &event);
    };
    // A click in the former expansion target must have no file action,
    // even on the first row and right up to the edge of its icon.
    for (int x : {2, edge / 2, edge - 1}) {
        const QPoint point(x, rows.firstKey());
        send(QEvent::MouseButtonPress, point);
        require(active(selection) && count(folder) == 0, "gutter press does not pick up a directory");
        send(QEvent::MouseButtonRelease, point);
        require(!expanded(items, 0) && count(folder) == 0, "click in margin leaves folder collapsed");
    }
    const auto drag = [&](QPoint from, QPoint to) {
        send(QEvent::MouseButtonPress, from);
        require(active(selection), "blank area starts a rectangle");
        send(QEvent::MouseMove, (from + to) / 2);
        require(count(folder) == 3, "rectangle replaces the previous selection");
        send(QEvent::MouseMove, to);
        send(QEvent::MouseButtonRelease, to);
        require(!active(selection) && count(folder) == 5, "all crossed rows stay selected");
        require(!expanded(items, 0) && !expanded(items, 1), "drag does not expand folders");
    };
    clear(folder);
    drag({4, rows.firstKey()}, {4, rows.lastKey()});
    // Restart at the last pixel before an already selected folder.
    drag({edge - 1, rows.firstKey()}, {5, rows.lastKey()});
    // Restart from a selected row, this time in the gap after the name.
    drag({surface->width() / 2, rows.lastKey()}, {10, rows.firstKey()});
    clear(folder);
    drag({8, rows.lastKey()}, {4, rows.firstKey()});
    clear(folder);
    const auto name = files->mapFromScene(first->mapToScene(textRect(first).center()));
    send(QEvent::MouseButtonPress, name);
    require(!active(selection) && count(folder) == 1, "filename remains a file drag target");
    send(QEvent::MouseButtonRelease, name);
    testFileDrag(window, folder, surface, name, QPoint(name.x(), rows.keys().at(1)), rows.values().at(1));
    drag({edge / 2, rows.firstKey()}, {edge / 2, rows.lastKey()});
    clear(folder);
    setMode(folder, previous);
    wait(180);
}

#include "tab-workspaces.h"
#include "menu-keys.h"

void checkBatchOverlay(QWidget *batch, QWidget *surface)
{
    auto *frame = batch->parentWidget();
    require(frame && frame->isAncestorOf(surface) && frame->layout() && frame->layout()->indexOf(batch) == -1,
            "selection toolbar does not reserve a full row");
    const QRect files(surface->mapTo(frame, QPoint()), surface->size());
    const auto bar = batch->geometry();
    require(files.contains(bar) && qAbs(files.center().x() - bar.center().x()) <= 1 &&
            files.bottom() - bar.bottom() == 8, "toolbar centered over active viewport above its bottom edge");
    for (int x : {bar.left() - 3, bar.right() + 3}) {
        auto *hit = frame->childAt(x, bar.center().y());
        require(hit == surface || surface->isAncestorOf(hit), "files receive clicks on both sides of selection toolbar");
    }
}

void checkSubmenuSpacing(QWidget *window)
{
    // Use a single item so another action cannot mask missing arrow space.
    for (const auto &name : {QStringLiteral("Dossier personnel"), QStringLiteral("Téléchargements"),
                             QStringLiteral("Notes et documentation des projets en cours")}) {
        QMenu parent(window);
        auto *child = parent.addMenu(QIcon::fromTheme(QStringLiteral("folder")), name);
        parent.ensurePolished();
        parent.resize(parent.sizeHint());
        const int width = parent.actionGeometry(child->menuAction()).width();
        const int icon = parent.style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, &parent);
        const int label = parent.fontMetrics().horizontalAdvance(name);
        // Space for both the icon and the submenu arrow, plus their insets
        // and a readable gap even when this is the widest row in the menu.
        require(width - label >= 2 * icon + 26, "folder label leaves room before submenu arrow");
    }
}

// Exercise the real plugin when present. Its label and parent are
// implementation details, so inspect actions before and after the popup.
class FolderPickerProbe final : public QObject {
public:
    bool offered=false;
    static bool picker(QAction *entry) {
        return qobject_cast<QWidgetAction *>(entry) &&
            (entry->inherits("ButtonsWithSubMenuWidgetAction") ||
             QByteArrayView(typeid(*entry).name()).endsWith("ButtonsWithSubMenuWidgetAction"));
    }
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (event->type()==QEvent::ActionAdded && watched->inherits("DolphinContextMenu"))
            offered |= picker(static_cast<QActionEvent *>(event)->action());
        return false;
    }
};

void checkFolderMenus(QWidget *surface, QPoint folder)
{
    for (bool background : {false,true}) {
        const auto point=background?surface->rect().bottomRight()-QPoint(23,23):folder;
        gesture(surface,point,true);
        wait(180);
        FolderPickerProbe probe;
        qApp->installEventFilter(&probe);
        bool inspected=false;
        QTimer::singleShot(190, surface, [&] {
            auto *menu=qobject_cast<QMenu *>(QApplication::activePopupWidget());
            require(menu && menu->inherits("DolphinContextMenu"),"folder popup");
            auto *more=part<QMenu>(menu,"DolphinContextMore");
            require(!more->actions().isEmpty(),"KDE extensions retained");
            bool customize=false, properties=false;
            for (auto *action:menu->actions()) {
                require(!FolderPickerProbe::picker(action),"no duplicate color row in compact menu");
                customize |= action->objectName()=="DolphinContextCustomizeFolder";
            }
            for (auto *action:more->actions()) {
                require(!FolderPickerProbe::picker(action),"no native color row in more options");
                properties |= action->objectName()=="properties";
            }
            require(properties && customize!=background, "properties and selected-folder customization retained");
            fprintf(stderr,"KDE folder picker offered=%d background=%d\n",probe.offered,background);
            inspected=true;
            menu->close();
        });
        QMouseEvent down(QEvent::MouseButtonPress,point,surface->mapToGlobal(point),
                         Qt::RightButton,Qt::RightButton,Qt::NoModifier);
        QApplication::sendEvent(surface,&down);
        if (!inspected && !QApplication::activePopupWidget()) {
            QContextMenuEvent right(QContextMenuEvent::Mouse,point,surface->mapToGlobal(point));
            QApplication::sendEvent(surface,&right);
        }
        until([&]{return inspected && !QApplication::activePopupWidget();},"popup closed");
        qApp->removeEventFilter(&probe);
        QMouseEvent up(QEvent::MouseButtonRelease,point,surface->mapToGlobal(point),
                       Qt::RightButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(surface,&up);
    }
}

void checkNavigation(QMainWindow *window, QTabWidget *pages, bool animated)
{
    const auto count=reinterpret_cast<int(*)(void *)>(dlsym(RTLD_DEFAULT,"_ZNK11DolphinView10itemsCountEv"));
    const auto url=reinterpret_cast<QUrl(*)(void *)>(dlsym(RTLD_DEFAULT,"_ZNK11DolphinView3urlEv"));
    QWidget *view=nullptr;
    for (auto *w:pages->currentWidget()->findChildren<QWidget *>())
        if (w->inherits("DolphinView") && w->isVisible()) view=w;
    require(count && url && view,"navigation API");
    auto *files=view->findChild<QGraphicsView *>();
    require(files && files->isVisible(),"live viewport");
    auto *surface=files->viewport();
    auto *empty=part<QWidget>(window,"DolphinEmptyFolder");
    auto *design=part<QToolButton>(window,"DolphinDesignButton");
    const auto symbol=design->icon().pixmap(QSize(22,22)).toImage();
    const bool light=window->palette().base().color().lightnessF()>.5;
    int ink=0, opaque=0;
    for (int y=0;y<symbol.height();++y) for (int x=0;x<symbol.width();++x) {
        const auto pixel=symbol.pixelColor(x,y);
        if (pixel.alpha()<180) continue;
        ++opaque;
        ink+=pixel.lightness();
    }
    require(opaque>0 && (light?ink<opaque*115:ink>opaque*155),"Design icon contrasts with current theme");
    auto *transfer=part<QAbstractButton>(window,"DolphinTransferBadge");
    auto *panel=part<QWidget>(window,"DolphinTransferPanel");
    auto open=[&](const QString &folder) {
        const auto target=QUrl::fromLocalFile(QDir::homePath()+"/"+folder);
        for (auto *places:window->findChildren<KFilePlacesView *>()) {
            auto *model=qobject_cast<KFilePlacesModel *>(places->model());
            if (!model || !places->isVisible()) continue;
            for (int i=0;i<model->rowCount();++i) {
                const auto ix=model->index(i,0);
                if (places->isRowHidden(i) || model->url(ix)!=target)continue;
                const auto pt=places->visualRect(ix).center();
                require(places->viewport()->rect().contains(pt),"visible place");
                gesture(places->viewport(),pt,true);
                until([&]{return url(view)==target;},"click opens requested folder");
                return;
            }
        }
        require(false,"place missing");
    };
    require(!panel->isVisible() && transfer->isVisible(),"startup shows only the pinned transfer badge");
    QWidget *trail=nullptr;
    for (auto *candidate:window->findChildren<QWidget *>("DolphinLocationTrail"))
        if (candidate->isVisible()) trail=candidate;
    require(trail,"read-only location trail");
    QPointer<QToolButton> current=part<QToolButton>(trail,"DolphinPathCurrent");
    const auto original=window->size();
    for (int delta : {20,120,240,350,240,120,20,0}) {
        window->resize(original.width()-delta,original.height());
        require(trail->geometry()==trail->parentWidget()->rect(),"address covers navigator before repaint");
        wait(15);
        require(current && current->isVisible() && !current->text().isEmpty() &&
                current->property("dolphinCrumbUrl").toUrl()==url(view),"folder label stays mounted during resize");
    }
    open("Downloads");
    until([&]{return count(view)==1200;},"loaded downloads");
    wait(215);
    require(current && current->property("dolphinCrumbUrl").toUrl()==url(view),"location follows the folder change");
    require(!surface->graphicsEffect(),"no full viewport effect for thumbnail updates");
    auto *veil=surface->findChild<QWidget *>("DolphinFolderTransition");
    require((!animated && !veil) || (animated && veil && veil->isHidden() &&
        veil->testAttribute(Qt::WA_TransparentForMouseEvents)),"transition follows KDE and never intercepts clicks");
    open("Images");
    until([&]{return empty->isVisible();},"empty folder detected asynchronously");
    open("Documents");
    until([&]{return count(view)==3 && !empty->isVisible();},"native document contents restored");
    open("Images");
    open("Downloads");
    wait(270);
    require(count(view)==1200 && !empty->isVisible() && !panel->isVisible() && transfer->isVisible(),
            "fast navigation ignores stale probes and keeps only the badge");
    const auto viewportSize=surface->size();
    gesture(transfer,transfer->rect().center(),true);
    until([&]{return panel->isVisible() && transfer->isVisible();},"open transfers from the footer");
    wait(260);
    require(panel->parentWidget()==window && surface->size()==viewportSize,
            "opening transfer details takes no space from the file view");
    open("Documents");
    until([&]{return !panel->isVisible() && transfer->isVisible();},
          "clicking a place closes only the popover and still navigates");
}

// Compare the actual rendered symbols, not theme names or button labels.
static QColor quickActionInk(QToolButton *button, QIcon::Mode mode=QIcon::Normal)
{
    const auto image=button->icon().pixmap(QSize(20,20),1.,mode).toImage();
    QColor ink;
    for (int y=0;y<image.height();++y) for (int x=0;x<image.width();++x) {
        const auto color=image.pixelColor(x,y);
        if (!ink.isValid() || color.alpha()>ink.alpha()) ink=color;
    }
    require(ink.isValid() && ink.alpha()>235,"quick action has a crisp outline");
    return ink;
}

void testMotion(QMainWindow *window, QTabWidget *pages)
{
    require(pages->count() == 2, "isolated tabs");
    auto *menu = part<QMenu>(window, "DolphinThemeMenu");
    auto *batch = part<QWidget>(window, "DolphinBatchBar");
    auto *copy = part<QToolButton>(batch, "DolphinBatchCopy");
    auto *clear = part<QToolButton>(batch, "DolphinBatchClear");
    auto *search = part<QLineEdit>(window, "DolphinSearchInput");
    auto *tabs = part<QTabBar>(window, "DolphinHeaderTabs");
    auto *pc = part<QWidget>(window, "DolphinComputerView");
    const auto docs = pages->currentIndex();
    window->resize(1110, 800);
    window->activateWindow();
    wait(200);
    require(!pc->isVisible(), "starting folder");
    const bool reduced = qEnvironmentVariableIsSet("DOLPHIN_QA_REDUCED");
    const bool sidebar = qEnvironmentVariableIsSet("DOLPHIN_QA_SIDEBAR");
    const bool details = qEnvironmentVariableIsSet("DOLPHIN_QA_DETAILS");
    if (details) {
        const auto size = reinterpret_cast<QString (*)(qulonglong)>(dlsym(RTLD_DEFAULT, "_ZN3KIO11convertSizeEy"));
        require(size && size(500'000'000'000ULL).simplified() == "500.0 GB"
                && size(1'000'000'000'000ULL).simplified() == "1.0 TB",
                "decimal GB and TB in the native size formatter");
    }
    const bool animated = !reduced && window->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, window) > 0;
    for (const char *id : {"DolphinExplorer11", "DolphinPorcelaine", "DolphinArdoise", "", "DolphinGraphiteV3"}) {
        QAction *theme = nullptr;
        for (auto *action : menu->actions())
            if (action->data().toString() == QLatin1String(id))
                theme = action;
        require(theme && theme->isEnabled(), "theme available");
        theme->trigger();
        wait(250);
        menu->aboutToShow();
        require(theme->isChecked(), *id ? id : "System palette");
        checkToolbarMenu(window);
        if (qEnvironmentVariableIsSet("DOLPHIN_QA_NAVIGATION")) {
            checkNavigation(window,pages,animated);
            continue;
        }
        if (details) {
            testDetailsSelection(window, pages);
            continue;
        }
        if (sidebar) {
            testSidebarWheel(window, animated);
            testSidebarDivider(window, pages);
            testSectionMotion(window, animated, QLatin1String(id) == "DolphinExplorer11");
            continue;
        }
        testConnectButton(window);
        checkSubmenuSpacing(window);
        QGraphicsView *files = nullptr;
        for (auto *view : pages->currentWidget()->findChildren<QGraphicsView *>())
            if (view->isVisible() && view->scene())
                files = view;
        require(files, "native file view");
        auto *surface = files->viewport();
        files->setFocus();
        QGraphicsWidget *cell = nullptr;
        for (auto *item : files->scene()->items()) {
            auto *widget = dynamic_cast<QGraphicsWidget *>(item);
            if (widget && widget->inherits("KFileItemListWidget") && widget->isVisible()) {
                cell = widget;
                break;
            }
        }
        require(cell, "visible file");
        const auto bounds = cell->sceneBoundingRect();
        const auto position = files->mapFromScene(bounds.center());
        if (qEnvironmentVariableIsSet("DOLPHIN_QA_KDE_PICKER")) {
            checkFolderMenus(surface,position);
            continue;
        }
        gesture(surface, position, false);
        wait(150);
        const bool local = qEnvironmentVariableIsSet("DOLPHIN_QA_NATIVE_ITEMS");
        auto *glow = cell->findChild<QVariantAnimation *>("DolphinCellMotion");
        require(local ? !glow : glow && glow->currentValue().toPointF().x() > .99, "file hover renderer");
        require(cell->sceneBoundingRect() == bounds, "stable file hover");
        gesture(surface, surface->rect().bottomRight() - QPoint(30, 30), false);
        wait(150);
        require(local ? !cell->isUnderMouse() : glow->currentValue().toPointF().x() < .01, "hover released");
        // Going from one selected item to several is debounced by Dolphin.
        // The small toolbar must not wait for the full selection notification.
        gesture(surface,position,true);
        wait(350);
        require(batch->isVisible() && part<QToolButton>(batch,"DolphinBatchBasket")->isVisible() &&
                !batch->findChild<QLabel *>()->text().isEmpty(), "single selection shows a name and a compact basket icon");
        key(files, Qt::Key_A, Qt::ControlModifier);
        wait(60);
        require(batch->isVisible() && batch->isEnabled(), "toolbar responds to the live selection");
        wait(135);
        require(copy->isEnabled(), "folder batch actions");
        require(!batch->graphicsEffect() && (local || glow->currentValue().toPointF().y() > .99), "selection and controls settled");
        checkBatchOverlay(batch, surface);
        auto *counter = batch->findChild<QLabel *>();
        require(counter && counter->text() == "3 selected", "full selection count");
        const int fullWidth = batch->width();
        window->resize(720, 600);
        wait(240);
        checkBatchOverlay(batch, surface);
        require(batch->width() < fullWidth && counter->text() == "3" && counter->accessibleName() == "3 selected",
                "compact count keeps its accessible name");
        window->resize(1110, 800);
        wait(240);
        checkBatchOverlay(batch, surface);
        require(batch->width() == fullWidth && counter->text() == "3 selected", "full count after resize");
        QApplication::clipboard()->clear();
        gesture(copy, copy->rect().center(), true);
        wait();
        require(QApplication::clipboard()->mimeData() && QApplication::clipboard()->mimeData()->urls().size() == 3,
                "mouse copy through native action");
        auto *trash=part<QToolButton>(batch,"DolphinBatchTrash");
        const auto copyInk=quickActionInk(copy);
        const auto removed=quickActionInk(trash);
        require(copyInk.blue()>copyInk.red() && removed.red()>removed.blue(),"blue copy and red trash");
        const auto confirmed=[&](QString title){
            return counter->accessibleName()==title && batch->isVisible() && batch->width()==fullWidth;
        };
        until([&]{return confirmed("3 copied");},"native copy confirms without moving actions");
        require(counter->palette().color(QPalette::WindowText)==copyInk,"copy confirmation matches button");
        require(QMetaObject::invokeMethod(QApplication::clipboard(),"dataChanged",Qt::DirectConnection),
                "repeat the Wayland clipboard notification");
        wait(80);
        require(confirmed("3 copied"),"a duplicate notification for the same clipboard keeps the confirmation");
        files->setFocus();
        key(files,Qt::Key_X,Qt::ControlModifier);
        until([&]{return confirmed("3 cut");},"Ctrl+X confirms a cut");
        const auto cutInk=counter->palette().color(QPalette::WindowText);
        require(cutInk!=copyInk && QApplication::clipboard()->mimeData()->data("application/x-kde-cutselection")=="1",
                "cut state matches native clipboard");
        key(files,Qt::Key_C,Qt::ControlModifier);
        until([&]{return confirmed("3 copied");},"Ctrl+C replaces cut state");
        QApplication::clipboard()->setText("unrelated");
        until([&]{return confirmed("3 selected");},"another clipboard payload clears feedback");
        auto *notice=part<QWidget>(window,"DolphinClipboardNotice");
        if (QLatin1String(id)=="DolphinExplorer11") {
            auto *dialog=openDesignSettings(window);
            part<QListWidget>(dialog,"DesignPages")->setCurrentRow(5);
            auto *actionColors=part<QCheckBox>(dialog,"Design_quickActionColors");
            auto *bubble=part<QCheckBox>(dialog,"Design_selectionBubble");
            auto *feedback=part<QCheckBox>(dialog,"Design_clipboardFeedback");
            actionColors->click();
            until([&]{return quickActionInk(copy)!=copyInk && quickActionInk(trash)!=removed;},
                  "quick actions switch to neutral without changing the icon pack");
            require(quickActionInk(copy)==quickActionInk(trash),"neutral actions share the same ink");
            bubble->click();
            until([&]{return !batch->isVisible();},"live preview hides the selection bubble");
            require(!feedback->isEnabled() && feedback->isChecked(),"hide bubble preserves the feedback preference");
            bubble->click();
            until([&]{return confirmed("3 selected");},"restoring the bubble keeps the selection");
            feedback->click();
            dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
            wait(250);
            window->activateWindow();
            files->setFocus();
            until([&]{return files->hasFocus();},"return keyboard focus to the file view after settings");
            key(files,Qt::Key_X,Qt::ControlModifier);
            wait(240);
            const auto *mime=QApplication::clipboard()->mimeData();
            require(confirmed("3 selected"),"cut keeps selection count in counter-only mode");
            require(mime && mime->urls().size()==3 && mime->data("application/x-kde-cutselection")=="1",
                    "counter only leaves the real Cut action intact");
            copy->click();
            wait(240);
            mime=QApplication::clipboard()->mimeData();
            require(confirmed("3 selected") && mime && mime->urls().size()==3 &&
                    mime->data("application/x-kde-cutselection")!="1","counter only leaves the real Copy action intact");
            dialog=openDesignSettings(window);
            part<QCheckBox>(dialog,"Design_quickActionColors")->click();
            part<QCheckBox>(dialog,"Design_clipboardFeedback")->click();
            dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
            until([&]{return quickActionInk(copy)==copyInk && confirmed("3 selected");},"restore colors and wait for a new copy");
            window->activateWindow();
            files->setFocus();
            until([&]{return files->hasFocus();},"return keyboard focus to the file view after settings");
            // Select exact URLs without depending on grid direction or column count.
            auto *view=files->parentWidget();
            while (view && !view->inherits("DolphinView")) view=view->parentWidget();
            const auto reset=reinterpret_cast<void (*)(void *)>(dlsym(RTLD_DEFAULT,"_ZN11DolphinView14clearSelectionEv"));
            const auto mark=reinterpret_cast<void (*)(void *,const QList<QUrl>&)>(dlsym(RTLD_DEFAULT,"_ZN11DolphinView18markUrlsAsSelectedERK5QListI4QUrlE"));
            const auto apply=reinterpret_cast<void (*)(void *)>(dlsym(RTLD_DEFAULT,"_ZN11DolphinView15updateViewStateEv"));
            require(view && reset && mark && apply,"native selection controls");
            const auto pair=[&](QString suffix) {
                const auto doc=[](QString name){return QUrl::fromLocalFile(QDir::homePath()+"/Documents/Demo "+name+".txt");};
                reset(view);
                mark(view,{doc("B"),doc(suffix)});
                apply(view);
            };
            pair("A");
            until([&]{return counter->accessibleName()=="2 selected";},"select first pair");
            key(files,Qt::Key_C,Qt::ControlModifier);
            until([&]{return counter->accessibleName()=="2 copied";},"first pair copied");
            pair("C");
            until([&]{return counter->accessibleName()=="2 selected";},"new selection has its own count");
            until([&]{return notice->isVisible() && notice->accessibleName()=="2 copied" &&
                             !notice->geometry().intersects(batch->geometry());},"clipboard stays separate from a new selection");
            reset(view);
            mark(view,{QUrl::fromLocalFile(QDir::homePath()+"/Documents/Demo A.txt")});
            apply(view);
            until([&]{return batch->isVisible() && batch->isEnabled() && counter->accessibleName()=="Demo A.txt"
                         && notice->isVisible() && !notice->geometry().intersects(batch->geometry());},
                  "copy then select one different item without losing its actions");
            key(files,Qt::Key_A,Qt::ControlModifier);
            until([&]{return confirmed("3 selected");},"restore full selection");
        }
        gesture(clear, clear->rect().center(), true);
        until([&] { return !batch->isVisible(); }, "mouse clears native folder selection");
        files->setFocus();
        wait(220);
        const int before = search->width();
        search->setFocus();
        wait(250);
        require(search->hasFocus() && search->width() > before, "search grows on focus");
        files->setFocus();
        wait(250);
        require(search->width() == before, "search restores width");
        QMenu context(window);
        context.addAction(QStringLiteral("Test"));
        context.popup(window->mapToGlobal(QPoint(260, 230)));
        require(bool(context.graphicsEffect()) == animated, "menu follows motion policy");
        wait(190);
        require(!context.graphicsEffect(), "menu effect detached");
        context.hide();
        window->activateWindow();
        files->setFocus();
        gesture(surface, position, true);
        wait(180);
        // Exercise the real popup while Dolphin runs its nested menu loop.
        // Confirm that both halves of a mouse click reach the quick action.
        QApplication::clipboard()->clear();
        bool copied = false;
        QTimer::singleShot(190, surface, [&copied,copyInk,removed,cutInk] {
            auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            require(popup && popup->inherits("DolphinContextMenu"), "native file popup");
            auto *full = part<QMenu>(popup, "DolphinContextMore");
            require(!full->actions().isEmpty(), "KDE actions retained");
            auto *row = part<QWidget>(popup, "DolphinContextQuick");
            require(row->isVisible() && row->findChildren<QToolButton *>().size() == 5,
                    "five quick actions");
            auto *control = part<QToolButton>(row, "DolphinContextCopy");
            require(control->isEnabled(), "copy enabled");
            auto *paste=part<QToolButton>(row,"DolphinContextPaste");
            require(quickActionInk(control)==copyInk &&
                    quickActionInk(part<QToolButton>(row,"DolphinContextCut"))==cutInk &&
                    quickActionInk(part<QToolButton>(row,"DolphinContextTrash"))==removed,
                    "menu, multi-selection and confirmation colors agree");
            QSet<QRgb> colors;
            for (auto *button:row->findChildren<QToolButton*>()) colors.insert(quickActionInk(button).rgb());
            require(colors.size()==5 && quickActionInk(paste,QIcon::Disabled).hslSaturation()<60,
                    "five distinct Fluent colors and neutral disabled action");
            menuKeys(popup);
            gesture(control, control->rect().center(), true);
            copied = true;
        });
        QMouseEvent press(QEvent::MouseButtonPress, position, surface->mapToGlobal(position),
                          Qt::RightButton, Qt::RightButton, Qt::NoModifier);
        QApplication::sendEvent(surface, &press);
        // Offscreen Qt does not synthesize the platform context-menu event.
        if (!copied && !QApplication::activePopupWidget()) {
            QContextMenuEvent contextEvent(QContextMenuEvent::Mouse, position, surface->mapToGlobal(position));
            QApplication::sendEvent(surface, &contextEvent);
        }
        until([&] { return copied && !QApplication::activePopupWidget() && QApplication::clipboard()->mimeData() &&
            QApplication::clipboard()->mimeData()->urls().size() == 1; }, "quick action copies one file and closes");
        const auto copiedUrls=QApplication::clipboard()->mimeData()->urls();
        const auto copiedName=copiedUrls.first().fileName();
        until([&]{return !batch->isVisible() && notice->isVisible() && notice->accessibleName().contains("Copied")
                         && notice->accessibleName().endsWith(copiedName);},"one copied file is identified by name");
        QMouseEvent release(QEvent::MouseButtonRelease, position, surface->mapToGlobal(position),
                            Qt::RightButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(surface, &release);
        window->activateWindow();
        files->setFocus();
        wait(60);
        key(files,Qt::Key_X,Qt::ControlModifier);
        until([&]{return notice->isVisible() && notice->accessibleName().contains("Cut")
                         && notice->accessibleName().endsWith(copiedName);},"cut updates the single-file notice");
        require(!window->findChild<QToolButton *>("DolphinBatchPreview"),"removed quick look control");
        window->activateWindow();
        auto *preview = part<QDockWidget>(window, "infoDock");
        part<QAction>(window, "DolphinPreviewAction")->trigger();
        wait(40);
        require(preview->isVisible() && bool(preview->graphicsEffect()) == animated, "dock motion");
        wait(250);
        require(!preview->graphicsEffect(), "dock detached");
        part<QToolButton>(window, "DolphinClosePreview")->click();
        require(bool(preview->graphicsEffect()) == animated, "dock closes with motion policy");
        until([&] { return !preview->isVisible(); }, "dock dismissed");
        pages->setCurrentIndex(1 - docs);
        wait(300);
        require(pc->isVisible() && tabs->currentIndex() == 1 - docs, "This PC active");
        require(notice->isVisible() && notice->accessibleName().endsWith(copiedName),"notice survives navigation to This PC");
        part<QToolButton>(notice,"DolphinClipboardDismiss")->click();
        until([&]{return !notice->isVisible();},"dismiss clipboard notice");
        const auto *payload=QApplication::clipboard()->mimeData();
        require(payload && payload->urls()==copiedUrls && payload->data("application/x-kde-cutselection")=="1",
                "dismissing the notice still allows paste");
        QApplication::clipboard()->clear();
        require(part<QVariantAnimation>(tabs, "DolphinTabActivation")->state() != QAbstractAnimation::Running,
                "tab activation settled");
        pages->setCurrentIndex(docs);
        wait(260);
    }
    if (sidebar || details || qEnvironmentVariableIsSet("DOLPHIN_QA_KDE_PICKER") || qEnvironmentVariableIsSet("DOLPHIN_QA_NAVIGATION"))
        return finish();
    // A window shortcut may still be bound when Dolphin re-enables Paste.
    // The test runs in a disposable HOME and never uses an external clipboard.
    {
        QShortcut duplicate(QKeySequence("Ctrl+V"),window);
        QLineEdit editor(window);
        editor.show();
        editor.setFocus();
        QApplication::clipboard()->setText("test");
        key(&editor,Qt::Key_V,Qt::ControlModifier);
        require(editor.text()=="test","text editors keep their own paste");
        editor.hide();
        auto *files=pages->currentWidget()->findChild<QGraphicsView *>();
        require(files && files->isVisible(),"active file view for paste");
        files->setFocus();
        const auto home=QDir::homePath();
        QFile sample(home+"/Paste sample.txt");
        require(sample.open(QIODevice::WriteOnly|QIODevice::NewOnly) && sample.write("sample")==6,"temporary paste source");
        sample.close();
        auto *mime=new QMimeData;
        mime->setUrls({QUrl::fromLocalFile(sample.fileName())});
        QApplication::clipboard()->setMimeData(mime);
        wait(180);
        key(files,Qt::Key_V,Qt::ControlModifier);
        until([&]{return QFile::exists(home+"/Documents/Paste sample.txt");},"Ctrl+V reaches native Paste with duplicate shortcut");
        QApplication::clipboard()->clear();
    }
    const QList<int> durations{104, 160, 232, 480};
    for (int i = 0; i < durations.size(); ++i) {
        auto *prefs = openDesignSettings(window);
        part<QComboBox>(prefs, "DesignMotionSpeed")->setCurrentIndex(i);
        prefs->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        wait();
        auto *activation = part<QVariantAnimation>(tabs, "DolphinTabActivation");
        int duration = 0;
        const auto started = QObject::connect(activation, &QVariantAnimation::stateChanged, window,
            [&](QAbstractAnimation::State state) {
                if (state == QAbstractAnimation::Running)
                    duration = activation->duration();
            });
        pages->setCurrentIndex(1 - pages->currentIndex());
        wait(550);
        QObject::disconnect(started);
        require((duration > 0) == animated, "KDE motion switch");
        if (animated)
            require(duration == durations.at(i), "speed scales tab transition");
    }
    wait(550);
    require(!QApplication::activeModalWidget(), "motion preferences have been dismissed");
    testTabArrival(window, pages, animated);
    testTabPointer(window, pages);
    testTabWorkspaces(window, pages);
    finish();
}

#include <QDragEnterEvent>
#include <QDropEvent>
#include "basket-flow.h"
#include "flow-window.h"
#include "basket-keys.h"
#include "finder-flow.h"
#include "drive-panel.h"
#include "compatibility.h"

void run()
{
    QMainWindow *window = nullptr;
    for (auto *widget : QApplication::topLevelWidgets()) {
        if (widget->inherits("DolphinMainWindow") && widget->isVisible())
            window = qobject_cast<QMainWindow *>(widget);
    }
    require(window && window->property("dolphinLayoutAttached").toBool(), "test window");
    QTabWidget *pages = nullptr;
    for (auto *tabs : window->findChildren<QTabWidget *>())
        if (tabs->inherits("DolphinTabWidget"))
            pages = tabs;
    if (pages && qEnvironmentVariable("DOLPHIN_QA_WINDOW") == "flow")
        return testFlow(window,pages);
    if (pages && qEnvironmentVariable("DOLPHIN_QA_WINDOW") == "basket")
        return testBasketFlow(window, pages);
    if (pages && qEnvironmentVariable("DOLPHIN_QA_WINDOW") == "basket-keys")
        return testBasketKeys(window);
    if (pages && qEnvironmentVariable("DOLPHIN_QA_WINDOW") == "icons")
        return testIconSizes(window);
    if (pages && qEnvironmentVariable("DOLPHIN_QA_WINDOW") == "compatibility")
        return testCompatibility(window, pages);
    if (pages && qEnvironmentVariable("DOLPHIN_QA_WINDOW") == "drive-panel")
        return testDrivePanel(window, pages);
    if (pages && qEnvironmentVariable("DOLPHIN_QA_WINDOW") == "trash") {
        require(pages->count() == 2, "isolated folder and trash tabs");
        auto *bar = part<QToolBar>(window, "DolphinCommands");
        auto *command = part<QToolButton>(bar, "DolphinTrashCommand");
        auto *appearance = part<QToolButton>(bar, "DolphinAppearance");
        pages->setCurrentIndex(1);
        window->resize(1320, 720);
        QPushButton *source = nullptr;
        for (auto *button : window->findChildren<QPushButton *>())
            if (button->property("dolphinTrashSource").toBool())
                source = button;
        if (source) {
            // Never trigger an operation on the trash, even with synthetic files.
            until([&] { return command->isVisible() && source->size().isEmpty() &&
                command->x() > appearance->geometry().right() && command->isEnabled() == source->isEnabled();
            }, "native Empty Trash follows View without occupying the address bar");
            auto *summary = part<QLabel>(bar, "DolphinTrashSummary");
            auto *restore = part<QToolButton>(bar, "DolphinRestoreTrash");
            until([&] { return summary->isVisible() && !summary->text().isEmpty() && restore->isVisible()
                    && restore->geometry().left()>command->geometry().right(); }, "trash summary and restore");
            window->resize(545, 600);
            wait(150);
            require(!summary->isVisible(), "summary yields to actions at narrow widths");
            // Short translations still fit at this width. Follow View's mode
            // and keep both controls reachable in either presentation.
            until([&] { return command->isVisible() && command->toolButtonStyle() == appearance->toolButtonStyle()
                && bar->rect().contains(command->geometry()) && !command->geometry().intersects(appearance->geometry())
                && !command->toolTip().isEmpty() && !command->accessibleName().isEmpty();
            }, "narrow Empty Trash retains tooltip and fits");
        } else {
            // Older Dolphin releases may not supply this navigation command.
            require(!command->isVisible(), "no synthetic destructive action");
        }
        pages->setCurrentIndex(0);
        until([&] { return !command->isVisible() && !part<QToolButton>(bar, "DolphinRestoreTrash")->isVisible()
            && !part<QLabel>(bar, "DolphinTrashSummary")->isVisible(); }, "no trash command in regular folders");
        return finish();
    }
    if (pages && qEnvironmentVariable("DOLPHIN_QA_WINDOW") == "motion")
        return testMotion(window, pages);
    if (pages && qEnvironmentVariableIsSet("DOLPHIN_QA_WINDOW"))
        return testSessions(window, pages);
    if (pages && qEnvironmentVariableIsSet("DOLPHIN_QA_DAV"))
        return testNetwork(pages);
    require(pages && pages->count() == 7, "seven native tabs");
    auto *tab = pages->currentWidget();
    auto *controls = part<QToolButton>(window, "DolphinAllTabs");
    auto *menu = part<QMenu>(window, "DolphinAllTabsMenu");
    auto *toolbar = part<QToolBar>(window, "DolphinCommands");
    window->resize(580, 650);
    wait();
    auto checkToolbars = [window, toolbar] {
        for (auto *bar : {toolbar, part<QToolBar>(window, "mainToolBar")}) {
            bool fits = true;
            for (auto *widget : bar->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
                if (widget->isVisible() && (widget->y() < 0 || widget->geometry().bottom() >= bar->height()))
                    fits = false;
            }
            require(fits, "toolbar controls fit vertically");
        }
    };
    checkToolbars();
    const int compact = toolbar->height();
    require(controls->isVisible() && controls->text().startsWith('+'), "narrow tab overflow");
    window->resize(1100, 800);
    wait();
    checkToolbars();
    require(toolbar->height() > compact && tab == pages->currentWidget(), "resize keeps active tab");
    controls->click();
    wait();
    auto *pin = part<QAction>(menu, "DolphinToggleTabPin");
    menu->hide();
    pin->trigger();
    wait();
    require(tab->property("designTabPinned").toBool() && pages->indexOf(tab) == 0, "pin tab to front");
    controls->click();
    wait();
    auto *group = part<QMenu>(menu, "DolphinTabGroups");
    menu->hide();
    QTimer::singleShot(50, [] {
        auto *input = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
        require(input, "group name editor");
        input->setTextValue(QStringLiteral("QA"));
        input->accept();
    });
    group->actions().first()->trigger();
    wait();
    require(tab->property("designTabGroup").toString() == "QA", "new tab group");
    controls->click();
    wait();
    part<QAction>(menu, "DolphinClearHistory")->trigger();
    menu->hide();
    wait();
    controls->click();
    wait();
    require(!menu->findChild<QAction *>("DolphinClearHistory"), "clear history");
    menu->hide();

    auto *prefs = openDesignSettings(window);
    part<QComboBox>(prefs, "DesignDensity")->setCurrentIndex(1);
    auto *fileSize = part<QComboBox>(prefs, "DesignFileSize");
    require(fileSize->currentIndex() == 0, "automatic file sizes by default");
    fileSize->setCurrentIndex(1);
    auto *pagesBar = part<QListWidget>(prefs, "DesignPages");
    require(pagesBar->count()==8 && pagesBar->currentRow()==1,"Design opens on Appearance");
    const QSize normalSize = prefs->size();
    auto *query=part<QLineEdit>(prefs,"DesignSearch");
    auto *designHits=part<QListWidget>(prefs,"DesignResults");
    auto *fluent = part<QRadioButton>(prefs,"DesignIcon_fluent");
    auto *minimal = part<QRadioButton>(prefs,"DesignIcon_minimal");
    auto *classic = part<QRadioButton>(prefs,"DesignIcon_classic");
    auto *gridSize = part<QSlider>(prefs,"DesignGridIconSize");
    auto *gridValue = part<QLabel>(prefs,"DesignGridSizeValue");
    auto *folderPreviews = part<QCheckBox>(prefs,"Design_folderPreviews");
    auto *compareIcons = part<QPushButton>(prefs,"DesignCompareIcons");
    auto *resetIcons = part<QPushButton>(prefs,"DesignResetIcons");
    require(fluent->isChecked() && !minimal->isChecked() && !classic->isChecked() &&
            folderPreviews->isChecked() && gridSize->value()==0, "Fluent, folder previews and native zoom by default");
    auto *actionColors=part<QCheckBox>(prefs,"Design_quickActionColors");
    auto *bubble=part<QCheckBox>(prefs,"Design_selectionBubble");
    auto *feedback=part<QCheckBox>(prefs,"Design_clipboardFeedback");
    auto *removal=part<QCheckBox>(prefs,"Design_removalFeedback");
    require(actionColors->isChecked() && bubble->isChecked() && feedback->isChecked() && removal->isChecked(),"selection defaults");
    query->setText(feedback->accessibleName());
    require(!query->text().isEmpty() && designHits->count()>0,"searchable clipboard feedback");
    query->returnPressed();
    require(pagesBar->currentRow()==5 && feedback->isVisible(),"search opens selection settings");
    removal->click();
    feedback->click();
    actionColors->click();
    bubble->click();
    require(!feedback->isEnabled() && !feedback->isChecked() && !removal->isEnabled() && !removal->isChecked(),
            "hidden bubble keeps feedback off");
    part<QPushButton>(prefs,"DesignUndo")->click();
    require(bubble->isChecked() && feedback->isEnabled() && !feedback->isChecked(),"undo restores counter only");
    part<QPushButton>(prefs,"DesignRedo")->click();
    require(!bubble->isChecked(),"redo hides bubble");
    query->setText(gridSize->accessibleName());
    require(!query->text().isEmpty() && designHits->count()>0, "searchable grid size");
    query->returnPressed();
    require(pagesBar->currentRow()==1 && query->text().isEmpty(), "grid size shortcut opens Appearance");
    const auto transferTitle=part<QComboBox>(prefs,"DesignTransferPosition")->accessibleName();
    query->setText(transferTitle);
    require(!transferTitle.isEmpty() && designHits->count()>0, "transfer settings are searchable");
    query->returnPressed();
    require(pagesBar->currentRow()==3 && query->text().isEmpty(), "search opens the transfer settings page");
    pagesBar->setCurrentRow(1);
    auto *banner=part<QPushButton>(prefs,"DesignHero");
    const auto selectSection = [&](int row) {
        const auto area=pagesBar->visualItemRect(pagesBar->item(row));
        require(area.height()>=42 && area.width()>=30, "usable settings navigation target");
        gesture(pagesBar->viewport(),area.center(),true);
        require(pagesBar->currentRow()==row && !designHits->isVisible(),"navigate by icon or caption");
    };
    query->setText(pagesBar->item(1)->toolTip());
    require(designHits->isVisible() && designHits->count()>0, "settings search");
    selectSection(1);
    require(query->text().isEmpty() && banner->isVisible(),"same section leaves search");
    for (int width : {590,954}) {
        prefs->resize(width,545);
        wait(75);
        QSet<int> icons;
        for (int row=0;row<pagesBar->count();++row) {
            const auto *entry=pagesBar->item(row);
            icons.insert(entry->data(Qt::UserRole).toInt());
            require(!entry->toolTip().isEmpty() && entry->data(Qt::AccessibleTextRole).toString()==entry->toolTip(),
                    "icon-only navigation keeps a readable name");
            require(entry->text().isEmpty()==(width==590),"compact labels");
        }
        require(icons.size()==pagesBar->count(),"one symbol per section");
        selectSection(2);
        key(pagesBar,Qt::Key_Up);
        require(pagesBar->currentRow()==1 && banner->isVisible(),"keyboard returns to Appearance");
    }
    const auto checkGrid = [prefs] {
        int n=0;
        QPoint columns;
        for (auto *play : prefs->findChildren<QPushButton *>()) {
            if (!play->objectName().startsWith("DesignTest_")) continue;
            const auto id = play->objectName().mid(11);
            auto *box = prefs->findChild<QCheckBox *>("Design_"+id);
            auto *time = prefs->findChild<QLabel *>("DesignTime_"+id);
            require(box && time && box->isVisible() && time->isVisible(), "visible effect row");
            const QPoint rightEdges(box->mapTo(prefs,box->rect().topRight()).x(),
                                    time->mapTo(prefs,time->rect().topRight()).x());
            const auto center = [prefs](QWidget *w) {return w->mapTo(prefs,w->rect().center()).y();};
            require(qAbs(center(box)-center(time))<=1 && qAbs(center(play)-center(time))<=1, "vertical centering");
            require(time->width()>=time->fontMetrics().horizontalAdvance(time->text()), "duration fits");
            if (!n++) columns = rightEdges;
            require(columns==rightEdges, "shared columns for switches and durations");
        }
        require(n==9, "nine animation controls including basket");
        return columns;
    };
    for (int width : {590,790,954}) {
        prefs->resize(width,545);
        for (int page : {0,1,2,3,4,5,6,7}) {
            pagesBar->setCurrentRow(page);
            wait(25);
            for (auto *area : prefs->findChildren<QScrollArea *>())
                require(!area->isVisible() || !area->horizontalScrollBar()->maximum(), "no horizontal scrolling in settings");
            if (page==1) {
                for (auto *button : {fluent,minimal,classic})
                    require(button->isVisible() && !button->icon().isNull() && !button->accessibleName().isEmpty() &&
                            button->width()>=button->fontMetrics().horizontalAdvance(button->accessibleName())+14,
                            "icon choices have artwork and room for captions");
                require(!fluent->geometry().intersects(minimal->geometry()) && !minimal->geometry().intersects(classic->geometry()),
                        "icon style choices do not overlap");
                const int collapsed = fluent->height();
                compareIcons->click();
                wait(40);
                require(compareIcons->isChecked() && fluent->height()>collapsed &&
                        fluent->height()==minimal->height() && fluent->height()==classic->height(),
                        "compare expands the three styles together");
                compareIcons->click();
                wait(40);
                require(!compareIcons->isChecked() && fluent->height()==collapsed && fluent->isChecked() &&
                        !resetIcons->isEnabled(), "collapse restores the compact selector without editing preferences");
            }
            if (page==4) {
                const auto columns = checkGrid();
                auto *hover = part<QCheckBox>(prefs,"Design_fxHover");
                auto *speed = part<QComboBox>(prefs,"DesignMotionSpeed");
                hover->click();
                wait(25);
                require(columns==checkGrid(), "no jump when duration becomes a dash");
                hover->click();
                for (int index : {3,0,2,1}) {
                    speed->setCurrentIndex(index);
                    wait(25);
                    require(columns==checkGrid(), "no jump when timing changes");
                }
            }
        }
    }
    prefs->resize(normalSize);
    pagesBar->setCurrentRow(2);
    wait(70);
    auto *radius = part<QSpinBox>(prefs,"DesignRadius");
    auto *moreRadius = part<QPushButton>(prefs,"DesignRadiusIncrease");
    auto *lessRadius = part<QPushButton>(prefs,"DesignRadiusDecrease");
    const int originalRadius = radius->value();
    moreRadius->click();
    require(radius->value()==originalRadius+1 && radius->buttonSymbols()==QAbstractSpinBox::NoButtons,
            "radius uses the same stepper as row spacing");
    lessRadius->click();
    require(radius->value()==originalRadius, "radius decremented once");
    pagesBar->setCurrentRow(1);

    pagesBar->setCurrentRow(3);
    auto *position = part<QComboBox>(prefs,"DesignTransferPosition");
    auto *transparency = part<QSlider>(prefs,"DesignTransferTransparency");
    require(transparency->minimum()==0 && transparency->maximum()==12 && transparency->value()==5, "light transfer panel transparency by default");
    auto *graph = part<QCheckBox>(prefs,"Design_transferGraph");
    auto *pinnedPanel = part<QCheckBox>(prefs,"Design_transferPinned");
    auto *autoFold = part<QCheckBox>(prefs,"Design_transferAutoFold");
    require(pinnedPanel->isChecked() && !autoFold->isChecked(),"new and old profiles pin the transfer indicator");
    require(position->count()==3 && position->currentIndex()==0 && graph->isChecked() && graph->isEnabled(),
            "transfer indicator defaults to status bar with graph");
    position->setCurrentIndex(2);
    require(!transparency->isEnabled(),"transparency follows hidden indicator");
    require(!pinnedPanel->isEnabled() && !autoFold->isEnabled() && !graph->isEnabled() && graph->isChecked(),"hide transfer indicator without losing graph preference");
    position->setCurrentIndex(1);
    require(graph->isEnabled() && transparency->isEnabled(),"top indicator can show speed graph and transparency");
    transparency->setValue(0);
    graph->click();
    pinnedPanel->click();
    autoFold->click();
    auto *organizer = part<QCheckBox>(prefs,"Design_organizer");
    auto *basketMode = part<QComboBox>(prefs,"DesignBasketMode");
    auto *basketKey=part<QKeySequenceEdit>(prefs,"DesignBasketShortcut");
    const auto primary=QKeySequence(Qt::SHIFT|Qt::Key_Space);
    const auto userKey=QKeySequence("Ctrl+Shift+K");
    require(basketKey->keySequence()==primary && basketKey->isEnabled(),"default basket chord");
    basketKey->setKeySequence(QKeySequence::Copy);
    require(basketKey->keySequence()==primary,"keep Copy bound to native action");
    basketKey->setKeySequence(userKey);
    require(basketKey->keySequence()==userKey,"user can reassign the basket");
    part<QToolButton>(prefs,"DesignBasketShortcutReset")->click();
    require(basketKey->keySequence()==primary,"restore shortcut independently");
    basketMode->setCurrentIndex(2);
    require(!basketKey->isEnabled(),"disabled basket prevents shortcut changes");
    basketMode->setCurrentIndex(0);
    require(organizer->isChecked() && basketMode->currentIndex()==0,"default file tools");
    basketMode->setCurrentIndex(1);
    organizer->click();
    part<QPushButton>(prefs,"DesignRestoreBar")->click();
    require(organizer->isChecked() && basketMode->currentIndex()==0,"restore organizer and basket");
    require(transparency->value()==5, "restore default transparency");
    require(position->currentIndex()==0 && graph->isChecked() && pinnedPanel->isChecked() && !autoFold->isChecked(),"restore toolbar resets transfer options");
    part<QPushButton>(prefs,"DesignUndo")->click();
    require(!organizer->isChecked() && basketMode->currentIndex()==1,"undo file tool reset");
    organizer->click();
    basketMode->setCurrentIndex(0);
    require(transparency->value()==0, "undo restores opaque background");
    require(position->currentIndex()==1 && !graph->isChecked() && !pinnedPanel->isChecked() && autoFold->isChecked(),"undo transfer options reset");
    pagesBar->setCurrentRow(1);

    auto *tools = part<QListWidget>(prefs,"DesignTools");
    require(tools->count()==13 && tools->item(8)->checkState()==Qt::Checked, "toolbar defaults");
    tools->item(8)->setCheckState(Qt::Unchecked);
    wait(180);
    require(!part<QToolButton>(window,"DolphinDesignButton")->isVisible(), "hide Design in live preview");
    part<QPushButton>(prefs,"DesignUndo")->click();
    wait(180);
    require(part<QToolButton>(window,"DolphinDesignButton")->isVisible(), "undo restores Design");
    auto *savedProfiles = part<QListWidget>(prefs,"DesignProfiles");
    const int countBefore = savedProfiles->count();
    part<QLineEdit>(prefs,"DesignProfileName")->setText("Navigation");
    part<QPushButton>(prefs,"DesignProfileCreate")->click();
    require(savedProfiles->count()==countBefore+1,"create profile");
    part<QLineEdit>(prefs,"DesignProfileName")->setText("navigation");
    part<QPushButton>(prefs,"DesignProfileCreate")->click();
    require(savedProfiles->count()==countBefore+1,"reject duplicate profile");
    part<QPushButton>(prefs,"DesignProfileRemove")->click();
    require(savedProfiles->count()==countBefore,"remove profile");
    part<QPushButton>(prefs,"DesignUndo")->click();
    require(savedProfiles->count()==countBefore+1,"undo removal");
    part<QPushButton>(prefs,"DesignRedo")->click();
    require(savedProfiles->count()==countBefore,"redo removal");
    auto *hero = part<QPushButton>(prefs,"DesignHero");
    require(hero->isVisible(), "live theme sample");
    // Returning to Appearance must not rely on the global Qt icon cache.
    pagesBar->setFocus();
    wait(200);
    const auto originalScene=hero->grab().toImage();
    require(!originalScene.isNull(),"hero rendered");
    const int originalCacheLimit=QPixmapCache::cacheLimit();
    pagesBar->setCurrentRow(0);
    QPixmapCache::clear();
    pagesBar->setCurrentRow(1);
    wait(210);
    require(hero->grab().toImage()==originalScene,"appearance survives global pixmap eviction");
    require(QPixmapCache::cacheLimit()==originalCacheLimit,"global cache budget unchanged");
    minimal->click();
    const auto minimalScene=hero->grab().toImage();
    require(minimal->isChecked() && !fluent->isChecked() && minimalScene!=originalScene,"Minimal repaints the live scene");
    classic->click();
    require(classic->isChecked() && !minimal->isChecked() && hero->grab().toImage()!=minimalScene,
            "Classic replaces Minimal in the live scene");
    part<QPushButton>(prefs,"DesignUndo")->click();
    require(minimal->isChecked() && hero->grab().toImage()==minimalScene,"undo restores Minimal");
    part<QPushButton>(prefs,"DesignUndo")->click();
    require(fluent->isChecked() && hero->grab().toImage()==originalScene,"undo restores Fluent");
    part<QPushButton>(prefs,"DesignColor_Mint")->click();
    wait(210);
    require(hero->grab().toImage()!=originalScene,"new accent repaints the cached preview");
    part<QPushButton>(prefs,"DesignUndo")->click();
    wait(210);
    require(hero->grab().toImage()==originalScene,"undo restores the original preview");
    for (int page : {2,1,3,1,4,1}) {
        pagesBar->setCurrentRow(page);
        wait(18);
    }
    wait(210);
    require(hero->isVisible() && hero->grab().toImage()==originalScene,"rapid navigation keeps the current preview");
    require(gridSize->minimum()==0 && gridSize->maximum()==7 && !gridSize->hasTracking(), "discrete zoom, one edit per drag");
    gridSize->setSliderDown(true);
    gridSize->setSliderPosition(7);
    require(gridValue->text()=="128 px" && gridSize->value()==0,"drag previews pixels before changing zoom");
    gridSize->setSliderPosition(5);
    gridSize->setSliderDown(false);
    require(gridValue->text()=="96 px" && gridSize->value()==5, "release applies the chosen size");
    part<QPushButton>(prefs,"DesignUndo")->click();
    require(gridSize->value()==0,"undo a whole grid size drag");
    part<QPushButton>(prefs,"DesignRedo")->click();
    minimal->click();
    folderPreviews->click();
    resetIcons->click();
    require(fluent->isChecked() && gridSize->value()==0 && folderPreviews->isChecked() && !resetIcons->isEnabled() &&
            fileSize->currentIndex()==1 && position->currentIndex()==1, "reset icons leaves unrelated settings alone");
    part<QPushButton>(prefs,"DesignUndo")->click();
    require(minimal->isChecked() && gridSize->value()==5 && !folderPreviews->isChecked() && resetIcons->isEnabled(),
            "single undo restores all three icon settings");
    hero->click();
    require(pagesBar->currentRow()==2,"customization shortcut");
    pagesBar->setCurrentRow(0);
    auto *computerChoice = part<QRadioButton>(prefs, "DesignStart_computer");
    auto *homeChoice = part<QRadioButton>(prefs, "DesignStart_home");
    auto *folderChoice = part<QRadioButton>(prefs, "DesignStart_folder");
    require(computerChoice->isVisible() && computerChoice->isChecked(), "default startup is This PC");
    homeChoice->click();
    require(homeChoice->isChecked() && !computerChoice->isChecked(), "exclusive startup choices");
    QTimer::singleShot(60, [] {
        auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        require(dialog, "local startup folder chooser");
        dialog->reject();
    });
    folderChoice->click();
    require(homeChoice->isChecked() && !folderChoice->isChecked(), "cancel folder chooser keeps the previous selection");
    const auto documents = QDir::homePath() + "/Documents";
    QTimer::singleShot(60, [documents] {
        auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        require(dialog, "choose custom startup folder");
        dialog->setDirectory(documents);
        static_cast<QDialog *>(dialog)->accept();
    });
    folderChoice->click();
    require(folderChoice->isChecked() && folderChoice->toolTip() == documents, "picked folder shown in settings");
    auto *motion = part<QComboBox>(prefs, "DesignMotionSpeed");
    require(motion->count() == 4 && motion->currentIndex() == 1, "old presets use balanced motion");
    auto *height = part<QSpinBox>(prefs, "DesignRowPadding");
    auto *increase = part<QPushButton>(prefs, "DesignIncrease");
    auto *decrease = part<QPushButton>(prefs, "DesignDecrease");
    require(!increase->autoRepeat() && !decrease->autoRepeat(), "one step per press");
    require(!decrease->isEnabled() && height->buttonSymbols() == QAbstractSpinBox::NoButtons,
            "no duplicate spin arrows or negative padding");
    increase->click();
    require(height->value() == 1 && decrease->isEnabled(), "increase row padding");
    height->setValue(12);
    require(!increase->isEnabled(), "upper limit disables increase");
    decrease->click();
    require(height->value() == 11 && increase->isEnabled(), "decrease row padding");
    height->setValue(0);
    motion->setCurrentIndex(0);
    pagesBar->setCurrentRow(4);
    auto *animations = part<QCheckBox>(prefs, "Design_animations");
    require(animations->isVisible() && !computerChoice->isVisible(), "features have their own settings page");
    const auto switches = prefs->findChildren<QCheckBox *>();
    require(!actionColors->isEnabled(),"color switch requires Fluent");
    require(switches.size()==39, "all settings switches are present");
    for (int row : {0,1,2,3,4,5,7}) {
        pagesBar->setCurrentRow(row);
        for (auto *feature : switches)
            if (feature->isVisible())
                require(feature->width()>=feature->fontMetrics().horizontalAdvance(feature->accessibleName())+66,
                        "switch has space for its label and control");
    }
    pagesBar->setCurrentRow(4);
    animations->click();
    pagesBar->setCurrentRow(0);
    require(!motion->isEnabled(), "master switch disables speed");
    QTimer::singleShot(60, [] {
        auto *picker = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
        require(picker, "accent color picker");
        picker->setCurrentColor(QColor("#26a187"));
        picker->accept();
    });
    part<QPushButton>(prefs, "DesignAccent")->click();
    prefs->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    wait(200);
    QFile saved(QDir::homePath() + "/.config/dolphin-design.json");
    require(saved.open(QIODevice::ReadOnly), "saved preferences");
    const auto json = QJsonDocument::fromJson(saved.readAll()).object();
    require(json.value("startupLocation") == documents, "startup folder saved locally");
    require(json.value("iconStyle")=="minimal" && json.value("gridIconSize").toInt()==96 &&
            json.value("folderPreviews")==QJsonValue(false), "store icon style, pixels and preview preference");
    auto *reopened = openDesignSettings(window);
    require(part<QRadioButton>(reopened,"DesignIcon_minimal")->isChecked() &&
            part<QSlider>(reopened,"DesignGridIconSize")->value()==5 &&
            !part<QCheckBox>(reopened,"Design_folderPreviews")->isChecked(),"icon settings persist");
    for (const auto key : {"quickActionColors","selectionBubble","clipboardFeedback","removalFeedback"}) {
        const auto id=QByteArray("Design_")+key;
        require(json.value(key)==QJsonValue(false) && !part<QCheckBox>(reopened,id.constData())->isChecked(),
                "selection options survive reopening");
    }
    auto *choice = part<QRadioButton>(reopened, "DesignStart_folder");
    require(choice->isChecked() && choice->toolTip() == documents, "custom startup folder survives reopening settings");
    require(part<QSlider>(reopened,"DesignTransferTransparency")->value()==0, "opaque panel persists");
    require(part<QComboBox>(reopened,"DesignTransferPosition")->currentIndex()==1 &&
            !part<QCheckBox>(reopened,"Design_transferGraph")->isChecked(), "transfer position and graph persist");
    auto *profileTabs = part<QListWidget>(reopened, "DesignPages");
    profileTabs->setCurrentRow(6);
    require(part<QPushButton>(reopened, "DesignExport")->isVisible(), "profile actions grouped together");
    const auto presetPath = QDir::homePath() + "/shared.json";
    const auto selectPreset = [presetPath] {
        auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        require(dialog, "preset picker");
        // The visible dialog keeps the focused filename editor's text when
        // selectFile() is called after showing it. Enter the absolute path.
        part<QLineEdit>(dialog, "fileNameEdit")->setText(presetPath);
        require(dialog->selectedFiles().value(0) == presetPath, "preset path in disposable home");
        static_cast<QDialog *>(dialog)->accept();
    };
    QTimer::singleShot(60, selectPreset);
    part<QPushButton>(reopened, "DesignExport")->click();
    QFile preset(presetPath);
    require(preset.open(QIODevice::ReadOnly), "export local preset");
    auto shared = QJsonDocument::fromJson(preset.readAll()).object();
    preset.close();
    require(shared.value("density") == "compact" && !shared.contains("startupLocation"),
            "shareable preset excludes startup folder");
    require(shared.take("fileSizeFormat") == "kilobytes", "file size preference in shared profile");
    require(shared.take("transferPinned")==QJsonValue(false) && shared.take("transferAutoFold")==QJsonValue(true),
            "pin and auto-fold saved in profile");
    require(shared.take("transferTransparency").toInt(-1)==0, "transfer transparency in profile");
    require(shared.take("transferPosition")=="top" && shared.take("transferGraph")==QJsonValue(false),
            "transfer options in shared profile");
    require(shared.take("iconStyle")=="minimal" && shared.take("gridIconSize").toInt()==96 &&
            shared.take("folderPreviews")==QJsonValue(false), "icon options in shared profile");
    for (const auto key : {"quickActionColors","selectionBubble","clipboardFeedback","removalFeedback"})
        require(shared.take(key)==QJsonValue(false),"selection options in shared profile");
    shared["startupLocation"] = "home";
    shared["density"] = "comfortable";
    require(preset.open(QIODevice::WriteOnly), "prepare external preset");
    preset.write(QJsonDocument(shared).toJson());
    preset.close();
    QTimer::singleShot(60, selectPreset);
    part<QPushButton>(reopened, "DesignImport")->click();
    require(part<QComboBox>(reopened, "DesignDensity")->currentIndex() == 2 && choice->isChecked() && choice->toolTip() == documents,
            "import affects appearance but cannot redirect startup");
    require(profileTabs->currentRow() == 0, "import returns to general settings");
    require(part<QComboBox>(reopened, "DesignFileSize")->currentIndex() == 0,
            "older profile without file size preference defaults to automatic");
    require(part<QSlider>(reopened,"DesignTransferTransparency")->value()==5, "old profiles default to light transparency");
    require(part<QCheckBox>(reopened,"Design_transferPinned")->isChecked() &&
            !part<QCheckBox>(reopened,"Design_transferAutoFold")->isChecked() &&
            part<QComboBox>(reopened,"DesignTransferPosition")->currentIndex()==0 &&
            part<QCheckBox>(reopened,"Design_transferGraph")->isChecked(), "older presets use transfer defaults");
    const auto defaultIcons = [reopened] {
        return part<QRadioButton>(reopened,"DesignIcon_fluent")->isChecked() &&
            part<QSlider>(reopened,"DesignGridIconSize")->value()==0 &&
            part<QCheckBox>(reopened,"Design_folderPreviews")->isChecked();
    };
    require(defaultIcons(),"older presets use Fluent and respect Dolphin zoom");
    for (const auto key : {"Design_quickActionColors","Design_selectionBubble","Design_clipboardFeedback","Design_removalFeedback"})
        require(part<QCheckBox>(reopened,key)->isChecked() && part<QCheckBox>(reopened,key)->isEnabled(),
                "older presets enable selection options");
    part<QRadioButton>(reopened,"DesignIcon_classic")->click();
    part<QSlider>(reopened,"DesignGridIconSize")->setValue(2);
    part<QCheckBox>(reopened,"Design_folderPreviews")->click();
    auto *dolphinStart = part<QRadioButton>(reopened, "DesignStart_dolphin");
    dolphinStart->click();
    require(dolphinStart->isChecked(), "can use native startup settings");
    profileTabs->setCurrentRow(6);
    part<QPushButton>(reopened, "DesignDefaults")->click();
    require(profileTabs->currentRow() == 0 && part<QRadioButton>(reopened, "DesignStart_computer")->isChecked(),
            "defaults reset startup and show the result");
    require(defaultIcons(),"restore defaults resets all icon options");
    reopened->reject();
    wait();
    saved.close();
    require(saved.open(QIODevice::ReadOnly), "reopen settings file after cancellation");
    require(QJsonDocument::fromJson(saved.readAll()).object() == json, "cancel settings preserves startup folder");
    require(json.value("motionSpeed") == "fast", "motion preset persisted");
    require(!json.value("animations").toBool(true) && toolbar->height() == compact, "apply compact preset");
    require(json.value("accent").toString() == "#26a187" &&
            qApp->palette().color(QPalette::Accent) == QColor("#26a187"), "accent applied to Dolphin");
    saved.close();
    auto dismissWarning=[] {
        auto *alert=qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        require(alert && alert->icon()==QMessageBox::Warning, "settings problem reported");
        alert->accept();
    };
    auto *staleDialog=openDesignSettings(window);
    auto external=json;
    external["startupLocation"]="home";
    require(saved.open(QIODevice::WriteOnly | QIODevice::Truncate), "simulate another window saving");
    saved.write(QJsonDocument(external).toJson());
    saved.close();
    QTimer::singleShot(60,dismissWarning);
    staleDialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    require(staleDialog->isVisible() && saved.open(QIODevice::ReadOnly) &&
            QJsonDocument::fromJson(saved.readAll()).object()==external, "parallel edit preserved");
    saved.close();
    staleDialog->reject();
    require(saved.open(QIODevice::WriteOnly | QIODevice::Truncate), "restore test preferences");
    saved.write(QJsonDocument(json).toJson());
    saved.close();
    wait();
    auto *folderMenu = part<QMenu>(window, "DolphinFolderColors");
    folderMenu->aboutToShow();
    require(folderMenu->actions().size() > 8, "folder swatches");
    QFile colors(QDir::homePath() + "/.config/dolphin-folder-colors.json");
    const auto folderKey = QDir::homePath();
    const auto emblemKey = "emblem:"+folderKey;
    const auto openDesigner = [&] {
        folderMenu->actions().at(1)->trigger();
        auto *editor = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        require(editor && editor->isVisible() && editor->parentWidget()==window &&
                editor->objectName()=="DolphinFolderDesigner","folder customization opens from the color menu");
        return editor;
    };
    const auto readAppearance = [&] {
        require(colors.open(QIODevice::ReadOnly),"read folder appearance");
        const auto data=QJsonDocument::fromJson(colors.readAll());
        colors.close();
        require(data.isObject(),"valid folder settings after editing");
        return data.object();
    };
    const auto initialAppearance=readAppearance();
    {
        auto *editor=openDesigner();
        auto *preview=part<QLabel>(editor,"DolphinFolderPreview");
        const auto initialIcon=preview->pixmap().toImage();
        part<QRadioButton>(editor,"DolphinFolderColor-2")->click();
        const auto tintedIcon=preview->pixmap().toImage();
        part<QRadioButton>(editor,"DolphinFolderEmblem-star")->click();
        require(!initialIcon.isNull() && tintedIcon!=initialIcon && preview->pixmap().toImage()!=tintedIcon,
                "folder preview reflects color and emblem independently");
        part<QPushButton>(editor,"DolphinFolderCancel")->click();
        wait(40);
        require(readAppearance()==initialAppearance,"cancel leaves saved folder appearances intact");
    }
    {
        auto *editor=openDesigner();
        require(part<QRadioButton>(editor,"DolphinFolderColor-0")->isChecked() &&
                part<QRadioButton>(editor,"DolphinFolderEmblem-none")->isChecked(),"cancel leaves folder icon unchanged");
        part<QRadioButton>(editor,"DolphinFolderColor-2")->click();
        part<QRadioButton>(editor,"DolphinFolderEmblem-star")->click();
        part<QPushButton>(editor,"DolphinFolderApply")->click();
        wait(40);
        const auto data=readAppearance();
        require(data.value(folderKey)=="#35b8ac" && data.value(emblemKey)=="star","apply folder color and emblem");
    }
    {
        auto *editor=openDesigner();
        require(part<QRadioButton>(editor,"DolphinFolderColor-2")->isChecked() &&
                part<QRadioButton>(editor,"DolphinFolderEmblem-star")->isChecked(),"folder appearance survives reopening");
        part<QPushButton>(editor,"DolphinFolderReset")->click();
        require(part<QRadioButton>(editor,"DolphinFolderColor-0")->isChecked() &&
                part<QRadioButton>(editor,"DolphinFolderEmblem-none")->isChecked() &&
                readAppearance().value(emblemKey)=="star","reset remains a preview until applied");
        part<QPushButton>(editor,"DolphinFolderApply")->click();
        wait(40);
        const auto data=readAppearance();
        require(data==initialAppearance,"reset clears the chosen folder color and emblem only");
    }
    folderMenu->actions().at(3)->trigger();
    wait();
    require(colors.open(QIODevice::ReadOnly) && QJsonDocument::fromJson(colors.readAll()).object().contains(QDir::homePath()),
            "folder color stored outside folder");
    colors.seek(0);
    const auto oldColors=colors.readAll();
    colors.close();
    require(colors.open(QIODevice::WriteOnly | QIODevice::Truncate),"simulate interrupted color file");
    colors.write("{");
    colors.close();
    QTimer::singleShot(60,dismissWarning);
    folderMenu->actions().at(4)->trigger();
    require(colors.open(QIODevice::ReadOnly) && colors.readAll()=="{", "damaged folder colors not overwritten");
    colors.close();
    require(colors.open(QIODevice::WriteOnly | QIODevice::Truncate),"restore color fixture");
    colors.write(oldColors);
    colors.close();

    auto *search = part<QLineEdit>(window, "DolphinSearchInput");
    testFinderFlow(window);
    search->setText("Demo");
    search->returnPressed();
    auto *results = part<QListView>(window, "DolphinSearchResults");
    until([&] { return results->isVisible() && results->model()->rowCount() == 4; }, "real local search");
    wait(180);
    window->activateWindow();
    results->setFocus();
    wait();
    auto *rows = results->selectionModel();
    auto *view = pages->currentWidget()->findChild<QWidget *>("dolphin_view");
    for (auto *candidate : pages->currentWidget()->findChildren<QWidget *>())
        if (candidate->inherits("DolphinView"))
            view = candidate;
    const auto count = reinterpret_cast<int (*)(const void *)>(dlsym(RTLD_DEFAULT, "_ZNK11DolphinView18selectedItemsCountEv"));
    require(view && count, "native selection API");
    key(results, Qt::Key_A, Qt::ControlModifier);
    require(count(view) == 4, "Ctrl+A immediately reaches native selection");
    wait(650); // catch a delayed native search taking focus or resetting the result model
    require(results->hasFocus(), "results retain focus after native search debounce");
    require(rows->selectedIndexes().size() == 4 && count(view) == 4, "Ctrl+A mirrors visible URLs");
    auto *batch = part<QWidget>(window, "DolphinBatchBar");
    require(!batch->isVisible(),"hidden selection bubble also stays hidden in search");
    auto *selectionDialog=openDesignSettings(window);
    part<QCheckBox>(selectionDialog,"Design_selectionBubble")->click();
    part<QCheckBox>(selectionDialog,"Design_clipboardFeedback")->click();
    selectionDialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    until([&] { return batch->isVisible(); }, "show multi-selection controls in search");
    require(!batch->graphicsEffect(), "no transition when animations disabled");
    checkBatchOverlay(batch, results->viewport());
    part<QToolButton>(batch, "DolphinBatchCopy")->click();
    wait();
    require(QApplication::clipboard()->mimeData() && QApplication::clipboard()->mimeData()->urls().size() == 4,
            "batch bar uses the native clipboard");
    until([&]{return batch->findChild<QLabel *>()->accessibleName()=="4 copied";},
          "search result clipboard feedback");
    part<QToolButton>(batch, "DolphinBatchClear")->click();
    until([&] { return !batch->isVisible() && count(view) == 0 && !rows->hasSelection(); }, "clear both selections");
    results->setFocus();
    key(results, Qt::Key_A, Qt::ControlModifier);
    until([&] { return batch->isVisible() && count(view) == 4; }, "restore batch selection");
    auto clipboardAction = [window](const char *name) -> QAction * {
        for (auto *button : window->findChildren<QToolButton *>("DolphinClipboard")) {
            if (button->defaultAction() && button->defaultAction()->objectName() == QLatin1String(name))
                return button->defaultAction();
        }
        require(false, name);
        return nullptr;
    };
    auto *copy = clipboardAction("edit_copy");
    require(copy->isEnabled(), "copy enabled");
    copy->trigger();
    wait();
    require(QApplication::clipboard()->mimeData() && QApplication::clipboard()->mimeData()->urls().size() == 4, "native batch copy");
    QComboBox *type = nullptr;
    for (auto *combo : results->parentWidget()->findChildren<QComboBox *>())
        if (combo->findText("PDF") >= 0)
            type = combo;
    require(type, "type filter");
    for (int i = 0; i < 4; ++i) {
        const auto row = results->model()->index(i, 0);
        if (row.data().toString().endsWith(".txt")) {
            rows->setCurrentIndex(row, QItemSelectionModel::ClearAndSelect);
            break;
        }
    }
    require(count(view) == 1, "one text file selected");
    until([&] {
        return batch->isVisible() && batch->isEnabled() &&
            batch->findChild<QLabel *>()->text().contains(".txt") &&
            part<QToolButton>(batch,"DolphinBatchBasket")->isVisible();
    }, "new search selection keeps its own name and basket after copying four results");
    // Keep an action from the old result set while a different filter is applied.
    results->customContextMenuRequested(results->visualRect(rows->currentIndex()).center());
    wait();
    QPointer<QMenu> pending = part<QMenu>(results, "DolphinSearchMenu");
    QPointer<QAction> oldPath = part<QAction>(pending, "DolphinCopyResultPath");
    type->setCurrentIndex(type->findText("PDF"));
    wait(250);
    require(results->model()->rowCount() == 1 && count(view) == 0 && !rows->hasSelection(),
            "filter clears invisible native selection");
    if (oldPath)
        oldPath->trigger();
    if (pending)
        pending->close();
    require(QApplication::clipboard()->mimeData()->urls().size() == 4, "stale result action leaves clipboard alone");
    window->activateWindow();
    results->setFocus();
    wait();
    key(results, Qt::Key_A, Qt::ControlModifier);
    wait(200);
    require(count(view) == 1, "filtered Ctrl+A only selects PDF");
    results->setFocus();
    wait();
    key(results, Qt::Key_Space, Qt::ShiftModifier);
    auto *resultBadge=part<QAbstractButton>(window,"DolphinBasketBadge");
    until([&]{return resultBadge->property("basketCount").toInt()==1;},"basket shortcut from filtered results");
    require(!window->findChild<QDialog *>("DolphinQuickLook"),"no floating preview from search");
    search->setFocus();
    key(search, Qt::Key_Escape);
    until([&] { return !results->isVisible(); }, "Escape leaves search");
    window->resize(580, 650);
    wait();
    auto *rail = part<QToolButton>(window, "DolphinComputerRail");
    rail->click();
    wait(300);
    auto *paste = clipboardAction("edit_paste");
    require(!paste->isEnabled() && !copy->isEnabled(), "This PC blocks Paste and Copy");
    paste->setEnabled(true);
    require(!paste->isEnabled(), "clipboard change cannot enable Paste on This PC");
    testComputer(window, toolbar);
    const auto usb = qEnvironmentVariable("DOLPHIN_QA_USB");
    if (!usb.isEmpty()) {
        const auto target = QUrl::fromLocalFile(usb);
        until([&] {
            int matches = 0;
            bool available = false;
            for (auto *card : window->findChildren<QPushButton *>("DolphinComputerCard"))
                if (card->isVisible() && card->property("driveUrl").toUrl() == target &&
                        card->property("driveKind").toString() == "removable") {
                    ++matches;
                    available = card->findChild<QWidget *>("DolphinComputerFree");
                }
            return matches == 1 && available;
        }, "mounted USB device listed once as removable");
    }
    testOnyx(window, pages, toolbar);
    pages->setCurrentIndex(1);
    wait(300);
    require(!part<QWidget>(window, "DolphinComputerView")->isVisible(), "leave This PC");
    for (const auto *name : {"DolphinComputerFilter", "DolphinComputerGrid", "DolphinComputerList",
                             "DolphinComputerSort", "DolphinComputerTotal"})
        require(!part<QWidget>(window, name)->isVisible(), "This PC controls hidden in normal folder");
    require(toolbar->isVisible() && search->isEnabled(), "file commands and search restored in folder");
    for (auto *button : toolbar->findChildren<QToolButton *>("DolphinClipboard")) {
        const auto id = button->defaultAction()->objectName();
        if (id == "renamefile" || id == "movetotrash")
            require(!button->isVisible(), "Graphite hides Onyx-only edit buttons");
    }
    require(paste->isEnabled(), "Paste restored in normal folder");
    finish();
}

void startTest()
{
    const auto home = qEnvironmentVariable("DOLPHIN_DESIGN_QA");
    if (home.isEmpty() || QDir::homePath() != home || !QFileInfo(home).fileName().startsWith("dolphin-design-qa-")
        || qEnvironmentVariable("QT_QPA_PLATFORM") != "offscreen" || qEnvironmentVariable("XDG_RUNTIME_DIR") != home)
        return;
    if (qEnvironmentVariableIsSet("DOLPHIN_QA_WINDOW") || qEnvironmentVariableIsSet("DOLPHIN_QA_DAV")) {
        QTimer::singleShot(850, &run);
        return;
    }
    QTimer::singleShot(0, [] {
        QPdfWriter writer(QDir::homePath() + "/Documents/Demo D.pdf");
        QPainter painter(&writer);
        painter.drawText(120, 420, "Demo PDF");
        writer.newPage();
        painter.drawText(120, 420, "Second page");
        painter.end();
        QTimer::singleShot(850, &run);
    });
}
}
Q_COREAPP_STARTUP_FUNCTION(startTest)
