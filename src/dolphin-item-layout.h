#include <QStaticText>
#include <QTextBoundaryFinder>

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
// Read the same in-memory KFileItem used by Dolphin's own label informant.
// Avoid accessing the backing filesystem or the widget's private data hash.
KFileItem dolphinItemFile(const QGraphicsWidget *item, int offset = 0)
{
    static const auto model = symbol<const QObject *(*)(const QGraphicsWidget *)>("_ZNK13KItemListView5modelEv");
    static const auto index = symbol<int (*)(const QGraphicsWidget *)>("_ZNK15KItemListWidget5indexEv");
    static const auto count = symbol<int (*)(const QObject *)>("_ZNK14KFileItemModel5countEv");
    static const auto file = symbol<KFileItem (*)(const QObject *, int)>("_ZNK14KFileItemModel8fileItemEi");
    const auto *list = item ? item->parentWidget() : nullptr;
    if (!model || !index || !count || !file || !list || !list->inherits("DolphinItemListView"))
        return {};
    const auto *files = model(list);
    if (!files || !files->inherits("KFileItemModel"))
        return {};
    const int row = index(item);
    if (row < 0 || row + offset < 0 || row + offset >= count(files))
        return {};
    return file(files, row + offset);
}

thread_local const QGraphicsWidget *gridLabelItem = nullptr;

// Keep zoom levels and their stored values native. Only change the visual
// proportions of the two default densities when Dolphin rebuilds its cells.
static int &designGridPixels();
constexpr int gridIconPixels = 60;
constexpr int comfortableIconPixels = 28;
constexpr int comfortablePadding = 5;

int dolphinItemLayout(const QGraphicsWidget *list)
{
    static const auto layout = symbol<int (*)(const void *)>("_ZNK21KStandardItemListView10itemLayoutEv");
    return layout && list && list->inherits("DolphinItemListView") ? layout(list) : -1;
}

// Changing the cell height while Dolphin is sizing the header would recurse
// into the same layout pass. Refresh once, after all pending widths settle.
constexpr auto stackSizeKey = "dolphinStackSize";
constexpr auto sizeLabelKey = "dolphinSizeLabel";
void stackSizeColumn(QGraphicsWidget *list, bool enabled)
{
    static const auto update = symbol<void (*)(QGraphicsWidget *)>("_ZN19DolphinItemListView14updateGridSizeEv");
    if (!update || list->property(stackSizeKey).toBool() == enabled)
        return;
    list->setProperty(stackSizeKey, enabled);
    QTimer::singleShot(0, list, [list, enabled] {
        if (dolphinItemLayout(list) == 2 && list->property(stackSizeKey).toBool() == enabled)
            update(list);
    });
}

bool sizeColumnStacked(const QGraphicsWidget *list)
{
    if (!list || !list->property(stackSizeKey).toBool())
        return false;
    static const auto headerOf = symbol<const void *(*)(const QGraphicsWidget *)>("_ZNK13KItemListView6headerEv");
    static const auto automatic = symbol<bool (*)(const void *)>("_ZNK15KItemListHeader23automaticColumnResizingEv");
    const auto *header = headerOf ? headerOf(list) : nullptr;
    return header && automatic && automatic(header);
}

const KItemListStyleOption *dolphinLabelStyle(const QGraphicsWidget *item)
{
    static const auto style = symbol<const KItemListStyleOption &(*)(const QGraphicsWidget *)>(
        "_ZNK15KItemListWidget11styleOptionEv");
    const auto *list = item->parentWidget();
    return style && list && list->inherits("DolphinItemListView") ? &style(item) : nullptr;
}

QFont dolphinLabelFont(const QGraphicsWidget *item, const KItemListStyleOption &option)
{
    static const auto adjusted = symbol<QFont (*)(const QGraphicsWidget *, const QFont &)>(
        "_ZNK19KFileItemListWidget14customizedFontERK5QFont");
    return adjusted && item->inherits("KFileItemListWidget") ? adjusted(item, option.font) : option.font;
}

// Keep the full label in the model, editor and accessibility tree. Only this
// copy, passed to the icon's text cache, receives a line break. Moving
// the break inside the last word prevents a lone letter or suffix on line 2.
QString balancedGridLabel(QString text, const QFont &font, int width, int limit)
{
    if (limit == 1 || width <= 0 || text.size() < 5)
        return text;
    const QFontMetricsF metrics(font);
    const int start = text.lastIndexOf(QLatin1Char(' ')) + 1;
    const QString word = text.mid(start);
    const auto length = metrics.horizontalAdvance(word);
    if (length <= width || length > width * 1.4)
        return text;
    // Break only between graphemes. Keep a file's extension on the same
    // line as part of the stem, even when KDE adds wrap hints at dots.
    QTextBoundaryFinder boundaries(QTextBoundaryFinder::Grapheme, word);
    boundaries.setPosition(word.size() / 2);
    if (!boundaries.isAtBoundary())
        boundaries.toNextBoundary();
    const int split = boundaries.position();
    if (split < 2 || word.size() - split < 2 ||
        metrics.horizontalAdvance(word.left(split)) > width ||
        metrics.horizontalAdvance(word.mid(split)) > width)
        return text;
    if (start && limit > 0) {
        QTextLayout preceding(text.left(start).trimmed(), font);
        QTextOption options;
        options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        preceding.setTextOption(options);
        preceding.beginLayout();
        for (;;) {
            auto line = preceding.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(width);
        }
        preceding.endLayout();
        if (preceding.lineCount() + 2 > limit)
            return text;
    }
    return text.insert(start + split, QChar::LineSeparator);
}

// Compare a bounded neighbourhood of the current row. This is called by
// Dolphin only for elided labels, never for every entry of a large directory.
QString distinctFileLabel(const QGraphicsWidget *item, QString text, const QFontMetrics &fm,
                          int width, const QString &native)
{
    if (width <= 0)
        return native;
    const auto file = dolphinItemFile(item);
    if (file.isNull())
        return native;
    const auto name = file.text();
    // For icons Dolphin passes just the last line, with KDE wrap hints.
    if (item == gridLabelItem)
        text.remove(QChar(0x200b));
    if (!name.endsWith(text))
        return native;
    const int dot = text.lastIndexOf(QLatin1Char('.'));
    const QString extension = dot > 0 && !file.isDir() ? text.mid(dot) : QString();
    const auto stem = text.left(text.size() - extension.size());
    const int room = width - fm.horizontalAdvance(extension);
    const int ellipsis = fm.horizontalAdvance(QChar(0x2026));
    if (room <= ellipsis)
        return native;
    int common = 0;
    struct Neighbour { QString name; int prefix; };
    Neighbour neighbours[4];
    int count = 0;
    for (const int offset : {-2, -1, 1, 2}) {
        const auto other = dolphinItemFile(item, offset);
        if (other.isNull())
            continue;
        const auto next = other.text();
        if (next == name)
            continue;
        int at = 0;
        while (at < name.size() && at < next.size() && name.at(at) == next.at(at))
            ++at;
        neighbours[count++] = {next, at};
        common = qMax(common, at);
    }
    const int pivot = common - static_cast<int>(name.size() - text.size());
    const int cut = native.indexOf(QChar(0x2026));
    if (cut >= 0 && native.endsWith(extension) &&
        (pivot < cut || pivot >= text.size() - (native.size() - cut - 1)))
        return native;
    if (common >= 3 && pivot >= 0 && pivot < stem.size()) {
        QTextBoundaryFinder boundaries(QTextBoundaryFinder::Grapheme, stem);
        boundaries.setPosition(pivot);
        if (!boundaries.isAtBoundary())
            boundaries.toPreviousBoundary();
        int at = boundaries.position();
        // Include the beginning of a short distinguishing word, unless
        // doing so would push the distinguishing character out of view.
        int word = at;
        while (word && stem.at(word - 1).isLetterOrNumber())
            --word;
        if (fm.horizontalAdvance(stem.mid(word, at - word)) < room / 4)
            at = word;
        const auto tail = stem.mid(at);
        const auto gap = QLatin1Char(' ');
        const auto key = tail.section(gap, 0, 0);
        // Two pairs can share the same ending (e.g. two languages with
        // a draft and a final version each). Keep both varying words.
        int earlier = -1;
        for (int i = 0; i < count; ++i) {
            const auto &other = neighbours[i];
            const int pos = other.prefix - static_cast<int>(name.size() - text.size());
            if (pos >= 0 && pos < at && other.name.endsWith(tail + extension))
                earlier = qMax(earlier, pos);
        }
        auto withContext = [&](int start, const QString &variant) {
            const int budget = room - fm.horizontalAdvance(variant) - fm.horizontalAdvance(gap) - 2;
            if (item != gridLabelItem && budget >= ellipsis + 3 * fm.averageCharWidth())
                return fm.elidedText(stem.left(start).trimmed(), Qt::ElideRight, budget) + gap + variant + extension;
            return QString(QChar(0x2026)) + variant + extension;
        };
        if (earlier >= 0 && !key.isEmpty()) {
            const QString first = stem.mid(earlier).section(gap, 0, 0);
            const int budget = room - ellipsis - fm.horizontalAdvance(gap) - fm.horizontalAdvance(key);
            if (budget >= ellipsis + 2 * fm.averageCharWidth() && !first.isEmpty()) {
                const auto part = fm.elidedText(first, Qt::ElideRight, budget);
                return withContext(earlier, part + gap + key);
            }
        }
        const int before = room - fm.horizontalAdvance(tail) - fm.horizontalAdvance(gap);
        if (before >= ellipsis && at)
            return fm.elidedText(stem.left(at).trimmed(), Qt::ElideRight, before) + gap + tail + extension;
        // Keep a complete distinguishing word when the rest of the common
        // suffix would only leave room for a few letters and two ellipses.
        if (at && key.size() >= 3 && pivot < at + key.size() && fm.horizontalAdvance(key) + ellipsis <= room)
            return withContext(at, key);
        // Very narrow columns need the first few distinguishing letters
        // more than a second omission mark.
        const bool prefix = at && room >= 2 * ellipsis + 3 * fm.averageCharWidth();
        const auto marker = prefix ? QString(QChar(0x2026)) : QString();
        return marker + fm.elidedText(tail, Qt::ElideRight, room - fm.horizontalAdvance(marker)) + extension;
    }
    if (!extension.isEmpty() && !native.endsWith(extension))
        return fm.elidedText(stem, Qt::ElideRight, room) + extension;
    return native;
}

// QGraphicsScene may dispatch paint through QGraphicsWidget or its
// QGraphicsItem base. Scope the adaptation to this delegate's first static
// text (the filename). Selection, editing and additional columns stay native.
constexpr auto delegatePaint = "_ZThn16_N23KStandardItemListWidget5paintEP8QPainterPK24QStyleOptionGraphicsItemP7QWidget";
constexpr auto widgetPaint = "_ZN23KStandardItemListWidget5paintEP8QPainterPK24QStyleOptionGraphicsItemP7QWidget";
constexpr auto drawStaticLabel = "_ZN8QPainter14drawStaticTextERK7QPointFRK11QStaticText";
bool dolphinItemPaintAvailable()
{
    static const bool available = symbol<void *>(widgetPaint, RTLD_NEXT) &&
                                  symbol<void *>(drawStaticLabel, RTLD_NEXT);
    return available;
}

struct FilePaint {
    QPainter *painter;
    QGraphicsWidget *item;
    bool stacked;
    qreal lift = 0.;
    qreal fade = 0.;
};
thread_local FilePaint filePaint{};
bool dolphinPaintBackdrop(QGraphicsWidget *, QPainter *, QWidget *);
thread_local QGraphicsWidget *paintedBackdrop = nullptr;

// Restrict the transform to the delegate paint. The hit rectangle, check
// button, name editor and the position animation remain under KDE's control.
class DolphinCellContent final
{
public:
    explicit DolphinCellContent(QPainter *painter) : painter(painter)
    {
        if (filePaint.lift == 0. && filePaint.fade == 0.)
            return;
        transformed = true;
        painter->save();
        painter->translate(0., -filePaint.lift + 3. * filePaint.fade);
        // Scaling a wide Details row pulls the icon and the rightmost
        // columns horizontally towards its centre while it disappears.
        if (filePaint.fade > 0. && dolphinItemLayout(filePaint.item->parentWidget()) == 0) {
            const auto center = filePaint.item->rect().center();
            const auto scale = 1. - .06 * filePaint.fade;
            painter->translate(center);
            painter->scale(scale, scale);
            painter->translate(-center);
        }
    }

    ~DolphinCellContent()
    {
        if (transformed)
            painter->restore();
    }

private:
    QPainter *const painter;
    bool transformed = false;
};

FilePaint fileLabelPaint(QGraphicsWidget *item, QPainter *painter)
{
    auto *list = item->parentWidget();
    const int mode = layoutEnabled ? dolphinItemLayout(list) : -1;
    const bool stacked = mode == 2 && sizeColumnStacked(list);
    return {mode == 0 || stacked ? painter : nullptr, item, stacked};
}

// Use the theme's link ink, never its selection background. Preserve
// native inverted text on themes with a high-contrast selection.
void accentVariant(QPainter *painter, const QGraphicsWidget *item, const QPointF &at, const QString &tail)
{
    static const auto selected = symbol<bool (*)(const QGraphicsWidget *)>("_ZNK15KItemListWidget10isSelectedEv");
    const auto palette = item->palette();
    if (selected && selected(item) &&
        qAbs(palette.highlightedText().color().lightness() - palette.text().color().lightness()) > 120)
        return;
    const int dot = tail.lastIndexOf(QLatin1Char('.'));
    painter->save();
    painter->setPen(palette.link().color());
    painter->drawText(at, dot > 0 ? tail.left(dot) : tail);
    painter->restore();
}
}

extern "C" __attribute__((visibility("default")))
void dolphin_widget_paint(QGraphicsWidget *, QPainter *, const QStyleOptionGraphicsItem *, QWidget *)
    asm("_ZN23KStandardItemListWidget5paintEP8QPainterPK24QStyleOptionGraphicsItemP7QWidget");
void dolphin_widget_paint(QGraphicsWidget *item, QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    static const auto paint = symbol<decltype(&dolphin_widget_paint)>(widgetPaint, RTLD_NEXT);
    const QScopedValueRollback scope(filePaint, fileLabelPaint(item, painter));
    const QScopedValueRollback background(paintedBackdrop, dolphinPaintBackdrop(item, painter, widget) ? item : nullptr);
    const DolphinCellContent content(painter);
    paint(item, painter, option, widget);
}

extern "C" __attribute__((visibility("default")))
void dolphin_file_paint(QGraphicsItem *, QPainter *, const QStyleOptionGraphicsItem *, QWidget *)
    asm("_ZThn16_N23KStandardItemListWidget5paintEP8QPainterPK24QStyleOptionGraphicsItemP7QWidget");
void dolphin_file_paint(QGraphicsItem *base, QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    static const auto paint = symbol<decltype(&dolphin_file_paint)>(delegatePaint, RTLD_NEXT);
    const QScopedValueRollback scope(filePaint, fileLabelPaint(static_cast<QGraphicsWidget *>(base), painter));
    auto *item = static_cast<QGraphicsWidget *>(base);
    const QScopedValueRollback background(paintedBackdrop, dolphinPaintBackdrop(item, painter, widget) ? item : nullptr);
    const DolphinCellContent content(painter);
    paint(base, painter, option, widget);
}

extern "C" __attribute__((visibility("default")))
void dolphin_paint_label(QPainter *, const QPointF &, const QStaticText &)
    asm("_ZN8QPainter14drawStaticTextERK7QPointFRK11QStaticText");
void dolphin_paint_label(QPainter *painter, const QPointF &position, const QStaticText &text)
{
    static const auto draw = symbol<decltype(&dolphin_paint_label)>(drawStaticLabel, RTLD_NEXT);
    if (painter != filePaint.painter) {
        draw(painter, position, text);
        return;
    }
    filePaint.painter = nullptr;
    auto *item = filePaint.item;
    const auto title = text.text();
    if (filePaint.stacked && !title.isEmpty()) {
        const auto size = item->property(sizeLabelKey).toString();
        const QFontMetrics fm(painter->font());
        auto font = painter->font();
        if (font.pointSizeF() > 0)
            font.setPointSizeF(qMax(8., font.pointSizeF() * .84));
        const QFontMetrics secondary(font);
        const auto top = (item->size().height() - fm.height() - secondary.height() - 1.) / 2;
        if (!size.isEmpty() && top >= 1.) {
            draw(painter, QPointF(position.x(), top), text);
            const int pos = title.indexOf(QStringLiteral("… "));
            if (pos > 0 && !title.isRightToLeft()) {
                const QFontMetricsF metrics(painter->font());
                const auto x = position.x() + metrics.horizontalAdvance(title.left(pos + 2));
                accentVariant(painter, item, QPointF(x, top + metrics.ascent()), title.mid(pos + 2));
            }
            painter->save();
            painter->setFont(font);
            painter->setOpacity(.78 * painter->opacity());
            const int width = qMax(0, int(item->size().width() - position.x()) - 6);
            QStaticText info(secondary.elidedText(size, Qt::ElideRight, width));
            info.setTextFormat(Qt::PlainText);
            draw(painter, QPointF(position.x(), top + fm.height() + 1), info);
            painter->restore();
            return;
        }
    }
    draw(painter, position, text);
    const int split = title.indexOf(QChar::LineSeparator);
    if (filePaint.stacked || split <= 0 || title.at(split - 1) != QChar(0x2026) ||
        item->layoutDirection() != Qt::LeftToRight || title.isRightToLeft())
        return;
    // Both lines were fitted in the cache. Use the existing glyph metrics
    // to accent just the variant, preserving the original extension color.
    const auto tail = title.mid(split + 1).remove(QChar(0x200b));
    const QFontMetricsF fm(painter->font());
    const qreal x = position.x() + (text.textWidth() - fm.horizontalAdvance(tail)) / 2;
    if (x >= position.x() && !tail.isEmpty())
        accentVariant(painter, item, QPointF(x, position.y() + qCeil(fm.height()) + fm.ascent()), tail);
}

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
        line.setAlpha(31);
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
                                       : sorting ? colors.text().color() : colors.placeholderText().color();
        auto headingFont = painter->font();
        headingFont.setWeight(sorting ? QFont::DemiBold : QFont::Medium);
        painter->setFont(headingFont);
        painter->setPen(textColor);
        if (textRect.width() > 0) {
            const auto text = painter->fontMetrics().elidedText(cell->text, Qt::ElideRight, textRect.width());
            const auto alignment = rightAligned ? Qt::AlignTrailing : Qt::AlignLeading;
            painter->drawText(textRect, QStyle::visualAlignment(direction, alignment | Qt::AlignVCenter), text);
        }
        if (sorting) {
            painter->setRenderHint(QPainter::Antialiasing);
            if (!pressed)
                painter->setPen(QPen(colors.link().color(), 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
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

// Dolphin normally treats the entire width of a selected item as a drag
// handle. Leave clicks and native file drags intact, but let the controller
// start its usual rubber band when a plain press lands past the name.
extern "C" __attribute__((visibility("default")))
bool dolphin_row_press(void *, const QPointF &, Qt::KeyboardModifiers, Qt::MouseButtons)
    asm("_ZN19KItemListController7onPressERK7QPointF6QFlagsIN2Qt16KeyboardModifierEES3_INS4_11MouseButtonEE");
bool dolphin_row_press(void *controller, const QPointF &pos, Qt::KeyboardModifiers modifiers, Qt::MouseButtons buttons)
{
    static const auto native = symbol<decltype(&dolphin_row_press)>(
        "_ZN19KItemListController7onPressERK7QPointF6QFlagsIN2Qt16KeyboardModifierEES3_INS4_11MouseButtonEE", RTLD_NEXT);
    static const auto view = symbol<const QGraphicsWidget *(*)(const void *)>("_ZNK19KItemListController4viewEv");
    static const auto selectionMode = symbol<bool (*)(const void *)>("_ZNK19KItemListController13selectionModeEv");
    static const auto selected = symbol<bool (*)(const QGraphicsWidget *)>("_ZNK15KItemListWidget10isSelectedEv");
    static const auto nameRect = symbol<QRectF (*)(const QGraphicsWidget *)>("_ZNK23KStandardItemListWidget8textRectEv");
    if (layoutEnabled && buttons == Qt::LeftButton && !modifiers && view && selectionMode && selected && nameRect
        && !selectionMode(controller)) {
        const auto *list = view(controller);
        if (dolphinItemLayout(list) == 2) {
            for (auto *child : list->childItems()) {
                if (!child->isWidget() || !child->isVisible())
                    continue;
                auto *cell = static_cast<QGraphicsWidget *>(child);
                const auto point = cell->mapFromItem(list, pos);
                if (!cell->rect().contains(point) || !cell->inherits("KFileItemListWidget") || !selected(cell))
                    continue;
                const auto name = nameRect(cell);
                const bool beyond = cell->layoutDirection() == Qt::LeftToRight ? point.x() > name.right() : point.x() < name.left();
                if (!name.isEmpty() && beyond) {
                    native(controller, pos, modifiers, buttons);
                    return false;
                }
                break;
            }
        }
    }
    return native(controller, pos, modifiers, buttons);
}

// Even without a visible arrow, expandable folders have a toggle in
// the Details gutter. Remove its pointer target, leaving the indentation,
// keyboard tree navigation and the separate Places panel unchanged.
extern "C" __attribute__((visibility("default")))
QRectF dolphin_row_expander(const QGraphicsWidget *)
    asm("_ZNK23KStandardItemListWidget19expansionToggleRectEv");
QRectF dolphin_row_expander(const QGraphicsWidget *item)
{
    static const auto native = symbol<decltype(&dolphin_row_expander)>(
        "_ZNK23KStandardItemListWidget19expansionToggleRectEv", RTLD_NEXT);
    if (layoutEnabled && item->inherits("KFileItemListWidget") && dolphinItemLayout(item->parentWidget()) == 2)
        return {};
    return native ? native(item) : QRectF{};
}

// The gutter is background on press. Once a rubber band is active, it
// intersects the entire row even if it never reaches the first icon.
extern "C" __attribute__((visibility("default")))
QRectF dolphin_row_selection(const QGraphicsWidget *)
    asm("_ZNK23KStandardItemListWidget17selectionRectFullEv");
QRectF dolphin_row_selection(const QGraphicsWidget *item)
{
    static const auto native = [] {
        using Rect = decltype(&dolphin_row_selection);
        const auto full = symbol<Rect>("_ZNK23KStandardItemListWidget17selectionRectFullEv", RTLD_NEXT);
        return full ? full : symbol<Rect>("_ZNK23KStandardItemListWidget13selectionRectEv", RTLD_NEXT);
    }();
    static const auto band = symbol<const void *(*)(const void *)>("_ZNK13KItemListView10rubberBandEv");
    static const auto active = symbol<bool (*)(const void *)>("_ZNK19KItemListRubberBand8isActiveEv");
    if (layoutEnabled && band && active && item->inherits("KFileItemListWidget")) {
        const auto *list = item->parentWidget();
        if (dolphinItemLayout(list) == 2) {
            if (const auto *selection = band(list); selection && active(selection))
                return item->rect();
            // The visual highlight also includes padding before the icon.
            // Keep that narrow strip draggable as background on selected rows.
            if (const auto *style = dolphinLabelStyle(item); native && style) {
                const auto rect = native(item);
                return item->layoutDirection() == Qt::RightToLeft
                    ? rect.adjusted(0, 0, -style->padding, 0)
                    : rect.adjusted(style->padding, 0, 0, 0);
            }
        }
    }
    return native ? native(item) : item->rect();
}

// Before the full/core split Dolphin used a single selection rectangle.
extern "C" __attribute__((visibility("default")))
QRectF dolphin_row_selection_legacy(const QGraphicsWidget *)
    asm("_ZNK23KStandardItemListWidget13selectionRectEv");
QRectF dolphin_row_selection_legacy(const QGraphicsWidget *item)
{
    return dolphin_row_selection(item);
}

// Some distribution builds bind internal calls locally. Seeing the symbol
// in the library alone does not mean that our item rendering is active.
static bool dolphinItemStyleObserved = false;

extern "C" __attribute__((visibility("default")))
void dolphin_grid_spacing(QGraphicsWidget *, const KItemListStyleOption &)
    asm("_ZN13KItemListView14setStyleOptionERK20KItemListStyleOption");
void dolphin_grid_spacing(QGraphicsWidget *list, const KItemListStyleOption &option)
{
    static const auto set = symbol<decltype(&dolphin_grid_spacing)>(
        "_ZN13KItemListView14setStyleOptionERK20KItemListStyleOption", RTLD_NEXT);
    if (!set)
        return;
    const int mode = layoutEnabled ? dolphinItemLayout(list) : -1;
    if (mode >= 0)
        dolphinItemStyleObserved = true;
    if (mode == 0) {
        auto adjusted = option;
        // Keep the text area independent of the icon. At large font sizes
        // borrow space from the gap so that two columns still fit at 580 px.
        if (option.iconSize == 48 && designGridPixels()!=48)
            adjusted.iconSize = gridIconPixels;
        if (option.fontMetrics.height() >= 22)
            adjusted.horizontalMargin = qMin(8, option.horizontalMargin);
        adjusted.verticalMargin = qMin(12, option.verticalMargin);
        set(list, adjusted);
        return;
    }
    if (mode == 2 && option.iconSize == 32) {
        // More breathing room around the filename, with a 38 px row.
        // The compact density and manually enlarged icons keep KDE sizing.
        auto adjusted = option;
        adjusted.iconSize = comfortableIconPixels;
        adjusted.padding = comfortablePadding;
        if (sizeColumnStacked(list)) {
            // A full-size icon keeps the horizontal gap to the stacked
            // title small. Dolphin also uses this padding to place icons.
            adjusted.iconSize = option.iconSize;
            adjusted.padding = qMax(comfortablePadding, option.fontMetrics.height() + 4 - adjusted.iconSize / 2);
        }
        set(list, adjusted);
        return;
    }
    if (mode == 2 && sizeColumnStacked(list)) {
        auto adjusted = option;
        adjusted.padding = qMax(option.padding, option.fontMetrics.height() + 5 - qMax(option.iconSize, option.fontMetrics.height()) / 2);
        set(list, adjusted);
        return;
    }
    set(list, option);
}

extern "C" __attribute__((visibility("default")))
void dolphin_grid_cell(QGraphicsWidget *, const QSizeF &)
    asm("_ZN13KItemListView11setItemSizeERK6QSizeF");
void dolphin_grid_cell(QGraphicsWidget *list, const QSizeF &requested)
{
    static const auto setSize = symbol<decltype(&dolphin_grid_cell)>("_ZN13KItemListView11setItemSizeERK6QSizeF", RTLD_NEXT);
    static const auto style = symbol<const KItemListStyleOption &(*)(const QGraphicsWidget *)>("_ZNK13KItemListView11styleOptionEv");
    auto adjusted = requested;
    const int mode = layoutEnabled && style ? dolphinItemLayout(list) : -1;
    if (requested.width() > 0 && mode == 0) {
        // Allow one more character at large font sizes before wrapping.
        // Preserve intentionally small cells and all other zoom levels.
        const auto &opt = style(list);
        const auto &fm = opt.fontMetrics;
        const int target = 6 * fm.height() + 2 * opt.padding;
        if (requested.width() < target && target - requested.width() <= 2 * fm.averageCharWidth())
            adjusted.setWidth(target);
        if (opt.iconSize == gridIconPixels) {
            adjusted.setWidth(qMax(adjusted.width(), qreal(opt.iconSize + 2 * opt.padding)));
            adjusted.setHeight(opt.iconSize + 3 * opt.padding + fm.lineSpacing());
        }
    } else if (mode == 2 && requested.height() > 0) {
        const auto &opt = style(list);
        if ((opt.iconSize == comfortableIconPixels && opt.padding == comfortablePadding) || sizeColumnStacked(list))
            adjusted.setHeight(2 * opt.padding + qMax(opt.iconSize, opt.fontMetrics.lineSpacing()));
    }
    if (setSize)
        setSize(list, adjusted);
}

extern "C" __attribute__((visibility("default")))
void dolphin_grid_label_cache(QGraphicsWidget *)
    asm("_ZN23KStandardItemListWidget26updateIconsLayoutTextCacheEv");
void dolphin_grid_label_cache(QGraphicsWidget *item)
{
    static const auto update = symbol<decltype(&dolphin_grid_label_cache)>(
        "_ZN23KStandardItemListWidget26updateIconsLayoutTextCacheEv", RTLD_NEXT);
    const QScopedValueRollback scope(gridLabelItem, layoutEnabled ? static_cast<const QGraphicsWidget *>(item) : nullptr);
    if (update)
        update(item);
}

extern "C" __attribute__((visibility("default")))
QString dolphin_grid_label(const QGraphicsWidget *, const QString &)
    asm("_ZNK23KStandardItemListWidget12escapeStringERK7QString");
QString dolphin_grid_label(const QGraphicsWidget *item, const QString &text)
{
    static const auto escape = symbol<decltype(&dolphin_grid_label)>(
        "_ZNK23KStandardItemListWidget12escapeStringERK7QString", RTLD_NEXT);
    auto label = escape ? escape(item, text) : text;
    const auto *style = item == gridLabelItem ? dolphinLabelStyle(item) : nullptr;
    if (!style || style->maxTextLines == 1)
        return label;
    const auto font = dolphinLabelFont(item, *style);
    const int width = static_cast<int>(item->size().width()) - 2 * style->padding;
    const QFontMetrics fm(font);
    if (style->maxTextLines >= 2 && width > 0 && fm.horizontalAdvance(label) > width * 2) {
        // Put the shared beginning on line one and the differing word(s)
        // next to the real extension on line two. No changes to the model.
        const auto suffix = distinctFileLabel(item, label, fm, width + fm.horizontalAdvance(QChar(0x2026)) - 2,
                                               fm.elidedText(label, Qt::ElideMiddle, width));
        if (suffix.startsWith(QChar(0x2026)) && fm.horizontalAdvance(suffix.mid(1)) <= width) {
            const auto first = fm.elidedText(label, Qt::ElideRight, width - 2);
            return first + QChar(QChar::LineSeparator) + suffix.mid(1);
        }
    }
    return balancedGridLabel(std::move(label), font, width, style->maxTextLines);
}

extern "C" __attribute__((visibility("default")))
QString dolphin_elided_label(const QGraphicsWidget *, QString, qreal)
    asm("_ZNK23KStandardItemListWidget9elideTextE7QStringd");
QString dolphin_elided_label(const QGraphicsWidget *item, QString text, qreal width)
{
    static const auto elide = symbol<decltype(&dolphin_elided_label)>(
        "_ZNK23KStandardItemListWidget9elideTextE7QStringd", RTLD_NEXT);
    const auto native = elide ? elide(item, text, width) : text;
    const auto *style = layoutEnabled && native != text ? dolphinLabelStyle(item) : nullptr;
    if (!style)
        return native;
    const QFontMetrics fm(dolphinLabelFont(item, *style));
    const int available = static_cast<int>(width);
    const auto title = distinctFileLabel(item, std::move(text), fm, available, native);
    return fm.horizontalAdvance(title) <= available ? title : native;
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
    // The wider vertical padding of comfortable rows must not consume
    // space reserved for dates and sizes in a narrow pane.
    if (layoutEnabled && option.padding >= comfortablePadding)
        return 2. * comfortablePadding;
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
