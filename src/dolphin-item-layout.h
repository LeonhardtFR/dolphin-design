// The launcher checks the installed Dolphin and Qt ABI before loading these hooks.
// The field layout follows KDE Dolphin's kitemviews/kitemliststyleoption.h.
class __attribute__((visibility("default"))) KItemListStyleOption
{
public:
    KItemListStyleOption();
    virtual ~KItemListStyleOption();
    QRect rect;
    QFont font;
    QFontMetrics fontMetrics;
    QPalette palette;
    int padding;
    int horizontalMargin;
    int verticalMargin;
    int iconSize;
    bool extendedSelectionRegion;
    int maxTextLines;
    int maxTextWidth;
    bool operator==(const KItemListStyleOption &) const;
    bool operator!=(const KItemListStyleOption &) const;
};

namespace {
// The grid keeps Dolphin's configured line limit. Let the selection bar show
// the whole name, including unbroken filenames, without widening the window.
class DolphinSelectionName final : public QLabel
{
public:
    explicit DolphinSelectionName(QWidget *parent) : QLabel(parent)
    {
        setTextFormat(Qt::PlainText);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        setWordWrap(true);
    }

    QSize minimumSizeHint() const override { return {0, fontMetrics().height()}; }
    QSize sizeHint() const override { return {0, heightForWidth(width())}; }
    int heightForWidth(int available) const override { return layoutName(available); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setPen(palette().windowText().color());
        layoutName(width(), &painter);
    }

private:
    int layoutName(int available, QPainter *painter = nullptr) const
    {
        if (available <= 0 || text().isEmpty())
            return fontMetrics().height();
        QTextLayout layout(text(), font());
        QTextOption options;
        options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout.setTextOption(options);
        qreal extent = 0;
        layout.beginLayout();
        for (;;) {
            auto line = layout.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(available);
            line.setPosition(QPointF(0, extent));
            extent += line.height();
        }
        layout.endLayout();
        if (painter)
            layout.draw(painter, QPointF(0, qMax(0., (height() - extent) / 2.)));
        return static_cast<int>(std::ceil(extent));
    }
};

class DolphinDetailsHeaderStyle final : public QProxyStyle
{
public:
    DolphinDetailsHeaderStyle(QGraphicsWidget *header, const QGraphicsWidget *list) : header(header), list(list)
    {
        setParent(header);
    }

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget) const override
    {
        const auto *cell = qstyleoption_cast<const QStyleOptionHeader *>(option);
        if (element != CE_Header || !cell) {
            QProxyStyle::drawControl(element, option, painter, widget);
            return;
        }
        if (cell->rect.isEmpty())
            return;

        const auto colors = header->palette();
        const bool hover = cell->state.testFlag(State_MouseOver);
        const bool pressed = cell->state.testFlag(State_Sunken);
        const auto bounds = cell->rect;
        auto line = colors.color(QPalette::Text);
        line.setAlpha(38);
        painter->save();
        painter->setClipRect(bounds, Qt::IntersectClip);
        const auto base = colors.base().color();
        painter->fillRect(bounds, pressed ? colors.highlight().color()
                                               : hover ? dolphinMixColor(base, colors.text().color(), .07) : base);
        painter->setPen(line);
        painter->drawLine(bounds.bottomLeft(), bounds.bottomRight());
        const auto direction = list->layoutDirection();
        const bool rtl = direction == Qt::RightToLeft;
        static const auto expanding = symbol<bool (*)(const QGraphicsWidget *)>("_ZNK13KItemListView21supportsItemExpandingEv");
        static const auto itemSize = symbol<QSizeF (*)(const QGraphicsWidget *)>("_ZNK13KItemListView8itemSizeEv");
        static const auto columns = symbol<QList<QByteArray> (*)(const QGraphicsWidget *)>("_ZNK21KItemListHeaderWidget7columnsEv");
        const auto roles = columns ? columns(header) : QList<QByteArray>();
        const int position = rtl ? static_cast<int>(roles.size()) - 1 - cell->section : cell->section;
        const bool first = position == 0;
        const auto role = roles.value(position);
        const bool rightAligned = !rtl && (role == "size" || role == "modificationtime");
        const int room = qMax(6, bounds.width() - 54);
        const int inset = first && expanding && itemSize && expanding(list) ?
            qBound(6, qRound(itemSize(list).height()), room) : 6;

        const bool sorting = cell->sortIndicator != QStyleOptionHeader::None;
        const auto logical = bounds.adjusted(inset, 0, sorting && !first ? -21 : -6, -1);
        const auto textRect = QStyle::visualRect(direction, bounds, logical);
        const auto textColor = pressed ? colors.highlightedText().color()
                                       : first ? colors.text().color() : colors.placeholderText().color();
        auto headingFont = painter->font();
        if (first)
            headingFont.setWeight(QFont::DemiBold);
        painter->setFont(headingFont);
        painter->setPen(textColor);
        if (textRect.width() > 0) {
            const auto text = painter->fontMetrics().elidedText(cell->text, Qt::ElideRight, textRect.width());
            const auto alignment = rightAligned ? Qt::AlignTrailing : Qt::AlignLeading;
            painter->drawText(textRect, QStyle::visualAlignment(direction, alignment | Qt::AlignVCenter), text);
        }
        if (sorting) {
            painter->setRenderHint(QPainter::Antialiasing);
            const int nearTitle = inset + painter->fontMetrics().horizontalAdvance(cell->text) + 10;
            const int offset = first ? qMin(bounds.width() - 10, nearTitle) : bounds.width() - 10;
            const QPointF center(rtl ? bounds.right() - offset : bounds.left() + offset, bounds.center().y());
            const qreal lift = cell->sortIndicator == QStyleOptionHeader::SortDown ? -1.75 : 1.75;
            painter->drawPolyline(QPolygonF{center + QPointF(-3.5, -lift), center + QPointF(0, lift),
                                           center + QPointF(3.5, -lift)});
        }
        painter->restore();
    }

private:
    QGraphicsWidget *const header;
    const QGraphicsWidget *const list;
};
}

extern "C" __attribute__((visibility("default")))
bool dolphin_file_column_alignment(const void *item, const QByteArray &role)
    asm("_ZNK19KFileItemListWidget18isRoleRightAlignedERK10QByteArray");
bool dolphin_file_column_alignment(const void *item, const QByteArray &role)
{
    static const auto aligned = symbol<decltype(&dolphin_file_column_alignment)>(
        "_ZNK19KFileItemListWidget18isRoleRightAlignedERK10QByteArray", RTLD_NEXT);
    return (layoutEnabled && role == "modificationtime") || (aligned && aligned(item, role));
}

extern "C" __attribute__((visibility("default")))
qreal dolphin_details_column_padding(const KItemListStyleOption &option)
    asm("_ZN23KStandardItemListWidget13columnPaddingERK20KItemListStyleOption");
qreal dolphin_details_column_padding(const KItemListStyleOption &option)
{
    static const auto padding = symbol<decltype(&dolphin_details_column_padding)>(
        "_ZN23KStandardItemListWidget13columnPaddingERK20KItemListStyleOption", RTLD_NEXT);
    return padding(option) * (layoutEnabled ? 2. / 3. : 1.);
}

extern "C" __attribute__((visibility("default")))
void dolphin_grid_height(const void *informant, QList<std::pair<qreal, bool>> &hints, qreal &width, const QGraphicsWidget *list)
    asm("_ZNK32KStandardItemListWidgetInformant33calculateIconsLayoutItemSizeHintsER5QListISt4pairIdbEERdPK13KItemListView");
void dolphin_grid_height(const void *informant, QList<std::pair<qreal, bool>> &hints, qreal &width, const QGraphicsWidget *list)
{
    static const auto calculate = symbol<decltype(&dolphin_grid_height)>(
        "_ZNK32KStandardItemListWidgetInformant33calculateIconsLayoutItemSizeHintsER5QListISt4pairIdbEERdPK13KItemListView", RTLD_NEXT);
    static const auto style = symbol<const KItemListStyleOption &(*)(const QGraphicsWidget *)>("_ZNK13KItemListView11styleOptionEv");
    static const auto roles = symbol<QList<QByteArray> (*)(const QGraphicsWidget *)>("_ZNK13KItemListView12visibleRolesEv");
    calculate(informant, hints, width, list);
    if (!layoutEnabled || !style || !roles || !list->inherits("DolphinItemListView"))
        return;
    const auto &option = style(list);
    // Reserve a baseline for short labels only. Longer labels retain their
    // native measurements, including when KDE allows unlimited lines.
    const int lines = (option.maxTextLines == 1 ? 1 : 2) + qMax(0, static_cast<int>(roles(list).size()) - 1);
    const qreal height = option.iconSize + option.padding * 3 + lines * option.fontMetrics.lineSpacing();
    for (auto &hint : hints)
        hint.first = qMax(hint.first, height);
}
