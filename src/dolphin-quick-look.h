// Open only local regular files. Never launch their associated applications
// automatically. Text is plain, bounded UTF-8, images decode off the GUI thread.
class DolphinQuickLook final : public QDialog
{
public:
    DolphinQuickLook(QWidget *window, const QUrl &url) : QDialog(window)
    {
        setObjectName(QStringLiteral("DolphinQuickLook"));
        setAttribute(Qt::WA_DeleteOnClose);
        const auto path = url.toLocalFile();
        const QFileInfo file(path);
        setWindowTitle(file.fileName());
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(14, 12, 14, 12);
        layout->setSpacing(10);
        auto *top = new QHBoxLayout;
        auto *name = new DolphinElidedLabel(Qt::ElideMiddle, this);
        name->setText(file.fileName());
        name->setToolTip(path);
        auto title = name->font();
        title.setWeight(QFont::DemiBold);
        name->setFont(title);
        top->addWidget(name, 1);
        auto *info = new QLabel(QLocale().formattedDataSize(file.size(), 2, QLocale::DataSizeSIFormat), this);
        top->addWidget(info);
        layout->addLayout(top);
        const auto mime = QMimeDatabase().mimeTypeForFile(file, QMimeDatabase::MatchExtension);
        if (mime.inherits(QStringLiteral("application/pdf"))) {
            auto *pdf = new DolphinPdfPreview(this);
            pdf->setPath(path);
            pdf->show();
            body = pdf;
        } else if (mime.name().startsWith("image/") && QImageReader::supportedMimeTypes().contains(mime.name().toUtf8())) {
            auto *image = new DolphinImageInspector(this, [info = QPointer<QLabel>(info), bytes = info->text()](QSize size) {
                if (info && size.isValid())
                    info->setText(label("%1 × %2 px").arg(size.width()).arg(size.height()) + QStringLiteral("   ·   ") + bytes);
            });
            image->setPath(path);
            body = image;
        } else if (mime.inherits(QStringLiteral("text/plain")) || mime.name() == "application/json") {
            QFile source(path);
            if (source.open(QIODevice::ReadOnly)) {
                constexpr qint64 limit = 256 * 1024;
                auto *text = new QPlainTextEdit(this);
                text->setReadOnly(true);
                text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
                text->setPlainText(QString::fromUtf8(source.read(limit)));
                if (source.size() > limit)
                    info->setText(label("First 256 KiB") + QStringLiteral("   ·   ") + info->text());
                body = text;
            }
        }
        if (!body) {
            auto *msg = new QLabel(this);
            msg->setTextFormat(Qt::PlainText);
            msg->setWordWrap(true);
            msg->setAlignment(Qt::AlignCenter);
            msg->setText(mime.comment() + QStringLiteral("\n\n") + label("Preview unavailable"));
            body = msg;
        }
        layout->addWidget(body, 1);
        auto *footer = new QHBoxLayout;
        footer->addWidget(new QLabel(label("Space or Esc to close"), this), 1);
        auto *open = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open")), label("Open"), this);
        footer->addWidget(open);
        connect(open, &QPushButton::clicked, this, [this, url] {
            if (QDesktopServices::openUrl(url))
                accept();
        });
        layout->addLayout(footer);
        auto *space = new QShortcut(QKeySequence(Qt::Key_Space), this);
        connect(space, &QShortcut::activated, this, &QDialog::reject);
        const auto size = window->screen()->availableGeometry().size() * .85;
        resize(QSize(820, 640).boundedTo(size));
    }

    void reject() override
    {
        if (closing || !dolphinMotionEnabled(body)) {
            QDialog::reject();
            return;
        }
        closing = true;
        DolphinReveal::play(body, DolphinReveal::QuickLook, 160, true, [this] { QDialog::reject(); });
    }

protected:
    void showEvent(QShowEvent *event) override
    {
        QDialog::showEvent(event);
        DolphinReveal::play(body, DolphinReveal::QuickLook, 160);
    }

private:
    QWidget *body = nullptr;
    bool closing = false;
};

// A shortcut on the whole window would steal Space while typing a file name,
// editing the location or operating a toolbar button.
class DolphinQuickLookKeys final : public QObject
{
public:
    DolphinQuickLookKeys(QWidget *window, std::function<QUrl(QWidget *)> selected)
        : QObject(window), owner(window), selection(std::move(selected))
    {
        qApp->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() != QEvent::KeyPress && event->type() != QEvent::ShortcutOverride)
            return false;
        const auto *key = static_cast<QKeyEvent *>(event);
        auto *focus = QApplication::focusWidget();
        if (watched != focus || !focus || focus->window() != owner || key->key() != Qt::Key_Space ||
                key->modifiers() != Qt::NoModifier || !designFlag("quickLook") ||
                QApplication::activeModalWidget() || QApplication::activePopupWidget())
            return false;
        if (qobject_cast<QLineEdit *>(focus) || qobject_cast<QTextEdit *>(focus) || qobject_cast<QPlainTextEdit *>(focus))
            return false;
        if (auto *graphics = qobject_cast<QGraphicsView *>(focus); graphics && graphics->scene()) {
            auto *editor = graphics->scene()->focusItem();
            if (editor && editor->flags().testFlag(QGraphicsItem::ItemIsFocusable) &&
                !dynamic_cast<QGraphicsWidget *>(editor))
                return false;
        }
        const auto url = selection(focus);
        if (!url.isLocalFile())
            return false;
        const QFileInfo file(url.toLocalFile());
        if (!file.isFile() || !file.isReadable())
            return false;
        event->accept();
        if (event->type() == QEvent::KeyPress && !key->isAutoRepeat() && !popup) {
            popup = new DolphinQuickLook(owner, url);
            popup->open();
        }
        return true;
    }

private:
    QWidget *const owner;
    std::function<QUrl(QWidget *)> selection;
    QPointer<DolphinQuickLook> popup;
};
