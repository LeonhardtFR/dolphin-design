// Local search shortcuts are private to the account, never part of a theme or
// a shareable preset. A shortcut stores criteria, never its results.
struct DolphinFinder {
    struct Search {
        QUrl folder;
        QString query;
        QVariantList filters;
        bool local = true; // immediate folder contents, not filenamesearch:
    };

    static QString path() { return designConfigPath("dolphin-searches.json"); }

    static QList<QPair<QString, QString>> saved()
    {
        QList<QPair<QString, QString>> result;
        const auto entries = designReadJson(path());
        for (auto it = entries.constBegin(); it != entries.constEnd() && result.size() < 64; ++it) {
            const auto title = it.value().toObject().value("name").toString().trimmed();
            if (it.key().startsWith("s-") && !title.isEmpty())
                result.append({it.key(), title.left(60)});
        }
        result.append({QStringLiteral("today"), label("Modified today")});
        result.append({QStringLiteral("large"), label("Large files")});
        return result;
    }

    static bool save(const QString &name, const Search &search)
    {
        if (name.trimmed().isEmpty() || !search.folder.isLocalFile() || !search.folder.host().isEmpty()
            || !QDir::isAbsolutePath(search.folder.toLocalFile()))
            return false;
        QLockFile lock(path() + ".lock");
        if (!lock.tryLock(20)) return false;
        auto entries = designDocument(path());
        if (!entries || entries->size() >= 64) return false;
        const auto id = "s-" + QByteArray::number(QDateTime::currentMSecsSinceEpoch(), 16);
        if (entries->contains(QString::fromLatin1(id))) return false;
        entries->insert(QString::fromLatin1(id), QJsonObject{
            {"name", name.trimmed().left(60)}, {"path", search.folder.toLocalFile()},
            {"query", search.query.left(2048)}, {"local", search.local},
            {"filters", QJsonArray::fromVariantList(search.filters)}});
        return designWriteJson(path(), *entries);
    }

    static bool forget(const QString &id)
    {
        if (!id.startsWith("s-")) return false;
        QLockFile lock(path() + ".lock");
        if (!lock.tryLock(20)) return false;
        auto entries = designDocument(path());
        if (!entries || !entries->contains(id)) return false;
        entries->remove(id);
        return designWriteJson(path(), *entries);
    }

    static Search get(const QString &id)
    {
        if (id == "today" || id == "large") {
            const auto folder = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
            return {QUrl::fromLocalFile(folder), {}, {0, id == "today" ? 3 : 0, id == "large" ? 3 : 0, false}};
        }
        const auto entry = designReadJson(path()).value(id).toObject();
        auto folder = entry.value("path").toString();
        if (!id.startsWith("s-") || !QDir::isAbsolutePath(folder) || folder.contains(QChar::Null))
            return {};
        return {QUrl::fromLocalFile(folder), entry.value("query").toString().left(2048),
                entry.value("filters").toArray().toVariantList(), entry.value("local").toBool(true)};
    }
};

// Read only local, independent, regular files. Skip links, devices and FIFOs,
// including a file replaced between listing and open. Never trust a size or
// filename match. All file I/O here runs on the pool, not the GUI thread.
struct DolphinDuplicates {
    using Candidates = QMap<qint64, QList<QUrl>>;
    using Groups = QMap<QByteArray, QList<QUrl>>;

    using FileIds = QSet<QPair<quint64, quint64>>;

    static QByteArray digest(const QUrl &url, qint64 expected, const QPromise<Groups> &task, FileIds &seen)
    {
        if (!url.isLocalFile() || !url.host().isEmpty() || expected <= 0) return {};
        const auto path = QFile::encodeName(url.toLocalFile());
        struct stat initial{}, finalState{};
        if (path.contains('\0') || ::lstat(path.constData(), &initial) || !S_ISREG(initial.st_mode)
            || initial.st_size != expected || initial.st_nlink != 1)
            return {};
        const auto unchanged = [&] {
            return initial.st_dev == finalState.st_dev && initial.st_ino == finalState.st_ino
                && finalState.st_size == expected && initial.st_ctim.tv_sec == finalState.st_ctim.tv_sec
                && initial.st_ctim.tv_nsec == finalState.st_ctim.tv_nsec && finalState.st_nlink == 1;
        };
        const int fd = ::open(path.constData(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY);
        if (fd < 0) return {};
        QFile file;
        if (!file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
            ::close(fd);
            return {};
        }
        if (::fstat(fd, &finalState) || !unchanged()) return {};
        // A symlinked parent or a bind mount can expose a single file through
        // several paths even with st_nlink == 1. Count its open inode once.
        const QPair<quint64, quint64> id{finalState.st_dev, finalState.st_ino};
        if (seen.contains(id)) return {};
        QCryptographicHash hash(QCryptographicHash::Sha256);
        QByteArray buffer(128 * 1024, Qt::Uninitialized);
        for (qint64 remaining = expected; remaining > 0;) {
            if (task.isCanceled()) return {};
            const auto n = file.read(buffer.data(), qMin<qint64>(remaining, buffer.size()));
            if (n <= 0) return {};
            hash.addData(QByteArrayView(buffer.constData(), n));
            remaining -= n;
        }
        if (::lstat(path.constData(), &finalState) || !unchanged()) return {};
        seen.insert(id);
        return hash.result();
    }

    static Groups scan(const Candidates &candidates, const QPromise<Groups> &task)
    {
        Groups result;
        for (auto it = candidates.cbegin(); it != candidates.cend(); ++it) {
            if (it.value().size() < 2) continue;
            QMap<QByteArray, QList<QUrl>> sameSize;
            QSet<QUrl> visited;
            FileIds seen;
            for (const auto &url : it.value()) {
                if (task.isCanceled()) return {};
                if (visited.contains(url)) continue;
                visited.insert(url);
                auto hash = digest(url, it.key(), task, seen);
                if (!hash.isEmpty()) sameSize[hash].append(url);
            }
            for (auto group = sameSize.cbegin(); group != sameSize.cend(); ++group)
                if (group.value().size() > 1)
                    result.insert(group.key(), group.value());
        }
        return result;
    }

    static QFuture<Groups> start(Candidates candidates)
    {
        QPromise<Groups> task;
        task.start();
        auto future = task.future();
        QThreadPool::globalInstance()->start([items = std::move(candidates), task = std::move(task)]() mutable {
            const auto result = scan(items, task);
            if (!task.isCanceled()) task.addResult(result);
            task.finish();
        });
        return future;
    }
};
