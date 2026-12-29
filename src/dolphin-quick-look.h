// The list is a snapshot of the active view, not a second directory listing.
// Decode images asynchronously and only read the bounded prefix of plain text.
class DolphinQuickLook final : public QDialog
{
public:
    DolphinQuickLook(QWidget *window, const QUrl &url, QList<QUrl> order, std::function<void(const QUrl &)> select)
        : QDialog(window), files(std::move(order)), selectFile(std::move(select))
    {
        setObjectName(QStringLiteral("DolphinQuickLook"));
        setAttribute(Qt::WA_DeleteOnClose);
        position = files.indexOf(url);
        if (position < 0) {
            files = {url};
            position = 0;
        }
        column = new QVBoxLayout(this);
        column->setContentsMargins(15, 11, 15, 11);
        column->setSpacing(10);
        auto *top = new QHBoxLayout;
        title = new DolphinElidedLabel(Qt::ElideMiddle, this);
        auto font = title->font();
        font.setWeight(QFont::DemiBold);
        title->setFont(font);
        top->addWidget(title, 1);
        info = new QLabel(this);
        info->setTextFormat(Qt::PlainText);
        top->addWidget(info);
        auto *close = button(top, "Close", "window-close-symbolic", label("Close preview"));
        connect(close, &QToolButton::clicked, this, &QDialog::reject);
        column->addLayout(top);
        auto *footer = new QHBoxLayout;
        auto *previous = button(footer, "Previous", "go-previous-symbolic", label("Previous file"));
        count = new QLabel(this);
        count->setAlignment(Qt::AlignCenter);
        footer->addWidget(count);
        auto *next = button(footer, "Next", "go-next-symbolic", label("Next file"));
        for (auto *b : {previous, next})
            b->setVisible(files.size() > 1);
        count->setVisible(files.size() > 1);
        connect(previous, &QToolButton::clicked, this, [this] { step(-1); });
        connect(next, &QToolButton::clicked, this, [this] { step(1); });
        footer->addStretch();
        minus = button(footer, "Minus", "zoom-out-symbolic", label("Zoom out"));
        fit = button(footer, "Fit", "", label("Fit to window"));
        fit->setMinimumWidth(60);
        plus = button(footer, "Plus", "zoom-in-symbolic", label("Zoom in"));
        connect(minus, &QToolButton::clicked, this, [this] { zoom(scale - 25); });
        connect(plus, &QToolButton::clicked, this, [this] { zoom(scale + 25); });
        connect(fit, &QToolButton::clicked, this, [this] { zoom(100); });
        footer->addStretch();
        hint = new QLabel(label("Space or Esc to close"), this);
        footer->addWidget(hint);
        auto *open = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open")), label("Open"), this);
        open->setAutoDefault(false);
        footer->addWidget(open);
        connect(open, &QPushButton::clicked, this, [this] {
            if (!closing && QDesktopServices::openUrl(files.at(position)))
                accept();
        });
        column->addLayout(footer);
        load(0);
        const auto room = window->screen()->availableGeometry().size() * .85;
        resize(QSize(820, 640).boundedTo(room));
        qApp->installEventFilter(this);
    }

    void reject() override
    {
        if (closing)
            return;
        closing = true;
        DolphinReveal::play(body, DolphinReveal::QuickLook, 145, true, [this] { QDialog::reject(); });
    }

protected:
    void showEvent(QShowEvent *event) override
    {
        QDialog::showEvent(event);
        DolphinReveal::play(body, DolphinReveal::QuickLook, 160);
    }

    void resizeEvent(QResizeEvent *event) override
    {
        QDialog::resizeEvent(event);
        hint->setVisible(width() > 640);
        info->setVisible(width() > 500);
        if (picture)
            QTimer::singleShot(0, this, [this] { sizePicture(); });
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (!isVisible() || closing)
            return false;
        if (event->type() == QEvent::MouseButtonDblClick && picture && watched == picture) {
            zoom(scale == 100 ? 200 : 100);
            return true;
        }
        if (event->type() != QEvent::KeyPress && event->type() != QEvent::ShortcutOverride)
            return false;
        auto *focus = qobject_cast<QWidget *>(watched);
        auto *key = static_cast<QKeyEvent *>(event);
        if (!focus || focus->window() != this)
            return false;
        const int k = key->key();
        const bool arrow = k == Qt::Key_Left || k == Qt::Key_Right;
        if (!arrow && k != Qt::Key_Space && k != Qt::Key_Escape)
            return false;
        // Qt marks keypad arrows even when Num Lock is off.
        if (key->modifiers() != Qt::NoModifier && !(arrow && key->modifiers() == Qt::KeypadModifier))
            return false;
        key->accept();
        if (event->type() == QEvent::KeyPress && !key->isAutoRepeat()) {
            if (arrow)
                step(k == Qt::Key_Right ? 1 : -1);
            else
                reject();
        }
        return true;
    }

private:
    QList<QUrl> files;
    std::function<void(const QUrl &)> selectFile;
    int position = 0, scale = 100;
    bool closing = false;
    QVBoxLayout *column;
    QLabel *title, *info, *count, *hint;
    QToolButton *minus, *fit, *plus;
    QWidget *body = nullptr;
    QScrollArea *scroll = nullptr;
    DolphinImageInspector *picture = nullptr;
    QPlainTextEdit *text = nullptr;
    QSize original;

    QToolButton *button(QHBoxLayout *layout, const char *name, const char *icon, const QString &caption)
    {
        auto *b = new QToolButton(this);
        b->setObjectName(QStringLiteral("DolphinQuick") + QString::fromLatin1(name));
        b->setToolTip(caption);
        b->setAccessibleName(caption);
        b->setAutoRaise(true);
        b->setMinimumSize(29, 29);
        if (*icon)
            b->setIcon(QIcon::fromTheme(QString::fromLatin1(icon)));
        layout->addWidget(b);
        return b;
    }

    void step(int direction)
    {
        if (closing)
            return;
        for (int i = 1; i < files.size(); ++i) {
            const int next = (position + direction * i + files.size()) % files.size();
            const auto &url = files.at(next);
            const QFileInfo f(url.toLocalFile());
            if (!url.isLocalFile() || !f.isFile() || !f.isReadable())
                continue;
            position = next;
            load(direction);
            selectFile(url);
            break;
        }
    }

    void sizePicture()
    {
        if (!picture)
            return;
        const auto box = scroll->maximumViewportSize().expandedTo(QSize(50, 50));
        const auto size = original.isValid() ? original.scaled(box, Qt::KeepAspectRatio) : box;
        picture->resize((size * (scale / 100.)).expandedTo(QSize(16, 16)));
    }

    void zoom(int value)
    {
        scale = qBound(50, value, 300);
        minus->setEnabled(scale > 50);
        plus->setEnabled(scale < 300);
        fit->setText(QString::number(scale) + QStringLiteral(" %"));
        if (text) {
            auto font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
            font.setPointSizeF(qMax(6., font.pointSizeF() * scale / 100.));
            text->setFont(font);
        }
        if (picture) {
            sizePicture();
            for (auto *bar : {scroll->horizontalScrollBar(), scroll->verticalScrollBar()})
                bar->setValue(bar->maximum() / 2);
        }
    }

    void load(int direction)
    {
        if (body) {
            column->removeWidget(body);
            body->hide();
            body->deleteLater();
        }
        body = nullptr;
        text = nullptr;
        picture = nullptr;
        scroll = nullptr;
        original = {};
        const auto path = files.at(position).toLocalFile();
        const QFileInfo file(path);
        setWindowTitle(file.fileName());
        title->setText(file.fileName());
        title->setToolTip(file.fileName());
        count->setText(QStringLiteral("%1 / %2").arg(position + 1).arg(files.size()));
        const auto bytes = QLocale().formattedDataSize(file.size(), 2, QLocale::DataSizeSIFormat);
        info->setText(bytes);
        const auto mime = QMimeDatabase().mimeTypeForFile(file, QMimeDatabase::MatchExtension);
        if (mime.inherits(QStringLiteral("application/pdf"))) {
            auto *pdf = new DolphinPdfPreview(this);
            pdf->setPath(path);
            body = pdf;
        } else if (mime.name().startsWith("image/") && QImageReader::supportedMimeTypes().contains(mime.name().toUtf8())) {
            scroll = new QScrollArea(this);
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setAlignment(Qt::AlignCenter);
            picture = new DolphinImageInspector(scroll, [this, bytes, host = scroll](QSize size) {
                if (host != scroll || !size.isValid())
                    return;
                info->setText(label("%1 × %2 px").arg(size.width()).arg(size.height()) + QStringLiteral("   ·   ") + bytes);
                if (size != original) {
                    original = size;
                    sizePicture();
                }
            });
            picture->setScaledContents(true);
            picture->setMargin(0);
            picture->setMinimumSize(1, 1);
            scroll->setWidget(picture);
            picture->setPath(path);
            body = scroll;
        } else if (mime.inherits(QStringLiteral("text/plain")) || mime.name() == "application/json") {
            QFile source(path);
            if (source.open(QIODevice::ReadOnly)) {
                constexpr qint64 limit = 256 * 1024;
                text = new QPlainTextEdit(this);
                text->setReadOnly(true);
                text->setPlainText(QString::fromUtf8(source.read(limit)));
                if (source.size() > limit)
                    info->setText(label("First 256 KiB") + QStringLiteral("   ·   ") + bytes);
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
        for (auto *button : {minus, fit, plus})
            button->setVisible(text || picture);
        column->insertWidget(1, body, 1);
        body->show();
        column->activate();
        zoom(100);
        if (direction)
            DolphinReveal::play(body, direction > 0 ? DolphinReveal::NextFile : DolphinReveal::PreviousFile, 165);
    }
};


// A shortcut on the whole window would steal Space while typing a file name,
// editing the location or operating a toolbar button.
class DolphinQuickLookKeys final : public QObject
{
public:
    DolphinQuickLookKeys(QWidget *window, std::function<QUrl(QWidget *)> selected,
                         std::function<void(const QUrl &)> show)
        : QObject(window), owner(window), selection(std::move(selected)), present(std::move(show))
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
        if (event->type() == QEvent::KeyPress && !key->isAutoRepeat())
            present(url);
        return true;
    }

private:
    QWidget *const owner;
    std::function<QUrl(QWidget *)> selection;
    std::function<void(const QUrl &)> present;
};
