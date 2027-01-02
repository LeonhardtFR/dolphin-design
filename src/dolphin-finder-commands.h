    // Keep the native recursive search and its URL history intact. The small
    // filter button opts into an immediate filter on the current listing,
    // including the case where no name has been entered.
    QPointer<QWidget> finderView;
    QUrl finderFolder;
    QPointer<QAction> finderAction;
    int finderRequest = 0;

    QList<QUrl> finderSelection()
    {
        if (!inSearch || !searchPanel || !observedSearchView ||
            activeFileView() != observedSearchView || currentLocation() != observedSearchUrl ||
            searchApi.url(observedSearchView) != observedSearchUrl)
            return {};
        return searchPanel->selectedUrls();
    }

    void setupFinder()
    {
        if (finderAction || !searchInput || !searchPanel) return;
        finderAction = searchInput->addAction(QIcon::fromTheme("view-filter-symbolic",
            QIcon::fromTheme("view-filter", QIcon::fromTheme("preferences-system-symbolic"))), QLineEdit::TrailingPosition);
        finderAction->setObjectName("DolphinSearchFilters");
        finderAction->setText(label("Search filters"));
        finderAction->setToolTip(finderAction->text());
        connect(finderAction, &QAction::triggered, this, [this] {
            if (inSearch) {
                searchPanel->focusFilters();
                return;
            }
            const auto url = currentLocation();
            auto *view = activeFileView();
            if (!url.isValid() || inComputer || !view || searchApi.url(view) != url) return;
            ++finderRequest;
            finderFolder = url;
            finderView = view;
            searchExpanded = true;
            updateSearchMode();
            updateNavigation();
            refresh.start();
        });
        connect(searchInput, &QLineEdit::textEdited, this, [this] {
            if (finderView && inSearch) searchRefresh.start();
        });
        connect(searchPanel->save, &QToolButton::clicked, this, [this] {
            if (!inSearch || !observedSearchView || currentLocation() != observedSearchUrl) return;
            const QUrlQuery query(observedSearchUrl);
            const auto folder = finderView ? finderFolder : QUrl(query.queryItemValue("url", QUrl::FullyDecoded));
            if (!folder.isLocalFile() || !folder.host().isEmpty()) return;
            const auto term = finderView ? searchInput->text().trimmed() : query.queryItemValue("search", QUrl::FullyDecoded);
            const DolphinFinder::Search snapshot{folder, term, searchPanel->filterIndexes(), bool(finderView)};
            auto *dialog = new QInputDialog(window);
            dialog->setObjectName("DolphinSaveSearchDialog");
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            dialog->setWindowModality(Qt::WindowModal);
            dialog->setWindowTitle(label("Save search"));
            dialog->setLabelText(label("Search name"));
            dialog->setTextValue(searchPanel->suggestedName(term));
            if (auto *edit = dialog->findChild<QLineEdit *>()) edit->setMaxLength(60);
            dialog->setOkButtonText(label("Save"));
            dialog->setCancelButtonText(label("Cancel"));
            connect(dialog, &QInputDialog::textValueSelected, this, [this, snapshot](const QString &name) {
                if (name.trimmed().isEmpty()) return;
                if (!DolphinFinder::save(name, snapshot)) {
                    QMessageBox::warning(window, label("Save search"),
                        label("Cannot save this search. Check permissions or remove an old search (64 maximum)."));
                    return;
                }
                syncFinderSidebar();
                QToolTip::showText(searchPanel->save->mapToGlobal(QPoint(0, 0)), label("Search saved"), window);
            });
            dialog->open();
        });
    }

    void openFinderSearch(const QString &id)
    {
        if (!customSearch || !searchInput || !searchPanel || !tabs || !tabs->currentWidget()) return;
        const auto search = DolphinFinder::get(id);
        if (!search.folder.isValid() || !search.folder.isLocalFile() || !search.folder.host().isEmpty() ||
            search.folder == dolphinComputerUrl() || !QFileInfo(search.folder.toLocalFile()).isDir()) {
            QToolTip::showText(QCursor::pos(), label("Cannot open the saved folder."), window);
            return;
        }
        const bool local = search.local || search.query.isEmpty();
        const auto target = local ? search.folder : finderUrl(search.query, search.folder);
        const QPointer<QWidget> tab = tabs->currentWidget();
        auto *timer = new QTimer(this);
        timer->setInterval(25);
        connect(timer, &QTimer::timeout, this, [this, timer, request = ++finderRequest, search,
                                              target, tab, local, attempts = 0]() mutable {
            if (request != finderRequest || !tab || !tabs || tabs->currentWidget() != tab || ++attempts > 100) {
                timer->deleteLater();
                return;
            }
            auto *view = activeFileView();
            if (!view || currentLocation() != target || searchApi.url(view) != target) return;
            timer->stop();
            timer->deleteLater();
            if (local) {
                finderFolder = target;
                finderView = view;
            }
            if (!local) tab->setProperty("dolphinSearchBase", search.folder);
            searchInput->setText(search.query);
            searchExpanded = true;
            updateSearchMode();
            searchPanel->setFilterIndexes(search.filters);
            updateSearchResults();
            refresh.start();
        });
        if (target != currentLocation()) openUrl(target);
        timer->start();
    }
