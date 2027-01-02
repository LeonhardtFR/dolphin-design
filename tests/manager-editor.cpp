// SPDX-License-Identifier: GPL-2.0-or-later
#define DOLPHIN_MANAGER_EDITOR_TEST
#include "../manager/main.cpp"

namespace {
void require(bool ok,const QString &label) {
    if (!ok) {
        fprintf(stderr,"Manager QA failed: %s\n",qPrintable(label));
        std::_Exit(10);
    }
}
void wait(int ms=22) {
    QEventLoop loop;
    QTimer::singleShot(ms,&loop,&QEventLoop::quit);
    loop.exec();
}
void until(std::function<bool()> done, const QString &label) {
    QElapsedTimer clock;
    clock.start();
    while (!done() && clock.elapsed()<12500) {
        wait(30);
        if (auto *dialog=QApplication::activeModalWidget()) {
            for (auto *w:dialog->findChildren<QLabel *>()) fprintf(stderr,"%s\n",qPrintable(w->text()));
            require(false,dialog->windowTitle());
        }
    }
    require(done(),label);
}
void press(QWidget *w) {
    require(w && w->isEnabled() && w->isVisible(),"visible enabled control");
    for (auto *p=w->parentWidget();p;p=p->parentWidget())
        if (auto *scroll=qobject_cast<QScrollArea *>(p)) scroll->ensureWidgetVisible(w,6,6);
    wait(8);
    const auto pt=w->rect().center();
    require(w->visibleRegion().contains(pt),"unclipped control "+w->property("action").toString()+w->objectName());
    QMouseEvent down(QEvent::MouseButtonPress,pt,w->mapToGlobal(pt),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QMouseEvent up(QEvent::MouseButtonRelease,pt,w->mapToGlobal(pt),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(w,&down);
    QApplication::sendEvent(w,&up);
    wait();
}
void exercise(Manager &ui,bool fresh) {
    auto action=[&](QString id)->QAbstractButton *{
        for(auto *w:ui.findChildren<QAbstractButton *>())
            if (w->isVisible() && w->property("action").toString()==id)return w;
        return nullptr;
    };
    auto hit=[&](QString id) {
        wait(15);
        fprintf(stderr,"Manager action %s\n",qPrintable(id));
        auto *w=action(id);
        require(w && w->isEnabled(),"button "+id);
        press(w);
    };
    auto fit=[&] {
        wait(55);
        auto *sc=ui.findChild<QScrollArea *>();
        require(sc && !sc->horizontalScrollBar()->maximum(),"window fits horizontally");
        for (auto *w:ui.findChildren<QAbstractButton *>()) {
            if (!w->isVisible() || w->text().isEmpty() || w->objectName()=="nav") continue;
            require(w->fontMetrics().horizontalAdvance(w->text())<=w->width()+3,"button label "+w->text());
        }
    };
    auto flag=[&](QString name)->QCheckBox *{
        auto *w=ui.findChild<QCheckBox *>("setting-"+name);
        require(w && w->isVisible(),"toggle "+name);
        return w;
    };
    auto choose=[&](QString name,int index) {
        auto *w=ui.findChild<QComboBox *>("setting-"+name);
        require(w && w->isVisible() && w->count()>index,"choice "+name);
        w->setCurrentIndex(index); w->activated(index);wait();
    };
    auto ready=[&]{return action("sliders") && action("sliders")->isEnabled();};
    until(ready,"diagnose");
    wait(240);
    require(!action("recover") && !action("care"),"ready to install");
    fit();
    auto *onyx=action("onyx");
    auto *badge=ui.findChild<QLabel *>("recommended");
    require(onyx && onyx->isChecked() && onyx->accessibleName()=="Onyx","Onyx on first install and reopen");
    require(action("graphite") && onyx->y()<action("graphite")->y(),"Onyx listed first");
    require(badge && badge->isVisible() && badge->text()==onyx->accessibleDescription()
            && badge->sizeHint().width()<=badge->width(),"visible Onyx recommendation");
    hit("customize");
    wait(225);
    fit();
    require(action("theme-onyx") && action("theme-onyx")->isChecked(),"Onyx in appearance editor");
    for(const auto &theme:{"graphite","slate","porcelain","onyx"}) {
        hit("theme-"+QString(theme));
        require(action("theme-"+QString(theme))->isChecked(),"theme selected");
        fit();
    }
    if (!fresh) hit("theme-slate");
    for (const auto &style:{"classic","minimal","fluent"}) {
        hit("icons-"+QString(style));
        require(action("icons-"+QString(style))->isChecked(),"icon style selected");
    }
    hit("cancel-design");
    require(!action("cancel-design")->isEnabled(),"draft discarded");
    hit(fresh?"theme-onyx":"theme-slate");
    hit(fresh?"icons-minimal":"icons-fluent");
    require(flag("transferPinned")->isChecked(),"default pin");
    require(!ui.findChild<QWidget *>("setting-transferTransparency"),"transparency is advanced only");
    if (fresh) {
        choose("startupLocation",1);
        press(flag("transferPinned"));
        require(!flag("transferPinned")->isChecked(),"unpin");
        press(flag("transferPinned"));
    }
    ui.resize(780,480);
    fit();
    hit("level-1");fit();
    if (fresh) {
        choose("density",1);
        choose("padding",4);
    }
    hit("group-1");fit();
    require(flag("search")->isChecked(),"navigation settings");
    require(flag("selectionBubble")->isChecked() && flag("clipboardFeedback")->isChecked()==fresh &&
            flag("removalFeedback")->isChecked()==fresh,"selection preferences");
    if (fresh) {
        require(!ui.findChild<QWidget *>("setting-quickActionColors"),"Fluent option hidden with Minimal icons");
        press(flag("clipboardFeedback"));
        press(flag("removalFeedback"));
        press(flag("selectionBubble"));
        require(!ui.findChild<QWidget *>("setting-clipboardFeedback") && !ui.findChild<QWidget *>("setting-removalFeedback"),
                "feedback hidden with selection bubble");
        press(flag("selectionBubble"));
        require(!flag("clipboardFeedback")->isChecked() && !flag("removalFeedback")->isChecked(),"feedback choices retained");
    } else {
        require(flag("quickActionColors")->isChecked(),"Fluent action colors on by default");
        press(flag("quickActionColors"));
    }
    hit("group-2");fit();
    auto transparency=[&] {
        auto *w=ui.findChild<QComboBox *>("setting-transferTransparency");
        require(w && w->isVisible() && w->count()==13 && w->currentText().contains('%'),"panel transparency choices");
        return w->currentData().toInt();
    };
    require(transparency()==(fresh?5:12),"default and persisted transparency");
    if (fresh) {
        choose("transferTransparency",0);
        require(transparency()==0,"opaque panel");
        choose("transferTransparency",12);
        choose("transferPosition",2);
        require(!ui.findChild<QWidget *>("setting-transferGraph") &&
                !ui.findChild<QWidget *>("setting-transferTransparency"),"hidden transfers");
        choose("transferPosition",1);
        choose("transferPosition",0);
        press(flag("transferAutoFold"));
    }
    require(transparency()==12,"transparency survives position changes");
    require(flag("transferPinned")->isChecked() && flag("transferAutoFold")->isChecked(),"saved transfers");
    hit("group-3");fit();
    auto *shortcut=ui.findChild<QKeySequenceEdit *>("setting-basketShortcut");
    require(shortcut && shortcut->isVisible(),"basket shortcut editor");
    const auto key=[&]{ return shortcut->keySequence().toString(QKeySequence::PortableText); };
    require(key()==(fresh?"Shift+Space":"Alt+B"),"default or saved basket chord");
    choose("basketMode",2);
    require(!shortcut->isEnabled(),"shortcut unavailable with basket off");
    choose("basketMode",0);
    require(shortcut->isEnabled(),"shortcut available with basket on");
    if (fresh) {
        shortcut->setKeySequence(QKeySequence("Ctrl+C"));
        require(key()=="Shift+Space","reject a clipboard conflict");
        shortcut->setKeySequence(QKeySequence("Alt+B"));
        require(key()=="Alt+B","assign a different shortcut");
        hit("move-down");
    } else {
        press(ui.findChild<QToolButton *>("setting-basketShortcutReset"));
        require(key()=="Shift+Space","reset basket shortcut");
    }
    hit("group-4");fit();
    if (fresh) {
        press(flag("animations"));
        require(!ui.findChild<QWidget *>("setting-fxFolder"),"disabled animation options");
        press(flag("animations"));
        press(flag("fxFolder"));
    }
    require(!flag("fxFolder")->isChecked(),"individual effect changed");
    hit("level-0");fit();
    ui.resize(1110,665);
    hit("home");wait(250);
    hit("sliders");wait(250);
    require(action(fresh?"icons-minimal":"icons-fluent")->isChecked(),"draft survives navigation");
    if (fresh) {
        QTimer::singleShot(150,&ui,[]{
            auto *dialog=QApplication::activeModalWidget();
            require(dialog && dialog->windowTitle().contains("Dolphin Design"),"install confirmation");
            auto *ok=dialog->findChild<QPushButton *>("primary");
            require(ok && ok->isEnabled(),"installer confirmation enabled");
            ok->click();
        });
    }
    hit("apply-design");
    until(ready,"saved changes");
    wait(270);
    require(!action("care"),"no errors");
    if (fresh) hit("sliders");
    wait(235);
    require(!action("apply-design")->isEnabled(),"no pending changes");
    hit("home");wait(235);
    require(action("open"),"Dolphin launch available");
    for(const auto &tab:{"updates","clock","tool","home"}) {
        hit(tab);wait(220);fit();
        if (QString(tab)=="tool") {
            auto *status=ui.findChild<QLabel *>("compatibilityState");
            require(status && status->isVisible() && !status->text().isEmpty(),"compatibility in Maintenance");
        }
    }
    ui.close();
}
}
int main(int argc,char **argv)
{
    const auto root=qEnvironmentVariable("DOLPHIN_MANAGER_EDITOR_QA");
    if (argc!=5 || root.isEmpty() || !QFileInfo(root).fileName().startsWith("manager-editor-qa-") ||
        QDir::homePath()!=root+"/Home" || qEnvironmentVariable("QT_QPA_PLATFORM")!="offscreen" ||
        qEnvironmentVariable("XDG_RUNTIME_DIR")!=root) return 1;
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    Manager manager(app.arguments());
    manager.show();
    exercise(manager,app.arguments().at(3)=="fr");
    return 0;
}
