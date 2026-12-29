// Presentation only. Never replace KIO's operation chooser or its checks.
struct DolphinDropAction {
    QString message;
    bool copy;
    bool blocked;
};

static DolphinDropAction dolphinDropAction(const QList<QUrl> &urls, const QUrl &destination,
                                           Qt::KeyboardModifiers mods, Qt::DropActions actions,
                                           bool allowed, bool handler)
{
    mods &= Qt::ControlModifier | Qt::ShiftModifier;
    const bool copy = !handler && mods == Qt::ControlModifier;
    const bool move = !handler && mods == Qt::ShiftModifier;
    const bool link = !handler && mods == (Qt::ControlModifier | Qt::ShiftModifier);
    const auto invalid = [] { return DolphinDropAction{label("Cannot drop here"), false, true}; };
    if (!allowed || urls.isEmpty() || !destination.isValid() || !actions ||
        (move && !actions.testFlag(Qt::MoveAction)) || (copy && !actions.testFlag(Qt::CopyAction)) ||
        (link && !actions.testFlag(Qt::LinkAction)))
        return invalid();
    for (const auto &url : urls) {
        if (!url.isValid() || url.matches(destination, QUrl::StripTrailingSlash) ||
            (!link && url.isParentOf(destination)) ||
            (move && url.adjusted(QUrl::StripTrailingSlash).adjusted(QUrl::RemoveFilename)
                            .matches(destination, QUrl::StripTrailingSlash)))
            return invalid();
    }

    // Display the last path component only, never URL credentials or queries.
    auto title = destination.adjusted(QUrl::StripTrailingSlash).fileName();
    if (title.isEmpty())
        title = QStringLiteral("/");
    const auto action = copy ? label("Copy to %1") : move ? label("Move to %1")
                       : link ? label("Link to %1") : label("Drop in %1");
    return {action.arg(title), copy, false};
}
