// Runs in the same disposable local home as the normal interactions test.
// Nothing in this test confirms a file operation.
void testFinderFlow(QWidget *window)
{
    const auto home = QDir::homePath();
    require(qEnvironmentVariable("DOLPHIN_DESIGN_QA") == home &&
                QFileInfo(home).fileName().startsWith("dolphin-design-qa-"), "isolated search fixtures");
    for (const auto &name : QStringList{"A", "B", "C"}) {
        QFile f(home + "/finder-qa-" + name + ".zip");
        require(f.open(QIODevice::WriteOnly | QIODevice::NewOnly), "create search fixture");
        require(f.write(name == "B" ? "unlike" : "equals") == 6, "equal-size distinct contents");
    }
    auto *field = part<QLineEdit>(window, "DolphinSearchInput");
    auto *filters = part<QAction>(field, "DolphinSearchFilters");
    auto *list = part<QListView>(window, "DolphinSearchResults");
    field->setText("finder-qa-");
    filters->trigger();
    until([&] { return list->isVisible() && list->model()->rowCount() == 3; }, "filter current listing");
    auto *panel = list->parentWidget();
    QComboBox *type = nullptr;
    QComboBox *date = nullptr;
    QComboBox *size = nullptr;
    for (auto *box : panel->findChildren<QComboBox *>()) {
        if (box->findText("Archives") > 0) type = box;
        if (box->findText("Today") > 0) date = box;
        if (box->findText("> 1 GB") > 0) size = box;
    }
    require(type && date && size, "archive, date and size facets");
    type->setCurrentIndex(type->findText("Archives"));
    date->setCurrentIndex(date->findText("This week"));
    size->setCurrentIndex(size->findText("> 10 MB"));
    require(!list->model()->rowCount(), "combined size filter removes small files");
    size->setCurrentIndex(0);
    require(list->model()->rowCount() == 3, "combined archive and week filters");
    QTabWidget *pages = nullptr;
    for (auto *tabs : window->findChildren<QTabWidget *>())
        if (tabs->inherits("DolphinTabWidget")) pages = tabs;
    require(pages && pages->count() > 1, "two views for local filters");
    auto *origin = pages->currentWidget();
    auto *other = pages->widget((pages->currentIndex() + 1) % pages->count());
    pages->setCurrentWidget(other);
    until([&] { return !list->isVisible() && field->text().isEmpty(); }, "local filters stay in their tab");
    pages->setCurrentWidget(origin);
    until([&] { return list->isVisible() && field->text()=="finder-qa-" && list->model()->rowCount()==3; },
          "restore local query when returning to the tab");
    require(type->currentText()=="Archives" && date->currentText()=="This week", "restore local facets");
    part<QToolButton>(panel, "DolphinSaveSearch")->click();
    auto *name = part<QInputDialog>(window, "DolphinSaveSearchDialog");
    name->setTextValue("QA archives");
    name->accept();
    wait(160);
    QFile saved(home + "/.config/dolphin-searches.json");
    require(saved.open(QIODevice::ReadOnly), "search shortcut stored separately");
    const auto json = QJsonDocument::fromJson(saved.readAll()).object();
    require(json.size() == 1 && json.constBegin().value().toObject().value("query") == "finder-qa-",
            "store criteria instead of matching files");
    auto *duplicates = part<QToolButton>(panel, "DolphinFindCopies");
    auto *review = part<QToolButton>(panel, "DolphinReviewCopies");
    duplicates->click();
    until([&] { return review->isVisible() && list->model()->rowCount() == 2; }, "content match, not only size");
    for (int i = 0; i < 2; ++i)
        require(list->model()->index(i, 0).data().toString() != "finder-qa-B.zip", "different file excluded");
    review->click();
    auto *dialog = part<QDialog>(window, "DolphinCopiesReview");
    auto *tree = dialog->findChild<QTreeWidget *>();
    require(tree && tree->topLevelItemCount() == 1 && tree->topLevelItem(0)->childCount() == 1 &&
            tree->topLevelItem(0)->child(0)->checkState(0) == Qt::Unchecked, "review with no automatic removals");
    dialog->reject();
    key(field, Qt::Key_Escape);
    until([&] { return !list->isVisible() && field->text().isEmpty(); }, "leave local filter");
    pages->setCurrentWidget(other);
    wait(200);
    pages->setCurrentWidget(origin);
    wait(200);
    require(!list->isVisible() && field->text().isEmpty(), "Escape discards the parked query");
    for (const auto &name : QStringList{"A", "B", "C"})
        require(QFileInfo::exists(home + "/finder-qa-" + name + ".zip"), "cancel keeps all copies");
}
