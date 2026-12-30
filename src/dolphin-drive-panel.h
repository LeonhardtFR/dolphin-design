// One focus target for the entire card, including its description. Keep the
// strings in the layout so that both translations wrap at larger font sizes.
class DolphinDriveRule final : public DolphinFeatureSwitch
{
public:
    DolphinDriveRule(QWidget *parent) : DolphinFeatureSwitch(label("Hide disconnected drives"), parent)
    {
        setObjectName(QStringLiteral("DolphinDriveAuto"));
        setFocusPolicy(Qt::StrongFocus);
        auto policy = QSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        auto *box = new QVBoxLayout(this);
        box->setContentsMargins(15, 14, 15, 14);
        box->setSpacing(7);
        auto *row = new QHBoxLayout;
        row->setSpacing(0);
        row->addSpacing(26);
        title = new QLabel(accessibleName(), this);
        title->setObjectName(QStringLiteral("DolphinDriveHeading"));
        title->setMinimumHeight(22);
        row->addWidget(title, 1);
        row->addSpacing(48);
        box->addLayout(row);
        subtitle = new QLabel(this);
        subtitle->setObjectName(QStringLiteral("DolphinDriveHint"));
        for (auto *line : {title, subtitle}) {
            line->setAttribute(Qt::WA_TransparentForMouseEvents);
            line->setTextFormat(Qt::PlainText);
            line->setWordWrap(true);
        }
        box->addWidget(subtitle);
        connect(this, &QCheckBox::toggled, this, [this] { describe(); });
        describe();
    }

    QSize sizeHint() const override { return {320, heightForWidth(320)}; }
    QSize minimumSizeHint() const override { return {0, layout()->minimumSize().height()}; }
    int heightForWidth(int w) const override { return layout()->totalHeightForWidth(w); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto colors = palette();
        const auto ink = colors.windowText().color();
        const auto base = parentWidget()->palette().window().color();
        const auto accent = designReadableAccent(colors.link().color(), base, ink);
        const auto t = slide.value();
        const auto tint = dolphinMixColor(ink, accent, t);
        const bool focused = hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto depth = isDown() ? .09 : underMouse() ? .045 : 0.;
        auto idle = base.lightnessF() > .5 ? QColor(Qt::white) : dolphinMixColor(base, ink, .046);
        p.setPen(QPen(focused ? accent : dolphinMixColor(base, tint, .12 + .15*t + depth), focused ? 1.6 : 1.));
        p.setBrush(dolphinMixColor(dolphinMixColor(idle, dolphinMixColor(base, accent, .088), t), tint, depth));
        p.drawRoundedRect(QRectF(rect()).adjusted(1,1,-1,-1), 11, 11);
        const qreal y = title->geometry().center().y() + .5;
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        p.save();
        p.translate(rtl ? width() - 24 : 24, y);
        p.setPen(QPen(dolphinMixColor(dolphinMixColor(base, ink, .72), accent, t),
                      1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        for (int i = 0; i < 2; ++i) {
            p.drawArc(QRectF(-6.5, -6.5, 13, 13), 28 * 16, 135 * 16);
            p.drawPolyline(QPolygonF{{2.7,-3.1}, {6.5,-3.1}, {6.5,-7.0}});
            p.rotate(180);
        }
        p.restore();
        paintTrack(p, QRectF(rtl ? 15 : width() - 52, y - 10, 37, 20), base, ink, accent);
    }

private:
    QLabel *title;
    QLabel *subtitle;
    void describe()
    {
        subtitle->setText(isChecked() ? label("Drives return when reconnected.") : label("Recent drives stay visible in gray."));
        setAccessibleDescription(subtitle->text());
        updateGeometry();
    }
};

class DolphinDriveNoteIcon final : public QWidget
{
public:
    explicit DolphinDriveNoteIcon(QWidget *parent) : QWidget(parent) { setFixedSize(18, 19); }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(designReadableAccent(palette().link().color(), palette().window().color(),
                     palette().windowText().color()), 1.45, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        QPainterPath eye;
        eye.moveTo(6.7, 4.7);
        eye.cubicTo(11, 3.2, 15, 6, 17, 9.5);
        eye.quadTo(16.2,11,14.4,12.4);
        eye.moveTo(11.5,14.3);
        eye.cubicTo(7,15.8,3,13,1,9.5);
        eye.quadTo(2.2,7.4,4,6);
        eye.moveTo(2.3,2.4);
        eye.lineTo(15.7,16.3);
        p.drawPath(eye);
        p.drawArc(QRectF(6.5, 7, 5, 5), 146*16, 164*16);
    }
};

class DolphinDrivePanel final : public QFrame
{
public:
    using Record = DolphinDriveHistory::Record;
    explicit DolphinDrivePanel(QWidget *parent) : QFrame(parent)
    {
        setObjectName(QStringLiteral("DolphinDrivePanel"));
        setAccessibleName(label("Manage drives"));
        setAutoFillBackground(true);
        setFocusPolicy(Qt::StrongFocus);
        auto *column = new QVBoxLayout(this);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(0);
        auto *head = new QHBoxLayout;
        head->setContentsMargins(19, 13, 12, 12);
        auto *title = text(this, accessibleName(), true);
        auto f = title->font();
        f.setPointSizeF(qMax(11., font().pointSizeF() + 1.5));
        title->setFont(f);
        head->addWidget(title, 1);
        auto *close = action(this, "DolphinDrivePanelClose", "window-close-symbolic", label("Close"), true);
        close->setFixedSize(30, 30);
        head->addWidget(close);
        column->addLayout(head);
        connect(close, &QToolButton::clicked, this, [this] { dismiss(); });
        auto *escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
        escape->setContext(Qt::WidgetWithChildrenShortcut);
        connect(escape, &QShortcut::activated, this, [this] { dismiss(); });
        area = new QScrollArea(this);
        area->setFrameShape(QFrame::NoFrame);
        area->setWidgetResizable(true);
        area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        column->addWidget(area, 1);
        auto *page = new QWidget;
        page->setObjectName(QStringLiteral("DolphinDrivePanelPage"));
        auto *body = new QVBoxLayout(page);
        body->setContentsMargins(18, 2, 18, 14);
        body->setSpacing(12);
        automatic = new DolphinDriveRule(page);
        body->addWidget(automatic);
        connect(automatic, &QCheckBox::clicked, this, [this](bool on) {
            if (registry)
                registry->setAutomatic(on);
        });
        rows = new QVBoxLayout;
        rows->setSpacing(7);
        body->addLayout(rows);
        body->addStretch();
        area->setWidget(page);
        note = new QFrame(this);
        note->setObjectName(QStringLiteral("DolphinDriveNote"));
        auto *info = new QHBoxLayout(note);
        info->setContentsMargins(19, 14, 19, 14);
        info->setSpacing(10);
        info->addWidget(new DolphinDriveNoteIcon(note), 0, Qt::AlignTop);
        tip = text(note, {});
        info->addWidget(tip, 1);
        column->addWidget(note);
        setVisible(false);
    }

    std::function<void()> dismiss;

    void adapt(bool compact)
    {
        note->setVisible(height() >= 436);
        tip->setText(compact ? label("Close this panel and use a drive’s menu to hide it. Your files stay intact.")
                             : label("Hiding a drive removes it from This PC and the sidebar. Your files stay intact."));
    }

    void render(DolphinDriveRegistry *source)
    {
        registry = source;
        if (!registry || isHidden())
            return;
        const auto top = area->verticalScrollBar()->value();
        const auto *focus = QApplication::focusWidget();
        const bool refocus = focus && isAncestorOf(focus) && focus != automatic;
        const auto oldId = refocus ? focus->accessibleName() : QString();
        const auto &h = registry->history;
        automatic->setChecked(h.automatic);
        while (rows->count()) {
            auto *item = rows->takeAt(0);
            item->widget()->hide();
            item->widget()->deleteLater();
            delete item;
        }
        heading(label("Hidden by you"), h.hidden.size(), true);
        if (h.hidden.isEmpty())
            rows->addWidget(text(this, label("Drives you hide stay here until you show them again.")));
        for (const auto &r : h.hidden)
            entry(r, true);
        const auto recent = h.away();
        heading(label("Recently disconnected"), recent.size(), false);
        if (recent.isEmpty())
            rows->addWidget(text(this, label("No recent disconnections.")));
        for (const auto &r : recent)
            entry(r, false);
        if (!recent.isEmpty())
            rows->addWidget(text(this, label("Up to 5 drives, for 24 hours or until the session ends.")));
        if (refocus) {
            automatic->setFocus(Qt::OtherFocusReason);
            for (auto *b : findChildren<QToolButton *>())
                if (b->isVisibleTo(this) && b->accessibleName() == oldId)
                    b->setFocus(Qt::OtherFocusReason);
        }
        QTimer::singleShot(0, area, [this, top] { area->verticalScrollBar()->setValue(top); });
    }

private:
    QPointer<DolphinDriveRegistry> registry;
    QVBoxLayout *rows;
    QScrollArea *area;
    QCheckBox *automatic;
    QFrame *note;
    QLabel *tip;

    static QLabel *text(QWidget *parent, const QString &value, bool bold = false)
    {
        auto *out = new QLabel(value, parent);
        out->setTextFormat(Qt::PlainText);
        out->setWordWrap(true);
        out->setObjectName(bold ? QStringLiteral("DolphinDriveHeading") : QStringLiteral("DolphinDriveHint"));
        return out;
    }

    static QToolButton *action(QWidget *parent, const char *name, const char *icon, const QString &value, bool iconOnly = false)
    {
        auto *button = new QToolButton(parent);
        button->setObjectName(QString::fromLatin1(name));
        button->setToolTip(value);
        button->setAccessibleName(value);
        button->setText(value);
        button->setIcon(QIcon::fromTheme(QString::fromLatin1(icon)));
        button->setIconSize(QSize(16, 16));
        button->setFocusPolicy(Qt::StrongFocus);
        if (button->icon().isNull() && iconOnly)
            button->setText(QStringLiteral("…"));
        else if (!iconOnly)
            button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        return button;
    }

    void heading(const QString &name, int count, bool manual)
    {
        auto *line = new QWidget;
        auto *box = new QHBoxLayout(line);
        box->setContentsMargins(0, 9, 0, 1);
        box->setSpacing(8);
        auto *caption = text(line, name, true);
        caption->setWordWrap(manual && count > 1);
        box->addWidget(caption);
        auto *badge = text(line, QString::number(count));
        badge->setObjectName(QStringLiteral("DolphinDriveNumber"));
        badge->setWordWrap(false);
        badge->setAlignment(Qt::AlignCenter);
        box->addWidget(badge, 0, Qt::AlignVCenter);
        box->addStretch();
        if (manual && count > 1) {
            auto *all = action(line, "DolphinDriveRestoreAll", "view-refresh", label("Show all"));
            all->setToolButtonStyle(Qt::ToolButtonTextOnly);
            box->addWidget(all);
            connect(all, &QToolButton::clicked, this, [this] { if (registry) registry->restore(); });
        }
        rows->addWidget(line);
    }

    void entry(const Record &r, bool manual)
    {
        auto *line = new QFrame;
        line->setObjectName(QStringLiteral("DolphinDriveRow"));
        auto *box = new QHBoxLayout(line);
        box->setContentsMargins(1, 9, 0, 9);
        box->setSpacing(9);
        const bool connected = registry->history.present.contains(r.key);
        auto *glyph = new QLabel(line);
        const auto icon = r.phone ? QIcon::fromTheme(QStringLiteral("phone")) :
            dolphinSidebarDriveIcon(DolphinDrive{r.kind, {}, {}, {}, {}, {}});
        auto image = icon.pixmap(QSize(30, 30), devicePixelRatioF(), connected ? QIcon::Normal : QIcon::Disabled);
        if (!connected && !image.isNull()) {
            QPainter p(&image);
            p.setRenderHint(QPainter::Antialiasing);
            const auto corner = image.deviceIndependentSize();
            const auto base = palette().window().color();
            p.setPen(QPen(base, 1.5));
            p.setBrush(base.lightnessF() < .5 ? QColor("#edc684") : QColor("#915610"));
            p.drawEllipse(QPointF(corner.width() - 4.5, corner.height() - 4.5), 4, 4);
        }
        glyph->setPixmap(image);
        glyph->setFixedWidth(31);
        box->addWidget(glyph);
        auto *labels = new QVBoxLayout;
        labels->setSpacing(3);
        auto *title = new DolphinElidedLabel(Qt::ElideRight, line);
        title->setObjectName(QStringLiteral("DolphinDriveHeading"));
        title->setText(r.name);
        title->setToolTip(Qt::convertFromPlainText(r.name));
        labels->addWidget(title);
        const auto description = !manual ? label(!registry->history.automatic || r.showOffline ? "Visible offline" : "Hidden automatically")
            : r.temporary ? label("This session only") : !connected ? label("Disconnected")
            : r.phone ? QStringLiteral("KDE Connect") : label(r.kind == DolphinDrive::Removable ? "USB drive" :
              r.kind == DolphinDrive::Network ? "Network share" : "Local drive");
        labels->addWidget(text(line, description));
        box->addLayout(labels, 1);
        if (manual) {
            auto *restore = action(line, "DolphinDriveRestore", "view-visible", label("Show again"));
            restore->setAccessibleName(label("Show %1 again").arg(r.name));
            box->addWidget(restore);
            connect(restore, &QToolButton::clicked, this, [this, r] { if (registry) registry->restore(r.key); });
        } else {
            auto *more = action(line, "DolphinDriveOfflineMenu", "view-more-horizontal-symbolic", label("Options for %1").arg(r.name), true);
            auto *menu = new QMenu(more);
            if (registry->history.automatic)
                menu->addAction(label(r.showOffline ? "Hide offline" : "Show offline"), this, [this, r] {
                    if (registry) registry->toggleOffline(r.key);
                });
            menu->addAction(label("Hide drive"), this, [this, r] { if (registry) registry->hideDrive(r.key); });
            more->setPopupMode(QToolButton::InstantPopup);
            more->setMenu(menu);
            box->addWidget(more);
        }
        rows->addWidget(line);
    }
};
