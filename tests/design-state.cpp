// This suite uses only a temporary directory and synthetic update results.
#include <QtCore/QtCore>
#include <optional>

namespace {
#include "../src/dolphin-design-state.h"
}

#define CHECK(expr) do { if (!(expr)) { qCritical() << __LINE__ << #expr; return 1; } } while (false)

int main()
{
    const QString installed="2.10.1";
    QJsonObject settings{{"updates","auto"},{"frequency","daily"},{"channel","stable"}};
    QJsonObject current{{"installed",installed},{"policy",QJsonArray{"auto","daily","stable"}},
                        {"checked",10},{"waiting",true},{"latest","2.11.0"}};
    const auto available=[&] { return designUpdateAvailable(settings,current,installed,20); };
    CHECK(available());
    current["notice"]="wait-2.11.0";
    CHECK(available());
    current["notice"]="available-9.9.9";
    for (auto v:{"2.10.1","2.10.0","2.9.10","2.11.0-beta.3","v2.11.0-alpha1","3.0","3.0.0.broken",""})
    {
        current["latest"]=v;
        CHECK(!available());
    }
    current["latest"]="v2.11.0";
    for (auto key:{"checked","installed","latest","policy"}) {
        auto value=current.take(key);
        CHECK(!available());
        current[key]=value;
    }
    current["checked"]=21;
    CHECK(!available());
    current["checked"]=10;
    current["unreachable"]=true;
    CHECK(!available());
    current["unreachable"]="false";
    CHECK(!available());
    current["unreachable"]=false;
    settings["updates"]="manual";
    CHECK(!available());
    settings["updates"]="notify";
    CHECK(!available());
    current["policy"]=QJsonArray{"notify","daily","stable"};
    CHECK(available());
    settings["channel"]="beta";
    CHECK(!available());
    current["policy"]=QJsonArray{"notify","daily","beta"};
    current["latest"]="2.11.0-rc.3";
    CHECK(available());
    current["latest"]="2.10.1-rc.3";
    CHECK(!available());

    QTemporaryDir root;
    CHECK(root.isValid());
    const auto path=root.filePath("preferences.json");
    CHECK(designDocument(path) && designDocument(path)->isEmpty());
    CHECK(designWriteJson(path,settings));
    CHECK(designReadJson(path)==settings);
    CHECK(designManagerState(path)==settings);
    const auto link=root.filePath("link.json");
    CHECK(QFile::link(path,link));
    CHECK(designManagerState(link).isEmpty());
    CHECK(!designWriteJson(path,{{"value",QString(designFileLimit,'x')}}));
    CHECK(designReadJson(path)==settings);
    for (const auto &bad:{QByteArray("{"),QByteArray("[]"),QByteArray(designFileLimit+1,' ')}) {
        QFile file(path);
        CHECK(file.open(QIODevice::WriteOnly) && file.write(bad)==bad.size());
        file.close();
        CHECK(!designDocument(path));
    }
    return 0;
}
