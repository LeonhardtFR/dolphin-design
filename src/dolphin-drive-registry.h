#include "dolphin-drive-history.h"

// A single event source per Places model keeps the sidebar and page in sync,
// including when neither is expanded. Observers never hold a removed device.
class DolphinDriveRegistry final : public QObject
{
public:
    using Record = DolphinDriveHistory::Record;
    explicit DolphinDriveRegistry(QAbstractItemModel *places) : QObject(places), model(places)
    {
        history.preferences(dolphinDriveSettingsPath());
        changes.setSingleShot(true);
        undoTimer.setSingleShot(true);
        connect(&undoTimer, &QTimer::timeout, this, [this] { pending.clear(); notice.clear(); changes.start(0); });
        delay.setSingleShot(true);
        connect(&delay, &QTimer::timeout, this, [this] { scan(); });
        auto schedule = [this] { if (!delay.isActive()) delay.start(45); };
        connect(model, &QAbstractItemModel::dataChanged, this, schedule);
        connect(model, &QAbstractItemModel::rowsInserted, this, schedule);
        connect(model, &QAbstractItemModel::rowsRemoved, this, schedule);
        connect(model, &QAbstractItemModel::rowsMoved, this, schedule);
        connect(model, &QAbstractItemModel::modelReset, this, schedule);
        connect(model, &QAbstractItemModel::layoutChanged, this, schedule);
        if (auto *placesModel = qobject_cast<KFilePlacesModel *>(model))
            connect(placesModel, &KFilePlacesModel::reloaded, this, schedule);
        connect(&poll, &QTimer::timeout, this, [this] {
            auto mounts = readDolphinMounts();
            if (!mounts.isEmpty() && mounts != lastMounts)
                scan(mounts);
            else {
                const auto old = history.hidden;
                const auto automatic = history.automatic;
                history.preferences(dolphinDriveSettingsPath());
                if (old != history.hidden || automatic != history.automatic) {
                    pending.clear();
                    notice.clear();
                    changes.start(0);
                }
                checkPhones();
                publish();
            }
        });
        poll.start(3000);
        scan();
    }

    QTimer changes;
    DolphinDriveHistory history;
    QList<DolphinDrive> displayed;
    QSet<int> excludedRows;
    QList<Record> pending;
    bool lastHide = false;
    QString notice;
    const DolphinMounts &mounts() const { return lastMounts; }

    void scan() { scan(readDolphinMounts()); }

    void setAutomatic(bool value)
    {
        QSettings prefs(dolphinDriveSettingsPath(), QSettings::IniFormat);
        prefs.setValue(QStringLiteral("Visibility/Automatic"), value);
        prefs.sync();
        if (prefs.status() != QSettings::NoError)
            return error();
        history.automatic = value;
        for (auto &row : history.recent)
            row.showOffline = false;
        publish();
        changes.start(0);
    }

    void toggleOffline(const QString &key)
    {
        for (auto &r : history.recent)
            if (r.key == key)
                r.showOffline = !r.showOffline;
        publish();
        changes.start(0);
    }

    void hideDrive(const QString &key)
    {
        if (history.present.contains(key))
            return apply({history.present.value(key)}, true);
        for (const auto &row : history.away())
            if (row.key == key)
                return apply({row}, true);
    }

    void restore(const QString &key = {})
    {
        if (key.isEmpty())
            apply(history.hidden.values(), false);
        else if (history.hidden.contains(key))
            apply({history.hidden.value(key)}, false);
    }

    void undo()
    {
        if (!pending.isEmpty())
            apply(pending, !lastHide, true);
    }

    bool unreachable(const QUrl &url) const
    {
        if (!phones || !dolphinKdeConnect(url))
            return false;
        const auto id = DolphinDriveHistory::phoneId(url);
        return !id.isEmpty() && !phones->contains(id);
    }

private:
    QAbstractItemModel *model;
    QTimer delay, poll, undoTimer;
    QList<DolphinDrive> raw;
    DolphinMounts lastMounts, phoneTransports;
    std::optional<QSet<QString>> phones;
    bool querying = false;
    DolphinVisibilityKeys identities;

    void error()
    {
        pending.clear();
        notice = label("Could not save drive visibility");
        undoTimer.start(6500);
        changes.start(0);
    }

    void apply(QList<Record> rows, bool hide, bool reverting = false)
    {
        if (rows.isEmpty())
            return;
        if (!history.change(dolphinDriveSettingsPath(), rows, hide))
            return error();
        pending = reverting ? QList<Record>{} : rows;
        lastHide = hide;
        if (reverting)
            notice.clear();
        else if (rows.size() > 1)
            notice = label("Drives restored");
        else if (hide)
            notice = label("Hidden: %1").arg(rows.first().name);
        else if (!history.present.contains(rows.first().key))
            notice = label("Will return when connected: %1").arg(rows.first().name);
        else
            notice = label("Restored: %1").arg(rows.first().name);
        undoTimer.start(6500);
        publish();
        changes.start(0);
    }

    void scan(const DolphinMounts &mounts)
    {
        if (mounts.isEmpty() && !lastMounts.isEmpty())
            return;
        lastMounts = mounts;
        raw = dolphinDriveEntries(model, mounts);
        // Places can remove the phone before its SSHFS mount vanishes.
        // Match only the exact transport instance until it is unmounted.
        phoneTransports.removeIf([&](auto it) { return mounts.value(it.key()) != it.value(); });
        for (const auto &d : std::as_const(raw)) {
            const auto id = DolphinDriveHistory::phoneId(d.root);
            if (id.isEmpty()) continue;
            const auto path = QStringLiteral("/run/user/%1/%2").arg(geteuid()).arg(id);
            if (mounts.value(path).type == "fuse.sshfs")
                phoneTransports.insert(path, mounts.value(path));
        }
        raw.removeIf([this](const DolphinDrive &d) {
            return d.kind == DolphinDrive::Network && d.root.isLocalFile() && phoneTransports.contains(d.root.toLocalFile());
        });
        identities.assign(raw, [this](const DolphinDrive &d) -> QByteArray {
            const auto phone = DolphinDriveHistory::phoneId(d.root);
            if (!phone.isEmpty()) return "phone:" + phone.toUtf8();
            if (d.kind == DolphinDrive::Network) return dolphinDriveKey(d).toUtf8();

            auto node = QFile::decodeName(d.mount.device);
            QByteArray uuid;
            auto *places = qobject_cast<KFilePlacesModel *>(model);
            if (d.index.isValid() && places && places->isDevice(d.index)) {
                auto device = places->deviceForIndex(d.index);
                if (auto *vol = device.as<Solid::StorageVolume>())
                    uuid = vol->uuid().toUtf8();
                if (auto *block = device.as<Solid::Block>(); block && !block->device().isEmpty())
                    node = block->device();
            }
            if (d.kind == DolphinDrive::Removable)
                return dolphinUsbKey(dolphinBlockProperties(node), uuid);
            if (!uuid.isEmpty()) return "volume-" + uuid.toLower();
            return dolphinDriveKey(d).toLower().toUtf8();
        });
        checkPhones();
        publish();
    }

    void checkPhones()
    {
        if (querying || std::none_of(raw.cbegin(), raw.cend(), [](const auto &d) { return dolphinKdeConnect(d.root); }))
            return;
        // Never start KDE Connect or mount SFTP just to paint a card.
        auto msg = QDBusMessage::createMethodCall(QStringLiteral("org.kde.kdeconnect"),
            QStringLiteral("/modules/kdeconnect"), QStringLiteral("org.kde.kdeconnect.daemon"), QStringLiteral("devices"));
        msg.setAutoStartService(false);
        msg << true << true; // reachable and paired
        querying = true;
        auto *call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, 1800), this);
        connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
            QDBusPendingReply<QStringList> reply = *call;
            call->deleteLater();
            querying = false;
            if (reply.isError() && reply.error().type() != QDBusError::ServiceUnknown &&
                reply.error().name() != QLatin1String("org.freedesktop.DBus.Error.NameHasNoOwner"))
                return; // A bus timeout is not evidence that the phone left.
            QSet<QString> current;
            if (!reply.isError())
                for (const auto &id : reply.value())
                    current.insert(id.toLower());
            if (!phones || *phones != current) {
                phones = current;
                publish();
            }
        });
    }

    void publish()
    {
        auto devices = raw;
        for (auto &d : devices)
            d.disconnected = unreachable(d.root);
        const auto before = history.recent;
        const auto connected = history.present;
        history.observe(devices, QDateTime::currentMSecsSinceEpoch());
        const auto next = history.visible(devices);
        QSet<int> excluded;
        for (const auto &d : std::as_const(devices))
            if (d.index.isValid() && (d.disconnected || history.hidden.contains(d.identity)))
                excluded.insert(d.index.row());
        if (displayed != next || connected != history.present || before != history.recent || excludedRows != excluded) {
            displayed = next;
            excludedRows = excluded;
            changes.start(0);
        }
    }
};

static DolphinDriveRegistry *dolphinRegistry(QAbstractItemModel *model)
{
    if (!model)
        return nullptr;
    auto *registry = static_cast<DolphinDriveRegistry *>(model->property("_dolphinDesignDrives").value<QObject *>());
    if (!registry) {
        registry = new DolphinDriveRegistry(model);
        model->setProperty("_dolphinDesignDrives", QVariant::fromValue(static_cast<QObject *>(registry)));
    }
    return registry;
}
