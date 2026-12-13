class DolphinImageInspector : public QLabel
{
public:
    DolphinImageInspector(QWidget *parent, std::function<void(const QSize &)> metadata)
        : QLabel(parent), decode(this), showMetadata(std::move(metadata))
    {
        setObjectName(QStringLiteral("DolphinImageInspector"));
        setAlignment(Qt::AlignCenter);
        setMargin(5);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
        setMinimumSize(0, 46);
        decode.setSingleShot(true);
        decode.setInterval(115);
        connect(&decode, &QTimer::timeout, this, [this] { requestFrame(); });
    }

    bool setPath(const QString &next)
    {
        if (path == next)
            return false;
        path = next;
        ++generation;
        clear();
        schedule();
        return true;
    }

    QSize sizeHint() const override { return {180, 100}; }
    QSize minimumSizeHint() const override { return {0, 46}; }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        schedule();
    }

private:
    QString path;
    QTimer decode;
    std::function<void(const QSize &)> showMetadata;
    bool reading = false;
    bool pending = false;
    unsigned generation = 0;

    void schedule()
    {
        if (path.isEmpty()) {
            pending = false;
            decode.stop();
        } else {
            pending = true;
            if (!reading)
                decode.start();
        }
    }

    void requestFrame()
    {
        if (!pending || reading || path.isEmpty())
            return;
        pending = false;
        const QSize available = contentsRect().size() - QSize(10, 10);
        if (available.width() < 16 || available.height() < 16)
            return;
        const qreal dpr = devicePixelRatioF();
        const QSize maximum = (available * dpr).boundedTo(QSize(1400, 1400));
        const auto source = path;
        const auto revision = generation;
        reading = true;
        const QPointer<DolphinImageInspector> target(this);
        QThreadPool::globalInstance()->start([target, maximum, source, revision, dpr] {
            QImageReader reader(source);
            reader.setAutoTransform(true);
            const QSize original = reader.size();
            const bool swapped = reader.transformation() & QImageIOHandler::TransformationRotate90;
            const auto bound = swapped ? maximum.transposed() : maximum;
            if (original.isValid() && (original.width() > bound.width() || original.height() > bound.height()))
                reader.setScaledSize(original.scaled(bound, Qt::KeepAspectRatio));
            QImage frame = reader.read();
            frame.setDevicePixelRatio(dpr);
            QMetaObject::invokeMethod(qApp, [target, source, revision, dimensions = swapped ? original.transposed() : original, frame = std::move(frame)] {
                if (!target)
                    return;
                target->reading = false;
                if (revision == target->generation && target->path == source) {
                    if (frame.isNull())
                        target->setText(label("Aperçu indisponible"));
                    else {
                        target->setPixmap(QPixmap::fromImage(frame));
                        target->showMetadata(dimensions);
                    }
                }
                if (target->pending)
                    target->decode.start();
            }, Qt::QueuedConnection);
        });
    }
};
