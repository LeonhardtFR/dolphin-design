// Included by the offscreen driver after its disposable-home guard.
void testBasketFlow(QMainWindow *window, QTabWidget *pages)
{
    require(pages->count()==2, "isolated PC and Documents tabs");
    auto *badge=part<QAbstractButton>(window,"DolphinBasketBadge");
    auto *panel=part<QWidget>(window,"DolphinBasketPanel");
    auto *here=part<QPushButton>(window,"DolphinBasketHere");
    auto *clear=part<QPushButton>(panel,"DolphinBasketClear");
    auto *list=part<QListWidget>(panel,"DolphinBasketItems");
    auto *themes=part<QMenu>(window,"DolphinThemeMenu");
    const auto count=[&]{return badge->property("basketCount").toInt();};
    const auto write=[](const QString &path,QByteArray bytes){
        QFile file(path);
        require(file.open(QIODevice::WriteOnly|QIODevice::NewOnly) && file.write(bytes)==bytes.size(), "write unique QA sample");
        return QUrl::fromLocalFile(path);
    };
    const auto read=[](const QString &path){
        QFile file(path);
        return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray();
    };
    const auto drop=[&](const QList<QUrl> &urls, bool cancel=false) {
        QMimeData data;
        data.setUrls(urls);
        using Position=std::conditional_t<std::is_constructible_v<QDragEnterEvent,QPointF,Qt::DropActions,
                                                                      const QMimeData *,Qt::MouseButtons,Qt::KeyboardModifiers>,
                                          QPointF,QPoint>;
        const Position where=badge->rect().center();
        const auto actions=Qt::CopyAction|Qt::MoveAction;
        const auto before=badge->geometry();
        QDragEnterEvent enter(where,actions,&data,Qt::LeftButton,Qt::NoModifier);
        QCoreApplication::sendEvent(badge,&enter);
        require(enter.isAccepted() && enter.dropAction()==Qt::CopyAction, "basket accepts a copy gesture only");
        require(!panel->isVisible() && badge->geometry()==before, "no floating drop area, stable target");
        if (cancel) {
            QDragLeaveEvent leave;
            QCoreApplication::sendEvent(badge,&leave);
            return;
        }
        QDropEvent finish(where,actions,&data,Qt::LeftButton,Qt::NoModifier);
        QCoreApplication::sendEvent(badge,&finish);
        require(finish.isAccepted() && finish.dropAction()==Qt::CopyAction, "drop cannot remove source");
        wait(140);
    };
    const QString home=QDir::homePath();
    const QString source=home+"/Basket files", dest=home+"/Documents";
    require(QDir().mkpath(source+"/Tree"),"disposable test folder");
    const auto a=write(source+"/Receipt.txt","new");
    const auto b=write(source+"/Tree/Child.txt","child");
    const auto c=QUrl::fromLocalFile(source+"/Tree");
    write(dest+"/Receipt.txt","original");
    const auto clip=QApplication::clipboard()->text();
    pages->setCurrentIndex(0);
    window->resize(1370,790);
    wait(200);
    require(count()==0 && badge->isVisible() && !panel->isVisible(), "basket visible and collapsed by default");
    require(badge->accessibleName()=="Empty collection" && badge->toolTip()==badge->accessibleName() &&
            panel->accessibleName()=="Collection" && list->accessibleName()=="Collection",
            "collection badge, panel and accessible list agree");
    const auto gap=[window,badge](QWidget *popup) {
        return badge->parentWidget()->mapTo(window,QPoint()).y()-popup->mapTo(window,QPoint(0,popup->height())).y();
    };
    auto *transfer=part<QAbstractButton>(window,"DolphinTransferBadge");
    auto *transferPane=part<QWidget>(window,"DolphinTransferPanel");
    transfer->click();wait(350);
    require(transferPane->isVisible() && gap(transferPane)==8,"transfer panel reference inset");
    const int reference=gap(transferPane);
    transfer->click();wait(350);
    auto *art=part<QWidget>(panel,"DolphinBasketIllustration");
    auto *motion=part<QVariantAnimation>(panel,"DolphinBasketMotion");
    const auto stopped=[&]{return motion->state()==QAbstractAnimation::Stopped;};
    const auto openStable=[&]{
        badge->click();
        const auto bounds=panel->geometry(), illustration=art->geometry();
        const auto fixed=[&]{
            require(panel->isVisible() && panel->geometry()==bounds && gap(panel)==reference &&
                    (!art->isVisible() || art->geometry()==illustration),"collection anchored from first frame");
        };
        fixed();
        if (stopped()) {
            require(!panel->graphicsEffect()->isEnabled(),"no effect with reduced motion");
            return;
        }
        motion->pause();
        auto *fade=qobject_cast<QGraphicsOpacityEffect *>(panel->graphicsEffect());
        require(fade && fade->isEnabled() && fade->opacity()==0.,"no opaque flash before first fade");
        motion->setCurrentTime(motion->duration()/4);
        wait(20);
        fixed();
        require(fade->opacity()>0. && fade->opacity()<1.,"collection fades in place");
        motion->setCurrentTime(motion->duration()-1);
        fixed();
        // Compare in window coordinates. Grabbing the panel alone loses the
        // fractional device origin which caused the jump in the first place.
        const auto frame=[&]{
            const auto scale=window->devicePixelRatioF();
            const auto area=QRect(qRound(bounds.x()*scale),qRound(bounds.y()*scale),
                                  qRound(bounds.width()*scale),qRound(bounds.height()*scale));
            return window->grab().copy(area).toImage().convertToFormat(QImage::Format_RGB32);
        };
        const auto last=frame();
        motion->resume();
        until(stopped,"collection fade ends");
        fixed();
        require(!fade->isEnabled(),"live rendering restored at rest");
        const auto live=frame();
        require(!last.isNull() && live.size()==last.size(),"stable frame dimensions");
        int shifted=0;
        for (int y=4;y<live.height()-4;++y) {
            const auto *a=reinterpret_cast<const QRgb *>(last.constScanLine(y));
            const auto *b=reinterpret_cast<const QRgb *>(live.constScanLine(y));
            for (int x=4;x<live.width()-4;++x)
                if (qAbs(qGray(a[x])-qGray(b[x]))>12) ++shifted;
        }
        require(shifted<live.width()*live.height()/1000,"text and artwork stay put when the fade ends");
    };
    openStable();
    require(panel->isVisible() && art->isVisible() && gap(panel)==reference,"empty basket matches transfer panel spacing");
    badge->click();
    if (!stopped()) {
        motion->pause();
        motion->setCurrentTime(motion->duration()/3);
        const auto bounds=panel->geometry();
        badge->click();
        until(stopped,"reversed fade settles");
        require(panel->isVisible() && panel->geometry()==bounds,"fast reopen preserves position");
        badge->click();
    }
    until([&]{return !panel->isVisible();},"collection closes");
    drop({a},true);
    require(count()==0, "aborted drag keeps basket empty");
    drop({a,a,b,c});
    require(count()==3 && !here->isVisible(), "deduplicated references with no PC destination");
    for (const auto &id : {"DolphinExplorer11","DolphinPorcelaine","DolphinArdoise","DolphinGraphiteV3"}) {
        QAction *theme=nullptr;
        for (auto *action : themes->actions())
            if (action->data().toString()==QString::fromLatin1(id)) theme=action;
        require(theme && theme->isEnabled(),id);
        theme->trigger();
        wait(300);
        require(badge->isVisible() && badge->visibleRegion().contains(badge->rect().center()),"basket visible on theme change");
        openStable();
        require(panel->isVisible() && list->isVisible() && list->count()==3, "panel shows all items");
        require(window->rect().contains(panel->geometry()), "basket panel fits in window");
        require(!art->isVisible() && gap(panel)==reference,"full basket uses the same inset in every theme");
        require(badge->accessibleName().startsWith("Collection") && clear->text()=="Clear collection" &&
                QTextDocumentFragment::fromHtml(list->item(0)->toolTip()).toPlainText().contains("Remove from collection"),
                "collection actions and tooltip use the same name in every theme");
        auto *first=list->item(0);
        require(!first->icon().isNull() && first->data(Qt::UserRole+1).toString()=="Basket files"
                && !first->data(Qt::UserRole+2).toString().isEmpty(),"file art, parent name and size visible");
        require(list->visualItemRect(list->item(2)).bottom()<list->viewport()->height(),"all three rows fit");
        require(part<QPushButton>(panel,"DolphinBasketCopy")->isVisible()
                && !part<QPushButton>(panel,"DolphinBasketCopyHere")->isVisible(), "PC requires a destination");
        if (QString::fromLatin1(id)=="DolphinExplorer11") {
            window->resize(512,420);
            wait(220);
            require(panel->isVisible() && window->rect().contains(panel->geometry())
                    && list->height()>0 && panel->rect().contains(part<QPushButton>(panel,"DolphinBasketMove")->mapTo(panel,QPoint(4,4))),
                    "compact basket and actions stay inside window");
            window->resize(1370,790);
            wait(220);
        }
        key(panel,Qt::Key_Escape);
        until([&]{return !panel->isVisible();},"escape closes basket");
    }
    drop({a});
    wait(250);
    require(panel->isVisible() && count()==3, "adding an existing item opens the basket without duplicating it");
    clear->click();
    wait(90);
    require(count()==0 && QFileInfo::exists(a.toLocalFile()), "clear does not touch files");
    clear->click();
    wait(90);
    require(count()==3, "restore cleared basket");
    badge->click();
    wait(300);
    pages->setCurrentIndex(1);
    until([&]{return here->isVisible();},"copy here offered in another folder");
    here->click();
    until([&]{return count()==0;},"successful native copy clears the basket");
    require(read(dest+"/Receipt.txt")=="original" && read(a.toLocalFile())=="new","collision preserves destination and source");
    bool renamed=false;
    for (const auto &name:QDir(dest).entryList({"Receipt*.txt"},QDir::Files))
        if (read(dest+"/"+name)=="new") renamed=true;
    require(renamed && read(dest+"/Tree/Child.txt")=="child" && !QFileInfo::exists(dest+"/Child.txt"),
            "conflict renamed, nested selection copied once");
    require(QApplication::clipboard()->text()==clip,"basket leaves clipboard unchanged");
    drop({c,b});
    badge->click();
    wait(250);
    require(list->count()==2, "nested items remain individually accessible");
    require(part<QLabel>(panel,"DolphinBasketDestination")->text()=="Documents"
            && part<QPushButton>(panel,"DolphinBasketOther")->isVisible()
            && part<QPushButton>(panel,"DolphinBasketCopyHere")->isVisible()
            && !part<QPushButton>(panel,"DolphinBasketCopy")->isVisible(), "visible current folder with alternate destination");
    clear->setFocus();
    key(clear,Qt::Key_Delete);
    require(count()==2 && read(b.toLocalFile())=="child","Delete outside list changes neither basket nor source");
    list->setCurrentRow(1);
    list->setFocus();
    wait(60);
    require(list->hasFocus(),"keyboard removes references from the focused basket only");
    key(list,Qt::Key_Delete);
    require(count()==1 && read(b.toLocalFile())=="child", "remove reference with Delete, never remove original");
    const auto choose=[&](QString destination){
        auto *move=part<QPushButton>(panel,"DolphinBasketMove");
        require(move->isVisible() && move->isEnabled(), "explicit move available");
        move->click();
        wait(250);
        auto *dialog=qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        require(dialog && dialog->fileMode()==QFileDialog::Directory, "move requires a destination folder");
        dialog->setDirectory(destination);
        wait(100);
        require(dialog->selectedFiles().value(0)==destination, "move target stays inside disposable profile");
        static_cast<QDialog *>(dialog)->accept();
    };
    choose(c.toLocalFile());
    wait(300);
    require(count()==1 && read(b.toLocalFile())=="child", "cannot move a directory into itself");
    until([&]{return panel->isVisible();},"invalid destination reopens basket");
    const auto moved=home+"/Destination";
    require(QDir().mkpath(moved),"create disposable move target");
    choose(moved);
    until([&]{return count()==0;},"successful native move clears references");
    require(read(moved+"/Tree/Child.txt")=="child" && !QFileInfo::exists(c.toLocalFile()),
            "move targets only the chosen folder");
    drop({a});
    until([&]{return here->isVisible();},"another quick copy enabled");
    require(QFile::rename(a.toLocalFile(),source+"/Keep.txt"),"simulate a renamed source");
    write(a.toLocalFile(),"different file");
    here->click();
    until([&]{return panel->isVisible();},"replacement blocked before copying");
    require(count()==1 && read(a.toLocalFile())=="different file","changed reference kept for review");
    clear->click();
    require(count()==0,"clean test basket");
    finish();
}
