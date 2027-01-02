static QString dolphinFavoriteName(const QString &path)
{
    if (path == QDir::homePath())
        return label("Home");
    const auto name = QFileInfo(path).fileName();
    return name.isEmpty() ? path : name;
}

class DolphinFavoriteButton final : public QPushButton
{
public:
    using QPushButton::QPushButton;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QStyleOptionButton option;
        initStyleOption(&option);
        const auto bounds = style()->subElementRect(QStyle::SE_PushButtonContents, &option, this);
        const int room = qMax(0, bounds.width() - (option.icon.isNull() ? 0 : option.iconSize.width() + 6));
        // Elide the literal name before quoting Qt's mnemonic marker.
        const auto name = accessibleName();
        if (fontMetrics().horizontalAdvance(name) > room)
            option.text = fontMetrics().elidedText(name, Qt::ElideMiddle, room).replace("&", "&&");
        QPainter painter(this);
        style()->drawControl(QStyle::CE_PushButton, &option, &painter, this);
    }
};

// An overlay inside the sidebar viewport. The dragged section is represented
// by its title, never by a cropped capture of the user's folders.
class DolphinSectionLift final : public QWidget
{
public:
    explicit DolphinSectionLift(QWidget *viewport) : QWidget(viewport)
    {
        setObjectName(QStringLiteral("DolphinSectionLift"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
    }

    void pickUp(const QString &name)
    {
        caption = name;
        setGeometry(parentWidget()->rect());
        cardHeight = qMax(36, fontMetrics().height() + 16);
        show();
        raise();
        lift.move(0., false);
        lift.move(1.);
    }

    void follow(int y, int slot, bool inside)
    {
        center = qBound(cardHeight / 2, y, qMax(cardHeight / 2, height() - cardHeight / 2));
        target = slot;
        valid = inside;
        progress = 0.;
        update();
    }

    void settle(int destination, qreal fraction)
    {
        target = destination;
        progress = fraction;
        update();
    }

    int gap() const { return cardHeight + 6; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto palette = qApp->palette();
        const auto paper = palette.alternateBase().color();
        const auto ink = palette.windowText().color();
        const auto tone = [&](qreal amount) { return dolphinMixColor(paper, ink, amount); };
        const auto depth = lift.value() * (1. - progress);
        p.setOpacity((valid ? 1. : .62) * (1. - progress));
        p.setPen(Qt::NoPen);
        if (valid && progress == 0.) {
            p.setBrush(tone(.065));
            p.drawRoundedRect(QRectF(8, target + 2, width() - 16, cardHeight + 2), 9, 9);
        }
        const qreal y = center + (target + cardHeight / 2. - center) * progress;
        const qreal inset = 10. - depth * 3.;
        const QRectF card(inset, y - cardHeight / 2., width() - 2 * inset, cardHeight);
        for (int i = 5; i > 0; --i) {
            p.setBrush(QColor(0, 0, 0, qRound(depth * (paper.lightness() < 128 ? 14 : 6))));
            p.drawRoundedRect(card.adjusted(-i, -i + 2, i, i + 2), 9 + i, 9 + i);
        }
        p.setPen(QPen(tone(.25), 1.));
        p.setBrush(paper.lightness() < 128 ? tone(.105) : dolphinMixColor(paper, Qt::white, .86));
        p.drawRoundedRect(card, 9., 9.);
        auto font = this->font();
        font.setWeight(QFont::DemiBold);
        p.setFont(font);
        p.setPen(ink);
        const auto text = QStyle::visualRect(layoutDirection(), rect(), card.toRect().adjusted(12, 0, -12, 0));
        p.drawText(text, Qt::AlignLeading | Qt::AlignVCenter | Qt::TextSingleLine,
                   p.fontMetrics().elidedText(caption, Qt::ElideRight, text.width()));
    }

private:
    DolphinTransition lift{this, 135, [this](qreal) { update(); }};
    QString caption;
    qreal progress = 0.;
    int cardHeight = 36, center = 0, target = 0;
    bool valid = false;
};


// Only discrete mouse-wheel steps need easing. Keep the native scrollbar
// authoritative for touchpad momentum, keyboard focus and section dragging.
class DolphinSidebarWheel final : public QVariantAnimation
{
public:
    explicit DolphinSidebarWheel(QScrollArea *area)
        : QVariantAnimation(area), bar(area->verticalScrollBar())
    {
        setObjectName(QStringLiteral("DolphinSidebarWheel"));
        setEasingCurve(QEasingCurve::OutCubic);
        area->viewport()->installEventFilter(this);
        bar->installEventFilter(this);
        connect(this, &QVariantAnimation::valueChanged, this, [this](const QVariant &position) {
            bar->setValue(position.toInt());
        });
        connect(bar, &QScrollBar::valueChanged, this, [this](int value) {
            if (state() == Running && value != currentValue().toInt())
                stop();
        });
        connect(bar, &QScrollBar::rangeChanged, this, &QAbstractAnimation::stop);
        connect(bar, &QScrollBar::sliderPressed, this, &QAbstractAnimation::stop);
    }

protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() != QEvent::Wheel) {
            if (state() == Running && (event->type() == QEvent::MouseButtonPress ||
                event->type() == QEvent::KeyPress || event->type() == QEvent::Hide ||
                event->type() == QEvent::DragEnter))
                stop();
            return false;
        }
        const auto *wheel = static_cast<QWheelEvent *>(event);
        const auto delta = wheel->angleDelta();
        // A Wayland wheel step may carry both angle and pixel deltas,
        // even on devices reported as touchpads. Let native continuous
        // gestures and sub-notch deltas through with no second inertia.
        if (wheel->phase() != Qt::NoScrollPhase || wheel->pixelDelta().x() ||
            wheel->buttons() || wheel->modifiers() || delta.x() || qAbs(qint64(delta.y())) < 120 ||
            bar->isSliderDown() || bar->minimum() == bar->maximum() ||
            !designFlag("fxPanel") || designEconomy() || !dolphinMotionEnabled(bar)) {
            stop();
            return false;
        }

        // Add quick notches to the pending destination. On reversal, discard
        // the untravelled distance immediately so the list never fights back.
        const int from = bar->value();
        const int pending = state() == Running ? endValue().toInt() : from;
        const qint64 angle = (bar->invertedControls() ? -1LL : 1LL) * delta.y();
        const int base = (angle > 0) == (pending > from) ? pending : from;
        const qint64 distance = angle * QApplication::wheelScrollLines() * bar->singleStep() / 120;
        const qint64 page = bar->pageStep();
        const qint64 move = qBound(-page, distance, page);
        const int to = int(qBound(qint64(bar->minimum()), base + move, qint64(bar->maximum())));
        if (!move || to == from) {
            stop();
            return false;
        }
        if (to != pending) {
            stop();
            {
                QSignalBlocker block(this);
                setDuration(qMin(165, dolphinDuration(110)));
                setStartValue(from);
                setEndValue(to);
                setCurrentTime(0);
            }
            start();
            // A visible first step even when new events arrive faster than
            // the next animation frame. Keep the tail short at slow speeds.
            setCurrentTime(qMin(7, duration()));
        }
        event->accept();
        return true;
    }

private:
    QScrollBar *const bar;
};

class DolphinSidebar : public QObject
{
public:
    static constexpr int railWidth = 48;

    DolphinSidebar(QDockWidget *dock, KFilePlacesView *native,
                   DolphinDriveAction open, DolphinDriveAction newTab, std::function<QStringList()> favorites)
        : QObject(dock), original(native), scroll(new QScrollArea(dock)), contents(new QWidget),
          layout(new QVBoxLayout(contents)), groupTimer(this), autoScroll(this),
          lift(new DolphinSectionLift(scroll->viewport()))
    {
        order = readOrder();
        scroll->setObjectName(QStringLiteral("DolphinSectionScroll"));
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->verticalScrollBar()->setObjectName(QStringLiteral("DolphinSidebarScrollbar"));
        scroll->setWidget(contents);
        contents->installEventFilter(this);
        layout->setContentsMargins(8, 6, 8, 8);
        layout->setSpacing(0);
        layout->addStretch(1);
        scroll->viewport()->setProperty("dolphinSectionViewport", true);
        scroll->viewport()->installEventFilter(this);
        shift.setParent(this);
        shift.setObjectName(QStringLiteral("DolphinSectionShift"));

        if (auto *registry = dolphinRegistry(native->model()))
            connect(&registry->changes, &QTimer::timeout, this, [this] { schedule(); });
        groupTimer.setSingleShot(true);
        original->model()->setProperty("dolphinDesignPlaces",true);
        connect(&groupTimer, &QTimer::timeout, this, [this] { refreshGroups(); });
        // The title replaces the handle. A held press lifts the section,
        // but an immediate drag still starts at KDE's usual distance.
        hold.setSingleShot(true);
        connect(&hold, &QTimer::timeout, this, [this] {
            if (activeTitle && !dragging) {
                beginDrag(activeTitle);
                placeDrag(startPoint);
            }
        });
        autoScroll.setInterval(22);
        connect(&autoScroll, &QTimer::timeout, this, [this] {
            auto *bar = scroll->verticalScrollBar();
            const int pos = bar->value();
            bar->setValue(pos + scrollStep);
            if (bar->value() == pos || !dragging)
                autoScroll.stop();
            else
                placeDrag(lastGlobal);
        });

        // Keep Dolphin's real PlacesPanel as the Emplacements section. The other
        // views share the same native model and relay their actions to that panel.
        auto *navigation = new QWidget(dock);
        navigation->setObjectName(QStringLiteral("DolphinNavigation"));
        auto *navigationLayout = new QVBoxLayout(navigation);
        navigationLayout->setContentsMargins(0, 0, 0, 0);
        navigationLayout->setSpacing(0);
        navigationLayout->addWidget(scroll, 1);
        railTools = new QWidget(navigation);
        auto *buttons = new QVBoxLayout(railTools);
        buttons->setContentsMargins(5, 4, 5, 5);
        buttons->setSpacing(6);
        const auto home = QUrl::fromLocalFile(QDir::homePath());
        const auto documents = QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
        const auto downloads = QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
        const auto addLink = [&](const char *icon, const char *title, const QUrl &url) {
            if (url.isEmpty())
                return static_cast<QToolButton *>(nullptr);
            auto *button = railButton(railTools, icon, title);
            const auto destination = dolphinLocationIcon(url);
            if (!destination.isNull())
                button->setIcon(destination);
            buttons->addWidget(button, 0, Qt::AlignHCenter);
            button->setCheckable(true);
            railLinks.append({url, button});
            connect(button, &QToolButton::clicked, this, [this, open, url, button] {
                open(url);
                button->setChecked(location == url);
            });
            return button;
        };
        computerRail = addLink("computer-symbolic", "This PC", dolphinComputerUrl());
        computerRail->setObjectName(QStringLiteral("DolphinComputerRail"));
        computerRail->setIcon(dolphinSidebarComputerIcon());
        auto *star = railButton(railTools, "starred-symbolic", "Favorites");
        auto *menu = new QMenu(star);
        connect(menu, &QMenu::aboutToShow, this, [menu, favorites, open] {
            menu->clear();
            for (const auto &path : favorites()) {
                const auto icon = dolphinLocationIcon(QUrl::fromLocalFile(path));
                auto *item = menu->addAction(icon.isNull() ? designArtwork("folder") : icon,
                                             dolphinFavoriteName(path).replace("&", "&&"));
                item->setToolTip(path);
                connect(item, &QAction::triggered, menu, [open, path] { open(QUrl::fromLocalFile(path)); });
            }
            if (menu->isEmpty())
                menu->addAction(label("No pinned folders"))->setEnabled(false);
        });
        star->setMenu(menu);
        star->setPopupMode(QToolButton::InstantPopup);
        buttons->addWidget(star, 0, Qt::AlignHCenter);
        addLink("user-home-symbolic", "Home", home);
        addLink("folder-documents-symbolic", "Documents", documents);
        addLink("folder-pictures-symbolic", "Pictures",
                QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)));
        addLink("folder-download-symbolic", "Downloads", downloads);
        addLink("user-trash-symbolic", "Trash", QUrl(QStringLiteral("trash:/")));
        buttons->addStretch(1);
        navigationLayout->addWidget(railTools, 1);
        railTools->hide();
        railTools->installEventFilter(this);
        // A single shared minimum keeps Qt's native dock separator
        // reachable in both layouts, including while switching views.
        navigation->setMinimumWidth(railWidth);
        QSettings prefs(settingsPath(), QSettings::IniFormat);
        const auto preference = prefs.value(QStringLiteral("Sidebar/expanded"));
        if (preference.isValid())
            expandedOverride = preference.toBool();
        dock->setWidget(navigation);
        addComputer(std::move(open), std::move(newTab));
        const auto names = original->model()->roleNames();
        hiddenRole = names.key("isHidden", -1);
        groupHiddenRole = names.key("isGroupHidden", -1);
        groupRole = names.key("group", -1);
        connect(original->model(), &QAbstractItemModel::rowsInserted, this, [this] { schedule(); });
        connect(original->model(), &QAbstractItemModel::rowsRemoved, this, [this] { schedule(); });
        connect(original->model(), &QAbstractItemModel::rowsMoved, this, [this] { schedule(); });
        connect(original->model(), &QAbstractItemModel::modelReset, this, [this] { schedule(); });
        connect(original->model(), &QAbstractItemModel::layoutChanged, this, [this] { schedule(); });
        connect(original->model(), &QAbstractItemModel::dataChanged, this, [this] { schedule(); });
        connect(original->model(), SIGNAL(reloaded()), &groupTimer, SLOT(start()));
        connect(original, &KFilePlacesView::allPlacesShownChanged, this, [this] { schedule(); });
        connect(original, &QListView::iconSizeChanged, this, [this] { schedule(); });
        schedule();
    }

    int preferredWidth() const
    {
        // Leave the full label visible even while the header controls are shown.
        int width = qMax(194, original->fontMetrics().horizontalAdvance(label("Downloads")) + 60);
        for (auto *section : sections) {
            if (section->frame->isHidden() || section->title->isHidden())
                continue;
            const auto *title = section->title;
            const int controls = section->heading->count() - 1;
            const auto caption = title->text().remove(QLatin1Char('&'));
            width = qMax(width, title->fontMetrics().horizontalAdvance(caption) + 52 + controls * 29);
        }
        return qMin(width, 300);
    }

    bool useRail(int width, int preferred, std::optional<bool> manual = std::nullopt)
    {
        const int room = width - preferred;
        if (!automaticRail || room < 410 || room >= 480)
            automaticRail = room < 445;
        bool compact = !expandedOverride.value_or(!*automaticRail);
        // A live drag can deliver many moves. Persist only mode changes.
        if (manual && *manual != compact) {
            compact = *manual;
            QSettings prefs(settingsPath(), QSettings::IniFormat);
            if (compact == *automaticRail) {
                expandedOverride.reset();
                prefs.remove(QStringLiteral("Sidebar/expanded"));
            } else {
                expandedOverride = !compact;
                prefs.setValue(QStringLiteral("Sidebar/expanded"), !compact);
            }
        }
        if (compact != railVisible) {
            railVisible = compact;
            scroll->setVisible(!compact);
            railTools->setVisible(compact);
            schedule();
        }
        return railVisible;
    }

    void revealOnInteraction(QWidget *header, QToolButton *button)
    {
        auto *effect = new QGraphicsOpacityEffect(button);
        effect->setOpacity(.66);
        button->setGraphicsEffect(effect);
        header->installEventFilter(this);
        auto *fade = new DolphinTransition(button, 115, [effect](qreal alpha) { effect->setOpacity(alpha); });
        fade->move(.66,false);
        headerControls.insert(header, fade);
        connect(button, &QObject::destroyed, this, [this, header, fade] { headerControls.remove(header, fade); });
        connect(header, &QObject::destroyed, this, [this, header] { headerControls.remove(header); });
        connect(qApp, &QApplication::focusChanged, button, [header, fade](QWidget *, QWidget *focus) {
            fade->move(header->underMouse() || (focus && header->isAncestorOf(focus)) ? 1.0 : .66);
        });
    }

    void replaceSavedSearches(QWidget *rows)
    {
        const QString key = QStringLiteral("design-searches");
        auto *section = sections.value(key);
        if (!section) section = createSection(key, label("Searches"));
        if (section->sectionRows) {
            section->sectionRows->hide();
            section->layout->removeWidget(section->sectionRows);
            section->sectionRows->deleteLater();
        }
        section->sectionRows = rows;
        section->layout->addWidget(rows);
        section->frame->setVisible(designFlag("search") && rows->layout()->count() > 0);
        rows->setVisible(!section->collapsed);
        arrange();
        schedule();
    }

    QWidget *addFavorites()
    {
        auto *section = createSection(favoritesId(), label("Favorites"));
        section->frame->show();
        arrange();
        return section->frame;
    }

    QHBoxLayout *favoritesHeading() const
    {
        return sections.value(favoritesId())->heading;
    }

    void attachFavoritesRows(QWidget *rows)
    {
        auto *section = sections.value(favoritesId());
        section->sectionRows = rows;
        section->layout->addWidget(rows);
        rows->setVisible(!section->collapsed);
    }

    void syncLocation(const QUrl &url)
    {
        const bool shared = unifiedNavigation();
        if (location != url || unified != shared) {
            unified = shared;
            location = url;
            for (const auto &[link, button] : railLinks)
                button->setChecked(location == link);
            if (computerPlace) {
                // The overview already shows every drive. Allow the tree to be
                // expanded here without changing its state in normal folders.
                auto *section = sections.value(computerId());
                if (!unified && location == dolphinComputerUrl()) {
                    computerCollapsedBefore = section->collapsed;
                    section->toggle->setChecked(true);
                } else if (computerCollapsedBefore.has_value()) {
                    section->toggle->setChecked(*computerCollapsedBefore);
                    computerCollapsedBefore.reset();
                }
                syncComputerHeader();
                updateComputerSeparator();
            }
            if (driveTree)
                driveTree->syncLocation(location);
            for (auto *section : sections) {
                if (section->view && section->view != original)
                    section->view->setUrl(location);
            }
            schedule();
        }
        // Rows can be rebuilt in place (including when the last pin is
        // removed). Count the rows, not their visibility in a folded group.
        // Outside This PC the empty heading still offers "Pin current folder".
        if (auto *favorites = sections.value(favoritesId()); favorites && favorites->sectionRows) {
            const auto *rows = favorites->sectionRows->layout();
            const bool placeholder = rows && rows->count()==1 && rows->itemAt(0)->widget()
                && rows->itemAt(0)->widget()->objectName()=="DolphinPinFirst";
            const bool show = unified || location != dolphinComputerUrl() || (rows && rows->count()>0 && !placeholder);
            if (favorites->frame->isHidden() == show) {
                favorites->frame->setVisible(show);
                updateComputerSeparator();
            }
        }
    }

    void linkDrives(DolphinComputerView *view)
    {
        if (driveTree)
            driveTree->link(view);
    }

    void setComputerCount(int count)
    {
        if (count == computerCount)
            return;
        computerCount = count;
        syncComputerCount();
    }

    void refreshIcons(bool drives)
    {
        if (computerPlace) computerPlace->setIcon(dolphinSidebarComputerIcon());
        for (const auto &[url,button] : railLinks) {
            const auto icon=url==dolphinComputerUrl()?dolphinSidebarComputerIcon():dolphinLocationIcon(url);
            if (!icon.isNull()) button->setIcon(icon);
        }
        for (const auto &section : std::as_const(sections))
            if (section->view) section->view->viewport()->update();
        if (drives) reloadDrives();
    }

    void reloadDrives()
    {
        if (driveTree)
            driveTree->reload();
    }

    void schedule()
    {
        if (!groupTimer.isActive())
            groupTimer.start();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if ((watched == contents || watched == railTools) &&
            (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Show ||
             event->type() == QEvent::Resize))
            schedule();
        if (event->type() == QEvent::Enter || event->type() == QEvent::Leave) {
            if (auto *header = qobject_cast<QWidget *>(watched); header) {
                const auto focused = QApplication::focusWidget();
                const bool show = event->type() == QEvent::Enter || (focused && header->isAncestorOf(focused));
                for (auto *fade : headerControls.values(header))
                    fade->move(show ? 1.0 : .66);
            }
        }
        if (activeTitle && ((event->type() == QEvent::WindowDeactivate && watched == scroll->window())
                           || (event->type() == QEvent::Hide && (watched == scroll || watched == activeTitle))
                           || (event->type() == QEvent::Resize && watched == scroll->viewport())))
            stopDrag(activeTitle);
        auto *button = qobject_cast<QAbstractButton *>(watched);
        if (activeTitle && (event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonRelease ||
                           event->type() == QEvent::KeyPress)) {
            auto *widget = qobject_cast<QWidget *>(watched);
            if (widget && widget->window() == scroll->window())
                button = activeTitle;
        }
        const QString id = button ? button->property("dolphinSection").toString() : QString();
        if (id.isEmpty()) {
            const auto type = event->type();
            if ((type == QEvent::Resize || type == QEvent::Show || type == QEvent::StyleChange)
                && watched->property("dolphinSectionViewport").toBool()) {
                // Union can restore its own opaque base when polishing a list.
                // Let the Places panel behind it supply the common sidebar color.
                if (type != QEvent::Resize && watched != scroll->viewport()) {
                    auto *viewport = static_cast<QWidget *>(watched);
                    viewport->setAutoFillBackground(false);
                    viewport->setAttribute(Qt::WA_StyledBackground, false);
                }
                schedule();
            }
            return QObject::eventFilter(watched, event);
        }

        switch (event->type()) {
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseButtonPress: {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() != Qt::LeftButton)
                break;
            wheel->stop();
            finishTransition();
            pressed = id;
            activeTitle = button;
            qApp->installEventFilter(this);
            startPoint = mouse->globalPosition().toPoint();
            button->setFocus(Qt::MouseFocusReason);
            button->setDown(true);
            button->grabMouse();
            hold.start(qMax(1, QApplication::startDragTime()));
            return true;
        }
        case QEvent::MouseMove: {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (pressed != id)
                break;
            if (!(mouse->buttons() & Qt::LeftButton)) {
                stopDrag(button);
                break;
            }
            const QPoint global = mouse->globalPosition().toPoint();
            trackPointer(button, global);
            return true;
        }
        case QEvent::MouseButtonRelease: {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (pressed != id || mouse->button() != Qt::LeftButton)
                break;
            // The title also opens This PC or folds the section. Only
            // activate it on a release inside the original hit target.
            const QPoint global = mouse->globalPosition().toPoint();
            trackPointer(button, global);
            const bool click = !dragging && button->rect().contains(button->mapFromGlobal(global));
            stopDrag(button, true);
            if (click)
                button->click();
            return true;
        }
        case QEvent::KeyPress: {
            const auto *key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Escape && pressed == id) {
                stopDrag(button);
                return true;
            }
            if (key->modifiers() == Qt::ShiftModifier && (key->key() == Qt::Key_Up || key->key() == Qt::Key_Down)) {
                moveStep(id, key->key() == Qt::Key_Up ? -1 : 1);
                return true;
            }
            break;
        }
        case QEvent::UngrabMouse:
            if (pressed == id)
                stopDrag(button);
            break;
        default:
            break;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    // Keep the icon aligned with the tree independently of the QStyle's
    // icon/text insets. The style still supplies the keyboard focus frame.
    class ComputerButton final : public QToolButton
    {
    public:
        using QToolButton::QToolButton;

        QSize sizeHint() const override
        {
            const auto size = fontMetrics().size(Qt::TextSingleLine | Qt::TextShowMnemonic, text());
            return QSize(33 + size.width(), qMax(36, size.height() + 14));
        }

    protected:
        void paintEvent(QPaintEvent *) override
        {
            QStyleOptionToolButton option;
            initStyleOption(&option);
            option.text.clear();
            option.icon = {};
            QPainter painter(this);
            style()->drawComplexControl(QStyle::CC_ToolButton, &option, &painter, this);
            const auto direction = layoutDirection();
            const auto iconRect = QStyle::visualRect(direction, rect(), QRect(5, (height() - 20) / 2, 20, 20));
            icon().paint(&painter, iconRect);
            const auto area = QStyle::visualRect(direction, rect(), rect().adjusted(30, 0, -3, 0));
            painter.setPen(isChecked() ? palette().highlightedText().color() : palette().windowText().color());
            // KDE may add a keyboard mnemonic after the button is shown.
            int flags = QStyle::visualAlignment(direction, Qt::AlignLeading | Qt::AlignVCenter);
            flags |= Qt::TextSingleLine | Qt::TextShowMnemonic;
            if (!style()->styleHint(QStyle::SH_UnderlineShortcut, &option, this))
                flags |= Qt::TextHideMnemonic;
            painter.drawText(area, flags, fontMetrics().elidedText(text(), Qt::ElideRight, area.width(), flags));
        }
    };

    // Keep the disclosure visible, even when This PC is active. The count
    // remains in the breadcrumb and in the accessible description.
    class ComputerToggle final : public QToolButton
    {
    public:
        explicit ComputerToggle(QWidget *parent) : QToolButton(parent),
            turn(this, 155, [this](qreal) { update(); })
        {
            connect(this, &QToolButton::toggled, this, [this](bool closed) {
                turn.move(closed ? 1. : 0.);
            });
        }

    protected:
        void paintEvent(QPaintEvent *) override
        {
            QPainter painter(this);
            if (underMouse() || hasFocus()) {
                auto fill = palette().link().color();
                fill.setAlpha(32);
                painter.setPen(hasFocus() && window()->property("dolphinKeyboardNavigation").toBool()
                    ? QPen(palette().link(), 1.) : QPen(Qt::NoPen));
                painter.setBrush(fill);
                painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 5, 5);
            }
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(underMouse() ? palette().link() : palette().windowText(), 1.4,
                                Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            dolphinChevron(painter, QRectF(rect()).center(), isRightToLeft(), 1. - turn.value());
        }

    private:
        DolphinTransition turn;
    };

    class SectionTitle final : public QPushButton
    {
    public:
        using QPushButton::QPushButton;

    protected:
        void paintEvent(QPaintEvent *) override
        {
            QStyleOptionButton option;
            initStyleOption(&option);
            const auto area = style()->subElementRect(QStyle::SE_PushButtonContents, &option, this);
            option.text = fontMetrics().elidedText(text(), Qt::ElideRight, qMax(0, area.width()), Qt::TextShowMnemonic);
            QPainter painter(this);
            style()->drawControl(QStyle::CE_PushButton, &option, &painter, this);
        }
    };

    QMultiHash<QWidget *, DolphinTransition *> headerControls;
    QWidget *railTools = nullptr;
    QList<QPair<QUrl, QToolButton *>> railLinks;
    std::optional<bool> expandedOverride;
    std::optional<bool> automaticRail;
    bool railVisible = false;

    static QToolButton *railButton(QWidget *parent, const char *icon, const char *description)
    {
        auto *button = new QToolButton(parent);
        button->setObjectName(QStringLiteral("DolphinRailButton"));
        button->setIcon(QIcon::fromTheme(QString::fromLatin1(icon), QIcon::fromTheme(QStringLiteral("view-list-symbolic"))));
        button->setIconSize(QSize(18, 18));
        button->setToolTip(label(description));
        button->setAccessibleName(label(description));
        button->setFixedSize(33, 32);
        button->setFocusPolicy(Qt::StrongFocus);
        button->setAutoRaise(true);
        return button;
    }

    struct Section {
        QWidget *frame;
        QVBoxLayout *layout;
        QHBoxLayout *heading;
        QPushButton *title;
        QToolButton *toggle;
        KFilePlacesView *view = nullptr;
        QWidget *sectionRows = nullptr;
        bool collapsed = false;
    };

    KFilePlacesView *const original;
    QScrollArea *const scroll;
    DolphinSidebarWheel *const wheel = new DolphinSidebarWheel(scroll);
    QWidget *const contents;
    QVBoxLayout *const layout;
    QMap<QString, Section *> sections;
    QPointer<DolphinDriveTree> driveTree;
    DolphinFold *driveFold = nullptr;
    QPointer<QToolButton> computerPlace;
    QPointer<QToolButton> computerRail;
    bool unified = false;
    std::optional<bool> computerCollapsedBefore;
    int computerCount = -1;
    QFrame *computerSeparator = nullptr;
    QTimer groupTimer;
    QTimer autoScroll;
    QTimer hold{this};
    DolphinSectionLift *const lift;
    DolphinTransition shift{contents, 165, [this](qreal progress) { paintPositions(progress); }};
    QMap<QString, int> origins, destinations;
    QString landing;
    QStringList neighbors;
    int slotY = 0, slotIndex = -1, originalIndex = -1, scrollStep = 0;
    QPoint lastGlobal;
    QStringList order;
    QUrl location;
    int hiddenRole = -1;
    int groupHiddenRole = -1;
    int groupRole = -1;
    QString pressed;
    QPointer<QAbstractButton> activeTitle;
    QPoint startPoint;
    bool dragging = false;
    bool moved = false;
    bool targetValid = false;
    QString before;
    QString after;

    static QString computerId() { return QStringLiteral("ce-pc"); }
    static QString favoritesId() { return QStringLiteral("favoris"); }
    static QString placesId() { return QStringLiteral("emplacements"); }

    static QString groupId(int group)
    {
        // KFilePlacesModel::GroupType, whose values are stable across KF6.
        switch (group) {
        case 0: return placesId();
        case 1: return QStringLiteral("reseau");
        case 2: return QStringLiteral("recents");
        case 3: return QStringLiteral("recherche");
        case 4: return QStringLiteral("peripheriques");
        case 5: return QStringLiteral("amovibles");
        case 7: return QStringLiteral("etiquettes");
        default: return QStringLiteral("autres");
        }
    }

    static QString settingsPath()
    {
        return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/dolphin-sections.ini");
    }

    static QString collapseKey(const QString &id)
    {
        return QStringLiteral("Replie/") + id;
    }

    static QStringList readOrder()
    {
        const QStringList defaults{computerId(), favoritesId(), placesId(), QStringLiteral("design-searches"), groupId(1), groupId(2), groupId(3),
                                   groupId(4), groupId(5), groupId(7), groupId(6)};
        QSettings settings(settingsPath(), QSettings::IniFormat);
        QStringList ordered;
        for (const auto &id : settings.value(QStringLiteral("ordre")).toStringList()) {
            if (defaults.contains(id) && !ordered.contains(id))
                ordered.append(id);
        }
        if (!ordered.contains(computerId()))
            ordered.prepend(computerId());
        for (const auto &id : defaults) {
            if (!ordered.contains(id))
                ordered.append(id);
        }
        return ordered;
    }

    static QString dragHint()
    {
        return label("Drag to move this section, or use Shift+Up/Down");
    }

    void enableSectionDrag(QAbstractButton *button, const QString &id)
    {
        button->setProperty("dolphinSection", id);
        button->setCursor(Qt::PointingHandCursor);
        button->setContextMenuPolicy(Qt::CustomContextMenu);
        button->installEventFilter(this);
        connect(button, &QWidget::customContextMenuRequested, this, [this, button, id](const QPoint &point) {
            QMenu menu(button);
            auto *up = menu.addAction(label("Move section up"));
            auto *down = menu.addAction(label("Move section down"));
            const auto visible = visibleIds();
            up->setEnabled(visible.indexOf(id) > 0);
            down->setEnabled(visible.indexOf(id) < visible.size() - 1);
            const auto *selected = menu.exec(button->mapToGlobal(point));
            if (selected == up || selected == down)
                moveStep(id, selected == up ? -1 : 1);
        });
    }

    Section *createSection(const QString &id, const QString &text)
    {
        auto *frame = new QWidget(contents);
        frame->setObjectName(QStringLiteral("DolphinSection"));
        frame->hide();
        auto *body = new QVBoxLayout(frame);
        body->setContentsMargins(0, 0, 0, 4);
        body->setSpacing(0);
        auto *header = new QWidget(frame);
        header->setObjectName(QStringLiteral("DolphinSectionHeader"));
        auto *heading = new QHBoxLayout(header);
        heading->setContentsMargins(1, 0, 3, 0);
        heading->setSpacing(3);
        auto *title = new SectionTitle(text, header);
        title->setFlat(true);
        if (id != computerId())
            enableSectionDrag(title, id);
        title->setFocusPolicy(Qt::StrongFocus);
        title->setMinimumHeight(qMax(30, title->fontMetrics().height() + 12));
        title->setObjectName(QStringLiteral("DolphinSectionTitle"));
        title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        title->setToolTip(text);
        heading->addWidget(title, 1);
        auto *toggle = new ComputerToggle(header);
        toggle->setObjectName(QStringLiteral("DolphinSectionToggle"));
        toggle->setIconSize(QSize(12, 12));
        toggle->setFixedSize(26, 26);
        toggle->setAutoRaise(true);
        toggle->setFocusPolicy(id == computerId() ? Qt::StrongFocus : Qt::ClickFocus);
        connect(title, &QPushButton::clicked, toggle, &QToolButton::click);
        toggle->setCheckable(true);
        heading->addWidget(toggle);
        if (id != computerId())
            revealOnInteraction(header, toggle);
        body->addWidget(header);
        auto *section = new Section{frame, body, heading, title, toggle};
        QSettings settings(settingsPath(), QSettings::IniFormat);
        section->collapsed = settings.value(collapseKey(id), false).toBool();
        toggle->setChecked(section->collapsed);
        describeToggle(section);
        connect(toggle, &QToolButton::toggled, this, [this, section, id](bool collapsed) {
            section->collapsed = collapsed;
            if (id != computerId() || !computerCollapsedBefore.has_value()) {
                QSettings prefs(settingsPath(), QSettings::IniFormat);
                prefs.setValue(collapseKey(id), collapsed);
                prefs.sync();
            }
            // Reparenting a focused header can transfer focus to a distant
            // row and scroll the title away from a second click.
            QWidget *focus = QApplication::focusWidget();
            const bool restore = focus == section->toggle || focus == section->title;
            auto *bar = scroll->verticalScrollBar();
            const int position = bar->value();
            if (restore && section->view)
                focus->clearFocus();
            describeToggle(section);
            updateSectionPresentation(section);
            if (restore) {
                focus->setFocus(Qt::OtherFocusReason);
                bar->setValue(position);
            }
            schedule();
        });
        sections.insert(id, section);
        return section;
    }

    void createGroup(const QString &id, const QString &text, int group)
    {
        auto *section = createSection(id, text);
        auto *view = id == placesId() ? original : new KFilePlacesView(section->frame);
        section->view = view;
        view->setProperty("dolphinSidebarGroup", group);
        if (view != original) {
            view->setObjectName(QStringLiteral("DolphinGroupView"));
            view->setAutoResizeItemsEnabled(false);
            view->setDropOnPlaceEnabled(true);
            view->setModel(original->model());
            view->setShowAll(original->allPlacesShown());
            view->setUrl(location);
            connect(view, &KFilePlacesView::placeActivated, original, &KFilePlacesView::placeActivated);
            connect(view, &KFilePlacesView::tabRequested, original, &KFilePlacesView::tabRequested);
            connect(view, &KFilePlacesView::activeTabRequested, original, &KFilePlacesView::activeTabRequested);
            connect(view, &KFilePlacesView::newWindowRequested, original, &KFilePlacesView::newWindowRequested);
            connect(view, SIGNAL(urlsDropped(QUrl,QDropEvent*,QWidget*)), original, SLOT(slotUrlsDropped(QUrl,QDropEvent*,QWidget*)));
            view->setTeardownFunction([this](const QModelIndex &index) {
                QMetaObject::invokeMethod(original, "slotTearDownRequested", Qt::DirectConnection, Q_ARG(QModelIndex, index));
            });
            connect(view, &KFilePlacesView::contextMenuAboutToShow, this, [this](const QModelIndex &index, QMenu *menu) {
                original->setCurrentIndex(index);
                QMetaObject::invokeMethod(original, "slotContextMenuAboutToShow", Qt::DirectConnection,
                                          Q_ARG(QModelIndex, index), Q_ARG(QMenu *, menu));
                for (auto *action : original->actions()) {
                    if (action->isVisible())
                        menu->addAction(action);
                }
            });
            connect(view, &KFilePlacesView::allPlacesShownChanged, original, &KFilePlacesView::setShowAll);
        }
        connect(view, &KFilePlacesView::urlChanged, this, [this] { schedule(); });
        view->setFrameShape(QFrame::NoFrame);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        view->viewport()->setProperty("dolphinSectionViewport", true);
        view->viewport()->installEventFilter(this);
        view->viewport()->installEventFilter(wheel);
        section->layout->addWidget(view);
        updateSectionPresentation(section);
    }

    void syncComputerCount()
    {
        if (!computerPlace || !computerRail)
            return;
        auto *toggle = sections.value(computerId())->toggle;
        const bool show = location == dolphinComputerUrl() && computerCount >= 0;
        const auto count = show ? QLocale().toString(computerCount) : QString();
        const auto description = !show ? QString() : computerCount == 1
            ? label("1 drive") : label("%1 drives").arg(count);
        toggle->setAccessibleDescription(description);
        const auto title = label("This PC");
        const auto hint = show ? title + QStringLiteral(" · ") + description : title;
        for (auto *button : {computerPlace.data(), computerRail.data()}) {
            const auto help = button == computerPlace ? QStringLiteral("\n") + dragHint() : QString();
            button->setAccessibleDescription((description + help).trimmed());
            button->setToolTip(hint + help);
        }
    }

    void syncComputerHeader()
    {
        const bool active = location == dolphinComputerUrl();
        computerPlace->setChecked(active);
        syncComputerCount();
        auto *header = computerPlace->parentWidget();
        if (header->property("active").toBool() == active)
            return;
        header->setProperty("active", active);
        header->style()->unpolish(header);
        header->style()->polish(header);
        header->update();
    }

    void addComputer(DolphinDriveAction open, DolphinDriveAction newTab)
    {
        auto *section = createSection(computerId(), label("This PC"));
        auto *header = section->title->parentWidget();
        header->setObjectName(QStringLiteral("DolphinComputerHeader"));
        header->setProperty("active", false);
        header->setAttribute(Qt::WA_StyledBackground);
        header->setAttribute(Qt::WA_Hover);
        header->setMinimumHeight(36);
        auto *heading = section->heading;
        // Use the same icon and label columns as Places and the drive tree.
        heading->setContentsMargins(0, 0, 3, 0);
        heading->setSpacing(0);
        section->title->hide();

        computerPlace = new ComputerButton(header);
        computerPlace->setObjectName(QStringLiteral("DolphinComputerPlace"));
        computerPlace->setAutoRaise(true);
        computerPlace->setIcon(dolphinSidebarComputerIcon());
        computerPlace->setIconSize(QSize(20, 20));
        computerPlace->setText(label("This PC"));
        computerPlace->setToolTip(computerPlace->text());
        computerPlace->setAccessibleName(computerPlace->text());
        computerPlace->setFocusPolicy(Qt::StrongFocus);
        computerPlace->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        computerPlace->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        computerPlace->setCheckable(true);
        heading->insertWidget(0, computerPlace, 1);
        connect(computerPlace, &QToolButton::clicked, this, [this, open] {
            open(dolphinComputerUrl());
            syncComputerHeader();
        });
        enableSectionDrag(computerPlace, computerId());
        if (newTab) {
            const auto openComputerTab = [newTab] { newTab(dolphinComputerUrl()); };
            new DolphinMiddleClick(computerPlace, openComputerTab);
            new DolphinMiddleClick(computerRail, openComputerTab);
        }
        QWidget::setTabOrder(computerPlace, section->toggle);
        driveFold = new DolphinFold(section->frame);
        auto *clip = new QVBoxLayout(driveFold);
        clip->setContentsMargins(0, 0, 0, 0);
        clip->setSizeConstraint(QLayout::SetNoConstraint);
        driveTree = new DolphinDriveTree(original->model(), std::move(open), std::move(newTab), driveFold);
        driveTree->viewport()->installEventFilter(wheel);
        clip->addWidget(driveTree, 0, Qt::AlignTop);
        section->sectionRows = driveFold;
        section->layout->addWidget(driveFold);
        section->layout->setContentsMargins(0, 0, 0, 4);
        section->layout->addSpacing(4);
        computerSeparator = new QFrame(section->frame);
        computerSeparator->setObjectName(QStringLiteral("DolphinComputerSeparator"));
        computerSeparator->setFixedHeight(1);
        section->layout->addWidget(computerSeparator);
        updateSectionPresentation(section);
        section->frame->show();
        arrange();
    }

    void describeToggle(Section *section)
    {
        section->toggle->setIcon(QIcon::fromTheme(QString::fromLatin1(section->collapsed ?
            "arrow-right-symbolic" : "arrow-down-symbolic")));
        const auto text = label(section->collapsed ? "Expand %1" : "Collapse %1").arg(section->title->text().remove(QLatin1Char('&')));
        section->title->setAccessibleName(text);
        section->title->setAccessibleDescription(dragHint());
        section->title->setToolTip(text + QStringLiteral("\n") + dragHint());
        section->toggle->setToolTip(text);
        section->toggle->setAccessibleName(text);
    }

    void updateSectionPresentation(Section *section)
    {
        if (driveFold && section->sectionRows == driveFold)
            driveFold->setClosed(section->collapsed, true);
        else if (section->sectionRows)
            section->sectionRows->setVisible(!section->collapsed);
        auto *view = section->view;
        if (!view)
            return;
        // When open, use the rectangle already reserved by the native delegate.
        // When folded, keep the same header and remove the list from the layout.
        auto *header = section->title->parentWidget();
        if (section->collapsed) {
            if (header->parentWidget() != section->frame) {
                header->setParent(section->frame);
                section->layout->insertWidget(0, header);
            }
            view->hide();
        } else {
            if (header->parentWidget() != view->viewport()) {
                section->layout->removeWidget(header);
                header->setParent(view->viewport());
            }
            view->show();
        }
        header->show();
    }

    void refreshGroups()
    {
        auto *model = original->model();
        static const auto groupFor = symbol<int (*)(const void *, const QModelIndex &)>(
            "_ZNK16KFilePlacesModel9groupTypeERK11QModelIndex");
        static const auto closest = symbol<QModelIndex (*)(const void *, const QUrl &)>(
            "_ZNK16KFilePlacesModel11closestItemERK4QUrl");
        if (!groupFor || !closest || !model || hiddenRole < 0 || groupHiddenRole < 0 || groupRole < 0)
            return;
        const QModelIndex current = closest(model, location);
        QStringList ids;
        QList<bool> visibleRows;
        const auto *registry = dolphinRegistry(model);
        const bool showAll = original->allPlacesShown();
        bool rearrange = false;
        for (int row = 0; row < model->rowCount(); ++row) {
            const auto index = model->index(row, 0);
            const auto group = groupFor(model, index);
            const auto id = groupId(group);
            const bool visible = showAll || index == current ||
                (!index.data(hiddenRole).toBool() && !index.data(groupHiddenRole).toBool());
            ids.append(id);
            visibleRows.append(visible && (!registry || !registry->excludedRows.contains(row)));
            if (group != 4 && group != 5 && !sections.contains(id) && (visible || id == placesId())) {
                createGroup(id, index.data(groupRole).toString(), group);
                rearrange = true;
            }
        }
        for (auto it = sections.cbegin(); it != sections.cend(); ++it) {
            auto *section = it.value();
            if (!section->view)
                continue;
            auto *view = section->view;
            const QString &id = it.key();
            if (view != original) {
                if (view->allPlacesShown() != showAll)
                    view->setShowAll(showAll);
                if (view->iconSize() != original->iconSize())
                    view->setIconSize(original->iconSize());
                view->setDragAutoActivationDelay(original->dragAutoActivationDelay());
            }
            QList<int> visible;
            for (int row = 0; row < ids.size(); ++row) {
                if (ids[row] == id && visibleRows[row])
                    visible.append(row);
            }
            const bool displayed = !visible.isEmpty();
            if (section->frame->isHidden() == displayed)
                section->frame->setVisible(displayed);
            for (int row = 0; row < ids.size(); ++row) {
                const bool hidden = ids[row] != id || !visibleRows[row];
                if (view->isRowHidden(row) != hidden)
                    view->setRowHidden(row, hidden);
            }
            if (!displayed || section->collapsed)
                continue;

            int height = 0;
            for (int row : visible)
                height += qMax(0, view->sizeHintForRow(row)) + view->spacing() * 2;
            const int headerHeight = view->fontMetrics().height() + 3 * (4 + view->spacing());
            auto *header = section->title->parentWidget();
            header->setGeometry(0, 0, view->viewport()->width(), headerHeight);
            header->raise();
            if (view->height() != height)
                view->setFixedHeight(height);
            if (view->verticalScrollMode() != QAbstractItemView::ScrollPerPixel)
                view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        }
        if (rearrange)
            arrange();
        else
            updateComputerSeparator();
    }

    void updateComputerSeparator()
    {
        const auto visible = visibleIds();
        computerSeparator->setVisible((unified || location != dolphinComputerUrl()) && !visible.isEmpty()
                                      && visible.constLast() != computerId());
    }

    void arrange()
    {
        int position = 0;
        for (const auto &id : order) {
            if (auto *section = sections.value(id)) {
                layout->removeWidget(section->frame);
                layout->insertWidget(position++, section->frame);
            }
        }
        updateComputerSeparator();
    }

    QStringList visibleIds() const
    {
        QStringList visible;
        for (const auto &id : order) {
            if (auto *section = sections.value(id); section && !section->frame->isHidden())
                visible.append(id);
        }
        return visible;
    }

    using Positions = QMap<QString, int>;

    Positions positions() const
    {
        Positions result;
        for (const auto &id : visibleIds())
            result.insert(id, sections.value(id)->frame->y());
        return result;
    }

    void animateSections(const Positions &from, const Positions &to)
    {
        shift.stop();
        origins = from;
        destinations = to;
        shift.move(0., false);
        shift.move(1., designFlag("fxSection"));
    }

    void paintPositions(qreal progress)
    {
        for (auto it = destinations.cbegin(); it != destinations.cend(); ++it) {
            auto *frame = sections.value(it.key())->frame;
            const int from = origins.value(it.key(), it.value());
            const int y = qRound(from + (it.value() - from) * progress);
            if (frame->y() != y)
                frame->move(frame->x(), y);
        }
        if (!landing.isEmpty()) {
            auto *frame = sections.value(landing)->frame;
            if (progress < 1.) {
                const int shown = qRound(lift->gap() + (frame->height() - lift->gap()) * progress);
                frame->setMask(QRegion(0, 0, frame->width(), qMax(1, shown)));
                lift->settle(frame->mapTo(scroll->viewport(), QPoint()).y(), progress);
            } else {
                frame->clearMask();
                lift->hide();
                landing.clear();
            }
        }
        if (progress >= 1. && !dragging && !layout->isEnabled()) {
            layout->setEnabled(true);
            layout->invalidate();
            layout->activate();
        }
    }

    void finishTransition()
    {
        if (shift.state() == QAbstractAnimation::Running)
            shift.move(1., false);
    }

    void trackPointer(QAbstractButton *button, const QPoint &global)
    {
        if (!moved && (global - startPoint).manhattanLength() >= QApplication::startDragDistance()) {
            moved = true;
            if (!dragging)
                beginDrag(button);
        }
        if (dragging)
            placeDrag(global);
    }

    void beginDrag(QAbstractButton *button)
    {
        hold.stop();
        finishTransition();
        layout->activate();
        dragging = true;
        button->setDown(false);
        button->setCursor(Qt::ClosedHandCursor);
        auto *section = sections.value(pressed);
        const auto title = section->title->text().remove(QLatin1Char('&'));
        lift->pickUp(title);
        // Keep the grab, the model and the real height of every section.
        // Freeze layout only while manually positioning sibling widgets.
        layout->setEnabled(false);
        originalIndex = visibleIds().indexOf(pressed);
        slotIndex = -1;
        section->frame->move(section->frame->x(), -section->frame->height() - 8);
    }

    void placeDrag(const QPoint &global)
    {
        auto *viewport = scroll->viewport();
        const auto point = viewport->mapFromGlobal(global);
        lastGlobal = global;
        targetValid = viewport->rect().contains(point);
        auto *bar = scroll->verticalScrollBar();
        const int edge = qMin(36, viewport->height() / 4);
        const int distance = qMin(point.y(), viewport->height() - point.y());
        scrollStep = moved && targetValid && distance < edge ?
            (point.y() < edge ? -1 : 1) * qBound(2, (edge - distance) / 2, 14) : 0;
        if (scrollStep && bar->maximum() > 0) {
            if (!autoScroll.isActive())
                autoScroll.start();
        } else {
            autoScroll.stop();
        }

        auto candidates = visibleIds();
        candidates.removeAll(pressed);
        const int top = layout->contentsMargins().top();
        int slot = 0;
        int y = top;
        // Test against stable midpoints, not the current animated positions.
        // A little hysteresis prevents repeated swaps near a boundary.
        for (const auto &id : candidates) {
            const int height = sections.value(id)->frame->height();
            const int midpoint = y + (height + lift->gap()) / 2;
            const int margin = slotIndex < 0 ? 0 : slotIndex > slot ? -4 : 4;
            if (contents->mapFromGlobal(global).y() < midpoint + margin)
                break;
            ++slot;
            y += height;
        }
        if (!moved || !targetValid)
            slot = qBound(0, originalIndex, int(candidates.size()));
        if (slot != slotIndex || candidates != neighbors) {
            neighbors = candidates;
            slotIndex = slot;
            before = candidates.value(slot);
            after = candidates.value(slot - 1);
            Positions targets;
            y = top;
            for (int i = 0; i <= candidates.size(); ++i) {
                if (i == slot) {
                    slotY = y;
                    y += lift->gap();
                }
                if (i < candidates.size()) {
                    auto *frame = sections.value(candidates.at(i))->frame;
                    targets.insert(candidates.at(i), y);
                    y += frame->height();
                }
            }
            animateSections(positions(), targets);
        }
        lift->follow(point.y(), contents->mapTo(viewport, QPoint(0, slotY)).y(), targetValid);
    }

    void stopDrag(QAbstractButton *button, bool commit = false)
    {
        const auto id = pressed;
        const bool moving = dragging;
        pressed.clear();
        activeTitle.clear();
        hold.stop();
        moved = false;
        qApp->removeEventFilter(this);
        autoScroll.stop();
        dragging = false;
        if (moving) {
            shift.stop();
            auto from = positions();
            from.insert(id, slotY);
            layout->setEnabled(true);
            if (commit && targetValid && slotIndex != originalIndex)
                move(id, before, after);
            layout->invalidate();
            layout->activate();
            const auto to = positions();
            if (to.contains(id) && scroll->isVisible()) {
                landing = id;
                layout->setEnabled(false);
                animateSections(from, to);
            } else {
                lift->hide();
            }
        }
        targetValid = false;
        if (QWidget::mouseGrabber() == button)
            button->releaseMouse();
        button->setDown(false);
        button->setCursor(Qt::PointingHandCursor);
    }

    void moveStep(const QString &id, int step)
    {
        if (dragging)
            return;
        const auto visible = visibleIds();
        const auto next = visible.indexOf(id) + step;
        if (next < 0 || next >= visible.size())
            return;
        finishTransition();
        const auto from = positions();
        move(id, step < 0 ? visible[next] : QString(), step > 0 ? visible[next] : QString());
        layout->activate();
        const auto to = positions();
        sections.value(id)->frame->raise();
        layout->setEnabled(false);
        animateSections(from, to);
    }


    void move(const QString &id, const QString &beforeId, const QString &afterId)
    {
        if (beforeId.isEmpty() && afterId.isEmpty())
            return;
        QSettings settings(settingsPath(), QSettings::IniFormat);
        auto next = readOrder();
        next.removeAll(id);
        const auto position = beforeId.isEmpty() ? next.indexOf(afterId) + 1 : next.indexOf(beforeId);
        next.insert(qBound<qsizetype>(0, position, next.size()), id);
        settings.setValue(QStringLiteral("ordre"), next);
        settings.sync();
        order = next;
        arrange();
    }

public:
    ~DolphinSidebar() override { qDeleteAll(sections); }
};
