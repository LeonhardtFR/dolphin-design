// SPDX-License-Identifier: GPL-2.0-or-later
// Runs only in the interaction driver's disposable Documents folder.
void testBasketKeys(QMainWindow *window)
{
    QWidget *view = nullptr;
    for (auto *w : window->findChildren<QWidget *>())
        if (w->isVisible() && w->inherits("DolphinView"))
            view = w;
    require(view != nullptr, "Basket active Dolphin view");
    auto *files = view->findChild<QGraphicsView *>();
    const auto reset = reinterpret_cast<void (*)(void *)>(dlsym(RTLD_DEFAULT, "_ZN11DolphinView14clearSelectionEv"));
    const auto mark = reinterpret_cast<void (*)(void *, const QList<QUrl> &)>(
        dlsym(RTLD_DEFAULT, "_ZN11DolphinView18markUrlsAsSelectedERK5QListI4QUrlE"));
    const auto apply = reinterpret_cast<void (*)(void *)>(dlsym(RTLD_DEFAULT, "_ZN11DolphinView15updateViewStateEv"));
    const auto selected = reinterpret_cast<QList<QUrl> (*)(const void *)>(
        dlsym(RTLD_DEFAULT, "_ZNK11DolphinView22simplifiedSelectedUrlsEv"));
    require(files && reset && mark && apply && selected, "Basket selection controls");
    const auto dir = QDir::homePath() + "/Documents/";
    const auto selectFiles = [&](QStringList names) {
        window->activateWindow();
        files->setFocus();
        QList<QUrl> urls;
        for (const auto &name : names)
            urls.append(QUrl::fromLocalFile(dir + name));
        reset(view);
        mark(view, urls);
        apply(view);
        until([&] {
            auto current = selected(view);
            return current.size() == urls.size() && current.contains(urls.first()) && current.contains(urls.last());
        }, "Basket selection");
        wait(80);
    };
    auto *badge=part<QAbstractButton>(window,"DolphinBasketBadge");
    auto *panel=part<QWidget>(window,"DolphinBasketPanel");
    auto *batch=part<QWidget>(window,"DolphinBatchBar");
    auto *add=part<QToolButton>(batch,"DolphinBatchBasket");
    const auto count=[&]{return badge->property("basketCount").toInt();};
    const bool custom=qEnvironmentVariableIsSet("DOLPHIN_QA_CUSTOM_CHORD");
    const auto mods=custom?Qt::ControlModifier|Qt::ShiftModifier:Qt::ShiftModifier;
    const int code=custom?Qt::Key_K:Qt::Key_Space;
    auto press=[&](int k,Qt::KeyboardModifiers m) {
        auto *focus=QApplication::focusWidget();
        require(focus && focus->window()==window && view->isAncestorOf(focus),"keyboard belongs to active file pane");
        key(focus,k,m);
        wait(120);
    };
    selectFiles({"Folder"});
    until([&]{return add->isVisible() && add->toolTip().contains(custom?"Ctrl+Shift+K":"Shift+Space");},"active chord is on the selection button");
    require(!batch->findChild<QToolButton *>("DolphinBatchPreview"),"selection strip omits removed quick look");
    const auto addImage=add->icon().pixmap(QSize(20,20),1.5).toImage();
    const auto copyImage=part<QToolButton>(batch,"DolphinBatchCopy")->icon().pixmap(QSize(20,20),1.5).toImage();
    require(!addImage.isNull() && addImage!=copyImage && add->accessibleName()=="Add to collection",
            "collection and copy symbols are distinct");
    auto *editor=new QLineEdit(window);
    editor->show();editor->setFocus();wait(60);
    key(editor,code,mods);wait(60);
    require(!count(),"typing never collects a background selection");
    delete editor;
    selectFiles({"Folder"});
    if (custom) {
        press(Qt::Key_B,Qt::AltModifier);
        require(!count(),"custom binding replaces Alt+B");
        selectFiles({"Folder"});
        press(Qt::Key_Space,Qt::ShiftModifier);
        require(!count(),"custom binding replaces Shift+Space");
        selectFiles({"Folder"});
    }
    press(code,mods);
    until([&]{return count()==1;},"a folder enters the basket on the first press");
    require(!panel->isVisible(),"first key press leaves the basket compact");
    until([&]{return add->accessibleName()=="Open collection" && addImage!=add->icon().pixmap(QSize(20,20),1.5).toImage();},
          "collected selection switches from add to open");
    selectFiles({"Demo A.txt","Notes.txt"});
    if (custom) press(code,mods); else press(Qt::Key_B,Qt::AltModifier);
    until([&]{return count()==3;},"collect all selected files, including via legacy Alt+B");
    press(code,mods);
    until([&]{return count()==3 && panel->isVisible();},"repeated chord opens basket without duplicates");
    badge->click();wait(250);
    selectFiles({"Notes.txt"});
    press(Qt::Key_Space,Qt::NoModifier);
    require(!window->findChild<QDialog *>("DolphinQuickLook") && !panel->isVisible() && count()==3,
            "plain Space stays native");
    finish();
}
