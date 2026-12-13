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
    DolphinResizeEdge(QMainWindow *owner, Qt::Edges sides, Qt::CursorShape cursor)
        : QWidget(owner), window(owner), edges(sides)
    {
        setObjectName(QStringLiteral("DolphinResizeEdge"));
        setCursor(cursor);
        setFocusPolicy(Qt::NoFocus);
        hide();
    }

protected:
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
