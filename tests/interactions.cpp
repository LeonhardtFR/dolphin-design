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
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLayout>
#include <QListView>
#include <QMainWindow>
#include <QTreeWidget>
#include <QMouseEvent>
#include <QVariantAnimation>
#include <QMap>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QPdfWriter>
#include <QPointer>
#include <QPushButton>
#include <QTabWidget>
#include <QStyle>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <dlfcn.h>
#include <cstdio>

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
    const bool animated = enabled && tree->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, tree) > 0;
    require((hover->state() == QAbstractAnimation::Running) == animated, "tree respects motion preference");
    require((glow->state() == QAbstractAnimation::Running) == animated, "linked card respects motion preference");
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
    require((headingHover->state() == QAbstractAnimation::Running) == animated, "heading respects motion preference");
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

void testExplorer11(QMainWindow *window, QTabWidget *pages, QToolBar *commands)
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
    part<QAction>(window, "DolphinDesignPreferences")->trigger();
    auto *prefs = part<QDialog>(window, "DolphinDesignSettings");
    part<QComboBox>(prefs, "DesignDensity")->setCurrentIndex(0);
    part<QCheckBox>(prefs, "Design_animations")->setChecked(true);
    prefs->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
    wait(200);
    require(graphite(), "Graphite starts with two header rows on This PC");
    selectTheme("DolphinExplorer11");
    until([&] { return commands->isVisible() && navigation->isAncestorOf(filter) && filter->isVisible(); },
          "Explorer 11 moves the drive filter into navigation without changing tabs");

    const auto rect = [window](QWidget *widget) { return QRect(widget->mapTo(window, QPoint()), widget->size()); };
    const auto header = [&](QLineEdit *field) {
        wait(150); // allow QMainWindow to lay out all three toolbars after the switch
        require(tabs->isVisible() && navigation->isVisible() && commands->isVisible() &&
                rect(tabs).bottom() < rect(navigation).top() && rect(navigation).bottom() < rect(commands).top(),
                "Explorer 11 has three separate header rows");
        require(field->isVisible() && field->isEnabled() && rect(navigation).contains(rect(field)),
                "search field stays in the navigation row");
        for (auto *button : {sort, appearance})
            require(button->isVisible() && button->isEnabled() && button->menu() &&
                    rect(commands).contains(rect(button)), "Sort and View available in the command row");
        return QList<QRect>{rect(tabs), rect(navigation), rect(commands), rect(field), rect(sort), rect(appearance)};
    };
    testDriveMotion(window, page, filter, true);
    const auto driveHeader = header(filter);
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
    until([&] { return computerCards(page).size() == 3; }, "Explorer 11 filters the saved test drives");
    require(sort->menu()->actions().size() == 3, "Sort targets drives");
    sort->menu()->actions().at(2)->trigger();
    const QStringList reversed{"QAStorage Gamma", "QAStorage Beta", "QAStorage Alpha"};
    until([&] { return computerCards(page).values() == reversed; }, "Explorer 11 sorts filtered drives");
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
    until([&] { return !page->isVisible() && search->isVisible() && !filter->isVisible(); }, "Explorer 11 Documents");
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
                item->size() == create->size(), "all Explorer menu icons use one compact button size");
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
        part<QAction>(window, "DolphinDesignPreferences")->trigger();
        auto *dialog = part<QDialog>(window, "DolphinDesignSettings");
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
        require(header(filter) == sharedHeader, "same controls after switching color scheme");
    }
    setShared(false);
    until(graphite, "return to original Graphite header");
    window->resize(580, 650);
    wait();
}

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

    part<QAction>(window, "DolphinDesignPreferences")->trigger();
    wait();
    auto *prefs = part<QDialog>(window, "DolphinDesignSettings");
    part<QComboBox>(prefs, "DesignDensity")->setCurrentIndex(1);
    part<QCheckBox>(prefs, "Design_animations")->setChecked(false);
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
    require(!json.value("animations").toBool(true) && toolbar->height() == compact, "apply compact preset");
    require(json.value("accent").toString() == "#26a187" &&
            qApp->palette().color(QPalette::Accent) == QColor("#26a187"), "accent applied to Dolphin");
    auto *folderMenu = part<QMenu>(window, "DolphinFolderColors");
    folderMenu->aboutToShow();
    require(folderMenu->actions().size() > 8, "folder swatches");
    folderMenu->actions().at(1)->trigger();
    wait();
    QFile colors(QDir::homePath() + "/.config/dolphin-folder-colors.json");
    require(colors.open(QIODevice::ReadOnly) && QJsonDocument::fromJson(colors.readAll()).object().contains(QDir::homePath()),
            "folder color stored outside folder");

    auto *search = part<QLineEdit>(window, "DolphinSearchInput");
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
    key(results, Qt::Key_Space);
    wait(250);
    auto *preview = part<QDialog>(window, "DolphinQuickLook");
    require(preview->isVisible() && part<QWidget>(preview, "DolphinPdfView")->isVisible(), "floating PDF");
    key(preview, Qt::Key_Escape);
    wait();
    require(!window->findChild<QDialog *>("DolphinQuickLook"), "Escape dismisses preview");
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
    testExplorer11(window, pages, toolbar);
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
            require(!button->isVisible(), "Graphite hides Explorer-only edit buttons");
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
