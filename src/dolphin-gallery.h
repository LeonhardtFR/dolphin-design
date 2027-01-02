namespace {
constexpr auto PreviewReady = "_ZN3KIO10PreviewJob10gotPreviewERK9KFileItemRK7QPixmap";
constexpr auto DrawPixmap = "_ZN23KStandardItemListWidget10drawPixmapEP8QPainterRK7QPixmap";
constexpr auto IconPixmap = "_ZNK23KStandardItemListWidget13pixmapForIconERK7QStringRK5QSizeN5QIcon4ModeE";

class VideoDurations : public QObject
{
public:
    explicit VideoDurations(QObject *parent) : QObject(parent), process(this), timeout(this)
    {
        timeout.setSingleShot(true);
        timeout.setInterval(2500);
        process.setStandardErrorFile(QProcess::nullDevice());
        connect(&timeout, &QTimer::timeout, &process, &QProcess::kill);
        connect(&process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
            const auto output = process.readAllStandardOutput().trimmed();
            bool valid = false;
            const double seconds = output.toDouble(&valid);
            finish(code == 0 && status == QProcess::NormalExit && valid ? seconds : 0);
        });
        connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
                finish(0);
        });
    }

    QString get(qint64 thumbnail, const QUrl &url, QGraphicsWidget *cell)
    {
        if (const auto *found = values.object(thumbnail))
            return *found;
        if (!url.isLocalFile()) return {};
        if (auto found=cells.find(thumbnail); found!=cells.end()) {
            if (!found->contains(cell)) found->append(cell);
            return {};
        }
        if (pending.size() >= 12) return {};
        const auto path = url.toLocalFile();
        const QMimeDatabase database;
        if (!database.mimeTypeForFile(path, QMimeDatabase::MatchExtension).name().startsWith(QLatin1String("video/"))) {
            values.insert(thumbnail, new QString);
            return {};
        }
        cells.insert(thumbnail, {cell});
        pending.append({thumbnail, path});
        start();
        return {};
    }

private:
    struct Request {
        qint64 thumbnail;
        QString path;
    };

    QCache<qint64, QString> values{256};
    QHash<qint64, QList<QPointer<QGraphicsWidget>>> cells;
    QList<Request> pending;
    std::optional<Request> current;
    QProcess process;
    QTimer timeout;

    static bool matches(const QGraphicsWidget *cell,qint64 thumbnail)
    {
        static const auto value = symbol<QVariant (*)(const void *, const QByteArray &)>(
            "_ZNK15KItemListWidget5valueERK10QByteArray");
        return value && cell && cell->isVisible() && cell->scene() &&
               value(cell,QByteArrayLiteral("iconPixmap")).value<QPixmap>().cacheKey()==thumbnail;
    }

    bool hasVisibleCell(qint64 thumbnail) const
    {
        const auto list=cells.value(thumbnail);
        return std::any_of(list.cbegin(),list.cend(),[thumbnail](auto cell){return matches(cell,thumbnail);});
    }

    void start()
    {
        if (current) return;
        // A fast folder switch can recycle every visible cell before the
        // next probe starts. Do not spend seconds processing the old queue.
        while (!pending.isEmpty()) {
            const auto request=pending.takeFirst();
            if (hasVisibleCell(request.thumbnail)) {
                current=request;
                break;
            }
            cells.remove(request.thumbnail);
        }
        if (!current) return;
        timeout.start();
        process.start(QStringLiteral("ffprobe"),
                      {QStringLiteral("-v"), QStringLiteral("error"),
                       QStringLiteral("-protocol_whitelist"), QStringLiteral("file"),
                       QStringLiteral("-show_entries"), QStringLiteral("format=duration"),
                       QStringLiteral("-of"), QStringLiteral("default=noprint_wrappers=1:nokey=1"),
                       QStringLiteral("-i"), current->path}, QIODevice::ReadOnly);
    }

    void finish(double seconds)
    {
        if (!current)
            return;
        timeout.stop();
        QString badge;
        if (std::isfinite(seconds) && seconds > 0 && seconds < 36000000) {
            const int whole = qMax(1, qRound(seconds));
            const QString minutes = QString::number(whole / 60);
            const QString tail = QString::number(whole % 60).rightJustified(2, QLatin1Char('0'));
            badge = minutes + QLatin1Char(':') + tail;
        }
        const auto key = current->thumbnail;
        values.insert(key, new QString(badge));
        const auto targets=cells.take(key);
        if (!badge.isEmpty())
            for (auto cell : targets)
                if (matches(cell,key)) cell->update();
        current.reset();
        QTimer::singleShot(0, this, [this] { start(); });
    }
};
}

extern "C" __attribute__((visibility("default")))
void dolphin_media_preview(void *job, const KFileItem &item, const QPixmap &pixmap)
    asm("_ZN3KIO10PreviewJob10gotPreviewERK9KFileItemRK7QPixmap");
void dolphin_media_preview(void *job, const KFileItem &item, const QPixmap &pixmap)
{
    static const auto original = symbol<decltype(&dolphin_media_preview)>(PreviewReady, RTLD_NEXT);
    const auto logical = pixmap.deviceIndependentSize();
    if (!layoutEnabled || logical.width() < 34 || logical.height() < 34) {
        original(job, item, pixmap);
        return;
    }
    const auto mime = item.currentMimeType();
    const auto media = mime.isValid() ? mime.name() : QMimeDatabase().mimeTypeForFile(
        item.name(), QMimeDatabase::MatchExtension).name();
    // Only decorate pages supplied by the existing KIO preview job. This
    // preserves KDE's plugin settings, cache and remote preview policy.
    const bool page = media == QLatin1String("application/pdf");
    if (!page && !media.startsWith(QLatin1String("image/")) && !media.startsWith(QLatin1String("video/"))) {
        original(job, item, pixmap);
        return;
    }
    QPixmap rounded(pixmap.size());
    rounded.setDevicePixelRatio(pixmap.devicePixelRatio());
    rounded.fill(Qt::transparent);
    QPainter painter(&rounded);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal radius = page ? 3.0 : qMin(9.0, logical.height() * .16);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::white);
    painter.drawRoundedRect(QRectF(QPointF(), logical), radius, radius);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.drawPixmap(QPointF(), pixmap);
    if (page) {
        painter.setCompositionMode(QPainter::CompositionMode_SourceAtop);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QColor(0, 0, 0, 46));
        painter.drawRoundedRect(QRectF(QPointF(), logical).adjusted(.5, .5, -.5, -.5), radius, radius);
    }
    painter.end();
    original(job, item, rounded);
}

extern "C" __attribute__((visibility("default")))
void dolphin_draw_video_badge(QGraphicsWidget *item, QPainter *painter, const QPixmap &pixmap)
    asm("_ZN23KStandardItemListWidget10drawPixmapEP8QPainterRK7QPixmap");
void dolphin_draw_video_badge(QGraphicsWidget *item, QPainter *painter, const QPixmap &pixmap)
{
    static const auto original = symbol<decltype(&dolphin_draw_video_badge)>(DrawPixmap, RTLD_NEXT);
    static const auto value = symbol<QVariant (*)(const void *, const QByteArray &)>(
        "_ZNK15KItemListWidget5valueERK10QByteArray");
    const auto size = pixmap.deviceIndependentSize();
    // Keep KIO in charge of thumbnail generation and its privacy policy.
    // In particular do not enumerate a directory or read a file in paint().
    const bool fileCell=layoutEnabled && value && item->inherits("KFileItemListWidget") && !pixmap.isNull();
    const auto thumbnail=fileCell ? value(item,QByteArrayLiteral("iconPixmap")).value<QPixmap>() : QPixmap();
    const bool lifted=fileCell && item==filePaint.item && filePaint.lift>0.;
    const bool fluentGrid=fileCell && (lifted || !thumbnail.isNull()) &&
        size.width()>32 && designIconStyle()=="fluent" && fileItemLayout(item)==0;
    const qreal opening=fluentGrid && item==filePaint.item ? filePaint.lift/1.5 : 0.;
    const bool folderPreview=fileCell && designFlag("folderPreviews");
    if (fileCell && ((!designFolderColors().isEmpty() && designFlag("folderColors")) || opening>0. ||
        (!thumbnail.isNull() && (!folderPreview || fluentGrid)))) {
        const auto file=dolphinItemFile(item);
        if (!file.isNull() && file.isDir() && !file.isLink()) {
            const auto color=designFolderColor(file.url());
            const auto emblem=designFolderEmblem(file.url());
            const auto name=value(item,QByteArrayLiteral("iconName")).toString();
            const bool ordinary=name.isEmpty() || name=="folder" || name=="inode-directory";
            const bool preview=fluentGrid && folderPreview && !thumbnail.isNull();
            if (color.isValid() || !emblem.isEmpty() ||
                ((opening>0. || preview) && ordinary && dolphinLocationIcon(file.url()).isNull())) {
                original(item,painter,designFolderPixmap(color,pixmap.size(),pixmap.devicePixelRatio(),emblem,
                    preview?thumbnail:QPixmap(),opening));
                return;
            }
            if (!folderPreview && !thumbnail.isNull()) {
                const auto icon=designItemIcon(file,name);
                const auto replacement=icon.pixmap(size.toSize(),pixmap.devicePixelRatio());
                if (!replacement.isNull()) {
                    original(item,painter,replacement);
                    return;
                }
            }
        }
    }
    if (thumbnail.isNull() || size.width()<52 || size.height()<30 ||
        !designFlag("durations") || fileItemLayout(item)!=0) {
        original(item, painter, pixmap);
        return;
    }
    static auto *durations = new VideoDurations(qApp);
    const auto duration = durations->get(thumbnail.cacheKey(), value(item, QByteArrayLiteral("url")).toUrl(), item);
    if (duration.isEmpty()) {
        original(item, painter, pixmap);
        return;
    }
    static QCache<qint64, QPixmap> rendered;
    const int limit=designCacheBytes()/4;
    if (rendered.maxCost()!=limit) rendered.setMaxCost(limit);
    const auto key = pixmap.cacheKey();
    auto *composed = rendered.object(key);
    if (!composed) {
        composed = new QPixmap(pixmap);
        QPainter badge(composed);
        badge.setRenderHint(QPainter::Antialiasing);
        QFont font = qApp->font();
        font.setPixelSize(10);
        font.setWeight(QFont::DemiBold);
        badge.setFont(font);
        const int width = badge.fontMetrics().horizontalAdvance(duration) + 10;
        const QRectF box(size.width() - width - 5, size.height() - 20, width, 15);
        badge.setPen(Qt::NoPen);
        badge.setBrush(QColor(8, 14, 22, 225));
        badge.drawRoundedRect(box, 4, 4);
        badge.setPen(Qt::white);
        badge.drawText(box, Qt::AlignCenter, duration);
        badge.end();
        if (!rendered.insert(key, composed, pixmap.width() * pixmap.height() * 4)) {
            original(item, painter, pixmap);
            return;
        }
    }
    original(item, painter, *composed);
}

extern "C" __attribute__((visibility("default")))
QPixmap dolphin_normalize_icon(const void *item, const QString &name, const QSize &size, QIcon::Mode mode)
    asm("_ZNK23KStandardItemListWidget13pixmapForIconERK7QStringRK5QSizeN5QIcon4ModeE");
QPixmap dolphin_normalize_icon(const void *item, const QString &name, const QSize &size, QIcon::Mode mode)
{
    static const auto original = symbol<decltype(&dolphin_normalize_icon)>(IconPixmap, RTLD_NEXT);
    // Replace the base image only. Dolphin still adds its own overlays,
    // handles cut/disabled state and prefers KIO thumbnails when available.
    if (layoutEnabled && designIconStyle()!="classic" && !size.isEmpty() && size.width()<=256) {
        const auto *widget=static_cast<const QGraphicsWidget *>(item);
        if (widget->inherits("KFileItemListWidget")) {
            const auto file=dolphinItemFile(widget);
            if (!file.isNull() && !file.isLink()) {
                QIcon icon;
                if (file.isDir()) {
                    icon=dolphinLocationIcon(file.url());
                    if (icon.isNull()) icon=designArtwork(designPlaceKey(name));
                } else icon=designFileIcon(file.name(),name);
                if (!icon.isNull()) {
                    const auto rendered=icon.pixmap(size,mode);
                    if (!rendered.isNull()) return rendered;
                }
            }
        }
    }
    QPixmap pixmap = original(item, name, size, mode);
    if (!layoutEnabled || pixmap.isNull() || size.width() < 22 || size.width() > 192)
        return pixmap;
    const bool fileDocument = name == QLatin1String("application-pdf") ||
        name == QLatin1String("application-zip") || name == QLatin1String("application-x-archive") ||
        name == QLatin1String("package-x-generic") || name == QLatin1String("text-x-generic") ||
        name == QLatin1String("text-markdown") || name.startsWith(QLatin1String("x-office-"));
    if (!fileDocument)
        return pixmap;
    static QCache<qint64, QPixmap> icons;
    const int limit=designCacheBytes()/4;
    if (icons.maxCost()!=limit) icons.setMaxCost(limit);
    const auto key = pixmap.cacheKey();
    if (const auto *cached = icons.object(key))
        return *cached;
    const auto area = pixmap.deviceIndependentSize();
    const QSizeF larger = area * 1.09;
    QPixmap normalized(pixmap.size());
    normalized.setDevicePixelRatio(pixmap.devicePixelRatio());
    normalized.fill(Qt::transparent);
    QPainter painter(&normalized);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(QRectF(QPointF((area.width() - larger.width()) / 2,
                                      (area.height() - larger.height()) / 2), larger),
                       pixmap, QRectF(QPointF(), pixmap.size()));
    painter.end();
    icons.insert(key, new QPixmap(normalized), normalized.width() * normalized.height() * 4);
    return normalized;
}
