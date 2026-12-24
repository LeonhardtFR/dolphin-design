class DolphinPdfPreview : public QWidget
{
public:
    explicit DolphinPdfPreview(QWidget *parent)
        : QWidget(parent), document(new QPdfDocument(this)), viewer(new QPdfView(this)),
          layout(new QGridLayout(this)), filename(new DolphinSelectionName(this)), message(new QLabel(this)),
          controls(new QWidget(this)), pageLabel(new QLabel(controls)), zoomLabel(new QToolButton(controls)),
          previous(button(controls, "go-previous-symbolic", "Previous page")),
          next(button(controls, "go-next-symbolic", "Next page")),
          minus(button(controls, "zoom-out-symbolic", "Zoom out")),
          plus(button(controls, "zoom-in-symbolic", "Zoom in"))
    {
        setObjectName(QStringLiteral("DolphinPdfPreview"));
        viewer->setObjectName(QStringLiteral("DolphinPdfView"));
        viewer->setPageMode(QPdfView::PageMode::SinglePage);
        viewer->setPageSpacing(0);
        viewer->setDocumentMargins(QMargins(5, 5, 5, 5));
        viewer->setFrameShape(QFrame::NoFrame);
        viewer->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        viewer->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        viewer->setFocusPolicy(Qt::StrongFocus);
        viewer->setAccessibleName(label("PDF page"));
        viewer->viewport()->installEventFilter(this);
        filename->setObjectName(QStringLiteral("DolphinPdfFilename"));
        message->setWordWrap(true);
        message->setAlignment(Qt::AlignCenter);
        message->hide();
        controls->setObjectName(QStringLiteral("DolphinPdfControls"));
        auto *row = new QHBoxLayout(controls);
        row->setContentsMargins(2, 2, 2, 2);
        row->setSpacing(3);
        pageLabel->setAlignment(Qt::AlignCenter);
        pageLabel->setMinimumWidth(35);
        zoomLabel->setObjectName(QStringLiteral("DolphinPdfFit"));
        zoomLabel->setMinimumSize(56, 26);
        zoomLabel->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
        zoomLabel->setToolTip(label("Fit to window"));
        zoomLabel->setAccessibleName(zoomLabel->toolTip());
        for (auto *part : QList<QWidget *>{previous, pageLabel, next})
            row->addWidget(part);
        row->addSpacing(12);
        for (auto *part : QList<QWidget *>{minus, zoomLabel, plus})
            row->addWidget(part);
        row->addStretch(1);
        connect(previous, &QToolButton::clicked, this, [this] { advance(-1); });
        connect(next, &QToolButton::clicked, this, [this] { advance(1); });
        connect(minus, &QToolButton::clicked, this, [this] { setZoom(zoomPercent - 25); });
        connect(plus, &QToolButton::clicked, this, [this] { setZoom(zoomPercent + 25); });
        connect(zoomLabel, &QToolButton::clicked, this, [this] { setZoom(100); });
        connect(viewer->pageNavigator(), &QPdfPageNavigator::currentPageChanged, this, [this] {
            updateControls();
            scheduleZoom();
        });
        connect(document, &QPdfDocument::statusChanged, this, [this] { updateControls(); });
        zoomTimer.setSingleShot(true);
        connect(&zoomTimer, &QTimer::timeout, this, [this] {
            if (document->status() != QPdfDocument::Status::Ready || !viewer->isVisible())
                return;
            if (!viewer->document()) {
                viewer->setDocument(document);
                viewer->pageNavigator()->jump(0, QPointF());
                updateControls();
            }
            applyZoom();
        });
        setCompact(false);
        updateControls();
        hide();
    }

    void setCompact(bool compact)
    {
        if (compactMode && *compactMode == compact)
            return;
        compactMode = compact;
        for (auto *widget : QList<QWidget *>{filename, viewer, message, controls})
            layout->removeWidget(widget);
        layout->setRowStretch(0, 0);
        layout->setRowStretch(1, 0);
        layout->setRowStretch(2, 0);
        layout->setColumnStretch(0, 0);
        layout->setColumnStretch(1, 0);
        layout->setContentsMargins(8, 5, 8, 5);
        layout->setSpacing(compact ? 7 : 4);
        viewer->setMaximumWidth(compact ? 192 : QWIDGETSIZE_MAX);
        if (compact) {
            layout->addWidget(viewer, 0, 0, 2, 1);
            layout->addWidget(message, 0, 0, 2, 1);
            layout->addWidget(filename, 0, 1, Qt::AlignBottom);
            layout->addWidget(controls, 1, 1, Qt::AlignTop);
            layout->setColumnStretch(0, 2);
            layout->setColumnStretch(1, 3);
            layout->setRowStretch(0, 1);
            layout->setRowStretch(1, 1);
        } else {
            layout->addWidget(filename, 0, 0);
            layout->addWidget(viewer, 1, 0);
            layout->addWidget(message, 1, 0);
            layout->addWidget(controls, 2, 0);
            layout->setColumnStretch(0, 1);
            layout->setRowStretch(1, 1);
        }
        scheduleZoom();
    }

    void setPath(const QString &filePath)
    {
        if (path == filePath)
            return;
        path = filePath;
        zoomTimer.stop();
        viewer->setDocument(nullptr);
        document->close();
        setZoom(100);
        const auto name = QFileInfo(path).fileName();
        filename->setText(name);
        filename->setToolTip(name.toHtmlEscaped());
        if (path.isEmpty())
            return;
        const auto result = document->load(path);
        const bool ready = result == QPdfDocument::Error::None;
        message->setText(label(result == QPdfDocument::Error::IncorrectPassword ?
            "Protected PDF. Open in a PDF reader." : "Could not display this PDF."));
        message->setVisible(!ready);
        viewer->setVisible(ready);
        controls->setVisible(ready);
        if (ready)
            scheduleZoom();
        updateControls();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == viewer->viewport() && (event->type() == QEvent::Resize || event->type() == QEvent::Show))
            scheduleZoom();
        return QWidget::eventFilter(watched, event);
    }

private:
    QPdfDocument *const document;
    QPdfView *const viewer;
    QGridLayout *const layout;
    QLabel *const filename;
    QLabel *const message;
    QWidget *const controls;
    QLabel *const pageLabel;
    QToolButton *const zoomLabel;
    QToolButton *const previous;
    QToolButton *const next;
    QToolButton *const minus;
    QToolButton *const plus;
    QString path;
    std::optional<bool> compactMode;
    int zoomPercent = 100;
    QTimer zoomTimer;

    static QToolButton *button(QWidget *parent, const char *icon, const char *title)
    {
        auto *result = new QToolButton(parent);
        result->setAutoRaise(true);
        result->setFocusPolicy(Qt::StrongFocus);
        result->setFixedSize(25, 26);
        result->setIconSize(QSize(15, 15));
        result->setIcon(QIcon::fromTheme(QString::fromLatin1(icon)));
        result->setAccessibleName(label(title));
        result->setToolTip(label(title));
        return result;
    }

    void advance(int step)
    {
        const int page = viewer->pageNavigator()->currentPage() + step;
        if (page >= 0 && page < document->pageCount()) {
            viewer->pageNavigator()->jump(page, QPointF());
            viewer->horizontalScrollBar()->setValue(0);
            viewer->verticalScrollBar()->setValue(0);
        }
    }

    void setZoom(int value)
    {
        zoomPercent = qBound(50, value, 250);
        const auto policy = zoomPercent > 100 ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff;
        viewer->setHorizontalScrollBarPolicy(policy);
        viewer->setVerticalScrollBarPolicy(policy);
        if (zoomPercent <= 100) {
            viewer->horizontalScrollBar()->setValue(0);
            viewer->verticalScrollBar()->setValue(0);
        }
        applyZoom();
        updateControls();
    }

    void scheduleZoom()
    {
        // A newly docked preview starts at the height of its toolbar. Wait for
        // the dock to settle before Qt caches a thumbnail at that tiny size.
        if (!viewer->document())
            zoomTimer.start(48);
        else if (!zoomTimer.isActive())
            zoomTimer.start(24);
    }

    void applyZoom()
    {
        if (!viewer->document())
            return;
        const auto points = document->pagePointSize(viewer->pageNavigator()->currentPage());
        const auto frame = viewer->size() - QSize(10, 10);
        if (points.isEmpty() || frame.isEmpty())
            return;
        const auto *screen = QApplication::primaryScreen();
        const qreal resolution = screen ? screen->logicalDotsPerInch() / 72.0 : 1.0;
        const qreal fit = qMin(frame.width() / points.width(), frame.height() / points.height()) / resolution;
        const qreal factor = fit * zoomPercent / 100.0;
        if (!qFuzzyCompare(viewer->zoomFactor(), factor))
            viewer->setZoomFactor(factor);
    }

    void updateControls()
    {
        const int pages = document->pageCount();
        const int page = viewer->pageNavigator()->currentPage();
        pageLabel->setText(QStringLiteral("%1 / %2").arg(pages > 0 ? page + 1 : 0).arg(pages));
        pageLabel->setAccessibleName(label("Page %1 of %2").arg(page + 1).arg(pages));
        const auto scale = zoomPercent == 100 ? label("Fit") :
            QStringLiteral("×%1").arg(locale().toString(zoomPercent / 100., 'f', 2));
        zoomLabel->setText(scale);
        zoomLabel->setAccessibleName(scale + QStringLiteral(" — ") + label("Fit to window"));
        previous->setEnabled(page > 0);
        next->setEnabled(page + 1 < pages);
        minus->setEnabled(zoomPercent > 50);
        plus->setEnabled(zoomPercent < 250);
    }
};
