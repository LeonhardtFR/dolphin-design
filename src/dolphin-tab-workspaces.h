// Deliberate, user-named snapshots, separate from automatic tab annotations.
// Do not persist search queries, network locations or user information. Never
// open any path on application startup. The catalogue is local to this user.
class DolphinTabWorkspaces final
{
public:
    static constexpr int limit = 64;

    static QJsonObject capture(QTabWidget *tabs, const QList<QUrl> &locations)
    {
        if (!tabs || tabs->count() != locations.size())
            return {};
        QJsonArray rows;
        int current = 0;
        for (int i = 0; i < tabs->count(); ++i) {
            const auto &url = locations.at(i);
            const auto path = DolphinTabState::localFolder(url);
            if (path.isEmpty() || path.startsWith(QLatin1String("//")) || path.contains(QChar::Null))
                continue;
            const auto *page = tabs->widget(i);
            if (i == tabs->currentIndex())
                current = rows.size();
            rows.append(QJsonObject{
                {"path", url == dolphinComputerUrl() ? QStringLiteral("@computer") : path},
                {"pin", DolphinTabState::pinned(page)}, {"group", DolphinTabState::group(page)},
                {"color", DolphinTabState::color(page)}, {"fold", DolphinTabState::folded(page)}});
        }
        if (rows.isEmpty() || rows.size() > limit)
            return {};
        return QJsonObject{{"tabs", rows}, {"current", current}};
    }

    static QUrl location(const QJsonObject &row)
    {
        const auto path = row.value("path").toString();
        if (path == QLatin1String("@computer"))
            return dolphinComputerUrl();
        if (!path.startsWith(QLatin1Char('/')) || path.startsWith(QLatin1String("//")) ||
            path.contains(QChar::Null) || QDir::cleanPath(path) != path)
            return {};
        return QUrl::fromLocalFile(path);
    }

    static bool valid(const QJsonObject &space)
    {
        const auto rows = space.value("tabs").toArray();
        const int active = space.value("current").toInt(-1);
        if (rows.size() > limit || active < 0 || active >= rows.size())
            return false;
        for (const auto &entry : rows) {
            const auto row = entry.toObject();
            const auto group = row.value("group").toString();
            const auto color = row.value("color").toInt(-2);
            if (location(row).isEmpty() || !row.value("pin").isBool() || !row.value("fold").isBool() ||
                !row.value("group").isString() || group.size() > 48 || group.simplified() != group ||
                color < -1 || color > 3)
                return false;
        }
        return true;
    }

    static QJsonObject read(bool *ok = nullptr)
    {
        if (ok)
            *ok = true;
        QFile file(catalogue());
        if (!file.exists())
            return {};
        if (file.open(QIODevice::ReadOnly) && file.size() <= maxBytes) {
            const auto doc = QJsonDocument::fromJson(file.read(maxBytes + 1));
            if (doc.isObject())
                return doc.object();
        }
        // Never overwrite an unreadable or damaged catalogue.
        if (ok)
            *ok = false;
        return {};
    }

    static bool store(const QString &name, const QJsonObject &space, const QJsonValue &expected)
    {
        if (qEnvironmentVariableIsSet("DOLPHIN_DESIGN_PROBE") ||
            name.isEmpty() || name.size() > 48 || name.simplified() != name ||
            (!space.isEmpty() && !valid(space)))
            return false;
        const auto fileName = catalogue();
        if (!QDir().mkpath(QFileInfo(fileName).absolutePath()))
            return false;
        QLockFile lock(fileName + QStringLiteral(".lock"));
        if (!lock.tryLock(0))
            return false;
        bool ok;
        auto all = read(&ok);
        // A missing workspace is distinct from a damaged non-object value.
        // Compare exactly what was shown in the confirmation prompt.
        if (!ok || all.value(name) != expected)
            return false;
        if (space.isEmpty())
            all.remove(name);
        else
            all.insert(name, space);
        const auto data = QJsonDocument(all).toJson(QJsonDocument::Compact);
        QSaveFile file(fileName);
        return data.size() <= maxBytes && file.open(QIODevice::WriteOnly) &&
               file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) &&
               file.write(data) == data.size() && file.commit();
    }

private:
    static constexpr int maxBytes = 1024 * 1024;
    static QString catalogue()
    {
        return QFileInfo(DolphinTabState::stateFile()).absolutePath() + QStringLiteral("/workspaces.json");
    }
};
