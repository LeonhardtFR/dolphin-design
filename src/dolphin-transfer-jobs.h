#pragma once

#include <KIO/CopyJob>
#include <KIO/DeleteJob>
#include <QEvent>
#include <KIO/JobTracker>
#include <KJobTrackerInterface>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFutureWatcher>
#include <QHash>
#include <QPointer>
#include <QPromise>
#include <QThread>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <functional>
#include <sys/stat.h>

// Short-lived visual feedback. Keep removals out of transfer history.
struct DolphinRemovalEvent final : QEvent {
    static QEvent::Type kind()
    {
        static const auto id=static_cast<QEvent::Type>(QEvent::registerEventType());
        return id;
    }
    DolphinRemovalEvent(bool toTrash, const QList<QUrl> &items)
        : QEvent(kind()), trashed(toTrash), count(int(items.size())),
          name(count==1 ? items.first().fileName() : QString()) {}
    const bool trashed;
    const int count;
    const QString name;
};

// Session-only snapshots. Never store a job pointer in a window or persist a URL.
struct DolphinTransfer {
    enum State { Running, Paused, Done, Failed, Cancelled };
    quint64 id = 0, batch = 0, bytes = 0, total = 0, speed = 0;
    int percent = 0, sourceCount = 0;
    State state = Running;
    bool moving = false, extracting = false, canPause = false, canCancel = false, canRetry = false;
    QString name, destination, error;
    QUrl destUrl;

    bool active() const { return state == Running || state == Paused; }
};

// KIO has a single tracker per process. Keep the existing Plasma tracker and
// its notifications intact, even for jobs unrelated to file transfers.
class DolphinTransferJobs final : public KJobTrackerInterface
{
public:
    static DolphinTransferJobs *instance()
    {
        static QPointer<DolphinTransferJobs> tracker;
        if (!tracker)
            tracker = new DolphinTransferJobs(QCoreApplication::instance());
        return tracker;
    }

    ~DolphinTransferJobs() override
    {
        // A later KDE tracker may already have taken over. If the previous
        // one died first, the null QPointer restores KIO's default tracker.
        if (KIO::getJobTracker() == this)
            KIO::setJobTracker(native.data());
    }

    const QList<DolphinTransfer> &items() const { return rows; }

    void watch(QObject *receiver, std::function<void()> changed)
    {
        connect(&changes, &QTimer::timeout, receiver, std::move(changed));
    }

    bool pause(quint64 id, bool paused)
    {
        auto job = activeJobs.value(id);
        if (!job || !job->capabilities().testFlag(KJob::Suspendable))
            return false;
        if (job->isSuspended() == paused)
            return true;
        return paused ? job->suspend() : job->resume();
    }

    bool cancel(quint64 id)
    {
        auto job = activeJobs.value(id);
        return job && job->capabilities().testFlag(KJob::Killable) && job->kill(KJob::EmitResult);
    }

    // Only restart a single, unchanged local file. Revalidate identities
    // asynchronously so an unplugged volume cannot redirect a retry to the
    // empty mount directory. KIO still owns the file conflict dialog.
    bool retry(quint64 id)
    {
        auto *row = find(id);
        if (!row || !row->canRetry || !retries.contains(id))
            return false;
        row->canRetry = false;
        const auto old = retries.take(id);
        inspect(old, [this, old, id](const Identity &current) {
            if (!find(id))
                return; // dismissed while checking
            if (current.valid && current == old.identity) {
                dismiss(id);
                KIO::copyAs(old.source, old.target, KIO::DefaultFlags);
            } else {
                changed();
            }
        });
        changed();
        return true;
    }

    void clearFinished()
    {
        for (auto i = rows.size(); i-- > 0;)
            if (!rows.at(i).active() && rows.at(i).state != DolphinTransfer::Failed)
                remove(i);
        changed();
    }

    void dismiss(quint64 id)
    {
        for (qsizetype i = 0; i < rows.size(); ++i) {
            if (rows.at(i).id == id && !rows.at(i).active()) {
                remove(i);
                changed();
                return;
            }
        }
    }

    void registerJob(KJob *job) override
    {
        if (job && QThread::currentThread() == thread() && job->thread() == thread()) {
            if (auto *copy = qobject_cast<KIO::CopyJob *>(job)) {
                if (copy->destUrl().scheme()==QLatin1String("trash"))
                    watchRemoval(copy);
                else
                    observe(copy);
            } else if (auto *deletion=qobject_cast<KIO::DeleteJob *>(job))
                watchRemoval(deletion);
            // Match the operation, never a translated menu title or a
            // process name. Leave unrelated and nested jobs to KDE.
            else if (!activeJobs.key(job) && extractionJob(job))
                observeExtraction(job);
        }
        if (native)
            native->registerJob(job);
    }

    void unregisterJob(KJob *job) override
    {
        // The native tracker handles its own finished() connection. A manual
        // unregister is not a request to cancel or complete an active copy.
        if (native)
            native->unregisterJob(job);
    }

private:
    explicit DolphinTransferJobs(QObject *app)
        : KJobTrackerInterface(app), native(KIO::getJobTracker())
    {
        changes.setSingleShot(true);
        changes.setInterval(60);
        clock.start();
        rates.setInterval(600);
        connect(&rates, &QTimer::timeout, this, &DolphinTransferJobs::sampleRates);
        KIO::setJobTracker(this);
    }

    struct Identity {
        bool valid = false;
        quint64 device = 0, inode = 0, size = 0, targetDevice = 0, targetDirectory = 0;
        qint64 modified = 0, nanos = 0;
        bool operator==(const Identity &) const = default;
    };
    struct Retry {
        QUrl source, target;
        Identity identity;
    };

    QPointer<KJobTrackerInterface> native;
    struct Sample {
        quint64 bytes;
        qint64 at, nativeAt = -5000;
    };
    QElapsedTimer clock;
    QHash<quint64, Sample> samples;
    QTimer changes, rates;
    quint64 serial = 0, currentBatch = 0;
    QList<DolphinTransfer> rows;
    QHash<quint64, QPointer<KJob>> activeJobs;
    QHash<quint64, Retry> retries;

    void changed()
    {
        if (!changes.isActive())
            changes.start();
    }

    DolphinTransfer *find(quint64 id)
    {
        for (auto &row : rows)
            if (row.id == id)
                return &row;
        return nullptr;
    }

    void remove(qsizetype index)
    {
        retries.remove(rows.at(index).id);
        rows.removeAt(index);
    }

    static QString displayName(QUrl url)
    {
        url = url.adjusted(QUrl::StripTrailingSlash);
        if (!url.fileName().isEmpty())
            return url.fileName();
        return url.isLocalFile() ? QStringLiteral("/") : url.host();
    }

    static void progress(DolphinTransfer &row, const KJob *job)
    {
        row.total = job->totalAmount(KJob::Bytes);
        row.bytes = job->processedAmount(KJob::Bytes);
        row.percent = int(qMin(100UL, job->percent()));
        row.canPause = job->capabilities().testFlag(KJob::Suspendable);
        row.canCancel = job->capabilities().testFlag(KJob::Killable);
        row.state = job->isSuspended() ? DolphinTransfer::Paused : DolphinTransfer::Running;
        if (row.state == DolphinTransfer::Paused)
            row.speed = 0;
    }

    // Some KIO workers emit byte totals without emitting speed(), notably
    // recursive copies. Measure only active time and discard idle intervals.
    void resetSample(const DolphinTransfer &row)
    {
        if (row.state == DolphinTransfer::Running) {
            samples.insert(row.id, {row.bytes, clock.elapsed()});
            if (!rates.isActive())
                rates.start();
        } else {
            samples.remove(row.id);
            if (samples.isEmpty())
                rates.stop();
        }
    }

    void sampleRates()
    {
        const auto now = clock.elapsed();
        for (auto &row : rows) {
            auto it = samples.find(row.id);
            if (it == samples.end() || now - it->at < 400)
                continue;
            const quint64 delta = row.bytes > it->bytes ? row.bytes - it->bytes : 0;
            const auto measured = quint64(qMin(double(INT64_MAX), double(delta) * 1000. / (now - it->at)));
            it->at = now;
            it->bytes = row.bytes;
            if (now - it->nativeAt >= 1500 && row.speed != measured) {
                row.speed = measured;
                changed();
            }
        }
    }

    DolphinTransfer &track(KJob *job, bool extracting)
    {
        const auto id = ++serial;
        // Keep history separate from the totals of the next concurrent group.
        if (activeJobs.isEmpty())
            currentBatch = id;
        auto &row = rows.emplaceFront();
        row.id = id;
        row.batch = currentBatch;
        row.extracting = extracting;
        progress(row, job);
        activeJobs.insert(id, job);
        if (!extracting) resetSample(row);
        const auto update = [this, id](KJob *j) {
            if (auto *r = find(id); r && r->active()) {
                const auto before = r->state;
                progress(*r, j);
                if (before != r->state && (!r->extracting || qobject_cast<KIO::CopyJob *>(j)))
                    resetSample(*r);
                changed();
            }
        };
        connect(job, &KJob::suspended, this, update);
        connect(job, &KJob::resumed, this, update);
        connect(job, &KJob::totalAmountChanged, this, update);
        connect(job, &KJob::processedAmountChanged, this, update);
        connect(job, &KJob::percentChanged, this, update);
        connect(job, &KJob::speed, this, [this, id](KJob *, unsigned long speed) {
            if (auto *r = find(id); r && r->state == DolphinTransfer::Running) {
                if (speed && samples.contains(id))
                    samples[id].nativeAt = clock.elapsed();
                r->speed = speed;
                changed();
            }
        });
        connect(job, &KJob::finished, this, [this, id](KJob *j) { finish(id, j); });
        changed();
        return row;
    }

    static bool extractionJob(KJob *job)
    {
        // Ark's aggregate job may represent a selection of several archives.
        if (job->inherits("BatchExtract") && job->inherits("KCompositeJob"))
            return true;
        // Other in-process plugins can expose a top-level extraction KJob.
        // Never count a decoder or a temporary preview as another transfer.
        if (qobject_cast<KJob *>(job->parent())) return false;
        const QByteArrayView type(job->metaObject()->className());
        const auto operation=type.sliced(type.lastIndexOf(':')+1);
        return operation=="ExtractJob" || operation=="ExtractionJob" || operation=="BatchExtractJob"
            || operation=="UnpackJob";
    }

    static bool archiveEntry(const QUrl &url)
    {
        const auto scheme=url.scheme();
        return scheme=="zip" || scheme=="tar" || scheme=="7z" || scheme=="ar" || scheme=="archive";
    }

    void observeExtraction(KJob *job)
    {
        const auto id = track(job, true).id;
        // The labels and title are localized. Ark supplies the local source and
        // destination as values and refreshes them as each archive starts.
        using Field = QPair<QString, QString>;
        connect(job, &KJob::description, this,
                [this, id](KJob *, const QString &, const Field &from, const Field &to) {
            auto *row = find(id);
            if (!row || !row->active()) return;
            const auto localUrl = [](const QString &value) {
                if (value.startsWith('/')) return QUrl::fromLocalFile(value);
                const QUrl url(value);
                return url.isLocalFile() && url.host().isEmpty() && url.path().startsWith('/')
                     ? QUrl::fromLocalFile(url.toLocalFile()) : QUrl();
            };
            row->name = displayName(localUrl(from.second));
            row->sourceCount = 1;
            row->destUrl = localUrl(to.second);
            row->destination = displayName(row->destUrl);
            changed();
        });
    }

    void watchRemoval(KJob *job)
    {
        // The parent is only set after registerJob returns. A move can also
        // issue a DeleteJob internally, so require a real Dolphin removal.
        connect(job,&KJob::result,this,[](KJob *done) {
            if (done->error()!=KJob::NoError || !done->parent() ||
                !done->parent()->inherits("KIO::DeleteOrTrashJob")) return;
            auto *owner=done->parent()->parent();
            while (owner && !owner->inherits("DolphinMainWindow")) owner=owner->parent();
            if (!owner) return;
            auto *trash=qobject_cast<KIO::CopyJob *>(done);
            const auto urls=trash ? trash->srcUrls() : static_cast<KIO::DeleteJob *>(done)->urls();
            if (urls.isEmpty()) return;
            DolphinRemovalEvent event(trash!=nullptr,urls);
            QCoreApplication::sendEvent(owner,&event);
        });
    }

    void observe(KIO::CopyJob *job)
    {
        const auto mode = job->operationMode();
        const auto sources = job->srcUrls();
        const auto dest = job->destUrl();
        if (mode == KIO::CopyJob::Link || sources.isEmpty() || dest.scheme() == QLatin1String("trash")
            || sources.first().scheme() == QLatin1String("trash") || activeJobs.key(job) != 0)
            return;
        auto &row = track(job, false);
        // Dragging or pasting entries from a KIO archive is also an extraction.
        // Copying a local .zip file itself is still just an ordinary copy.
        row.extracting = mode == KIO::CopyJob::Copy && !archiveEntry(dest)
            && std::all_of(sources.cbegin(), sources.cend(), archiveEntry);
        const auto id = row.id;
        row.moving = mode == KIO::CopyJob::Move;
        row.name = displayName(sources.first());
        row.sourceCount = int(sources.size());
        row.destUrl = dest.adjusted(QUrl::RemoveUserInfo | QUrl::RemoveQuery | QUrl::RemoveFragment);
        row.destination = displayName(dest);
        if (sources.size() == 1) {
            // copyAs() and moveAs() may have been given a file URL. The
            // "Open destination" action always points at its containing folder.
            connect(job, &KIO::CopyJob::copyingDone, this,
                    [this, id, first = sources.first()](KIO::Job *, const QUrl &s, const QUrl &d,
                                                      const QDateTime &, bool folder, bool) {
                if (folder || s != first)
                    return;
                if (auto *r = find(id)) {
                    r->destUrl = d.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash
                                            | QUrl::RemoveUserInfo | QUrl::RemoveQuery | QUrl::RemoveFragment);
                    r->destination = displayName(r->destUrl);
                }
            }, Qt::SingleShotConnection);
        }
        if (!row.moving && sources.size() == 1 && sources.first().isLocalFile() && dest.isLocalFile()
            && sources.first().host().isEmpty() && dest.host().isEmpty()) {
            // Use the actual target emitted by KIO, not a reconstruction that
            // could confuse copy() with copyAs(), or a file with its parent.
            connect(job, &KIO::CopyJob::copying, this,
                    [this, id, first = sources.first()](KIO::Job *, const QUrl &s, const QUrl &d) {
                if (s != first || !d.isLocalFile() || !d.host().isEmpty() || d.fileName().isEmpty()
                    || d.fileName() != s.fileName() || !activeJobs.contains(id))
                    return;
                const Retry copy{s, d, {}};
                inspect(copy, [this, id, copy](const Identity &identity) {
                    if (identity.valid && activeJobs.contains(id))
                        retries.insert(id, {copy.source, copy.target, identity});
                });
            }, Qt::SingleShotConnection);
        }
    }

    void finish(quint64 id, const KJob *job)
    {
        activeJobs.remove(id);
        auto *row = find(id);
        if (!row)
            return;
        progress(*row, job);
        row->canPause = row->canCancel = false;
        row->speed = 0;
        if (job->error() == KJob::NoError) {
            row->state = DolphinTransfer::Done;
            row->percent = 100;
            row->bytes = row->total = qMax(row->bytes, row->total);
        } else if (job->error() == KJob::KilledJobError) {
            row->state = DolphinTransfer::Cancelled;
        } else {
            row->state = DolphinTransfer::Failed;
            row->error = job->errorString().simplified().left(512);
            row->canRetry = retries.contains(id);
        }
        resetSample(*row);
        if (!row->canRetry)
            retries.remove(id);
        // Keep the session history bounded. Evict successes and cancellations
        // first, then the oldest errors if the entire history is failures.
        constexpr int historyLimit = 12;
        int finished = 0;
        qsizetype oldest = -1, oldestResult = -1;
        for (qsizetype i = 0; i < rows.size(); ++i) {
            const auto &entry = rows.at(i);
            if (entry.active())
                continue;
            ++finished;
            oldest = i;
            if (entry.state != DolphinTransfer::Failed)
                oldestResult = i;
        }
        if (finished > historyLimit)
            remove(oldestResult >= 0 ? oldestResult : oldest);
        changed();
    }

    void inspect(const Retry &copy, std::function<void(const Identity &)> result)
    {
        auto *watcher = new QFutureWatcher<Identity>(this);
        connect(watcher, &QFutureWatcher<Identity>::finished, this, [watcher, result] {
            watcher->deleteLater();
            if (!watcher->isCanceled())
                result(watcher->result());
        });
        QPromise<Identity> promise;
        watcher->setFuture(promise.future());
        QThreadPool::globalInstance()->start([copy, promise = std::move(promise)]() mutable {
            promise.start();
            Identity identity;
            const auto directory = copy.target.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
            struct stat file{}, dir{};
            if (::lstat(QFile::encodeName(copy.source.toLocalFile()).constData(), &file) == 0 && S_ISREG(file.st_mode)
                && ::lstat(QFile::encodeName(directory.toLocalFile()).constData(), &dir) == 0 && S_ISDIR(dir.st_mode)) {
                identity = {true, quint64(file.st_dev), quint64(file.st_ino), quint64(file.st_size),
                            quint64(dir.st_dev), quint64(dir.st_ino), file.st_mtim.tv_sec, file.st_mtim.tv_nsec};
            }
            promise.addResult(identity);
            promise.finish();
        });
    }
};
