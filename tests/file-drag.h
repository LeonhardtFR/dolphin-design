// No data is transferred. Use the same drag lifecycle and Details rows as
// Dolphin, while keeping the drag inside this test's disposable view.
static void testFileDrag(QMainWindow *window, QWidget *folder, QWidget *surface, QPoint source,
                         QPoint destination, QGraphicsWidget *cell)
{
    const auto selected = reinterpret_cast<QList<QUrl> (*)(const void *)>(
        dlsym(RTLD_DEFAULT, "_ZNK11DolphinView22simplifiedSelectedUrlsEv"));
    const auto controllerFor = reinterpret_cast<QObject *(*)(const void *)>(
        dlsym(RTLD_DEFAULT, "_ZNK18KItemListContainer10controllerEv"));
    QObject *controller = nullptr;
    if (controllerFor)
        for (auto *w : folder->findChildren<QWidget *>())
            if (w->inherits("KItemListContainer") && w->isVisible()) controller = controllerFor(w);
    auto *hint = part<QWidget>(surface, "DolphinFileDropHint");
    require(selected && controller, "drag controller in folder");
    window->activateWindow();
    until([&] { return window->isActiveWindow(); }, "drag source active");
    const auto paths = selected(folder);
    require(paths.size() == 1, "one source folder");
    QDrag drag(window);
    auto *mime = new QMimeData;
    mime->setUrls(paths);
    drag.setMimeData(mime);
    if (controller->metaObject()->indexOfSignal("draggingStarted()") >= 0) {
        QMetaObject::invokeMethod(controller, "draggingStarted", Qt::DirectConnection);
        const auto size = drag.pixmap().deviceIndependentSize();
        require(!size.isEmpty() && size.width() <= 255 && drag.hotSpot().x() < 0 &&
                drag.hotSpot().y() < 0 && mime->urls() == paths, "offset drag card leaves the pointer clear");
        QMetaObject::invokeMethod(controller, "draggingFinished", Qt::DirectConnection);
    }
    const auto actions = Qt::CopyAction | Qt::MoveAction | Qt::LinkAction;
    using Position = std::conditional_t<std::is_constructible_v<QDragEnterEvent, QPointF, Qt::DropActions,
        const QMimeData *, Qt::MouseButtons, Qt::KeyboardModifiers>, QPointF, QPoint>;
    QDragEnterEvent enter(Position(source), actions, mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(surface, &enter);
    require(!hint->isVisible(), "no error on the source row");
    for (auto modifier : {Qt::NoModifier, Qt::ControlModifier, Qt::ShiftModifier}) {
        QDragMoveEvent move(Position(destination), actions, mime, Qt::LeftButton, modifier);
        QApplication::sendEvent(surface, &move);
        const auto prefix = modifier == Qt::ControlModifier ? "Copy to " : modifier == Qt::ShiftModifier ? "Move to " : "Drop in ";
        require(hint->isVisible() && hint->accessibleName().startsWith(prefix) &&
                cell->property("dolphinFileDropState").toInt() == 1, "action follows target and modifiers");
        require(surface->rect().contains(hint->geometry()) && !hint->geometry().contains(destination),
                "drop hint stays in the viewport and clears the pointer");
        if (!drag.pixmap().isNull()) {
            const QRect card(destination - drag.hotSpot(), drag.pixmap().deviceIndependentSize().toSize());
            require(!card.intersects(hint->geometry()), "source and destination never overlap");
            if (surface->width() > card.right() + hint->width() + 12)
                require(hint->y() == card.y(), "aligned drag indicators");
        }
    }
    QDragMoveEvent back(Position(source), actions, mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(surface, &back);
    require(!hint->isVisible() && !cell->property("dolphinFileDropState").isValid(), "return to source clears the target");
    QDragLeaveEvent leave;
    QApplication::sendEvent(surface, &leave);
    require(!hint->isVisible() && mime->urls() == paths, "drag cancelled without changing the source");
}
