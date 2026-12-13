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
        : QWidget(parent), glyph(source.icon), kind(source.kind)
    {
        setFixedSize(38, 38);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto ink = dolphinDriveInk(kind, palette());
        auto tile = ink;
        tile.setAlpha(49);
        QPainter background(this);
        background.setRenderHint(QPainter::Antialiasing);
        background.setPen(Qt::NoPen);
        background.setBrush(tile);
        background.drawRoundedRect(rect(), 9, 9);
        const QSize iconSize(20, 20);
        auto pixmap = glyph.pixmap(iconSize, devicePixelRatioF());
        if (pixmap.isNull())
            pixmap = QIcon::fromTheme(QStringLiteral("drive-harddisk")).pixmap(iconSize, devicePixelRatioF());
        if (pixmap.isNull())
            return;
        const auto size = pixmap.deviceIndependentSize();
        {
            QPainter tint(&pixmap);
            tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
            tint.fillRect(QRectF(QPointF(), size), ink);
        }
        background.drawPixmap(QPointF((width() - size.width()) / 2., (height() - size.height()) / 2.), pixmap);
    }

private:
    const QIcon glyph;
    const DolphinDrive::Kind kind;
};

class DolphinComputerMeter final : public QProgressBar
{
public:
    DolphinComputerMeter(DolphinDrive::Kind kind, QWidget *parent) : QProgressBar(parent), kind(kind) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(palette().base());
        painter.drawRoundedRect(rect(), height() / 2., height() / 2.);
        if (value() > 0) {
            const auto used = qBound(3., width() * value() / qreal(maximum()), qreal(qMax(3, width())));
            painter.setBrush(dolphinDriveInk(kind, palette()));
            const auto x = isRightToLeft() ? width() - used : 0.;
            painter.drawRoundedRect(QRectF(x, 0, used, height()), height() / 2., height() / 2.);
        }
    }

private:
    const DolphinDrive::Kind kind;
};

class DolphinComputerView final : public QScrollArea
{
public:
    DolphinComputerView(QAbstractItemModel *places, DolphinDriveAction open, DolphinDriveAction newTab, QWidget *parent)
        : QScrollArea(parent), model(places), navigate(std::move(open)), openTab(std::move(newTab)), refresh(this)
    {
        setObjectName(QStringLiteral("DolphinComputerView"));
        setAccessibleName(label("Ce PC"));
        setWidgetResizable(true);
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *page = new QWidget;
        page->setObjectName(QStringLiteral("DolphinComputerPage"));
        auto *body = new QVBoxLayout(page);
        body->setContentsMargins(20, 19, 20, 18);
        body->setSpacing(21);
        drives = addSection(body, "Disques internes");
        networks = addSection(body, "Lecteurs réseau");
        removable = addSection(body, "Clés USB");
        body->addStretch();
        setWidget(page);

        refresh.setSingleShot(true);
        refresh.setInterval(45);
        connect(&refresh, &QTimer::timeout, this, [this] { rebuild(); });
        if (model) {
            const auto update = [this] { if (isVisible()) refresh.start(); };
            connect(model, &QAbstractItemModel::dataChanged, this, update);
            connect(model, &QAbstractItemModel::rowsInserted, this, update);
            connect(model, &QAbstractItemModel::rowsRemoved, this, update);
            connect(model, &QAbstractItemModel::rowsMoved, this, update);
            connect(model, &QAbstractItemModel::modelReset, this, update);
            const auto *meta = model->metaObject();
            const auto reloaded = meta->indexOfSignal("reloaded()");
            if (reloaded >= 0)
                QMetaObject::connect(model, meta->method(reloaded), this, update);
        }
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
        rebuild();
    }

    void hideEvent(QHideEvent *event) override
    {
        refresh.stop();
        QScrollArea::hideEvent(event);
    }

    void resizeEvent(QResizeEvent *event) override
    {
        QScrollArea::resizeEvent(event);
        arrange();
    }

private:
    struct Card {
        QPushButton *button;
        QGridLayout *layout;
        QWidget *heading;
        QWidget *summary;
        QWidget *menuCell;
        QToolButton *options;
    };

    struct Section {
        QWidget *group = nullptr;
        QGridLayout *grid = nullptr;
        QList<Card> cards;
    };

    const QPointer<QAbstractItemModel> model;
    const DolphinDriveAction navigate;
    const DolphinDriveAction openTab;
    QTimer refresh;
    Section drives;
    Section networks;
    Section removable;
    int columns = 0;
    int tileWidth = 0;

    static Section addSection(QVBoxLayout *body, const char *name)
    {
        auto *group = new QWidget(body->parentWidget());
        auto *section = new QVBoxLayout(group);
        section->setContentsMargins(0, 0, 0, 0);
        section->setSpacing(9);
        auto *heading = new QLabel(label(name), group);
        heading->setObjectName(QStringLiteral("DolphinComputerHeading"));
        section->addWidget(heading);
        auto *grid = new QGridLayout;
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setSpacing(10);
        section->addLayout(grid);
        body->addWidget(group);
        return {group, grid, {}};
    }

    static void clear(Section &section)
    {
        while (auto *item = section.grid->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        section.cards.clear();
    }

    void addCard(Section &section, const DolphinDrive &drive)
    {
        const auto &name = drive.name;
        const auto &url = drive.root;
        const auto &storage = drive.storage;
        auto details = drive.details;
        auto *button = new QPushButton(section.group);
        button->setObjectName(QStringLiteral("DolphinComputerCard"));
        button->setProperty("computerLocation", url.toDisplayString(QUrl::PreferLocalFile | QUrl::RemoveUserInfo));
        button->setAccessibleName(name);
        button->setToolTip(url.isLocalFile() ? url.toLocalFile() : name);
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
        auto *layout = new QGridLayout(button);
        layout->setContentsMargins(12, 11, 10, 11);
        layout->setHorizontalSpacing(10);
        layout->setVerticalSpacing(9);
        auto *heading = new QWidget(button);
        heading->setMinimumHeight(38);
        heading->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *headingRow = new QHBoxLayout(heading);
        headingRow->setContentsMargins(0, 0, 0, 0);
        headingRow->setSpacing(10);
        headingRow->addWidget(new DolphinComputerBadge(drive, heading));

        auto *headingText = new QVBoxLayout;
        headingText->setContentsMargins(0, 0, 0, 0);
        headingText->setSpacing(3);
        headingText->setAlignment(Qt::AlignVCenter);
        auto *title = new DolphinElidedLabel(Qt::ElideRight, heading);
        title->setObjectName(QStringLiteral("DolphinComputerTitle"));
        title->setText(name);
        headingText->addWidget(title);
        headingRow->addLayout(headingText, 1);

        const auto total = storage.bytesTotal();
        const bool hasCapacity = storage.isReady() && total > 0 && storage.bytesAvailable() >= 0;
        QWidget *summary = nullptr;
        if (hasCapacity) {
            summary = new QWidget(button);
            summary->setAttribute(Qt::WA_TransparentForMouseEvents);
            auto *information = new QVBoxLayout(summary);
            information->setContentsMargins(0, 0, 0, 0);
            information->setSpacing(5);
            const auto available = qBound<qint64>(0, storage.bytesAvailable(), total);
            auto *meter = new DolphinComputerMeter(drive.kind, summary);
            meter->setRange(0, 1000);
            meter->setValue(qRound(1000. * (total - available) / total));
            meter->setTextVisible(false);
            meter->setFixedHeight(6);
            meter->setAccessibleName(label("Espace utilisé"));
            meter->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            information->addWidget(meter);
            const auto locale = QLocale();
            const auto freeText = locale.formattedDataSize(available, 2);
            const auto totalText = locale.formattedDataSize(total, 2);
            details = label("%1 libres sur %2").arg(freeText, totalText);
            auto *capacity = new DolphinElidedLabel(Qt::ElideRight, summary);
            capacity->setObjectName(QStringLiteral("DolphinComputerFree"));
            capacity->setText(details);
            information->addWidget(capacity);
        } else {
            auto *description = new DolphinElidedLabel(Qt::ElideRight, heading);
            description->setObjectName(QStringLiteral("DolphinComputerDescription"));
            description->setText(details);
            headingText->addWidget(description);
        }
        auto *menuCell = new QWidget(button);
        menuCell->setFixedSize(29, 38);
        auto *menuLayout = new QHBoxLayout(menuCell);
        menuLayout->setContentsMargins(0, 0, 0, 0);
        auto *options = new QToolButton(menuCell);
        options->setObjectName(QStringLiteral("DolphinComputerOptions"));
        options->setIcon(QIcon::fromTheme(QStringLiteral("view-more-horizontal-symbolic")));
        options->setIconSize(QSize(16, 16));
        options->setFixedSize(29, 29);
        options->setFocusPolicy(Qt::StrongFocus);
        options->setAutoRaise(true);
        menuLayout->addWidget(options, 0, Qt::AlignCenter);
        options->setAccessibleName(label("Options de %1").arg(name));
        options->setToolTip(options->accessibleName());
        button->setAccessibleDescription(details);
        section.cards.append({button, layout, heading, summary, menuCell, options});
        connect(button, &QPushButton::clicked, this, [this, drive] {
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
        clear(drives);
        clear(networks);
        clear(removable);
        for (const auto &drive : dolphinDriveEntries(model)) {
            auto &section = drive.kind == DolphinDrive::Network ? networks :
                drive.kind == DolphinDrive::Removable ? removable : drives;
            addCard(section, drive);
        }
        removable.group->setVisible(!removable.cards.isEmpty());
        if (networks.cards.isEmpty()) {
            auto *empty = new QLabel(label("Aucun lecteur réseau enregistré"), networks.group);
            empty->setObjectName(QStringLiteral("DolphinComputerEmpty"));
            empty->setWordWrap(true);
            networks.grid->addWidget(empty, 0, 0);
        }
        columns = 0;
        arrange();
        if (!focusName.isEmpty()) {
            for (const auto &card : drives.cards + networks.cards + removable.cards) {
                if (card.button->accessibleName() == focusName)
                    card.button->setFocus(Qt::OtherFocusReason);
                else if (card.options->accessibleName() == focusName)
                    card.options->setFocus(Qt::OtherFocusReason);
            }
        }
    }

    void arrange()
    {
        if (!drives.grid || !networks.grid || !removable.grid)
            return;
        constexpr int pageInsets = 40;
        constexpr int gap = 10;
        const int room = qMax(1, viewport()->width() - pageInsets);
        const int next = room >= 890 ? 3 : room >= 566 ? 2 : 1;
        const int width = next > 1 ? qMin(306, (room - (next - 1) * gap) / next) : room;
        if (columns == next && tileWidth == width)
            return;
        columns = next;
        tileWidth = width;
        for (auto *section : {&drives, &networks, &removable}) {
            const int usedColumns = qMin(columns, qMax(1, static_cast<int>(section->cards.size())));
            for (int col = 0; col <= 3; ++col) {
                section->grid->setColumnMinimumWidth(col, col < usedColumns ? tileWidth : 0);
                section->grid->setColumnStretch(col, col == usedColumns ? 1 : 0);
            }
            int position = 0;
            for (const auto &card : section->cards) {
                const bool sideBySide = card.summary && columns == 1 && tileWidth >= 430;
                const int optionColumn = sideBySide ? 2 : 1;
                card.button->setFixedWidth(tileWidth);
                card.button->setMinimumHeight(columns > 1 ? 94 : card.summary && !sideBySide ? 94 : 64);
                section->grid->removeWidget(card.button);
                section->grid->addWidget(card.button, position / usedColumns, position % usedColumns);
                card.layout->removeWidget(card.heading);
                card.layout->removeWidget(card.menuCell);
                card.layout->setColumnStretch(0, 1);
                card.layout->setColumnStretch(1, sideBySide ? 1 : 0);
                card.layout->setColumnStretch(2, 0);
                card.layout->addWidget(card.heading, 0, 0, Qt::AlignTop);
                card.layout->addWidget(card.menuCell, 0, optionColumn, Qt::AlignTop);
                if (card.summary) {
                    card.layout->removeWidget(card.summary);
                    if (sideBySide)
                        card.layout->addWidget(card.summary, 0, 1, Qt::AlignVCenter);
                    else
                        card.layout->addWidget(card.summary, 1, 0, 1, 2, Qt::AlignBottom);
                }
                ++position;
            }
        }
    }
};
