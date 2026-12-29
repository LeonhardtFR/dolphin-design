#include "dolphin-tab-tools.h"

class DolphinHeaderTabs : public QTabBar
{
public:
    DolphinHeaderTabs(QWidget *parent, QTabWidget *pages, std::function<void(const QUrl &)> open,
                      std::function<void()> changed)
        : QTabBar(parent), native(pages), openFolder(std::move(open)), refresh(std::move(changed)),
          activateOnDrop(this)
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
        tabArrival.setObjectName(QStringLiteral("DolphinTabArrival"));
        activation.setObjectName(QStringLiteral("DolphinTabActivation"));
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

    void sync(int budget, bool compact, const QUrl &activeLocation)
    {
        if (!native)
            return;
        bool geometryChanged = compactWidth != compact;
        compactWidth = compact;
        const QSignalBlocker blocker(this);
        QList<QPointer<QWidget>> pages;
        int incoming = -1;
        for (int i = 0; i < native->count(); ++i) {
            auto *page = native->widget(i);
            pages.append(page);
            if (!knownPages.isEmpty() && count() < native->count() && !knownPages.contains(page))
                incoming = i;
        }
        if (pages.size() < knownPages.size() && !movingTab && dolphinMotionEnabled(this)) {
            for (int i = 0; i < knownPages.size() && i < count(); ++i) {
                if (!pages.contains(knownPages.at(i)) && isTabVisible(i)) {
                    depart(i);
                    break;
                }
            }
        }
        knownPages = pages;
        while (count() > native->count())
            removeTab(count() - 1);
        QList<QUrl> locations;
        for (int i = 0; i < native->count(); ++i)
            locations.append(i == native->currentIndex() && !activeLocation.isEmpty() ? activeLocation : tabLocation(i));
        state.visit(activeLocation);
        state.sync(native, locations);
        for (int i = 0; i < native->count(); ++i) {
            const auto &location = locations.at(i);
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
            auto tooltip = location == dolphinComputerUrl() ? label("This PC") :
                location.toDisplayString(QUrl::PreferLocalFile | QUrl::RemovePassword);
            const auto group = groupAt(i);
            QStringList details;
            if (isPinned(i))
                details.append(label("Pinned tab"));
            if (!group.isEmpty())
                details.append(label("Group: %1").arg(group));
            const auto description = details.join(QStringLiteral(" · "));
            if (!description.isEmpty())
                tooltip += QLatin1Char('\n') + description;
            const auto accessible = description.isEmpty() ? visibleTitle(i) : visibleTitle(i) + QStringLiteral(", ") + description;
            if (accessibleTabName(i) != accessible)
                setAccessibleTabName(i, accessible);
            if (tabToolTip(i) != tooltip)
                setTabToolTip(i, tooltip);
            if (!tabButton(i, QTabBar::RightSide))
                addCloseButton(i);
            syncTabButton(i);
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
        // The tab switcher also provides access to groups and recent folders.
        const bool showMenu = designFlag("tabs") || designFlag("recents");
        if (showMenu)
            budget = qMax(minimumTabWidth, budget - overflowSpace);
        const bool overflow = !showMenu && total > budget && (count() > 2 || (count() == 2 && budget < 2 * minimumTabWidth));
        const int available = qMax(minimumTabWidth, budget - (overflow ? overflowSpace : 0));
        if (total > budget) {
            const int limit = count() == 1 || available < 2 * minimumTabWidth ? available : available / 2;
            for (int &width : widths)
                width = qMin(width, limit);
        }
        int used = widths.at(current);
        QList<bool> visible(count(), false);
        visible[current] = true;
        hiddenTabs = count() - 1;
        const auto fit = [&](int index) {
            if (index >= 0 && index < count() && !visible.at(index) && widths.at(index) + used <= available) {
                visible[index] = true;
                used += widths.at(index);
                --hiddenTabs;
            }
        };
        // Always retain the active page. Pinned pages have first choice
        // of any remaining room, then neighbours of the active page.
        for (int i = 0; i < count(); ++i)
            if (isPinned(i))
                fit(i);
        for (int delta = 1; delta < count(); ++delta) {
            fit(current - delta);
            fit(current + delta);
        }
        const auto expand = [&](int index) {
            const int extra = qMin(natural.at(index) - widths.at(index), available - used);
            widths[index] += extra;
            used += extra;
        };
        expand(current);
        for (int i = 0; i < count() && used < available; ++i)
            if (visible.at(i))
                expand(i);
        if (occupiedWidth != used || tabWidths != widths) {
            occupiedWidth = used;
            tabWidths = std::move(widths);
            geometryChanged = true;
        }
        for (int i = 0; i < count(); ++i) {
            if (isTabVisible(i) != visible.at(i)) {
                setTabVisible(i, visible.at(i));
                geometryChanged = true;
            }
        }
        if (geometryChanged)
            updateGeometry();
        if (incoming >= 0 && isTabVisible(incoming) && !movingTab) {
            arriving = pages.at(incoming);
            tabArrival.move(0., false);
            tabArrival.move(1.);
        }
        if (activePage != pages.at(current)) {
            const bool switched = activePage && !movingTab;
            activePage = pages.at(current);
            activation.move(0., false);
            activation.move(1., switched);
        }
        updateCloseButtons();
    }

    int preferredHeight() const
    {
        return designSlim(this) ? qMax(32, fontMetrics().height() + 10) : qMax(39, fontMetrics().height() + 17);
    }

    void configureMenuButton(QToolButton *button) const
    {
        const auto description = hiddenTabs ? label("All tabs (%1 hidden)").arg(hiddenTabs)
            : designFlag("recents") ? label("Tabs and recent folders") : label("All tabs");
        const auto text = hiddenTabs ? QStringLiteral("+%1").arg(hiddenTabs) : QString();
        const auto style = hiddenTabs ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly;
        if (button->text() != text)
            button->setText(text);
        if (button->toolButtonStyle() != style)
            button->setToolButtonStyle(style);
        if (button->accessibleName() != description) {
            button->setAccessibleName(description);
            button->setToolTip(description);
        }
        button->setVisible(hiddenTabs || designFlag("tabs") || designFlag("recents"));
    }

    QAction *fillMenu(QMenu *menu)
    {
        if (!native)
            return nullptr;
        // The switcher is reused. QMenu::clear removes but does not destroy
        // submenus, whose actions may retain paths from a cleared history.
        for (auto *submenu : menu->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly))
            delete submenu;
        if (designFlag("recents"))
            addRecentFolders(menu);
        const auto groups = groupNames();
        QAction *current = nullptr;
        auto section = [&](const QString &group) {
            bool first = true;
            for (int i = 0; i < count(); ++i) {
                if (groupAt(i) != group)
                    continue;
                if (first) {
                    if (group.isEmpty())
                        menu->addSection(groups.isEmpty() ? label("Open tabs") : label("Other tabs"));
                    else
                        menu->addSection(groupIcon(group), menuText(group));
                    first = false;
                }
                const QPointer<QWidget> page = native->widget(i);
                auto *action = menu->addAction(isPinned(i) ? pinIcon() : tabIcon(i), tabText(i));
                action->setToolTip(tabToolTip(i));
                if (i == native->currentIndex()) {
                    action->setCheckable(true);
                    action->setChecked(true);
                    auto font = menu->font();
                    font.setWeight(QFont::DemiBold);
                    action->setFont(font);
                    current = action;
                }
                connect(action, &QAction::triggered, this, [this, page] {
                    if (native && page && native->indexOf(page) >= 0) {
                        native->setCurrentWidget(page);
                        refresh();
                    }
                });
            }
        };
        for (const auto &group : groups)
            section(group);
        section(QString());
        if (designFlag("tabs") && native->currentWidget()) {
            menu->addSeparator();
            addTabTools(menu, native->currentWidget());
        }
        return current;
    }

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
            if (arriving && knownPages.value(index) == arriving && tabArrival.value() < 1.) {
                painter.translate((rtl ? -10. : 10.) * (1. - tabArrival.value()), 0);
                painter.setOpacity(.3 + .7 * tabArrival.value());
            }
            const auto hover = index == hoverTab ? hoverProgress : index == previousHover ? 1. - hoverProgress : 0.;
            if (active) {
                const auto fill = dolphinMixColor(colors.base().color(), dolphinActiveTabColor(colors),
                                                 .32 + .68 * activation.value());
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
            const auto glyph = QStyle::visualRect(layoutDirection(), frame, icon);
            tabIcon(index).paint(&painter, glyph);
            const auto group = groupAt(index);
            if (!group.isEmpty()) {
                painter.setPen(QPen(active ? colors.window() : colors.base(), 1.3));
                painter.setBrush(groupColor(group));
                painter.drawEllipse(QPointF(rtl ? glyph.left() + 1 : glyph.right() - 1, glyph.bottom() - 1), 3.5, 3.5);
            }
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
            painter.setPen(active ? colors.windowText().color()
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
            if (index >= 0 && index == middleTab && !isPinned(index))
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
        const QPointer<QWidget> page = native->widget(index);
        QMenu menu(this);
        auto *add = menu.addAction(label("New tab"));
        auto *detach = menu.addAction(label("Detach tab"));
        menu.addSeparator();
        if (designFlag("tabs"))
            addTabTools(&menu, page);
        auto *rename = menu.addAction(label("Rename tab…"));
        menu.addSeparator();
        auto *close = menu.addAction(label("Close tab"));
        auto *others = menu.addAction(label("Close other tabs"));
        auto *left = menu.addAction(label("Close tabs to the left"));
        auto *right = menu.addAction(label("Close tabs to the right"));
        close->setEnabled(!isPinned(index));
        bool before = false, after = false;
        for (int i = 0; i < count(); ++i) {
            before |= i < index && !isPinned(i);
            after |= i > index && !isPinned(i);
        }
        others->setEnabled(before || after);
        left->setEnabled(before);
        right->setEnabled(after);
        const auto *chosen = menu.exec(event->globalPos());
        const int at = native && page ? native->indexOf(page) : -1;
        if (!chosen || at < 0)
            return;
        if (chosen == add) {
            signalNative("openNewActivatedTab", at);
        } else if (chosen == detach) {
            signalNative("tabDetachRequested", at);
        } else if (chosen == rename) {
            bool ok = false;
            const auto name = QInputDialog::getText(this, label("Rename tab"), label("Tab name"),
                                                    QLineEdit::Normal, tabText(at), &ok);
            const int target = native && page ? native->indexOf(page) : -1;
            if (ok && target >= 0)
                QMetaObject::invokeMethod(native->tabBar(), "tabRenamed", Qt::DirectConnection,
                                          Q_ARG(int, target), Q_ARG(QString, name));
        } else if (chosen == close && !isPinned(at)) {
            Q_EMIT tabCloseRequested(at);
        } else if (chosen == others || chosen == left || chosen == right) {
            for (int i = native->count() - 1; native && i >= 0; --i) {
                if (!isPinned(i) && ((chosen == others && i != at) || (chosen == left && i < at) || (chosen == right && i > at)))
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
    DolphinTabState state;
    const std::function<void(const QUrl &)> openFolder;
    const std::function<void()> refresh;
    QTimer activateOnDrop;
    QList<QPointer<QWidget>> knownPages;
    QPointer<QWidget> arriving, activePage;
    DolphinTransition activation{this, 160, [this](qreal) { update(); }};
    DolphinTransition tabArrival{this, 160, [this](qreal) { update(); }};

    // The native page is already closed. Keep only a temporary
    // elided caption, with no tab contents, focus or mouse interaction.
    void depart(int index)
    {
        const auto bounds = tabRect(index).intersected(rect());
        if (bounds.isEmpty())
            return;
        auto *ghost = new QLabel(parentWidget());
        ghost->setObjectName(QStringLiteral("DolphinClosingTab"));
        ghost->setAttribute(Qt::WA_TransparentForMouseEvents);
        ghost->setTextFormat(Qt::PlainText);
        ghost->setAutoFillBackground(true);
        ghost->setMargin(8);
        ghost->setText(fontMetrics().elidedText(visibleTitle(index), Qt::ElideRight, qMax(0, bounds.width() - 18)));
        const auto origin = mapToParent(bounds.topLeft());
        ghost->setGeometry(QRect(origin, bounds.size()));
        auto *fade = new QGraphicsOpacityEffect(ghost);
        ghost->setGraphicsEffect(fade);
        ghost->show();
        auto *dismiss = new DolphinTransition(ghost, 160, [ghost, fade, origin](qreal value) {
            fade->setOpacity(.85 * (1. - value));
            ghost->move(origin + QPoint(qRound((ghost->isRightToLeft() ? 12 : -12) * value), 0));
        });
        connect(dismiss, &QVariantAnimation::finished, ghost, &QObject::deleteLater);
        dismiss->move(1.);
        if (dismiss->state() != QAbstractAnimation::Running)
            ghost->deleteLater();
    }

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

    bool isPinned(int i) const
    {
        return native && DolphinTabState::pinned(native->widget(i));
    }

    QString groupAt(int i) const
    {
        return native ? DolphinTabState::group(native->widget(i)) : QString();
    }

    QStringList groupNames() const
    {
        QStringList groups;
        for (int i = 0; native && i < native->count(); ++i) {
            const auto group = groupAt(i);
            if (!group.isEmpty() && !groups.contains(group))
                groups.append(group);
        }
        return groups;
    }

    static QString menuText(QString text)
    {
        return text.replace(QLatin1Char('&'), QStringLiteral("&&"));
    }

    static QIcon pinIcon()
    {
        return QIcon::fromTheme(QStringLiteral("pin-symbolic"),
                                QIcon::fromTheme(QStringLiteral("bookmark-symbolic")));
    }

    static QColor groupColor(const QString &name)
    {
        // Stable in every window and across launches, including Qt hash re-seeding.
        unsigned hue = 0;
        for (const auto letter : name)
            hue = (hue * 31 + letter.unicode()) % 360;
        const bool dark = qApp->palette().base().color().lightness() < 128;
        return QColor::fromHsl(int(hue), dark ? 165 : 174, dark ? 172 : 92);
    }

    QIcon groupIcon(const QString &name) const
    {
        const qreal scale = devicePixelRatioF();
        QPixmap icon(qRound(16 * scale), qRound(16 * scale));
        icon.setDevicePixelRatio(scale);
        icon.fill(Qt::transparent);
        QPainter p(&icon);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(groupColor(name));
        p.drawEllipse(QRectF(3, 3, 10, 10));
        p.end();
        return QIcon(icon);
    }

    void syncTabButton(int i)
    {
        auto *button = closeButton(i);
        const bool pin = isPinned(i);
        if (!button || button->property("designUnpin").toBool() == pin)
            return;
        button->setProperty("designUnpin", pin);
        button->setIcon(pin ? pinIcon() : QIcon::fromTheme(QStringLiteral("window-close-symbolic")));
        button->setAccessibleName(pin ? label("Unpin tab") : label("Close tab"));
        button->setToolTip(button->accessibleName());
    }

    void togglePin(QWidget *page)
    {
        const int from = native && page ? native->indexOf(page) : -1;
        if (from < 0)
            return;
        int target = 0;
        for (int i = 0; i < native->count(); ++i)
            if (i != from && isPinned(i))
                ++target;
        page->setProperty("designTabPinned", !isPinned(from));
        if (target != from)
            native->tabBar()->moveTab(from, target);
        refresh();
    }

    void arrangeTabs()
    {
        if (!native)
            return;
        auto groups = groupNames();
        groups.append(QString());
        QList<QPointer<QWidget>> order;
        for (const bool pin : {true, false})
            for (const auto &name : std::as_const(groups))
                for (int i = 0; i < native->count(); ++i)
                    if (isPinned(i) == pin && groupAt(i) == name)
                        order.append(native->widget(i));
        for (int i = 0; native && i < order.size(); ++i) {
            const int from = order.at(i) ? native->indexOf(order.at(i)) : -1;
            if (from >= 0 && from != i && i < native->count())
                native->tabBar()->moveTab(from, i);
        }
        refresh();
    }

    void changeGroup(const QString &oldName, const QString &name)
    {
        for (int i = 0; native && i < native->count(); ++i)
            if (groupAt(i) == oldName)
                native->widget(i)->setProperty("designTabGroup", name);
        refresh();
    }

    void editGroup(const QPointer<QWidget> &page, const QString &oldName)
    {
        const bool create = oldName.isEmpty();
        const auto title = create ? label("New tab group") : label("Rename group");
        bool ok = false;
        const auto text = QInputDialog::getText(this, title, label("Group name"),
                                                QLineEdit::Normal, oldName, &ok).simplified();
        if (!ok || !native || !page || native->indexOf(page) < 0 || text == oldName)
            return;
        if (text.isEmpty() || text.size() > 48 || groupNames().contains(text)) {
            QMessageBox::information(this, title, label("Choose a unique name between 1 and 48 characters."));
            return;
        }
        if (create) {
            page->setProperty("designTabGroup", text);
            arrangeTabs();
        } else {
            changeGroup(oldName, text);
        }
    }

    void addTabTools(QMenu *menu, const QPointer<QWidget> &page)
    {
        const bool pin = DolphinTabState::pinned(page);
        auto *toggle = menu->addAction(pinIcon(), pin ? label("Unpin tab") : label("Pin tab"));
        toggle->setObjectName(QStringLiteral("DolphinToggleTabPin"));
        connect(toggle, &QAction::triggered, this, [this, page] { togglePin(page); });
        auto *group = menu->addMenu(QIcon::fromTheme(QStringLiteral("view-group-symbolic")), label("Tab group"));
        group->setObjectName(QStringLiteral("DolphinTabGroups"));
        auto *create = group->addAction(QIcon::fromTheme(QStringLiteral("list-add-symbolic")), label("New group…"));
        connect(create, &QAction::triggered, this, [this, page] { editGroup(page, QString()); });
        const auto origin = DolphinTabState::group(page);
        const auto groups = groupNames();
        if (groups.isEmpty())
            return;
        group->addSeparator();
        for (const auto &name : groups) {
            auto *action = group->addAction(groupIcon(name), menuText(name));
            action->setCheckable(true);
            action->setChecked(name == origin);
            connect(action, &QAction::triggered, this, [this, page, name] {
                if (page && native && native->indexOf(page) >= 0) {
                    page->setProperty("designTabGroup", name);
                    arrangeTabs();
                }
            });
        }
        if (!origin.isEmpty()) {
            group->addSeparator();
            connect(group->addAction(label("Remove tab from group")), &QAction::triggered, this, [this, page] {
                if (page && native && native->indexOf(page) >= 0) {
                    page->setProperty("designTabGroup", QString());
                    refresh();
                }
            });
            connect(group->addAction(label("Rename group…")), &QAction::triggered, this,
                    [this, page, origin] { editGroup(page, origin); });
            connect(group->addAction(label("Ungroup tabs")), &QAction::triggered, this,
                    [this, origin] { changeGroup(origin, QString()); });
        }
        group->addSeparator();
        connect(group->addAction(label("Arrange tabs by group")), &QAction::triggered, this,
                [this] { arrangeTabs(); });
    }

    void addRecentFolders(QMenu *menu)
    {
        auto *history = menu->addMenu(QIcon::fromTheme(QStringLiteral("folder-open-recent-symbolic")),
                                      label("Recent folders"));
        history->setObjectName(QStringLiteral("DolphinRecentFolders"));
        history->setToolTipsVisible(true);
        const auto paths = state.recentFolders();
        for (const auto &path : paths) {
            if (!QDir::isAbsolutePath(path))
                continue;
            const auto url = QUrl::fromLocalFile(path);
            auto icon = dolphinLocationIcon(url);
            if (icon.isNull())
                icon = QIcon::fromTheme(QStringLiteral("folder"));
            const auto text = path == QDir::homePath() ? label("Home") : path;
            auto *action = history->addAction(icon, menuText(fontMetrics().elidedText(text, Qt::ElideMiddle, 380)));
            action->setToolTip(path);
            connect(action, &QAction::triggered, this, [this, url] { openFolder(url); });
        }
        if (history->isEmpty()) {
            history->addAction(label("No recent folders"))->setEnabled(false);
        } else {
            history->addSeparator();
            auto *clear = history->addAction(label("Clear folder history"));
            clear->setObjectName(QStringLiteral("DolphinClearHistory"));
            connect(clear, &QAction::triggered, this, [this] { state.clearHistory(); });
        }
    }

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
                    if (isPinned(i))
                        togglePin(native->widget(i));
                    else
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
        if (url == dolphinComputerUrl() && (name == QStringLiteral("Ce PC") || name.isEmpty()))
            return label("This PC");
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
            if (duration > 0 && dolphinMotionEnabled(this) && !movingTab) {
                hoverFade.setDuration(dolphinDuration(140));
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
                    const bool reveal = isTabVisible(i) && (i == currentIndex() || i == hovered || isPinned(i) || close->hasFocus());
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
