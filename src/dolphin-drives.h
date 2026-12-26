struct DolphinDrive {
    enum Kind { System, Local, Network, Removable };

    Kind kind;
    QString name;
    QUrl root;
    QPersistentModelIndex index;
    QString details;
    QStorageInfo storage;
    bool needsMount;
};

// These SVGs are shared by tabs, the compact rail, the tree and the drive list.
// Load from our own icon directory even if the user chose another icon theme.
QIcon dolphinDeviceIcon(const char *name, const char *fallback)
{
    const auto path = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
        QStringLiteral("icons/DolphinColorIcons/scalable/places/dolphin-%1.svg").arg(QString::fromLatin1(name)));
    if (!path.isEmpty()) {
        QIcon icon(path);
        if (!icon.pixmap(18, 18).isNull())
            return icon;
    }
    return QIcon::fromTheme(QString::fromLatin1(fallback), QIcon::fromTheme(QStringLiteral("drive-harddisk")));
}

QIcon dolphinSidebarComputerIcon()
{
    static const auto computer = dolphinDeviceIcon("computer", "computer");
    return computer;
}

QIcon dolphinSidebarDriveIcon(const DolphinDrive &drive)
{
    static const std::array<QIcon, 4> icons{
        dolphinDeviceIcon("system", "drive-harddisk"),
        dolphinDeviceIcon("disk", "drive-harddisk"),
        dolphinDeviceIcon("network", "network-server"),
        dolphinDeviceIcon("usb", "drive-removable-media-usb")
    };
    return icons[drive.kind];
}

QString dolphinDriveLocation(const QUrl &url)
{
    return url.toDisplayString(QUrl::PreferLocalFile | QUrl::RemoveUserInfo | QUrl::RemoveQuery | QUrl::RemoveFragment);
}

QString dolphinDriveName(const QModelIndex &item, const QUrl &url, DolphinDrive::Kind kind, const QStorageInfo &storage)
{
    const auto usable = [](const QString &name) {
        return !name.isEmpty() && !QDir::isAbsolutePath(name) && !name.contains(QLatin1String("://")) &&
               !name.startsWith(QLatin1String("StorageVolume (")) && name != QLatin1String("StorageVolume");
    };
    const auto display = item.data(Qt::DisplayRole).toString().trimmed();
    if (usable(display))
        return display;
    const auto volume = storage.name().trimmed();
    if (usable(volume))
        return volume;
    if (!url.path().startsWith(QLatin1String("/dev/")) && (url.isLocalFile() || kind == DolphinDrive::Network)) {
        auto leaf = url.adjusted(QUrl::StripTrailingSlash).fileName().trimmed();
        if (usable(leaf)) {
            if (leaf == QLatin1String("nfs") || leaf == QLatin1String("smb"))
                return leaf.toUpper();
            leaf.replace(QLatin1Char('_'), QLatin1Char(' '));
            leaf[0] = leaf.at(0).toUpper();
            return leaf;
        }
    }
    if (kind == DolphinDrive::Network)
        return url.host().isEmpty() ? label("Network share") : url.host();
    return label(kind == DolphinDrive::Removable ? "USB drive" : "Local drive");
}

QByteArray physicalVolume(const QStorageInfo &storage)
{
    if (!storage.isReady())
        return {};
    auto device = storage.device();
    if (!device.startsWith("/dev/"))
        return {};
    const auto suffix = device.indexOf('[');
    if (suffix >= 0)
        device.truncate(suffix);
    return device;
}

QList<DolphinDrive> dolphinDriveEntries(const QAbstractItemModel *model)
{
    const auto roles = model ? model->roleNames() : QHash<int, QByteArray>();
    const int urlRole = roles.key("url", -1);
    const int setupRole = roles.key("isSetupNeeded", -1);
    const auto rootUrl = QUrl::fromLocalFile(QStringLiteral("/"));
    auto systemStorage = QStorageInfo::root();
    if (systemStorage.fileSystemType() == "overlay") {
        // On OSTree hosts the small composefs mount at / does not hold user data.
        const QStorageInfo backing(QStringLiteral("/sysroot"));
        if (backing.isReady() && backing.rootPath() == QLatin1String("/sysroot"))
            systemStorage = backing;
    }
    QList<DolphinDrive> entries;
    QModelIndexList devices;
    QModelIndexList remote;
    static const auto groupFor = symbol<int (*)(const QAbstractItemModel *, const QModelIndex &)>(
        "_ZNK16KFilePlacesModel9groupTypeERK11QModelIndex");
    if (model && groupFor && urlRole >= 0) {
        for (int row = 0; row < model->rowCount(); ++row) {
            const auto item = model->index(row, 0);
            switch (groupFor(model, item)) {
            case 1: // KFilePlacesModel::RemoteType
                remote.append(item);
                break;
            case 4: // DevicesType
            case 5: // RemovableDevicesType
                devices.append(item);
                break;
            default:
                break;
            }
        }
    }
    const auto systemUrl = QUrl::fromLocalFile(QDir::homePath());
    entries.append({DolphinDrive::System, label("System drive"),
                    systemUrl, {}, label("Free space unavailable"), systemStorage, false});
    QSet<QUrl> listedUrls{rootUrl, systemUrl};
    QSet<QByteArray> listedVolumes;
    if (const auto volume = physicalVolume(systemStorage); !volume.isEmpty())
        listedVolumes.insert(volume);
    if (model) {
        for (const auto &item : devices) {
            const auto url = item.data(urlRole).toUrl().adjusted(QUrl::StripTrailingSlash);
            const bool needsMount = item.data(setupRole).toBool();
            const bool removable = groupFor(model, item) == 5;
            const auto path = QDir::cleanPath(url.toLocalFile());
            if (!needsMount && (!url.isValid() || url.isEmpty() || listedUrls.contains(url)))
                continue;
            if (!removable && url.isLocalFile() &&
                (path == QLatin1String("/boot") || path == QLatin1String("/boot/efi") || path == QLatin1String("/efi")))
                continue;
            QStorageInfo storage;
            if (url.isLocalFile() && !needsMount) {
                storage = QStorageInfo(path);
                if (QDir::cleanPath(storage.rootPath()) != path)
                    storage = QStorageInfo();
            }
            const auto volume = physicalVolume(storage);
            if (!volume.isEmpty() && listedVolumes.contains(volume))
                continue;
            if (!volume.isEmpty())
                listedVolumes.insert(volume);
            if (!needsMount)
                listedUrls.insert(url);
            const auto fileSystem = storage.fileSystemType();
            const auto networkMount = fileSystem == "cifs" || fileSystem == "smb3" || fileSystem == "nfs" ||
                fileSystem == "nfs4" || fileSystem == "fuse.sshfs" || fileSystem == "davfs";
            const auto kind = networkMount ? DolphinDrive::Network : removable ? DolphinDrive::Removable : DolphinDrive::Local;
            const auto name = dolphinDriveName(item, url, kind, storage);
            entries.append({kind, name, url, item,
                            label(needsMount ? "Not mounted" : "Free space unavailable"), storage, needsMount});
        }
        QSet<QUrl> URLs;
        for (const auto &item : remote) {
            const auto url = item.data(urlRole).toUrl();
            if (!url.isValid() || url.isEmpty() || URLs.contains(url) || url.scheme().isEmpty() ||
                (url.host().isEmpty() && (url.path().isEmpty() || url.path() == QLatin1String("/"))))
                continue;
            URLs.insert(url);
            const auto name = dolphinDriveName(item, url, DolphinDrive::Network, {});
            auto details = url.isLocalFile() ? label("Network share") : label("%1 share").arg(url.scheme().toUpper());
            if (!url.host().isEmpty() && url.host() != name)
                details += QStringLiteral(" · ") + url.host();
            entries.append({DolphinDrive::Network, name, url.adjusted(QUrl::StripTrailingSlash), item, details, {}, false});
        }
    }
    return entries;
}

QString dolphinDriveKey(const DolphinDrive &drive)
{
    if (drive.kind == DolphinDrive::System)
        return QStringLiteral("system");

    if (drive.root.isLocalFile()) {
        const auto device = physicalVolume(drive.storage);
        if (!device.isEmpty()) {
            const QFileInfo node(QString::fromLocal8Bit(device));
            const auto resolved = node.canonicalFilePath();
            const auto block = resolved.isEmpty() ? node.fileName() : QFileInfo(resolved).fileName();
            QFile number(QStringLiteral("/sys/class/block/%1/dev").arg(block));
            if (number.open(QIODevice::ReadOnly)) {
                QFile properties(QStringLiteral("/run/udev/data/b%1").arg(QString::fromLatin1(number.readAll().trimmed())));
                if (properties.open(QIODevice::ReadOnly)) {
                    QByteArray partition;
                    while (!properties.atEnd()) {
                        const auto line = properties.readLine().trimmed();
                        if (line.startsWith("E:ID_FS_UUID="))
                            return QStringLiteral("volume-") + QString::fromLatin1(line.mid(13));
                        if (line.startsWith("E:ID_PART_ENTRY_UUID="))
                            partition = line.mid(21);
                    }
                    if (!partition.isEmpty())
                        return QStringLiteral("partition-") + QString::fromLatin1(partition);
                }
            }
        }
    }
    const auto url = drive.root.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash |
                                         QUrl::RemovePassword | QUrl::RemoveQuery | QUrl::RemoveFragment);
    return QStringLiteral("url-") + QString::fromLatin1(
        QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha256).toHex());
}

QString dolphinDriveSettingsPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/dolphin-drives.ini");
}

QUrl dolphinDriveChild(const QUrl &root, const QString &path)
{
    auto url = root;
    auto prefix = root.path();
    if (!prefix.endsWith(QLatin1Char('/')))
        prefix += QLatin1Char('/');
    url.setPath(prefix + path);
    return url;
}

std::optional<QString> dolphinDriveStoredPath(const DolphinDrive &drive, const QUrl &folder)
{
    const auto &root = drive.root;
    if (drive.kind == DolphinDrive::System && folder.isLocalFile()) {
        const auto base = QFileInfo(root.toLocalFile()).canonicalFilePath();
        const auto child = QFileInfo(folder.toLocalFile()).canonicalFilePath();
        const QFileInfo target(child);
        if (child.isEmpty() || !target.isDir() || !target.isReadable() || !target.isExecutable())
            return std::nullopt;
        if (base == child)
            return QStringLiteral(".");
        const auto device = QStorageInfo(child).device();
        if (!device.isEmpty() && (device == drive.storage.device() || device == QStorageInfo::root().device() ||
                                  device == QStorageInfo(base).device()))
            return child;
        return std::nullopt;
    }
    if (root.isLocalFile() && folder.isLocalFile()) {
        const auto base = QFileInfo(root.toLocalFile()).canonicalFilePath();
        const auto child = QFileInfo(folder.toLocalFile()).canonicalFilePath();
        const QFileInfo target(child);
        if (base.isEmpty() || child.isEmpty() || !target.isDir() || !target.isReadable() || !target.isExecutable())
            return std::nullopt;
        const auto device = QStorageInfo(base).device();
        if (!device.isEmpty() && QStorageInfo(child).device() != device)
            return std::nullopt;
        const auto path = QDir(base).relativeFilePath(child);
        if (path == QLatin1String("..") || path.startsWith(QLatin1String("../")) || QDir::isAbsolutePath(path))
            return std::nullopt;
        return path;
    }
    const auto base = root.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash);
    const auto child = folder.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash);
    if (!child.isValid() || child.hasQuery() || child.hasFragment())
        return std::nullopt;
    constexpr auto authority = QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment;
    if (base.adjusted(authority) != child.adjusted(authority))
        return std::nullopt;
    if (base == child)
        return QStringLiteral(".");
    if (!base.isParentOf(child))
        return std::nullopt;
    const auto path = QDir::cleanPath(child.path().mid(base.path().length() + (base.path().endsWith(QLatin1Char('/')) ? 0 : 1)));
    if (path == QLatin1String("..") || path.startsWith(QLatin1String("../")) || QDir::isAbsolutePath(path))
        return std::nullopt;
    return path;
}

QUrl dolphinDrivePreference(const DolphinDrive &drive)
{
    QSettings settings(dolphinDriveSettingsPath(), QSettings::IniFormat);
    const auto path = settings.value(QStringLiteral("Ouverture/") + dolphinDriveKey(drive)).toString();
    if (drive.kind == DolphinDrive::System && QDir::isAbsolutePath(path))
        return QUrl::fromLocalFile(path);
    if (path.isEmpty() || path == QLatin1String(".") || path == QLatin1String("..") ||
        QDir::isAbsolutePath(path) || QDir::cleanPath(path) != path || path.startsWith(QLatin1String("../")))
        return {};
    return dolphinDriveChild(drive.root, path);
}

using DolphinDriveAction = std::function<void(const QUrl &)>;

void withDolphinDrive(const DolphinDrive &drive, QWidget *owner, std::function<void(const DolphinDrive &)> ready)
{
    if (!drive.index.isValid()) {
        if (drive.kind == DolphinDrive::System && drive.root.isValid())
            ready(drive);
        return;
    }
    const auto *model = drive.index.model();
    const auto roles = model->roleNames();
    const auto urlRole = roles.key("url", -1);
    const auto mounted = [drive, urlRole, ready = std::move(ready)] {
        if (!drive.index.isValid())
            return;
        auto current = drive;
        current.root = drive.index.data(urlRole).toUrl().adjusted(QUrl::StripTrailingSlash);
        current.needsMount = false;
        if (current.root.isValid()) {
            if (current.root.isLocalFile() && (current.root != drive.root || drive.needsMount)) {
                const QStorageInfo storage(current.root.toLocalFile());
                current.storage = QDir::cleanPath(storage.rootPath()) == QDir::cleanPath(current.root.toLocalFile())
                    ? storage : QStorageInfo();
            }
            ready(current);
        }
    };
    if (!drive.index.data(roles.key("isSetupNeeded", -1)).toBool()) {
        mounted();
        return;
    }
    if (owner->findChild<QObject *>(QStringLiteral("DolphinDriveMount"), Qt::FindDirectChildrenOnly))
        return;
    auto *places = qobject_cast<KFilePlacesModel *>(const_cast<QAbstractItemModel *>(model));
    if (!places)
        return;
    auto *pending = new QObject(owner);
    pending->setObjectName(QStringLiteral("DolphinDriveMount"));
    QObject::connect(places, &KFilePlacesModel::setupDone, pending, [pending, owner, index = drive.index, mounted](const QModelIndex &item, bool ok) {
        if (item != index)
            return;
        pending->deleteLater();
        if (ok)
            mounted();
        else
            QToolTip::showText(owner->mapToGlobal(owner->rect().center()), label("Could not mount this device."), owner);
    });
    QObject::connect(model, &QAbstractItemModel::rowsRemoved, pending, [pending, index = drive.index] {
        if (!index.isValid())
            pending->deleteLater();
    });
    QObject::connect(model, &QAbstractItemModel::modelReset, pending, &QObject::deleteLater);
    places->requestSetup(drive.index);
}

void openDolphinDrive(const DolphinDrive &drive, QWidget *owner, const DolphinDriveAction &open)
{
    if (!open)
        return;
    withDolphinDrive(drive, owner, [owner, open](const DolphinDrive &current) {
        const auto preferred = dolphinDrivePreference(current);
        if (preferred.isEmpty()) {
            open(current.root);
            return;
        }
        const auto fallback = [owner, current, open] {
            open(current.root);
            QToolTip::showText(owner->mapToGlobal(owner->rect().center()),
                               label("Start folder unavailable. Opening the default location."), owner);
        };
        if (current.root.isLocalFile()) {
            if (dolphinDriveStoredPath(current, preferred))
                open(preferred);
            else
                fallback();
            return;
        }
        auto *job = KIO::stat(preferred, KIO::HideProgressInfo);
        QObject::connect(job, &KJob::result, owner, [job, current, preferred, open, fallback] {
            if (!current.index.isValid())
                return;
            if (!job->error() && job->statResult().isDir())
                open(preferred);
            else
                fallback();
        });
        QObject::connect(owner, &QObject::destroyed, job, [job] { job->kill(); });
    });
}

void editDolphinDrive(const DolphinDrive &drive, QWidget *parent)
{
    auto *dialog = new QDialog(parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName(QStringLiteral("DolphinDriveSettings"));
    dialog->setWindowTitle(label("Start folder"));
    dialog->setWindowModality(Qt::WindowModal);
    auto *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(17, 15, 17, 13);
    layout->setSpacing(10);
    auto *heading = new QLabel(drive.name, dialog);
    heading->setObjectName(QStringLiteral("DolphinDriveName"));
    heading->setTextFormat(Qt::PlainText);
    auto font = heading->font();
    font.setBold(true);
    heading->setFont(font);
    layout->addWidget(heading);
    const auto defaultPath = dolphinDriveLocation(drive.root);
    const auto defaultName = drive.kind == DolphinDrive::System ? label("Home") :
        drive.kind == DolphinDrive::Network ? label("Share root") : label("Drive root");
    auto *standard = new QLabel(label("Default: %1").arg(defaultName), dialog);
    standard->setObjectName(QStringLiteral("DolphinDriveDefault"));
    standard->setTextFormat(Qt::PlainText);
    standard->setToolTip(defaultPath);
    layout->addWidget(standard);
    auto *prompt = new QLabel(label("Custom folder"), dialog);
    layout->addWidget(prompt);
    auto *row = new QHBoxLayout;
    auto *path = new QLineEdit(dialog);
    path->setObjectName(QStringLiteral("DolphinDriveFolder"));
    path->setClearButtonEnabled(true);
    auto preferred = dolphinDrivePreference(drive);
    const auto display = QUrl::PreferLocalFile | QUrl::RemovePassword;
    path->setText(preferred.isEmpty() ? drive.root.toDisplayString(display) : preferred.toDisplayString(display));
    path->setCursorPosition(0);
    prompt->setBuddy(path);
    row->addWidget(path, 1);
    auto *browse = new QPushButton(label("Choose…"), dialog);
    browse->setAutoDefault(false);
    row->addWidget(browse);
    layout->addLayout(row);
    auto *error = new QLabel(dialog);
    error->setWordWrap(true);
    error->setTextFormat(Qt::PlainText);
    error->hide();
    layout->addWidget(error);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, dialog);
    auto *reset = buttons->addButton(label("Restore defaults"), QDialogButtonBox::ResetRole);
    auto *apply = buttons->addButton(label("Apply"), QDialogButtonBox::AcceptRole);
    apply->setDefault(true);
    layout->addWidget(buttons);
    const auto destination = [path, drive, display] {
        const auto text = path->text().trimmed();
        if (text.isEmpty() || text == drive.root.toDisplayString(display))
            return drive.root;
        if (drive.root.isLocalFile() && QDir::isAbsolutePath(text))
            return QUrl::fromLocalFile(text);
        const QUrl entered(text);
        return entered.isRelative() ? dolphinDriveChild(drive.root, text) : entered;
    };
    const auto save = [dialog, error, key = QStringLiteral("Ouverture/") + dolphinDriveKey(drive)](const QString &relative) {
        QSettings settings(dolphinDriveSettingsPath(), QSettings::IniFormat);
        if (relative == QLatin1String("."))
            settings.remove(key);
        else
            settings.setValue(key, relative);
        settings.sync();
        if (settings.status() == QSettings::NoError) {
            dialog->accept();
        } else {
            error->setText(label("Could not save the start folder."));
            error->show();
        }
    };
    QObject::connect(browse, &QPushButton::clicked, dialog, [dialog, path, drive, destination, display] {
        auto initial = destination();
        if (initial.isLocalFile() && !QFileInfo(initial.toLocalFile()).isDir())
            initial = drive.root;
        const auto chosen = QFileDialog::getExistingDirectoryUrl(dialog, label("Choose a folder"), initial,
            QFileDialog::ShowDirsOnly, {drive.root.scheme()});
        if (!chosen.isEmpty())
            path->setText(chosen.toDisplayString(display));
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    QObject::connect(reset, &QPushButton::clicked, dialog, [save] { save(QStringLiteral(".")); });
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, [=] {
        const auto folder = destination();
        const auto relative = dolphinDriveStoredPath(drive, folder);
        if (!relative) {
            error->setText(label("Choose an accessible folder on this drive."));
            error->show();
            return;
        }
        if (folder.isLocalFile() || *relative == QLatin1String(".")) {
            save(*relative);
            return;
        }
        apply->setEnabled(false);
        error->setText(label("Checking folder…"));
        error->show();
        auto *job = KIO::stat(folder, KIO::HideProgressInfo);
        QObject::connect(dialog, &QObject::destroyed, job, [job] { job->kill(); });
        QObject::connect(job, &KJob::result, dialog, [=] {
            apply->setEnabled(true);
            if (!job->error() && job->statResult().isDir() && destination() == folder)
                save(*relative);
            else
                error->setText(label("Choose an accessible folder on this drive."));
        });
    });
    dialog->resize(480, dialog->sizeHint().height());
    dialog->open();
}

void dolphinDriveMenu(QWidget *owner, const QPoint &global, const DolphinDrive &drive, const DolphinDriveAction &open,
                      const DolphinDriveAction &newTab)
{
    auto *menu = new QMenu(owner);
    menu->setObjectName(QStringLiteral("DolphinDriveMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->addAction(QIcon::fromTheme(QStringLiteral("document-open-symbolic")), label("Open"),
                    owner, [owner, drive, open] { openDolphinDrive(drive, owner, open); });
    if (newTab)
        menu->addAction(QIcon::fromTheme(QStringLiteral("tab-new-symbolic")), label("Open in new tab"),
                        owner, [owner, drive, newTab] { openDolphinDrive(drive, owner, newTab); });
    menu->addSeparator();
    menu->addAction(QIcon::fromTheme(QStringLiteral("folder")), label("Start folder…"), owner, [owner, drive] {
        withDolphinDrive(drive, owner, [owner](const DolphinDrive &current) { editDolphinDrive(current, owner->window()); });
    });
    if (drive.index.isValid() && (drive.kind != DolphinDrive::Network || drive.root.isLocalFile())) {
        auto *model = const_cast<QAbstractItemModel *>(drive.index.model());
        const auto tearDownAllowed = model->roleNames().key("isTeardownAllowed", -1);
        const QModelIndex index = drive.index;
        bool separator = false;
        for (const auto *name : {"teardownActionForIndex", "ejectActionForIndex"}) {
            QAction *action = nullptr;
            if (QMetaObject::invokeMethod(model, name, Qt::DirectConnection, Q_RETURN_ARG(QAction *, action),
                                          Q_ARG(QModelIndex, index)) && action) {
                if (!separator) {
                    menu->addSeparator();
                    separator = true;
                }
                action->setParent(menu);
                menu->addAction(action);
                const bool eject = QLatin1String(name) == QLatin1String("ejectActionForIndex");
                const auto *method = eject ? "requestEject" : "requestTeardown";
                if (!eject)
                    action->setEnabled(index.data(tearDownAllowed).toBool());
                QObject::connect(action, &QAction::triggered, menu, [persistent = drive.index, method] {
                    if (persistent.isValid())
                        QMetaObject::invokeMethod(const_cast<QAbstractItemModel *>(persistent.model()), method,
                                                  Q_ARG(QModelIndex, QModelIndex(persistent)));
                });
            }
        }
    }
    menu->popup(global);
}
