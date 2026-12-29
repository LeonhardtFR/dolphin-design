// Called while the real file-item popup is running its nested event loop.
// The fixture is a writable local file with an empty clipboard.
void menuKeys(QMenu *popup)
{
    auto *cut = part<QToolButton>(popup, "DolphinContextCut");
    auto *copy = part<QToolButton>(popup, "DolphinContextCopy");
    auto *paste = part<QToolButton>(popup, "DolphinContextPaste");
    auto *rename = part<QToolButton>(popup, "DolphinContextRename");
    auto *full = part<QMenu>(popup, "DolphinContextMore");
    for (const char *id : {"edit_cut", "edit_copy", "renamefile", "properties"}) {
        bool present = false;
        for (auto *action : full->actions())
            present |= action->objectName() == QLatin1String(id);
        require(present, id);
    }

    popup->setActiveAction(nullptr);
    popup->setFocus(Qt::TabFocusReason);
    key(popup, Qt::Key_Down);
    auto *row = popup->activeAction();
    require(row && popup->focusWidget() == cut, "first Down focuses Cut");
    key(cut, Qt::Key_Right);
    require(popup->focusWidget() == copy, "first Right advances to Copy");
    require(!paste->isEnabled(), "empty clipboard disables Paste");
    key(copy, Qt::Key_Right, Qt::KeypadModifier);
    require(popup->focusWidget() == rename, "keypad Right skips disabled Paste");
    key(rename, Qt::Key_Left);
    require(popup->focusWidget() == copy, "Left skips disabled Paste");
    key(copy, Qt::Key_Down);
    require(popup->activeAction() && popup->activeAction() != row, "Down leaves the quick actions");
    key(popup, Qt::Key_Up);
    require(popup->activeAction() == row && popup->focusWidget() == cut, "Up re-enters the quick actions");
}
