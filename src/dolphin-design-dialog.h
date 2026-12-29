// Explicit, local presets. Loading a preset previews its controls, it never
// executes commands or changes Dolphin until the user accepts the dialog.
class DolphinDesignDialog final : public QDialog
{
public:
    explicit DolphinDesignDialog(QWidget *parent) : QDialog(parent)
    {
        setObjectName(QStringLiteral("DolphinDesignSettings"));
        setWindowTitle(label("Dolphin Design"));
        setWindowModality(Qt::WindowModal);
        auto *column = new QVBoxLayout(this);
        column->setContentsMargins(18, 16, 18, 14);
        column->setSpacing(13);
        auto *title = new QLabel(label("Dolphin Design"), this);
        auto font = title->font();
        font.setPixelSize(qMax(20, title->fontMetrics().height() + 3));
        font.setWeight(QFont::DemiBold);
        title->setFont(font);
        column->addWidget(title);
        auto *form = new QFormLayout;
        form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->setVerticalSpacing(9);
        density = new QComboBox(this);
        density->setObjectName(QStringLiteral("DesignDensity"));
        density->addItems({label("Automatic"), label("Compact"), label("Comfortable")});
        form->addRow(label("Toolbar density"), density);
        padding = new QSpinBox(this);
        padding->setRange(0, 12);
        padding->setSuffix(QStringLiteral(" px"));
        form->addRow(label("Extra height per row"), padding);
        speed = new QComboBox(this);
        speed->setObjectName(QStringLiteral("DesignMotionSpeed"));
        speed->addItems({label("Fast"), label("Balanced"), label("Smooth"), label("Slow motion ×3")});
        form->addRow(label("Animation speed"), speed);
        auto *line = new QHBoxLayout;
        accent = new QPushButton(this);
        accent->setObjectName(QStringLiteral("DesignAccent"));
        line->addWidget(accent, 1);
        auto *reset = new QPushButton(label("Use theme color"), this);
        line->addWidget(reset);
        form->addRow(label("Accent color"), line);
        connect(reset, &QPushButton::clicked, this, [this] { updateAccent({}); });
        connect(accent, &QPushButton::clicked, this, [this] {
            auto result = QColorDialog::getColor(tint.isValid() ? tint : palette().link().color(), this,
                label("Accent color"), QColorDialog::DontUseNativeDialog);
            if (result.isValid())
                updateAccent(result);
        });
        auto *shared = new QCheckBox(explorerTheme() ? label("Also unify toolbars in other themes")
                                                    : label("Same toolbar in This PC and folders"), this);
        shared->setObjectName(QStringLiteral("Design_unifiedHeader"));
        shared->setToolTip(label("Always on in Explorer 11. Optional in other themes."));
        boxes.insert(QStringLiteral("unifiedHeader"), shared);
        form->addRow(shared);
        column->addLayout(form);
        auto *group = new QFrame(this);
        group->setObjectName(QStringLiteral("DesignFeatures"));
        group->setAccessibleName(label("Features"));
        auto *grid = new QGridLayout(group);
        grid->setContentsMargins(12, 10, 12, 14);
        auto *heading = new QLabel(group->accessibleName(), group);
        auto headingFont = heading->font();
        headingFont.setWeight(QFont::DemiBold);
        heading->setFont(headingFont);
        grid->addWidget(heading, 0, 0, 1, 2);
        grid->setHorizontalSpacing(16);
        grid->setVerticalSpacing(7);
        int i = 0;
        for (const auto &toggle : designToggles) {
            auto *box = new QCheckBox(label(toggle.title), group);
            const auto key = QString::fromLatin1(toggle.key);
            box->setObjectName(QStringLiteral("Design_") + key);
            boxes.insert(key, box);
            grid->addWidget(box, 1 + i / 2, i % 2);
            ++i;
        }
        auto *classic = new QCheckBox(label("Use classic KDE context menus"), group);
        classic->setObjectName(QStringLiteral("Design_classicMenus"));
        boxes.insert(QStringLiteral("classicMenus"), classic);
        grid->addWidget(classic, 1 + (i + 1) / 2, 0, 1, 2);
        connect(boxes.value(QStringLiteral("animations")), &QCheckBox::toggled, speed, &QComboBox::setEnabled);
        column->addWidget(group);
        auto *hint = new QLabel(label("Appearance changes immediately. Reopen Dolphin to apply all feature switches."), this);
        hint->setWordWrap(true);
        hint->setMinimumWidth(365);
        column->addWidget(hint);
        auto *tools = new QHBoxLayout;
        auto *load = new QPushButton(label("Import…"), this);
        auto *save = new QPushButton(label("Export…"), this);
        load->setIcon(QIcon::fromTheme(QStringLiteral("document-open")));
        save->setIcon(QIcon::fromTheme(QStringLiteral("document-save-as")));
        auto *defaults = new QPushButton(label("Defaults"), this);
        tools->addWidget(load);
        tools->addWidget(save);
        tools->addWidget(defaults);
        tools->addStretch();
        auto *safe = new QPushButton(label("Switch to native Dolphin"), this);
        safe->setIcon(QIcon::fromTheme(QStringLiteral("edit-undo")));
        tools->addWidget(safe);
        safe->setVisible(QFileInfo::exists(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
            + QStringLiteral("/dolphin-design-kit/installer.py")));
        column->addLayout(tools);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        column->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            auto next = values();
            if (!designWriteJson(designConfigPath("dolphin-design.json"), next))
                return reportError();
            designPreferences() = next;
            refreshDolphinStyle();
            accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(defaults, &QPushButton::clicked, this, [this] { display(designDefaults()); });
        connect(save, &QPushButton::clicked, this, [this] {
            auto path = QFileDialog::getSaveFileName(this, label("Export design preferences"),
                QStringLiteral("dolphin-design.json"), QStringLiteral("JSON (*.json)"));
            if (path.isEmpty())
                return;
            if (!designWriteJson(path, values()))
                reportError();
        });
        connect(load, &QPushButton::clicked, this, [this] {
            const auto path = QFileDialog::getOpenFileName(this, label("Import design preferences"),
                QString(), QStringLiteral("JSON (*.json)"));
            if (path.isEmpty())
                return;
            const auto preset = designReadJson(path);
            if (designValidPreset(preset))
                display(preset);
            else
                QMessageBox::warning(this, windowTitle(), label("Invalid or incompatible Dolphin Design preset."));
        });
        connect(safe, &QPushButton::clicked, this, [this] { nativeMode(); });
        const auto saved = designReadJson(designConfigPath("dolphin-design.json"));
        display(designValidPreset(saved) ? saved : designPreferences());
    }

private:
    QHash<QString, QCheckBox *> boxes;
    QColor tint;
    QComboBox *density;
    QComboBox *speed;
    QSpinBox *padding;
    QPushButton *accent;
    void updateAccent(QColor color)
    {
        tint = color;
        QPixmap swatch(16, 16);
        swatch.fill(color.isValid() ? color : palette().link().color());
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
