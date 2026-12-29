QUrl dolphinComputerUrl()
{
    const auto data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    return QUrl::fromLocalFile(QDir(data).filePath(QStringLiteral("dolphin/locations/Ce PC")));
}

class DolphinFileFrame final : public QFrame
{
public:
    using QFrame::QFrame;

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QFrame::resizeEvent(event);
        QPainterPath corners;
        corners.addRoundedRect(QRectF(rect()), 10, 10);
        setMask(QRegion(corners.toFillPolygon().toPolygon()));
    }
};

class DolphinComputerBadge final : public QWidget
{
public:
    DolphinComputerBadge(const DolphinDrive &source, QWidget *parent)
        : QWidget(parent), kind(kindFor(source)), glyph(iconFor(source, kind))
    {
        setFixedSize(41, 41);
    }

    void setHover(qreal value)
    {
        lift = value;
        update();
    }

    void setExplorer(bool enabled)
    {
        if (explorer != enabled) {
            explorer = enabled;
            update();
        }
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        if (lift > 0. && dolphinMotionEnabled(this)) {
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.translate(0., -1.5 * lift);
        }
        if (explorer && kind != Disk) {
            paintNetworkBadge(painter);
            return;
        }
        if (kind != Phone) {
            glyph.paint(&painter, rect());
            return;
        }
        // Use the theme's phone silhouette with the same lilac as the share icon.
        auto pixmap = glyph.pixmap(size(), devicePixelRatioF());
        if (pixmap.isNull())
            return;
        QPainter ink(&pixmap);
        ink.setCompositionMode(QPainter::CompositionMode_SourceIn);
        ink.fillRect(QRectF(QPointF(), pixmap.deviceIndependentSize()),
                     palette().base().color().lightnessF() < .5 ? QColor(165, 165, 239) : QColor(86, 79, 159));
        ink.end();
        painter.drawPixmap(rect(), pixmap);
    }

private:
    qreal lift = 0.;
    enum Kind { Disk, Phone, Music, Server };

    static Kind kindFor(const DolphinDrive &source)
    {
        if (dolphinKdeConnect(source.root))
            return Phone;
        if (source.kind != DolphinDrive::Network)
            return Disk;
        return source.name.compare(QLatin1String("Music"), Qt::CaseInsensitive) == 0 ||
               source.name.compare(QLatin1String("Musique"), Qt::CaseInsensitive) == 0 ? Music : Server;
    }

    static QIcon iconFor(const DolphinDrive &source, Kind kind)
    {
        const auto fallback = dolphinSidebarDriveIcon(source);
        if (kind == Phone)
            return QIcon::fromTheme(QStringLiteral("phone-symbolic"), QIcon::fromTheme(QStringLiteral("phone"), fallback));
        if (kind == Music)
            return QIcon::fromTheme(QStringLiteral("folder-music"), fallback);
        return fallback;
    }

    // Draw in logical coordinates, including when a display uses fractional scaling.
    void paintNetworkBadge(QPainter &painter) const
    {
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(width() / 48., height() / 48.);
        painter.setPen(Qt::NoPen);
        if (kind == Phone) {
            painter.setBrush(QColor(193, 205, 217));
            painter.drawRoundedRect(QRectF(11, 1, 26, 46), 4, 4);
            painter.setBrush(QColor(21, 28, 35));
            painter.drawRoundedRect(QRectF(12, 2, 24, 44), 3, 3);
            QLinearGradient display(14, 6, 32, 38);
            display.setColorAt(0, QColor(121, 218, 253));
            display.setColorAt(.55, QColor(12, 154, 250));
            display.setColorAt(1, QColor(17, 103, 226));
            painter.setBrush(display);
            painter.drawRoundedRect(QRectF(14, 6, 20, 35), 1.5, 1.5);
            painter.setBrush(QColor(140, 157, 167));
            painter.drawRoundedRect(QRectF(20, 3.5, 8, 1), .5, .5);
            painter.drawRoundedRect(QRectF(19, 43, 10, 1), .5, .5);
            return;
        }

        painter.setPen(QPen(QColor(159, 180, 203), 2, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(24, 32, 24, 43);
        painter.drawLine(7, 43, 41, 43);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(112, 211, 243));
        painter.drawRoundedRect(QRectF(19, 40, 10, 6), 1.5, 1.5);
        QLinearGradient face(0, 4, 0, 35);
        if (kind == Music) {
            painter.setBrush(QColor(232, 161, 17));
            painter.drawRoundedRect(QRectF(2, 3, 20, 15), 3, 3);
            face.setColorAt(0, QColor(255, 232, 111));
            face.setColorAt(1, QColor(255, 192, 27));
            painter.setBrush(face);
            painter.drawRoundedRect(QRectF(2, 8, 44, 28), 3, 3);
            const QColor note(110, 82, 176);
            painter.setPen(QPen(note, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.drawLine(19, 28, 19, 18);
            painter.drawLine(19, 18, 30, 15);
            painter.drawLine(30, 15, 30, 25);
            painter.setPen(Qt::NoPen);
            painter.setBrush(note);
            painter.drawEllipse(QRectF(13, 26, 7, 5));
            painter.drawEllipse(QRectF(24, 23, 7, 5));
            return;
        }
        face.setColorAt(0, QColor(229, 236, 247));
        face.setColorAt(.3, QColor(162, 175, 198));
        face.setColorAt(1, QColor(82, 94, 114));
        painter.setBrush(face);
        painter.drawRoundedRect(QRectF(3, 4, 42, 32), 5, 5);
        for (int y : {13, 20, 27}) {
            painter.setBrush(QColor(58, 70, 90));
            painter.drawRoundedRect(QRectF(7, y, 34, 3.5), 1.5, 1.5);
            painter.setBrush(QColor(73, 203, 255));
            painter.drawEllipse(QRectF(36, y, 3.5, 3.5));
        }
    }

    bool explorer = false;
    const Kind kind;
    const QIcon glyph;
};

class DolphinComputerMeter final : public QProgressBar
{
public:
    explicit DolphinComputerMeter(QWidget *parent) : QProgressBar(parent)
    {
        fill.setObjectName(QStringLiteral("DolphinMeterFill"));
    }

    void reveal(bool first) { fill.move(1., first); }

    void setHighlight(qreal value)
    {
        highlight = value;
        update();
    }

    void setCapacity(qint64 available, qint64 total, QLabel *caption)
    {
        freeBytes = available;
        totalBytes = total;
        setValue(qRound(1000. * (total - available) / double(total)));
        updateCaption(caption);
    }

    void setExplorer(bool enabled, QLabel *caption)
    {
        if (explorer == enabled)
            return;
        explorer = enabled;
        setFixedHeight(6);
        if (totalBytes > 0)
            updateCaption(caption);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        const qreal radius = explorer ? 1.5 : height() / 2.;
        painter.setBrush(explorer ? QColor(74, 78, 86)
                                  : dolphinMixColor(palette().base().color(), palette().text().color(), .16));
        painter.drawRoundedRect(rect(), radius, radius);
        if (value() > 0 && fill.value() > 0.) {
            const auto used = qBound(3., width() * fill.value() * value() / qreal(maximum()), qreal(qMax(3, width())));
            painter.setBrush(explorer ? QBrush(dolphinMixColor(QColor(70, 170, 250), QColor(138, 202, 255), highlight)) : palette().link());
            const auto x = isRightToLeft() ? width() - used : 0.;
            painter.drawRoundedRect(QRectF(x, 0, used, height()), radius, radius);
        }
    }

private:
    // Keep the original quantities for lossless theme switches, without another KIO request.
    void updateCaption(QLabel *caption) const
    {
        const auto quantity = [this](qint64 bytes) {
            qint64 units = bytes;
            while (units >= 1000)
                units /= 1000;
            const int decimals = explorer && units >= 100 ? 0 : 2;
            return QLocale().formattedDataSize(bytes, decimals, QLocale::DataSizeSIFormat).replace(QLatin1Char(' '), QChar::Nbsp);
        };
        caption->setText(label("%1 free of %2").arg(quantity(freeBytes), quantity(totalBytes)));
    }

    bool explorer = false;
    qreal highlight = 0.;
    DolphinTransition fill{this, 350, [this](qreal) { update(); }};
    qint64 freeBytes = 0;
    qint64 totalBytes = 0;
};

class DolphinVolumeButton final : public QPushButton
{
public:
    explicit DolphinVolumeButton(QWidget *parent) : QPushButton(parent),
        hover(this, 120, [this](qreal value) {
            if (meter)
                meter->setHighlight(value);
            if (badge)
                badge->setHover(value);
            update();
        })
    {
        hover.setObjectName(QStringLiteral("DolphinVolumeHover"));
    }

    std::function<void(bool)> relay;
    DolphinComputerMeter *meter = nullptr;
    DolphinComputerBadge *badge = nullptr;

    void highlight(bool on)
    {
        if (lit == on)
            return;
        lit = on;
        hover.move(on ? 1. : 0.);
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        QPushButton::enterEvent(event);
        if (isEnabled()) {
            pointer.begin();
            highlight(true);
            relay(true);
        }
    }

    void leaveEvent(QEvent *event) override
    {
        QPushButton::leaveEvent(event);
        pointer.end();
    }

    void hideEvent(QHideEvent *event) override
    {
        pointer.end();
        highlight(false);
        QPushButton::hideEvent(event);
    }

    void paintEvent(QPaintEvent *event) override
    {
        QPushButton::paintEvent(event);
        if (!isEnabled() || hover.value() <= 0.)
            return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        auto tint = palette().link().color();
        tint.setAlphaF(.13 * hover.value());
        painter.setBrush(tint);
        tint.setAlphaF(.34 * hover.value());
        painter.setPen(tint);
        const auto radius = explorerTheme() ? 5 : 10;
        painter.drawRoundedRect(QRectF(rect()).adjusted(1., 1., -1., -1.), radius, radius);
    }

private:
    DolphinTransition hover;
    bool lit = false;
    DolphinHoverGuard pointer{this, [this] {
        highlight(false);
        relay(false);
    }};
};

class DolphinVolumeHeading final : public QPushButton
{
public:
    explicit DolphinVolumeHeading(QWidget *parent) : QPushButton(parent),
        turn(this, 155, [this](qreal) { update(); }),
        hover(this, 120, [this](qreal) { update(); })
    {
        setObjectName(QStringLiteral("DolphinVolumeHeading"));
        hover.setObjectName(QStringLiteral("DolphinHeadingHover"));
        setCheckable(true);
        setFlat(true);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        setMinimumHeight(qMax(28, fontMetrics().height() + 8));
        connect(this, &QPushButton::toggled, this, [this](bool closed) {
            turn.move(closed ? 1. : 0., isVisible());
        });
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        QPushButton::enterEvent(event);
        pointer.begin();
        hover.move(1.);
    }

    void leaveEvent(QEvent *event) override
    {
        QPushButton::leaveEvent(event);
        pointer.end();
    }

    void hideEvent(QHideEvent *event) override
    {
        pointer.end();
        hover.move(0., false);
        QPushButton::hideEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        const auto accent = palette().link().color();
        const bool keyboard = hasFocus() && window()->property("dolphinKeyboardNavigation").toBool();
        if (hover.value() > 0. || keyboard) {
            auto tint = accent;
            tint.setAlpha(keyboard ? 18 : qRound(18 * hover.value()));
            painter.setBrush(tint);
            painter.setPen(keyboard ? QPen(accent) : QPen(Qt::NoPen));
            painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 5, 5);
        }
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(accent, 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        dolphinChevron(painter, QPointF(isRightToLeft() ? width() - 11 : 11, height() / 2.),
                       isRightToLeft(), 1. - turn.value());
    }

private:
    DolphinTransition turn, hover;
    DolphinHoverGuard pointer{this, [this] { hover.move(0.); }};
};


class DolphinComputerView final : public QScrollArea
{
public:
    DolphinComputerView(QAbstractItemModel *places, std::function<void(int, int)> setCounts, DolphinDriveAction open,
                        DolphinDriveAction newTab, QWidget *parent)
        : QScrollArea(parent), updateCounts(std::move(setCounts)), navigate(std::move(open)),
          openTab(std::move(newTab)), refresh(this)
    {
        setObjectName(QStringLiteral("DolphinComputerView"));
        setAccessibleName(label("This PC"));
        setWidgetResizable(true);
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *page = new QWidget;
        page->setObjectName(QStringLiteral("DolphinComputerPage"));
        body = new QVBoxLayout(page);
        body->setContentsMargins(12, 18, 12, 12);
        addSection(drives, "Internal volumes");
        addSection(networks, "Network drives");
        addSection(removable, "USB drives");
        addSection(offline, "Unmounted volumes", true);
        empty = new QLabel(page);
        empty->setObjectName(QStringLiteral("DolphinComputerEmpty"));
        empty->setWordWrap(true);
        body->addWidget(empty);
        body->addStretch();
        setWidget(page);
        refreshTheme();

        refresh.setSingleShot(true);
        refresh.setInterval(45);
        connect(&refresh, &QTimer::timeout, this, [this] { rebuild(); });
        mountWatch.setInterval(3000);
        connect(&mountWatch, &QTimer::timeout, this, [this] {
            if (isVisible() && mounts != readDolphinMounts())
                rebuild();
        });
        bindPlaces(places);
    }

    void refreshTheme()
    {
        const bool enabled = explorerTheme();
        if (enabled == explorer)
            return;
        explorer = enabled;
        // Scope overrides to the drive page. Clearing the sheet restores the inherited style.
        widget()->setStyleSheet(explorer ? QStringLiteral(
            "QPushButton#DolphinComputerCard { background: transparent; border: 1px solid transparent;"
            " border-radius: 5px; padding: 0; }"
            "QPushButton#DolphinComputerCard:enabled:pressed { background: rgba(145, 196, 241, 49); }"
            "QPushButton#DolphinComputerCard[dolphinKeyboardFocus=\"true\"]:focus { border-color: #9ed5ff; }"
            "QLabel#DolphinComputerHeading, QLabel#DolphinComputerCount { color: #a4caef; padding: 0; }"
            "QLabel#DolphinComputerCount { font-weight: 600; padding-right: 5px; }"
            "QFrame#DolphinComputerRule { background: #495463; border: 0; }"
            "QLabel#DolphinComputerDescription, QLabel#DolphinComputerFree,"
            "QLabel#DolphinComputerUnmounted { color: #d3d4d7; background: transparent; }")
            : QString());
        body->setContentsMargins(explorer ? QMargins(15, 11, 15, 12) : QMargins(12, 18, 12, 12));
        for (auto *section : {&drives, &networks, &removable, &offline}) {
            section->header->setSpacing(explorer ? 5 : 13);
            for (const auto &card : std::as_const(section->cards))
                applyCardTheme(card);
        }
        if (!drives.cards.isEmpty() || !networks.cards.isEmpty() || !removable.cards.isEmpty() || !offline.cards.isEmpty())
            present();
    }

    std::function<void(const std::optional<DolphinDrive> &)> onCardHover;

    void highlightDrive(const std::optional<DolphinDrive> &drive)
    {
        if (!isVisible())
            return;
        for (const auto *section : {&drives, &networks, &removable, &offline})
            for (const auto &card : section->cards)
                card.button->highlight(drive && card.drive == *drive && card.button->isVisible());
    }

    int unmountedCount() const { return offline.cards.size(); }

    void setFilter(const QString &text)
    {
        const auto query = text.trimmed();
        if (query == filter)
            return;
        filter = query;
        for (auto *section : {&drives, &networks, &removable, &offline})
            section->filterClosed = false;
        present();
    }

    void setListMode(bool enabled)
    {
        if (listMode == enabled)
            return;
        listMode = enabled;
        present();
    }

    void setSortMode(int mode)
    {
        mode = mode == 1 || mode == 2 ? mode : 0;
        if (sortMode == mode)
            return;
        sortMode = mode;
        present();
    }

    void bindPlaces(QAbstractItemModel *places)
    {
        if (model || !places)
            return;
        model = places;
        reload();
        const auto update = [this] { if (isVisible() && !refresh.isActive()) refresh.start(); };
        connect(model, &QAbstractItemModel::dataChanged, this, update);
        connect(model, &QAbstractItemModel::rowsInserted, this, update);
        connect(model, &QAbstractItemModel::rowsRemoved, this, update);
        connect(model, &QAbstractItemModel::rowsMoved, this, update);
        connect(model, &QAbstractItemModel::modelReset, this, update);
        connect(model, &QAbstractItemModel::layoutChanged, this, update);
        connect(model, &QObject::destroyed, this, update);
        if (auto *source = qobject_cast<KFilePlacesModel *>(model))
            connect(source, &KFilePlacesModel::reloaded, this, update);
    }

    void reload()
    {
        if (isVisible())
            refresh.start();
    }

protected:
    void showEvent(QShowEvent *event) override
    {
        QScrollArea::showEvent(event);
        revealedVolumes.clear();
        mountWatch.start();
        rebuild();
    }

    void hideEvent(QHideEvent *event) override
    {
        refresh.stop();
        mountWatch.stop();
        QScrollArea::hideEvent(event);
    }

    void resizeEvent(QResizeEvent *event) override
    {
        QScrollArea::resizeEvent(event);
        arrange();
    }

    void changeEvent(QEvent *event) override
    {
        QScrollArea::changeEvent(event);
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
            QTimer::singleShot(0, this, [this] { arrange(); });
    }

private:
    struct Card {
        DolphinVolumeButton *button;
        QToolButton *options;
        QLabel *percent;
        DolphinComputerBadge *icon;
        QVBoxLayout *text;
        QToolButton *action;
        DolphinComputerMeter *meter;
        QLabel *caption;
        QLabel *node;
        QString name;
        QString searchText;
        DolphinDrive drive;
    };

    struct Section {
        QWidget *group = nullptr;
        QGridLayout *grid = nullptr;
        QLabel *count = nullptr;
        QHBoxLayout *header = nullptr;
        QList<Card> cards;
        QList<int> visible;
        int columns = 0;
        DolphinVolumeHeading *toggle = nullptr;
        DolphinFold *fold = nullptr;
        bool closed = false;
        bool filterClosed = false;
    };

    QPointer<QAbstractItemModel> model;
    const std::function<void(int, int)> updateCounts;
    QVBoxLayout *body = nullptr;
    QLabel *empty = nullptr;
    QString filter;
    int sortMode = 0;
    bool listMode = false;
    bool arranging = false;
    bool explorer = false;
    const DolphinDriveAction navigate;
    const DolphinDriveAction openTab;
    QSet<QUrl> revealedVolumes;
    QTimer refresh;
    QTimer mountWatch;
    DolphinMounts mounts;
    Section drives;
    Section networks;
    Section removable;
    Section offline;

    static void emphasize(QLabel *label)
    {
        auto font = label->font();
        if (font.pointSizeF() > 0)
            font.setPointSizeF(font.pointSizeF() + 1);
        else if (font.pixelSize() > 0)
            font.setPixelSize(font.pixelSize() + 1);
        font.setWeight(QFont::Bold);
        label->setFont(font);
    }

    void addSection(Section &data, const char *name, bool closed = false)
    {
        auto *group = new QWidget(body->parentWidget());
        auto *section = new QVBoxLayout(group);
        section->setContentsMargins(0, 0, 0, 0);
        auto *toggle = new DolphinVolumeHeading(group);
        auto *header = new QHBoxLayout(toggle);
        header->setSpacing(13);
        header->setContentsMargins(23, 1, 3, 1);
        auto *heading = new DolphinElidedLabel(Qt::ElideRight, toggle);
        heading->setObjectName(QStringLiteral("DolphinComputerHeading"));
        heading->setText(label(name));
        heading->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        heading->setMinimumWidth(0);
        emphasize(heading);
        header->addWidget(heading);
        auto *count = new QLabel(toggle);
        count->setObjectName(QStringLiteral("DolphinComputerCount"));
        header->addWidget(count);
        auto *rule = new QFrame(toggle);
        rule->setObjectName(QStringLiteral("DolphinComputerRule"));
        rule->setFixedHeight(1);
        header->addWidget(rule, 1);
        for (auto *child : toggle->findChildren<QWidget *>())
            child->setAttribute(Qt::WA_TransparentForMouseEvents);
        section->addWidget(toggle);
        auto *fold = new DolphinFold(group);
        auto *grid = new QGridLayout(fold);
        grid->setSizeConstraint(QLayout::SetNoConstraint);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setHorizontalSpacing(12);
        section->addWidget(fold);
        body->addWidget(group, 0, Qt::AlignTop);
        data.group = group;
        data.grid = grid;
        data.header = header;
        data.count = count;
        data.toggle = toggle;
        data.fold = fold;
        data.closed = closed;
        toggle->setAccessibleName(label(name));
        toggle->setChecked(closed);
        fold->setClosed(closed, false);
        connect(toggle, &QPushButton::clicked, this, [this, &data](bool hide) {
            (filter.isEmpty() ? data.closed : data.filterClosed) = hide;
            data.fold->setClosed(hide, true);
            describe(data);
        });
    }

    static void describe(Section &section)
    {
        const auto text = label(section.toggle->isChecked() ? "Expand %1" : "Collapse %1")
                              .arg(section.toggle->accessibleName());
        section.toggle->setToolTip(text);
        section.toggle->setAccessibleDescription(text + QStringLiteral(" · ") + section.count->text());
    }

    static void clear(Section &section)
    {
        // Filtered cards are detached from the grid but still own their KIO jobs.
        for (const auto &card : std::as_const(section.cards))
            delete card.button;
        section.cards.clear();
        section.visible.clear();
        section.columns = 0;
    }

    enum class DeviceAction { None, Mount, Eject, Unmount };

    DeviceAction deviceAction(const DolphinDrive &drive) const
    {
        auto *places = qobject_cast<KFilePlacesModel *>(model.data());
        if (!places || drive.busy || !drive.index.isValid() || drive.index.model() != places ||
            drive.kind == DolphinDrive::Network || !places->isDevice(drive.index))
            return DeviceAction::None;
        if (drive.needsMount && places->setupNeeded(drive.index))
            return DeviceAction::Mount;
        if (!drive.needsMount && drive.kind == DolphinDrive::Removable) {
            if (places->isEjectAllowed(drive.index))
                return DeviceAction::Eject;
            if (places->isTeardownAllowed(drive.index))
                return DeviceAction::Unmount;
        }
        return DeviceAction::None;
    }

    QToolButton *addDeviceAction(const DolphinDrive &drive, QPushButton *button)
    {
        const auto operation = deviceAction(drive);
        if (operation == DeviceAction::None)
            return nullptr;
        auto *action = new QToolButton(button);
        const bool mounting = operation == DeviceAction::Mount;
        action->setObjectName(mounting ? QStringLiteral("DolphinComputerMount") : QStringLiteral("DolphinComputerEject"));
        action->setFocusPolicy(Qt::StrongFocus);
        action->setAccessibleName(label(mounting ? "Mount" : operation == DeviceAction::Eject ? "Eject" : "Unmount"));
        action->setToolTip(action->accessibleName());
        if (mounting) {
            action->setText(action->accessibleName());
            action->setMinimumSize(76, 27);
        } else {
            action->setIcon(QIcon::fromTheme(QStringLiteral("media-eject-symbolic"),
                                             QIcon::fromTheme(QStringLiteral("media-eject"))));
            if (action->icon().isNull())
                action->setText(QStringLiteral("⏏"));
            action->setIconSize(QSize(16, 16));
            action->setFixedSize(34, 26);
        }
        connect(action, &QToolButton::clicked, this, [this, drive, operation] {
            // Both the mount and the permitted operation can change after rendering.
            if (!dolphinDriveCurrent(drive) || deviceAction(drive) != operation)
                return;
            if (operation == DeviceAction::Mount) {
                withDolphinDrive(drive, this, [this](const DolphinDrive &) { reload(); });
            } else if (auto *places = qobject_cast<KFilePlacesModel *>(model.data())) {
                if (operation == DeviceAction::Eject)
                    places->requestEject(drive.index);
                else
                    places->requestTeardown(drive.index);
            }
        });
        return action;
    }

    void applyCardTheme(const Card &card) const
    {
        card.icon->setExplorer(explorer);
        card.meter->setExplorer(explorer, card.caption);
        card.options->setFixedSize(explorer ? 25 : 30, explorer ? 26 : 30);
        if (card.node)
            card.node->setVisible(!explorer);
        if (!card.percent->text().isEmpty())
            card.button->setAccessibleDescription(card.percent->text() + QStringLiteral(", ") + card.caption->text());
    }

    void addCard(Section &section, const DolphinDrive &drive)
    {
        QString device;
        const auto name = dolphinVolumeName(drive, device);
        if (!drive.blockName.isEmpty())
            device = drive.blockName;
        const auto &url = drive.root;
        const auto details = drive.details;
        auto *button = new DolphinVolumeButton(section.fold);
        button->relay = [this, drive](bool on) {
            if (onCardHover)
                onCardHover(on ? std::optional<DolphinDrive>(drive) : std::nullopt);
        };
        button->setObjectName(QStringLiteral("DolphinComputerCard"));
        const auto location = dolphinDriveLocation(url);
        button->setProperty("computerLocation", location);
        button->setProperty("driveKind", QString::fromLatin1(
            drive.kind == DolphinDrive::System ? "system" : drive.kind == DolphinDrive::Network ? "network" :
            drive.kind == DolphinDrive::Removable ? "removable" : "local"));
        button->setProperty("driveUrl", url.adjusted(QUrl::RemovePassword));
        button->setEnabled(!drive.busy);
        button->setAccessibleName(name);
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
        auto *row = new QHBoxLayout(button);
        auto *icon = new DolphinComputerBadge(drive, button);
        button->badge = icon;
        icon->setAttribute(Qt::WA_TransparentForMouseEvents);
        row->addWidget(icon);
        auto *text = new QVBoxLayout;
        text->setSpacing(5);
        text->setAlignment(Qt::AlignVCenter);
        row->addLayout(text, 1);
        auto *title = new DolphinElidedLabel(Qt::ElideRight, button);
        title->setObjectName(QStringLiteral("DolphinComputerTitle"));
        emphasize(title);
        title->setAttribute(Qt::WA_TransparentForMouseEvents);
        title->setText(name);
        auto *top = new QHBoxLayout;
        top->setSpacing(6);
        top->addWidget(title, 1);
        text->addLayout(top);
        auto *percent = new QLabel(button);
        percent->setObjectName(QStringLiteral("DolphinComputerPercent"));
        percent->setAttribute(Qt::WA_TransparentForMouseEvents);
        percent->hide();
        top->addWidget(percent);
        auto *meter = new DolphinComputerMeter(button);
        meter->setAttribute(Qt::WA_TransparentForMouseEvents);
        button->meter = meter;
        meter->setRange(0, 1000);
        meter->setTextVisible(false);
        meter->setFixedHeight(6);
        meter->setAccessibleName(label("Used space"));
        meter->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        meter->hide();
        text->addWidget(meter);
        QLabel *node = nullptr;
        if (!device.isEmpty()) {
            node = new DolphinElidedLabel(Qt::ElideRight, button);
            node->setObjectName(QStringLiteral("DolphinComputerDevice"));
            node->setAttribute(Qt::WA_TransparentForMouseEvents);
            node->setText(device);
            text->addWidget(node);
        }
        // Keep both numbers and units readable when a large font meets a narrow pane.
        const bool network = drive.kind == DolphinDrive::Network;
        auto *caption = network ? new DolphinElidedLabel(Qt::ElideRight, button) : new QLabel(button);
        caption->setObjectName(drive.needsMount ? QStringLiteral("DolphinComputerUnmounted") :
                                                    QStringLiteral("DolphinComputerDescription"));
        caption->setAttribute(Qt::WA_TransparentForMouseEvents);
        caption->setTextFormat(Qt::PlainText);
        caption->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        caption->setWordWrap(!network);
        caption->setText(details);
        text->addWidget(caption);
        auto *action = addDeviceAction(drive, button);
        if (action)
            row->addWidget(action, 0, Qt::AlignVCenter);
        auto *options = new QToolButton(button);
        options->setObjectName(QStringLiteral("DolphinComputerOptions"));
        options->setIcon(QIcon::fromTheme(QStringLiteral("view-more-horizontal-symbolic")));
        if (options->icon().isNull())
            options->setText(QStringLiteral("…"));
        options->setIconSize(QSize(16, 16));
        options->setFixedSize(30, 30);
        options->setFocusPolicy(Qt::StrongFocus);
        options->setAutoRaise(true);
        row->addWidget(options, 0, Qt::AlignVCenter);
        options->setAccessibleName(label("Options for %1").arg(name));
        options->setToolTip(options->accessibleName());
        button->setAccessibleDescription(device.isEmpty() ? details : device + QStringLiteral(", ") + details);
        const auto path = dolphinKdeConnect(url) ? QString() : location;
        const auto tip = path.isEmpty() ? drive.name : drive.name + QLatin1Char('\n') + path;
        button->setToolTip(drive.offlineVolume()
            ? Qt::convertFromPlainText(label("Volume details") + QLatin1Char('\n') + drive.name)
            : Qt::mightBeRichText(tip) ? Qt::convertFromPlainText(tip) : tip);
        const auto search = QStringList{drive.name, name, device, details, path}.join(QLatin1Char('\n'));
        section.cards.append({button, options, percent, icon, text, action, meter, caption, node, name, search, drive});
        if (explorer)
            applyCardTheme(section.cards.constLast());
        // Never block the GUI on statvfs, and never contact a saved network
        // location just because its card became visible. KIO owns the worker.
        if (!drive.needsMount && !drive.busy && drive.kind != DolphinDrive::Network &&
            url.isLocalFile() && !drive.mount.id.isEmpty()) {
            const auto target = drive.kind == DolphinDrive::System
                ? QUrl::fromLocalFile(dolphinSystemMount(mounts)) : url;
            auto *job = KIO::fileSystemFreeSpace(target);
            connect(button, &QObject::destroyed, job, [job] { job->kill(); });
            QTimer::singleShot(5000, job, [job] { job->kill(); });
            connect(job, &KJob::result, button, [this, drive, job, button, caption, percent, meter, url] {
                if (job->error() || !isVisible() || !dolphinDriveCurrent(drive))
                    return;
                const auto total = static_cast<qint64>(job->size());
                const auto free = static_cast<qint64>(job->availableSize());
                if (total <= 0 || free < 0)
                    return;
                const auto available = qMin(free, total);
                const auto used = (total - available) / double(total);
                percent->setText(label("%1% used").arg(qRound(100. * used)));
                caption->setObjectName(QStringLiteral("DolphinComputerFree"));
                meter->setCapacity(available, total, caption);
                meter->show();
                meter->reveal(!revealedVolumes.contains(url));
                revealedVolumes.insert(url);
                button->setAccessibleDescription(percent->text() + QStringLiteral(", ") + caption->text());
                arrange();
            });
        }
        connect(button, &QPushButton::clicked, this, [this, drive] {
            if (drive.offlineVolume()) {
                dolphinVolumeInfo(this, drive);
                return;
            }
            openDolphinDrive(drive, this, [this](const QUrl &target) {
                if (isVisible())
                    navigate(target);
            });
        });
        button->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(button, &QWidget::customContextMenuRequested, this, [this, button, drive](const QPoint &point) {
            dolphinDriveMenu(this, button->mapToGlobal(point), drive, navigate, openTab);
        });
        connect(options, &QToolButton::clicked, this, [this, options, drive] {
            dolphinDriveMenu(this, options->mapToGlobal(QPoint(options->width() / 2, options->height() + 2)), drive, navigate, openTab);
        });
    }

    void rebuild()
    {
        const auto *focused = QApplication::focusWidget();
        const auto focusName = focused && widget()->isAncestorOf(focused) ? focused->accessibleName() : QString();
        if (onCardHover)
            onCardHover(std::nullopt);
        clear(drives);
        clear(networks);
        clear(removable);
        clear(offline);
        mounts = readDolphinMounts();
        for (const auto &drive : dolphinDriveEntries(model, mounts)) {
            auto &section = drive.offlineVolume() ? offline : drive.kind == DolphinDrive::Network ? networks :
                drive.kind == DolphinDrive::Removable ? removable : drives;
            addCard(section, drive);
        }
        present();
        if (!focusName.isEmpty()) {
            for (const auto *section : {&drives, &networks, &removable, &offline}) {
                for (int index : section->visible) {
                    const auto &card = section->cards.at(index);
                    if (card.button->accessibleName() == focusName)
                        card.button->setFocus(Qt::OtherFocusReason);
                    else if (card.options->accessibleName() == focusName)
                        card.options->setFocus(Qt::OtherFocusReason);
                }
            }
        }
    }

    // Sorting and filtering never reread mounts or restart capacity queries.
    void present()
    {
        QCollator collator;
        collator.setCaseSensitivity(Qt::CaseInsensitive);
        collator.setNumericMode(true);
        int total = 0;
        int shown = 0;
        body->setSpacing(explorer ? (listMode ? 10 : 14) : (listMode ? 12 : 21));
        QWidget *previous = nullptr;
        for (auto *section : {&drives, &networks, &removable, &offline}) {
            section->visible.clear();
            section->columns = 0;
            section->grid->setVerticalSpacing(explorer ? (listMode ? 2 : 5) : (listMode ? 6 : 13));
            section->group->layout()->setSpacing(explorer ? (listMode ? 4 : 7) : (listMode ? 6 : 11));
            for (int i = 0; i < section->cards.size(); ++i) {
                const auto &card = section->cards.at(i);
                const bool match = filter.isEmpty() || card.searchText.contains(filter, Qt::CaseInsensitive);
                section->grid->removeWidget(card.button);
                card.button->setVisible(match);
                if (match)
                    section->visible.append(i);
            }
            if (sortMode != 0) {
                std::stable_sort(section->visible.begin(), section->visible.end(), [&](int a, int b) {
                    const int order = collator.compare(section->cards.at(a).name, section->cards.at(b).name);
                    return sortMode == 1 ? order < 0 : order > 0;
                });
            }
            if (previous)
                QWidget::setTabOrder(previous, section->toggle);
            previous = section->toggle;
            for (const int index : std::as_const(section->visible)) {
                const auto &card = section->cards.at(index);
                if (previous)
                    QWidget::setTabOrder(previous, card.button);
                if (card.action) {
                    QWidget::setTabOrder(card.button, card.action);
                    QWidget::setTabOrder(card.action, card.options);
                } else {
                    QWidget::setTabOrder(card.button, card.options);
                }
                previous = card.options;
            }
            const auto count = QString::number(section->visible.size());
            section->count->setText(explorer ? QStringLiteral("(%1)").arg(count) : count);
            const bool closed = filter.isEmpty() ? section->closed : section->filterClosed;
            section->toggle->setChecked(closed);
            section->fold->setClosed(closed, false);
            describe(*section);
            section->group->setVisible(!section->visible.isEmpty());
            total += section->cards.size();
            shown += section->visible.size();
        }
        empty->setText(label("No matching drives"));
        empty->setVisible(shown == 0);
        arrange();
        if (updateCounts)
            updateCounts(total, shown);
    }

    void arrange()
    {
        if (arranging || !widget() || !drives.grid || !networks.grid || !removable.grid || !offline.grid)
            return;
        const QScopedValueRollback guard(arranging, true);
        const auto margins = body->contentsMargins();
        const int room = qMax(1, viewport()->width() - margins.left() - margins.right());
        const int gap = drives.grid->horizontalSpacing();
        for (auto *section : {&drives, &networks, &removable, &offline}) {
            const bool network = section == &networks;
            const int limit = listMode || section == &removable || section == &offline ? 1 :
                              network || (explorer && section->visible.size() == 3) ? 3 : 2;
            const int minimum = network || (explorer && limit == 3) ? qMax(258, fontMetrics().averageCharWidth() * 20 + 126)
                                        : qMax(314, fontMetrics().averageCharWidth() * 24 + 122);
            const int columns = qBound(1, (room + gap) / (minimum + gap), limit);
            const int used = qMin(columns, qMax(1, int(section->visible.size())));
            const int cell = (room - (used - 1) * gap) / used;
            const bool compact = listMode || cell < (explorer ? (network ? 248 : 346) : (network ? 242 : 303));
            const int badge = compact ? (explorer && !listMode && cell >= 286 ? 44 : 30)
                                      : explorer ? (network ? 48 : 52) : 44;
            const int classicHeight = listMode ? (network ? 53 : 60) : network ? 79 : section == &removable ? 83 : 89;
            const int explorerHeight = listMode ? (network ? 47 : 56) : network ? 64 : 70;
            const int height = explorer ? explorerHeight : classicHeight;
            const bool reflow = section->columns != used;
            if (reflow) {
                section->columns = used;
                for (int col = 0; col < 3; ++col)
                    section->grid->setColumnStretch(col, col < used ? 1 : 0);
            }
            int position = 0;
            for (const int index : std::as_const(section->visible)) {
                const auto &card = section->cards.at(index);
                auto *row = card.button->layout();
                if (explorer) {
                    const int vertical = listMode ? 2 : 5;
                    row->setContentsMargins(compact ? 7 : (network ? 16 : 20), vertical, 4, vertical);
                    row->setSpacing(compact ? 6 : (network ? 9 : 12));
                } else {
                    row->setContentsMargins(compact ? 7 : 11, listMode ? 4 : 8, compact ? 4 : 7, listMode ? 4 : 8);
                    row->setSpacing(compact ? 6 : 11);
                }
                card.icon->setFixedSize(badge, badge);
                card.icon->setVisible(cell >= 175);
                card.text->setSpacing(listMode ? 2 : explorer ? 4 : 5);
                if (card.action)
                    card.action->setVisible(cell >= 172 + card.action->sizeHint().width());
                if (!card.percent->text().isEmpty()) {
                    // Preserve the name first. The meter and accessible description always include usage.
                    const int actionWidth = card.action && !card.action->isHidden() ? card.action->width() + row->spacing() : 0;
                    const int threshold = 82 + badge + fontMetrics().averageCharWidth() * 11 +
                                          card.percent->sizeHint().width() + actionWidth;
                    card.percent->setVisible(!explorer && cell >= threshold);
                }
                const int needed = qMax(row->minimumSize().height(), row->totalHeightForWidth(cell));
                card.button->setMinimumHeight(qMax(height, needed));
                if (reflow) {
                    section->grid->removeWidget(card.button);
                    section->grid->addWidget(card.button, position / used, position % used);
                    ++position;
                }
            }
        }
    }
};
