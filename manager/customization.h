// SPDX-License-Identifier: GPL-2.0-or-later
// Private members of Manager. Edits live here until Apply or Install. Dolphin
// owns the full preferences file and the installer merges individual keys.
    QJsonObject changes;
    QString editedRevision;
    bool advanced=false;
    int group=0;
    QFrame *editorBar=new QFrame;
    QHBoxLayout *editorLine=nullptr;
    QPointer<QLabel> editSummary;
    QPointer<QPushButton> editApply, editCancel;
    QString paper,surface,divider,chosen;
    bool pendingTheme() const { return selected && theme!=field("theme"); }
    bool dirty() const { return pendingTheme() || !changes.isEmpty(); }
    bool outdated() const { return !changes.isEmpty() && editedRevision!=field("designRevision"); }
    QJsonValue value(const QString &key) const
    {
        return changes.contains(key)?changes.value(key):data["design"].toObject().value(key);
    }
    void updateEditor()
    {
        if (page!=4 || !editApply || !editSummary || !editCancel) return;
        const int count=changes.size()+int(pendingTheme());
        editSummary->setText(outdated()?t("Settings changed elsewhere. Reload to continue.",
                                            "Les réglages ont changé. Recharge-les pour continuer."):
            count==0?(!installed()?t("Ready to install","Prêt à installer"):t("No pending changes","Aucune modification")):
            count==1?t("1 change","1 modification"):
            QString::number(count)+t(" changes"," modifications"));
        editCancel->setEnabled(dirty());
        editApply->setEnabled(!outdated() && !blocked() && !broken() && !flag("olderKit") &&
                              (dirty() || !installed() || localUpdate()));
        editCancel->setText(outdated()?t("Reload","Recharger"):t("Cancel","Annuler"));
    }
    void put(const QString &key, const QJsonValue &v)
    {
        if (changes.isEmpty()) editedRevision=field("designRevision");
        if (v==data["design"].toObject().value(key)) changes.remove(key);
        else changes.insert(key,v);
        updateEditor();
    }
    void clearDraft()
    {
        changes={};
        editedRevision.clear();
        selected=false;
        theme=initialTheme();
    }
    void saveDesign()
    {
        if (!installed() || localUpdate()) return install();
        if (!dirty() || outdated()) return;
        QStringList args;
        if (changes.isEmpty()) args<<"theme";
        else args<<"customize"<<"--design-stdin";
        if (pendingTheme()) args<<"--theme"<<theme;
        act(args);
    }
    void redrawEditor()
    {
        const int y=scroll->verticalScrollBar()->value();
        showPage(4,false);
        QTimer::singleShot(0,content,[this,y]{ scroll->verticalScrollBar()->setValue(y); });
    }
    void editorFooter()
    {
        clearBox(editorLine);
        editSummary=text({},"sub",true);
        editorLine->addWidget(editSummary,1);
        editCancel=control(t("Cancel","Annuler"),"flat","cancel-design",[this] {
            clearDraft();
            redrawEditor();
        });
        editorLine->addWidget(editCancel);
        editApply=control(!installed()?t("Install","Installer"):localUpdate()?t("Update","Mettre à jour"):
                          t("Apply","Appliquer"),"primary","apply-design",[this]{saveDesign();},"check");
        editApply->setShortcut(QKeySequence::Save);
        editorLine->addWidget(editApply);
        updateEditor();
    }
    void segments(const QStringList &names, int index, const QString &prefix,
                  std::function<void(int)> changed, QBoxLayout *host, bool fill)
    {
        auto *bar=new QFrame;
        bar->setObjectName("segments");
        auto *row=line(3);
        row->setContentsMargins(4,4,4,4);
        bar->setLayout(row);
        for (int i=0;i<names.size();++i) {
            auto *b=control(names[i],"segment",prefix+QString::number(i),[changed,i,index]{
                if (i!=index) changed(i);
            });
            b->setCheckable(true);b->setAutoExclusive(true);b->setChecked(index==i);
            if (fill) b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
            row->addWidget(b);
        }
        host->addWidget(bar);
    }
    void swatches(bool styles)
    {
        const auto pack=value("iconStyle").toString();
        auto *host=new QWidget;
        auto *options=line(10);
        host->setLayout(options);
        const auto variants=styles?QStringList{"fluent","minimal","classic"}:keys;
        for (const auto &key:variants) {
            const auto title=!styles?name(key):key=="fluent"?QString("Fluent"):
                              key=="minimal"?t("Minimal","Minimaliste"):t("Classic","Classique");
            auto *tile=new Swatch(title,(styles?"icons-":"theme-")+key,QColor(accent),QColor(ink),
                                 QColor(paper),QColor(surface),QColor(divider),QColor(chosen),reduced());
            if (styles) {
                const auto family=key=="minimal" && QColor(paper).lightnessF()>.5?"minimal-light":key;
                for (auto file : key=="classic"?QStringList{"places/folder","mimetypes/application-pdf","mimetypes/text-plain"}:
                                               QStringList{"folder","pdf","docs"}) {
                    const auto path=key=="classic"?QString("scalable/"):"design/"+family+"/";
                    tile->art.append(QIcon(asset("DolphinColorIcons/"+path+file+".svg")));
                }
                tile->setChecked(key==pack);
                connect(tile,&QAbstractButton::clicked,host,[this,key]{put("iconStyle",key);});
            } else {
                const auto colors=colorsFor(key);
                tile->chrome=QColor(colors.chrome);
                tile->panel=QColor(colors.panel);
                tile->highlight=QColor(colors.accent);
                tile->setChecked(key==theme && (selected || !installed() || !field("theme").isEmpty()));
                connect(tile,&QAbstractButton::clicked,host,[this,key]{
                    if (key==theme && selected) return;
                    theme=key;selected=true;
                    redrawEditor();
                });
            }
            options->addWidget(tile,1);
        }
        panel->addWidget(host);
    }
    QVBoxLayout *section(const QString &title)
    {
        if (!title.isEmpty()) panel->addWidget(text(title,"section"));
        auto *w=new QFrame;
        w->setObjectName("card");
        panel->addWidget(w);
        auto *box=column(w,0,0);
        box->setContentsMargins(16,3,16,3);
        return box;
    }
    QHBoxLayout *setting(QVBoxLayout *box, const QString &title, const QString &hint={})
    {
        if (box->count()) {
            auto *rule=new QFrame;
            rule->setFixedHeight(1);
            rule->setObjectName("rule");
            box->addWidget(rule);
        }
        auto *row=line(14);
        row->setContentsMargins(0,hint.isEmpty()?5:9,0,hint.isEmpty()?5:9);
        row->addWidget(copyBlock(title,hint,"setting"),1);
        box->addLayout(row);
        return row;
    }
    Switch *toggle(QVBoxLayout *box,const QString &key,const QString &title,const QString &hint={},
                   bool rebuild=false)
    {
        auto *w=new Switch({},accent,ink,reduced());
        w->setAccessibleName(title);
        w->setAccessibleDescription(hint);
        w->setObjectName("setting-"+key);
        w->setFixedSize(40,36);
        w->setChecked(value(key).toBool());
        w->setCursor(Qt::PointingHandCursor);
        connect(w,&QCheckBox::clicked,this,[this,key,rebuild](bool on) {
            put(key,on);
            if (rebuild) redrawEditor();
        });
        setting(box,title,hint)->addWidget(w);
        return w;
    }
    Choice *choose(QVBoxLayout *box,const QString &key,const QString &title,const QStringList &labels,
                   const QStringList &values,const QString &hint={},bool rebuild=false)
    {
        auto *w=new Choice;
        w->setObjectName("setting-"+key);
        w->setAccessibleName(title);
        w->setAccessibleDescription(hint);
        w->setFixedWidth(212);
        w->setCursor(Qt::PointingHandCursor);
        w->addItems(labels);
        const auto current=value(key).toString();
        const int n=values.indexOf(key=="startupLocation" && current.startsWith('/')?"folder":current);
        w->setCurrentIndex(qMax(0,n));
        connect(w,&QComboBox::activated,this,[this,key,values,rebuild,w,n](int index){
            if (index<0 || index>=values.size()) return;
            auto next=values[index];
            if (key=="startupLocation" && next=="folder") {
                const auto current=value(key).toString();
                next=QFileDialog::getExistingDirectory(this,t("Startup folder","Dossier de démarrage"),
                    current.startsWith('/')?current:QDir::homePath());
                if (next.isEmpty()) {w->setCurrentIndex(n);return;}
            }
            put(key,next);
            if (rebuild || key=="startupLocation") redrawEditor();
        });
        setting(box,title,hint)->addWidget(w);
        return w;
    }
    void number(QVBoxLayout *box, const QString &key,const QString &title,const QList<int> &values,
                const QString &unit=" px",const QString &zeroLabel={})
    {
        auto *w=new Choice;
        w->setFixedWidth(212);
        w->setAccessibleName(title);
        w->setObjectName("setting-"+key);
        for(int v:values) w->addItem(!v && !zeroLabel.isEmpty()?zeroLabel:QString::number(v)+unit,v);
        w->setCurrentIndex(qMax(0,static_cast<int>(values.indexOf(value(key).toInt()))));
        connect(w,&QComboBox::activated,this,[this,key,w](int i){put(key,w->itemData(i).toInt());});
        setting(box,title)->addWidget(w);
    }
    void startup(QVBoxLayout *box)
    {
        const auto start=value("startupLocation").toString();
        auto *w=choose(box,"startupLocation",t("On startup","Au démarrage"),
            {t("This PC","Ce PC"),t("Home folder","Dossier personnel"),t("Dolphin default","Selon Dolphin"),
             (start=="folder" || start.startsWith('/'))?t("Custom folder…","Dossier choisi…"):t("Choose a folder…","Choisir un dossier…")},
            {"computer","home","dolphin","folder"},start.startsWith('/')?QFileInfo(start).fileName():QString());
        if (start.startsWith('/')) w->setToolTip(start);
    }
    void transfers(QVBoxLayout *box, bool full)
    {
        const bool bottom=value("transferPosition")=="bottom";
        const bool hidden=value("transferPosition")=="hidden";
        if (full || !bottom)
            choose(box,"transferPosition",t("Transfers","Transferts"),
                   {t("Bottom bar","Barre du bas"),t("Toolbar","Barre du haut"),t("Hidden","Masqués")},
                   {"bottom","top","hidden"},{},true);
        if (hidden) return;
        toggle(box,"transferPinned",t("Always show the transfer indicator","Toujours afficher l’indicateur de transferts"),
               bottom?t("Click the indicator at the bottom right to show copies, moves and extractions.",
                        "En bas à droite, clique pour voir les copies, déplacements et extractions."):
                      t("Click the toolbar indicator to show transfer details.",
                        "Clique sur l’indicateur de la barre d’outils pour voir les transferts."));
        if (full) {
            number(box,"transferTransparency",t("Panel transparency","Transparence du volet"),
                   {0,1,2,3,4,5,6,7,8,9,10,11,12},t("%"," %"),t("Opaque · 0%","Opaque · 0 %"));
            toggle(box,"transferGraph",t("Live speed graph","Courbe de débit en direct"));
            toggle(box,"transferAutoFold",t("Collapse when finished","Replier à la fin"),
                   t("Errors stay visible.","Les erreurs restent visibles."),true);
        }
    }
    void effects(QVBoxLayout *box,bool full)
    {
        toggle(box,"animations",t("Interface animations","Animations de l’interface"),{},full);
        if (!full || !value("animations").toBool()) return;
        choose(box,"motionSpeed",t("Motion speed","Vitesse des animations"),
               {t("Fast","Rapide"),t("Balanced","Équilibrée"),t("Soft","Douce"),t("Slow","Lente")},
               {"fast","normal","soft","slow"},t("Respects KDE’s animation speed.","La vitesse de KDE est prise en compte."));
        toggle(box,"fxHover",t("File hover","Survol des fichiers"));
        toggle(box,"fxFolder",t("Folder navigation","Navigation entre les dossiers"));
        toggle(box,"fxMenu",t("Menu opening","Ouverture des menus"));
        toggle(box,"fxTabs",t("Tab changes","Changement d’onglet"));
        toggle(box,"fxSection",t("Move sections","Déplacement des sections"));
        toggle(box,"fxUsb",t("Drive connections","Connexion et retrait des lecteurs"));
        toggle(box,"fxTheme",t("Theme changes","Changement de thème"));
        toggle(box,"fxBasket",t("Adding to the collection","Ajout à la collecte"));
        toggle(box,"fxPanel",t("Panels and settings","Volets et réglages"));
    }
    void appearanceOptions()
    {
        auto *box=section(t("Appearance","Apparence"));
        auto *colors=setting(box,t("Accent color","Couleur d’accentuation"));
        auto *accentButton=control(value("accent").toString().isEmpty()?t("Theme color","Accent du thème"):
            value("accent").toString().toUpper(),"normal","accent",[this] {
                const auto initial=value("accent").toString();
                const auto color=QColorDialog::getColor(QColor(initial.isEmpty()?accent:initial),this,
                                                        t("Accent color","Couleur d’accentuation"));
                if (color.isValid()) {put("accent",color.name());redrawEditor();}
            });
        QPixmap chip(28,28);chip.fill(Qt::transparent);
        QPainter painter(&chip);
        painter.setRenderHint(QPainter::Antialiasing);painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(value("accent").toString().isEmpty()?accent:value("accent").toString()));
        painter.drawEllipse(QRect(1,1,26,26));painter.end();
        accentButton->setIcon(QIcon(chip));
        accentButton->setFixedWidth(160);
        colors->addWidget(accentButton);
        auto *clear=tool(t("Use theme color","Utiliser l’accent du thème"),"reset-accent","refresh",
                         [this]{put("accent",QString());redrawEditor();});
        clear->setEnabled(!value("accent").toString().isEmpty());
        colors->addWidget(clear);
        choose(box,"density",t("Toolbar density","Densité des barres"),
               {t("Automatic","Automatique"),t("Compact","Compacte"),t("Comfortable","Confortable")},
               {"auto","compact","comfortable"});
        choose(box,"fileSizeFormat",t("File sizes","Taille des fichiers"),
               {t("Auto · kB, MB, GB, TB","Auto · Ko, Mo, Go, To"),t("Always in kB","Toujours en Ko")},{"auto","kilobytes"});
        number(box,"gridIconSize",t("Grid icons","Icônes de la grille"),{0,32,48,64,80,96,112,128},
               " px",t("Dolphin zoom","Zoom de Dolphin"));
        QList<int> pixels;
        for(int i=0;i<=16;++i)pixels<<i;
        number(box,"padding",t("Extra height per row","Hauteur ajoutée par ligne"),pixels.mid(0,13));
        number(box,"radius",t("Corner radius","Rayon des coins"),pixels);
        toggle(box,"largeText",t("Larger interface text","Agrandir le texte de l’interface"));
        toggle(box,"updateBadge",t("Update badge on Design","Indicateur de mise à jour sur Design"),
               t("Uses existing checks only.","Utilise uniquement les vérifications déjà activées."));
    }
    void navigationOptions()
    {
        auto *box=section(t("Navigation and files","Navigation et fichiers"));
        startup(box);
        toggle(box,"singleClick",t("Always open with one click","Toujours ouvrir en un clic"),
               t("When off, follow KDE.","Sinon, utiliser le réglage de KDE."));
        toggle(box,"tabs",t("Pinned tabs and groups","Onglets épinglés et groupes"));
        toggle(box,"tabPeek",t("Tab previews","Aperçu des onglets"));
        toggle(box,"recents",t("Recent folders","Dossiers récents"));
        toggle(box,"navigationHistory",t("History on right-click","Historique au clic droit sur Précédent ou Suivant"));
        toggle(box,"swipe",t("Swipe through history","Balayage dans l’historique"));
        toggle(box,"search",t("Filtered search and batch actions","Recherche filtrée et actions groupées"));
        toggle(box,"trashSummary",t("Trash summary","Résumé de la corbeille"));
        box=section(t("Selection and right-click","Sélection et clic droit"));
        toggle(box,"selectionBubble",t("Show the selection bubble","Afficher la bulle de sélection"),{},true);
        if (value("selectionBubble").toBool()) {
            toggle(box,"clipboardFeedback",t("Show copy and cut feedback","Afficher « copié » ou « coupé »"),
                   t("Keep the name or count visible while navigating.",
                     "Le nom ou le nombre reste visible pendant la navigation."));
            toggle(box,"removalFeedback",t("Show deletion feedback for 3 seconds","Afficher les suppressions pendant 3 s"));
        }
        if (value("iconStyle")=="fluent")
            toggle(box,"quickActionColors",t("Color quick actions (Fluent)","Actions rapides en couleur (Fluent)"),
                   t("Applies to the right-click menu and the selection bubble.",
                     "Dans le menu du clic droit et la bulle de sélection."));
        toggle(box,"classicMenus",t("Classic KDE context menus","Menus contextuels classiques de KDE"),
               t("The classic menu can include KDE’s folder color picker.",
                 "Le menu classique peut afficher le sélecteur de couleurs de KDE."));
    }
    void previewOptions()
    {
        auto *box=section(t("Transfers","Transferts"));
        transfers(box,true);
        box=section(t("Previews and folders","Aperçus et dossiers"));
        toggle(box,"folderPreviews",t("Folder previews","Aperçu du contenu des dossiers"));
        toggle(box,"folderColors",t("Customize folders","Personnaliser les dossiers"));
        toggle(box,"pdf",t("Interactive PDF preview","Aperçu PDF interactif"));
        toggle(box,"images",t("Image inspector","Inspecteur d’images"));
        toggle(box,"durations",t("Video duration badges","Durée des vidéos"));
    }
    void toolbarOptions()
    {
        auto *box=section(t("Toolbar","Barre d’outils"));
        auto *basketMode=choose(box,"basketMode",t("File collection","Collecte de fichiers"),
               {t("Always visible","Toujours visible"),t("Automatic","Automatique"),t("Disabled","Désactivée")},
               {"always","auto","off"});
        const auto title=t("Collection shortcut","Raccourci de la collecte");
        auto *shortcut=new BasketShortcut::Editor(this,nullptr,"setting-basketShortcut",title,
            t("Reset collection shortcut","Rétablir le raccourci de la collecte"),
            t("Unavailable shortcut. Try another combination.","Raccourci indisponible. Essaie une autre combinaison."),
            [this](const QString &key){put("basketShortcut",key);});
        shortcut->setValue(value("basketShortcut").toString());
        shortcut->setFixedWidth(212);
        shortcut->setEnabled(basketMode->currentIndex()!=2);
        connect(basketMode,&QComboBox::currentIndexChanged,shortcut,[shortcut](int index){shortcut->setEnabled(index!=2);});
        setting(box,title)->addWidget(shortcut);
        toggle(box,"richTips",t("Detailed file tooltips","Infobulles enrichies"));
        toggle(box,"groupDownloads",t("Group Downloads by date","Grouper les téléchargements par date"));
        toggle(box,"organizer",t("Organize button","Bouton Organiser"));
        toggle(box,"unifiedHeader",t("Unified toolbar","Barre unifiée"));
        choose(box,"toolStyle",t("Button labels","Libellés des boutons"),
               {t("Automatic","Automatique"),t("Icons only","Icônes seules"),t("Icons and text","Icônes et texte")},
               {"auto","icons","full"});
        const QStringList ids{"new","cut","copy","paste","rename","trash","sort","view","design","preview",
                              "terminal","split","hidden"};
        const QStringList titles{t("New","Nouveau"),t("Cut","Couper"),t("Copy","Copier"),t("Paste","Coller"),
            t("Rename","Renommer"),t("Trash","Corbeille"),t("Sort","Trier"),t("View","Affichage"),"Design",
            t("Preview","Aperçu"),t("Terminal","Terminal"),t("Split view","Vue scindée"),t("Hidden files","Fichiers cachés")};
        auto *performance=section(t("Performance","Performances"));
        choose(performance,"performanceMode",t("Mode","Mode"),
               {t("Automatic","Automatique"),t("Maximum fluidity","Fluidité maximale"),t("Resource saver","Économie de ressources")},
               {"auto","fluid","economy"});
        QList<int> limits{16,24,32,48,64,80,96,112,128};
        const auto current=value("iconCacheMB").toInt();
        if (!limits.contains(current)) limits.append(current);
        number(performance,"iconCacheMB",t("Icon cache limit","Cache des icônes"),limits,t(" MB"," Mo"));
        toggle(performance,"localDiagnostics",t("Local diagnostics","Diagnostic local"));
        auto *commands=section(t("Commands","Commandes"));
        auto *actions=setting(commands,t("Choose and reorder actions","Choisir et réorganiser les actions"),
            t("Select a command, then move it up or down.","Sélectionne une commande pour la déplacer."));
        auto *list=new QListWidget;
        list->setObjectName("setting-tools");
        list->setAccessibleName(t("Toolbar commands","Commandes de la barre d’outils"));
        list->setFixedHeight(205);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        const auto enabled=value("tools").toArray();
        auto add=[&](const QString &id,bool checked) {
            const int index=ids.indexOf(id);
            if (index<0) return;
            auto *item=new QListWidgetItem(titles[index],list);
            item->setData(Qt::UserRole,id);
            item->setCheckState(checked?Qt::Checked:Qt::Unchecked);
        };
        for(auto id:enabled) add(id.toString(),true);
        for(const auto &id:ids) if (!enabled.contains(id))add(id,false);
        list->setCurrentRow(0);
        const auto store=[this,list] {
            QJsonArray next;
            for (int i=0;i<list->count();++i)
                if (list->item(i)->checkState()==Qt::Checked) next.append(list->item(i)->data(Qt::UserRole).toString());
            put("tools",next);
        };
        connect(list,&QListWidget::itemChanged,list,store);
        for (int step:{-1,1}) {
            auto *b=tool(step<0?t("Move up","Monter"):t("Move down","Descendre"),
                         step<0?"move-up":"move-down",step<0?"up":"down",[list,step,store]{
                int i=list->currentRow();
                if (i<0 || i+step<0 || i+step>=list->count())return;
                list->insertItem(i+step,list->takeItem(i));
                list->setCurrentRow(i+step);
                store();
                list->setFocus();
            });
            actions->addWidget(b);
        }
        actions->addWidget(tool(t("Restore default commands","Rétablir les commandes par défaut"),"reset-tools","refresh",
             [this,ids]{put("tools",QJsonArray::fromStringList(ids.mid(0,10)));redrawEditor();}));
        commands->addWidget(list);
        commands->addSpacing(10);
    }
    void customize()
    {
        auto *head=line(9);
        head->addWidget(text(t("Customize","Personnaliser"),"heading"),1);
        segments({t("Simple","Simple"),t("Advanced","Avancé")},int(advanced),"level-",
                 [this](int i){advanced=i==1;showPage(4,false);},head,false);
        panel->addLayout(head);
        if (!field("designError").isEmpty() || flag("olderKit")) {
            panel->addWidget(text(flag("olderKit")?t("Open the installed manager to edit your settings.",
                "Ouvre le gestionnaire installé pour personnaliser Dolphin."):field("designError"),"warning",true));
            editorBar->hide();
            return;
        }
        if (blocked() || broken())
            row("warn",t("Check installation","Vérifier l’installation"),field("error").section('\n',0,0),
                "diagnostic",[this]{showPage(3);});
        if (!advanced) {
            panel->addWidget(text(t("Theme","Thème"),"section"));
            swatches(false);
            panel->addWidget(text(t("Icon style","Style des icônes"),"section"));
            swatches(true);
            auto *box=section(t("Essentials","Au quotidien"));
            startup(box);
            transfers(box,false);
            effects(box,false);
        } else {
            segments({t("Display","Interface"),t("Navigation","Navigation"),t("Files","Fichiers"),
                      t("Toolbar","Barres"),t("Motion","Effets")},group,"group-",
                     [this](int i){group=i;showPage(4,false);},panel,true);
            switch(group) {
            case 0: appearanceOptions();break;
            case 1: navigationOptions();break;
            case 2: previewOptions();break;
            case 3: toolbarOptions();break;
            case 4: effects(section(t("Motion","Animations")),true);break;
            }
        }
        editorFooter();
    }
