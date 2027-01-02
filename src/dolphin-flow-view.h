// Presentation-only sorting on the active model. Do not write view
// properties. A manual sort wins until the user leaves this folder.
void syncDownloadGroups(QWidget *view)
{
    static const auto modelFor=symbol<QObject *(*)(const void *)>("_ZNK13KItemListView5modelEv");
    static const auto group=symbol<void (*)(void *,bool)>("_ZN14KItemModelBase17setGroupedSortingEb");
    static const auto grouped=symbol<bool (*)(const void *)>("_ZNK14KItemModelBase14groupedSortingEv");
    static const auto sort=symbol<void (*)(void *,const QByteArray &,bool)>("_ZN14KItemModelBase11setSortRoleERK10QByteArrayb");
    static const auto order=symbol<void (*)(void *,Qt::SortOrder)>("_ZN14KItemModelBase12setSortOrderEN2Qt9SortOrderE");
    if (!view || !searchApi.url || !modelFor || !group || !grouped || !sort || !order) return;
    static const auto download=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    const auto here=searchApi.url(view);
    const bool match=!download.isEmpty() && download!=QDir::homePath() && here.isLocalFile() &&
        here.host().isEmpty() && here.adjusted(QUrl::StripTrailingSlash).toLocalFile()==download;
    const bool grid=match && !splitVisible() && currentViewMode()==0 && designFlag("groupDownloads");
    if (grid != view->property("flowSizeSeen").toBool()) {
        // A temporary second line for the default Downloads grid. Leave
        // custom columns, detail views and saved view preferences intact.
        static const auto roles=symbol<QList<QByteArray> (*)(const QGraphicsWidget *)>("_ZNK13KItemListView12visibleRolesEv");
        static const auto change=symbol<void (*)(QGraphicsWidget *,const QList<QByteArray> &)>("_ZN13KItemListView15setVisibleRolesERK5QListI10QByteArrayE");
        const auto *hint=dynamic_cast<const DolphinFileDropHint *>(view->findChild<QObject *>("DolphinFileDropHint"));
        auto *list=hint?hint->fileList():nullptr;
        if (list && roles && change) {
            view->setProperty("flowSizeSeen",grid);
            const QList<QByteArray> normal{"text"}, extended{"text","size"};
            if (grid && roles(list)==normal) {
                list->setProperty("flowGridSize",true);
                change(list,extended);
            } else if (!grid && list->property("flowGridSize").toBool()) {
                list->setProperty("flowGridSize",false);
                if (currentViewMode()==0 && roles(list)==extended) change(list,normal);
            }
        }
    }
    if (!match) {
        // The next directory owns its sort order. Never restore Downloads'
        // temporary state onto a different model, even during navigation.
        if (view->property("flowDownloadSeen").toBool()) {
            view->setProperty("flowDownloadSeen",false);
            view->setProperty("flowDownloadApplied",false);
        }
        if (view->property("flowDownloadManual").toBool())
            view->setProperty("flowDownloadManual",false);
        return;
    }
    if (view->property("flowDownloadManual").toBool()) return;
    const bool enabled=grid;
    if (!enabled && !view->property("flowDownloadSeen").toBool()) return;
    const bool seen=view->property("flowDownloadSeen").toBool();
    const auto *item=view->findChild<QObject *>("DolphinFileDropHint");
    const auto *observer=dynamic_cast<const DolphinFileDropHint *>(item);
    auto *list=observer ? observer->fileList() : nullptr;
    auto *model=list?modelFor(list):nullptr;
    if (!model || !model->inherits("KFileItemModel")) return;
    // Menu actions can lag behind a tab or layout change. Read the
    // active view directly so an old menu cannot override the user's sort.
    static const auto roleOf=symbol<QByteArray (*)(const void *)>("_ZNK11DolphinView8sortRoleEv");
    static const auto orderOf=symbol<Qt::SortOrder (*)(const void *)>("_ZNK11DolphinView9sortOrderEv");
    if (!roleOf || !orderOf) return;
    const auto managed=[&]{
        return grouped(model) && roleOf(view)=="modificationtime" && orderOf(view)==Qt::DescendingOrder;
    };
    if (enabled && seen) {
        // Only a change observed while still in the grid is a user
        // override. Dolphin itself reloads the sort when switching modes.
        if (view->property("flowDownloadApplied").toBool() &&
            !managed()) {
            view->setProperty("flowDownloadManual",true);
            view->setProperty("flowDownloadApplied",false);
        }
        return;
    }
    view->setProperty("flowDownloadSeen",enabled);
    if (!enabled) {
        if (view->property("flowDownloadApplied").toBool()) {
            if (managed()) {
                group(model,false);
                sort(model,QByteArrayLiteral("text"),true);
                order(model,Qt::AscendingOrder);
            }
        }
        view->setProperty("flowDownloadApplied",false);
        return;
    }
    if (grouped(model) || roleOf(view)!="text" || orderOf(view)!=Qt::AscendingOrder) return;
    sort(model,QByteArrayLiteral("modificationtime"),true);
    order(model,Qt::DescendingOrder);
    group(model,true);
    view->setProperty("flowDownloadApplied",true);
}
