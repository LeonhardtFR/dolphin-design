// Pure Qt Core. Synthetic URLs only, no file operations or display required.
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace {
QJsonObject catalog;
bool french = false;
QString label(const char *text)
{
    return french ? catalog.value(text).toString() : QString::fromUtf8(text);
}
#include "../src/dolphin-drop-action.h"
}

#define CHECK(condition) do { if (!(condition)) { qCritical() << "line" << __LINE__ << #condition; return 1; } } while (false)

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QFile file(QStringLiteral("resources/i18n/fr.json"));
    CHECK(file.open(QIODevice::ReadOnly));
    catalog = QJsonDocument::fromJson(file.readAll()).object();
    CHECK(!catalog.isEmpty());

    const QUrl folder("file:///files/folder");
    const QUrl destination("file:///export/library");
    QList<QUrl> urls{folder};
    Qt::DropActions actions = Qt::CopyAction | Qt::MoveAction | Qt::LinkAction;
    const auto hint = [&](Qt::KeyboardModifiers mods, const QUrl &to, bool allowed = true, bool handler = false) {
        return dolphinDropAction(urls, to, mods, actions, allowed, handler);
    };
    const auto ctrl = Qt::ControlModifier;
    const auto shift = Qt::ShiftModifier;
    CHECK(hint({}, destination).message == "Drop in library");
    CHECK(hint(ctrl, destination).copy && hint(ctrl, destination).message == "Copy to library");
    CHECK(!hint(shift, destination).copy && hint(shift, destination).message == "Move to library");
    CHECK(hint(ctrl | shift, destination).message == "Link to library");
    CHECK(hint({}, QUrl("file:///files/folder/")).blocked);
    CHECK(hint(ctrl, QUrl("file:///files/folder/sub")).blocked);
    CHECK(hint(shift, QUrl("file:///files")).blocked);
    CHECK(hint(shift, QUrl("file:///files/")).blocked);
    CHECK(hint(ctrl, QUrl("file:///files")).message == "Copy to files");
    CHECK(hint(ctrl, QUrl("file:///files/folder-sibling")).message == "Copy to folder-sibling");
    CHECK(hint(ctrl, QUrl("smb://guest@server.invalid/share/?id=42")).message == "Copy to share");
    CHECK(hint(ctrl, QUrl("file:///")).message == "Copy to /");
    CHECK(hint(ctrl, destination, false).message == "Cannot drop here");
    CHECK(hint(ctrl, destination, true, true).message == "Drop in library");
    CHECK(hint({}, QUrl()).blocked);
    urls = {QUrl("file:///files/folder/")};
    CHECK(hint(shift, QUrl("file:///files")).blocked);
    urls.clear();
    CHECK(hint({}, destination).blocked);

    // Check the entire selection, even if a later entry is the invalid one.
    urls.append(folder);
    for (int i = 1; i <= 1024; ++i)
        urls.append(QUrl(QStringLiteral("file:///files/folder%1").arg(i)));
    CHECK(hint(ctrl, QUrl("file:///files/folder1024/sub")).blocked);
    actions = Qt::CopyAction;
    CHECK(hint(shift, destination).blocked);
    CHECK(hint(ctrl | shift, destination).blocked);
    actions = Qt::MoveAction;
    CHECK(hint(ctrl, destination).blocked);
    actions = Qt::IgnoreAction;
    CHECK(hint({}, destination).blocked);

    actions = Qt::CopyAction | Qt::MoveAction | Qt::LinkAction;
    french = true;
    CHECK(hint(ctrl, destination).message == QStringLiteral("Copier vers library"));
    CHECK(hint(shift, destination).message == QStringLiteral("Déplacer vers library"));
    CHECK(hint(ctrl | shift, destination).message == QStringLiteral("Créer un lien vers library"));
    CHECK(hint({}, destination).message == QStringLiteral("Déposer dans library"));
    CHECK(hint({}, folder).message == QStringLiteral("Dépôt impossible ici"));
    return 0;
}
