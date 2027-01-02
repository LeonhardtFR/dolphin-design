// Included in the layout module's anonymous namespace. The original two-row
// drive dashboard remains available in every pre-existing color scheme.
bool onyxTheme();

bool unifiedNavigation()
{
    return onyxTheme() || designFlag("unifiedHeader", false);
}

QIcon onyxNewIcon(const QColor &ink, qreal scale)
{
    const int size = qRound(scale * 16);
    QPixmap icon(size, size);
    icon.setDevicePixelRatio(scale);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(ink, 1.15, Qt::SolidLine, Qt::RoundCap));
    painter.drawEllipse(QPointF(8, 8), 6.3, 6.3);
    painter.drawLine(QPointF(5, 8), QPointF(11, 8));
    painter.drawLine(QPointF(8, 5), QPointF(8, 11));
    painter.end();
    return QIcon(icon);
}

// Use a single logical layout for the icon, label and menu indicator.
// The original action still owns the mnemonic, tooltip and popup.
class OnyxMenuButton final : public QToolButton
{
public:
    using QToolButton::QToolButton;

    QSize sizeHint() const override
    {
        auto size = QToolButton::sizeHint();
        if (onyxTheme())
            size.setWidth(contentWidth() + 2 * margin);
        return size;
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        if (!onyxTheme()) {
            QToolButton::paintEvent(event);
            return;
        }

        QStyleOptionToolButton panel;
        initStyleOption(&panel);
        panel.text.clear();
        panel.icon = QIcon();
        panel.features = QStyleOptionToolButton::None;
        QPainter p(this);
        style()->drawComplexControl(QStyle::CC_ToolButton, &panel, &p, this);

        const int x = (width() - contentWidth()) / 2;
        const int y = (height() - extent) / 2;
        const auto visual = [this](const QRect &r) {
            return QStyle::visualRect(layoutDirection(), rect(), r);
        };
        icon().paint(&p, visual(QRect(x, y, extent, extent)), Qt::AlignCenter,
                     isEnabled() ? QIcon::Normal : QIcon::Disabled);
        if (!labelled())
            return;

        int flags = Qt::AlignCenter | Qt::TextSingleLine | Qt::TextShowMnemonic;
        if (!style()->styleHint(QStyle::SH_UnderlineShortcut, &panel, this))
            flags |= Qt::TextHideMnemonic;
        const QRect caption(x + extent + gap, y, textWidth(), extent);
        style()->drawItemText(&p, visual(caption.adjusted(0, -margin, 0, margin)), flags,
                              panel.palette, isEnabled(), text(), QPalette::ButtonText);
        const QRect arrow(caption.right() + 1 + gap, y, arrowWidth, extent);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(panel.palette.buttonText(), 1.15, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.translate(QRectF(visual(arrow)).center());
        const QPointF points[] = {{-3.5, -1.5}, {0, 1.5}, {3.5, -1.5}};
        p.drawPolyline(points, 3);
    }

private:
    static constexpr int extent = 16, margin = 9, gap = 6, arrowWidth = 10;
    bool labelled() const { return toolButtonStyle() == Qt::ToolButtonTextBesideIcon; }
    int textWidth() const
    {
        return fontMetrics().size(Qt::TextSingleLine | Qt::TextShowMnemonic, text()).width();
    }
    int contentWidth() const
    {
        return extent + (labelled() ? gap + textWidth() + gap + arrowWidth : 0);
    }
};

// Replaced with the rest of the palette feedback on every scheme change.
// These are opaque Qt surfaces, independent of the compositor or wallpaper.
QString onyxStyle(const QPalette &palette)
{
    return QStringLiteral(R"QSS(
QToolBar#DolphinTabBand {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
              stop:0 #151c29, stop:0.6 #1e2738, stop:1 #141b28);
    border-bottom: 0;
}
QToolBar#DolphinTabBand QToolButton#DolphinAllTabs,
QToolBar#DolphinTabBand QToolButton#DolphinAddTab { background: transparent; }
QToolBar#DolphinTabBand QToolButton#DolphinAllTabs:hover,
QToolBar#DolphinTabBand QToolButton#DolphinAddTab:hover { background: palette(button); }
KToolBar#mainToolBar, QToolBar#DolphinCommands {
    background: palette(window);
    border-bottom: 0;
}
QToolBar#DolphinCommands { spacing: 5px; border-bottom: 1px solid #363b43; }
QToolBar#DolphinCommands > QToolButton { border-radius: 4px; }
QToolBar#DolphinCommands > QToolButton#DolphinNew:enabled {
    background: transparent; color: palette(window-text); font-weight: normal;
}
QToolBar#DolphinCommands > QToolButton#DolphinNew:disabled { font-weight: normal; }
QToolBar#DolphinCommands > QToolButton#DolphinNew:enabled:hover { background: palette(button); }
QToolBar#DolphinCommands > QToolButton#DolphinNew,
QToolBar#DolphinCommands > QToolButton#DolphinSort,
QToolBar#DolphinCommands > QToolButton#DolphinAppearance { padding-left: 0; padding-right: 0; }
KToolBar#mainToolBar KUrlNavigator,
KToolBar#mainToolBar QLineEdit#DolphinSearchInput,
KToolBar#mainToolBar QLineEdit#DolphinComputerFilter,
KToolBar#mainToolBar QToolButton#DolphinCompactSearch,
QWidget#DolphinLocationTrail {
    background: palette(button); border: 1px solid #4b505b; border-radius: 6px;
}
QWidget#DolphinComputerTrail { background: transparent; }
QWidget#DolphinComputerTrail QFrame#DolphinComputerRule { background: transparent; }
KToolBar#mainToolBar QLineEdit#DolphinSearchInput:focus,
KToolBar#mainToolBar QLineEdit#DolphinComputerFilter:focus { border-color: %1; }
QWidget#DolphinComputerHeader[active="true"], KFilePlacesView#DolphinGroupView::item:selected {
    background: palette(highlight); border: 0; border-radius: 6px;
}
QWidget#DolphinSectionHeader QPushButton#DolphinSectionTitle { font-weight: 600; color: #b6c1d1; }
QWidget#DolphinFileArea, QFrame#DolphinFileFrame { background: palette(base); border: 0; border-radius: 0; }
QWidget#DolphinFileFrame QWidget#DolphinSelectionBar {
    background: palette(alternate-base); border-top: 1px solid #3b3b3b;
}
QWidget#DolphinSelectionBar > QToolButton { padding: 0; border-radius: 6px; }
QWidget#DolphinSelectionBar QLabel { color: #c1ccda; background: transparent; }
QWidget#DolphinBatchBar, QWidget#DolphinClipboardNotice { background: #232934; border: 1px solid #404857; border-radius: 14px; }
QWidget#DolphinSelectionBar > QToolButton:checked { background: palette(highlight); }
)QSS").arg(palette.link().color().name());
}
