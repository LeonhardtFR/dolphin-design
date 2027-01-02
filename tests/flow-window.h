#include "flow-search-motion.h"

static void testFlow(QMainWindow *window,QTabWidget *pages)
{
    const QString docs=QDir::homePath()+"/Documents";
    require(pages->count()==2 && pages->currentIndex()==1 && QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)==docs,
            "private Downloads fixture");
    auto *menu=part<QMenu>(window,"DolphinThemeMenu");
    auto *toolbar=part<QToolBar>(window,"DolphinCommands");
    auto *design=part<QToolButton>(toolbar,"DolphinDesignButton");
    auto *sort=part<QToolButton>(toolbar,"DolphinOrganize");
    auto *badge=part<QAbstractButton>(window,"DolphinBasketBadge");
    window->resize(1110,760);
    wait(250);
    for(const auto *id:{"DolphinExplorer11","DolphinPorcelaine","DolphinArdoise","DolphinGraphiteV3"}) {
        QAction *theme=nullptr;
        for(auto *t:menu->actions()) if(t->data().toString()==id) theme=t;
        require(theme && theme->isEnabled(),id);
        theme->trigger();
        wait(360);
        require(sort->isVisible() && design->isVisible() && design->geometry().left()>sort->geometry().right(),
                "Design follows Organize");
        auto *frame=part<QWidget>(window,"DolphinFileFrame");
        auto *footer=part<QWidget>(window,"DolphinSelectionBar");
        require(!window->findChild<QToolButton *>("DolphinBatchPreview"),"selection strip omits quick look");
        require(window->findChild<QLabel *>("DolphinLayoutHeading"),"layout heading has no section divider");
        if (QByteArray(id)=="DolphinExplorer11") {
            require(frame->mask().isEmpty() && frame->layout()->contentsMargins().isNull(),
                    "no internal radius or inset at the sidebar boundary");
            require(footer->mapTo(frame,QPoint(footer->width(),footer->height()))==QPoint(frame->width(),frame->height()),
                    "footer reaches both outside edges without clipping");
        }
        require(badge->isVisible() && !part<QWidget>(window,"DolphinBasketPanel")->isVisible(),"compact basket");
        testSearchMotion(window);
        sort->click();
        wait(300);
        auto *dialog=part<QDialog>(window,"DolphinOrganizer");
        auto *next=part<QPushButton>(dialog,"DolphinOrganizeNext");
        until([&]{return next->isEnabled();},"organizer reads local folder");
        require(dialog->isVisible() && QFileInfo::exists(docs+"/Demo A.txt"),"no automatic moves");
        auto *types=part<QTreeWidget>(dialog,"DolphinOrganizeList");
        auto *rule=part<QToolButton>(dialog,"DolphinOrganizeRule");
        require(rule->isVisible() && rule->width()>=18 && rule->height()>=18,"rule editor geometry");
        const auto shape=dialog->grab(QRect(rule->mapTo(dialog,QPoint()),rule->size())).toImage();
        int bright=0, dark=255;
        for (int y=shape.height()/4; y<3*shape.height()/4; ++y)
            for (int x=shape.width()/4; x<3*shape.width()/4; ++x) {
                const auto light=qGray(shape.pixel(x,y));
                bright=qMax(bright,light);
                dark=qMin(dark,light);
            }
        require(bright-dark>60,"rule editor glyph is painted");
        rule->click();
        wait(110);
        auto *name=part<QLineEdit>(dialog,"DolphinRuleName");
        require(name->isVisible() && !name->text().isEmpty(),"rule editor opens");
        qobject_cast<QDialog *>(name->window())->reject();
        wait(110);
        auto *documents=types->topLevelItem(0);
        require(documents && documents->checkState(0)==Qt::Checked,"documents selected");
        documents->setCheckState(0,Qt::Unchecked);
        require(!next->isEnabled(),"empty selection prevents moving");
        documents->setCheckState(0,Qt::Checked);
        require(next->isEnabled(),"restore selection");
        dialog->reject();
        QCoreApplication::sendPostedEvents(dialog, QEvent::DeferredDelete);
        wait(160);
    }
    const auto write=[](QString file,QByteArray bytes){
        QFile output(file);
        require(output.open(QIODevice::NewOnly|QIODevice::WriteOnly) && output.write(bytes)==bytes.size(),"exclusive test write");
    };
    require(QDir().mkdir(docs+"/Documents"),"fixture directory");
    write(docs+"/Documents/Demo A.txt","earlier");
    write(docs+"/.private.txt","hidden");
    write(docs+"/a.part","partial");
    require(QFile::link(docs+"/Demo A.txt",docs+"/Link.txt"),"file symlink fixture");
    sort->click();
    wait(260);
    auto *dialog=part<QDialog>(window,"DolphinOrganizer");
    auto *next=part<QPushButton>(dialog,"DolphinOrganizeNext");
    auto *list=part<QTreeWidget>(dialog,"DolphinOrganizeList");
    until([&]{return next->isEnabled();},"organization ready");
    next->click();
    wait(150);
    require(!next->isEnabled() && QFileInfo::exists(docs+"/Demo A.txt"),"double click cannot move files");
    until([&]{return next->isEnabled();},"preview ready");
    auto *policy=part<QComboBox>(dialog,"DolphinOrganizeConflict");
    require(policy->isVisible() && list->topLevelItemCount()==3,"ignore links, hidden entries, downloads and folders");
    policy->setCurrentIndex(1);
    until([&]{return next->isEnabled();},"skip conflicts");
    policy->setCurrentIndex(0);
    until([&]{return next->isEnabled();},"keep both");
    write(docs+"/Documents/Demo B.txt","late");
    next->click();
    until([&]{return next->isEnabled();},"rename job complete");
    require(QFileInfo::exists(docs+"/Documents/Demo A (1).txt") && QFileInfo(docs+"/Documents/Demo A.txt").size()==7 &&
            QFileInfo(docs+"/Documents/Demo B.txt").size()==4 && QFileInfo::exists(docs+"/Demo B.txt"),
            "planned and late conflicts never overwrite");
    next->click();
    until([&]{return QFileInfo::exists(docs+"/Demo A.txt") && !next->isVisible();},"undo sorted files");
    require(QFileInfo::exists(docs+"/Demo C.txt") && QFileInfo(docs+"/Link.txt").isSymLink() &&
            !QFileInfo::exists(docs+"/Documents/Demo A (1).txt"),"move back only the recorded files");
    dialog->reject();
    QCoreApplication::sendPostedEvents(dialog, QEvent::DeferredDelete);
    wait(300);
    auto *viewMenu=part<QMenu>(window,"DolphinAppearanceMenu");
    viewMenu->aboutToShow();
    part<QToolButton>(viewMenu,"DolphinGridMode")->click();
    wait(400);
    QWidget *view=nullptr;
    for (auto *current:pages->currentWidget()->findChildren<QWidget *>())
        if (current->inherits("DolphinView") && current->isVisible()) view=current;
    require(view && view->property("flowDownloadSeen").toBool(),"Downloads in grid mode");
    const auto grouped=reinterpret_cast<bool (*)(const void *)>(dlsym(RTLD_DEFAULT,"_ZNK11DolphinView14groupedSortingEv"));
    const auto order=reinterpret_cast<Qt::SortOrder (*)(const void *)>(dlsym(RTLD_DEFAULT,"_ZNK11DolphinView9sortOrderEv"));
    const auto setGroup=reinterpret_cast<void (*)(void *,bool)>(dlsym(RTLD_DEFAULT,"_ZN11DolphinView17setGroupedSortingEb"));
    const auto setRole=reinterpret_cast<void (*)(void *,const QByteArray &)>(dlsym(RTLD_DEFAULT,"_ZN11DolphinView11setSortRoleERK10QByteArray"));
    const auto setOrder=reinterpret_cast<void (*)(void *,Qt::SortOrder)>(dlsym(RTLD_DEFAULT,"_ZN11DolphinView12setSortOrderEN2Qt9SortOrderE"));
    require(grouped && order && setGroup && setRole && setOrder && grouped(view) && order(view)==Qt::DescendingOrder,
            "Downloads uses native date groups");
    auto changeMode=[&](bool grid) {
        viewMenu->aboutToShow();
        part<QToolButton>(viewMenu,grid?"DolphinGridMode":"DolphinListMode")->click();
        wait(380);
    };
    const auto downloadColumns=[view] {
        const auto roles=reinterpret_cast<QList<QByteArray> (*)(const QGraphicsWidget *)>(dlsym(RTLD_DEFAULT,"_ZNK13KItemListView12visibleRolesEv"));
        if (roles) for (auto *graphics:view->findChildren<QGraphicsView *>()) {
            if (!graphics->scene()) continue;
            for (auto *obj:graphics->scene()->items()) {
                auto *widget=dynamic_cast<QGraphicsWidget *>(obj);
                if (widget && widget->inherits("DolphinItemListView")) return roles(widget);
            }
        }
        return QList<QByteArray>{};
    };
    require(downloadColumns()==QList<QByteArray>{"text","size"},"default Downloads grid shows a second line for file size");
    const bool native=!view->property("flowDownloadApplied").toBool();
    changeMode(false);
    require(native==grouped(view),"preserve the existing Dolphin grouping");
    const auto columns=downloadColumns();
    require(columns.contains("modificationtime"),"details retains the date column");
    setGroup(view,false);
    setRole(view,QByteArrayLiteral("text"));
    setOrder(view,Qt::AscendingOrder);
    wait(220);
    changeMode(true);
    require(view->property("flowDownloadApplied").toBool() && grouped(view) && order(view)==Qt::DescendingOrder,
            "date groups on ordinary Downloads profile");
    changeMode(false);
    require(!grouped(view) && order(view)==Qt::AscendingOrder,"restore original ungrouped sort");
    changeMode(true);
    require(grouped(view),"temporary grouping resumes after a layout change");
    require(downloadColumns()==QList<QByteArray>{"text","size"},"restore grid metadata on return");
    setGroup(view,false);
    setRole(view,QByteArrayLiteral("text"));
    setOrder(view,Qt::AscendingOrder);
    wait(220);
    changeMode(false);
    changeMode(true);
    require(!grouped(view) && order(view)==Qt::AscendingOrder,"manual ungroup and sort by name survive layout changes");
    changeMode(false);
    require(downloadColumns()==columns,"grid metadata never replaces the user's Details columns");
    setRole(view,QByteArrayLiteral("size"));
    wait(220);
    changeMode(true);
    require(!grouped(view),"preserve manual sort");
    finish();
}
