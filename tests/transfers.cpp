// Loaded in a dedicated offscreen process only. No desktop or real files.
#include <KIO/CopyJob>
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QClipboard>
#include <QMimeData>
#include <QToolButton>
#include <QElapsedTimer>
#include <QFile>
#include <QKeyEvent>
#include <QLabel>
#include <QMainWindow>
#include <QPointer>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QUrl>
#include <cstdio>
#include <cstdlib>

namespace {
void require(bool ok, const char *description)
{
    std::fprintf(stderr, "%s: %s\n", ok ? "OK" : "FAILED", description);
    if (!ok) std::_Exit(10);
}

template<class Check> void until(Check check, const char *description)
{
    QElapsedTimer timer;
    timer.start();
    while (!check() && timer.elapsed()<4500) {
        QEventLoop loop;
        QTimer::singleShot(30,&loop,&QEventLoop::quit);
        loop.exec();
    }
    require(check(),description);
}

void click(QObject *parent, const char *name)
{
    auto *button=parent ? parent->findChild<QAbstractButton *>(QString::fromLatin1(name)) : nullptr;
    require(button && button->isVisible() && button->isEnabled(),name);
    button->click();
}

void run()
{
    QMainWindow *window=nullptr;
    for (auto *w : QApplication::topLevelWidgets())
        if (w->inherits("DolphinMainWindow") && w->isVisible()) window=qobject_cast<QMainWindow *>(w);
    require(window && window->property("dolphinLayoutAttached").toBool(),"layout attached to QA window");
    window->resize(986,720);

    const auto home=QDir::homePath();
    const auto target=QUrl::fromLocalFile(home+"/Destination");
    auto source=[&](QString name) {return QUrl::fromLocalFile(home+"/Source/"+name);};
    auto badge=[&] {return window->findChild<QAbstractButton *>("DolphinTransferBadge");};
    auto panel=[&] {return window->findChild<QWidget *>("DolphinTransferPanel");};
    auto row=[&](QString name) -> QWidget * {
        if (auto *p=panel())
            for (auto *w : p->findChildren<QWidget *>("DolphinTransferRow"))
                if (w->property("sourceName").toString()==name && w->isVisible()) return w;
        return nullptr;
    };
    auto state=[&](QString name) {
        if (auto *w=row(name)) return w->property("state").toString();
        return QString();
    };
    auto askStop=[&](QString name,bool moving=false) {
        auto *item=row(name);
        const bool fr=qEnvironmentVariable("DOLPHIN_DESIGN_LANGUAGE")=="fr";
        const auto prompt=moving?(fr?"Arrêter le déplacement ?":"Stop this move?"):(fr?"Arrêter la copie ?":"Stop this copy?");
        click(item,"DolphinTransferStop");
        auto *question=item->findChild<QLabel *>("DolphinTransferQuestion");
        auto *keep=item->findChild<QAbstractButton *>("DolphinTransferContinue");
        auto *stop=item->findChild<QAbstractButton *>("DolphinTransferConfirm");
        require(question && question->isVisible() && question->text()==QString::fromUtf8(prompt),
                "confirmation identifies the operation");
        require(keep && stop && keep->isVisible() && stop->isVisible() &&
                keep->text()==QString::fromUtf8(fr?"Continuer":"Continue") &&
                stop->text()==QString::fromUtf8(fr?"Arrêter":"Stop") &&
                !stop->hasFocus(),"explicit choices without destructive autofocus");
        require(item->rect().contains(keep->geometry()) && item->rect().contains(stop->geometry()) &&
                keep->width()>keep->fontMetrics().horizontalAdvance(keep->text()) &&
                stop->width()>stop->fontMetrics().horizontalAdvance(stop->text()) &&
                !keep->geometry().intersects(stop->geometry()) &&
                !question->geometry().intersects(keep->geometry()) &&
                !question->geometry().intersects(stop->geometry()),"no clipped or overlapping stop actions");
    };
    const auto active=[&](int count) {
        return badge() && badge()->property("transferCount").toInt()==count;
    };
    auto history=[&] {
        if (!panel() || !panel()->isVisible()) {
            auto *action=window->findChild<QAction *>("DolphinTransferHistory");
            require(action && action->isEnabled(),"transfer history accessible");
            action->trigger();
        }
        until([&]{return panel() && panel()->isVisible();},"transfer list open");
    };

    // Use Dolphin's actual paste action and the offscreen platform's private clipboard.
    auto *data=new QMimeData;
    data->setUrls({source("Paste.txt")});
    QApplication::clipboard()->setMimeData(data);
    auto *paste=window->findChild<QAction *>("edit_paste");
    if (!paste) {
        for (auto *button : window->findChildren<QToolButton *>())
            if (button->defaultAction() && button->defaultAction()->objectName()=="edit_paste")
                paste=button->defaultAction();
    }
    until([&]{return paste && paste->isEnabled();},"paste action enabled");
    paste->trigger();
    until([&]{return QFileInfo::exists(home+"/Destination/Paste.txt") && badge() && badge()->isVisible();},
          "native clipboard paste tracked");
    history();
    until([&]{return state("Paste.txt")=="done";},"native paste completed");
    click(window,"DolphinTransferBadge");
    until([&]{return !panel()->isVisible();},"fold after paste");
    // Starting the jobs suspended keeps even tiny tmpfs transfers observable.
    auto copy=[&](QString name) {
        auto *job=KIO::copy(source(name),target);
        require(job->suspend(),"suspend before first event loop turn");
        return QPointer<KIO::CopyJob>(job);
    };
    auto first=copy("Copy.txt");
    auto album=copy("Album");
    until([&]{return active(2) && badge()->isVisible();},"two real KIO jobs counted once");
    require(badge()->mapTo(window,badge()->rect().center()).y()>window->height()/2,
            "indicator starts at the bottom");
    click(window,"DolphinTransferBadge");
    until([&]{return state("Album")=="paused" && state("Copy.txt")=="paused";},"both paused transfers listed");
    askStop("Copy.txt");
    askStop("Album");
    require(!row("Copy.txt")->findChild<QAbstractButton *>("DolphinTransferConfirm")->isVisible(),
            "only one confirmation visible across concurrent jobs");
    click(window,"DolphinTransferBadge");
    until([&]{return !panel() || !panel()->isVisible();},"transfer panel folds");
    require(first && album && first->isSuspended() && album->isSuspended(),"closing panel leaves jobs untouched");
    click(window,"DolphinTransferBadge");
    until([&]{return row("Album") && row("Copy.txt");},"reopen transfer panel");
    require(row("Album")->findChild<QAbstractButton *>("DolphinTransferStop")->isVisible(),
            "folding discards pending confirmation");
    click(panel(),"DolphinTransferBatch");
    until([&]{return !first && !album && active(0);},"copy and recursive copy complete");
    history();
    until([&]{return state("Copy.txt")=="done" && state("Album")=="done";},"completed jobs in history");

    auto cancel=copy("Cancel.txt");
    until([&]{return active(1);},"new job after completion");
    history();
    until([&]{return state("Cancel.txt")=="paused";},"cancel test job visible");
    askStop("Cancel.txt");
    click(row("Cancel.txt"),"DolphinTransferContinue");
    require(cancel && cancel->isSuspended(),"continue preserves a paused job");
    askStop("Cancel.txt");
    require(cancel && cancel->isSuspended(),"no action before confirmation");
    click(row("Cancel.txt"),"DolphinTransferConfirm");
    // KJob posts its deferred delete on this loop before the next nested wait.
    QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    until([&]{return !cancel && active(0);},"confirmed cancellation");
    history();
    until([&]{return state("Cancel.txt")=="cancelled";},"cancellation distinct from completion");

    QPointer<KIO::CopyJob> move=KIO::move(source("Move.txt"),target);
    require(move->suspend(),"suspend move");
    until([&]{return active(1);},"move counted");
    history();
    until([&]{return state("Move.txt")=="paused";},"paused move shown");
    askStop("Move.txt",true);
    QKeyEvent escape(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
    QCoreApplication::sendEvent(row("Move.txt"),&escape);
    require(move && move->isSuspended() && panel()->isVisible() &&
            !row("Move.txt")->findChild<QAbstractButton *>("DolphinTransferConfirm")->isVisible(),
            "escape closes only the confirmation and leaves the move intact");
    click(row("Move.txt"),"DolphinTransferPause");
    until([&]{return !move && active(0);},"individual resume finishes move");
    history();
    until([&]{return state("Move.txt")=="done";},"move completed");
    auto *area=panel()->findChild<QScrollArea *>();
    require(area,"transfer list scroll area");
    auto *scroll=area->verticalScrollBar();
    until([&]{return scroll->maximum()>0;},"long transfer list scrolls");
    scroll->setValue(scroll->maximum());

    auto *missing=KIO::copy(source("Missing.txt"),target);
    missing->setUiDelegate(nullptr);
    // A native KIO progress window can take focus and fold the transfer
    // panel. Check the badge independently, then inspect the visible list.
    until([&]{return active(0) && badge()->isVisible() && badge()->property("transferFailures").toInt()==1;},
          "missing source recorded on badge");
    auto *historyAction=window->findChild<QAction *>("DolphinTransferHistory");
    require(historyAction && historyAction->isEnabled(),"history available after a failure");
    historyAction->trigger();
    until([&]{return state("Missing.txt")=="failed";},"failed transfer stays separate");
    auto visibleFailure=[&] {
        auto *w=row("Missing.txt");
        return w && scroll->value()==0 && area->viewport()->rect().contains(
            w->mapTo(area->viewport(),w->rect().center()));
    };
    until(visibleFailure,"new failure visible above older results");
    // More successes than the history limit must not hide an unresolved error.
    for (int i=0;i<14;++i) {
        const auto dest=home+"/Destination/Extra-"+QString::number(i)+".txt";
        QPointer<KIO::CopyJob> next=KIO::copyAs(source("Copy.txt"),QUrl::fromLocalFile(dest));
        next->setUiDelegate(nullptr);
        until([&]{return !next && QFile::exists(dest);},"subsequent copy completed");
    }
    // Without Plasma's notification service a native KIO progress window can
    // deactivate Dolphin. A folded panel must retain the error on its badge.
    until([&]{return active(0) && badge()->isVisible() && badge()->property("transferFailures").toInt()==1;},
          "a later success does not erase the alert");
    // Let native progress windows close, then inspect only visible rows.
    // Widgets from a previous fold may still await deferred deletion.
    QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    auto *entry=window->findChild<QAction *>("DolphinTransferHistory");
    require(entry && entry->isEnabled(),"history available after later success");
    entry->trigger();
    until([&]{
        int count=0;
        for (auto *w:panel()->findChildren<QWidget *>("DolphinTransferRow"))
            if (w->isVisible()) ++count;
        return count==12 && visibleFailure() && !row("Move.txt") && !row("Cancel.txt");
    },"bounded history keeps the unresolved error first");
    scroll->setValue(scroll->maximum());
    click(window,"DolphinTransferBadge");
    click(window,"DolphinTransferBadge");
    until(visibleFailure,"reopen at unresolved failures");
    click(panel(),"DolphinTransferClear");
    until([&]{return !row("Copy.txt");},"clear completed rows");
    require(visibleFailure(),"clear finished preserves failures");
    click(row("Missing.txt"),"DolphinTransferStop");
    until([&]{return !panel()->isVisible() && !badge()->isVisible()
                     && !window->findChild<QAction *>("DolphinTransferHistory")->isEnabled();},
          "dismiss last error closes empty history");
    QFile success(home+"/.success");
    require(success.open(QIODevice::WriteOnly),"test complete");
    success.close();
    QCoreApplication::exit(0);
}

void startTest()
{
    const auto home=qEnvironmentVariable("DOLPHIN_TRANSFERS_QA");
    if (home.isEmpty() || QDir::homePath()!=home || !QFileInfo(home).fileName().startsWith("dolphin-transfers-qa-")
        || qEnvironmentVariable("QT_QPA_PLATFORM")!="offscreen" || qEnvironmentVariable("XDG_RUNTIME_DIR")!=home)
        return;
    QTimer::singleShot(850,&run);
}
}
Q_COREAPP_STARTUP_FUNCTION(startTest)
