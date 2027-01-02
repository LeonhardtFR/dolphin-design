    #include "dolphin-finder-commands.h"

    static QUrl finderUrl(const QString &term, const QUrl &from)
    {
        QUrl url;
        url.setScheme(QStringLiteral("filenamesearch"));
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("search"), QString::fromLatin1(QUrl::toPercentEncoding(term)));
        query.addQueryItem(QStringLiteral("url"), QString::fromLatin1(QUrl::toPercentEncoding(from.toString())));
        query.addQueryItem(QStringLiteral("title"), QString::fromLatin1(QUrl::toPercentEncoding(label("Search: %1").arg(term))));
        url.setQuery(query);
        return url;
    }

    void submitSearch()
    {
        if (!searchInput || !searchPanel)
            return;
        if (finderView && inSearch) {
            updateSearchResults();
            return;
        }
        const auto current = currentLocation();
        const auto term = searchInput->text().trimmed();
        if (term.isEmpty() || !current.isValid())
            return;
        auto *tab = tabs ? tabs->currentWidget() : nullptr;
        const auto home = QUrl::fromLocalFile(QDir::homePath());
        QUrl base = current;
        if (current.scheme() == QLatin1String("filenamesearch")) {
            base = tab ? tab->property("dolphinSearchBase").toUrl() : QUrl();
            if (!base.isValid())
                base = QUrl(QUrlQuery(current).queryItemValue(QStringLiteral("url"), QUrl::FullyDecoded));
        }
        if (!base.isValid())
            base = home;
        if (tab)
            tab->setProperty("dolphinSearchBase", base);
        const auto from = current.scheme() != QLatin1String("filenamesearch") ||
            searchPanel->scope->currentIndex() == 0 ? base : home;
        const QUrl url = finderUrl(term, from);
        if (url == current)
            return;
        // Switching the stack first prevents the native search bar from
        // flashing while Dolphin handles the new URL synchronously.
        if (!inSearch)
            contentStack->setCurrentWidget(searchPanel);
        openUrl(url);
        if (!inSearch && currentLocation().scheme() != QLatin1String("filenamesearch"))
            contentStack->setCurrentWidget(nativeArea);
        refresh.start();
    }

    void hideNativeSearchBar(QWidget *view)
    {
        auto *container = view ? view->parentWidget() : nullptr;
        if (!container)
            return;
        for (auto *bar : container->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            // Dolphin 25.04 uses DolphinSearchBox. Its delayed search can
            // replace the title and clear a selection the user just made.
            if (!bar->inherits("Search::Bar") && !bar->inherits("DolphinSearchBox"))
                continue;
            if (!bar->isHidden() || bar->isEnabled()) {
                // The native pane is hidden behind our results, so Dolphin's
                // visibility check cannot close its bar when the URL changes.
                bar->setEnabled(false);
                bar->hide();
                if (bar->metaObject()->indexOfMethod("visibilityChanged(bool)") >= 0)
                    QMetaObject::invokeMethod(bar, "visibilityChanged", Qt::DirectConnection, Q_ARG(bool, false));
            }
            return;
        }
    }

    void leaveSearch()
    {
        const auto url = currentLocation();
        ++finderRequest;
        finderView = nullptr;
        searchExpanded = false;
        if (url.scheme() == QLatin1String("filenamesearch")) {
            hideNativeSearchBar(activeFileView());
            openUrl(searchBase(url));
        }
        if (searchInput) {
            searchInput->clear();
            searchInput->clearFocus();
        }
        updateSearchMode();
        updateNavigation();
        QTimer::singleShot(0, this, [this] {
            if (!inSearch && !searchExpanded && searchShortcut && searchShortcut->isVisible())
                searchShortcut->setFocus(Qt::ShortcutFocusReason);
        });
        refresh.start();
    }

    QUrl searchBase(const QUrl &url) const
    {
        if (url.scheme() != QLatin1String("filenamesearch")) return url;
        const auto *tab = tabs ? tabs->currentWidget() : nullptr;
        auto base = tab ? tab->property("dolphinSearchBase").toUrl() : QUrl();
        if (!base.isValid() || base.isEmpty())
            base = QUrl(QUrlQuery(url).queryItemValue(QStringLiteral("url"), QUrl::FullyDecoded));
        return base.isValid() && !base.isEmpty() ? base : QUrl::fromLocalFile(QDir::homePath());
    }

    void updateSearchMode()
    {
        if (!searchPanel || !searchInput)
            return;
        const auto url = currentLocation();
        const auto name = QStringLiteral("filenamesearch");
        setupFinder();
        auto *view = activeFileView();
        // A local filter has no URL of its own. Leave a draft on the
        // retiring view only, so changing folders and Escape discard it.
        constexpr auto localDraft = "dolphinLocalFilter";
        if (finderView && (view != finderView || url != finderFolder)) {
            if (view != finderView && finderView == observedSearchView &&
                searchApi.url(finderView) == finderFolder) {
                finderView->setProperty(localDraft, QVariantMap{
                    {QStringLiteral("folder"), finderFolder},
                    {QStringLiteral("text"), searchInput->text()},
                    {QStringLiteral("indexes"), searchPanel->filterIndexes()}});
            }
            finderView = nullptr;
        }
        QVariantList localFilters;
        if (view && !finderView && view != observedSearchView) {
            const auto draft = view->property(localDraft).toMap();
            if (!draft.isEmpty() && searchApi.url(view) == url) {
                view->setProperty(localDraft, QVariant());
                if (draft.value(QStringLiteral("folder")).toUrl() == url) {
                    finderView = view;
                    finderFolder = url;
                    searchInput->setText(draft.value(QStringLiteral("text")).toString());
                    localFilters = draft.value(QStringLiteral("indexes")).toList();
                    searchExpanded = true;
                }
            }
        }
        const bool local = finderView && finderView == view;
        const bool active = local || url.scheme() == name;
        const bool enteringSearch = active && (!inSearch || observedSearchView != view);
        // The panel is shared by the window. Park filters only when leaving
        // the search in another pane or tab, never on Escape in the same view.
        constexpr auto savedFilters = "dolphinSearchFilters";
        if (observedSearchView && observedSearchView != view && observedSearchUrl.scheme() == name) {
            observedSearchView->setProperty(savedFilters, QVariantMap{
                {QStringLiteral("url"), observedSearchUrl},
                {QStringLiteral("indexes"), searchPanel->filterIndexes()}});
        }
        if (active) {
            const QUrlQuery query(url);
            const auto term = local ? searchInput->text().trimmed() : query.queryItemValue(QStringLiteral("search"), QUrl::FullyDecoded);
            const auto scope = local ? url : QUrl(query.queryItemValue(QStringLiteral("url"), QUrl::FullyDecoded));
            if (observedSearchUrl != url || observedSearchView != view) {
                if (!local) hideNativeSearchBar(view);
                if (local) {
                    searchPanel->setFilterIndexes(localFilters);
                } else if (observedSearchView != view) {
                    const auto saved = view ? view->property(savedFilters).toMap() : QVariantMap{};
                    searchPanel->setFilterIndexes(saved.value(QStringLiteral("url")).toUrl() == url
                        ? saved.value(QStringLiteral("indexes")).toList() : QVariantList{});
                    if (view && !saved.isEmpty())
                        view->setProperty(savedFilters, QVariant());
                } else if (term != QUrlQuery(observedSearchUrl).queryItemValue(QStringLiteral("search"), QUrl::FullyDecoded)) {
                    // A change of scope alone should keep the existing filters.
                    searchPanel->setFilterIndexes({});
                }
                observedSearchUrl = url;
                observedSearchView = view;
                if (searchInput->text() != term)
                    searchInput->setText(term);
                if (auto *tab = tabs ? tabs->currentWidget() : nullptr;
                    !local && tab && !tab->property("dolphinSearchBase").toUrl().isValid())
                    tab->setProperty("dolphinSearchBase", scope);
                {
                    const QSignalBlocker block(searchPanel->scope);
                    searchPanel->scope->setCurrentIndex(!local && scope == QUrl::fromLocalFile(QDir::homePath()) ? 1 : 0);
                }
                searchPanel->setScope(scope, local);
                searchPanel->setQuery(term);
                searchPanel->setResults({}, false);
                searchRefresh.start();
            }
        } else if (inSearch) {
            if (observedSearchUrl.scheme() == name) hideNativeSearchBar(observedSearchView);
            searchRefresh.stop();
            searchPanel->setFilterIndexes({});
            searchPanel->setResults({}, true);
            searchInput->clear();
            observedSearchUrl.clear();
            searchExpanded = false;
            observedSearchView = nullptr;
        }
        if (active != inSearch) {
            inSearch = active;
            contentStack->setCurrentWidget(active ? static_cast<QWidget *>(searchPanel) : nativeArea.data());
            if (!active && searchPanel->list->hasFocus() && nativeArea) {
                nativeArea->setFocus(Qt::OtherFocusReason);
            }
        }
        if (enteringSearch) {
            // Until the first batch arrives there are no actionable rows.
            syncSearchSelection();
            // Dolphin also focuses its hidden file view when switching
            // directly between two searches. Keep Escape in the visible UI.
            QTimer::singleShot(0, this, [this] {
                if (inSearch && searchInput && searchInput->isVisible() && !QApplication::activePopupWidget())
                    searchInput->setFocus(Qt::ShortcutFocusReason);
            });
        }
    }

    void updateSearchResults()
    {
        if (!inSearch || !searchPanel)
            return;
        const auto *view = activeFileView();
        if (view && view == observedSearchView && searchApi.url(view) == observedSearchUrl) {
            if (finderView == view) searchPanel->setQuery(searchInput->text().trimmed());
            searchPanel->setResults(searchApi.items(view), finderView == view ||
                                    view->property("dolphinLoadedSearch").toUrl() == observedSearchUrl);
        }
    }

    bool syncSearchSelection()
    {
        if (!inSearch || syncingSearch || !searchPanel || !observedSearchView ||
            observedSearchView != activeFileView() || searchApi.url(observedSearchView) != observedSearchUrl ||
            currentLocation() != observedSearchUrl)
            return false;
        const QScopedValueRollback guard(syncingSearch, true);
        const auto urls = searchPanel->selectedUrls();
        if (searchApi.mirror(observedSearchView, urls))
            return true;
        // Avoid recursively changing the selection inside selectionChanged.
        // Only clear the failed batch if it still belongs to this query.
        QTimer::singleShot(0, this, [this, urls, view = observedSearchView, query = observedSearchUrl] {
            if (inSearch && view && view == observedSearchView && query == observedSearchUrl &&
                searchPanel && urls == searchPanel->selectedUrls()) {
                searchPanel->list->clearSelection();
                searchRefresh.start();
                QToolTip::showText(QCursor::pos(), label("Results changed. Select the files again."), window);
            }
        });
        return false;
    }

    void openSearchItem(const QUrl &url, bool directory)
    {
        if (!url.isValid())
            return;
        if (directory)
            openUrl(url);
        else
            QDesktopServices::openUrl(url);
    }

    void searchContextMenu(const QPoint &point)
    {
        if (!inSearch || !searchPanel)
            return;
        auto *list = searchPanel->list;
        const auto row = list->indexAt(point);
        if (!row.isValid())
            return;
        const auto url = row.data(DolphinSearchResults::Url).toUrl();
        const bool directory = row.data(DolphinSearchResults::Directory).toBool();
        if (!list->selectionModel()->isSelected(row))
            list->selectionModel()->setCurrentIndex(row, QItemSelectionModel::ClearAndSelect);
        if (!url.isValid() || !syncSearchSelection())
            return;
        // Dolphin normally delays the edit-action update. Flush it before
        // reading permissions, just as its native context menu does.
        const QPointer<QWidget> view = observedSearchView;
        const auto query = observedSearchUrl;
        const auto urls = searchPanel->selectedUrls();
        if (!urls.contains(url))
            return;
        if (searchApi.notify)
            searchApi.notify(view);
        auto *menu = new QMenu(list);
        menu->setObjectName(QStringLiteral("DolphinSearchMenu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        // Results can arrive, reorder or disappear while a menu is open.
        // Never retain an index across that event loop, even a persistent one.
        const auto valid = [this, view, query, urls] {
            if (view && view == observedSearchView && query == observedSearchUrl &&
                searchPanel && urls == searchPanel->selectedUrls() && syncSearchSelection())
                return true;
            QToolTip::showText(QCursor::pos(), label("Results changed. Select the files again."), window);
            return false;
        };
        const auto add = [this, menu, valid](const QIcon &icon, const QString &title, auto action) {
            auto *item = menu->addAction(icon, title);
            connect(item, &QAction::triggered, this, [valid, action] {
                if (valid())
                    action();
            });
            return item;
        };
        const auto native = [this, add](const char *id, const QString &title) {
            const QPointer<QAction> action = nativeAction(id);
            if (!action || !action->isVisible())
                return;
            auto *item = add(action->icon(), title, [action] {
                if (action && action->isEnabled() && action->isVisible())
                    action->trigger();
            });
            item->setEnabled(action->isEnabled());
            connect(action, &QAction::enabledChanged, item, &QAction::setEnabled);
        };
        if (urls.size() == 1) {
            add(QIcon::fromTheme(QStringLiteral("document-open-symbolic")), label("Open"),
                [this, url, directory] { openSearchItem(url, directory); });
            if (directory && places)
                add(QIcon::fromTheme(QStringLiteral("tab-new-symbolic")), label("Open in new tab"),
                    [this, url] { openDriveTab(url); });
            add(QIcon::fromTheme(QStringLiteral("go-up-symbolic")), label("Open parent folder"),
                [this, url] { openUrl(url.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash)); });
            menu->addSeparator();
        } else {
            menu->addSection(label("%1 selected").arg(urls.size()));
        }
        native("edit_cut", label("Cut"));
        native("edit_copy", label("Copy"));
        add(QIcon::fromTheme(QStringLiteral("edit-copy-path-symbolic")),
            urls.size() == 1 ? label("Copy path") : label("Copy paths"), [urls] {
                QStringList paths;
                for (const auto &entry : urls)
                    paths << entry.toDisplayString(QUrl::PreferLocalFile | QUrl::RemovePassword);
                QApplication::clipboard()->setText(paths.join(QLatin1Char('\n')));
            })->setObjectName(QStringLiteral("DolphinCopyResultPath"));
        menu->addSeparator();
        // A single-item rename can start an inline editor in the hidden view.
        // Batch rename always uses Dolphin's dialog.
        if (urls.size() > 1)
            native("renamefile", label("Rename…"));
        native("movetotrash", label("Move to Trash"));
        native("properties", label("Properties"));
        menu->addSeparator();
        menu->addAction(label("Select all results"), this, [this, valid] {
            if (valid())
                searchPanel->selectVisible(false);
        });
        menu->addAction(label("Invert selection"), this, [this, valid] {
            if (valid())
                searchPanel->selectVisible(true);
        });
        menu->popup(list->viewport()->mapToGlobal(point));
    }

    void setupSearch(QWidget *center)
    {
        if (!customSearch)
            return;
        searchPanel = new DolphinSearchPanel(center, [owner = QPointer<WindowLayout>(this)] {
            if (owner && owner->inSearch) {
                owner->syncSearchSelection();
                owner->refresh.start();
            }
        });
        contentStack->addWidget(searchPanel);
        connect(&nativeSearchChanges, &QSignalMapper::mappedObject, this, [this](QObject *view) {
            if (inSearch && view == observedSearchView)
                syncSearchSelection();
        });
        nativeSelectAll = nativeAction("edit_select_all");
        nativeInvert = nativeAction("invert_selection");
        for (auto *action : {nativeSelectAll.data(), nativeInvert.data()}) {
            if (!action)
                continue;
            action->installEventFilter(this);
            // The Edit menu can trigger the native action directly, bypassing
            // Shortcut events. Restrict its effect to the filtered result set.
            connect(action, &QAction::triggered, this, [this, action] {
                if (!inSearch || !searchPanel)
                    return;
                if (!qobject_cast<QLineEdit *>(QApplication::focusWidget()))
                    searchPanel->selectVisible(action == nativeInvert);
                syncSearchSelection();
            });
        }
        // Completion belongs to one URL in one view. Background tabs can finish
        // while a different query is still receiving results.
        connect(&loadingStarted, &QSignalMapper::mappedObject, this, [](QObject *view) {
            view->setProperty("dolphinLoadedSearch", QVariant());
        });
        connect(&loadingFinished, &QSignalMapper::mappedObject, this, [this](QObject *view) {
            const auto url = searchApi.url(view);
            if (url.scheme() == QLatin1String("filenamesearch")) {
                view->setProperty("dolphinLoadedSearch", url);
                if (view == observedSearchView)
                    searchRefresh.start();
            }
        });
        auto *escape = new QShortcut(QKeySequence(Qt::Key_Escape), searchPanel);
        escape->setContext(Qt::WidgetWithChildrenShortcut);
        connect(escape, &QShortcut::activated, this, [this] { leaveSearch(); });
        connect(searchPanel->scope, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
            if (inSearch)
                submitSearch();
        });
        auto *list = searchPanel->list;
        connect(list, &QListView::activated, this, [this](const QModelIndex &item) {
            if (QApplication::keyboardModifiers() & (Qt::ControlModifier | Qt::ShiftModifier))
                return;
            openSearchItem(item.data(DolphinSearchResults::Url).toUrl(), item.data(DolphinSearchResults::Directory).toBool());
        });
        connect(list, &QListView::customContextMenuRequested, this, &WindowLayout::searchContextMenu);
    }
