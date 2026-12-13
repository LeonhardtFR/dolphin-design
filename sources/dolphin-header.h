class DolphinHeaderTabs : public QTabBar
{
public:
    DolphinHeaderTabs(QWidget *parent, QTabWidget *pages) : QTabBar(parent), native(pages), activateOnDrop(this)
    {
        setObjectName(QStringLiteral("DolphinHeaderTabs"));
        setAccessibleName(label("Onglets"));
        setMovable(true);
        setExpanding(false);
        setUsesScrollButtons(false);
        setDrawBase(false);
        setElideMode(Qt::ElideRight);
        setAcceptDrops(true);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setMinimumWidth(0);
        activateOnDrop.setInterval(800);
        activateOnDrop.setSingleShot(true);
        connect(&activateOnDrop, &QTimer::timeout, this, [this] {
            if (dropTab >= 0 && dropTab < count())
                setCurrentIndex(dropTab);
        });
        connect(this, &QTabBar::currentChanged, native, &QTabWidget::setCurrentIndex);
        connect(this, &QTabBar::tabCloseRequested, native, &QTabWidget::tabCloseRequested);
        connect(this, &QTabBar::tabMoved, this, [this](int from, int to) {
            if (native)
                native->tabBar()->moveTab(from, to);
        });
        connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *) {
            updateCloseButtons();
        });
    }

    void sync(int budget, bool compact)
    {
        if (!native)
            return;
        bool geometryChanged = widthBudget != budget || compactWidth != compact;
        widthBudget = budget;
        compactWidth = compact;
        const QSignalBlocker blocker(this);
        while (count() > native->count())
            removeTab(count() - 1);
        for (int i = 0; i < native->count(); ++i) {
            const auto icon = displayIcon(i);
            const auto name = displayName(i);
            if (i == count())
                addTab(icon, name);
            else {
                if (tabIcon(i).cacheKey() != icon.cacheKey())
                    setTabIcon(i, icon);
                if (tabText(i) != name)
                    setTabText(i, name);
            }
            const auto tooltip = isComputerTab(i) ? label("Ce PC") : native->tabToolTip(i);
            if (tabToolTip(i) != tooltip)
                setTabToolTip(i, tooltip);
            if (!tabButton(i, QTabBar::RightSide))
                addCloseButton(i);
        }
        const int current = native->currentIndex();
        if (current < 0)
            return;
        setTabVisible(current, true);
        if (currentIndex() != current)
            setCurrentIndex(current);
        int total = 0;
        for (int i = 0; i < count(); ++i)
            total += tabSizeHint(i).width();
        const int available = total > budget ? qMax(0, budget - 38) : budget;
        int used = tabSizeHint(current).width();
        int first = current;
        int last = current;
        if (total <= budget) {
            first = 0;
            last = count() - 1;
        } else {
            // Reserve the overflow control once, then fill a contiguous range around the active tab.
            while (true) {
                const int before = first > 0 ? tabSizeHint(first - 1).width() : available + 1;
                const int after = last + 1 < count() ? tabSizeHint(last + 1).width() : available + 1;
                if (before + used > available && after + used > available)
                    break;
                if (before + used <= available && (after + used > available || current - first <= last - current)) {
                    --first;
                    used += before;
                } else {
                    ++last;
                    used += after;
                }
            }
        }
        hiddenTabs = count() - (last - first + 1);
        const int occupied = hiddenTabs == 0 ? total : used;
        if (occupiedWidth != occupied) {
            occupiedWidth = occupied;
            geometryChanged = true;
        }
        for (int i = 0; i < count(); ++i) {
            const bool visible = i >= first && i <= last;
            if (isTabVisible(i) != visible) {
                setTabVisible(i, visible);
                geometryChanged = true;
            }
        }
        if (geometryChanged)
            updateGeometry();
        updateCloseButtons();
    }

    bool hasOverflow() const { return hiddenTabs > 0; }

    void fitVisibleTabs()
    {
        if (movingTab)
            return;
        for (int index = 0; index < count(); ++index) {
            if (isTabVisible(index) && !rect().contains(tabRect(index))) {
                if (auto *layout = parentWidget()->layout())
                    layout->activate();
                // Reconcile Qt's scroll offset after changing which tabs are visible.
                QResizeEvent refit(size(), size());
                QTabBar::resizeEvent(&refit);
                updateCloseButtons();
                return;
            }
        }
    }

    QSize sizeHint() const override
    {
        return QSize(occupiedWidth, 34);
    }

    QSize minimumSizeHint() const override
    {
        // The window must remain free to shrink before the overflow calculation runs.
        return QSize(0, QTabBar::minimumSizeHint().height());
    }

protected:
    QSize tabSizeHint(int index) const override
    {
        auto hint = QTabBar::tabSizeHint(index);
        const bool active = index == currentIndex();
        hint.setWidth(qMin(preferredWidth(index, active), qMax(78, widthBudget - 38)));
        hint.setHeight(34);
        return hint;
    }

    QSize minimumTabSizeHint(int index) const override
    {
        return tabSizeHint(index);
    }

    void paintEvent(QPaintEvent *event) override
    {
        if (movingTab) {
            QTabBar::paintEvent(event);
            return;
        }
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto colors = palette();
        const int hovered = tabAt(mapFromGlobal(QCursor::pos()));
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        for (int index = 0; index < count(); ++index) {
            if (!isTabVisible(index))
                continue;
            const auto tab = tabRect(index);
            const auto frame = tab.adjusted(rtl ? 4 : 0, 2, rtl ? 0 : -4, -2);
            if (!event->region().intersects(frame))
                continue;
            const bool active = index == currentIndex();
            painter.save();
            painter.setClipRect(frame);
            if (active || index == hovered) {
                const auto fill = active ? dolphinActiveTabColor(colors)
                                         : dolphinMixColor(colors.alternateBase().color(), colors.windowText().color(), .07);
                painter.setBrush(fill);
                const bool keyboardFocus = hasFocus() && property("dolphinKeyboardFocus").toBool();
                if (active) {
                    const auto outline = keyboardFocus ? colors.link().color()
                                                       : dolphinMixColor(fill, colors.windowText().color(), .13);
                    painter.setPen(outline);
                } else {
                    painter.setPen(Qt::NoPen);
                }
                painter.drawRoundedRect(QRectF(frame).adjusted(.5, .5, -.5, -.5), 9, 9);
            }
            const bool condensed = isCondensedTab(index);
            const int iconSize = condensed ? 14 : 16;
            const QRect icon(frame.left() + (condensed ? 5 : 7),
                             frame.center().y() - (iconSize - 2) / 2, iconSize, iconSize);
            tabIcon(index).paint(&painter, QStyle::visualRect(layoutDirection(), frame, icon));
            const auto *close = closeButton(index);
            const int reserved = close ? (rtl ? close->mapTo(this, QPoint(close->width(), 0)).x() - frame.left()
                                             : frame.right() - close->mapTo(this, QPoint()).x()) : 24;
            const int tail = condensed ? qMax(20, reserved + 1) : qMax(22, reserved + 3);
            const QRect textArea = frame.adjusted(condensed ? 21 : 25, 0, -tail, -1);
            const auto tabFont = titleFont(index);
            painter.setFont(tabFont);
            painter.setPen(colors.color(active || index == hovered ? QPalette::WindowText : QPalette::PlaceholderText));
            if (textArea.width() > 0) {
                const auto title = QFontMetrics(tabFont).elidedText(visibleTitle(index), Qt::ElideRight,
                                                                   textArea.width());
                painter.drawText(QStyle::visualRect(layoutDirection(), frame, textArea),
                                 Qt::AlignVCenter | (rtl ? Qt::AlignRight : Qt::AlignLeft), title);
            }
            painter.restore();
        }
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (pressedTab && event->buttons().testFlag(Qt::LeftButton) &&
            (event->position().toPoint() - dragStart).manhattanLength() >= QApplication::startDragDistance())
            movingTab = true;
        QTabBar::mouseMoveEvent(event);
        updateCloseButtons();
    }

    void leaveEvent(QEvent *event) override
    {
        QTabBar::leaveEvent(event);
        updateCloseButtons();
    }

    bool event(QEvent *event) override
    {
        const bool handled = QTabBar::event(event);
        if (event->type() == QEvent::UngrabMouse && movingTab) {
            pressedTab = false;
            movingTab = false;
            updateCloseButtons();
        }
        return handled;
    }

    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() == QEvent::Enter || event->type() == QEvent::Leave)
            updateCloseButtons();
        return QTabBar::eventFilter(object, event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::MiddleButton) {
            middleTab = tabAt(event->position().toPoint());
            return;
        }
        if (event->button() == Qt::LeftButton) {
            dragStart = event->position().toPoint();
            pressedTab = tabAt(dragStart) >= 0;
        }
        QTabBar::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::MiddleButton) {
            const int index = tabAt(event->position().toPoint());
            if (index >= 0 && index == middleTab)
                Q_EMIT tabCloseRequested(index);
            middleTab = -1;
            return;
        }
        QTabBar::mouseReleaseEvent(event);
        if (event->button() == Qt::LeftButton) {
            pressedTab = false;
            movingTab = false;
            updateCloseButtons();
        }
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        const int index = tabAt(event->position().toPoint());
        if (event->button() == Qt::LeftButton && native && (index >= 0 || currentIndex() >= 0))
            signalNative("openNewActivatedTab", index < 0 ? currentIndex() : index);
    }

    void contextMenuEvent(QContextMenuEvent *event) override
    {
        const int index = event->reason() == QContextMenuEvent::Keyboard ? currentIndex() : tabAt(event->pos());
        if (index < 0 || !native)
            return;
        QMenu menu(this);
        auto *add = menu.addAction(label("Nouvel onglet"));
        auto *detach = menu.addAction(label("Détacher l’onglet"));
        menu.addSeparator();
        auto *rename = menu.addAction(label("Renommer l’onglet…"));
        menu.addSeparator();
        auto *close = menu.addAction(label("Fermer l’onglet"));
        auto *others = menu.addAction(label("Fermer les autres onglets"));
        auto *left = menu.addAction(label("Fermer les onglets à gauche"));
        auto *right = menu.addAction(label("Fermer les onglets à droite"));
        others->setEnabled(count() > 1);
        left->setEnabled(index > 0);
        right->setEnabled(index < count() - 1);
        const auto *chosen = menu.exec(event->globalPos());
        if (chosen == add) {
            signalNative("openNewActivatedTab", index);
        } else if (chosen == detach) {
            signalNative("tabDetachRequested", index);
        } else if (chosen == rename) {
            bool ok = false;
            const auto name = QInputDialog::getText(this, label("Renommer l’onglet"), label("Nom de l’onglet"),
                                                    QLineEdit::Normal, tabText(index), &ok);
            if (ok && native)
                QMetaObject::invokeMethod(native->tabBar(), "tabRenamed", Qt::DirectConnection,
                                          Q_ARG(int, index), Q_ARG(QString, name));
        } else if (chosen == close) {
            Q_EMIT tabCloseRequested(index);
        } else if (chosen) {
            for (int i = native->count() - 1; i >= 0; --i) {
                if ((chosen == others && i != index) || (chosen == left && i < index) || (chosen == right && i > index))
                    Q_EMIT tabCloseRequested(i);
            }
        }
    }

    void dragEnterEvent(QDragEnterEvent *event) override
    {
        if (event->mimeData()->hasUrls())
            event->acceptProposedAction();
    }

    void dragMoveEvent(QDragMoveEvent *event) override
    {
        if (!native || !event->mimeData()->hasUrls())
            return;
        const int index = tabAt(event->position().toPoint());
        if (isComputerTab(index)) {
            activateOnDrop.stop();
            dropTab = -1;
            event->ignore();
            return;
        }
        QMetaObject::invokeMethod(native->tabBar(), "tabDragMoveEvent", Qt::DirectConnection,
                                  Q_ARG(int, index), Q_ARG(QDragMoveEvent *, event));
        if (dropTab != index) {
            dropTab = index;
            activateOnDrop.start();
        }
        event->accept();
    }

    void dragLeaveEvent(QDragLeaveEvent *) override
    {
        activateOnDrop.stop();
        dropTab = -1;
    }

    void dropEvent(QDropEvent *event) override
    {
        activateOnDrop.stop();
        dropTab = -1;
        if (native && event->mimeData()->hasUrls() && !isComputerTab(tabAt(event->position().toPoint())))
            QMetaObject::invokeMethod(native->tabBar(), "tabDropEvent", Qt::DirectConnection,
                                      Q_ARG(int, tabAt(event->position().toPoint())), Q_ARG(QDropEvent *, event));
    }

private:
    QPointer<QTabWidget> native;
    QTimer activateOnDrop;
    int middleTab = -1;
    int dropTab = -1;
    int hiddenTabs = 0;
    int widthBudget = 0;
    int occupiedWidth = 0;
    bool compactWidth = false;
    QPoint dragStart;
    bool pressedTab = false;
    bool movingTab = false;
    QCache<QString, QIcon> locationIcons{64};

    QString visibleTitle(int index) const
    {
        const auto title = tabText(index);
        QString visible;
        visible.reserve(title.size());
        for (qsizetype pos = 0; pos < title.size(); ++pos) {
            if (title.at(pos) == QLatin1Char('&') && pos + 1 < title.size()) {
                if (title.at(pos + 1) == QLatin1Char('&'))
                    visible += title.at(++pos);
            } else {
                visible += title.at(pos);
            }
        }
        return visible;
    }

    bool isCondensedTab(int index) const
    {
        return compactWidth && count() > 3 && index != currentIndex();
    }

    QFont titleFont(int index) const
    {
        auto result = font();
        if (index == currentIndex()) {
            result.setWeight(QFont::DemiBold);
        } else if (isCondensedTab(index)) {
            const int pixels = QFontInfo(result).pixelSize();
            if (pixels > 11)
                result.setPixelSize(pixels - 1);
        }
        return result;
    }

    int preferredWidth(int index, bool active) const
    {
        const int titleWidth = QFontMetrics(titleFont(index)).horizontalAdvance(visibleTitle(index));
        const int chrome = isCondensedTab(index) ? 50 : count() <= 3 ? 62 : 57;
        return qBound(active ? 91 : 74, titleWidth + chrome, active ? 177 : 127);
    }

    QToolButton *closeButton(int index) const
    {
        const auto *slot = tabButton(index, QTabBar::RightSide);
        return slot ? qobject_cast<QToolButton *>(slot->focusProxy()) : nullptr;
    }

    void addCloseButton(int index)
    {
        auto *slot = new QWidget(this);
        slot->setFixedSize(32, 24);
        auto *layout = new QHBoxLayout(slot);
        layout->setContentsMargins(1, 0, 9, 0);
        auto *close = new QToolButton(slot);
        close->setObjectName(QStringLiteral("DolphinTabClose"));
        close->setIcon(QIcon::fromTheme(QStringLiteral("window-close-symbolic")));
        close->setIconSize(QSize(14, 14));
        close->setAccessibleName(label("Fermer l’onglet"));
        close->setToolTip(close->accessibleName());
        close->setAutoRaise(true);
        close->setFocusPolicy(Qt::TabFocus);
        close->setFixedSize(22, 22);
        layout->addWidget(close);
        close->installEventFilter(this);
        close->setGraphicsEffect(new QGraphicsOpacityEffect(close));
        slot->setFocusProxy(close);
        setTabButton(index, QTabBar::RightSide, slot);
        connect(close, &QToolButton::clicked, this, [this, slot] {
            for (int i = 0; i < count(); ++i) {
                if (tabButton(i, QTabBar::RightSide) == slot) {
                    Q_EMIT tabCloseRequested(i);
                    return;
                }
            }
        });
    }

    QString displayName(int index) const
    {
        const auto name = native->tabText(index);
        const auto url = QUrl(native->tabToolTip(index));
        auto title = name;
        if (url.scheme() != QLatin1String("filenamesearch") ||
            !title.remove(QLatin1Char('&')).startsWith(label("Recherche")))
            return name;
        const auto base = native->widget(index)->property("dolphinSearchBase").toUrl();
        if (!base.isLocalFile())
            return name;
        const auto folder = QDir::cleanPath(base.toLocalFile());
        if (folder == QDir::homePath())
            return label("Dossier personnel");
        return QFileInfo(folder).fileName().replace(QLatin1Char('&'), QStringLiteral("&&"));
    }

    QIcon displayIcon(int index)
    {
        const auto path = native->tabToolTip(index);
        if (isComputerTab(index))
            return QIcon::fromTheme(QStringLiteral("computer"));
        const auto icon = native->tabIcon(index);
        if (!icon.isNull())
            return icon;
        static const QIcon folder = QIcon::fromTheme(QStringLiteral("folder"));
        static const auto iconFor = symbol<QString (*)(const QUrl &)>("_ZN3KIO14iconNameForUrlERK4QUrl");
        if (!iconFor || !path.startsWith(QLatin1Char('/')))
            return folder;
        if (const auto *stored = locationIcons.object(path))
            return *stored;
        const auto resolved = QIcon::fromTheme(iconFor(QUrl::fromLocalFile(path)), folder);
        locationIcons.insert(path, new QIcon(resolved));
        return resolved;
    }

    bool isComputerTab(int index) const
    {
        if (!native || index < 0 || index >= native->count())
            return false;
        const auto path = native->tabToolTip(index);
        return path == dolphinComputerUrl().toLocalFile() || QUrl(path) == dolphinComputerUrl();
    }

    void updateCloseButtons()
    {
        const int hovered = tabAt(mapFromGlobal(QCursor::pos()));
        for (int i = 0; i < count(); ++i) {
            if (auto *close = closeButton(i)) {
                auto *effect = qobject_cast<QGraphicsOpacityEffect *>(close->graphicsEffect());
                if (effect) {
                    const bool reveal = isTabVisible(i) && (i == currentIndex() || i == hovered || close->hasFocus());
                    effect->setOpacity(reveal ? 1 : 0);
                    close->parentWidget()->setAttribute(Qt::WA_TransparentForMouseEvents, !reveal);
                }
            }
        }
        update();
    }

    void signalNative(const char *signal, int index)
    {
        if (native)
            QMetaObject::invokeMethod(native->tabBar(), signal, Qt::DirectConnection, Q_ARG(int, index));
    }
};
