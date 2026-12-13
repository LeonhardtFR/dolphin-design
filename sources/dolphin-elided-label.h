class DolphinElidedLabel final : public QLabel
{
public:
    DolphinElidedLabel(Qt::TextElideMode mode, QWidget *parent) : QLabel(parent), elideMode(mode)
    {
        setTextFormat(Qt::PlainText);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        const auto bounds = contentsRect();
        const auto elided = fontMetrics().elidedText(text(), elideMode, bounds.width());
        const auto flags = QStyle::visualAlignment(layoutDirection(), Qt::AlignLeading | Qt::AlignVCenter);
        style()->drawItemText(&painter, bounds, flags | Qt::TextSingleLine, palette(), isEnabled(), elided,
                              QPalette::WindowText);
    }

private:
    const Qt::TextElideMode elideMode;
};
