#include "dolphin-drive-model.h"
#include "dolphin-drive-identity.h"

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
    if (designIconStyle()!="classic") {
        const auto art=designArtwork("pc");
        if (!art.isNull()) return art;
    }
    return computer;
}

static QIcon dolphinClassicDriveIcon(const DolphinDrive &drive);

QIcon dolphinSidebarDriveIcon(const DolphinDrive &drive)
{
    if (designIconStyle()!="classic") {
        static constexpr const char *names[]={"system","drive","server","usb"};
        const auto art=designArtwork(dolphinKdeConnect(drive.root)?"phone":names[drive.kind]);
        if (!art.isNull()) return art;
    }
    return dolphinClassicDriveIcon(drive);
}

static QIcon dolphinClassicDriveIcon(const DolphinDrive &drive)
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

// Only shorten Solid's generated descriptions. Never replace a volume label
// or a bookmark name that happens to contain a number.
static QString dolphinVolumeName(const DolphinDrive &drive, QString &device)
{
    if (!drive.needsMount || drive.kind != DolphinDrive::Local)
        return drive.name;
    const auto description = drive.name.simplified();
    const auto split = description.lastIndexOf(QLatin1String(" ("));
    if (split < 0 || !description.endsWith(QLatin1Char(')')))
        return drive.name;
    const auto node = description.mid(split + 2, description.size() - split - 3);
    if (node.isEmpty() || !node.back().isDigit() ||
        !(node.startsWith(QLatin1String("nvme")) || node.startsWith(QLatin1String("mmcblk")) ||
          node.startsWith(QLatin1String("sd")) || node.startsWith(QLatin1String("vd")) ||
          node.startsWith(QLatin1String("hd"))))
        return drive.name;
    auto size = description.left(split);
    const auto prefix = QStringLiteral("Disque dur interne ");
    const auto suffix = QStringLiteral(" Internal Drive");
    if (size.startsWith(prefix))
        size.remove(0, prefix.size());
    else if (size.endsWith(suffix))
        size.chop(suffix.size());
    else
        return drive.name;
    auto number = size.section(QLatin1Char(' '), 0, 0);
    const auto unit = size.section(QLatin1Char(' '), 1);
    bool numeric = false;
    QString(number).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&numeric);
    if (!numeric || unit.isEmpty() || unit.size() > 3 || (!unit.endsWith(QLatin1Char('o')) && !unit.endsWith(QLatin1Char('B'))))
        return drive.name;
    if (number.endsWith(QLatin1String(",0")) || number.endsWith(QLatin1String(".0")))
        number.chop(2);
    device = node;
    return label("Partition of %1").arg(number + QChar(QChar::Nbsp) + unit);
}

QList<DolphinDrive> dolphinDriveEntries(const QAbstractItemModel *model, const DolphinMounts &mounts)
{
    const auto *places = qobject_cast<const KFilePlacesModel *>(model);
    auto entries = collectDolphinDrives(model, mounts, [places](const QModelIndex &item) {
        if (places) {
            switch (places->groupType(item)) {
            case KFilePlacesModel::RemoteType: return DolphinDriveGroup::Remote;
            case KFilePlacesModel::DevicesType: return DolphinDriveGroup::Device;
            case KFilePlacesModel::RemovableDevicesType: return DolphinDriveGroup::Removable;
            default: break;
            }
        }
        return DolphinDriveGroup::Other;
    });

    // Solid already knows the filesystem type. Neither metadata nor hover
    // should probe the contents of an unmounted volume.
    for (auto &drive : entries) {
        if (!places || !drive.offlineVolume() || !drive.index.isValid() || !places->isDevice(drive.index))
            continue;
        QString node;
        dolphinVolumeName(drive, node);
        if (!node.isEmpty())
            drive.details = label("Partition not mounted");
        const auto device = places->deviceForIndex(drive.index);
        const auto *block = device.as<Solid::Block>();
        const auto *volume = device.as<Solid::StorageVolume>();
        // Solid's generated description may still contain a rounded IEC
        // value. Use the actual byte count, without mounting the volume.
        if (volume && !node.isEmpty()) {
            const auto bytes = volume->size();
            if (bytes > 0 && bytes <= qulonglong(std::numeric_limits<qint64>::max())) {
                const auto capacity = QLocale().formattedDataSize(qint64(bytes), 2, QLocale::DataSizeSIFormat);
                drive.name = label("Partition of %1").arg(QString(capacity).replace(QLatin1Char(' '), QChar::Nbsp));
                drive.blockName = node;
            }
        }
        if (volume && !volume->fsType().isEmpty())
            drive.details = volume->fsType() + QStringLiteral(" · ") + drive.details;
        if (!block)
            continue;
        drive.blockName = QFileInfo(block->device()).fileName();
        const auto disk = dolphinPhysicalDisk(drive.blockName);
        if (disk.isEmpty())
            continue;
        for (const auto &other : std::as_const(entries)) {
            if (other.needsMount || other.kind == DolphinDrive::Network || other.mount.device.isEmpty())
                continue;
            const auto path = QFileInfo(QFile::decodeName(other.mount.device)).canonicalFilePath();
            if (path.startsWith(QLatin1String("/dev/")) && dolphinPhysicalDisk(QFileInfo(path).fileName()) == disk) {
                drive.details += QStringLiteral(" · ") + label("Same disk as %1").arg(other.name);
                break;
            }
        }
    }
    return entries;
}

QString dolphinDriveKey(const DolphinDrive &drive)
{
    if (drive.kind == DolphinDrive::System)
        return QStringLiteral("system");

    if (drive.root.isLocalFile()) {
        const auto properties = dolphinBlockProperties(QFile::decodeName(drive.mount.device));
        QByteArray partition;
        for (const auto &line : properties.split('\n')) {
            if (line.startsWith("E:ID_FS_UUID="))
                return QStringLiteral("volume-") + QString::fromLatin1(line.mid(13).trimmed());
            if (line.startsWith("E:ID_PART_ENTRY_UUID="))
                partition = line.mid(21).trimmed();
        }
        if (!partition.isEmpty())
            return QStringLiteral("partition-") + QString::fromLatin1(partition);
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

#include "dolphin-drive-registry.h"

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
        if (!device.isEmpty() && (device == drive.mount.device || device == QStorageInfo::root().device() ||
                                  device == QStorageInfo(base).device()))
            return child;
        return std::nullopt;
    }
    if (drive.kind != DolphinDrive::Network && root.isLocalFile() && folder.isLocalFile()) {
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

// Handle middle clicks before Qt can change the current row or press a
// button. Leave selection, section dragging and context menus to Qt.
class DolphinMiddleClick final : public QObject
{
public:
    DolphinMiddleClick(QAbstractButton *button, std::function<void()> action)
        : QObject(button), activate([action = std::move(action)](QPoint) { action(); })
    {
        button->installEventFilter(this);
    }

    DolphinMiddleClick(QAbstractItemView *view, std::function<void(QPoint)> action)
        : QObject(view), view(view), activate(std::move(action))
    {
        view->viewport()->installEventFilter(this);
    }

private:
    QAbstractItemView *const view = nullptr;
    std::function<void(QPoint)> activate;
    std::optional<QPoint> press;
    QPersistentModelIndex row;

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Hide || event->type() == QEvent::UngrabMouse ||
            event->type() == QEvent::WindowDeactivate || event->type() == QEvent::EnabledChange)
            press.reset();
        if (event->type() != QEvent::MouseButtonPress && event->type() != QEvent::MouseButtonDblClick &&
            event->type() != QEvent::MouseButtonRelease && !(press && event->type() == QEvent::MouseMove))
            return false;
        auto *mouse = static_cast<QMouseEvent *>(event);
        const auto point = mouse->position().toPoint();
        if (press && (point - *press).manhattanLength() >= QApplication::startDragDistance())
            press.reset();
        if (mouse->button() != Qt::MiddleButton)
            return false;
        auto *target = static_cast<QWidget *>(watched);
        const bool hit = target->isEnabled() && target->rect().contains(point) && !target->childAt(point);
        event->accept();
        if (event->type() != QEvent::MouseButtonRelease) {
            press = hit ? std::optional<QPoint>(point) : std::nullopt;
            if (view)
                row = view->indexAt(point);
        } else {
            // A disconnect or refresh can replace a row under the pointer.
            const auto start = std::exchange(press, std::nullopt);
            if (hit && start && (!view || (row.isValid() && row == view->indexAt(point))))
                activate(point);
        }
        return true;
    }
};

// Keep path resolution and device checks away from the GUI. No model or widget
// is accessed by a worker. Remote paths are checked by a cancellable KIO job.
void checkDolphinDriveFolder(const DolphinDrive &drive, const QUrl &folder, QWidget *owner,
                             std::function<void(std::optional<QString>)> done)
{
    if (drive.kind != DolphinDrive::Network && drive.root.isLocalFile() && folder.isLocalFile()) {
        const DolphinDrive source{drive.kind, {}, drive.root, {}, {}, drive.mount};
        const QPointer<QWidget> target(owner);
        QThreadPool::globalInstance()->start([source, target, folder, done = std::move(done)] {
            const auto relative = dolphinDriveStoredPath(source, folder);
            QMetaObject::invokeMethod(qApp, [target, relative, done] {
                if (target)
                    done(relative);
            }, Qt::QueuedConnection);
        });
        return;
    }
    const auto relative = dolphinDriveStoredPath(drive, folder);
    if (!relative || *relative == QLatin1String(".")) {
        done(relative);
        return;
    }
    auto *job = KIO::stat(folder, KIO::HideProgressInfo);
    QTimer::singleShot(10000, job, [job] { job->kill(KJob::EmitResult); });
    QObject::connect(owner, &QObject::destroyed, job, [job] { job->kill(); });
    QObject::connect(job, &KJob::result, owner, [job, relative, done = std::move(done)] {
        done(!job->error() && job->statResult().isDir() ? relative : std::nullopt);
    });
}

bool dolphinMountPending(const DolphinDrive &drive, const QWidget *owner)
{
    if (!drive.needsMount)
        return false;
    const auto name = QStringLiteral("DolphinDriveMount");
    for (const auto *request : owner->findChildren<QTimer *>(name, Qt::FindDirectChildrenOnly))
        if (request->isActive() && request->property("drive").value<QPersistentModelIndex>() == drive.index)
            return true;
    return false;
}

void withDolphinDrive(const DolphinDrive &drive, QWidget *owner, std::function<void(const DolphinDrive &)> ready)
{
    if (!dolphinDriveCurrent(drive))
        return;
    if (!drive.needsMount) {
        ready(drive);
        return;
    }
    const auto *model = drive.index.model();
    auto *places = qobject_cast<KFilePlacesModel *>(const_cast<QAbstractItemModel *>(model));
    if (!places || dolphinMountPending(drive, owner))
        return;
    auto *pending = new QTimer(owner);
    pending->setObjectName(QStringLiteral("DolphinDriveMount"));
    pending->setProperty("drive", QVariant::fromValue(drive.index));
    pending->setSingleShot(true);
    QObject::connect(pending, &QTimer::timeout, pending, &QObject::deleteLater);
    pending->start(60000);
    QObject::connect(places, &KFilePlacesModel::setupDone, pending,
        [pending, owner, index = drive.index, ready = std::move(ready)](const QModelIndex &item, bool ok) {
            if (!pending->isActive() || !index.isValid() || item != index)
                return;
            pending->stop();
            pending->deleteLater();
            if (!ok) {
                QToolTip::showText(owner->mapToGlobal(owner->rect().center()), label("Could not mount this device."), owner);
                return;
            }
            // Let the Places model finish applying the new mount URL first.
            QTimer::singleShot(0, owner, [index, ready] {
                if (!index.isValid())
                    return;
                const auto mounts = readDolphinMounts();
                for (const auto &current : dolphinDriveEntries(index.model(), mounts)) {
                    if (current.index == index && !current.needsMount && dolphinDriveCurrent(current, mounts)) {
                        ready(current);
                        return;
                    }
                }
            });
        });
    QObject::connect(model, &QAbstractItemModel::rowsRemoved, pending, [pending, index = drive.index] {
        if (!index.isValid())
            pending->deleteLater();
    });
    QObject::connect(model, &QAbstractItemModel::modelReset, pending, &QObject::deleteLater);
    QObject::connect(model, &QObject::destroyed, pending, &QObject::deleteLater);
    places->requestSetup(drive.index);
}

static void dolphinVolumeInfo(QWidget *owner, const DolphinDrive &drive, DolphinDriveRegistry *registry = nullptr)
{
    if (!drive.offlineVolume() || !dolphinDriveCurrent(drive))
        return;
    QString node;
    const auto name = dolphinVolumeName(drive, node);
    if (!drive.blockName.isEmpty())
        node = drive.blockName;
    auto *box = new QMessageBox(QMessageBox::Information, label("Volume details"), QString(), QMessageBox::Close, owner);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setObjectName(QStringLiteral("DolphinVolumeInfo"));
    box->setTextFormat(Qt::PlainText);
    box->setText(node.isEmpty() ? name : name + QStringLiteral("  (") + node + QLatin1Char(')'));
    box->setInformativeText(drive.details);
    auto *mount = box->addButton(label("Mount"), QMessageBox::AcceptRole);
    QObject::connect(mount, &QPushButton::clicked, owner, [owner, drive] {
        withDolphinDrive(drive, owner, [](const DolphinDrive &) {});
    });
    if (registry) {
        auto *hide = box->addButton(label("Hide drive"), QMessageBox::ActionRole);
        QObject::connect(hide, &QPushButton::clicked, registry, [registry, drive] {
            if (dolphinDriveCurrent(drive)) registry->hideDrive(drive.identity);
        });
    }
    box->setDefaultButton(QMessageBox::Close);
    box->open();
}

void openDolphinDrive(const DolphinDrive &drive, QWidget *owner, const DolphinDriveAction &open)
{
    if (!open || !dolphinDriveCurrent(drive) || dolphinMountPending(drive, owner))
        return;
    const auto request = owner->property("driveOpenRequest").toULongLong() + 1;
    owner->setProperty("driveOpenRequest", request);
    const auto relevant = [owner, request] {
        return owner->isVisible() && request == owner->property("driveOpenRequest").toULongLong();
    };
    withDolphinDrive(drive, owner, [owner, open, relevant](const DolphinDrive &current) {
        if (!relevant())
            return;
        const auto preferred = dolphinDrivePreference(current);
        if (preferred.isEmpty()) {
            open(current.root);
            return;
        }
        checkDolphinDriveFolder(current, preferred, owner,
            [current, owner, relevant, preferred, open](const std::optional<QString> &relative) {
                if (!relevant() || !dolphinDriveCurrent(current))
                    return;
                if (!relative)
                    QToolTip::showText(owner->mapToGlobal(owner->rect().center()),
                        label("Start folder unavailable. Opening the default location."), owner);
                open(relative ? preferred : current.root);
            });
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
    const auto save = [dialog, error, drive, key = QStringLiteral("Ouverture/") + dolphinDriveKey(drive)](const QString &relative) {
        if (!dialog->isVisible() || !dolphinDriveCurrent(drive)) {
            error->setText(label("Folder unavailable"));
            error->show();
            return;
        }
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
        if (!dolphinDriveCurrent(drive))
            return;
        const QPointer<QLineEdit> target(path);
        const auto chosen = QFileDialog::getExistingDirectoryUrl(dialog, label("Choose a folder"), destination(),
            QFileDialog::ShowDirsOnly, {drive.root.scheme()});
        if (target && !chosen.isEmpty() && dolphinDriveCurrent(drive))
            target->setText(chosen.toDisplayString(display));
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    QObject::connect(reset, &QPushButton::clicked, dialog, [save] { save(QStringLiteral(".")); });
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, [=] {
        const auto folder = destination();
        if (!dolphinDriveCurrent(drive)) {
            error->setText(label("Folder unavailable"));
            error->show();
            return;
        }
        apply->setEnabled(false);
        error->setText(label("Checking folder…"));
        error->show();
        checkDolphinDriveFolder(drive, folder, dialog, [=](const std::optional<QString> &relative) {
            apply->setEnabled(true);
            if (relative && destination() == folder)
                save(*relative);
            else
                error->setText(label("Choose an accessible folder on this drive."));
        });
    });
    dialog->resize(480, dialog->sizeHint().height());
    dialog->open();
}

void dolphinDriveMenu(QWidget *owner, const QPoint &global, const DolphinDrive &drive, const DolphinDriveAction &open,
                      const DolphinDriveAction &newTab, DolphinDriveRegistry *registry)
{
    if (!drive.disconnected && !dolphinDriveCurrent(drive))
        return;
    auto *menu = new QMenu(owner);
    menu->setObjectName(QStringLiteral("DolphinDriveMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    const auto visibility = [=] {
        if (!registry) return;
        if (!menu->actions().isEmpty()) menu->addSeparator();
        if (drive.disconnected && registry->history.automatic)
            menu->addAction(label("Hide offline"), registry, [=] { registry->toggleOffline(drive.identity); });
        if (drive.kind != DolphinDrive::System)
            menu->addAction(QIcon::fromTheme(QStringLiteral("view-hidden")), label(drive.temporaryIdentity ?
                "Hide for this session" : "Hide drive"), registry, [=] {
                if (drive.disconnected || dolphinDriveCurrent(drive)) registry->hideDrive(drive.identity);
            })->setObjectName(QStringLiteral("DolphinHideDrive"));
        if (auto *manage = owner->window()->findChild<QAction *>(QStringLiteral("DolphinManageDrivesAction")))
            menu->addAction(manage);
    };
    if (drive.disconnected) {
        visibility();
        menu->popup(global);
        return;
    }
    if (drive.offlineVolume()) {
        menu->addAction(label("Volume details"), owner, [owner, drive, guard = QPointer(registry)] { dolphinVolumeInfo(owner, drive, guard); });
        menu->addAction(label("Mount"), owner, [owner, drive] {
            withDolphinDrive(drive, owner, [](const DolphinDrive &) {});
        });
        visibility();
        menu->popup(global);
        return;
    }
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
                const int allowed = model->roleNames().key(eject ? "isEjectAllowed" : "isTeardownAllowed", -1);
                action->setEnabled(allowed >= 0 && index.data(allowed).toBool());
                QObject::connect(action, &QAction::triggered, menu, [drive, method, allowed] {
                    if (allowed >= 0 && dolphinDriveCurrent(drive) && drive.index.data(allowed).toBool())
                        QMetaObject::invokeMethod(const_cast<QAbstractItemModel *>(drive.index.model()), method,
                                                  Q_ARG(QModelIndex, QModelIndex(drive.index)));
                });
            }
        }
    }
    visibility();
    menu->popup(global);
}
