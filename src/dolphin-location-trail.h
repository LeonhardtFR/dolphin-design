// Resolve XDG destinations by path, including translated or relocated folders.
// The home directory wins when a disabled XDG directory also points to $HOME.
static QIcon dolphinLocationIcon(const QUrl &url)
{
    if (!url.isLocalFile())
        return {};
    const auto custom = designFolderColor(url);
    const auto symbol = designFolderEmblem(url);
    if (custom.isValid() || !symbol.isEmpty()) return designFolderIcon(custom,symbol);
    static const auto icons = [] {
        QHash<QString, QString> result;
        const auto add = [&result](QStandardPaths::StandardLocation type, const char *name) {
            const auto directory = QStandardPaths::writableLocation(type);
            if (!directory.isEmpty())
                result.insert(QDir::cleanPath(directory), QString::fromLatin1(name));
        };
        add(QStandardPaths::DesktopLocation, "folder-desktop");
        add(QStandardPaths::DocumentsLocation, "folder-documents");
        add(QStandardPaths::PicturesLocation, "folder-pictures");
        add(QStandardPaths::DownloadLocation, "folder-download");
        add(QStandardPaths::MusicLocation, "folder-music");
        add(QStandardPaths::MoviesLocation, "folder-videos");
        add(QStandardPaths::TemplatesLocation, "folder-templates");
        add(QStandardPaths::PublicShareLocation, "folder-public");
        add(QStandardPaths::HomeLocation, "user-home");
        return result;
    }();
    const auto name=icons.value(QDir::cleanPath(url.toLocalFile()));
    if (name.isEmpty()) return {};
    if (designIconStyle()!="classic") {
        const auto art=designArtwork(designPlaceKey(name));
        if (!art.isNull()) return art;
    }
    return QIcon::fromTheme(name);
}

static QIcon designItemIcon(const KFileItem &file, const QString &name)
{
    if (!file.isNull() && !file.isLink()) {
        if (file.isDir()) {
            const auto special=dolphinLocationIcon(file.url());
            if (!special.isNull()) return special;
            if (designIconStyle()!="classic") {
                const auto art=designArtwork(name.isEmpty() ? QStringLiteral("folder") : designPlaceKey(name));
                if (!art.isNull()) return art;
            }
        } else {
            const auto art=designFileIcon(file.name(),name);
            if (!art.isNull()) return art;
        }
    }
    return QIcon::fromTheme(name, QIcon::fromTheme(file.isDir()?"folder":"text-x-generic"));
}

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
        row->setSpacing(1);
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
        if (path != url || previous != size() || compactSearch != searching || measuredFont != window()->font()) {
            path = url;
            compactSearch = searching;
            measuredFont = window()->font();
            rebuild();
        }
        setNativeFocus(false);
        if (isHidden())
            show();
        raise();
    }

    void setDriveTotal(const QString &summary)
    {
        if (total && total->text() != summary)
            total->setText(summary);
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
        if (event->type() == QEvent::Enter || event->type() == QEvent::Leave) {
            const int index = row->indexOf(button);
            for (int i : {index - 1, index + 1}) {
                if (i >= 0 && i < row->count()) {
                    if (auto *separator = dynamic_cast<Separator *>(row->itemAt(i)->widget()))
                        separator->glow.move(event->type() == QEvent::Enter ? 1. : 0.);
                }
            }
        }
        if (event->type() == QEvent::FocusIn && button->property("dolphinShortParent").toBool()) {
            const auto reason = static_cast<QFocusEvent *>(event)->reason();
            if (reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason)
                QToolTip::showText(button->mapToGlobal(button->rect().bottomLeft()), button->toolTip(), button);
        } else if (event->type() == QEvent::FocusOut && button->property("dolphinShortParent").toBool()) {
            QToolTip::hideText();
        }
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
    static constexpr int separatorWidth = 9;
    static constexpr int menuWidth = 29;
    static constexpr int textPadding = 10;

    class Separator final : public QWidget
    {
    public:
        DolphinTransition glow{this, 100, [this](qreal) { update(); }};
        explicit Separator(QWidget *parent) : QWidget(parent)
        {
            setObjectName(QStringLiteral("DolphinPathSeparator"));
            setFixedSize(separatorWidth, 15);
            setAttribute(Qt::WA_TransparentForMouseEvents);
        }

    protected:
        void paintEvent(QPaintEvent *) override
        {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(dolphinMixColor(palette().placeholderText().color(), palette().link().color(), glow.value()), 1.15, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const auto center = QRectF(rect()).center();
            const qreal direction = isRightToLeft() ? -1 : 1;
            painter.translate(direction * 1.3 * glow.value(), 0);
            painter.drawPolyline(QPolygonF{center + QPointF(-direction, -3), center + QPointF(direction, 0),
                                          center + QPointF(-direction, 3)});
        }
    };

    struct Crumb {
        QString title;
        QUrl url;
    };

    QHBoxLayout *row;
    QWidget *computerPath = nullptr;
    QLabel *computerName = nullptr;
    QLabel *total = nullptr;
    Separator *computerSeparator = nullptr;
    Open navigate;
    std::function<void()> editPath;
    Drop dropOnPath;
    QUrl path;
    QFont measuredFont;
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
        const QString home = QDir::cleanPath(QDir::homePath());
        const QString local = QDir::cleanPath(path.toLocalFile());
        const bool insideHome = local == home || local.startsWith(home + QLatin1Char('/'));
        QString root = insideHome ? home : QStringLiteral("/");
        QList<Crumb> result{{insideHome ? label("Home") : root, QUrl::fromLocalFile(root)}};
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

    int buttonHeight() const
    {
        return qBound(1, qMax(26, fontMetrics().height() + 6), qMax(1, contentsRect().height() - 2));
    }

    void addCrumb(const Crumb &crumb, bool current, const QFont &textFont, int available)
    {
        auto *button = new QToolButton(this);
        button->setObjectName(QString::fromLatin1(current ? "DolphinPathCurrent" : "DolphinPathParent"));
        button->setProperty("dolphinCrumbUrl", crumb.url);
        auto buttonFont = button->font();
        buttonFont.setPointSizeF(textFont.pointSizeF());
        buttonFont.setWeight(textFont.weight());
        button->setFont(buttonFont);
        const QFontMetrics metrics(textFont);
        auto title = crumb.title;
        if (metrics.horizontalAdvance(title) > available - textPadding) {
            title = metrics.elidedText(title, current ? Qt::ElideMiddle : Qt::ElideRight,
                                       qMax(0, available - textPadding));
            if (!current)
                button->setProperty("dolphinShortParent", true);
        }
        button->setText(title.replace(QLatin1Char('&'), QStringLiteral("&&")));
        const auto tip = crumb.url == dolphinComputerUrl() || button->property("dolphinShortParent").toBool()
            ? crumb.title : crumb.url.toDisplayString(QUrl::PreferLocalFile);
        button->setToolTip(Qt::mightBeRichText(tip) ? QStringLiteral("<qt>%1</qt>").arg(tip.toHtmlEscaped()) : tip);
        button->setAccessibleName(crumb.title);
        button->setAutoRaise(true);
        button->setFixedSize(available, buttonHeight());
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
        button->setAccessibleName(label("Parent folders"));
        button->setToolTip(button->accessibleName());
        button->setIcon(QIcon::fromTheme(QStringLiteral("view-more-horizontal-symbolic")));
        button->setIconSize(QSize(16, 16));
        button->setFixedSize(menuWidth, buttonHeight());
        button->setFocusPolicy(Qt::StrongFocus);
        auto *menu = new QMenu(button);
        menu->setObjectName(QStringLiteral("DolphinPathParentsMenu"));
        menu->setMinimumWidth(197);
        menu->addSection(button->accessibleName());
        for (int i = 0; i < hidden; ++i) {
            const auto crumb = parts.at(i);
            auto title = crumb.title;
            title.replace(QLatin1Char('&'), QStringLiteral("&&"));
            const auto icon = dolphinLocationIcon(crumb.url);
            auto *action = menu->addAction(icon.isNull() ? QIcon::fromTheme(QStringLiteral("folder")) : icon, title);
            action->setToolTip(crumb.url.toDisplayString(QUrl::PreferLocalFile));
            connect(action, &QAction::triggered, menu, [this, crumb] { navigate(crumb.url); });
        }
        button->setMenu(menu);
        button->setPopupMode(QToolButton::InstantPopup);
        row->addWidget(button);
        addSeparator();
    }

    // Keep KUrlNavigator in place for history, split panes and Ctrl+L. Only
    // cover its read-only trail, never the editable location field.
    void showComputerPath()
    {
        if (!computerPath) {
            computerPath = new QWidget(this);
            computerPath->setObjectName(QStringLiteral("DolphinComputerTrail"));
            computerPath->setAttribute(Qt::WA_StyledBackground);
            auto *line = new QHBoxLayout(computerPath);
            line->setSpacing(8);
            line->setContentsMargins(5, 0, 0, 0);
            auto *divider = new QFrame(computerPath);
            divider->setObjectName(QStringLiteral("DolphinComputerRule"));
            divider->setFixedSize(1, 21);
            line->addWidget(divider);
            auto *icon = new QLabel(computerPath);
            icon->setPixmap(dolphinSidebarComputerIcon().pixmap(QSize(17, 17), devicePixelRatioF()));
            line->addWidget(icon);
            computerName = new QLabel(label("This PC"), computerPath);
            computerName->setObjectName(QStringLiteral("DolphinComputerName"));
            line->addWidget(computerName);
            computerSeparator = new Separator(computerPath);
            line->addWidget(computerSeparator);
            total = new QLabel(computerPath);
            total->setObjectName(QStringLiteral("DolphinComputerTotal"));
            total->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            line->addWidget(total, 1);
        }
        computerPath->setGeometry(rect());
        const bool full = width() >= 78 + computerName->sizeHint().width() + fontMetrics().horizontalAdvance(label("%1 drives").arg(88));
        computerName->setVisible(full);
        computerSeparator->setVisible(full);
        computerPath->show();
        computerPath->raise();
    }

    void rebuild()
    {
        while (auto *item = row->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        if (path == dolphinComputerUrl()) {
            showComputerPath();
            return;
        }
        if (computerPath)
            computerPath->hide();
        const auto parts = crumbs();
        auto currentFont = measuredFont;
        currentFont.setWeight(QFont::DemiBold);
        const auto margins = row->contentsMargins();
        int remaining = qMax(0, contentsRect().width() - margins.left() - margins.right());
        // Keep one pixel of slack for rounding fractional glyph advances.
        const int currentWidth = QFontMetrics(currentFont).horizontalAdvance(parts.constLast().title) + textPadding + 1;
        const int join = separatorWidth + 2 * row->spacing();
        const int overflowWidth = menuWidth + join;
        if (!compactSearch && parts.size() > 1 && remaining >= overflowWidth + textPadding + fontMetrics().height()) {
            // Fit the whole path first. If it overflows, keep the longest suffix
            // that leaves room for both the menu and the full current folder.
            const QFontMetrics metrics(measuredFont);
            QList<int> widths;
            int total = currentWidth;
            for (int i = 0; i < parts.size() - 1; ++i) {
                widths.append(metrics.horizontalAdvance(parts.at(i).title) + textPadding + 1);
                total += widths.last() + join;
            }
            int first = 0;
            if (total > remaining) {
                remaining -= overflowWidth;
                while (first < widths.size() && total > remaining)
                    total -= widths.at(first++) + join;
                // If even the immediate parent was removed, spend the spare
                // space on a meaningful prefix. Never shrink the current name.
                if (first == widths.size()) {
                    const int room = remaining - currentWidth - join;
                    if (room >= textPadding + metrics.averageCharWidth() * 6 + metrics.horizontalAdvance(QChar(0x2026))) {
                        widths[--first] = room;
                        if (!first) {
                            remaining += overflowWidth;
                            widths[first] = qMin(remaining - currentWidth - join,
                                                metrics.horizontalAdvance(parts.first().title) + textPadding + 1);
                        }
                    }
                }
                if (first > 0)
                    addOverflow(parts, first);
            }
            for (int i = first; i < widths.size(); ++i) {
                addCrumb(parts.at(i), false, measuredFont, widths.at(i));
                remaining -= widths.at(i) + join;
                addSeparator();
            }
        }
        addCrumb(parts.constLast(), true, currentFont, qMin(remaining, currentWidth));
    }
};
