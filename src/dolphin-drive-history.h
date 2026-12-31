// Device visibility never edits Places, mounts or KDE Connect pairing.
// Only deliberate choices go to disk. Offline entries have no operable URL,
// QModelIndex, mount handle or user credentials.
struct DolphinDriveHistory {
    struct Record {
        QString key, name;
        DolphinDrive::Kind kind;
        bool phone = false;
        bool temporary = false;
        qint64 since = 0;
        bool showOffline = false;
        bool operator==(const Record &) const = default;
    };
    static constexpr int limit = 5;
    static constexpr qint64 lifetime = 24 * 60 * 60 * 1000LL;
    QMap<QString, Record> hidden;
    QMap<QString, Record> present;
    QList<Record> recent;
    bool automatic = true;

    static Record record(const DolphinDrive &d)
    {
        return {d.identity, d.name.simplified().left(160), d.kind, dolphinKdeConnect(d.root), d.temporaryIdentity};
    }

    static QString phoneId(const QUrl &url)
    {
        if (!dolphinKdeConnect(url))
            return {};
        return (url.host().isEmpty() ? url.path().section('/', 1, 1) : url.host()).toLower();
    }

    void expire(qint64 now)
    {
        recent.removeIf([now](const Record &r) { return now < r.since || now - r.since >= lifetime; });
    }

    void remember(Record r, qint64 now)
    {
        if (r.key.isEmpty() || r.kind == DolphinDrive::System || hidden.contains(r.key))
            return;
        for (const auto &known : std::as_const(recent))
            if (r.key == known.key)
                return; // A refresh is not a new disconnect.
        r.since = now;
        r.showOffline = false;
        recent.prepend(r);
        if (recent.size() > limit)
            recent.removeLast();
    }

    // Saved remote bookmarks remain available without probing a remote host.
    // A disconnected phone bookmark must not renew an expired history entry.
    void observe(const QList<DolphinDrive> &devices, qint64 now)
    {
        expire(now);
        QMap<QString, Record> next;
        QSet<QString> unknownPhones;
        for (const auto &d : devices) {
            if (d.kind == DolphinDrive::System || d.identity.isEmpty())
                continue;
            if (d.disconnected) {
                if (!offlinePhones.contains(d.identity))
                    remember(record(d), now);
                unknownPhones.insert(d.identity);
            } else {
                next.insert(d.identity, record(d));
            }
        }
        offlinePhones = std::move(unknownPhones);
        for (const auto &r : std::as_const(present))
            if (!next.contains(r.key) && (r.kind != DolphinDrive::Network || r.phone))
                remember(r, now);
        // IDs without persistent volume metadata can only refer to the
        // current connection. A recycled USB port must start visible.
        hidden.removeIf([&](auto it) {
            if (!it->temporary || next.contains(it.key()))
                return false;
            return std::none_of(recent.cbegin(), recent.cend(), [&](const Record &r) { return r.key == it.key(); });
        });
        present = std::move(next);
        recent.removeIf([this](const Record &r) { return present.contains(r.key); });
    }

    QList<DolphinDrive> visible(const QList<DolphinDrive> &raw) const
    {
        QList<DolphinDrive> result;
        QSet<QString> seen;
        for (const auto &d : raw) {
            if (d.kind != DolphinDrive::System && (d.disconnected || hidden.contains(d.identity)))
                continue;
            if (!d.identity.isEmpty() && seen.contains(d.identity))
                continue;
            seen.insert(d.identity);
            result.append(d);
        }
        for (const auto &r : recent) {
            if ((automatic && !r.showOffline) || hidden.contains(r.key) || seen.contains(r.key))
                continue;
            DolphinDrive placeholder{r.kind, r.name, {}, {}, label("Disconnected"), {}};
            placeholder.identity = r.key;
            placeholder.disconnected = true;
            placeholder.temporaryIdentity = r.temporary;
            result.append(placeholder);
        }
        return result;
    }

    QList<Record> away() const
    {
        auto result = recent;
        result.removeIf([this](const Record &r) { return hidden.contains(r.key); });
        return result;
    }

    void preferences(const QString &path)
    {
        QSettings settings(path, QSettings::IniFormat);
        settings.sync();
        automatic = settings.value(QStringLiteral("Visibility/Automatic"), true).toBool();
        settings.beginGroup(QStringLiteral("HiddenDrives"));
        for (auto it = hidden.begin(); it != hidden.end();) {
            if (!it->temporary) it = hidden.erase(it);
            else ++it;
        }
        for (const auto &key : settings.childKeys()) {
            const auto v = settings.value(key).toStringList();
            bool ok = false;
            const int kind = v.value(1).toInt(&ok);
            if (key.size() != 64 || !ok || kind < DolphinDrive::Local || kind > DolphinDrive::Removable)
                continue;
            // A 2.8.0 USB rule identifies the filesystem only. Leave it intact
            // for rollback, but never silently assign it to the next clone.
            if (kind == DolphinDrive::Removable && v.value(3) != "usb-v2")
                continue;
            hidden.insert(key, {key, v.value(0).simplified().left(160), DolphinDrive::Kind(kind), v.value(2) == "1"});
        }
    }

    // Write only affected keys. Other windows may have changed unrelated drives
    // or the user's per-drive start folder while a menu was open.
    bool change(const QString &path, const QList<Record> &rows, bool hide)
    {
        // QSettings also flushes on destruction, even after an early return.
        // Reject the entire request before mutating any visibility rule.
        for (const auto &r : rows)
            if (r.kind == DolphinDrive::System || r.key.isEmpty() || r.key.contains('/'))
                return false;
        QSettings settings(path, QSettings::IniFormat);
        settings.beginGroup(QStringLiteral("HiddenDrives"));
        for (const auto &r : rows) {
            if (r.temporary)
                continue;
            if (hide) {
                QStringList fields{r.name, QString::number(int(r.kind)), r.phone ? "1" : "0"};
                if (r.kind == DolphinDrive::Removable) fields.append(QStringLiteral("usb-v2"));
                settings.setValue(r.key, fields);
            } else
                settings.remove(r.key);
        }
        settings.sync();
        if (settings.status() != QSettings::NoError)
            return false;
        for (const auto &r : rows) {
            if (hide)
                hidden.insert(r.key, {r.key, r.name, r.kind, r.phone, r.temporary});
            else
                hidden.remove(r.key);
        }
        return true;
    }

private:
    QSet<QString> offlinePhones;
};
