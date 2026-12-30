// Simulate udev's block records, not the final visibility hashes. Reuse the
// mount path, device node, label, filesystem UUID and partition number.
static int checkClones()
{
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    QDir dir(tmp.path());
    CHECK(dir.mkpath("run/udev/data"));
    CHECK(dir.mkpath("sys/class/block/qa1"));
    const auto write = [&](const QString &file, const QByteArray &value) {
        QFile f(dir.filePath(file));
        return f.open(QIODevice::WriteOnly) && f.write(value) == value.size();
    };
    CHECK(write("sys/class/block/qa1/dev", "8:1\n"));
    const auto settings = dir.filePath("visibility.ini");
    const QByteArray common = "E:ID_FS_UUID=duplicate-uuid\nE:ID_PART_ENTRY_NUMBER=1\nE:ID_PART_ENTRY_UUID=duplicate-partition\n";
    const auto serial = [&](int n) { return common + "E:ID_SERIAL_SHORT=test-serial-" + QByteArray::number(n) + "\n"; };
    const auto properties = [&] { return dolphinBlockProperties("/dev/qa1", dir.path()); };
    DolphinDrive usb{DolphinDrive::Removable, "USB", QUrl::fromLocalFile("/media/USB"), {}, {}, {"31","vfat","/dev/qa1",true}};
    DolphinVisibilityKeys keys;
    DolphinDriveHistory h;
    qint64 now = 123456789;
    const auto scan = [&](QList<DolphinDrive> drives) {
        keys.assign(drives, [&](const auto &) { return dolphinUsbKey(properties(), "duplicate-uuid"); });
        h.observe(drives, ++now);
        return h.visible(drives);
    };
    CHECK(write("run/udev/data/b8:1", serial(0)));
    const auto first = scan({usb});
    CHECK(first.size() == 1 && !first.first().temporaryIdentity);
    const auto original = first.first().identity;
    CHECK(h.change(settings, {h.present.value(original)}, true));
    CHECK(scan({usb}).isEmpty());
    CHECK(scan({}).isEmpty());
    h.preferences(settings);
    QSet<QString> seen;
    QList<DolphinDrive> together;
    QHash<QByteArray, QByteArray> hardware;
    for (int n = 1; n <= 50; ++n) {
        CHECK(write("run/udev/data/b8:1", serial(n)));
        auto single = scan({usb});
        CHECK(single.size() == 1 && !single.first().temporaryIdentity);
        seen.insert(single.first().identity);
        CHECK(scan({}).isEmpty());
        CHECK(h.away().size() == qMin(5, n));
        const auto suffix = QByteArray::number(n);
        auto copy = usb;
        copy.mount.id = QByteArray::number(800 + n);
        copy.mount.device = "/dev/demo" + suffix;
        copy.root = QUrl::fromLocalFile("/media/USB" + QString::fromLatin1(suffix));
        together.append(copy);
        hardware.insert(copy.mount.device, serial(n));
    }
    CHECK(seen.size() == 50 && !seen.contains(original));
    auto batch = [&hardware](const auto &d) { return dolphinUsbKey(hardware.value(d.mount.device), {}); };
    keys.assign(together, batch);
    h.observe(together, ++now);
    CHECK(h.visible(together).size() == 50 && h.away().isEmpty());
    for (const auto &d : std::as_const(together)) CHECK(seen.remove(d.identity));
    CHECK(seen.isEmpty());
    const auto last = together.last().identity;
    CHECK(h.change(settings, {h.present.value(last)}, true));
    std::reverse(together.begin(), together.end());
    keys.assign(together, batch);
    CHECK(together.first().identity == last && h.visible(together).size() == 49);
    CHECK(write("run/udev/data/b8:1", serial(0)));
    usb.root = QUrl::fromLocalFile("/media/renamed");
    usb.mount.id = "99";
    CHECK(scan({usb}).isEmpty());
    QFile saved(settings);
    CHECK(saved.open(QIODevice::ReadOnly));
    const auto data = saved.readAll();
    CHECK(data.contains(original.toLatin1()) && !data.contains("test-serial") && !data.contains("duplicate-uuid"));
    saved.close();
    CHECK(h.change(settings, h.hidden.values(), false));
    CHECK(scan({usb}).size() == 1);
    CHECK(dolphinUsbKey(common, {}).isEmpty());
    CHECK(dolphinUsbKey(common + "E:ID_SERIAL_SHORT=00000000\n", {}).isEmpty());
    CHECK(!dolphinUsbKey(common + "E:ID_WWN=0x5abc7895\n", {}).isEmpty());
    CHECK(write("run/udev/data/b8:1", common));
    const auto unknown = scan({usb});
    CHECK(unknown.size() == 1 && unknown.first().temporaryIdentity);
    CHECK(h.change(settings, {h.present.value(unknown.first().identity)}, true));
    CHECK(scan({usb}).isEmpty());
    scan({});
    CHECK(scan({usb}).size() == 1 && h.hidden.isEmpty());
    // Duplicate hardware metadata: do not let the first row win.
    CHECK(write("run/udev/data/b8:1", serial(0)));
    CHECK(h.change(settings, {DolphinDriveHistory::record(first.first())}, true));
    auto pair = scan({usb, together.first()});
    CHECK(pair.size() == 2 && pair.first().temporaryIdentity && pair.last().temporaryIdentity);
    CHECK(pair.first().identity != pair.last().identity);
    auto reversed = scan({together.first(), usb});
    CHECK(reversed.size() == 2 && reversed.first().identity == pair.last().identity);
    CHECK(scan({usb}).size() == 1);
    // A legacy filesystem-only rule cannot be transferred to either clone.
    const auto old = dolphinVisibilityDigest("volume-duplicate-uuid");
    QSettings prefs(settings, QSettings::IniFormat);
    prefs.setValue("HiddenDrives/" + old, QStringList{"USB", "3", "0"});
    prefs.sync();
    h.preferences(settings);
    CHECK(!h.hidden.contains(old) && prefs.contains("HiddenDrives/" + old));
    qInfo() << "50 USB clones, reversed order, reconnect, ambiguous devices, old settings: PASS";
    return 0;
}
