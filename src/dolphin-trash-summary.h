// Part of the window controller. Only use the current KIO listing, never
// enumerate local trash directories or traverse deleted folders on the GUI thread.
QPointer<QAction> restorePlacement, summaryPlacement;
QPointer<QToolButton> restoreTrash;
QPointer<QLabel> trashSummary;
QPointer<KIO::RestoreJob> restoreJob;

struct TrashItems {
    QList<QUrl> urls;
    qint64 bytes = 0;
    bool incomplete = false;
    bool selection = false;
};

TrashItems listedTrash(QWidget *view) const
{
    TrashItems result;
    if (!view || !searchApi.url || !searchApi.items || !searchApi.selected) return result;
    const auto root = searchApi.url(view);
    if (root.scheme()!="trash" || !(root.path().isEmpty() || root.path()=="/")) return result;
    auto list = searchApi.selected(view);
    result.selection = !list.isEmpty();
    if (!result.selection) list = searchApi.items(view);
    for (const auto &item : std::as_const(list)) {
        const auto url = item.url();
        if (url.scheme()!="trash" || url.path().isEmpty() || url.path()=="/" ||
            !url.path().startsWith('/') || url.path().mid(1).contains('/'))
            continue;
        result.urls.append(url);
        const auto size = item.entry().numberValue(KIO::UDSEntry::UDS_SIZE,-1);
        if (item.isDir() || size<0 || size>std::numeric_limits<qint64>::max()-result.bytes)
            result.incomplete=true;
        else result.bytes+=size;
    }
    return result;
}

void updateTrashSummary(bool trash)
{
    if (!restorePlacement || !summaryPlacement) return;
    const bool visible = trash && designFlag("trashSummary");
    restorePlacement->setVisible(visible);
    summaryPlacement->setVisible(visible && window->width()>=1180);
    if (!visible) return;
    const auto data=listedTrash(activeFileView());
    const auto count=data.urls.size();
    const auto text = (data.selection ? label("%1 selected") :
        count==1 ? label("%1 item") : label("%1 items")).arg(count)
        + QStringLiteral(" · ") + QLocale().formattedDataSize(data.bytes,1,QLocale::DataSizeSIFormat)
        + (data.incomplete ? QStringLiteral("+") : QString());
    const auto caption = data.selection ? label("Restore selection") : label("Restore listed items");
    trashSummary->setText(text);
    trashSummary->setToolTip(data.incomplete ? label("Size excludes folder contents.") : text);
    restoreTrash->setText(label("Restore"));
    restoreTrash->setAccessibleName(caption);
    restoreTrash->setToolTip(caption+QStringLiteral(" · ")+text);
    restoreTrash->setToolButtonStyle(window->width()>=1030 ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
    restoreTrash->setEnabled(count && !restoreJob);
}

void confirmRestore()
{
    if (restoreJob || !activeTrashCommand()) return;
    QPointer<QWidget> view=activeFileView();
    const auto data=listedTrash(view);
    if (data.urls.isEmpty()) return;
    const auto question = data.selection ? label("Restore the selected items to their original locations (%1)?")
                                         : label("Restore all listed items to their original locations (%1)?");
    auto *dialog = new QMessageBox(QMessageBox::Question,label("Restore"),question.arg(data.urls.size()),
                                   QMessageBox::Yes|QMessageBox::Cancel,window);
    dialog->setDefaultButton(QMessageBox::Cancel);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog,&QDialog::finished,this,[this,view,data](int answer) {
        if (answer!=QMessageBox::Yes || restoreJob || !view || view!=activeFileView() || !activeTrashCommand()) return;
        const auto current=listedTrash(view);
        if (current.selection!=data.selection || current.urls!=data.urls) return;
        restoreTrash->setEnabled(false);
        restoreJob = KIO::restoreFromTrash(data.urls);
        connect(restoreJob,&KJob::result,this,[this](KJob *job) {
            restoreJob=nullptr;
            refresh.start();
            if (job->error() && job->error()!=KJob::KilledJobError)
                QMessageBox::warning(window,label("Restore"),job->errorString());
        });
    });
    dialog->open();
}
