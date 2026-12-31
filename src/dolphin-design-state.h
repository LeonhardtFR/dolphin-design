// Distinguish a missing document (first use) from an unreadable one.
// In particular, never turn a read error into an empty write.
constexpr qsizetype designFileLimit = 1024 * 1024;
static std::optional<QJsonObject> designDocument(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink()) return QJsonObject{};
    QFile file(path);
    if (!info.isFile() || !file.open(QIODevice::ReadOnly) || file.size()>designFileLimit)
        return std::nullopt;
    const auto bytes=file.read(designFileLimit+1);
    if (file.error()!=QFile::NoError || bytes.size()>designFileLimit) return std::nullopt;
    const auto json=QJsonDocument::fromJson(bytes);
    if (!json.isObject()) return std::nullopt;
    return json.object();
}

static QJsonObject designReadJson(const QString &path)
{
    return designDocument(path).value_or(QJsonObject{});
}

static bool designWriteJson(const QString &path, const QJsonObject &obj)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;
    QSaveFile file(path);
    const QJsonDocument doc(obj);
    auto data=doc.toJson();
    if (data.size()>designFileLimit) data=doc.toJson(QJsonDocument::Compact);
    return data.size()<=designFileLimit && file.open(QIODevice::WriteOnly)
        && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        && file.write(data)==data.size() && file.commit();
}

static QJsonObject designManagerState(const QString &path)
{
    const QFileInfo file(path);
    if (file.isSymLink() || !file.isFile() || file.size()>65536) return {};
    return designReadJson(path);
}

// Keep this display-only check consistent with resources/schedule.py::cached_result.
// Notification delivery ("notice") says nothing about update availability.
static bool designUpdateAvailable(const QJsonObject &settings, const QJsonObject &state,
                                  const QString &installed, qint64 now)
{
    const auto mode=settings.value("updates").toString();
    const auto frequency=settings.value("frequency").toString("weekly");
    const auto channel=settings.value("channel").toString("stable");
    const auto checked=state.value("checked").toInteger();
    if ((mode!="notify" && mode!="auto") || (frequency!="daily" && frequency!="weekly")
        || (channel!="stable" && channel!="beta") || checked<=0 || checked>now
        || state.value("installed")!=installed
        || (state.contains("unreachable") && state.value("unreachable")!=QJsonValue(false))
        || state.value("policy").toArray()!=QJsonArray{mode,frequency,channel})
        return false;
    const auto latest=state.value("latest").toString();
    if (latest.size()>96) return false;
    static const QRegularExpression tag(QStringLiteral(
        R"(\Av?([0-9]+\.[0-9]+\.[0-9]+)(?:-(alpha|beta|rc)[.-]?[0-9]+)?\z)"));
    const auto match=tag.match(latest);
    if (!match.hasMatch() || (channel=="stable" && match.hasCaptured(2))) return false;
    qsizetype end=0;
    const auto version=QVersionNumber::fromString(match.captured(1),&end);
    return end==match.capturedLength(1) && version>QVersionNumber::fromString(installed);
}
