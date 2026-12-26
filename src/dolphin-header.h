class DolphinHeaderTabs : public QTabBar
{
public:
    DolphinHeaderTabs(QWidget *parent, QTabWidget *pages) : QTabBar(parent), native(pages), activateOnDrop(this)
    {
        setObjectName(QStringLiteral("DolphinHeaderTabs"));
        setAccessibleName(label("Tabs"));
        setMovable(true);
        setExpanding(false);
        setUsesScrollButtons(false);
        setDrawBase(false);
        setElideMode(Qt::ElideRight);
        setAcceptDrops(true);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        setMinimumWidth(0);
        hoverFade.setStartValue(0.);
        hoverFade.setEndValue(1.);
        hoverFade.setEasingCurve(QEasingCurve::OutCubic);
        connect(&hoverFade, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            hoverProgress = value.toReal();
            if (hoverTab >= 0 && hoverTab < count())
                update(tabRect(hoverTab));
            if (previousHover >= 0 && previousHover < count())
                update(tabRect(previousHover));
        });
        activateOnDrop.setInterval(800);
        activateOnDrop.setSingleShot(true);
        connect(&activateOnDrop, &QTimer::timeout, this, [this] {
            if (dropTab >= 0 && dropTab < count())
                setCurrentIndex(dropTab);
        });
        connect(this, &QTabBar::currentChanged, native, &QTabWidget::setCurrentIndex);
        connect(this, &QTabBar::tabCloseRequested, native, &QTabWidget::tabCloseRequested);
        connect(this, &QTabBar::tabMoved, this, [this](int from, int to) {
            if (tabWidths.size() == count())
                tabWidths.move(from, to);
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
        bool geometryChanged = compactWidth != compact;
        compactWidth = compact;
        const QSignalBlocker blocker(this);
        while (count() > native->count())
            removeTab(count() - 1);
        for (int i = 0; i < native->count(); ++i) {
            const auto location = tabLocation(i);
            const auto icon = displayIcon(i, location);
            const auto name = displayName(i, location);
            if (i == count())
                addTab(icon, name);
            else {
                if (tabIcon(i).cacheKey() != icon.cacheKey())
                    setTabIcon(i, icon);
                if (tabText(i) != name)
                    setTabText(i, name);
            }
            const auto tooltip = location == dolphinComputerUrl() ? label("This PC") :
                location.toDisplayString(QUrl::PreferLocalFile);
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
        // A very long name should not push all its neighbours out of view.
        // Measure once, then return any space left over to the clipped titles.
        QList<int> natural;
        QList<int> widths;
        natural.reserve(count());
        widths.reserve(count());
        const int readable = qMax(176, textOffset() + closeReserve + 16 * fontMetrics().averageCharWidth());
        int total = 0;
        for (int i = 0; i < count(); ++i) {
            const auto metrics = QFontMetrics(titleFont(i));
            const int title = metrics.horizontalAdvance(visibleTitle(i));
            natural.append(qMax(minimumTabWidth, textOffset() + title + closeReserve + 2));
            widths.append(qMin(natural.last(), readable));
            total += widths.last();
        }
        const bool overflow = total > budget && (count() > 2 || (count() == 2 && budget < 2 * minimumTabWidth));
        const int available = qMax(minimumTabWidth, budget - (overflow ? overflowSpace : 0));
        if (total > budget) {
            const int limit = count() == 1 || available < 2 * minimumTabWidth ? available : available / 2;
            for (int &width : widths)
                width = qMin(width, limit);
        }
        int used = widths.at(current);
        int first = current;
        int last = current;
        // Fill a contiguous range around the active tab.
        while (true) {
            const int before = first > 0 ? widths.at(first - 1) : available + 1;
            const int after = last + 1 < count() ? widths.at(last + 1) : available + 1;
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
        hiddenTabs = count() - (last - first + 1);
        const auto expand = [&](int index) {
            const int extra = qMin(natural.at(index) - widths.at(index), available - used);
            widths[index] += extra;
            used += extra;
        };
        expand(current);
        for (int i = first; i <= last && used < available; ++i)
            expand(i);
        if (occupiedWidth != used || tabWidths != widths) {
            occupiedWidth = used;
            tabWidths = std::move(widths);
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
    int extraCount() const { return hiddenTabs; }
    int preferredHeight() const { return qMax(39, fontMetrics().height() + 17); }

    void fitVisibleTabs()
    {
        if (movingTab)
            return;
        for (int index = 0; index < count(); ++index) {
            if (isTabVisible(index) && (!rect().contains(tabRect(index)) || tabRect(index).size() != tabSizeHint(index))) {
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
        return QSize(occupiedWidth, preferredHeight());
    }

    QSize minimumSizeHint() const override
    {
        // The window must remain free to shrink before the overflow calculation runs.
        return QSize(0, preferredHeight());
    }

protected:
    QSize tabSizeHint(int index) const override
    {
        return QSize(tabWidths.value(index, minimumTabWidth), preferredHeight());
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
        // QSS makes the tab strip transparent. Use the same application
        // palette as the toolbar tint, not the strip's transparent Window.
        const auto colors = qApp->palette();
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        const auto bounds = rect().intersected(parentWidget()->rect().translated(-pos()));
        for (int index = 0; index < count(); ++index) {
            if (!isTabVisible(index))
                continue;
            const auto tab = tabRect(index);
            const bool active = index == currentIndex();
            const auto frame = tab.intersected(bounds).adjusted(rtl ? 4 : 0, active ? 0 : 2,
                                                                rtl ? 0 : -4, active ? 0 : -3);
            if (!event->region().intersects(frame))
                continue;
            painter.save();
            painter.setClipRect(frame);
            const auto hover = index == hoverTab ? hoverProgress : index == previousHover ? 1. - hoverProgress : 0.;
            if (active) {
                const auto fill = dolphinActiveTabColor(colors);
                const bool keyboard = hasFocus() && property("dolphinKeyboardFocus").toBool();
                painter.setPen(keyboard ? colors.link().color() : dolphinMixColor(fill, colors.windowText().color(), .08));
                painter.setBrush(fill);
                // The clip hides only the bottom corners of this rounded rect.
                // The tab and the location row then read as one continuous surface.
                painter.drawRoundedRect(QRectF(frame).adjusted(.5, .5, -.5, keyboard ? -.5 : 11.), 10, 10);
            } else if (hover > 0) {
                painter.setPen(Qt::NoPen);
                auto highlight = colors.windowText().color();
                highlight.setAlphaF(.105 * hover);
                painter.setBrush(highlight);
                painter.drawRoundedRect(frame, 9, 9);
            }
            const int side = dense() ? 16 : 18;
            const QRect icon(frame.left() + textOffset() - side - (dense() ? 4 : 6),
                             frame.top() + (frame.height() - side) / 2, side, side);
            tabIcon(index).paint(&painter, QStyle::visualRect(layoutDirection(), frame, icon));
            // Reserve the same trailing area even when the close button is transparent.
            // Some styles inset the native button farther than the default margin.
            const auto *close = closeButton(index);
            int tail = closeReserve - 4;
            if (close) {
                const QRect area(close->mapTo(this, QPoint()), close->size());
                const auto logical = QStyle::visualRect(layoutDirection(), frame, area);
                tail = qMax(tail, frame.right() - logical.left() + 4);
            }
            const QRect textArea = frame.adjusted(textOffset(), 0, -tail, -1);
            const auto tabFont = titleFont(index);
            painter.setFont(tabFont);
            painter.setPen(active ? colors.link().color()
                                  : dolphinMixColor(colors.placeholderText().color(), colors.windowText().color(), hover));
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
        auto *add = menu.addAction(label("New tab"));
        auto *detach = menu.addAction(label("Detach tab"));
        menu.addSeparator();
        auto *rename = menu.addAction(label("Rename tab…"));
        menu.addSeparator();
        auto *close = menu.addAction(label("Close tab"));
        auto *others = menu.addAction(label("Close other tabs"));
        auto *left = menu.addAction(label("Close tabs to the left"));
        auto *right = menu.addAction(label("Close tabs to the right"));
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
            const auto name = QInputDialog::getText(this, label("Rename tab"), label("Tab name"),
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
    QVariantAnimation hoverFade;
    qreal hoverProgress = 1.;
    int hoverTab = -1;
    int previousHover = -1;
    int middleTab = -1;
    int dropTab = -1;
    int hiddenTabs = 0;
    static constexpr int overflowSpace = 52 + 4;
    static constexpr int closeReserve = 32 + 3;
    static constexpr int minimumTabWidth = 90;
    QList<int> tabWidths;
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

    bool dense() const { return compactWidth || count() > 5; }

    int textOffset() const
    {
        // Seven tabs still fit in a standard 1100-pixel window.
        return dense() ? 26 : 34;
    }

    QFont titleFont(int index) const
    {
        auto result = font();
        if (index == currentIndex())
            result.setWeight(QFont::DemiBold);
        return result;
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
        close->setAccessibleName(label("Close tab"));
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

    QUrl tabLocation(int index) const
    {
        if (!native || index < 0 || index >= native->count())
            return {};
        const auto path = native->tabToolTip(index);
        if (!path.isEmpty())
            return path.startsWith(QLatin1Char('/')) ? QUrl::fromLocalFile(path) : QUrl(path);

        // Dolphin defers tab tooltips while its own tab bar is hidden. Resolve
        // the initial URL once per page until the first native URL change.
        auto *page = native->widget(index);
        static const auto viewUrl = symbol<QUrl (*)(const void *)>("_ZNK11DolphinView3urlEv");
        if (!page || !viewUrl)
            return {};
        auto location = page->property("dolphinInitialTabUrl").toUrl();
        if (location.isEmpty()) {
            QWidget *candidate = nullptr;
            for (auto *view : page->findChildren<QWidget *>()) {
                if (!view->inherits("DolphinView"))
                    continue;
                candidate = view;
                if (!view->isHidden())
                    break;
            }
            if (candidate) {
                location = viewUrl(candidate);
                if (!location.isEmpty())
                    page->setProperty("dolphinInitialTabUrl", location);
            }
        }
        return location;
    }

    QString displayName(int index, const QUrl &url) const
    {
        const auto name = native->tabText(index);
        if (url.isLocalFile() && url.toLocalFile() == QDir::homePath() &&
            name.compare(label("Home"), Qt::CaseInsensitive) == 0)
            return label("Home");
        auto title = name;
        if (url.scheme() != QLatin1String("filenamesearch") ||
            !title.remove(QLatin1Char('&')).startsWith(label("Search")))
            return name;
        const auto base = native->widget(index)->property("dolphinSearchBase").toUrl();
        if (!base.isLocalFile())
            return name;
        const auto folder = QDir::cleanPath(base.toLocalFile());
        if (folder == QDir::homePath())
            return label("Home");
        return QFileInfo(folder).fileName().replace(QLatin1Char('&'), QStringLiteral("&&"));
    }

    QIcon displayIcon(int index, const QUrl &url)
    {
        if (url == dolphinComputerUrl())
            return dolphinSidebarComputerIcon();
        const auto special = dolphinLocationIcon(url.scheme() == QLatin1String("filenamesearch")
            ? native->widget(index)->property("dolphinSearchBase").toUrl() : url);
        if (!special.isNull())
            return special;
        const auto icon = native->tabIcon(index);
        if (!icon.isNull())
            return icon;
        static const QIcon folder = QIcon::fromTheme(QStringLiteral("folder"));
        static const auto iconFor = symbol<QString (*)(const QUrl &)>("_ZN3KIO14iconNameForUrlERK4QUrl");
        if (!iconFor || !url.isLocalFile())
            return folder;
        const auto path = url.toLocalFile();
        if (const auto *stored = locationIcons.object(path))
            return *stored;
        const auto resolved = QIcon::fromTheme(iconFor(url), folder);
        locationIcons.insert(path, new QIcon(resolved));
        return resolved;
    }

    bool isComputerTab(int index) const
    {
        return tabLocation(index) == dolphinComputerUrl();
    }

    void updateCloseButtons()
    {
        const int hovered = tabAt(mapFromGlobal(QCursor::pos()));
        if (hovered != hoverTab) {
            hoverFade.stop();
            previousHover = hoverTab;
            hoverTab = hovered;
            const int duration = style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, this);
            if (duration > 0 && isVisible() && !movingTab) {
                hoverFade.setDuration(qMin(duration, 140));
                hoverProgress = 0.;
                hoverFade.start();
            } else {
                hoverProgress = 1.;
            }
        }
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
