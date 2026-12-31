// Exercise the same state class as the Dolphin overlay with ordinary Qt pages.
// No Dolphin process, live KDE configuration or installed module is required.
#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QLockFile>
#include <QSettings>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QUrl>
#include <algorithm>
#include <memory>
#include <utility>

static bool designFlag(const char *) { return true; }
static QUrl dolphinComputerUrl() { return QUrl::fromLocalFile(QStringLiteral("/locations/Ce PC")); }
#include "../src/dolphin-tab-tools.h"
#include "../src/dolphin-tab-workspaces.h"

static void check(bool result, const char *description)
{
    if (!result)
        qFatal("Tab persistence: %s", description);
}

struct Window {
    QTabWidget pages;
    DolphinTabState state;
    QList<QUrl> folders;

    explicit Window(QList<QUrl> urls) : folders(std::move(urls))
    {
        for (const auto &url : std::as_const(folders))
            pages.addTab(new QWidget, url.fileName());
        sync(); // initial pass before the native window is shown
        pages.show();
        sync();
    }
    void sync() { state.sync(&pages, folders); }
    void mark(int index, bool pin, const QString &name)
    {
        pages.widget(index)->setProperty("designTabPinned", pin);
        pages.widget(index)->setProperty("designTabGroup", name);
        sync();
    }
    bool pinned(int i) const { return DolphinTabState::pinned(pages.widget(i)); }
    QString group(int i) const { return DolphinTabState::group(pages.widget(i)); }
};

int main(int argc, char **argv)
{
    QTemporaryDir tmp;
    check(tmp.isValid(), "temporary profile");
    const auto root = tmp.path().toUtf8();
    for (const auto *key : {"HOME", "XDG_STATE_HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME",
                            "XDG_CACHE_HOME", "XDG_RUNTIME_DIR"})
        qputenv(key, root);
    qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=" + root + "/absent");
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qunsetenv("DOLPHIN_DESIGN_PROBE");
    QApplication app(argc, argv);
    const auto a = QUrl::fromLocalFile(QStringLiteral("/demo/été"));
    const auto b = QUrl::fromLocalFile(QStringLiteral("/demo/notes"));
    const auto c = QUrl::fromLocalFile(QStringLiteral("/demo/music"));
    {
        Window second({a, c});
        {
            Window first({a, a, b});
            first.mark(0, true, "Work");
            first.mark(1, false, "Later");
            second.mark(0, false, "Review");
            first.pages.tabBar()->moveTab(1, 0);
            first.sync();
            check(!first.pinned(0) && first.pinned(1), "move duplicate pages");
            first.pages.hide();
            first.pages.widget(1)->setProperty("designTabPinned", false);
            first.sync(); // teardown must not rewrite persisted marks
        }
        second.mark(1, true, "Audio");
    }
    {
        Window first({a, a, b});
        Window second({a, c});
        check(first.group(0) == "Later" && !first.pinned(0), "first occurrence");
        check(first.group(1) == "Work" && first.pinned(1), "second occurrence");
        check(second.group(0) == "Review" && !second.pinned(0), "separate overlapping windows");
        check(second.group(1) == "Audio" && second.pinned(1), "last window saved");
        first.mark(1, false, QString());
        first.mark(0, false, QString());
    }
    {
        Window first({a, a, b});
        Window second({a, c});
        check(!first.pinned(1) && first.group(0).isEmpty(), "unpin and ungroup persist");
        check(second.group(0) == "Review", "clearing one window preserves the other");
    }
    {
        Window one({b});
        one.mark(0, true, "One");
        Window two({b});
        check(!two.pinned(0), "live window cannot be claimed twice");
        two.mark(0, false, "Two");
    }
    {
        Window one({b});
        Window two({b});
        check(one.group(0) == "One" && two.group(0) == "Two", "identical windows in opening order");
        one.state.visit(a);
        one.state.visit(b);
        one.state.visit(a);
        one.state.visit(QUrl("smb://user:password@example.invalid/share"));
        one.state.visit(dolphinComputerUrl());
        check(one.state.recentFolders() == QStringList{a.toLocalFile(), b.toLocalFile()}, "recent local folders");
        two.state.clearHistory();
        check(one.state.recentFolders().isEmpty(), "clear shared history");
    }
    {
        Window colored({c, b, a});
        auto *page = colored.pages.widget(1);
        page->setProperty("designTabColor", 2);
        page->setProperty("designTabFolded", true);
        colored.mark(1, false, "Studio");
    }
    {
        Window restored({c, b, a});
        const auto *page = restored.pages.widget(1);
        check(DolphinTabState::color(page) == 2 && DolphinTabState::folded(page), "group color and fold restored");
    }
    {
        using Spaces = DolphinTabWorkspaces;
        Window original({a, QUrl("smb://user:secret@example.invalid/photos"),
                         QUrl("file:///private?query=secret"), dolphinComputerUrl(), a});
        original.pages.setCurrentIndex(3);
        original.pages.widget(0)->setProperty("designTabColor", 3);
        original.pages.widget(0)->setProperty("designTabFolded", true);
        original.mark(0, true, "Studio");
        const auto workspace = Spaces::capture(&original.pages, original.folders);
        check(Spaces::valid(workspace), "valid named local workspace");
        const auto tabs = workspace.value("tabs").toArray();
        check(tabs.size() == 3 && workspace.value("current").toInt() == 1, "unsupported URLs skipped");
        check(Spaces::location(tabs.at(1).toObject()) == dolphinComputerUrl(), "This PC restored");
        check(Spaces::location(tabs.at(2).toObject()) == a, "duplicate locations preserved");
        const auto mark = tabs.at(0).toObject();
        check(mark.value("group") == QStringLiteral("Studio") && mark.value("pin").toBool() &&
              mark.value("fold").toBool() && mark.value("color").toInt() == 3, "saved tab attributes");
        check(Spaces::store(QStringLiteral("Été"), workspace, QJsonValue::Undefined), "atomic save");
        check(!Spaces::store(QStringLiteral("Été"), workspace, QJsonValue::Undefined), "stale overwrite refused");
        check(Spaces::read().value("Été").toObject() == workspace, "UTF-8 round trip");
        QFile catalog(tmp.filePath(QStringLiteral("dolphin-design/workspaces.json")));
        check(catalog.open(QIODevice::ReadOnly), "workspace file available");
        const auto data = catalog.readAll();
        check(!data.contains("secret") && !data.contains("example.invalid"), "no credentials in workspaces");
        check(!(catalog.permissions() & (QFile::ReadGroup | QFile::ReadOther | QFile::WriteGroup | QFile::WriteOther)),
              "workspace file private");
        catalog.close();
        check(Spaces::store(QStringLiteral("Été"), {}, workspace) && Spaces::read().isEmpty(), "remove workspace");
        check(!Spaces::location(QJsonObject{{"path", "smb://example.invalid"}}).isValid(), "remote catalogue path rejected");
        check(!Spaces::location(QJsonObject{{"path", "../relative"}}).isValid(), "relative catalogue path rejected");
        check(catalog.open(QIODevice::WriteOnly | QIODevice::Truncate), "create broken catalogue");
        catalog.write("{");
        catalog.close();
        check(!Spaces::store(QStringLiteral("Broken"), workspace, QJsonValue::Undefined), "never overwrite a damaged catalogue");
        check(catalog.open(QIODevice::WriteOnly | QIODevice::Truncate), "create damaged entry");
        catalog.write(R"({"Broken":null})");
        catalog.close();
        check(!Spaces::store(QStringLiteral("Broken"), workspace, QJsonValue::Undefined), "no silent replace of damaged entry");
        check(Spaces::store(QStringLiteral("Broken"), {}, QJsonValue::Null), "explicit removal of damaged entry");
    }
    return 0;
}
