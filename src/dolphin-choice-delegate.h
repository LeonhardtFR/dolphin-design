// SPDX-License-Identifier: GPL-2.0-or-later
// Keep Qt's item hit-testing, keyboard handling and accessible check state.
// Some styles omit the tick when the view has a stylesheet.
class DolphinChoiceDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override
    {
        QStyledItemDelegate::paint(p, opt, index);
        if (!index.data(Qt::CheckStateRole).isValid()) return;
        auto item = opt;
        initStyleOption(&item, index);
        const auto *widget = item.widget;
        const auto *style = widget ? widget->style() : QApplication::style();
        const auto box = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &item, widget);
        if (box.isEmpty()) return;
        const auto ink = opt.palette.text().color(), base = opt.palette.base().color();
        const auto accent = designReadableAccent(opt.palette.link().color(), base, ink);
        const bool on = item.checkState == Qt::Checked;
        const qreal size = qMin(box.width(), box.height());
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->translate(QRectF(box).center());
        p->scale(size / 16., size / 16.);
        p->setPen(QPen(on ? accent : dolphinMixColor(base, ink, .6), 1.4));
        p->setBrush(on ? accent : base);
        p->drawRoundedRect(QRectF(-7.3, -7.3, 14.6, 14.6), 3, 3);
        if (on) {
            p->setPen(QPen(accent.lightnessF() < .5 ? Qt::white : Qt::black,
                           2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p->drawPolyline(QPolygonF{{-4,0},{-1,3},{4,-3}});
        }
        p->restore();
    }
};
