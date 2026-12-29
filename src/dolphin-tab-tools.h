// The native page owns the marks. Moving a tab therefore never moves its
// metadata to a different folder. A snapshot can decorate restored local
// tabs, but never opens folders on startup or changes Dolphin's session.
class DolphinTabState final
{
public:
    DolphinTabState()
        : state(stateFile(), QSettings::IniFormat) {}

    ~DolphinTabState()
    {
        // Commit before releasing the slot for the next window or process.
        if (lease)
            state.sync();
    }

    static bool pinned(const QWidget *page)
    {
        return page && designFlag("tabs") && page->property("designTabPinned").toBool();
    }

    static QString group(const QWidget *page)
    {
        return page && designFlag("tabs") ? page->property("designTabGroup").toString() : QString();
    }

    static int color(const QWidget *page)
    {
        bool ok = false;
        const int n = page ? page->property("designTabColor").toInt(&ok) : -1;
        return ok && n >= 0 && n < 4 ? n : -1;
    }

    static bool folded(const QWidget *page)
    {
        return page && !group(page).isEmpty() && page->property("designTabFolded").toBool();
    }

    void visit(const QUrl &url)
    {
        if (!designFlag("recents") || probe)
            return;
        const auto path = url == dolphinComputerUrl() ? QString() : localFolder(url);
        if (path == previousVisit)
            return;
        previousVisit = path;
        if (path.isEmpty())
            return;
        auto paths = recentFolders();
        if (paths.value(0) == path)
            return;
        paths.removeAll(path);
        paths.prepend(path);
        state.setValue(QStringLiteral("recentFolders"), paths.mid(0, 15));
    }

    QStringList recentFolders() const
    {
        return state.value(QStringLiteral("recentFolders")).toStringList();
    }

    void clearHistory()
    {
        // Keep previousVisit, so repainting does not re-add the current directory.
        state.remove(QStringLiteral("recentFolders"));
        state.sync();
    }

    void sync(QTabWidget *tabs, const QList<QUrl> &locations)
    {
        if (!designFlag("tabs") || probe || locations.isEmpty() || locations.size() != tabs->count() ||
                !tabs->window()->isVisible())
            return;
        // A per-window snapshot preserves occurrences of identical paths,
        // including an unmarked tab next to a marked copy. Never store local
        // paths, search expressions or remote credentials in the annotation.
        QByteArray layout;
        QList<bool> local;
        for (const auto &url : locations) {
            if (url.isEmpty())
                return; // A page is still being restored by Dolphin.
            const auto path = localFolder(url);
            local.append(!path.isEmpty());
            layout.append(path.toUtf8()).append(char(0));
        }
        const auto fingerprint = QCryptographicHash::hash(layout, QCryptographicHash::Sha256);
        if (!initialized) {
            initialized = true;
            const auto saved = claimSlot(fingerprint);
            for (int i = 0; i < tabs->count(); ++i) {
                auto *page = tabs->widget(i);
                const auto mark = saved.value(QString::number(i)).toMap();
                if (local.at(i) && !mark.isEmpty() && !page->property("designTabPinned").isValid() &&
                        !page->property("designTabGroup").isValid()) {
                    page->setProperty("designTabPinned", mark.value(QStringLiteral("pin")).toBool());
                    page->setProperty("designTabGroup", mark.value(QStringLiteral("group")).toString());
                    page->setProperty("designTabColor", mark.value(QStringLiteral("color"), -1).toInt());
                    page->setProperty("designTabFolded", mark.value(QStringLiteral("fold")).toBool());
                }
            }
        }
        if (!lease)
            return; // Read-only state directory. In-window actions still work.
        QVariantMap marks;
        for (int i = 0; i < tabs->count(); ++i) {
            const auto *page = tabs->widget(i);
            if (local.at(i) && (pinned(page) || !group(page).isEmpty()))
                marks.insert(QString::number(i), QVariantMap{{QStringLiteral("pin"), pinned(page)},
                                                           {QStringLiteral("group"), group(page)},
                                                           {QStringLiteral("color"), color(page)},
                                                           {QStringLiteral("fold"), folded(page)}});
        }
        if (marks == lastMarks && (marks.isEmpty() || fingerprint == lastFingerprint))
            return;
        if (marks.isEmpty())
            state.remove(slotKey);
        else
            state.setValue(slotKey, QVariantMap{{QStringLiteral("layout"), fingerprint},
                                                {QStringLiteral("marks"), marks}});
        lastMarks = marks;
        lastFingerprint = fingerprint;
    }

private:
    QVariantMap claimSlot(const QByteArray &fingerprint)
    {
        // Identical windows are resolved in opening order. A nonblocking
        // lease prevents a second window (or Dolphin process) reusing the
        // first one's snapshot even if they navigate to the same folder.
        if (!QDir().mkpath(QFileInfo(state.fileName()).absolutePath()))
            return {};
        state.sync();
        state.beginGroup(QStringLiteral("windows"));
        QList<int> matches;
        for (const auto &name : state.childKeys()) {
            bool ok = false;
            const int index = name.toInt(&ok);
            if (ok && index >= 0 && state.value(name).toMap().value(QStringLiteral("layout")).toByteArray() == fingerprint)
                matches.append(index);
        }
        state.endGroup();
        std::sort(matches.begin(), matches.end());

        // Reserve a matching snapshot first, otherwise use a vacant key.
        // No fixed number of old snapshots can disable future persistence.
        for (int fresh = 0; ; ) {
            const bool matching = !matches.isEmpty();
            const int i = matching ? matches.takeFirst() : fresh++;
            const auto key = QStringLiteral("windows/%1").arg(i);
            if (!matching && state.contains(key))
                continue;
            auto lock = std::make_unique<QLockFile>(state.fileName() + QStringLiteral(".%1.guard").arg(i));
            lock->setStaleLockTime(0);
            if (!lock->tryLock(0)) {
                if (lock->error() != QLockFile::LockFailedError)
                    return {};
                continue;
            }
            state.sync();
            const auto candidate = state.value(key).toMap();
            if (matching ? candidate.value(QStringLiteral("layout")).toByteArray() != fingerprint
                         : !candidate.isEmpty())
                continue;
            lease = std::move(lock);
            slotKey = key;
            lastFingerprint = fingerprint;
            lastMarks = candidate.value(QStringLiteral("marks")).toMap();
            return lastMarks;
        }
    }

public:
    static QString stateFile()
    {
        auto root = qEnvironmentVariable("XDG_STATE_HOME");
        if (!QDir::isAbsolutePath(root))
            root = QDir::homePath() + QStringLiteral("/.local/state");
        return root + QStringLiteral("/dolphin-design/tabs.ini");
    }

    static QString localFolder(const QUrl &url)
    {
        if (!url.isLocalFile() || !url.host().isEmpty() || !url.userInfo().isEmpty() ||
                url.hasQuery() || url.hasFragment() || !QDir::isAbsolutePath(url.toLocalFile()))
            return {};
        return QDir::cleanPath(url.toLocalFile());
    }

private:
    const bool probe = qEnvironmentVariableIsSet("DOLPHIN_DESIGN_PROBE");
    QSettings state;
    bool initialized = false;
    std::unique_ptr<QLockFile> lease;
    QString slotKey;
    QByteArray lastFingerprint;
    QVariantMap lastMarks;
    QString previousVisit;
};
