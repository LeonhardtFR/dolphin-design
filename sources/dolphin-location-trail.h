class DolphinLocationTrail : public QWidget
{
public:
    using Open = std::function<void(const QUrl &)>;
    using Drop = std::function<void(const QUrl &, QDropEvent *, QWidget *)>;

    DolphinLocationTrail(QWidget *navigator, Open open, std::function<void()> edit, Drop drop)
        : QWidget(navigator), row(new QHBoxLayout(this)), navigate(std::move(open)),
          editPath(std::move(edit)), dropOnPath(std::move(drop))
    {
        setObjectName(QStringLiteral("DolphinLocationTrail"));
        setAttribute(Qt::WA_StyledBackground);
        row->setContentsMargins(9, 1, 9, 1);
        row->setSpacing(4);
        row->setAlignment(Qt::AlignLeading);
        hide();
    }

    void sync(const QUrl &url, bool enabled, bool searching)
    {
        auto *navigator = parentWidget();
        enabled = enabled && url.isLocalFile() && !url.toLocalFile().isEmpty();
        if (!enabled) {
            if (!isHidden()) {
                setNativeFocus(true);
                hide();
            }
            return;
        }
        const auto previous = geometry().size();
        if (geometry() != navigator->rect())
            setGeometry(navigator->rect());
        if (path != url || previous != size() || compactSearch != searching) {
            path = url;
            compactSearch = searching;
            rebuild();
        }
        setNativeFocus(false);
        if (isHidden())
            show();
        raise();
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && !compactSearch) {
            editPath();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void contextMenuEvent(QContextMenuEvent *event) override
    {
        QContextMenuEvent native(event->reason(), parentWidget()->mapFromGlobal(event->globalPos()), event->globalPos());
        QApplication::sendEvent(parentWidget(), &native);
        event->accept();
    }

    bool eventFilter(QObject *object, QEvent *event) override
    {
        auto *button = qobject_cast<QToolButton *>(object);
        if (!button)
            return false;
        const auto url = button->property("dolphinCrumbUrl").toUrl();
        if (event->type() == QEvent::MouseButtonRelease &&
            static_cast<QMouseEvent *>(event)->button() == Qt::MiddleButton && !compactSearch) {
            QMetaObject::invokeMethod(parentWidget(), "tabRequested", Qt::DirectConnection, Q_ARG(QUrl, url));
            return true;
        }
        if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
            auto *drag = static_cast<QDropEvent *>(event);
            if (drag->mimeData()->hasUrls())
                drag->acceptProposedAction();
            return true;
        }
        if (event->type() == QEvent::Drop) {
            auto *drop = static_cast<QDropEvent *>(event);
            if (drop->mimeData()->hasUrls())
                dropOnPath(url, drop, button);
            return true;
        }
        return QWidget::eventFilter(object, event);
    }

private:
    class Separator final : public QWidget
    {
    public:
        explicit Separator(QWidget *parent) : QWidget(parent)
        {
            setObjectName(QStringLiteral("DolphinPathSeparator"));
            setFixedSize(11, 15);
            setAttribute(Qt::WA_TransparentForMouseEvents);
        }

    protected:
        void paintEvent(QPaintEvent *) override
        {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(palette().placeholderText().color(), 1.15, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const auto center = QRectF(rect()).center();
            const qreal direction = isRightToLeft() ? -1 : 1;
            painter.drawPolyline(QPolygonF{center + QPointF(-direction, -3), center + QPointF(direction, 0),
                                          center + QPointF(-direction, 3)});
        }
    };

    struct Crumb {
        QString title;
        QUrl url;
    };

    QHBoxLayout *row;
    Open navigate;
    std::function<void()> editPath;
    Drop dropOnPath;
    QUrl path;
    bool compactSearch = false;

    void setNativeFocus(bool restore)
    {
        for (auto *button : parentWidget()->findChildren<QAbstractButton *>(QString(), Qt::FindDirectChildrenOnly)) {
            const auto policy = button->property("dolphinOriginalCrumbFocus");
            if (restore && policy.isValid()) {
                button->setFocusPolicy(Qt::FocusPolicy(policy.toInt()));
                button->setProperty("dolphinOriginalCrumbFocus", {});
            } else if (!restore && !policy.isValid()) {
                button->setProperty("dolphinOriginalCrumbFocus", int(button->focusPolicy()));
                button->setFocusPolicy(Qt::NoFocus);
            }
        }
    }

    QList<Crumb> crumbs() const
    {
        if (path == dolphinComputerUrl())
            return {{label("Ce PC"), path}};
        const QString home = QDir::cleanPath(QDir::homePath());
        const QString local = QDir::cleanPath(path.toLocalFile());
        const bool insideHome = local == home || local.startsWith(home + QLatin1Char('/'));
        QString root = insideHome ? home : QStringLiteral("/");
        QList<Crumb> result{{insideHome ? label("Dossier personnel") : root, QUrl::fromLocalFile(root)}};
        for (const auto &part : local.mid(root.size()).split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
            root = QDir(root).filePath(part);
            result.append({part, QUrl::fromLocalFile(root)});
        }
        return result;
    }

    void addSeparator()
    {
        row->addWidget(new Separator(this), 0, Qt::AlignVCenter);
    }

    void addCrumb(const Crumb &crumb, bool current, int available)
    {
        auto *button = new QToolButton(this);
        button->setObjectName(QString::fromLatin1(current ? "DolphinPathCurrent" : "DolphinPathParent"));
        button->setProperty("dolphinCrumbUrl", crumb.url);
        auto font = button->font();
        if (current)
            font.setWeight(QFont::DemiBold);
        button->setFont(font);
        const QFontMetrics metrics(font);
        auto title = metrics.elidedText(crumb.title, Qt::ElideMiddle, qMax(2, available - 12));
        button->setText(title.replace(QLatin1Char('&'), QStringLiteral("&&")));
        button->setToolTip(crumb.url == dolphinComputerUrl() ? crumb.title : crumb.url.toDisplayString(QUrl::PreferLocalFile));
        button->setAccessibleName(crumb.title);
        button->setAutoRaise(true);
        button->setFixedSize(qMin(available, metrics.horizontalAdvance(crumb.title) + 12), 26);
        button->setFocusPolicy(Qt::StrongFocus);
        button->setAcceptDrops(!compactSearch);
        button->installEventFilter(this);
        if (current) {
            button->setEnabled(!compactSearch);
            connect(button, &QToolButton::clicked, this, [this] { editPath(); });
        } else {
            connect(button, &QToolButton::clicked, this, [this, crumb] {
                if (QApplication::keyboardModifiers().testFlag(Qt::ControlModifier))
                    QMetaObject::invokeMethod(parentWidget(), "tabRequested", Qt::DirectConnection, Q_ARG(QUrl, crumb.url));
                else
                    navigate(crumb.url);
            });
        }
        row->addWidget(button);
    }

    void addOverflow(const QList<Crumb> &parts, int hidden)
    {
        auto *button = new QToolButton(this);
        button->setObjectName(QStringLiteral("DolphinPathParents"));
        button->setAccessibleName(label("Dossiers parents"));
        button->setToolTip(button->accessibleName());
        button->setIcon(QIcon::fromTheme(QStringLiteral("view-more-horizontal-symbolic")));
        button->setIconSize(QSize(16, 16));
        button->setFixedSize(29, 26);
        button->setFocusPolicy(Qt::StrongFocus);
        auto *menu = new QMenu(button);
        menu->setObjectName(QStringLiteral("DolphinPathParentsMenu"));
        menu->setMinimumWidth(197);
        menu->addSection(button->accessibleName());
        for (int i = 0; i < hidden; ++i) {
            const auto crumb = parts.at(i);
            auto title = crumb.title;
            title.replace(QLatin1Char('&'), QStringLiteral("&&"));
            auto *action = menu->addAction(QIcon::fromTheme(QStringLiteral("folder")), title);
            action->setToolTip(crumb.url.toDisplayString(QUrl::PreferLocalFile));
            connect(action, &QAction::triggered, menu, [this, crumb] { navigate(crumb.url); });
        }
        button->setMenu(menu);
        button->setPopupMode(QToolButton::InstantPopup);
        row->addWidget(button);
        addSeparator();
    }

    void rebuild()
    {
        while (auto *item = row->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        const auto parts = crumbs();
        const QFontMetrics metrics(font());
        int remaining = qMax(20, width() - 18);
        if (compactSearch) {
            addCrumb(parts.constLast(), true, remaining);
            return;
        }
        int ideal = 0;
        for (const auto &crumb : parts)
            ideal += metrics.horizontalAdvance(crumb.title) + 31;
        const bool overflow = parts.size() > 2 && ideal > remaining;
        int first = overflow ? parts.size() - 2 : 0;
        if (overflow) {
            constexpr int overflowWidth = 48;
            if (metrics.horizontalAdvance(parts.at(first).title) + 31 + overflowWidth + 110 > remaining)
                ++first;
            addOverflow(parts, first);
            remaining -= overflowWidth;
        }
        for (int i = first; i < parts.size(); ++i) {
            const bool current = i == parts.size() - 1;
            const auto &crumb = parts.at(i);
            const int available = current ? remaining : qMax(20, remaining - 100);
            addCrumb(crumb, current, qMax(20, available));
            if (!current) {
                remaining -= qMin(available, metrics.horizontalAdvance(crumb.title) + 12) + 19;
                addSeparator();
            }
        }
    }
};
