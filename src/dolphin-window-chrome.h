class DolphinTitleDragArea : public QWidget
{
public:
    DolphinTitleDragArea(QWidget *parent, QMainWindow *owner, std::function<void()> maximize)
        : QWidget(parent), window(owner), toggleMaximize(std::move(maximize))
    {
        setObjectName(QStringLiteral("DolphinTitleDragArea"));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        setMinimumWidth(26);
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton)
            return QWidget::mousePressEvent(event);
        start = event->globalPosition().toPoint();
        armed = true;
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!armed || !event->buttons().testFlag(Qt::LeftButton) || !window->windowHandle())
            return QWidget::mouseMoveEvent(event);
        if ((event->globalPosition().toPoint() - start).manhattanLength() >= QApplication::startDragDistance()) {
            armed = false;
            window->windowHandle()->startSystemMove();
        }
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        armed = false;
        QWidget::mouseReleaseEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton)
            return QWidget::mouseDoubleClickEvent(event);
        armed = false;
        toggleMaximize();
        event->accept();
    }

private:
    QMainWindow *window;
    std::function<void()> toggleMaximize;
    QPoint start;
    bool armed = false;
};

class DolphinResizeEdge : public QWidget
{
public:
    static constexpr int Radius = 10;

    DolphinResizeEdge(QMainWindow *owner, Qt::Edges sides, Qt::CursorShape cursor)
        : QWidget(owner), window(owner), edges(sides)
    {
        setObjectName(QStringLiteral("DolphinResizeEdge"));
        setCursor(cursor);
        setFocusPolicy(Qt::NoFocus);
        hide();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (!edges.testAnyFlags(Qt::TopEdge | Qt::BottomEdge) ||
            !edges.testAnyFlags(Qt::LeftEdge | Qt::RightEdge) ||
            window->isMaximized() || window->isFullScreen() || !window->windowHandle() ||
            !window->windowHandle()->format().hasAlpha())
            return;

        // These four tiny resize handles already sit above the chrome. Only
        // erase the outside quadrant, leaving the full resize target intact.
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (edges.testFlag(Qt::RightEdge)) {
            p.translate(width(), 0);
            p.scale(-1, 1);
        }
        if (edges.testFlag(Qt::BottomEdge)) {
            p.translate(0, height());
            p.scale(1, -1);
        }
        // At fractional scale the right and bottom edges can land in the
        // middle of a device pixel. Extend the straight edges past the clip
        // so only the curve is antialiased, without a residual square rim.
        QPainterPath cut;
        cut.moveTo(-1, -1);
        cut.lineTo(Radius, -1);
        cut.arcTo(QRectF(0, 0, Radius * 2, Radius * 2), 90, 90);
        cut.lineTo(-1, Radius);
        cut.closeSubpath();
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        p.fillPath(cut, Qt::black);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && window->windowHandle() &&
            window->windowHandle()->startSystemResize(edges)) {
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

private:
    QMainWindow *window;
    Qt::Edges edges;
};
