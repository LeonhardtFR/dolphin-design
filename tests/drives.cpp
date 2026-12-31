// Standalone Qt Core test. No mounted device, network, KIO or GUI required.
#include <QAbstractListModel>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QSet>
#include <QSettings>
#include <QCryptographicHash>
#include <QTemporaryDir>
#include <QUrl>
#include <unistd.h>

namespace {
QString label(const char *text) { return QString::fromUtf8(text); }
#include "../src/dolphin-drive-model.h"
#include "../src/dolphin-drive-identity.h"
#include "../src/dolphin-drive-history.h"

struct FakePlaces final : QAbstractListModel {
    enum Role { Url = Qt::UserRole + 1, Setup, Access };
    struct Place {
        DolphinDriveGroup group;
        QUrl url;
        bool setup = false;
        int access = 2;
    };
    QList<Place> rows;
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : rows.size(); }
    QHash<int, QByteArray> roleNames() const override
    {
        return {{Url, "url"}, {Setup, "isSetupNeeded"}, {Access, "deviceAccessibility"}};
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid() || index.row() >= rows.size())
            return {};
        const auto &place = rows.at(index.row());
        if (role == Url)
            return place.url;
        if (role == Setup)
            return place.setup;
        if (role == Access)
            return place.access;
        return {};
    }
    QList<DolphinDrive> collect(const DolphinMounts &mounts) const
    {
        return collectDolphinDrives(this, mounts, [this](const auto &index) { return rows.at(index.row()).group; });
    }
    void remove(int row)
    {
        beginRemoveRows({}, row, row);
        rows.removeAt(row);
        endRemoveRows();
    }
    void reset()
    {
        beginResetModel();
        rows.clear();
        endResetModel();
    }
};
}

#define CHECK(condition) do { if (!(condition)) { qCritical() << "line" << __LINE__ << #condition; return 1; } } while (false)

#include "drive-clones.h"

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    CHECK(checkClones() == 0);
    using Group = DolphinDriveGroup;
    QTemporaryDir sysfs;
    CHECK(sysfs.isValid());
    QDir root(sysfs.path());
    CHECK(root.mkpath("disk/part1") && root.mkpath("disk/part2") && root.mkpath("mapper/slaves"));
    for (const QString &part : {QStringLiteral("part1"), QStringLiteral("part2")}) {
        const auto path = root.filePath("disk/" + part);
        CHECK(QFile(path + "/partition").open(QIODevice::WriteOnly));
        CHECK(QFile::link(path, root.filePath(part)));
    }
    CHECK(QFile::link(root.filePath("disk/part2"), root.filePath("mapper/slaves/part2")));
    CHECK(dolphinPhysicalDisk("mapper", root.path()) == root.filePath("disk"));
    CHECK(dolphinPhysicalDisk("part1", root.path()) == dolphinPhysicalDisk("mapper", root.path()));
    CHECK(root.mkpath("mapper/slaves/second"));
    CHECK(dolphinPhysicalDisk("mapper", root.path()).isEmpty());
    CHECK(dolphinPhysicalDisk("../other", root.path()).isEmpty());
    CHECK(dolphinPhysicalDisk("gone", root.path()).isEmpty());
    FakePlaces local;
    local.rows = {{Group::Device, {}, true, 0}, {Group::Removable, {}, true, 0}};
    const auto volumes = local.collect({});
    CHECK(volumes.size() == 3 && !volumes[0].offlineVolume());
    CHECK(volumes[1].offlineVolume() && !volumes[2].offlineVolume());

    auto mounts = parseDolphinMounts(
        "1 0 0:1 / / ro - overlay composefs ro\n"
        "2 1 0:2 /root /sysroot rw - btrfs /dev/dm-0 rw\n"
        "3 1 8:1 / /run/media/test/USB\\040SSD rw shared:3 - ext4 /dev/sdb1 rw\n"
        "4 1 0:4 / /mnt/office rw - cifs //example.invalid/sales rw\n"
        "5 1 0:5 / /mnt/team rw - nfs4 example.invalid:/team rw\n"
        "6 1 0:6 / /mnt/ssh rw - fuse.sshfs user@example.invalid:/ rw\n"
        "malformed\n");
    const auto usb = QStringLiteral("/run/media/test/USB SSD");
    CHECK(mounts.size() == 6);
    CHECK(mounts.contains(usb));
    CHECK(mounts.value("/mnt/office").device.isEmpty());
    CHECK(dolphinSystemMount(mounts) == "/sysroot");
    CHECK(dolphinUsbBus("/sys/devices/pci/usb4/4-2/host0/block/sdb/sdb1"));
    CHECK(!dolphinUsbBus("/sys/devices/pci/nvme0/block/nvme0n1"));
    mounts[usb].usb = true; // a USB bridge reporting its SSD as a fixed disk
    FakePlaces places;
    places.rows = {
        {Group::Device, QUrl::fromLocalFile(usb)},
        {Group::Device, QUrl::fromLocalFile("/mnt/office")},
        {Group::Remote, QUrl::fromLocalFile("/mnt/office/")},
        {Group::Remote, QUrl("smb://nas.invalid/music/")},
        {Group::Remote, QUrl("smb://nas.invalid/music")},
        {Group::Remote, QUrl("network:/")},
        {Group::Removable, {}, true, 0},
        {Group::Removable, {}, true, 0},
        {Group::Device, QUrl::fromLocalFile("/boot/efi")},
    };
    const auto found = places.collect(mounts);
    CHECK(found.size() == 8); // system, USB, CIFS, two unmounted, SMB, SSHFS, NFS
    CHECK(found.at(1).kind == DolphinDrive::Removable);
    CHECK(found.at(2).kind == DolphinDrive::Network);
    CHECK(found.at(3).needsMount && found.at(4).needsMount);
    CHECK(found.at(5).root == QUrl("smb://nas.invalid/music"));
    CHECK(found.at(6).mountOnly && found.at(7).mountOnly);
    for (const auto &drive : found)
        CHECK(dolphinDriveCurrent(drive, mounts));
    auto unplugged = mounts;
    unplugged.remove(usb);
    CHECK(!dolphinDriveCurrent(found.at(1), unplugged));
    CHECK(places.collect(unplugged).size() == 7); // stale Places row, no mount
    places.rows[0].access = 3; // teardown in progress
    CHECK(!dolphinDriveCurrent(found.at(1), mounts));
    CHECK(places.collect(mounts).at(1).busy);
    places.rows[0].access = 2;
    mounts[usb].id = "99"; // another disk reused the path before a menu action
    CHECK(!dolphinDriveCurrent(found.at(1), mounts));
    CHECK(dolphinDriveCurrent(places.collect(mounts).at(1), mounts));
    places.rows[3].url = QUrl("smb://nas.invalid/other");
    CHECK(!dolphinDriveCurrent(found.at(5), mounts));
    places.rows[6].setup = false;
    CHECK(!dolphinDriveCurrent(found.at(3), mounts));
    places.remove(0);
    CHECK(!found.at(1).index.isValid());
    CHECK(!dolphinDriveCurrent(found.at(1), mounts));
    CHECK(dolphinDriveCurrent(found.at(2), mounts)); // row shifted, same device
    places.reset();
    CHECK(!dolphinDriveCurrent(found.at(2), mounts));
    const auto orphaned = places.collect(mounts);
    CHECK(orphaned.size() == 5); // mounted USB + three shares without any Places rows
    mounts.remove(usb);
    mounts.remove("/mnt/team");
    CHECK(!dolphinDriveCurrent(found.at(7), mounts));
    CHECK(!dolphinDriveCurrent(orphaned.last(), mounts));
    CHECK(places.collect(mounts).size() == 3);
    CHECK(places.collect({}).size() == 1);
    places.rows = {
        {Group::Remote, QUrl("kdeconnect://device0001/")},
        {Group::Remote, QUrl("smb://nas.invalid/Studio_A")},
    };
    const auto shares = places.collect({});
    CHECK(shares.size() == 3);
    const auto bridge = QStringLiteral("/run/user/%1/device0001").arg(geteuid());
    DolphinMounts transport{{bridge, {"23", "fuse.sshfs", {}}}};
    CHECK(places.collect(transport).size() == 3);
    places.rows.append({Group::Remote, QUrl::fromLocalFile(bridge + "/")});
    CHECK(places.collect(transport).size() == 3);
    places.rows.last().group = Group::Device;
    const auto paired = places.collect(transport);
    CHECK(paired.size() == 3 && paired[1].root.scheme() == "kdeconnect");
    transport.insert(bridge + "-second", {"24", "fuse.sshfs", {}});
    CHECK(places.collect(transport).size() == 4);
    transport[bridge].type = "nfs";
    CHECK(places.collect(transport).size() == 5);
    CHECK(shares[1].name == "KDE Connect" && shares[1].details == "KDE Connect");
    CHECK(shares[2].name == "Studio_A" && shares[2].details == QStringLiteral("SMB · nas.invalid"));
    // Exercise the same parser, Places reconciliation, history, visibility and
    // persistence as the real views. No block device or mount is created.
    QTemporaryDir preferences;
    CHECK(preferences.isValid());
    const auto settings = preferences.filePath("drives.ini");
    const auto idFor = [](int i) {
        return QString::fromLatin1(QCryptographicHash::hash(QByteArray("volume-fixture-") +
            QByteArray::number(i), QCryptographicHash::Sha256).toHex());
    };
    auto connection = [&](int id) {
        auto m = parseDolphinMounts("1 0 0:1 / / rw - ext4 /dev/system rw\n"
            "2 1 8:1 / /media/USB rw - vfat /dev/fake1 rw\n");
        m["/media/USB"].usb = true;
        m["/media/USB"].id = QByteArray::number(id + 10);
        FakePlaces simulated;
        simulated.rows = {{Group::Removable, QUrl::fromLocalFile("/media/USB")}};
        auto list = simulated.collect(m);
        list[1].identity = idFor(id);
        return list;
    };
    DolphinDriveHistory h;
    qint64 now = 1000000000;
    QList<DolphinDrive> many;
    for (int i = 1; i <= 50; ++i) {
        auto list = connection(i);
        CHECK(list.size() == 2 && list.last().kind == DolphinDrive::Removable);
        many.append(list.last());
        h.observe(list, ++now);
        CHECK(h.visible(list).size() == 2 && h.present.size() == 1);
        h.observe({}, ++now);
        CHECK(h.visible({}).isEmpty() && h.away().size() == qMin(i, 5));
        CHECK(h.away().front().key == idFor(i));
    }
    CHECK(h.recent.last().key == idFor(46));
    CHECK(!QFileInfo::exists(settings));
    h.automatic = false;
    CHECK(h.visible({}).size() == 5);
    for (const auto &d : h.visible({}))
        CHECK(d.disconnected && !dolphinDriveCurrent(d, {}) && d.root.isEmpty() && !d.index.isValid());
    h.automatic = true;
    h.recent.first().showOffline = true;
    CHECK(h.visible({}).size() == 1);
    h.observe(connection(50), ++now);
    CHECK(h.recent.size() == 4 && h.visible(connection(50)).size() == 2);
    h.observe({}, ++now);
    CHECK(h.visible({}).isEmpty() && h.recent.size() == 5);
    h.observe({}, now + DolphinDriveHistory::lifetime - 1);
    CHECK(h.recent.size() == 1);
    h.observe({}, now += DolphinDriveHistory::lifetime);
    CHECK(h.recent.isEmpty());
    h.observe(many, ++now);
    CHECK(h.visible(many).size() == 50 && h.present.size() == 50);
    CHECK(h.visible(many + many).size() == 50);
    CHECK(!h.change(settings, {DolphinDriveHistory::record(connection(1).first())}, true));
    const auto system = DolphinDriveHistory::record(connection(1).first());
    CHECK(!h.change(settings, {h.present[idFor(7)], system}, true));
    DolphinDriveHistory untouched;
    untouched.preferences(settings);
    CHECK(h.hidden.isEmpty() && untouched.hidden.isEmpty());
    CHECK(h.change(settings, {h.present[idFor(7)], h.present[idFor(9)]}, true));
    CHECK(!h.change(settings, {h.present[idFor(7)], system}, false));
    untouched.preferences(settings);
    CHECK(h.hidden.size() == 2 && untouched.hidden == h.hidden);
    CHECK(h.visible(many).size() == 48);
    h.observe({}, ++now);
    CHECK(h.recent.size() == 5 && h.hidden.size() == 2);
    DolphinDriveHistory nextSession;
    nextSession.preferences(settings);
    CHECK(nextSession.recent.isEmpty() && nextSession.hidden.size() == 2);
    auto renamed = connection(7);
    renamed[1].root = QUrl::fromLocalFile("/media/renamed");
    renamed[1].name = "Renamed";
    nextSession.observe(renamed, ++now);
    CHECK(nextSession.visible(renamed).size() == 1);
    CHECK(nextSession.visible(connection(8)).size() == 2);
    CHECK(nextSession.change(settings, {nextSession.hidden[idFor(7)]}, false));
    CHECK(nextSession.visible(renamed).size() == 2);
    CHECK(nextSession.change(settings, nextSession.hidden.values(), false));
    nextSession.preferences(settings);
    CHECK(nextSession.hidden.isEmpty());
    DolphinDriveHistory anonymous;
    for (int i = 1; i <= 50; ++i) {
        auto unknown = connection(i);
        unknown.last().temporaryIdentity = true;
        anonymous.observe(unknown, ++now);
        CHECK(anonymous.change(settings, {anonymous.present[idFor(i)]}, true));
        CHECK(anonymous.visible(unknown).size() == 1);
        anonymous.observe({}, ++now);
        CHECK(anonymous.hidden.isEmpty() && anonymous.recent.isEmpty());
    }
    anonymous.preferences(settings);
    CHECK(anonymous.hidden.isEmpty());
    auto phone = shares[1];
    phone.identity = idFor(60);
    CHECK(DolphinDriveHistory::phoneId(phone.root) == "device0001");
    CHECK(DolphinDriveHistory::phoneId(QUrl("kdeconnect:/device0001/DCIM")) == "device0001");
    auto share = shares[2];
    share.identity = idFor(61);
    nextSession.observe({phone, share}, ++now);
    phone.disconnected = true;
    nextSession.observe({phone, share}, ++now);
    CHECK(nextSession.visible({phone, share}).size() == 1 && nextSession.recent.first().phone);
    nextSession.observe({phone, share}, now += DolphinDriveHistory::lifetime);
    nextSession.observe({phone, share}, ++now);
    CHECK(nextSession.recent.isEmpty());
    phone.disconnected = false;
    nextSession.observe({phone, share}, ++now);
    CHECK(nextSession.visible({phone, share}).size() == 2);
    CHECK(nextSession.change(settings, {nextSession.present[phone.identity]}, true));
    nextSession.observe({}, ++now);
    CHECK(nextSession.recent.isEmpty());
    nextSession.observe({phone}, ++now);
    CHECK(nextSession.visible({phone}).isEmpty());
    qInfo() << "50 unique simulated USB volumes, sequential and concurrent: PASS; max history 5, expiry, restore, phone and system protection: PASS";
    return 0;
}
