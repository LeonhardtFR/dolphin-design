#include "dolphin-tab-tools.h"
#include "dolphin-tab-workspaces.h"

class DolphinHeaderTabs : public QTabBar
{
public:
    DolphinHeaderTabs(QWidget *parent, QTabWidget *pages, std::function<void(const QUrl &)> open,
                      std::function<void()> changed, std::function<void(const QUrl &)> openInNewTab)
        : QTabBar(parent), native(pages), openFolder(std::move(open)), refresh(std::move(changed)),
          activateOnDrop(this), openTab(std::move(openInNewTab))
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
        peekTimer.setSingleShot(true);
        peekTimer.setInterval(410);
        connect(&peekTimer, &QTimer::timeout, this, [this] { showPreview(); });
        connect(native, &QTabWidget::currentChanged, this, [this](int index) {
            dismissPreview();
            if (!restoringWorkspace && native && index >= 0 && native->widget(index) != activePage &&
                DolphinTabState::folded(native->widget(index)))
                setGroupProperty(groupAt(index), "designTabFolded", false);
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

    ~DolphinHeaderTabs() override { dismissPreview(); }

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
        if (pages.size() < knownPages.size() && !movingTab && designFlag("fxTabs") && dolphinMotionEnabled(this)) {
            for (int i = 0; i < knownPages.size() && i < count(); ++i) {
                if (!pages.contains(knownPages.at(i)) && isTabVisible(i)) {
                    depart(i);
                    break;
                }
            }
        }
        if (knownPages != pages)
            dismissPreview();
        knownPages = pages;
        while (count() > native->count())
            removeTab(count() - 1);
        QList<QUrl> locations;
        for (int i = 0; i < native->count(); ++i)
            locations.append(i == native->currentIndex() && !activeLocation.isEmpty() ? activeLocation : tabLocation(i));
        state.visit(activeLocation);
        state.sync(native, locations);
        rebuildGroups(native->currentIndex());
        for (int i = 0; i < native->count(); ++i) {
            const auto &location = locations.at(i);
            if (i == native->currentIndex() && !location.isEmpty() &&
                native->widget(i)->property("dolphinInitialTabUrl").toUrl() != location)
                native->widget(i)->setProperty("dolphinInitialTabUrl", location);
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
        // Reserve the selected caption width even on inactive tabs. A change
        // in font weight must not shift the neighbouring tabs or the + button.
        const QFontMetrics selectedMetrics(titleFont(current));
        const auto regularMetrics = fontMetrics();
        int total = 0;
        for (int i = 0; i < count(); ++i) {
            const auto caption = visibleTitle(i);
            const int title = qMax(regularMetrics.horizontalAdvance(caption), selectedMetrics.horizontalAdvance(caption));
            const int badge = badgeWidth(i);
            natural.append(folded(i) ? qMax(minimumTabWidth, badge + 2) :
                qMax(minimumTabWidth, textOffset() + title + closeReserve + 2) + badge);
            widths.append(qMin(natural.last(), readable + badge));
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
            if (index >= 0 && index < count() && !visible.at(index) &&
                (!folded(index) || isGroupHead(index)) && widths.at(index) + used <= available) {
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
        for (int i = 0; i < count(); ++i)
            if (isGroupHead(i))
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
            tabArrival.move(1., designFlag("fxTabs"));
        }
        if (activePage != pages.at(current)) {
            const bool switched = activePage && !movingTab && !paintedSurface.isEmpty();
            // A second opening may interrupt the first slide. Resume at the
            // last displayed position, not at either tab's nominal position.
            slideFrom = paintedSurface;
            activePage = pages.at(current);
            activation.move(0., false);
            activation.move(1., switched && designFlag("fxTabs"));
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
                        revealPage(page);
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

    void addWorkspaces(QMenu *menu)
    {
        if (!openTab || !designFlag("tabs"))
            return;
        auto *spaces = menu->addMenu(QIcon::fromTheme(QStringLiteral("view-grid-symbolic")), label("Workspaces"));
        spaces->setObjectName(QStringLiteral("DolphinWorkspaces"));
        connect(spaces, &QMenu::aboutToShow, this, [this, spaces] {
            spaces->clear();
            for (auto *child : spaces->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly))
                child->deleteLater();
            fillWorkspaces(spaces);
        });
    }

private:
    void fillWorkspaces(QMenu *spaces)
    {
        auto *save = spaces->addAction(QIcon::fromTheme(QStringLiteral("document-save-symbolic")), label("Save tabs…"));
        save->setObjectName(QStringLiteral("DolphinWorkspaceSave"));
        connect(save, &QAction::triggered, this, [this] { saveWorkspace(); });
        const auto all = DolphinTabWorkspaces::read();
        if (all.isEmpty())
            return;
        spaces->setToolTipsVisible(true);
        spaces->addSeparator();
        auto *remove = new QMenu(label("Remove a workspace"), spaces);
        for (auto it = all.constBegin(); it != all.constEnd(); ++it) {
            const auto name = it.key();
            const auto previous = it.value();
            const auto data = previous.toObject();
            const auto title = menuText(fontMetrics().elidedText(name, Qt::ElideRight, 305));
            auto *action = spaces->addAction(title);
            action->setToolTip(label("Open as additional tabs"));
            action->setEnabled(DolphinTabWorkspaces::valid(data));
            connect(action, &QAction::triggered, this, [this, data] { restoreWorkspace(data); });
            connect(remove->addAction(title), &QAction::triggered, this, [this, previous, name] {
                if (QMessageBox::question(this, label("Workspaces"), label("Remove this workspace?"),
                                          QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes &&
                    !DolphinTabWorkspaces::store(name, {}, previous))
                    QMessageBox::warning(this, label("Workspaces"), label("Could not save your workspaces."));
            });
        }
        spaces->addSeparator();
        spaces->addMenu(remove);
    }

    void saveWorkspace()
    {
        if (!native)
            return;
        QList<QUrl> locations;
        for (int i = 0; i < native->count(); ++i)
            locations.append(liveTabLocation(i));
        const auto space = DolphinTabWorkspaces::capture(native, locations);
        if (space.isEmpty()) {
            QMessageBox::information(this, label("Workspaces"), label("Save between 1 and 64 local tabs."));
            return;
        }
        bool ok = false;
        const auto name = QInputDialog::getText(this, label("Save tabs…"),
            label("Workspace name (only local folders and This PC are saved)"),
            QLineEdit::Normal, QString(), &ok).simplified();
        if (!ok || name.isEmpty())
            return;
        if (name.size() > 48) {
            QMessageBox::information(this, label("Workspaces"), label("Choose a unique name between 1 and 48 characters."));
            return;
        }
        const auto previous = DolphinTabWorkspaces::read().value(name);
        if (!previous.isUndefined() && QMessageBox::question(this, label("Workspaces"), label("Replace this workspace?"),
                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        if (!DolphinTabWorkspaces::store(name, space, previous))
            QMessageBox::warning(this, label("Workspaces"), label("Could not save your workspaces."));
    }

    void restoreWorkspace(const QJsonObject &space)
    {
        // Append to the current session. Never close another tab or apply a
        // saved mark to an old page if Dolphin declines a request.
        if (!native || !openTab || !DolphinTabWorkspaces::valid(space))
            return;
        // Opening and repositioning the saved pages emits currentChanged.
        // A restore is not a request to expand the saved active group.
        const QScopedValueRollback guard(restoringWorkspace, true);
        const auto rows = space.value("tabs").toArray();
        const int active = space.value("current").toInt();
        QPointer<QWidget> first, selected;
        QStringList used = groupNames();
        QHash<QString, QString> names;
        int opened = 0;
        for (int i = 0; native && i < rows.size(); ++i) {
            const auto row = rows.at(i).toObject();
            const auto url = DolphinTabWorkspaces::location(row);
            if (url == dolphinComputerUrl() ? !QDir().mkpath(url.toLocalFile()) : !QFileInfo(url.toLocalFile()).isDir())
                continue;
            QSet<QWidget *> old;
            for (int j = 0; j < native->count(); ++j)
                old.insert(native->widget(j));
            openTab(url);
            if (!native || native->count() != old.size() + 1)
                continue;
            int pos = 0;
            while (pos < native->count() && old.contains(native->widget(pos)))
                ++pos;
            QPointer<QWidget> page = native->widget(pos);
            if (!page)
                continue;
            ++opened;
            if (!first)
                first = page;
            if (i == active)
                selected = page;
            auto group = row.value("group").toString();
            if (!group.isEmpty() && !names.contains(group)) {
                auto unique = group;
                for (int n = 2; used.contains(unique); ++n)
                    unique = group.left(38) + QStringLiteral(" (%1)").arg(n);
                names.insert(group, unique);
                used.append(unique);
            }
            page->setProperty("designTabPinned", row.value("pin").toBool());
            page->setProperty("designTabGroup", names.value(group));
            page->setProperty("designTabColor", row.value("color").toInt(-1));
            page->setProperty("designTabFolded", row.value("fold").toBool());
            if (pos != native->count() - 1)
                native->tabBar()->moveTab(pos, native->count() - 1);
        }
        if (native && first) {
            native->setCurrentWidget(selected ? selected : first);
            refresh();
        }
        if (native && opened < rows.size())
            QMessageBox::information(this, label("Workspaces"), label("Some folders could not be opened."));
    }

public:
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

    QRectF activeShape() const
    {
        // QTabBar can still have a temporary scroll offset in sync(), before
        // its parent layout grows and fitVisibleTabs() refits the new tab.
        const QRectF target(tabSurface(currentIndex(), true));
        if (activation.state() != QAbstractAnimation::Running)
            return target;
        const auto step = activation.value();
        return QRectF(slideFrom.topLeft() * (1. - step) + target.topLeft() * step,
                      slideFrom.size() * (1. - step) + target.size() * step);
    }

    void paintEvent(QPaintEvent *event) override
    {
        if (movingTab) {
            QTabBar::paintEvent(event);
            QPainter onTop(this);
            onTop.setRenderHint(QPainter::Antialiasing);
            const auto pos = mapFromGlobal(QCursor::pos());
            for (const auto &target : std::as_const(dragGroups))
                drawBadge(onTop, target.first, target.second, target.first.contains(pos));
            return;
        }
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        // QSS makes the tab strip transparent. Use the same application
        // palette as the toolbar tint, not the strip's transparent Window.
        const auto colors = qApp->palette();
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        const auto bounds = rect().intersected(parentWidget()->rect().translated(-pos()));
        if (currentIndex() >= 0 && !folded(currentIndex())) {
            painter.save();
            painter.setClipRect(bounds);
            const auto fill = dolphinActiveTabColor(colors);
            const bool keyboard = hasFocus() && property("dolphinKeyboardFocus").toBool();
            painter.setPen(keyboard ? colors.link().color() : dolphinMixColor(fill, colors.windowText().color(), .08));
            painter.setBrush(fill);
            paintedSurface = activeShape();
            painter.drawRoundedRect(paintedSurface.adjusted(.5, .5, -.5, keyboard ? -.5 : 11.), 10, 10);
            painter.restore();
        }
        for (int index = 0; index < count(); ++index) {
            if (!isTabVisible(index))
                continue;
            const auto badge = groupBadge(index);
            if (!badge.isEmpty()) {
                drawBadge(painter, badge, groupAt(index), index == hoverTab || (folded(index) && index == currentIndex()));
                if (folded(index))
                    continue;
            }
            const bool active = index == currentIndex();
            const auto frame = tabSurface(index, active).intersected(bounds);
            if (!event->region().intersects(frame))
                continue;
            painter.save();
            painter.setClipRect(frame);
            painter.setOpacity(arrivalOpacity(index));
            const auto hover = index == hoverTab ? hoverProgress : index == previousHover ? 1. - hoverProgress : 0.;
            if (!active && hover > 0) {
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

    void enterEvent(QEnterEvent *event) override
    {
        QTabBar::enterEvent(event);
        // A Wayland pointer may enter the strip without a subsequent move.
        trackPointer(event->position().toPoint(), QGuiApplication::mouseButtons());
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (pressedTab && event->buttons().testFlag(Qt::LeftButton) &&
            (event->position().toPoint() - dragStart).manhattanLength() >= QApplication::startDragDistance())
            movingTab = true;
        QTabBar::mouseMoveEvent(event);
        trackPointer(event->position().toPoint(), event->buttons());
    }

    void leaveEvent(QEvent *event) override
    {
        dismissPreview();
        QTabBar::leaveEvent(event);
        updateCloseButtons(-1);
    }

    bool event(QEvent *event) override
    {
        if (event->type() == QEvent::ToolTip && designFlag("tabs")) {
            event->accept();
            return true;
        }
        const bool interrupted = event->type() == QEvent::Hide || event->type() == QEvent::WindowDeactivate ||
                                 event->type() == QEvent::UngrabMouse;
        if (interrupted) {
            middlePage.clear();
            dismissPreview();
        }
        const bool handled = QTabBar::event(event);
        if (interrupted && (movingTab || pressedTab)) {
            pressedTab = false;
            movingTab = false;
            dragGroups.clear();
            draggedPage.clear();
            updateCloseButtons();
        }
        return handled;
    }

    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() == QEvent::Enter)
            dismissPreview();
        if (event->type() == QEvent::Enter || event->type() == QEvent::Leave)
            updateCloseButtons();
        return QTabBar::eventFilter(object, event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        dismissPreview();
        middlePage.clear();
        dragGroups.clear();
        draggedPage.clear();
        if (event->button() == Qt::MiddleButton) {
            const auto pos = event->position().toPoint();
            const int index = tabAt(pos);
            if (native && index >= 0 && !isPinned(index) && !groupTarget(index, pos))
                middlePage = native->widget(index);
            event->accept();
            return;
        }
        if (event->button() == Qt::LeftButton) {
            dragStart = event->position().toPoint();
            const int index = tabAt(dragStart);
            if (groupTarget(index, dragStart)) {
                const auto name = groupAt(index);
                setGroupProperty(name, "designTabFolded", !closedGroups.contains(name));
                event->accept();
                return;
            }
            pressedTab = index >= 0;
            if (pressedTab && native) {
                draggedPage = native->widget(index);
                for (int i = 0; i < count(); ++i) {
                    const auto badge = groupBadge(i);
                    if (!badge.isEmpty())
                        dragGroups.append({badge, groupAt(i)});
                }
            }
        }
        QTabBar::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::MiddleButton) {
            const auto pos = event->position().toPoint();
            const int index = tabAt(pos);
            const auto page = middlePage;
            middlePage.clear();
            event->accept();
            if (native && page && index >= 0 && isTabVisible(index) && native->widget(index) == page &&
                !groupTarget(index, pos) && !isPinned(index))
                Q_EMIT tabCloseRequested(index);
            return;
        }
        QString destination;
        const auto page = draggedPage;
        if (movingTab && page)
            for (const auto &target : std::as_const(dragGroups))
                if (target.first.contains(event->position().toPoint()))
                    destination = target.second;
        QTabBar::mouseReleaseEvent(event);
        if (event->button() == Qt::LeftButton) {
            dragGroups.clear();
            draggedPage.clear();
            if (!destination.isEmpty() && page)
                assignGroup(page, destination);
            pressedTab = false;
            movingTab = false;
            updateCloseButtons();
        }
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        const int index = tabAt(event->position().toPoint());
        if (groupTarget(index, event->position().toPoint()))
            return;
        if (event->button() == Qt::LeftButton && native && (index >= 0 || currentIndex() >= 0))
            signalNative("openNewActivatedTab", index < 0 ? currentIndex() : index);
    }

    void contextMenuEvent(QContextMenuEvent *event) override
    {
        dismissPreview();
        const int index = event->reason() == QContextMenuEvent::Keyboard ? currentIndex() : tabAt(event->pos());
        if (index < 0 || !native)
            return;
        const QPointer<QWidget> page = native->widget(index);
        QMenu menu(this);
        if (folded(index) || (event->reason() == QContextMenuEvent::Mouse && groupBadge(index).contains(event->pos()))) {
            const auto name = groupAt(index);
            menu.setObjectName(QStringLiteral("DolphinTabGroupMenu"));
            setGroupMenu(&menu, name);
            auto *renameGroup = menu.addAction(label("Rename group…"));
            auto *dissolve = menu.addAction(label("Ungroup tabs"));
            auto *choice = menu.exec(event->globalPos());
            if (choice == renameGroup)
                editGroup(page, name);
            else if (choice == dissolve)
                changeGroup(name, QString());
            return;
        }
        auto *add = menu.addAction(label("New tab"));
        auto *duplicate = menu.addAction(QIcon::fromTheme(QStringLiteral("edit-copy-symbolic")), label("Duplicate tab"));
        duplicate->setObjectName(QStringLiteral("DolphinDuplicateTab"));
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
            if (auto *button = parentWidget()->findChild<QToolButton *>(QStringLiteral("DolphinAddTab")))
                button->click();
            else
                signalNative("openNewActivatedTab", at);
        } else if (chosen == duplicate) {
            const auto url = liveTabLocation(at);
            if (!url.isEmpty() && openTab) {
                QSet<QWidget *> old;
                for (int i = 0; i < native->count(); ++i)
                    old.insert(native->widget(i));
                openTab(url);
                if (native && native->count() == old.size() + 1)
                    for (int i = 0; i < native->count(); ++i)
                        if (!old.contains(native->widget(i))) {
                            auto *copy = native->widget(i);
                            if (!DolphinTabState::group(page).isEmpty())
                                assignGroup(copy, DolphinTabState::group(page));
                            revealPage(copy);
                            break;
                        }
            }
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
        if (groupTarget(index, event->position().toPoint()) || isComputerTab(index)) {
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
        const auto pos = event->position().toPoint();
        const int index = tabAt(pos);
        if (native && event->mimeData()->hasUrls() && !groupTarget(index, pos) && !isComputerTab(index))
            QMetaObject::invokeMethod(native->tabBar(), "tabDropEvent", Qt::DirectConnection,
                                      Q_ARG(int, index), Q_ARG(QDropEvent *, event));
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
    DolphinTransition tabArrival{this, 160, [this](qreal) {
        const int index = arriving ? knownPages.indexOf(arriving) : -1;
        if (index >= 0 && index < count()) {
            // The close button is a child widget, outside the tab painter.
            if (auto *close = closeButton(index); close && !close->parentWidget()->testAttribute(Qt::WA_TransparentForMouseEvents))
                if (auto *effect = qobject_cast<QGraphicsOpacityEffect *>(close->graphicsEffect()))
                    effect->setOpacity(arrivalOpacity(index));
            update(tabRect(index));
        }
    }};

    qreal arrivalOpacity(int index) const
    {
        return arriving && knownPages.value(index) == arriving ? .3 + .7 * tabArrival.value() : 1.;
    }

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

    // Each named group has one clickable header. The representative of a
    // folded active group is always the current page, so hiding its siblings
    // never changes Dolphin's native tab, selection or navigation history.
    QHash<QString, int> groupHeads;
    QHash<QString, int> groupCounts;
    QHash<QString, int> groupColors;
    QSet<QString> closedGroups;
    bool restoringWorkspace = false;
    QList<QPair<QRect, QString>> dragGroups;
    QPointer<QWidget> draggedPage;
    const std::function<void(const QUrl &)> openTab;
    QRectF slideFrom;
    QRectF paintedSurface;
    QPointer<QFrame> preview;
    QTimer peekTimer;
    int previewTab = -1;
    DolphinHoverGuard hoverGuard{this, [this] { dismissPreview(); }};

    void rebuildGroups(int current)
    {
        groupHeads.clear();
        groupCounts.clear();
        groupColors.clear();
        closedGroups.clear();
        for (int i = 0; i < native->count(); ++i) {
            const auto group = groupAt(i);
            if (group.isEmpty())
                continue;
            const auto *page = native->widget(i);
            if (!groupHeads.contains(group)) {
                groupHeads.insert(group, i);
                groupColors.insert(group, DolphinTabState::color(page));
                if (DolphinTabState::folded(page))
                    closedGroups.insert(group);
            }
            ++groupCounts[group];
        }
        const auto group = groupAt(current);
        if (closedGroups.contains(group))
            groupHeads[group] = current;
    }

    bool isGroupHead(int index) const
    {
        const auto name = groupAt(index);
        return !name.isEmpty() && groupHeads.value(name, -1) == index;
    }

    bool folded(int index) const
    {
        return closedGroups.contains(groupAt(index));
    }

    // A group heading shares a QTabBar slot with a real page, but must
    // never close that page or turn its hidden folder into a drop target.
    bool groupTarget(int index, QPoint pos) const
    {
        return index >= 0 && (folded(index) || groupBadge(index).contains(pos));
    }

    QString groupTitle(const QString &name) const
    {
        return closedGroups.contains(name) ? name + QStringLiteral(" · %1").arg(groupCounts.value(name)) : name;
    }

    int badgeWidth(int index) const
    {
        if (!isGroupHead(index))
            return 0;
        const int requested = fontMetrics().horizontalAdvance(groupTitle(groupAt(index))) + 43;
        return qBound(55, requested, dense() ? 116 : 148);
    }

    QRect groupBadge(int index) const
    {
        if (index < 0 || !isTabVisible(index) || !isGroupHead(index))
            return {};
        const auto tab = tabRect(index);
        const int width = qMin(badgeWidth(index), tab.width() - (folded(index) ? 2 : minimumTabWidth));
        if (width < 44)
            return {};
        const int height = qMin(27, tab.height() - 6);
        const QRect badge(tab.left() + 1, tab.center().y() - height / 2, width - 4, height);
        return QStyle::visualRect(layoutDirection(), tab, badge);
    }

    QRect tabSurface(int index, bool active) const
    {
        auto body = tabRect(index);
        const auto badge = groupBadge(index);
        if (!badge.isEmpty() && !folded(index)) {
            if (isRightToLeft())
                body.setRight(badge.left() - 3);
            else
                body.setLeft(badge.right() + 3);
        }
        return body.adjusted(isRightToLeft() ? 4 : 0, active ? 0 : 2, isRightToLeft() ? 0 : -4, active ? 0 : -3);
    }

    void drawBadge(QPainter &painter, const QRect &badge, const QString &name, bool hovered)
    {
        if (badge.isEmpty())
            return;
        const auto colors = qApp->palette();
        const auto color = groupColor(name);
        painter.save();
        painter.setBrush(dolphinMixColor(colors.window().color(), color, hovered ? .35 : .2));
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(badge, 8, 8);
        const auto dot = QStyle::visualPos(layoutDirection(), badge, QPoint(badge.left() + 11, badge.center().y()));
        painter.setBrush(color);
        painter.drawEllipse(dot, 4, 4);
        painter.setPen(colors.windowText().color());
        const auto text = QStyle::visualRect(layoutDirection(), badge, badge.adjusted(20, 0, -19, 0));
        painter.drawText(text, Qt::AlignVCenter | Qt::AlignLeading,
                         fontMetrics().elidedText(groupTitle(name), Qt::ElideRight, text.width()));
        painter.setPen(QPen(colors.windowText().color(), 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const auto arrow = QStyle::visualPos(layoutDirection(), badge, QPoint(badge.right() - 11, badge.center().y()));
        dolphinChevron(painter, arrow, isRightToLeft(), closedGroups.contains(name) ? 0. : 1.);
        painter.restore();
    }

    void setGroupProperty(const QString &name, const char *key, QVariant value)
    {
        if (name.isEmpty())
            return;
        for (int i = 0; native && i < native->count(); ++i)
            if (groupAt(i) == name)
                native->widget(i)->setProperty(key, value);
        refresh();
    }

    void assignGroup(QWidget *page, const QString &name)
    {
        if (!native || !page || native->indexOf(page) < 0)
            return;
        page->setProperty("designTabGroup", name);
        page->setProperty("designTabColor", groupColors.value(name, -1));
        page->setProperty("designTabFolded", false);
        if (!name.isEmpty()) {
            setGroupProperty(name, "designTabFolded", false);
            arrangeTabs();
        } else {
            refresh();
        }
    }

    void revealPage(QWidget *page)
    {
        if (!native || !page || native->indexOf(page) < 0)
            return;
        if (DolphinTabState::folded(page))
            setGroupProperty(DolphinTabState::group(page), "designTabFolded", false);
        native->setCurrentWidget(page);
        refresh();
    }

    void setGroupMenu(QMenu *menu, const QString &name)
    {
        const bool closed = closedGroups.contains(name);
        auto *fold = menu->addAction((closed ? label("Expand %1") : label("Collapse %1")).arg(menuText(name)));
        fold->setObjectName(QStringLiteral("DolphinToggleTabGroup"));
        connect(fold, &QAction::triggered, this,
                [this, name, closed] { setGroupProperty(name, "designTabFolded", !closed); });
        auto *colors = menu->addMenu(groupIcon(name), label("Group color"));
        colors->setObjectName(QStringLiteral("DolphinTabColors"));
        const QStringList choices{label("Lavender"), label("Mint"), label("Amber"), label("Rose")};
        for (int i = 0; i < choices.size(); ++i) {
            auto *action = colors->addAction(dotIcon(paletteColor(i)), choices.at(i));
            action->setCheckable(true);
            action->setChecked(groupColors.value(name, -1) == i);
            connect(action, &QAction::triggered, this, [this, name, i] { setGroupProperty(name, "designTabColor", i); });
        }
    }

    static QColor paletteColor(int i)
    {
        static constexpr QRgb dark[] = {0xb39cff, 0x62d5a5, 0xf3be6f, 0xf791b6};
        static constexpr QRgb light[] = {0x805ac6, 0x188761, 0xb77015, 0xbe4271};
        return QColor::fromRgb(qApp->palette().base().color().lightness() < 128 ? dark[i] : light[i]);
    }

    void dismissPreview()
    {
        peekTimer.stop();
        previewTab = -1;
        if (preview) {
            preview->hide();
            preview->deleteLater();
            preview.clear();
        }
        hoverGuard.end();
    }

    void trackPointer(QPoint pos, Qt::MouseButtons buttons)
    {
        const int index = tabAt(pos);
        updateCloseButtons(index);
        if (!(buttons & Qt::MiddleButton))
            middlePage.clear();
        const auto *close = index >= 0 ? closeButton(index) : nullptr;
        if (buttons || !native || !designFlag("tabPeek") || !designFlag("tabs") || movingTab || pressedTab || index < 0 ||
            groupTarget(index, pos) || (close && close->rect().contains(close->mapFrom(this, pos)))) {
            dismissPreview();
            return;
        }
        if (index == previewTab)
            return;
        dismissPreview();
        previewTab = index;
        hoverGuard.begin();
        peekTimer.start();
    }

    void showPreview()
    {
        const int index = previewTab;
        if (!native || !isVisible() || index < 0 || !isTabVisible(index) || movingTab || folded(index) ||
            !native->widget(index) || qApp->activePopupWidget() || qApp->activeModalWidget()) {
            dismissPreview();
            return;
        }
        const auto location = tabLocation(index);
        auto *top = window();
        if (!top || top->width() < 188) {
            dismissPreview();
            return;
        }
        // A non-interactive child overlay stays inside this window even on
        // Wayland. Only cached cells are used, never a directory listing, file
        // read or preview job. Never query network, trash or search URLs.
        auto *panel = new QFrame(top);
        preview = panel;
        panel->setObjectName(QStringLiteral("DolphinTabPreview"));
        panel->setAttribute(Qt::WA_TransparentForMouseEvents);
        panel->setFocusPolicy(Qt::NoFocus);
        panel->setStyleSheet(QStringLiteral(
            "QFrame#DolphinTabPreview{background:palette(window);border:1px solid palette(mid);border-radius:11px;}"
            "QFrame#DolphinTabPreview QLabel{background:transparent;color:palette(window-text);border:none;padding:0;}"));
        auto *layout = new QVBoxLayout(panel);
        layout->setContentsMargins(14, 11, 14, 11);
        layout->setSpacing(8);
        const int width = qMin(284, top->width() - 12);
        auto *head = new QHBoxLayout;
        auto *glyph = new QLabel(panel);
        glyph->setPixmap(tabIcon(index).pixmap(QSize(20, 20), devicePixelRatioF()));
        head->addWidget(glyph);
        auto *title = new QLabel(panel);
        title->setTextFormat(Qt::PlainText);
        auto font = title->font();
        font.setWeight(QFont::DemiBold);
        title->setFont(font);
        title->setText(title->fontMetrics().elidedText(visibleTitle(index), Qt::ElideRight, width - 63));
        head->addWidget(title, 1);
        layout->addLayout(head);
        QString detail = tabToolTip(index).section(QLatin1Char('\n'), 0, 0);
        if (!DolphinTabState::localFolder(location).isEmpty() && location != dolphinComputerUrl()) {
            auto *page = native->widget(index);
            static const auto viewUrl = symbol<QUrl (*)(const void *)>("_ZNK11DolphinView3urlEv");
            static const auto itemCount = symbol<int (*)(const void *)>("_ZNK11DolphinView10itemsCountEv");
            static const auto value = symbol<QVariant (*)(const void *, const QByteArray &)>(
                "_ZNK15KItemListWidget5valueERK10QByteArray");
            for (auto *view : page->findChildren<QWidget *>()) {
                if (!viewUrl || !itemCount || !value || !view->inherits("DolphinView") ||
                    !viewUrl(view).matches(location, QUrl::StripTrailingSlash))
                    continue;
                const int n = itemCount(view);
                detail = n == 1 ? label("1 item") : label("%1 items").arg(n);
                if (n <= 0)
                    break;
                auto *icons = new QGridLayout;
                int shown = 0;
                for (auto *canvas : view->findChildren<QGraphicsView *>()) {
                    if (!canvas->scene())
                        continue;
                    for (auto *element : canvas->scene()->items()) {
                        auto *cell = qobject_cast<QGraphicsWidget *>(element->toGraphicsObject());
                        if (!cell || !cell->inherits("KFileItemListWidget") || !cell->isVisible())
                            continue;
                        const auto file = dolphinItemFile(cell);
                        if (file.isNull() || !file.url().isLocalFile())
                            continue;
                        const auto target = QSize(qMin(60, (width - 54) / 3), 38);
                        const auto physical = target * devicePixelRatioF();
                        auto pixmap = value(cell, QByteArrayLiteral("iconPixmap")).value<QPixmap>();
                        if (!pixmap.isNull()) {
                            pixmap = pixmap.scaled(physical, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                            pixmap.setDevicePixelRatio(devicePixelRatioF());
                        } else {
                            const auto color = designFolderColor(file.url());
                            const auto emblem=designFolderEmblem(file.url());
                            if ((color.isValid() || !emblem.isEmpty()) && file.isDir())
                                pixmap = designFolderPixmap(color, physical, devicePixelRatioF(),emblem);
                            else {
                                auto icon = value(cell, QByteArrayLiteral("iconName")).toString();
                                if (icon.isEmpty() || icon.contains(QLatin1Char('/')))
                                    icon = file.isDir() ? QStringLiteral("folder") : QStringLiteral("text-x-generic");
                                pixmap = designItemIcon(file,icon).pixmap(target, devicePixelRatioF());
                            }
                        }
                        auto *thumb = new QLabel(panel);
                        thumb->setObjectName(QStringLiteral("DolphinTabThumbnail"));
                        thumb->setPixmap(pixmap);
                        thumb->setAlignment(Qt::AlignCenter);
                        icons->addWidget(thumb, shown / 3, shown % 3);
                        if (++shown >= 6)
                            break;
                    }
                    if (shown)
                        break;
                }
                layout->addLayout(icons);
                break;
            }
        }
        auto *caption = new QLabel(panel);
        caption->setTextFormat(Qt::PlainText);
        caption->setText(caption->fontMetrics().elidedText(detail, Qt::ElideMiddle, width - 32));
        layout->addWidget(caption);
        const auto anchor = mapTo(top, tabRect(index).bottomLeft());
        panel->setFixedSize(width, layout->sizeHint().height() + 2);
        panel->move(qBound(6, anchor.x(), top->width() - width - 6), anchor.y() + 9);
        panel->raise();
        panel->show();
        if (dolphinMotionEnabled(this)) {
            auto *effect = new QGraphicsOpacityEffect(panel);
            panel->setGraphicsEffect(effect);
            const auto target = panel->pos();
            auto *reveal = new DolphinTransition(panel, 145, [panel, effect, target](qreal progress) {
                effect->setOpacity(progress);
                panel->move(target - QPoint(0, qRound((1. - progress) * 4.)));
            });
            reveal->move(0., false);
            reveal->move(1.);
        }
    }

    QVariantAnimation hoverFade;
    qreal hoverProgress = 1.;
    int hoverTab = -1;
    int previousHover = -1;
    QPointer<QWidget> middlePage;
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

    QColor groupColor(const QString &name) const
    {
        const int chosen = groupColors.value(name, -1);
        if (chosen >= 0 && chosen < 4)
            return paletteColor(chosen);
        // Stable in every window and across launches, including Qt hash re-seeding.
        unsigned hue = 0;
        for (const auto letter : name)
            hue = (hue * 31 + letter.unicode()) % 360;
        const bool dark = qApp->palette().base().color().lightness() < 128;
        return QColor::fromHsl(int(hue), dark ? 165 : 174, dark ? 172 : 92);
    }

    QIcon groupIcon(const QString &name) const { return dotIcon(groupColor(name)); }

    QIcon dotIcon(const QColor &color) const
    {
        const qreal scale = devicePixelRatioF();
        QPixmap icon(qRound(16 * scale), qRound(16 * scale));
        icon.setDevicePixelRatio(scale);
        icon.fill(Qt::transparent);
        QPainter p(&icon);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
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
        for (int i = 0; native && i < native->count(); ++i) {
            if (groupAt(i) == oldName) {
                if (name.isEmpty()) {
                    auto *page = native->widget(i);
                    page->setProperty("designTabGroup", QString());
                    page->setProperty("designTabColor", -1);
                    page->setProperty("designTabFolded", false);
                } else {
                    native->widget(i)->setProperty("designTabGroup", name);
                }
            }
        }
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
            assignGroup(page, text);
        } else {
            changeGroup(oldName, text);
        }
    }

    void addTabTools(QMenu *menu, const QPointer<QWidget> &page)
    {
        addWorkspaces(menu);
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
                assignGroup(page, name);
            });
        }
        if (!origin.isEmpty()) {
            group->addSeparator();
            setGroupMenu(group, origin);
            connect(group->addAction(label("Remove tab from group")), &QAction::triggered, this, [this, page] {
                assignGroup(page, QString());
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

    // Native tab tooltips are presentation strings and can lag behind a
    // navigation or a split pane change. Take snapshots from the view itself.
    static QUrl viewLocation(QWidget *page)
    {
        static const auto viewUrl = symbol<QUrl (*)(const void *)>("_ZNK11DolphinView3urlEv");
        static const auto isActive = symbol<bool (*)(const void *)>("_ZNK11DolphinView8isActiveEv");
        if (!page || !viewUrl)
            return {};
        QWidget *fallback = nullptr;
        for (auto *view : page->findChildren<QWidget *>()) {
            if (!view->inherits("DolphinView"))
                continue;
            if (isActive && isActive(view))
                return viewUrl(view);
            if (!fallback || fallback->isHidden())
                fallback = view;
        }
        return fallback ? viewUrl(fallback) : QUrl();
    }

    QUrl liveTabLocation(int index) const
    {
        const auto location = viewLocation(native ? native->widget(index) : nullptr);
        return location.isEmpty() ? tabLocation(index) : location;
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
        if (!page)
            return {};
        auto location = page->property("dolphinInitialTabUrl").toUrl();
        if (location.isEmpty()) {
            location = viewLocation(page);
            if (!location.isEmpty())
                page->setProperty("dolphinInitialTabUrl", location);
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
        if (designIconStyle()!="classic" && (url.isLocalFile() || url.scheme()=="trash")) {
            const auto art=designArtwork(url.isLocalFile()?"folder":"trash");
            if (!art.isNull()) return art;
        }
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
        updateCloseButtons(underMouse() ? tabAt(mapFromGlobal(QCursor::pos())) : -1);
    }

    void updateCloseButtons(int hovered)
    {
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
                close->setEnabled(!folded(i));
                auto *effect = qobject_cast<QGraphicsOpacityEffect *>(close->graphicsEffect());
                if (effect) {
                    const bool reveal = isTabVisible(i) && !folded(i) && (i == currentIndex() || i == hovered || isPinned(i) || close->hasFocus());
                    effect->setOpacity(reveal ? arrivalOpacity(i) : 0.);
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
