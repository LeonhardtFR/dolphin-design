class DolphinElidedLabel final : public QLabel
{
public:
    DolphinElidedLabel(Qt::TextElideMode mode, QWidget *parent) : QLabel(parent), elideMode(mode)
    {
        setTextFormat(Qt::PlainText);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        // Allow descriptions to wrap, while keeping filesystem paths on one line.
        if (wordWrap())
            return QLabel::paintEvent(event);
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

// Keep the full name independent of the asynchronously decoded dimensions.
// Only the stem may lose characters when the inspector becomes narrower.
class DolphinImageCaption final : public QLabel
{
public:
    explicit DolphinImageCaption(QWidget *parent) : QLabel(parent)
    {
        setObjectName(QStringLiteral("DolphinImageCaption"));
        setTextFormat(Qt::PlainText);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }

    void setFile(const QFileInfo &file)
    {
        setAccessibleName(file.fileName());
        setToolTip(file.filePath());
        bytes = QLocale().formattedDataSize(file.size(), 2, QLocale::DataSizeSIFormat);
        dimensions.clear();
        updateText();
    }

    void setDimensions(const QSize &original)
    {
        dimensions = label("%1 × %2 px").arg(original.width()).arg(original.height());
        updateText();
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        updateText();
    }

    void changeEvent(QEvent *event) override
    {
        QLabel::changeEvent(event);
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
            updateText();
    }

private:
    QString bytes, dimensions;

    void updateText()
    {
        if (bytes.isEmpty())
            return;
        const auto fm = fontMetrics();
        const auto name = accessibleName().replace(QLatin1Char('\n'), QLatin1Char(' '));
        const int dot = name.lastIndexOf(QLatin1Char('.'));
        const auto suffix = dot > 0 ? name.mid(dot) : QString();
        const auto tail = label("%1 · %2").arg(suffix, bytes);
        const int room = qMax(0, contentsRect().width() - fm.horizontalAdvance(tail) - 2);
        auto caption = fm.elidedText(name.left(name.size() - suffix.size()), Qt::ElideMiddle, room) + tail;
        if (!dimensions.isEmpty())
            caption += QLatin1Char('\n') + dimensions;
        if (caption != text())
            setText(caption);
    }
};
