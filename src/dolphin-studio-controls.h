    QList<QToolButton *> previewTools;
    QString previewStyle;
    bool previewLight = false;
    void toolbarPage(QVBoxLayout *bar)
    {
        auto *strip = new QHBoxLayout(panel(bar));
        strip->setSpacing(4);
        for (int i=0; i<=int(std::size(designCommands)); ++i) {
            auto *btn=new QToolButton(this);
            btn->setAutoRaise(true);
            btn->setFixedSize(29,29);
            strip->addWidget(btn);
            previewTools.append(btn);
            connect(btn,&QToolButton::clicked,this,[this,btn]{
                if (btn->property("row").toInt()<0) {
                    boxes["organizer"]->setFocus(Qt::ShortcutFocusReason);
                    return;
                }
                tools->setCurrentRow(btn->property("row").toInt());
                tools->setFocus();
            });
        }
        strip->addStretch();
        auto *host = panel(bar);
        auto *form = new QGridLayout(host);
        form->setContentsMargins(15,10,15,5);
        form->setColumnStretch(0,1);
        form->setHorizontalSpacing(12);
        form->setVerticalSpacing(6);
        const auto choice = [&](int row, const char *id, const QString &name, const QStringList &options) {
            auto *caption = new QLabel(name,host);
            auto *combo = new DolphinDesignCombo(host);
            combo->setObjectName(id);
            combo->setAccessibleName(name);
            combo->addItems(options);
            caption->setWordWrap(true);
            caption->setBuddy(combo);
            form->addWidget(caption,row,0);
            form->addWidget(combo,row,1);
            return combo;
        };
        toolStyle = choice(0,"DesignToolStyle",label("Button labels"),
                           {label("Automatic"),label("Icons only"),label("Icons and text")});
        transferPosition = choice(1,"DesignTransferPosition",label("Transfer indicator"),
                                  {label("Bottom · Status bar"),label("Top · Toolbar"),label("Hidden")});
        auto *caption = new QLabel(label("Transfer panel transparency"),host);
        caption->setWordWrap(true);
        transferTransparency = new QSlider(Qt::Horizontal,host);
        transferTransparency->setObjectName("DesignTransferTransparency");
        transferTransparency->setAccessibleName(caption->text());
        transferTransparency->setRange(0,maxTransferTransparency);
        transferTransparency->setPageStep(1);
        transferTransparency->setTracking(false);
        caption->setBuddy(transferTransparency);
        auto *amount = new QLabel(host);
        amount->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        amount->setMinimumWidth(amount->fontMetrics().horizontalAdvance("00 %"));
        const auto display = [this,amount](int value) {
            const auto text=QString::number(value)+" %";
            amount->setText(text);
            transferTransparency->setAccessibleDescription(text);
        };
        display(0);
        connect(transferTransparency,&QSlider::sliderMoved,this,display);
        connect(transferTransparency,&QSlider::valueChanged,this,[this,display](int value){display(value);edited();});
        auto *line = new QHBoxLayout;
        line->addWidget(transferTransparency,1);
        line->addWidget(amount);
        form->addWidget(caption,5,0);
        form->addLayout(line,5,1);
        form->addWidget(boxes["transferPinned"],2,0,1,2);
        form->addWidget(boxes["transferGraph"],3,0,1,2);
        form->addWidget(boxes["transferAutoFold"],4,0,1,2);
        basketChoice = choice(6,"DesignBasketMode",label("File collection"),
                              {label("Always visible"),label("Automatic"),label("Disabled")});
        auto *shortcutLabel=new QLabel(label("Collection shortcut"),host);
        shortcutLabel->setWordWrap(true);
        basketShortcut=new BasketShortcut::Editor(host,parentWidget(),"DesignBasketShortcut",shortcutLabel->text(),
            label("Reset collection shortcut"),label("Unavailable shortcut. Try another combination."),
            [this](const QString &){edited();});
        shortcutLabel->setBuddy(basketShortcut);
        form->addWidget(shortcutLabel,7,0);
        form->addWidget(basketShortcut,7,1);
        connect(basketChoice,&QComboBox::currentIndexChanged,basketShortcut,[this,shortcutLabel](int index){
            basketShortcut->setEnabled(index!=2);
            shortcutLabel->setEnabled(index!=2);
        });
        form->addWidget(boxes["organizer"],8,0,1,2);
        bar->addWidget(note(label("Check commands to show them. Drag to reorder or use the arrows. In narrow windows some commands move to the menu.")));
        tools = new QListWidget(this);
        tools->setObjectName("DesignTools");
        tools->setMinimumHeight(158);
        tools->setDragDropMode(QAbstractItemView::InternalMove);
        tools->setDefaultDropAction(Qt::MoveAction);
        tools->setAlternatingRowColors(true);
        tools->setIconSize({20,20});
        bar->addWidget(tools,1);
        auto *row = new QHBoxLayout;
        for (int direction : {-1,1}) {
            auto *b=small(direction<0?"DesignUp":"DesignDown",direction<0?"go-up":"go-down",direction<0?"Move up":"Move down");
            connect(b,&QPushButton::clicked,this,[this,direction] {
                const int i = tools->currentRow(), to = i+direction;
                if (i<0 || to<0 || to>=tools->count()) return;
                tools->insertItem(to,tools->takeItem(i));
                tools->setCurrentRow(to);
                edited();
            });
            row->addWidget(b);
        }
        row->addStretch();
        auto *resetBar = new QPushButton(label("Restore toolbar"),this);
        resetBar->setObjectName("DesignRestoreBar");
        row->addWidget(resetBar);
        bar->addLayout(row);
        connect(resetBar,&QPushButton::clicked,this,[this] {
            { QScopedValueRollback guard(loading,true); setTools({}); }
            edited();
        });
        connect(tools,&QListWidget::itemChanged,this,[this]{edited();});
        connect(tools->model(),&QAbstractItemModel::rowsMoved,this,[this]{edited();});
    }

    void setTools(const QJsonObject &data)
    {
        boxes["organizer"]->setChecked(data["organizer"].toBool(true));
        basketShortcut->setValue(data["basketShortcut"].toString());
        basketChoice->setCurrentIndex(qMax(0,basketModes.indexOf(data["basketMode"].toString())));
        transferPosition->setCurrentIndex(qMax(0,transferPositions.indexOf(data["transferPosition"].toString())));
        transferTransparency->setValue(data["transferTransparency"].toInt(defaultTransferTransparency));
        boxes["transferPinned"]->setChecked(data["transferPinned"].toBool(true));
        boxes["transferAutoFold"]->setChecked(data["transferAutoFold"].toBool(false));
        boxes["transferGraph"]->setChecked(data["transferGraph"].toBool(true));
        toolStyle->setCurrentIndex(qMax(0,QStringList{"auto","icons","full"}.indexOf(data["toolStyle"].toString())));
        const QStringList selected=data.contains("tools")?data["tools"].toVariant().toStringList():designTools();
        auto order=selected;
        for (const auto &key : designTools(100))
            if (!order.contains(key)) order << key;
        previewStyle.clear();
        tools->clear();
        for (auto key : order) {
            for (const auto &tool : designCommands) {
                if (key != QLatin1String(tool.id)) continue;
                auto *item = new QListWidgetItem(label(tool.title),tools);
                item->setData(Qt::UserRole,key);
                item->setCheckState(selected.contains(key)?Qt::Checked:Qt::Unchecked);
                item->setFlags((item->flags()|Qt::ItemIsDragEnabled|Qt::ItemIsUserCheckable)&~Qt::ItemIsDropEnabled);
                item->setSizeHint(QSize(0,36));
            }
        }
        tools->setCurrentRow(0);
    }

    void profilePage(QVBoxLayout *library)
    {
        auto *line = new QHBoxLayout;
        nameEdit=new QLineEdit(this);
        nameEdit->setMaxLength(42);
        nameEdit->setObjectName("DesignProfileName");
        nameEdit->setPlaceholderText(label("Profile name"));
        auto *create = new QPushButton(label("Create profile"),this);
        create->setObjectName("DesignProfileCreate");
        line->addWidget(nameEdit,1);
        line->addWidget(create);
        library->addLayout(line);
        names=new QListWidget(this);
        names->setObjectName("DesignProfiles");
        names->setFixedHeight(100);
        library->addWidget(names);
        auto *actions=new QHBoxLayout;
        auto *apply=new QPushButton(label("Load"),this);
        auto *remove=new QPushButton(label("Remove"),this);
        apply->setObjectName("DesignProfileLoad");
        remove->setObjectName("DesignProfileRemove");
        profileStatus=note({});
        actions->addWidget(profileStatus,1);
        actions->addWidget(apply);
        actions->addWidget(remove);
        const auto updateActions=[this,apply,remove] {
            apply->setVisible(names->count()>0);
            remove->setVisible(names->count()>0);
        };
        connect(names->model(),&QAbstractItemModel::modelReset,this,updateActions);
        connect(names->model(),&QAbstractItemModel::rowsInserted,this,updateActions);
        updateActions();
        library->addLayout(actions);
        connect(names,&QListWidget::currentRowChanged,this,[apply,remove](int row){
            apply->setEnabled(row>=0);
            remove->setEnabled(row>=0);
        });
        connect(nameEdit,&QLineEdit::returnPressed,create,&QPushButton::click);
        connect(create,&QPushButton::clicked,this,[this] {
            const auto name = nameEdit->text().trimmed();
            if (name.isEmpty() || profiles.keys().contains(name,Qt::CaseInsensitive)) {
                profileStatus->setText(label("Choose a unique name."));
                nameEdit->setFocus();
                return;
            }
            profiles.insert(name,values());
            nameEdit->clear();
            refreshProfiles();
            names->setCurrentRow(profiles.keys().indexOf(name));
            edited();
        });
        connect(apply,&QPushButton::clicked,this,[this] {
            if (!names->currentItem()) return;
            const auto data=profiles.value(names->currentItem()->text()).toObject();
            if (!designValidPreset(data)) return reportError();
            restore(data);
            edited();
            profileStatus->setText(label("Profile loaded."));
        });
        connect(remove,&QPushButton::clicked,this,[this] {
            if (!names->currentItem()) return;
            profiles.remove(names->currentItem()->text());
            refreshProfiles();
            edited();
        });
        apply->setEnabled(false);
        remove->setEnabled(false);
        refreshProfiles();
    }
    void refreshProfiles()
    {
        names->clear();
        names->addItems(profiles.keys());
        names->setCurrentRow(names->count()?0:-1);
        names->setVisible(names->count()>0);
        profileStatus->setText(names->count()?QString():label("No saved profiles."));
    }

    QJsonObject values() const
    {
        auto obj=designDefaults();
        obj["density"]=QStringList{"auto","compact","comfortable"}.value(density->currentIndex());
        obj["fileSizeFormat"]=fileSize->currentIndex()?"kilobytes":"auto";
        for (auto *choice : iconChoices)
            if (choice->isChecked()) obj["iconStyle"]=choice->iconStyle;
        obj["gridIconSize"]=studioIconSizes.at(gridSize->value());
        obj["motionSpeed"]=motionSpeeds.value(speed->currentIndex(),"normal");
        obj["accent"]=tint.isValid()?tint.name():QString();
        obj["padding"]=padding->value();
        obj["radius"]=radius->value();
        obj["performanceMode"]=performanceModes.value(performanceMode->currentIndex(),"auto");
        obj["basketShortcut"]=basketShortcut->value();
        obj["basketMode"]=basketModes.value(basketChoice->currentIndex(),"always");
        obj["iconCacheMB"]=iconCache->value();
        obj["transferTransparency"]=transferTransparency->value();
        obj["transferPosition"]=transferPositions.value(transferPosition->currentIndex(),"bottom");
        obj["toolStyle"]=QStringList{"auto","icons","full"}.value(toolStyle->currentIndex());
        QJsonArray order;
        for (int i=0;i<tools->count();++i) {
            const auto *item=tools->item(i);
            if (item->checkState()==Qt::Checked) order.append(item->data(Qt::UserRole).toString());
        }
        obj["tools"]=order;
        for (auto it=boxes.cbegin();it!=boxes.cend();++it) obj[it.key()]=it.value()->isChecked();
        obj["unifiedHeader"]=optionalBar;
        if (studioScheme(scheme)>=0) obj["scheme"]=scheme;
        return obj;
    }
    QJsonObject snapshot() const
    {
        // Local state only. Never include this wrapper in exported presets.
        return {{"config",values()},{"profiles",profiles},{"hiddenHere",hiddenChoice->isChecked()},{"startup",startupLocation},{"scheme",scheme}};
    }
    void restore(const QJsonObject &obj)
    {
        QScopedValueRollback guard(loading,true);
        density->setCurrentIndex(qMax(0,QStringList{"auto","compact","comfortable"}.indexOf(obj["density"].toString())));
        fileSize->setCurrentIndex(obj["fileSizeFormat"].toString()=="kilobytes"?1:0);
        const auto pack=studioIconStyles.indexOf(obj["iconStyle"].toString());
        iconChoices.at(pack<0 ? 0 : pack)->setChecked(true);
        gridSize->setValue(qMax(0,studioIconSizes.indexOf(obj["gridIconSize"].toInt())));
        speed->setCurrentIndex(motionSpeeds.indexOf(obj["motionSpeed"].toString("normal")));
        padding->setValue(obj["padding"].toInt());
        performanceMode->setCurrentIndex(qMax(0,performanceModes.indexOf(obj["performanceMode"].toString())));
        iconCache->setValue(obj["iconCacheMB"].toInt(64));
        radius->setValue(obj["radius"].toInt(8));
        scheme=obj["scheme"].toString(activeDolphinTheme());
        optionalBar=obj["unifiedHeader"].toBool();
        for (auto it=boxes.cbegin();it!=boxes.cend();++it) {
            if (it.key().startsWith("transfer")) continue; // Restored together with toolbar defaults in setTools().
            const bool enabledByDefault = it.key().startsWith("fx") || it.key()=="groupDownloads" || it.key()=="richTips" || it.key()=="organizer" || it.key()=="tabPeek" ||
                it.key()=="navigationHistory" || it.key()=="trashSummary" || it.key()=="folderPreviews" ||
                it.key()=="selectionBubble" || it.key()=="clipboardFeedback" || it.key()=="removalFeedback" || it.key()=="quickActionColors";
            it.value()->setChecked(obj.value(it.key()).toBool(enabledByDefault));
        }
        updateAccent(QColor(obj["accent"].toString()));
        setTools(obj);
    }
    void edited()
    {
        if (loading) return;
        const auto now=snapshot();
        if (now!=previous) {
            past.append(previous);
            if (past.size()>60) past.removeFirst();
            future.clear();
            previous=now;
            preview();
        }
        updateUi();
    }
    void step(bool back)
    {
        auto &from=back?past:future;
        if (from.isEmpty()) return;
        (back?future:past).append(previous);
        previous=from.takeLast();
        restore(previous["config"].toObject());
        scheme=previous["scheme"].toString();
        setStartup(previous["startup"].toString());
        { QSignalBlocker guard(hiddenChoice); hiddenChoice->setChecked(previous["hiddenHere"].toBool()); }
        profiles=previous["profiles"].toObject();
        refreshProfiles();
        preview();
        updateUi();
    }
    void preview()
    {
        designPreferences()=values();
        if (scheme!=activeDolphinTheme() && !designActivateScheme(scheme,false)) {
            scheme=activeDolphinTheme();
            status->setText(label("Theme unavailable"));
        }
        refreshDolphinStyle();
        notifyWindows();
    }
    void notifyWindows()
    {
        for (auto *w : QApplication::topLevelWidgets())
            if (w->inherits("DolphinMainWindow")) {
                QCoreApplication::postEvent(w,new QEvent(studioChangedEvent()));
                w->update();
            }
    }
    void revert()
    {
        settled=true;
        designPreferences()=original;
        if (activeDolphinTheme()!=originalScheme) designActivateScheme(originalScheme,false);
        refreshDolphinStyle();
        notifyWindows();
    }
    void done(int result) override
    {
        if (!settled) revert();
        QDialog::done(result);
    }
    void saveSettings()
    {
        auto data=values();
        data.remove("scheme"); // Dolphin owns the selected scheme in dolphinrc.
        data["profiles"]=profiles;
        data["startupLocation"]=startupLocation;
        const auto path=designConfigPath("dolphin-design.json");
        QLockFile lock(path+".lock");
        if (!designValidPreset(data) || !lock.tryLock(0)) return reportError();
        if (!savedDocument || (!savedDocument->isEmpty() && !designValidPreset(*savedDocument))) {
            QMessageBox::warning(this,windowTitle(),label("Unreadable settings. The original file was kept."));
            return;
        }
        if (designDocument(path)!=savedDocument) {
            QMessageBox::warning(this,windowTitle(),label("Settings changed elsewhere. Reopen Design before saving."));
            return;
        }
        if (originalScheme!=scheme && !designActivateScheme(scheme,false)) return reportError();
        if (!designWriteJson(path,data)) return reportError();
        if (originalScheme!=scheme && !designActivateScheme(scheme,true)) return reportError();
        lock.unlock();
        // Dolphin owns this folder-specific preference. Never include it in a shared preset.
        if (hiddenFiles && hiddenChoice->isEnabled() && hiddenFiles->isEnabled() &&
            initial["hiddenHere"].toBool()!=hiddenChoice->isChecked() && hiddenFiles->isChecked()!=hiddenChoice->isChecked())
            hiddenFiles->trigger();
        designPreferences()=data;
        settled=true;
        accept();
    }

    void updateUi()
    {
        QScopedValueRollback guard(loading,true);
        undo->setEnabled(!past.isEmpty());
        redo->setEnabled(!future.isEmpty());
        resetIcons->setEnabled(!iconChoices.first()->isChecked() || gridSize->value()!=0 || !boxes["folderPreviews"]->isChecked());
        status->setText(previous!=initial?label("Unsaved changes"):QString());
        auto *unified=boxes["unifiedHeader"];
        unified->setChecked(onyxTheme() || optionalBar);
        unified->setEnabled(!onyxTheme());
        const bool visible = transferPositions.value(transferPosition->currentIndex())!="hidden";
        transferTransparency->setEnabled(visible);
        for (auto key : {"transferGraph","transferPinned","transferAutoFold"}) boxes[key]->setEnabled(visible);
        boxes["tabPeek"]->setEnabled(boxes["tabs"]->isChecked());
        boxes["removalFeedback"]->setEnabled(boxes["selectionBubble"]->isChecked());
        boxes["clipboardFeedback"]->setEnabled(boxes["selectionBubble"]->isChecked());
        boxes["quickActionColors"]->setEnabled(iconChoices.first()->isChecked());
        const bool on = boxes["animations"]->isChecked();
        const bool allowed = dolphinMotionScale()>0 && style()->styleHint(QStyle::SH_Widget_Animation_Duration,nullptr,this)>0;
        speed->setEnabled(on);
        feedback->setText(!on?label("Animations are disabled."):!allowed?label("Animations disabled by KDE or the widget style."):
              label("Effective durations including the KDE animation speed."));
        for (const auto &fx : designEffects) {
            auto *box=boxes[fx.key];
            box->setEnabled(on);
            const bool test=on && allowed && box->isChecked();
            trials[fx.key]->setEnabled(test);
            times[fx.key]->setText(test?QString::number(dolphinDuration(fx.milliseconds))+" ms":QStringLiteral("—"));
        }
        const int selected=studioScheme(scheme);
        bool changed=hero->theme!=qMax(0,selected);
        hero->theme=qMax(0,selected);
        hero->tint=tint;
        hero->setVisible(selected>=0);
        hero->update();
        if (changed && !tint.isValid()) updateAccent({});
        if (changed && hero->isVisible()) DolphinReveal::play(hero,DolphinReveal::Scheme,240);
        for (int i=0;i<4;++i) {
            scenes[i]->tint=tint;
            scenes[i]->setChecked(i==selected);
            scenes[i]->update();
        }
        for (auto i=swatches.begin();i!=swatches.end();++i) {
            const bool used=tint==QColor(i.key());
            i.value()->setChecked(used);
            i.value()->setText(used?QStringLiteral("✓"):QString());
        }
        const auto pack=designIconStyle();
        const auto light=designLightIcons();
        if (previewStyle!=pack || previewLight!=light) {
            previewStyle=pack;
            previewLight=light;
            computer->setIcon(pack=="classic"?dolphinSidebarComputerIcon():designArtwork("pc",pack,light));
            home->setIcon(designArtwork("home",pack,light));
            documents->setIcon(designArtwork("docs",pack,light));
            QSignalBlocker toolSignals(tools);
            for (int row=0; row<tools->count(); ++row) {
                auto *item=tools->item(row);
                const auto key=item->data(Qt::UserRole).toString();
                for (const auto &tool : designCommands)
                    if (key==QLatin1String(tool.id)) item->setIcon(studioCommandIcon(tool,pack,light));
            }
        }
        QStringList keys;
        QHash<QString,int> rows;
        for (int row=0;row<tools->count();++row) {
            auto *item=tools->item(row);
            if (item->checkState()!=Qt::Checked) continue;
            const auto key=item->data(Qt::UserRole).toString();
            rows.insert(key,row);
            keys.append(key);
        }
        int n=0;
        for (const auto &key:studioToolbar(keys,boxes["organizer"]->isChecked())) {
            auto *btn=previewTools.at(n++);
            const int row=rows.value(key,-1);
            const auto title=row<0 ? label("Organize") : tools->item(row)->text();
            btn->setIcon(row<0 ? studioCommandIcon(studioOrganize,pack,light) : tools->item(row)->icon());
            btn->setToolTip(title);
            btn->setAccessibleName(title);
            btn->setProperty("row",row);
            btn->show();
        }
        for (;n<previewTools.size();++n) previewTools.at(n)->hide();
        const auto pal=qApp->palette();
        auto base=pal.window().color(), ink=pal.windowText().color();
        refreshSymbols();
        const auto sheet=QStringLiteral(
            "QFrame#DesignCenter{background:%1;border:1px solid %3;border-radius:14px;}"
            "QWidget#DesignPaper,QFrame#DesignCenter QScrollArea{background:%1;border:none;}"
            "QFrame#DesignPanel { background:%2;border:1px solid %3;border-radius:11px;}"
            "QListWidget#DesignPages{background:transparent;border:none;padding:9px 10px 0;outline:none;}"
            "QListWidget#DesignTools,QListWidget#DesignProfiles,QListWidget#DesignResults{background:%2;border:1px solid %3;border-radius:9px;padding:6px;}"
            "QDialog#DolphinDesignSettings QLineEdit {background:%1;border:1px solid %3;border-radius:8px;min-height:34px;padding:0 9px;}"
            "QDialog#DolphinDesignSettings QLineEdit:focus{border-color:palette(link);}"
            "QDialog#DolphinDesignSettings QPushButton:flat{border:none;background:transparent;}"
            "QLabel#DesignNote,QLabel[objectName^='DesignTime_']{color:%4;}"
            "QPushButton#DesignPeek,QPushButton#DesignUndo,QPushButton#DesignRedo,QPushButton#DesignResetIcons,QPushButton[objectName^='DesignTest_']"
            "{padding:4px;border:none;border-radius:7px;background:transparent;}"
            "QPushButton#DesignPeek:hover,QPushButton#DesignUndo:hover,QPushButton#DesignRedo:hover,QPushButton#DesignResetIcons:hover,QPushButton[objectName^='DesignTest_']:hover{background:%3;}")
            .arg(pal.base().color().name(),dolphinMixColor(pal.base().color(),ink,.048).name(),
            dolphinMixColor(base,ink,.105).name(),dolphinMixColor(base,ink,.72).name());
        if (styleSheet()!=sheet) setStyleSheet(sheet);
        auto fill=tint.isValid()?tint:pal.link().color();
        auto css=QStringLiteral("QPushButton{background:%1;color:%2;font-weight:600;border:0;border-radius:8px;padding:3px 16px;}")
            .arg(fill.name(),dolphinCommandInk(pal).name());
        if (ok->styleSheet()!=css) ok->setStyleSheet(css);
    }

    QColor symbolInk;
    qreal symbolScale=0;
    void refreshSymbols()
    {
        const auto pal=qApp->palette();
        const auto ink=dolphinMixColor(pal.window().color(),pal.windowText().color(),.87);
        const auto scale=devicePixelRatioF();
        if (symbolInk==ink && symbolScale==scale) return;
        symbolInk=ink;
        symbolScale=scale;
        for (auto *choice : iconChoices)
            choice->refreshArtwork(pal.window().color().lightnessF()>.5);
        const auto icon=[&](StudioGlyph glyph) {
            QIcon result;
            for (auto mode : {QIcon::Normal,QIcon::Disabled}) {
                QPixmap pm(QSize(glyph==StudioGlyph::Preview?25:18,18)*scale);
                pm.setDevicePixelRatio(scale);
                pm.fill(Qt::transparent);
                QPainter p(&pm);
                if (mode==QIcon::Disabled) p.setOpacity(.45);
                drawStudioGlyph(p,glyph,QRectF(0,0,18,18),ink);
                p.end();
                result.addPixmap(pm,mode);
            }
            return result;
        };
        searchIcon->setIcon(icon(StudioGlyph::Search));
        for (auto *button : {undo,redo,reset,resetIcons,peek}) {
            button->setIconSize({button==peek?25:18,18});
            button->setIcon(icon(button==peek?StudioGlyph::Preview:button==redo?StudioGlyph::Redo:StudioGlyph::Undo));
        }
    }
    void changeEvent(QEvent *e) override
    {
        QDialog::changeEvent(e);
        if (e->type()==QEvent::DevicePixelRatioChange && symbolScale>0) {
            refreshSymbols();
            updateAccent(tint);
        }
    }
    void navigate(int index)
    {
        if (index<0 || index>=nav->count()) return;
        { QSignalBlocker guard(search); search->clear(); }
        pageDelegate->setSearching(false);
        pageTitle->setText(nav->item(index)->toolTip());
        pages->setCurrentIndex(index);
        auto *scroll=static_cast<QScrollArea *>(pages->currentWidget());
        scroll->verticalScrollBar()->setValue(0);
        if (isVisible()) DolphinReveal::play(scroll->viewport(),DolphinReveal::Studio,140);
    }
    static QString clean(QString text)
    {
        text=text.normalized(QString::NormalizationForm_D).toCaseFolded();
        text.remove(QRegularExpression(QStringLiteral("\\p{Mn}")));
        return text;
    }
    void findOptions()
    {
        hits->clear();
        targets.clear();
        const auto term=clean(search->text().trimmed());
        if (term.isEmpty()) return navigate(nav->currentRow());
        for (int i=0;i<nav->count();++i) {
            const auto title=nav->item(i)->toolTip();
            auto add=[this,i](QString name,QWidget *target) {
                auto *entry=new QListWidgetItem(name,hits);
                entry->setData(Qt::UserRole,i);
                entry->setSizeHint({0,40});
                targets.append(target);
            };
            if (clean(title).contains(term)) add(title,nullptr);
            if (i==3) {
                for (int j=0;j<tools->count();++j) {
                    const auto text=tools->item(j)->text();
                    if (clean(text).contains(term)) {
                        add(text+"    ·    "+title,tools);
                        hits->item(hits->count()-1)->setData(Qt::UserRole+1,j);
                    }
                }
            }
            auto *page=pages->widget(i);
            for (auto *w : page->findChildren<QWidget *>()) {
                QString text=w->accessibleName();
                if (auto *l=qobject_cast<QLabel *>(w); l && l->buddy()) {text=l->text();w=l->buddy();}
                else if (auto *b=qobject_cast<QAbstractButton *>(w); b && text.isEmpty()) text=b->text();
                else if (!qobject_cast<QAbstractButton *>(w)) continue;
                if (clean(text).contains(term) && !targets.contains(w))
                    add(text+"    ·    "+title,w);
            }
        }
        pageDelegate->setSearching(true);
        pages->setCurrentIndex(nav->count());
        pageTitle->setText(hits->count()?label("Search results"):label("No settings found"));
        if (hits->count()) hits->setCurrentRow(0);
    }
    void jump(QListWidgetItem *item)
    {
        if (!item) return;
        const int i=item->data(Qt::UserRole).toInt();
        auto w=targets.value(hits->row(item));
        if (w==tools) tools->setCurrentRow(item->data(Qt::UserRole+1).toInt());
        if (nav->currentRow()==i) navigate(i); else nav->setCurrentRow(i);
        if (w) {
            static_cast<QScrollArea *>(pages->widget(i))->ensureWidgetVisible(w,8,30);
            w->setFocus(Qt::ShortcutFocusReason);
        } else nav->setFocus();
    }
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->matches(QKeySequence::Find)) {search->setFocus();search->selectAll();}
        else if (event->matches(QKeySequence::Undo)) step(true);
        else if (event->matches(QKeySequence::Redo) || event->keyCombination()==QKeyCombination(Qt::ControlModifier,Qt::Key_Y)) step(false);
        else if (event->key()==Qt::Key_Escape && !search->text().isEmpty()) search->clear();
        else QDialog::keyPressEvent(event);
    }
    void resizeEvent(QResizeEvent *event) override
    {
        QDialog::resizeEvent(event);
        const bool narrow=width()<790;
        status->setVisible(!narrow);
        nav->setFixedWidth(narrow?68:216);
        // Use a 2×2 arrangement before the longest translated caption can run out
        // of space. Keep each radio group in its existing parent for keyboard navigation.
        const int available = width()-nav->width()-62-style()->pixelMetric(QStyle::PM_ScrollBarExtent);
        const int tile = std::max({computer->sizeHint().width(),home->sizeHint().width(),
                               native->sizeHint().width(),custom->sizeHint().width()});
        const int columns = available >= 4*tile+3*options->spacing() ? 4 : 2;
        if (cardColumns!=columns) {
            cardColumns=columns;
            const auto arrange = [columns](QGridLayout *grid, const QList<QWidget *> &cards) {
                for (auto *card : cards) grid->removeWidget(card);
                for (int i=0;i<4;++i) {
                    grid->setColumnStretch(i,i<columns?1:0);
                    grid->addWidget(cards.at(i),i/columns,i%columns);
                }
            };
            arrange(options,{computer,home,native,custom});
            arrange(samples,{scenes[0],scenes[1],scenes[2],scenes[3]});
        }
        // Measure the localized title and the actual buttons (font, icon, style).
        // Keep the entire swatch row together even when the title wraps above it.
        const int accentWidth=accentTitle->sizeHint().width()+paletteRow->sizeHint().width()+42;
        accentLayout->setDirection(available<accentWidth ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        for (auto *btn : previewTools)
            btn->setFixedWidth(qBound(19,(width()-nav->width()-150)/int(previewTools.size()),29));
        for (int i=0;i<nav->count();++i) {
            auto *item=nav->item(i);
            item->setText(narrow?QString():item->toolTip());
        }
    }
    void showEvent(QShowEvent *event) override
    {
        QDialog::showEvent(event);
        DolphinReveal::play(pages->currentWidget(),DolphinReveal::Studio,180);
    }
    void previewWindow()
    {
        auto *panel=new QDialog(this);
        panel->setAttribute(Qt::WA_DeleteOnClose);
        panel->setWindowTitle(label("View window"));
        auto *layout=new QVBoxLayout(panel);
        auto *image=new QLabel(panel);
        const auto screen=parentWidget()->screen()->availableGeometry().size()-QSize(80,135);
        image->setPixmap(parentWidget()->grab().scaled(screen*devicePixelRatioF(),Qt::KeepAspectRatio,Qt::SmoothTransformation));
        layout->addWidget(image);
        auto *back=new QPushButton(label("Back to settings"),panel);
        layout->addWidget(back,0,Qt::AlignCenter);
        connect(back,&QPushButton::clicked,panel,&QDialog::accept);
        panel->open();
    }
    void testEffect(const DesignEffect &fx)
    {
        auto *card=new QDialog(this);
        card->setWindowTitle(label(fx.caption));
        card->setAttribute(Qt::WA_DeleteOnClose);
        auto *layout=new QVBoxLayout(card);
        auto *example=new StudioMotionSample(card,fx);
        layout->addWidget(example);
        auto *play=new QPushButton(label("Replay"),card);
        layout->addWidget(play,0,Qt::AlignCenter);
        connect(play,&QPushButton::clicked,example,&StudioMotionSample::replay);
        card->open();
        example->replay();
    }
