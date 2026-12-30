// Real radio buttons keep arrow-key navigation, focus and screen-reader state.
class DolphinStartupChoice final : public QRadioButton
{
public:
    DolphinStartupChoice(const QString &name, const QIcon &art, QWidget *parent)
        : QRadioButton(name, parent), hover(this, 135, [this](qreal) { update(); })
    {
        setIcon(art);
        setAccessibleName(name);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
    }

    QSize sizeHint() const override
    {
        return {qMax(132, fontMetrics().horizontalAdvance(accessibleName()) + 24), 84 + fontMetrics().height()};
    }

protected:
    bool hitButton(const QPoint &point) const override { return rect().contains(point); }
    void enterEvent(QEnterEvent *event) override
    {
        QRadioButton::enterEvent(event);
        hover.move(1.);
    }
    void leaveEvent(QEvent *event) override
    {
        QRadioButton::leaveEvent(event);
        hover.move(0.);
    }
    void paintEvent(QPaintEvent *) override
    {
        const auto colors = palette();
        const auto ink = colors.windowText().color();
        const auto surface = colors.window().color();
        const auto accent = designReadableAccent(colors.link().color(), surface, ink);
        const auto fill = dolphinMixColor(surface, isChecked() ? accent : ink,
            (isChecked() ? .14 : .035) + .055 * hover.value() + (isDown() ? .04 : 0.));
        const auto edge = dolphinMixColor(surface, ink, .14 + .18 * hover.value());
        const bool focus = hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(fill);
        p.setPen(QPen(isChecked() || focus ? accent : edge, focus ? 2.5 : isChecked() ? 1.5 : 1.));
        p.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 11, 11);
        icon().paint(&p, QRect((width() - 48) / 2, 14 - qRound(2 * hover.value()) + int(isDown()), 48, 48));
        if (isChecked()) {
            p.setPen(Qt::NoPen);
            p.setBrush(accent);
            const QPointF center(width() - 17, 17);
            p.drawEllipse(center, 8, 8);
            p.setPen(QPen(surface, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolyline(QPolygonF{center + QPointF(-3.5, 0), center + QPointF(-1, 2.5), center + QPointF(3.5, -2.5)});
        }
        auto f = font();
        f.setWeight(isChecked() ? QFont::DemiBold : QFont::Medium);
        p.setFont(f);
        p.setPen(ink);
        p.drawText(rect().adjusted(7, 62, -7, -10), Qt::AlignCenter | Qt::TextSingleLine,
                   p.fontMetrics().elidedText(accessibleName(), Qt::ElideRight, width() - 14));
    }

private:
    DolphinTransition hover;
};

// Retain the checkbox keyboard and accessibility behavior. The full row toggles it.
class DolphinFeatureSwitch final : public QCheckBox
{
public:
    DolphinFeatureSwitch(const QString &name, QWidget *parent)
        : QCheckBox(name, parent), slide(this, 145, [this](qreal) { update(); })
    {
        setAccessibleName(name);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        connect(this, &QCheckBox::toggled, this, [this](bool on) { slide.move(on ? 1. : 0.); });
    }

    QSize sizeHint() const override
    {
        return {fontMetrics().horizontalAdvance(accessibleName()) + 74, qMax(48, fontMetrics().height() + 22)};
    }

protected:
    bool hitButton(const QPoint &pos) const override { return rect().contains(pos); }
    void paintEvent(QPaintEvent *) override
    {
        const auto colors = palette();
        const auto ink = colors.windowText().color();
        const auto base = colors.window().color();
        const auto accent = designReadableAccent(colors.link().color(), base, ink);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (underMouse() || hasFocus()) {
            p.setPen(hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange) ? QPen(accent, 1.5) : QPen(Qt::NoPen));
            auto color = ink;
            color.setAlphaF(isDown() ? .11 : .055);
            p.setBrush(color);
            p.drawRoundedRect(QRectF(rect()).adjusted(1, 2, -1, -2), 7, 7);
        }
        p.setPen(ink);
        p.drawText(rect().adjusted(10, 0, -56, 0), Qt::AlignVCenter | Qt::AlignLeft, accessibleName());

        const qreal fraction = slide.value();
        const QRectF track(width() - 47, qRound((height() - 20) / 2.), 37, 20);
        p.setPen(QPen(dolphinMixColor(dolphinMixColor(base, ink, .49), accent, fraction), 1.2));
        p.setBrush(dolphinMixColor(dolphinMixColor(base, ink, .08), accent, fraction));
        p.drawRoundedRect(track, 10, 10);
        p.setPen(Qt::NoPen);
        p.setBrush(dolphinMixColor(dolphinMixColor(base, ink, .76), base, fraction));
        const auto radius = underMouse() ? 7. : 6.;
        p.drawEllipse(QPointF(track.left() + 10 + 17 * fraction, track.center().y()), radius, radius);
    }

private:
    DolphinTransition slide;
};


// The theme's native drop-down subcontrol can add a second, square frame.
// Leave popup handling and accessibility to Qt and draw the glyph in the reserved space.
class DolphinDesignCombo final : public QComboBox
{
public:
    explicit DolphinDesignCombo(QWidget *parent) : QComboBox(parent)
    {
        setItemDelegate(new QStyledItemDelegate(this));
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QComboBox::paintEvent(event);
        QStyleOptionComboBox option;
        initStyleOption(&option);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(layoutDirection() == Qt::RightToLeft ? 18 : width() - 18, height() / 2.);
        if (option.state.testFlag(QStyle::State_On))
            p.scale(1., -1.);
        p.setPen(QPen(palette().buttonText().color(), 1.55, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{-4.5, -2}, {0, 2.5}, {4.5, -2}});
    }
};

// The startup folder belongs to the account, never to an imported or exported preset.
class DolphinDesignDialog final : public QDialog
{
public:
    explicit DolphinDesignDialog(QWidget *parent) : QDialog(parent)
    {
        setObjectName(QStringLiteral("DolphinDesignSettings"));
        setWindowTitle(label("Dolphin Design"));
        setWindowModality(Qt::WindowModal);
        const auto base = palette().window().color();
        const auto text = palette().windowText().color();
        const auto panelColor = base.lightnessF() < .5 ? dolphinMixColor(base, text, .046) : QColor(Qt::white);
        setStyleSheet(QStringLiteral(
            "QFrame#DesignPanel { background: %1; border: 1px solid %2; border-radius: 12px; }"
            "QFrame#DesignDivider { background: %2; margin: 0 10px; }"
            "QTabBar#DesignPages { background: %3; }"
            "QTabBar#DesignPages::tab:selected { background: %4; color: palette(window-text); }"
            "QDialogButtonBox#DesignActions { border-top: 1px solid %2; }")
            .arg(panelColor.name(), dolphinMixColor(base, text, .112).name(),
                 dolphinMixColor(base, Qt::black, base.lightnessF() < .5 ? .22 : .058).name(),
                 dolphinMixColor(base, palette().link().color(), .21).name()));
        auto *column = new QVBoxLayout(this);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(0);
        auto *header = new QHBoxLayout;
        header->setContentsMargins(24, 17, 24, 15);
        header->setSpacing(10);
        const auto kit = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
            + QStringLiteral("/dolphin-design-kit");
        auto *brand = new QLabel(this);
        const auto logo = QIcon(kit + "/resources/manager-icon.svg").pixmap(QSize(40, 34), devicePixelRatioF());
        brand->setPixmap(logo.isNull() ? dolphinSidebarComputerIcon().pixmap(32) : logo);
        header->addWidget(brand);
        header->addWidget(heading(label("Dolphin Design"), 21));
        header->addStretch();
        auto *tabs = new QTabBar(this);
        tabs->setObjectName("DesignPages");
        tabs->setDrawBase(false);
        tabs->setExpanding(false);
        tabs->setUsesScrollButtons(false);
        tabs->addTab(label("General"));
        tabs->addTab(label("Features"));
        tabs->addTab(label("Profiles"));
        header->addWidget(tabs);
        column->addLayout(header);

        auto *scroll = new QScrollArea(this);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        auto *contents = new QWidget;
        auto *pages = new QStackedLayout(contents);
        pages->setContentsMargins(0, 0, 0, 0);
        auto *general = page(pages);
        auto *features = page(pages);
        auto *profiles = page(pages);
        scroll->setWidget(contents);
        scroll->setBackgroundRole(QPalette::Window);
        column->addWidget(scroll, 1);
        connect(tabs, &QTabBar::currentChanged, pages, &QStackedLayout::setCurrentIndex);
        connect(tabs, &QTabBar::currentChanged, this, [scroll] { scroll->verticalScrollBar()->setValue(0); });

        general->addWidget(heading(label("On startup")));
        auto *options = new QHBoxLayout;
        options->setSpacing(7);
        const auto option = [&](const char *key, const QString &name, const QIcon &icon) {
            auto *choice = new DolphinStartupChoice(name, icon, general->parentWidget());
            choice->setObjectName(QStringLiteral("DesignStart_") + key);
            options->addWidget(choice, 1);
            connect(choice, &QRadioButton::clicked, this, [this, key] {
                if (QLatin1String(key) != "folder")
                    return setStartup(QString::fromLatin1(key));
                const auto initial = startupLocation.startsWith('/') ? startupLocation : QDir::homePath();
                const auto folder = QFileDialog::getExistingDirectory(this, label("Choose a folder"), initial,
                    QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
                setStartup(folder.isEmpty() ? startupLocation : folder);
            });
            return choice;
        };
        computer = option("computer", label("This PC"), dolphinSidebarComputerIcon());
        home = option("home", label("Home"), QIcon::fromTheme("user-home"));
        native = option("dolphin", label("Dolphin settings"), dolphinDeviceIcon("startup-settings", "preferences-system"));
        custom = option("folder", label("Choose a folder…"), dolphinDeviceIcon("startup-folder", "folder-open"));
        general->addLayout(options);
        destination = new DolphinElidedLabel(Qt::ElideMiddle, this);
        destination->setObjectName("DesignDestination");
        destination->setMinimumHeight(fontMetrics().height() + 2);
        general->addWidget(destination);
        general->addSpacing(6);
        general->addWidget(heading(label("Appearance")));
        auto *surface = panel(general);
        auto *form = new QGridLayout(surface);
        form->setContentsMargins(16, 11, 14, 12);
        form->setHorizontalSpacing(12);
        form->setVerticalSpacing(8);
        form->setColumnStretch(1, 1);
        const auto row = [&](int index, const char *glyph, const QString &text, QWidget *control) {
            auto *symbol = new QLabel(surface);
            symbol->setPixmap(QIcon::fromTheme(QString::fromLatin1(glyph)).pixmap(QSize(18, 18), devicePixelRatioF()));
            form->addWidget(symbol, index, 0, Qt::AlignCenter);
            auto *caption = new QLabel(text, surface);
            caption->setBuddy(control);
            form->addWidget(caption, index, 1);
            form->addWidget(control, index, 2);
        };
        density = new DolphinDesignCombo(surface);
        density->setObjectName("DesignDensity");
        density->addItems({label("Automatic"), label("Compact"), label("Comfortable")});
        row(0, "view-list-details-symbolic", label("Toolbar density"), density);
        auto *spacing = new QWidget(surface);
        auto *stepper = new QHBoxLayout(spacing);
        stepper->setContentsMargins(0, 0, 0, 0);
        stepper->setSpacing(5);
        padding = new QSpinBox(spacing);
        padding->setObjectName("DesignRowPadding");
        padding->setRange(0, 12);
        padding->setSuffix(QStringLiteral(" px"));
        padding->setButtonSymbols(QAbstractSpinBox::NoButtons);
        padding->setAlignment(Qt::AlignCenter);
        padding->setAccessibleName(label("Extra height per row"));
        padding->setFixedHeight(qMax(36, fontMetrics().height() + 14));
        spacing->setFocusProxy(padding);
        const auto step = [&](const QString &text, const QString &name, int change) {
            auto *button = new QPushButton(text, spacing);
            button->setObjectName(change > 0 ? "DesignIncrease" : "DesignDecrease");
            button->setAccessibleName(name);
            button->setToolTip(name);
            button->setFixedWidth(36);
            button->setAutoDefault(false);
            connect(button, &QPushButton::clicked, padding, [this, change] { padding->stepBy(change); });
            const auto updateStep = [button, this, change](int value) {
                button->setEnabled(change > 0 ? value < padding->maximum() : value > padding->minimum());
            };
            connect(padding, &QSpinBox::valueChanged, button, updateStep);
            updateStep(padding->value());
            stepper->addWidget(button);
        };
        step(QStringLiteral("−"), label("Decrease row height"), -1);
        stepper->addWidget(padding, 1);
        step(QStringLiteral("+"), label("Increase row height"), 1);
        row(1, "format-line-spacing-normal", label("Extra height per row"), spacing);
        speed = new DolphinDesignCombo(surface);
        speed->setObjectName("DesignMotionSpeed");
        speed->addItems({label("Fast"), label("Balanced"), label("Smooth"), label("Slow motion ×3")});
        row(2, "speedometer", label("Animation speed"), speed);
        auto *colors = new QWidget(surface);
        auto *line = new QHBoxLayout(colors);
        line->setContentsMargins(0, 0, 0, 0);
        accent = new QPushButton(colors);
        accent->setObjectName("DesignAccent");
        line->addWidget(accent, 1);
        reset = new QPushButton(QIcon::fromTheme("edit-undo-symbolic"), {}, colors);
        reset->setAccessibleName(label("Use theme color"));
        reset->setToolTip(reset->accessibleName());
        reset->setFixedWidth(36);
        line->addWidget(reset);
        row(3, "color-management", label("Accent color"), colors);
        connect(reset, &QPushButton::clicked, this, [this] { updateAccent({}); });
        connect(accent, &QPushButton::clicked, this, [this] {
            auto result = QColorDialog::getColor(tint.isValid() ? tint : palette().link().color(), this,
                label("Accent color"), QColorDialog::DontUseNativeDialog);
            if (result.isValid())
                updateAccent(result);
        });
        general->addStretch();

        auto *groups = new QHBoxLayout;
        groups->setSpacing(16);
        features->addLayout(groups, 1);
        for (const auto &item : designToggles)
            toggle(item.key, label(item.title));
        auto *shared = toggle("unifiedHeader", explorerTheme() ? label("Unified toolbar in other themes")
                                                             : label("Unified toolbar"));
        shared->setToolTip(label("Same toolbar in This PC and folders") + "\n" +
                           label("Always on in Explorer 11. Optional in other themes."));
        toggle("classicMenus", label("Classic KDE menus"));
        const auto group = [&](const QString &title, bool files, std::initializer_list<const char *> keys) {
            auto *frame = new QFrame;
            frame->setObjectName("DesignPanel");
            frame->setAccessibleName(title);
            groups->addWidget(frame, 1);
            auto *stack = new QVBoxLayout(frame);
            stack->setContentsMargins(9, 12, 9, 8);
            stack->setSpacing(0);
            auto *caption = new QHBoxLayout;
            caption->setContentsMargins(10, 5, 10, 14);
            caption->setSpacing(11);
            auto *badge = new QLabel(frame);
            badge->setPixmap(sectionIcon(files));
            caption->addWidget(badge);
            caption->addWidget(heading(title, 16), 1);
            stack->addLayout(caption);
            for (const auto *key : keys) {
                auto *line = new QFrame(frame);
                line->setObjectName("DesignDivider");
                line->setFixedHeight(1);
                stack->addWidget(line);
                stack->addWidget(boxes.value(QLatin1String(key)), 1);
            }
        };
        group(label("Navigation and files"), true,
              {"tabs", "recents", "search", "swipe", "unifiedHeader", "classicMenus"});
        group(label("Previews and effects"), false,
              {"quickLook", "pdf", "images", "durations", "folderColors", "animations"});
        connect(boxes.value("animations"), &QCheckBox::toggled, speed, &QComboBox::setEnabled);
        auto *info = new QHBoxLayout;
        info->setContentsMargins(2, 5, 0, 0);
        auto *hintIcon = new QLabel(this);
        hintIcon->setPixmap(QIcon::fromTheme("help-about-symbolic").pixmap(QSize(16, 16), devicePixelRatioF()));
        info->addWidget(hintIcon);
        info->addWidget(note(label("Reopen Dolphin to apply all feature changes.")), 1);
        features->addLayout(info);

        profiles->addWidget(heading(label("Appearance profiles")));
        auto *load = action(profiles, "DesignImport", "document-open", label("Import…"),
                            label("Review a profile before applying it."));
        auto *save = action(profiles, "DesignExport", "document-save-as", label("Export…"),
                            label("Save your appearance and features without personal paths."));
        profiles->addSpacing(10);
        profiles->addWidget(heading(label("Restore")));
        auto *defaults = action(profiles, "DesignDefaults", "edit-undo", label("Defaults"),
                                label("Reset these settings and start on This PC."));
        if (QFileInfo::exists(kit + "/installer.py")) {
            auto *safe = action(profiles, "DesignNative", "system-reboot-symbolic", label("Switch to native Dolphin"),
                                label("Turn off Dolphin Design without uninstalling it."));
            connect(safe, &QPushButton::clicked, this, [this] { nativeMode(); });
        }
        profiles->addStretch();

        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        buttons->setObjectName("DesignActions");
        buttons->setContentsMargins(24, 13, 24, 14);
        auto *ok = buttons->button(QDialogButtonBox::Ok);
        ok->setText(label("Save"));
        ok->setIcon({});
        ok->setDefault(true);
        buttons->button(QDialogButtonBox::Cancel)->setIcon({});
        const auto customAccent = designPreferences().value("accent").toString();
        const auto fill = customAccent.isEmpty() ? palette().link().color() : QColor(customAccent);
        ok->setStyleSheet(QStringLiteral(
            "QPushButton { background: %1; color: %2; border-color: transparent; font-weight: 600; }"
            "QPushButton:hover { background: %3; } QPushButton:focus { border-color: %2; }")
            .arg(fill.name(), dolphinCommandInk(palette()).name(),
                 dolphinMixColor(fill, dolphinCommandInk(palette()), .08).name()));
        column->addWidget(buttons);
        scroll->setMinimumSize(360, 180);
        ensurePolished();
        const auto bounds = parent->screen()->availableGeometry().size() - QSize(36, 76);
        resize(QSize(qMax(710, contents->sizeHint().width()), contents->sizeHint().height() +
                     header->sizeHint().height() + buttons->sizeHint().height() + 6).boundedTo(bounds));
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            auto next = values();
            next["startupLocation"] = startupLocation;
            if (!designWriteJson(designConfigPath("dolphin-design.json"), next))
                return reportError();
            designPreferences() = next;
            refreshDolphinStyle();
            accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(defaults, &QPushButton::clicked, this, [this, tabs] {
            display(designDefaults());
            setStartup("computer");
            tabs->setCurrentIndex(0);
        });
        connect(save, &QPushButton::clicked, this, [this] {
            auto path = QFileDialog::getSaveFileName(this, label("Export design preferences"),
                QStringLiteral("dolphin-design.json"), QStringLiteral("JSON (*.json)"));
            if (path.isEmpty())
                return;
            if (!designWriteJson(path, values()))
                reportError();
        });
        connect(load, &QPushButton::clicked, this, [this, tabs] {
            const auto path = QFileDialog::getOpenFileName(this, label("Import design preferences"),
                QString(), QStringLiteral("JSON (*.json)"));
            if (path.isEmpty())
                return;
            const auto preset = designReadJson(path);
            if (designValidPreset(preset)) {
                display(preset);
                tabs->setCurrentIndex(0);
            } else
                QMessageBox::warning(this, windowTitle(), label("Invalid or incompatible Dolphin Design preset."));
        });
        const auto saved = designReadJson(designConfigPath("dolphin-design.json"));
        display(designValidPreset(saved) ? saved : designPreferences());
        setStartup(saved.value("startupLocation").toString());
    }

private:
    QHash<QString, QCheckBox *> boxes;
    QColor tint;
    DolphinStartupChoice *computer, *home, *native, *custom;
    DolphinElidedLabel *destination;
    QString startupLocation;
    QComboBox *density;
    QComboBox *speed;
    QSpinBox *padding;
    QPushButton *accent;
    QPushButton *reset;

    QPixmap sectionIcon(bool files) const
    {
        const auto scale = devicePixelRatioF();
        QPixmap glyph(QSize(34, 34) * scale);
        glyph.setDevicePixelRatio(scale);
        glyph.fill(Qt::transparent);
        QPainter p(&glyph);
        p.setRenderHint(QPainter::Antialiasing);
        const bool dark = palette().window().color().lightnessF() < .5;
        const QColor ink = files ? (dark ? "#94caff" : "#1665af") : (dark ? "#80e3ce" : "#087561");
        auto wash = ink;
        wash.setAlphaF(dark ? .14 : .1);
        p.setPen(Qt::NoPen);
        p.setBrush(wash);
        p.drawRoundedRect(QRectF(0, 0, 34, 34), 10, 10);
        p.setPen(QPen(ink, 1.65, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        if (files) {
            QPainterPath folder;
            folder.moveTo(20, 24);
            folder.lineTo(10, 24);
            folder.quadTo(8, 24, 8, 22);
            folder.lineTo(8, 12);
            folder.quadTo(8, 10, 10, 10);
            folder.lineTo(15, 10);
            folder.lineTo(17.5, 12.5);
            folder.lineTo(24, 12.5);
            folder.quadTo(26, 12.5, 26, 14.5);
            folder.lineTo(26, 16);
            p.drawPath(folder);
            p.drawLine(QPointF(16, 20), QPointF(26, 20));
            p.drawPolyline(QPolygonF{{23, 17}, {26, 20}, {23, 23}});
        } else {
            QPainterPath eye;
            eye.moveTo(7, 17);
            eye.cubicTo(12, 8, 22, 8, 27, 17);
            eye.cubicTo(22, 26, 12, 26, 7, 17);
            p.drawPath(eye);
            p.drawEllipse(QPointF(17, 17), 3, 3);
        }
        return glyph;
    }

    QLabel *heading(const QString &title, int size = 17)
    {
        auto *label = new QLabel(title, this);
        auto font = label->font();
        font.setPixelSize(qMax(size, label->fontMetrics().height()));
        font.setWeight(QFont::DemiBold);
        label->setFont(font);
        return label;
    }

    QLabel *note(const QString &text)
    {
        auto *message = new QLabel(text, this);
        message->setObjectName("DesignNote");
        message->setWordWrap(true);
        return message;
    }

    QVBoxLayout *page(QStackedLayout *pages)
    {
        auto *widget = new QWidget;
        auto *layout = new QVBoxLayout(widget);
        layout->setContentsMargins(24, 6, 24, 16);
        layout->setSpacing(10);
        pages->addWidget(widget);
        return layout;
    }

    QFrame *panel(QVBoxLayout *layout)
    {
        auto *frame = new QFrame;
        frame->setObjectName("DesignPanel");
        layout->addWidget(frame);
        return frame;
    }

    QPushButton *action(QVBoxLayout *page, const char *name, const char *icon, const QString &text,
                        const QString &description)
    {
        auto *frame = panel(page);
        auto *layout = new QHBoxLayout(frame);
        layout->setContentsMargins(16, 19, 16, 19);
        layout->setSpacing(20);
        auto *button = new QPushButton(QIcon::fromTheme(QString::fromLatin1(icon)), text, frame);
        button->setObjectName(QString::fromLatin1(name));
        button->setAutoDefault(false);
        button->setFixedWidth(fontMetrics().horizontalAdvance(label("Switch to native Dolphin")) + 56);
        layout->addWidget(note(description), 1);
        layout->addWidget(button);
        return button;
    }

    QCheckBox *toggle(const char *id, const QString &text)
    {
        auto *box = new DolphinFeatureSwitch(text, this);
        const auto key = QString::fromLatin1(id);
        box->setObjectName(QStringLiteral("Design_") + key);
        boxes.insert(key, box);
        return box;
    }

    void setStartup(const QString &value)
    {
        const bool folder = value.startsWith('/');
        startupLocation = folder || value == "home" || value == "dolphin" ? value : QStringLiteral("computer");
        auto *selected = folder ? custom : value == "home" ? home : value == "dolphin" ? native : computer;
        selected->setChecked(true);
        const auto description = folder ? value
            : selected == home ? label("Open your personal folder.")
            : selected == native ? label("Use Dolphin’s startup folder or restore its previous tabs.")
            : label("Show drives and network locations.");
        destination->setText(description);
        destination->setToolTip(folder ? value : QString());
        custom->setToolTip(folder ? value : label("Choose a folder"));
        selected->setAccessibleDescription(description);
    }

    void updateAccent(QColor color)
    {
        tint = color;
        QPixmap swatch(16, 16);
        reset->setEnabled(color.isValid());
        swatch.fill(Qt::transparent);
        QPainter painter(&swatch);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color.isValid() ? color : palette().link().color());
        painter.drawEllipse(QRectF(1, 1, 14, 14));
        painter.end();
        accent->setIcon(QIcon(swatch));
        accent->setText(color.isValid() ? color.name().toUpper() : label("Theme accent"));
    }
    void display(const QJsonObject &obj)
    {
        const auto mode = obj.value("density").toString();
        density->setCurrentIndex(mode == "compact" ? 1 : mode == "comfortable" ? 2 : 0);
        padding->setValue(obj.value("padding").toInt());
        for (auto it = boxes.cbegin(); it != boxes.cend(); ++it)
            it.value()->setChecked(obj.value(it.key()).toBool());
        speed->setCurrentIndex(motionSpeeds.indexOf(obj.value("motionSpeed").toString(QStringLiteral("normal"))));
        speed->setEnabled(obj.value("animations").toBool());
        updateAccent(QColor(obj.value("accent").toString()));
    }
    QJsonObject values() const
    {
        auto obj = designDefaults();
        obj["density"] = density->currentIndex() == 1 ? "compact" : density->currentIndex() == 2 ? "comfortable" : "auto";
        obj["motionSpeed"] = motionSpeeds.value(speed->currentIndex(), QStringLiteral("normal"));
        obj["padding"] = padding->value();
        obj["accent"] = tint.isValid() ? tint.name() : QString();
        for (auto it = boxes.cbegin(); it != boxes.cend(); ++it)
            obj.insert(it.key(), it.value()->isChecked());
        return obj;
    }
    void reportError()
    {
        QMessageBox::warning(this, windowTitle(), label("Could not save these preferences."));
    }
    void nativeMode()
    {
        const auto kit = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
            + QStringLiteral("/dolphin-design-kit/installer.py");
        if (!QFileInfo::exists(kit)) {
            QMessageBox::information(this, windowTitle(), label("This preview is already separate from your Dolphin profile."));
            return;
        }
        if (QMessageBox::question(this, windowTitle(),
                label("Restore native settings and open a new Dolphin window? Existing windows remain open. Use Re-enable Dolphin Design in the applications menu to switch back."))
            != QMessageBox::Yes)
            return;
        auto *process = new QProcess(this);
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("DOLPHIN_DESIGN_TERMINAL"), QStringLiteral("1"));
        process->setProcessEnvironment(env);
        connect(process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                setEnabled(true);
                reportError();
            }
        });
        connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus status) {
            setEnabled(true);
            if (code || status != QProcess::NormalExit) {
                QMessageBox::warning(this, windowTitle(), QString::fromUtf8(process->readAllStandardError()));
                return;
            }
            if (QFileInfo::exists(designConfigPath("dolphin-design-safe-mode")))
                QProcess::startDetached(QStringLiteral("/usr/bin/dolphin"), {QStringLiteral("--new-window")});
            reject();
        });
        setEnabled(false);
        process->start(QStringLiteral("python3"), {kit, QStringLiteral("safe")});
    }
};
