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
        : QWidget(parent), glyph(dolphinSidebarDriveIcon(source))
    {
        setFixedSize(41, 41);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        glyph.paint(&painter, rect());
    }

private:
    const QIcon glyph;
};

class DolphinComputerMeter final : public QProgressBar
{
public:
    using QProgressBar::QProgressBar;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(dolphinMixColor(palette().base().color(), palette().text().color(), .16));
        painter.drawRoundedRect(rect(), height() / 2., height() / 2.);
        if (value() > 0) {
            const auto used = qBound(3., width() * value() / qreal(maximum()), qreal(qMax(3, width())));
            painter.setBrush(palette().link());
            const auto x = isRightToLeft() ? width() - used : 0.;
            painter.drawRoundedRect(QRectF(x, 0, used, height()), height() / 2., height() / 2.);
        }
    }
};

class DolphinComputerView final : public QScrollArea
{
public:
    DolphinComputerView(QAbstractItemModel *places, QLabel *count, DolphinDriveAction open,
                        DolphinDriveAction newTab, QWidget *parent)
        : QScrollArea(parent), model(places), totalCount(count), navigate(std::move(open)),
          openTab(std::move(newTab)), refresh(this)
    {
        setObjectName(QStringLiteral("DolphinComputerView"));
        setAccessibleName(label("This PC"));
        setWidgetResizable(true);
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *page = new QWidget;
        page->setObjectName(QStringLiteral("DolphinComputerPage"));
        auto *body = new QVBoxLayout(page);
        body->setContentsMargins(16, 14, 16, 12);
        body->setSpacing(14);
        drives = addSection(body, "Internal drives");
        secondary = new QBoxLayout(QBoxLayout::TopToBottom);
        secondary->setSpacing(14);
        body->addLayout(secondary);
        networks = addSection(secondary, "Network drives");
        removable = addSection(secondary, "USB drives");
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
            if (auto *source = qobject_cast<KFilePlacesModel *>(model))
                connect(source, &KFilePlacesModel::reloaded, this, update);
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

    void changeEvent(QEvent *event) override
    {
        QScrollArea::changeEvent(event);
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
            QTimer::singleShot(0, this, [this] { arrange(); });
    }

private:
    struct Card {
        QPushButton *button;
        QToolButton *options;
        QLabel *percent;
    };

    struct Section {
        QWidget *group = nullptr;
        QGridLayout *grid = nullptr;
        QLabel *count = nullptr;
        QList<Card> cards;
        int columns = 0;
    };

    const QPointer<QAbstractItemModel> model;
    const QPointer<QLabel> totalCount;
    QBoxLayout *secondary = nullptr;
    const DolphinDriveAction navigate;
    const DolphinDriveAction openTab;
    QTimer refresh;
    Section drives;
    Section networks;
    Section removable;

    static Section addSection(QBoxLayout *body, const char *name)
    {
        auto *group = new QWidget(body->parentWidget());
        auto *section = new QVBoxLayout(group);
        section->setContentsMargins(0, 0, 0, 0);
        section->setSpacing(8);
        auto *header = new QHBoxLayout;
        header->setSpacing(9);
        auto *heading = new QLabel(label(name), group);
        heading->setObjectName(QStringLiteral("DolphinComputerHeading"));
        header->addWidget(heading);
        auto *count = new QLabel(group);
        count->setObjectName(QStringLiteral("DolphinComputerCount"));
        header->addWidget(count);
        auto *rule = new QFrame(group);
        rule->setObjectName(QStringLiteral("DolphinComputerRule"));
        rule->setFixedHeight(1);
        header->addWidget(rule, 1);
        section->addLayout(header);
        auto *grid = new QGridLayout;
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setHorizontalSpacing(14);
        grid->setVerticalSpacing(7);
        section->addLayout(grid);
        body->addWidget(group, 0, Qt::AlignTop);
        return {group, grid, count, {}};
    }

    static void clear(Section &section)
    {
        while (auto *item = section.grid->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        section.cards.clear();
        section.columns = 0;
    }

    void addCard(Section &section, const DolphinDrive &drive)
    {
        const auto &name = drive.name;
        const auto &url = drive.root;
        const auto &storage = drive.storage;
        auto details = drive.details;
        auto *button = new QPushButton(section.group);
        button->setObjectName(QStringLiteral("DolphinComputerCard"));
        const auto location = dolphinDriveLocation(url);
        button->setProperty("computerLocation", location);
        button->setAccessibleName(name);
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
        auto *row = new QHBoxLayout(button);
        row->setContentsMargins(12, 10, 12, 10);
        row->setSpacing(12);
        button->setMinimumHeight(68);
        auto *icon = new DolphinComputerBadge(drive, button);
        icon->setAttribute(Qt::WA_TransparentForMouseEvents);
        row->addWidget(icon);
        auto *text = new QVBoxLayout;
        text->setSpacing(5);
        text->setAlignment(Qt::AlignVCenter);
        row->addLayout(text, 1);
        auto *title = new DolphinElidedLabel(Qt::ElideRight, button);
        title->setObjectName(QStringLiteral("DolphinComputerTitle"));
        title->setAttribute(Qt::WA_TransparentForMouseEvents);
        title->setText(name);
        auto *top = new QHBoxLayout;
        top->setSpacing(6);
        top->addWidget(title, 1);
        text->addLayout(top);
        QLabel *percent = nullptr;
        const auto total = storage.bytesTotal();
        const bool hasCapacity = storage.isReady() && total > 0 && storage.bytesAvailable() >= 0;
        if (hasCapacity) {
            const auto available = qBound<qint64>(0, storage.bytesAvailable(), total);
            const auto used = (total - available) / double(total);
            percent = new QLabel(label("%1% used").arg(qRound(100. * used)), button);
            percent->setObjectName(QStringLiteral("DolphinComputerPercent"));
            percent->setAttribute(Qt::WA_TransparentForMouseEvents);
            top->addWidget(percent);
            auto *meter = new DolphinComputerMeter(button);
            meter->setAttribute(Qt::WA_TransparentForMouseEvents);
            meter->setRange(0, 1000);
            meter->setValue(qRound(1000. * used));
            meter->setTextVisible(false);
            meter->setFixedHeight(5);
            meter->setAccessibleName(label("Used space"));
            meter->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            text->addWidget(meter);
            const auto locale = QLocale();
            const auto quantity = [&locale](qint64 bytes) {
                return locale.formattedDataSize(bytes, 2).replace(QLatin1Char(' '), QChar::Nbsp);
            };
            details = label("%1 free of %2").arg(quantity(available), quantity(total));
        }
        // Keep both numbers and units readable when a large font meets a narrow pane.
        auto *caption = new QLabel(button);
        caption->setObjectName(hasCapacity ? QStringLiteral("DolphinComputerFree") : QStringLiteral("DolphinComputerDescription"));
        caption->setAttribute(Qt::WA_TransparentForMouseEvents);
        caption->setTextFormat(Qt::PlainText);
        caption->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        caption->setWordWrap(true);
        caption->setText(details);
        text->addWidget(caption);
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
        button->setAccessibleDescription(percent ? percent->text() + QStringLiteral(", ") + details : details);
        button->setToolTip(location.isEmpty() ? name : name + QLatin1Char('\n') + location);
        section.cards.append({button, options, percent});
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
        int total = 0;
        for (auto *section : {&drives, &networks, &removable}) {
            section->count->setText(QString::number(section->cards.size()));
            total += section->cards.size();
        }
        if (totalCount)
            totalCount->setText(total == 1 ? label("1 drive") : label("%1 drives").arg(total));
        removable.group->setVisible(!removable.cards.isEmpty());
        if (networks.cards.isEmpty()) {
            auto *empty = new QLabel(label("No saved network drives"), networks.group);
            empty->setObjectName(QStringLiteral("DolphinComputerEmpty"));
            empty->setWordWrap(true);
            networks.grid->addWidget(empty, 0, 0);
        }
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
        if (!widget() || !drives.grid || !networks.grid || !removable.grid)
            return;
        const auto margins = widget()->layout()->contentsMargins();
        const int room = qMax(1, viewport()->width() - margins.left() - margins.right());
        const int gap = drives.grid->horizontalSpacing();
        const int minimum = qMax(315, fontMetrics().averageCharWidth() * 26 + 122);
        constexpr int maxColumns = 3;
        const int columns = qBound(1, (room + gap) / (minimum + gap), maxColumns);
        const bool pair = columns >= 2 && !removable.cards.isEmpty() && networks.cards.size() <= 1 &&
                          removable.cards.size() == 1;
        const auto direction = pair ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
        if (secondary->direction() != direction) {
            secondary->setDirection(direction);
            secondary->setStretch(0, pair ? 1 : 0);
            secondary->setStretch(1, pair ? 1 : 0);
        }
        for (auto *section : {&drives, &networks, &removable}) {
            const int width = pair && section != &drives ? (room - gap) / 2 : room;
            const int used = qMin(columns, qMax(1, static_cast<int>(section->cards.size())));
            const int cell = (width - (used - 1) * gap) / used;
            for (const auto &card : std::as_const(section->cards)) {
                if (card.percent) {
                    // Preserve a meaningful drive name first, even at large font sizes.
                    const int threshold = 130 + fontMetrics().averageCharWidth() * 11 + card.percent->sizeHint().width();
                    card.percent->setVisible(cell >= threshold);
                }
                const int needed = card.button->layout()->totalHeightForWidth(cell);
                card.button->setMinimumHeight(qMax(columns > 1 ? 90 : card.percent ? 78 : 68, needed));
            }
            // Let Qt distribute leftover pixels. Reflow only when a breakpoint changes.
            if (section->columns != used) {
                section->columns = used;
                for (int col = 0; col < maxColumns; ++col)
                    section->grid->setColumnStretch(col, col < used ? 1 : 0);
                int position = 0;
                for (const auto &card : std::as_const(section->cards)) {
                    section->grid->removeWidget(card.button);
                    section->grid->addWidget(card.button, position / used, position % used);
                    ++position;
                }
            }
        }
    }
};
