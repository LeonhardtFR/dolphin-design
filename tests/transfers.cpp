// Loaded in a dedicated offscreen process only. No desktop or real files.
#include <KIO/CopyJob>
#include <KProtocolInfo>
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QClipboard>
#include <QMimeData>
#include <QImage>
#include <QMouseEvent>
#include <QJsonDocument>
#include <QJsonObject>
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
    auto wait=[](int ms){
        QEventLoop loop;
        QTimer::singleShot(ms,&loop,&QEventLoop::quit);
        loop.exec();
    };
    auto pin=[&]{return panel()->findChild<QAbstractButton *>("DolphinTransferPin");};
    auto outside=[&] {
        auto point=QPoint(58,83);
        require(!panel()->rect().contains(panel()->mapFrom(window,point)),"test point outside panel");
        QMouseEvent press(QEvent::MouseButtonPress,point,window->mapToGlobal(point),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease,point,window->mapToGlobal(point),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(window,&press);
        QApplication::sendEvent(window,&release);
    };
    auto deactivate=[&]{
        // A standalone KDE progress widget can own focus on a minimal
        // desktop. Switch between two real windows in the isolated process.
        window->activateWindow();
        until([&]{return window->isActiveWindow();},"activate Dolphin before switching");
        QWidget other;
        other.show();
        other.activateWindow();
        until([&]{return other.isActiveWindow() && !panel()->isVisible();},"switch to another window");
        other.close();
        window->activateWindow();
        until([&]{return window->isActiveWindow();},"return focus to Dolphin");
    };
    const bool fr=qEnvironmentVariable("DOLPHIN_DESIGN_LANGUAGE")=="fr";
    const auto idleName=QString::fromUtf8(fr?"Aucun transfert":"No transfers");
    const auto preference=qEnvironmentVariable("DOLPHIN_TRANSFERS_PREFERENCE");
    auto checkSurface=[&](int transparency) {
        // Render just the panel on a clear canvas to measure the fill before
        // compositing it over the file view, independently of the theme.
        QImage layer(panel()->size(),QImage::Format_ARGB32_Premultiplied);
        layer.fill(Qt::transparent);
        panel()->render(&layer,QPoint(),QRegion(),QWidget::RenderFlags{});
        const int expected=qRound(255*(100-transparency)/100.);
        const auto actual=qAlpha(layer.pixel(8,40));
        require(qAbs(actual-expected)<=1,"transfer surface respects the chosen transparency");
        bool solid=false;
        for (int y=12;y<38 && !solid;++y)
            for (int x=42;x<160 && !solid;++x)
                solid=qAlpha(layer.pixel(x,y))==255;
        require(solid,"transfer title stays opaque");
    };
    if (preference=="archive") {
        auto entry=source("Sample.zip/Entry.txt");
        entry.setScheme("zip");
        const auto extractLabel=QString::fromUtf8(fr?"Extraction":"Extracting");
        for (const bool extracting : {false,true}) {
            if (extracting && !KProtocolInfo::isKnownProtocol(entry)) {
                std::fprintf(stderr,"SKIP: KIO zip worker not installed\n");
                break;
            }
            const auto url=extracting?entry:source("Sample.zip");
            auto job=QPointer<KIO::CopyJob>(KIO::copy(url,target));
            job->setUiDelegate(nullptr);
            require(job->suspend(),"suspend archive operation");
            until([&]{return active(1) && badge()->isVisible();},"one archive job registered");
            require(!panel()->isVisible() && badge()->accessibleName().contains(extractLabel)==extracting,
                    "badge distinguishes extracting an entry from copying the archive");
            click(window,"DolphinTransferBadge");
            until([&]{return state(url.fileName())=="paused";},"archive operation in popover");
            require(row(url.fileName())->accessibleName().startsWith("Extraction · ")==extracting,
                    "only extracted entries have an extraction label");
            require(job && job->resume(),"resume archive operation");
            until([&]{return !job && active(0) && state(url.fileName())=="done";},"archive operation completed");
            click(window,"DolphinTransferBadge");
            until([&]{return !panel()->isVisible();},"archive details close on demand");
            if (extracting) {
                QFile result(home+"/Destination/Entry.txt");
                require(result.open(QIODevice::ReadOnly) && result.readAll()=="Archive payload","extracted file intact");
            }
        }
        QFile success(home+"/.success");
        require(success.open(QIODevice::WriteOnly),"test complete");
        QCoreApplication::exit(0);
        return;
    }
    if (!preference.isEmpty()) {
        auto *top=window->findChild<QAbstractButton *>("DolphinTransferTop");
        const auto place=[&]{return top && badge() && (preference=="top"?top->isVisible() && !badge()->isVisible():
            preference=="hidden"?!top->isVisible() && !badge()->isVisible():
            !top->isVisible() && badge()->isVisible());};
        if (preference=="unpinned") require(!badge()->isVisible() && !top->isVisible(),"unpinned when idle");
        else until(place,"initial position from preferences");
        require(panel() && !panel()->isVisible(),"alternate preferences start without a panel");
        auto job=QPointer<KIO::CopyJob>(KIO::copy(source("Copy.txt"),target));
        require(job && job->suspend(),"suspended copy");
        auto *entry=window->findChild<QAction *>("DolphinTransferHistory");
        // The pinned entry is enabled before any job. Wait for the first
        // tracker update and KIO's queued startup before resuming the job.
        until([&]{
            if (!place() || !entry || !entry->isEnabled()) return false;
            return preference=="hidden" ||
                   (preference=="top"?top:badge())->property("transferCount").toInt()==1;
        },"transfer available at chosen location");
        require(!panel()->isVisible(),"jobs never open the panel automatically");
        if (preference=="hidden") history();
        else click(window,preference=="top"?"DolphinTransferTop":"DolphinTransferBadge");
        until([&]{return state("Copy.txt")=="paused";},"history remains usable in every mode");
        require(place() && panel()->parentWidget()==window,"manual popover leaves indicator in place");
        checkSurface(preference=="top"?0:preference=="unpinned"?12:5);
        if (preference=="hidden")require(!pin()->isVisible(),"no pin while indicator hidden");
        if (preference=="top")require(panel()->parentWidget()==window && top->mapTo(window,QPoint()).y()<window->height()/2,
                                    "top anchor remains above the files");
        require(job && job->resume(),"resume transfer");
        until([&]{return !job && state("Copy.txt")=="done";},"transfer completed in alternate mode");
        if (preference=="fold")
            until([&]{return badge()->isVisible() && !panel()->isVisible();},"optional fold keeps pinned indicator");
        QFile success(home+"/.success");
        require(success.open(QIODevice::WriteOnly),"test complete");
        QCoreApplication::exit(0);
        return;
    }
    auto *bar=window->findChild<QWidget *>("DolphinSelectionBar");
    const auto folded=[&]{
        return panel() && !panel()->isVisible() && badge() && badge()->isVisible() && badge()->isEnabled();
    };
    const auto floating=[&]{
        return panel()->isVisible() && panel()->parentWidget()==window && badge()->isVisible() &&
            window->rect().contains(panel()->geometry()) && panel()->geometry().bottom()<bar->mapTo(window,QPoint()).y();
    };
    until(folded,"only the footer badge is visible on startup");
    require(pin() && pin()->isChecked() && active(0) && badge()->accessibleName().contains(idleName),
            "pinned badge announces idle status");
    require(bar && badge()->parentWidget()==bar && bar->rect().contains(badge()->geometry()) &&
            badge()->geometry().center().x()>bar->width()/2 && bar->mapTo(window,QPoint()).y()>window->height()/2,
            "idle indicator sits on the right in the existing status bar");
    click(window,"DolphinTransferBadge");
    until(floating,"click opens an empty popover above the footer");
    wait(290);
    checkSurface(5);
    auto *empty=panel()->findChild<QLabel *>("DolphinTransferEmpty");
    require(empty && empty->isVisible() && !empty->text().isEmpty() && panel()->rect().contains(empty->geometry())
            && pin()->isVisible() && !pin()->geometry().intersects(empty->geometry()),"empty list is usable");
    click(window,"DolphinTransferBadge");
    until(folded,"second click on idle indicator closes the popover");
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
    const auto completed=QString::fromUtf8(fr?"Terminé":"Completed");
    until([&]{return QFileInfo::exists(home+"/Destination/Paste.txt") && active(0) &&
                     badge()->accessibleName().contains(completed);},"paste completes in the badge");
    require(folded(),"native paste never opens the popover");
    click(window,"DolphinTransferBadge");
    until([&]{return state("Paste.txt")=="done";},"completed paste accessible on demand");
    click(panel(),"DolphinTransferFold");
    until([&]{return !panel()->isVisible() && badge()->isVisible();},"fold after paste");
    // Starting the jobs suspended keeps even tiny tmpfs transfers observable.
    auto copy=[&](QString name) {
        auto *job=KIO::copy(source(name),target);
        require(job->suspend(),"suspend before first event loop turn");
        return QPointer<KIO::CopyJob>(job);
    };
    auto first=copy("Copy.txt");
    auto album=copy("Album");
    until([&]{return active(2);},"two real KIO jobs counted once");
    require(folded(),"multiple jobs update just the badge");
    click(window,"DolphinTransferBadge");
    until([&]{return state("Album")=="paused" && state("Copy.txt")=="paused";},"both paused transfers listed");
    wait(310);
    require(floating(),"expanded list always floats above the badge");
    outside();
    until(folded,"outside click dismisses details, not the pinned indicator");
    history();
    wait(250);
    deactivate();
    until(folded,"window deactivation dismisses details");
    history();
    wait(250);
    QKeyEvent dismiss(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
    QApplication::sendEvent(window,&dismiss);
    until(folded,"Escape dismisses details even when the file view owns focus");
    require(active(2),"dismissing the popover leaves the batch running");
    click(window,"DolphinTransferBadge");
    window->resize(664,524);
    wait(340);
    require(floating() && pin()->isVisible() && !pin()->geometry().intersects(
        panel()->findChild<QAbstractButton *>("DolphinTransferFold")->geometry()),"compact popover header");
    window->resize(986,720);
    wait(270);
    auto savedPin=[&] {
        QFile file(home+"/.config/dolphin-design.json");
        require(file.open(QIODevice::ReadOnly),"read pin setting");
        return QJsonDocument::fromJson(file.readAll()).object().value("transferPinned");
    };
    pin()->click();
    wait(280);
    require(!pin()->isChecked() && savedPin()==QJsonValue(false) && panel()->parentWidget()==window,
            "unpin saved locally without changing layout");
    outside();
    until([&]{return !panel()->isVisible() && active(2);},"unpinned panel folds on outside click");
    history();
    wait(250);
    deactivate();
    until([&]{return !panel()->isVisible() && active(2);},"unpinned panel folds on focus loss");
    history();
    wait(250);
    pin()->click();
    until(floating,"repin preserves ongoing copies without docking");
    require(savedPin()==QJsonValue(true) && pin()->isChecked(),"pin restored in preferences");
    askStop("Copy.txt");
    askStop("Album");
    require(!row("Copy.txt")->findChild<QAbstractButton *>("DolphinTransferConfirm")->isVisible(),
            "only one confirmation visible across concurrent jobs");
    click(panel(),"DolphinTransferFold");
    until([&]{return !panel() || !panel()->isVisible();},"transfer panel folds");
    require(first && album && first->isSuspended() && album->isSuspended(),"closing panel leaves jobs untouched");
    click(window,"DolphinTransferBadge");
    until([&]{return row("Album") && row("Copy.txt");},"reopen transfer panel");
    require(row("Album")->findChild<QAbstractButton *>("DolphinTransferStop")->isVisible(),
            "folding discards pending confirmation");
    click(panel(),"DolphinTransferBatch");
    until([&]{return !first && !album && active(0);},"copy and recursive copy complete");
    require(badge()->isVisible(),"pinned indicator stays visible at completion");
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
    click(panel(),"DolphinTransferFold");
    until(folded,"close history before a failed copy");

    auto *missing=KIO::copy(source("Missing.txt"),target);
    missing->setUiDelegate(nullptr);
    until([&]{return active(0) && badge()->property("transferFailures").toInt()==1;},
          "missing source recorded on badge");
    require(folded(),"an error alerts via the badge without opening a popover");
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
    // Count unresolved failures, even after more recent successes.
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
    click(panel(),"DolphinTransferFold");
    until(folded,"folded error indicator visible");
    click(window,"DolphinTransferBadge");
    until(visibleFailure,"reopen at unresolved failures");
    click(panel(),"DolphinTransferClear");
    until([&]{return !row("Copy.txt");},"clear completed rows");
    require(visibleFailure(),"clear finished preserves failures");
    click(row("Missing.txt"),"DolphinTransferStop");
    until([&]{return panel()->isVisible() && badge()->isVisible() && active(0)
                     && panel()->findChild<QLabel *>("DolphinTransferEmpty")->isVisible()
                     && window->findChild<QAction *>("DolphinTransferHistory")->isEnabled();},
          "the open history and badge return to the empty state");
    click(panel(),"DolphinTransferFold");
    wait(2450);
    require(folded() && badge()->accessibleName().contains(idleName),"idle timeout keeps the idle indicator");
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
