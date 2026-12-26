// The dock title owns the filename. A long label must never influence the
// minimum width of the dock or push the PDF actions out of the window.
class DolphinPdfTitle final : public QLabel
{
public:
    explicit DolphinPdfTitle(QWidget *parent) : QLabel(parent)
    {
        setObjectName(QStringLiteral("DolphinPdfFilename"));
        setTextFormat(Qt::PlainText);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setAlignment(Qt::AlignLeading | Qt::AlignVCenter);
        hide();
    }

    void setFile(const QUrl &url, const QWidget *view)
    {
        const auto name = url.fileName();
        setAccessibleName(name);
        setToolTip(QStringLiteral("<qt>%1</qt>").arg(name.toHtmlEscaped()));
        neighbours.clear();
        // Only inspect four files already in the active model, once per
        // selection. No directory listing, I/O or retained model pointers.
        static const auto model = symbol<const QObject *(*)(const QWidget *)>("_ZNK11DolphinView11activeModelEv");
        static const auto index = symbol<int (*)(const QObject *, const QUrl &)>("_ZNK14KFileItemModel5indexERK4QUrl");
        static const auto count = symbol<int (*)(const QObject *)>("_ZNK14KFileItemModel5countEv");
        static const auto file = symbol<KFileItem (*)(const QObject *, int)>("_ZNK14KFileItemModel8fileItemEi");
        const auto *files = view && model && view->inherits("DolphinView") ? model(view) : nullptr;
        if (files && files->inherits("KFileItemModel") && index && count && file) {
            const int row = index(files, url);
            const int total = count(files);
            if (row >= 0 && row < total) {
                for (const int offset : {-2, -1, 1, 2}) {
                    if (row + offset >= 0 && row + offset < total)
                        neighbours.append(file(files, row + offset).text());
                }
            }
        }
        updateText();
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        updateText();
    }

    void changeEvent(QEvent *event) override
    {
        QLabel::changeEvent(event);
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
            updateText();
    }

private:
    QStringList neighbours;

    QString captionForWidth(int width) const
    {
        const auto name = accessibleName();
        const auto fm = fontMetrics();
        const auto normal = fm.elidedText(name, Qt::ElideMiddle, width);
        const int dot = name.lastIndexOf(QLatin1Char('.'));
        if (normal == name || dot <= 0)
            return normal;
        // Cover the differing part of every colliding name, e.g. both the
        // language and revision of a document. Keep complete words if possible.
        const auto suffix = name.mid(dot);
        int first = dot, last = 0;
        for (const auto &other : neighbours) {
            if (other == name || !other.endsWith(suffix) || fm.elidedText(other, Qt::ElideMiddle, width) != normal)
                continue;
            int begin = 0;
            int end = other.size() - suffix.size();
            int stop = dot;
            while (begin < stop && begin < end && name[begin] == other[begin])
                ++begin;
            while (stop > begin && end > begin && name[stop - 1] == other[end - 1]) {
                --stop;
                --end;
            }
            first = qMin(first, begin);
            last = qMax(last, stop);
        }
        if (first >= last)
            return normal;
        while (first && name[first - 1].isLetterOrNumber())
            --first;
        while (last < dot && name[last].isLetterOrNumber())
            ++last;
        QTextBoundaryFinder boundary(QTextBoundaryFinder::Grapheme, name);
        boundary.setPosition(first);
        if (!boundary.isAtBoundary())
            first = boundary.toPreviousBoundary();
        boundary.setPosition(last);
        if (!boundary.isAtBoundary())
            last = boundary.toNextBoundary();
        const auto marker = QString(QChar(0x2026));
        const int room = width - fm.horizontalAdvance(marker + suffix);
        if (room <= fm.horizontalAdvance(marker))
            return normal;
        const auto key = fm.elidedText(name.mid(first, last - first).trimmed(), Qt::ElideMiddle, room);
        const auto tail = marker + QLatin1Char(' ') + key + suffix;
        auto head = name.left(first).trimmed();
        while (!head.isEmpty()) {
            if (head.endsWith(QChar(0x2014)) || head.endsWith(QLatin1Char('-')))
                head.chop(1);
            head = head.trimmed();
            if (fm.horizontalAdvance(head + QLatin1Char(' ') + tail) <= width)
                return head + QLatin1Char(' ') + tail;
            const int space = head.lastIndexOf(QLatin1Char(' '));
            if (space <= 0)
                break;
            head.truncate(space);
        }
        return marker + key + suffix;
    }

    void updateText()
    {
        const auto caption = captionForWidth(qMax(0, contentsRect().width() - 2));
        if (caption != text())
            setText(caption);
    }
};

class DolphinPdfPreview : public QWidget
{
public:
    explicit DolphinPdfPreview(QWidget *parent)
        : QWidget(parent), document(new QPdfDocument(this)), viewer(new QPdfView(this)),
          layout(new QGridLayout(this)), message(new QLabel(this)),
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
        viewer->setDocumentMargins(QMargins(3, 3, 3, 3));
        viewer->setFrameShape(QFrame::NoFrame);
        viewer->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        viewer->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        viewer->setFocusPolicy(Qt::StrongFocus);
        viewer->setAccessibleName(label("PDF page"));
        viewer->viewport()->installEventFilter(this);
        message->setWordWrap(true);
        message->setAlignment(Qt::AlignCenter);
        message->hide();
        controls->setObjectName(QStringLiteral("DolphinPdfControls"));
        auto *row = new QBoxLayout(QBoxLayout::LeftToRight, controls);
        row->setContentsMargins(2, 2, 2, 2);
        row->setSpacing(6);
        pageLabel->setAlignment(Qt::AlignCenter);
        pageLabel->setMinimumWidth(35);
        zoomLabel->setObjectName(QStringLiteral("DolphinPdfFit"));
        zoomLabel->setMinimumSize(56, 26);
        zoomLabel->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
        zoomLabel->setToolTip(label("Fit to window"));
        zoomLabel->setAccessibleName(zoomLabel->toolTip());
        for (const auto &group : {QList<QWidget *>{previous, pageLabel, next}, QList<QWidget *>{minus, zoomLabel, plus}}) {
            auto *box = new QWidget(controls);
            box->setObjectName(QStringLiteral("DolphinPdfControlGroup"));
            box->setAttribute(Qt::WA_StyledBackground);
            auto *buttons = new QHBoxLayout(box);
            buttons->setContentsMargins(4, 3, 4, 3);
            buttons->setSpacing(3);
            buttons->addStretch();
            for (auto *part : group)
                buttons->addWidget(part);
            buttons->addStretch();
            row->addWidget(box);
        }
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
        for (auto *widget : QList<QWidget *>{viewer, message, controls})
            layout->removeWidget(widget);
        layout->setRowStretch(0, 1);
        layout->setRowStretch(1, 0);
        layout->setColumnStretch(0, 1);
        layout->setColumnStretch(1, 0);
        layout->setContentsMargins(3, 2, 3, 3);
        layout->setSpacing(compact ? 8 : 3);
        layout->addWidget(viewer, 0, 0);
        layout->addWidget(message, 0, 0);
        auto *buttons = static_cast<QBoxLayout *>(controls->layout());
        buttons->setDirection(compact ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        if (compact) {
            layout->addWidget(controls, 0, 1, Qt::AlignCenter);
        } else {
            layout->addWidget(controls, 1, 0, Qt::AlignHCenter);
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
        const auto frame = viewer->size() - QSize(6, 6);
        if (points.isEmpty() || frame.isEmpty())
            return;
        const auto *screen = viewer->screen();
        const qreal resolution = screen ? screen->logicalDotsPerInch() / 72.0 : 1.0;
        const qreal fit = qMin(frame.width() / points.width(), frame.height() / points.height()) / resolution;
        const qreal factor = fit * zoomPercent / 100.0;
        // QPdfView centres pages horizontally only. Balance the remaining
        // vertical space when the full page fits in a tall side panel.
        const int inset = 3 + qMax(0, static_cast<int>((frame.height() - points.height() * resolution * factor) / 2));
        const QMargins margins(3, inset, 3, 3);
        if (viewer->documentMargins() != margins)
            viewer->setDocumentMargins(margins);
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
