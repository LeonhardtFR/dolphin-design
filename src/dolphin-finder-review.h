    // This review never preselects files for deletion. Each operation is
    // limited to secondary copies with a separately verified retained file.
    void reviewCopies()
    {
        if (groups.isEmpty() || scanning) return;
        auto *dialog = new QDialog(this);
        dialog->setObjectName("DolphinCopiesReview");
        dialog->setWindowTitle(label("Review copies"));
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowModality(Qt::WindowModal);
        dialog->resize(580, 420);
        auto *column = new QVBoxLayout(dialog);
        auto *hint = new QLabel(label("Select copies to move to Trash. The first file in each group will be kept."), dialog);
        hint->setWordWrap(true);
        column->addWidget(hint);
        auto *tree = new QTreeWidget(dialog);
        tree->setItemDelegate(new DolphinChoiceDelegate(tree));
        tree->setHeaderHidden(true);
        tree->setRootIsDecorated(false);
        tree->setUniformRowHeights(true);
        tree->setTextElideMode(Qt::ElideMiddle);
        column->addWidget(tree, 1);
        for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
            const auto &urls = it.value();
            const auto &kept = urls.front();
            auto *parent = new QTreeWidgetItem(tree, {label("Keep") + QStringLiteral(" · ") + kept.toLocalFile()});
            parent->setIcon(0, QIcon::fromTheme("emblem-default"));
            parent->setToolTip(0, kept.toString(QUrl::PreferLocalFile));
            parent->setData(0, Qt::UserRole, it.key());
            for (int i = 1; i < urls.size(); ++i) {
                auto *child = new QTreeWidgetItem(parent, {urls.at(i).toLocalFile()});
                child->setToolTip(0, urls.at(i).toString(QUrl::PreferLocalFile));
                child->setCheckState(0, Qt::Unchecked);
                child->setData(0, Qt::UserRole, urls.at(i));
            }
        }
        tree->expandAll();
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, dialog);
        auto *trash = buttons->addButton(label("Move to Trash"), QDialogButtonBox::DestructiveRole);
        trash->setEnabled(false);
        buttons->button(QDialogButtonBox::Cancel)->setDefault(true);
        column->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
        connect(&model, &QAbstractItemModel::modelAboutToBeReset, dialog, &QDialog::reject);
        connect(tree, &QTreeWidget::itemChanged, dialog, [trash, waiting = 0](QTreeWidgetItem *item, int) mutable {
            if (item->parent())
                waiting += item->checkState(0) == Qt::Checked ? 1 : -1;
            trash->setEnabled(waiting > 0);
        });
        connect(trash, &QPushButton::clicked, dialog, [this, tree, dialog, trash, hint] {
            auto candidates = model.candidates();
            QList<QUrl> chosen;
            DolphinDuplicates::Groups expected;
            QSet<QUrl> check;
            for (int i = 0; i < tree->topLevelItemCount(); ++i) {
                auto *row = tree->topLevelItem(i);
                const auto hash = row->data(0, Qt::UserRole).toByteArray();
                for (int j = 0; j < row->childCount(); ++j) {
                    auto *item = row->child(j);
                    if (item->checkState(0) != Qt::Checked) continue;
                    const auto url = item->data(0, Qt::UserRole).toUrl();
                    const auto originals = groups.value(hash);
                    if (originals.isEmpty() || !originals.contains(url) || url == originals.first()) return;
                    if (expected[hash].isEmpty()) {
                        expected[hash].append(originals.first());
                        check.insert(originals.first());
                    }
                    expected[hash].append(url);
                    check.insert(url);
                    chosen.append(url);
                }
            }
            if (chosen.isEmpty()) return;
            for (auto &urls : candidates)
                urls.removeIf([&](const QUrl &url) { return !check.contains(url); });
            tree->setEnabled(false);
            trash->setEnabled(false);
            hint->setText(label("Comparing files…"));
            auto *watcher = new QFutureWatcher<DolphinDuplicates::Groups>(dialog);
            connect(dialog, &QDialog::finished, watcher, &QFutureWatcherBase::cancel);
            connect(watcher, &QFutureWatcherBase::finished, dialog, [this, watcher, expected, chosen, dialog, hint] {
                if (!dialog->isVisible() || watcher->isCanceled()) return;
                if (watcher->result() != expected) {
                    hint->setText(label("Files have changed. Nothing was moved."));
                    return;
                }
                dialog->accept();
                // Only KDE's reversible trash operation. No fallback to Delete.
                auto *job = KIO::trash(chosen);
                KIO::FileUndoManager::self()->recordCopyJob(job);
                connect(job, &KJob::result, this, [this](KJob *job) {
                    if (job->error() && job->error() != KJob::KilledJobError)
                        QMessageBox::warning(this, label("Move to Trash"), job->errorString());
                });
            });
            watcher->setFuture(DolphinDuplicates::start(std::move(candidates)));
        });
        dialog->open();
    }
