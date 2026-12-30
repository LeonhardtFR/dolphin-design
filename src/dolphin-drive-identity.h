// Removable volumes can be byte-for-byte clones. Their filesystem UUID,
// partition UUID, mount path and /dev name cannot identify the physical disk.
static QString dolphinVisibilityDigest(const QByteArray &value)
{
    return QString::fromLatin1(QCryptographicHash::hash(value, QCryptographicHash::Sha256).toHex());
}

static QByteArray dolphinUsbKey(const QByteArray &properties, const QByteArray &solidUuid)
{
    QHash<QByteArray, QByteArray> fields;
    for (const auto &line : properties.split('\n')) {
        const auto sep = line.indexOf('=');
        if (sep > 2 && line.startsWith("E:ID_"))
            fields.insert(line.mid(2, sep - 2), line.mid(sep + 1).trimmed());
    }
    const auto usable = [](QByteArray id) {
        id = id.toLower();
        if (id.startsWith("0x")) id.remove(0, 2);
        return id.size() >= 4 && id != "none" && id != "unknown" && id != "default" &&
               id != "123456789" && id != "1234567890" && id != "0123456789" &&
               id != "0123456789abcdef" && id != QByteArray(id.size(), id.front());
    };
    QByteArray hardware;
    for (const auto &field : {"ID_WWN_WITH_EXTENSION", "ID_WWN", "ID_SERIAL_SHORT"}) {
        const auto id = fields.value(field);
        if (!usable(id)) continue;
        hardware = QByteArray(field) + '=' + id;
        if (QByteArray(field) == "ID_SERIAL_SHORT")
            hardware += '\0' + fields.value("ID_VENDOR_ID") + '\0' + fields.value("ID_MODEL_ID");
        break;
    }
    auto volume = fields.value("ID_FS_UUID");
    if (volume.isEmpty()) volume = solidUuid;
    if (volume.isEmpty()) volume = fields.value("ID_PART_ENTRY_UUID");
    if (hardware.isEmpty() || volume.isEmpty())
        return {}; // No persistent choice on ambiguous media.
    // Only the digest leaves this function. Do not write hardware identifiers to disk.
    const auto data = hardware + '\0' + volume.toLower() + '\0' + fields.value("ID_PART_ENTRY_NUMBER");
    return "usb-v2-" + dolphinVisibilityDigest(data).toLatin1();
}

static QByteArray dolphinBlockProperties(const QString &device, const QString &root = {})
{
    if (!device.startsWith(QLatin1String("/dev/"))) return {};
    const QFileInfo node(device);
    const auto resolved = node.canonicalFilePath();
    const auto block = resolved.isEmpty() ? node.fileName() : QFileInfo(resolved).fileName();
    if (block.isEmpty() || block.startsWith('.')) return {};
    QFile number(root + QStringLiteral("/sys/class/block/%1/dev").arg(block));
    if (!number.open(QIODevice::ReadOnly)) return {};
    const auto dev = number.readAll().trimmed();
    if (dev.isEmpty() || dev.contains('/')) return {};
    QFile file(root + QStringLiteral("/run/udev/data/b%1").arg(QString::fromLatin1(dev)));
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.readAll();
}

// The same snapshot must give the same result regardless of the order of Places.
// If even the hardware IDs collide, neither drive inherits a permanent rule.
class DolphinVisibilityKeys
{
public:
    template<typename Resolve>
    void assign(QList<DolphinDrive> &devices, Resolve stableKey)
    {
        QHash<QByteArray, int> counts;
        QList<QByteArray> keys;
        for (const auto &d : std::as_const(devices)) {
            auto k = d.kind == DolphinDrive::System ? QByteArray("system") : stableKey(d);
            if (d.kind == DolphinDrive::Removable && !k.isEmpty() && ++counts[k] > 1)
                ambiguous.insert(k);
            keys.append(k);
        }
        QHash<QByteArray, quint64> active;
        entries.removeIf([](auto it) { return !it.key().isValid(); });
        QSet<QByteArray> seen;
        for (qsizetype i = 0; i < devices.size(); ++i) {
            auto &d = devices[i];
            auto key = keys.at(i);
            d.temporaryIdentity = false;
            if (d.kind == DolphinDrive::System) {
                d.identity = QStringLiteral("system");
                continue;
            }
            if (d.kind != DolphinDrive::Network &&
                (key.isEmpty() || key.startsWith("url-") || ambiguous.contains(key) || seen.contains(key))) {
                d.temporaryIdentity = true;
                quint64 token;
                if (d.index.isValid()) {
                    if (!entries.contains(d.index)) entries.insert(d.index, ++generation);
                    token = entries.value(d.index);
                } else {
                    const QByteArray instance = d.mount.id + ':' + d.mount.device;
                    token = mounts.value(instance);
                    if (!token) token = ++generation;
                    active.insert(instance, token);
                }
                key = "temporary-" + QByteArray::number(token);
            }
            seen.insert(key);
            d.identity = dolphinVisibilityDigest(key);
        }
        mounts = std::move(active);
    }

private:
    QHash<QPersistentModelIndex, quint64> entries;
    QHash<QByteArray, quint64> mounts;
    QSet<QByteArray> ambiguous;
    quint64 generation = 0;
};
