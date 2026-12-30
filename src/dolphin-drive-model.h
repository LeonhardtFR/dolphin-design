// Linux mount metadata is a local snapshot. Reading it does not stat a mount
// point, wake a sleeping USB drive or try to contact an unreachable NFS server.
struct DolphinMount {
    QByteArray id;
    QByteArray type;
    QByteArray device;
    bool usb = false;

    bool network() const
    {
        return type == "cifs" || type == "smb3" || type == "smbfs" || type == "nfs" ||
            type == "nfs4" || type == "sshfs" || type == "fuse.sshfs" || type == "davfs" ||
            type == "davfs2" || type == "fuse.davfs" || type == "ceph" || type == "fuse.rclone";
    }

    bool operator==(const DolphinMount &) const = default;
};

using DolphinMounts = QMap<QString, DolphinMount>;

// Only report a shared disk if sysfs identifies a single backing block.
// A mapper with several members, a virtual device or a missing node is ambiguous.
static QString dolphinPhysicalDisk(const QString &name, const QString &root = QStringLiteral("/sys/class/block"), int depth = 0)
{
    if (depth > 5 || name.isEmpty() || name.contains(QLatin1Char('/')) || name.startsWith(QLatin1Char('.')))
        return {};
    const auto path = QFileInfo(root + QLatin1Char('/') + name).canonicalFilePath();
    if (path.isEmpty())
        return {};
    if (QFileInfo::exists(path + QStringLiteral("/partition")))
        return QFileInfo(path).absolutePath();
    const auto members = QDir(path + QStringLiteral("/slaves")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    if (!members.isEmpty())
        return members.size() == 1 ? dolphinPhysicalDisk(members.first(), root, depth + 1) : QString();
    return path.contains(QLatin1String("/virtual/")) ? QString() : path;
}

static bool dolphinUsbBus(const QString &path)
{
    for (const auto &part : path.split(QLatin1Char('/'))) {
        if (!part.startsWith(QLatin1String("usb")) || part.size() <= 3)
            continue;
        bool ok = false;
        part.sliced(3).toUInt(&ok);
        if (ok)
            return true;
    }
    return false;
}

static bool dolphinUsbBlock(const QString &name, int depth = 0)
{
    if (depth > 4 || name.isEmpty() || name.contains(QLatin1Char('/')) ||
        name == QLatin1String(".") || name == QLatin1String(".."))
        return false;
    const auto block = QStringLiteral("/sys/class/block/") + name;
    if (dolphinUsbBus(QFileInfo(block).canonicalFilePath()))
        return true;
    if (name.startsWith(QLatin1String("dm-"))) {
        const QDir members(block + QStringLiteral("/slaves"));
        for (const auto &member : members.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            if (dolphinUsbBlock(member, depth + 1))
                return true;
    }
    return false;
}

static DolphinMounts parseDolphinMounts(const QByteArray &snapshot)
{
    DolphinMounts mounts;
    for (const auto &line : snapshot.split('\n')) {
        const auto fields = line.split(' ');
        const auto separator = fields.indexOf("-", 6);
        if (separator < 6 || separator + 3 >= fields.size())
            continue;
        auto path = fields.at(4);
        if (!path.startsWith('/'))
            continue;
        // Decode the backslash last, so a literal "\040" stays literal.
        path.replace("\\040", " ").replace("\\011", "\t").replace("\\012", "\n").replace("\\134", "\\");
        const auto source = fields.at(separator + 2);
        // Do not keep network source strings, which may contain a user name.
        mounts.insert(QFile::decodeName(path), {fields.first(), fields.at(separator + 1),
                                              source.startsWith("/dev/") ? source : QByteArray{}});
    }
    return mounts;
}

static DolphinMounts readDolphinMounts()
{
    QFile file(QStringLiteral("/proc/self/mountinfo"));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    auto mounts = parseDolphinMounts(file.readAll());
    QHash<QByteArray, bool> transports;
    for (auto &mount : mounts) {
        if (mount.device.isEmpty())
            continue;
        if (!transports.contains(mount.device)) {
            // External SSDs often have removable=0. Inspect the bus ancestry
            // in sysfs rather than relying solely on the removable bit.
            const QFileInfo device(QFile::decodeName(mount.device));
            const auto block = mount.device.startsWith("/dev/mapper/")
                ? QFileInfo(device.canonicalFilePath()).fileName() : device.fileName();
            transports.insert(mount.device, dolphinUsbBlock(block));
        }
        mount.usb = transports.value(mount.device);
    }
    return mounts;
}

struct DolphinDrive {
    enum Kind { System, Local, Network, Removable };
    Kind kind;
    QString name;
    QUrl root;
    QPersistentModelIndex index;
    QString details;
    DolphinMount mount;
    bool needsMount = false;
    bool busy = false;
    bool mountOnly = false;

    QString blockName = {};
    QString identity = {};
    bool disconnected = false;
    bool temporaryIdentity = false;

    bool offlineVolume() const { return kind == Local && needsMount; }

    bool operator==(const DolphinDrive &) const = default;
};

enum class DolphinDriveGroup { Other, Device, Removable, Remote };

static QUrl dolphinDriveRoot(QUrl url)
{
    if (url.isLocalFile() && !url.toLocalFile().isEmpty())
        return QUrl::fromLocalFile(QDir::cleanPath(url.toLocalFile()));
    return url.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash);
}

static bool dolphinDriveBusy(const QModelIndex &item, int accessibilityRole)
{
    // KFilePlacesModel::SetupInProgress and TeardownInProgress.
    const auto value = accessibilityRole < 0 ? -1 : item.data(accessibilityRole).toInt();
    return value == 1 || value == 3;
}

// Check the index, URL and mount instance together. A valid persistent index
// alone cannot distinguish an edited bookmark or a remount at the same path.
static bool dolphinDriveCurrent(const DolphinDrive &drive, const DolphinMounts &mounts)
{
    if (drive.disconnected)
        return false;
    if (drive.kind == DolphinDrive::System)
        return drive.root.isValid();
    if (drive.busy)
        return false;
    if (drive.root.isLocalFile() && !drive.needsMount &&
        mounts.value(drive.root.toLocalFile()) != drive.mount)
        return false;
    if (drive.mountOnly)
        return !drive.mount.id.isEmpty() && (drive.mount.network() || drive.mount.usb);
    if (!drive.index.isValid())
        return false;
    const auto roles = drive.index.model()->roleNames();
    return !dolphinDriveBusy(drive.index, roles.key("deviceAccessibility", -1)) &&
        drive.index.data(roles.key("isSetupNeeded", -1)).toBool() == drive.needsMount &&
        dolphinDriveRoot(drive.index.data(roles.key("url", -1)).toUrl()) == drive.root;
}

static bool dolphinDriveCurrent(const DolphinDrive &drive)
{
    return dolphinDriveCurrent(drive, drive.root.isLocalFile() && drive.kind != DolphinDrive::System
        ? readDolphinMounts() : DolphinMounts{});
}

static QString dolphinSystemMount(const DolphinMounts &mounts)
{
    // On OSTree hosts the small composefs mount at / does not hold user data.
    return mounts.value(QStringLiteral("/")).type == "overlay" && mounts.contains(QStringLiteral("/sysroot"))
        ? QStringLiteral("/sysroot") : QStringLiteral("/");
}

static bool dolphinKdeConnect(const QUrl &url)
{
    return url.scheme() == QLatin1String("kdeconnect") || url.scheme() == QLatin1String("kde-connect");
}

static QString dolphinDriveName(const QModelIndex &item, const QUrl &url, DolphinDrive::Kind kind)
{
    const auto usable = [](const QString &name) {
        return !name.isEmpty() && !QDir::isAbsolutePath(name) && !name.contains(QLatin1String("://")) &&
               !name.startsWith(QLatin1String("StorageVolume (")) && name != QLatin1String("StorageVolume");
    };
    const auto display = item.data(Qt::DisplayRole).toString().trimmed();
    if (dolphinKdeConnect(url) && (!usable(display) || display.compare(url.host(), Qt::CaseInsensitive) == 0 ||
                                   display == url.path().section(QLatin1Char('/'), 1, 1)))
        return QStringLiteral("KDE Connect");
    if (usable(display))
        return display;
    if (!url.path().startsWith(QLatin1String("/dev/")) && (url.isLocalFile() || kind == DolphinDrive::Network)) {
        auto leaf = url.adjusted(QUrl::StripTrailingSlash).fileName().trimmed();
        if (usable(leaf)) {
            if (leaf == QLatin1String("nfs") || leaf == QLatin1String("smb"))
                return leaf.toUpper();
            return leaf;
        }
    }
    if (kind == DolphinDrive::Network)
        return url.host().isEmpty() ? label("Network share") : url.host();
    return label(kind == DolphinDrive::Removable ? "USB drive" : "Local drive");
}

template<typename GroupFor>
static QList<DolphinDrive> collectDolphinDrives(const QAbstractItemModel *model,
                                               const DolphinMounts &mounts, GroupFor groupFor)
{
    const auto systemUrl = QUrl::fromLocalFile(QDir::homePath());
    const auto system = mounts.value(dolphinSystemMount(mounts));
    QList<DolphinDrive> entries{{DolphinDrive::System, label("System drive"), systemUrl, {},
                                label("Free space unavailable"), system}};
    QSet<QUrl> listed{QUrl::fromLocalFile(QStringLiteral("/")), systemUrl};
    QSet<QByteArray> devices{system.device};
    const auto roles = model ? model->roleNames() : QHash<int, QByteArray>();
    const int urlRole = roles.key("url", -1);
    const int setupRole = roles.key("isSetupNeeded", -1);
    const int accessRole = roles.key("deviceAccessibility", -1);
    // A native device takes precedence over a bookmark to the same folder.
    for (bool bookmarks : {false, true}) {
        for (int row = 0; model && urlRole >= 0 && row < model->rowCount(); ++row) {
            const auto item = model->index(row, 0);
            const auto group = groupFor(item);
            const bool remote = group == DolphinDriveGroup::Remote;
            if (group == DolphinDriveGroup::Other || remote != bookmarks)
                continue;
            auto url = dolphinDriveRoot(item.data(urlRole).toUrl());
            const bool setup = item.data(setupRole).toBool();
            const bool removable = group == DolphinDriveGroup::Removable;
            const auto key = url.adjusted(QUrl::RemovePassword);
            if (!setup && (!url.isValid() || url.scheme().isEmpty() || listed.contains(key)))
                continue;
            if (remote && url.host().isEmpty() && (url.path().isEmpty() || url.path() == QLatin1String("/")))
                continue;
            const auto path = url.toLocalFile();
            if (!removable && url.isLocalFile() &&
                (path == QLatin1String("/boot") || path == QLatin1String("/boot/efi") || path == QLatin1String("/efi")))
                continue;
            const auto mount = setup || !url.isLocalFile() ? DolphinMount{} : mounts.value(path);
            // A Places row can outlive an unplug by one or more events. Never
            // present the now-empty mount directory as though it were a drive.
            if (!setup && url.isLocalFile() && !mounts.isEmpty() && mount.id.isEmpty())
                continue;
            if (!mount.device.isEmpty() && devices.contains(mount.device))
                continue;
            if (!setup)
                listed.insert(key);
            if (!mount.device.isEmpty())
                devices.insert(mount.device);
            const bool network = remote || mount.network() ||
                (!url.isLocalFile() && !url.host().isEmpty() && !removable);
            const auto kind = network ? DolphinDrive::Network :
                (removable || mount.usb) ? DolphinDrive::Removable : DolphinDrive::Local;
            auto details = label(setup ? "Not mounted" : "Free space unavailable");
            const auto name = dolphinDriveName(item, url, kind);
            if (network && !setup) {
                details = url.isLocalFile() ? label("Network share") :
                    dolphinKdeConnect(url) ? QStringLiteral("KDE Connect") : url.scheme().toUpper();
                if (!dolphinKdeConnect(url) && !url.host().isEmpty() && url.host() != name)
                    details += QStringLiteral(" · ") + url.host();
            }
            entries.append({kind, name, url, item, details, mount, setup, dolphinDriveBusy(item, accessRole)});
        }
    }
    // A connected phone can also publish its temporary SSHFS transport.
    // Suppress only the exact runtime mount of a device already represented
    // by its KDE Connect URL. Keep other SSHFS mounts and their actions.
    QSet<QUrl> transports;
    for (const auto &drive : std::as_const(entries)) {
        if (!dolphinKdeConnect(drive.root) || drive.root.host().isEmpty() || drive.needsMount)
            continue;
        const auto path = QStringLiteral("/run/user/%1/%2").arg(geteuid()).arg(drive.root.host());
        if (mounts.value(path).type == "fuse.sshfs")
            transports.insert(QUrl::fromLocalFile(path));
    }
    // KFilePlacesModel may already contain the local mount as a device or
    // remote place, before the mount-only fallback below gets a chance.
    if (!transports.isEmpty()) {
        entries.removeIf([&](const DolphinDrive &drive) {
            return drive.kind == DolphinDrive::Network && transports.contains(drive.root);
        });
        listed.unite(transports);
    }
    // System mounts (e.g. /mnt/team from fstab) need not have a Places row.
    for (auto it = mounts.cbegin(); it != mounts.cend(); ++it) {
        const bool media = it.key().startsWith(QLatin1String("/run/media/")) ||
            it.key().startsWith(QLatin1String("/media/")) || it.key().startsWith(QLatin1String("/mnt/")) ||
            it.key().startsWith(QLatin1String("/var/mnt/"));
        if (!it->network() && !(it->usb && media))
            continue;
        const auto root = QUrl::fromLocalFile(it.key());
        if (listed.contains(root) || (!it->device.isEmpty() && devices.contains(it->device)))
            continue;
        const auto kind = it->network() ? DolphinDrive::Network : DolphinDrive::Removable;
        entries.append({kind, dolphinDriveName({}, root, kind), root, {},
                        label(it->network() ? "Network share" : "Free space unavailable"), it.value(), false, false, true});
        if (!it->device.isEmpty())
            devices.insert(it->device);
    }
    return entries;
}
