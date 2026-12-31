// Real radio buttons expose names, state and arrow-key navigation. Paint the
// swatches here so the theme cannot replace them with a native radio dot.
class DolphinFolderChoice final : public QRadioButton
{
public:
    DolphinFolderChoice(const QString &name, bool swatch, QWidget *owner)
        : QRadioButton(owner), swatch(swatch), hover(this, 125, [this](qreal) { update(); })
    {
        setAccessibleName(name);
        setToolTip(name);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    QColor tint;
    QSize sizeHint() const override { return swatch ? QSize(36, 36) : QSize(52, 40); }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    bool hitButton(const QPoint &point) const override { return rect().contains(point); }
    void enterEvent(QEnterEvent *e) override { QRadioButton::enterEvent(e); hover.move(1.); }
    void leaveEvent(QEvent *e) override { QRadioButton::leaveEvent(e); hover.move(0.); }
    void paintEvent(QPaintEvent *) override
    {
        const auto surface = palette().window().color();
        const auto ink = palette().windowText().color();
        const auto accent = designReadableAccent(palette().link().color(), surface, ink);
        const bool focus = hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange);
        const auto edge = dolphinMixColor(surface, ink, .08 + .2 * hover.value());
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(isChecked() || focus ? accent : edge, focus ? 2.5 : isChecked() ? 1.5 : 1.));
        p.setBrush(dolphinMixColor(surface, isChecked() ? accent : ink,
            (isChecked() ? .14 : .035) + .065 * hover.value() + (isDown() ? .045 : 0.)));
        const QPointF center(width() / 2., height() / 2.);
        if (!swatch) {
            p.drawRoundedRect(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5), 8, 8);
            icon().paint(&p, QRect((width()-20)/2, (height()-20)/2 + int(isDown()) - qRound(hover.value()), 20, 20));
            return;
        }
        if (focus || isChecked() || hover.value() > 0.)
            p.drawEllipse(center, 16.5, 16.5);
        if (!tint.isValid()) {
            p.setPen(QPen(ink, 1.8, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(center - QPointF(6, 0), center + QPointF(6, 0));
            p.drawLine(center - QPointF(0, 6), center + QPointF(0, 6));
            return;
        }
        QLinearGradient fill(center - QPointF(8, 12), center + QPointF(8, 12));
        fill.setColorAt(0, dolphinMixColor(tint, Qt::white, .28));
        fill.setColorAt(1, tint);
        p.setBrush(fill);
        p.setPen(Qt::NoPen);
        const qreal radius = 12.5 + hover.value() - int(isDown());
        p.drawEllipse(center, radius, radius);
        if (isChecked()) {
            const auto check = designLuminance(dolphinMixColor(tint, Qt::white, .14)) > .18 ? Qt::black : Qt::white;
            p.setPen(QPen(check, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolyline(QPolygonF{center + QPointF(-5, 0), center + QPointF(-1.5, 3.5), center + QPointF(5, -3.5)});
        }
    }

private:
    const bool swatch;
    DolphinTransition hover;
};

class DolphinFolderDesigner final : public QDialog
{
public:
    DolphinFolderDesigner(QWidget *owner, const QList<QUrl> &targets)
        : QDialog(owner), folders(targets), color(designFolderColor(folders.first())),
          emblem(designFolderEmblem(folders.first()))
    {
        setObjectName("DolphinFolderDesigner");
        setWindowTitle(folders.size() == 1 ? label("Customize folder") : label("Customize folders"));
        setAttribute(Qt::WA_DeleteOnClose);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(18, 18, 18, 16);
        layout->setSpacing(9);
        layout->setSizeConstraint(QLayout::SetFixedSize);

        auto *card = new QFrame(this);
        card->setObjectName("DolphinFolderCard");
        card->setStyleSheet("QFrame#DolphinFolderCard { background: palette(base); border-radius: 12px; }");
        auto *head = new QVBoxLayout(card);
        head->setContentsMargins(12, 8, 12, 14);
        head->setSpacing(2);
        preview = new QLabel(card);
        preview->setObjectName("DolphinFolderPreview");
        preview->setFixedSize(86, 86);
        preview->setAlignment(Qt::AlignCenter);
        head->addWidget(preview, 0, Qt::AlignCenter);
        const auto name = folders.size() == 1
            ? QDir::toNativeSeparators(QDir::cleanPath(folders.first().toLocalFile())).section('/', -1)
            : label("%1 folders").arg(folders.size());
        auto *caption = new QLabel(card);
        caption->setTextFormat(Qt::PlainText);
        caption->setAccessibleName(name);
        caption->setText(caption->fontMetrics().elidedText(name.isEmpty() ? QStringLiteral("/") : name, Qt::ElideMiddle, 340));
        caption->setToolTip(Qt::convertFromPlainText(name));
        head->addWidget(caption, 0, Qt::AlignCenter);
        layout->addWidget(card);

        const auto section = [this, layout](const QString &title) {
            auto *row = new QHBoxLayout;
            auto *heading = new QLabel(title, this);
            auto f = heading->font();
            f.setWeight(QFont::DemiBold);
            heading->setFont(f);
            row->addWidget(heading);
            row->addStretch();
            auto *value = new QLabel(this);
            value->setForegroundRole(QPalette::PlaceholderText);
            row->addWidget(value);
            layout->addSpacing(3);
            layout->addLayout(row);
            return value;
        };
        colorLabel = section(label("Color"));
        auto *swatches = new QHBoxLayout;
        swatches->setSpacing(3);
        const std::pair<const char *, const char *> choices[] = {
            {"Default", "#ffbc39"}, {"Ocean", "#509cee"}, {"Lagoon", "#35b8ac"},
            {"Meadow", "#77bf5f"}, {"Honey", "#f5b634"}, {"Coral", "#ef785d"},
            {"Rose", "#e774a7"}, {"Iris", "#a484ec"}, {"Stone", "#8592a1"}, {"Custom color…", ""}};
        for (const auto &[title, hex] : choices) {
            const int id = colors.buttons().size();
            auto *choice = new DolphinFolderChoice(label(title), true, this);
            choice->setObjectName(QStringLiteral("DolphinFolderColor-%1").arg(id));
            if (*hex)
                choice->tint = QColor(hex);
            else
                custom = choice;
            colors.addButton(choice, id);
            swatches->addWidget(choice);
        }
        layout->addLayout(swatches);
        iconLabel = section(label("Icon"));
        auto *grid = new QGridLayout;
        grid->setSpacing(4);
        const std::pair<const char *, const char *> symbols[] = {
            {"", "Automatic"}, {"star", "Favorite"}, {"image", "Pictures"}, {"music", "Music"}, {"video", "Videos"},
            {"cube", "Project"}, {"drive", "Backup"}, {"archive", "Archive"}, {"list", "Documents"}, {"home", "Home"}};
        const bool light = palette().window().color().lightnessF() > .5;
        for (const auto &[key, title] : symbols) {
            const int id = icons.buttons().size();
            auto *choice = new DolphinFolderChoice(label(title), false, this);
            choice->setObjectName(QStringLiteral("DolphinFolderEmblem-") + (*key ? key : "none"));
            choice->setIcon(designArtwork(*key ? key : "folder", "symbols", light));
            choice->setProperty("emblem", QString::fromLatin1(key));
            icons.addButton(choice, id);
            grid->addWidget(choice, id / 5, id % 5);
        }
        layout->addLayout(grid);
        layout->addSpacing(6);
        auto *actions = new QDialogButtonBox(this);
        auto *reset = actions->addButton(label("Reset"), QDialogButtonBox::ResetRole);
        auto *cancel = actions->addButton(label("Cancel"), QDialogButtonBox::RejectRole);
        auto *apply = actions->addButton(label("Apply"), QDialogButtonBox::AcceptRole);
        reset->setObjectName("DolphinFolderReset");
        cancel->setObjectName("DolphinFolderCancel");
        apply->setObjectName("DolphinFolderApply");
        apply->setDefault(true);
        layout->addWidget(actions);
        connect(reset, &QPushButton::clicked, this, [this] {
            color = QColor();
            emblem.clear();
            refresh();
        });
        connect(actions, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(actions, &QDialogButtonBox::accepted, this, [this] {
            if (designSetFolderAppearance(folders, color, emblem))
                accept();
            else
                QMessageBox::warning(this, label("Dolphin Design"), label("Could not save these preferences."));
        });
        connect(&colors, &QButtonGroup::buttonClicked, this, [this](QAbstractButton *button) {
            if (button == custom) {
                refresh(false);
                auto *picker = new QColorDialog(color.isValid() ? color : QColor("#ffbc39"), this);
                picker->setAttribute(Qt::WA_DeleteOnClose);
                picker->setOption(QColorDialog::DontUseNativeDialog);
                picker->setWindowTitle(label("Folder color"));
                connect(picker, &QColorDialog::colorSelected, this, [this](const QColor &picked) {
                    if (picked.isValid()) {
                        color = picked;
                        refresh();
                    }
                });
                picker->open();
                return;
            }
            color = colors.id(button) ? static_cast<DolphinFolderChoice *>(button)->tint : QColor();
            refresh();
        });
        connect(&icons, &QButtonGroup::buttonClicked, this, [this](QAbstractButton *button) {
            emblem = button->property("emblem").toString();
            refresh();
        });
        auto *effect = new QGraphicsOpacityEffect(preview);
        preview->setGraphicsEffect(effect);
        reveal = new DolphinTransition(preview, 155, [effect](qreal t) { effect->setOpacity(.55 + .45 * t); });
        refresh(false);
    }

private:
    void refresh(bool animate = true)
    {
        auto *swatch = color.isValid() ? custom : colors.button(0);
        for (auto *button : colors.buttons()) {
            if (button != custom && colors.id(button) && static_cast<DolphinFolderChoice *>(button)->tint == color)
                swatch = button;
        }
        custom->tint = swatch == custom ? color : QColor();
        custom->update();
        swatch->setChecked(true);
        colorLabel->setText(swatch == custom ? color.name() : swatch->accessibleName());
        for (auto *button : icons.buttons()) {
            if (button->property("emblem").toString() == emblem) {
                button->setChecked(true);
                iconLabel->setText(button->accessibleName());
                break;
            }
        }
        const qreal dpr = devicePixelRatioF();
        preview->setPixmap(designFolderPixmap(color, preview->size() * dpr, dpr, emblem));
        if (animate)
            reveal->move(0., false);
        reveal->move(1., animate);
    }

    const QList<QUrl> folders;
    QColor color;
    QString emblem;
    QButtonGroup colors, icons;
    QLabel *preview, *colorLabel, *iconLabel;
    DolphinFolderChoice *custom = nullptr;
    DolphinTransition *reveal;
};

static void designCustomizeFolders(QWidget *window, const QList<QUrl> &folders)
{
    if (!window || folders.isEmpty())
        return;
    if (auto *existing = window->findChild<QDialog *>("DolphinFolderDesigner")) {
        if (existing->isVisible()) {
            existing->raise();
            existing->activateWindow();
            return;
        }
    }
    (new DolphinFolderDesigner(window, folders))->open();
}
