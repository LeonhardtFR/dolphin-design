// Real radio buttons keep arrow-key navigation, focus and screen-reader state.
class DolphinStudioChoice final : public QRadioButton
{
public:
    DolphinStudioChoice(const QString &name, const QIcon &art, QWidget *parent, const QString &styleId = {})
        : QRadioButton(name, parent), iconStyle(styleId), hover(this, 135, [this](qreal) { update(); })
    {
        setIcon(art);
        setAccessibleName(name);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
    }

    QSize sizeHint() const override
    {
        if (!iconStyle.isEmpty())
            return {qMax(108,fontMetrics().horizontalAdvance(accessibleName())+24), 61 + fontMetrics().height() + comparisonHeight()};
        return {qMax(132, fontMetrics().horizontalAdvance(accessibleName()) + 24), 84 + fontMetrics().height()};
    }

    void refreshArtwork(bool light)
    {
        document = designArtwork("pdf",iconStyle,light);
        setIcon(designArtwork("folder",iconStyle,light));
        if (!examples.isEmpty()) setComparison(true,light);
        update();
    }

    void setComparison(bool expanded, bool light)
    {
        examples.clear();
        if (expanded) {
            for (const auto *key : {"docs","images","music","pc","usb","docx"})
                examples.append(designArtwork(key,iconStyle,light));
        }
        updateGeometry();
        update();
    }

    const QString iconStyle;

protected:
    bool hitButton(const QPoint &point) const override { return rect().contains(point); }
    void enterEvent(QEnterEvent *event) override
    {
        QRadioButton::enterEvent(event);
        hover.move(1.);
    }
    void leaveEvent(QEvent *event) override
    {
        QRadioButton::leaveEvent(event);
        hover.move(0.);
    }
    void paintEvent(QPaintEvent *) override
    {
        const auto colors = palette();
        const auto ink = colors.windowText().color();
        const auto surface = colors.window().color();
        const auto accent = designReadableAccent(colors.link().color(), surface, ink);
        const auto fill = dolphinMixColor(surface, isChecked() ? accent : ink,
            (isChecked() ? .14 : .035) + .055 * hover.value() + (isDown() ? .04 : 0.));
        const auto edge = dolphinMixColor(surface, ink, .14 + .18 * hover.value());
        const bool focus = hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(fill);
        p.setPen(QPen(isChecked() || focus ? accent : edge, focus ? 2.5 : isChecked() ? 1.5 : 1.));
        p.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 11, 11);
        const int offset = int(isDown()) - qRound(2 * hover.value());
        if (iconStyle.isEmpty()) {
            icon().paint(&p, QRect((width() - 48) / 2, 14 + offset, 48, 48));
        } else {
            icon().paint(&p, QRect(width()/2-32, 9+offset, 38, 38));
            document.paint(&p, QRect(width()/2+4, 15+offset, 29, 29));
        }
        if (isChecked()) {
            p.setPen(Qt::NoPen);
            p.setBrush(accent);
            const QPointF center(width() - 17, 17);
            p.drawEllipse(center, 8, 8);
            p.setPen(QPen(surface, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolyline(QPolygonF{center + QPointF(-3.5, 0), center + QPointF(-1, 2.5), center + QPointF(3.5, -2.5)});
        }
        auto f = font();
        f.setWeight(isChecked() ? QFont::DemiBold : QFont::Medium);
        p.setFont(f);
        p.setPen(ink);
        p.drawText(rect().adjusted(7, iconStyle.isEmpty()?62:45, -7, -10-comparisonHeight()), Qt::AlignCenter | Qt::TextSingleLine,
                   p.fontMetrics().elidedText(accessibleName(), Qt::ElideRight, width() - 14));
        if (!examples.isEmpty()) {
            const int top = height()-comparisonHeight();
            const int gap = qMin(53,(width()-12)/3);
            const int size = qMin(33,gap-4);
            p.setPen(edge);
            p.drawLine(13,top,width()-13,top);
            for (int i=0; i<examples.size(); ++i)
                examples.at(i).paint(&p,width()/2+(i%3-1)*gap-size/2,top+24+(i/3)*40-size/2,size,size);
        }
    }

private:
    int comparisonHeight() const { return examples.isEmpty() ? 0 : 92; }
    QList<QIcon> examples;
    QIcon document;
    DolphinTransition hover;
};

// Retain the checkbox keyboard and accessibility behavior. The full row toggles it.
// The theme's native drop-down subcontrol can add a second, square frame.
// Leave popup handling and accessibility to Qt and draw the glyph in the reserved space.
class DolphinDesignCombo final : public QComboBox
{
public:
    explicit DolphinDesignCombo(QWidget *parent) : QComboBox(parent)
    {
        setItemDelegate(new QStyledItemDelegate(this));
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QComboBox::paintEvent(event);
        QStyleOptionComboBox option;
        initStyleOption(&option);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(layoutDirection() == Qt::RightToLeft ? 18 : width() - 18, height() / 2.);
        if (option.state.testFlag(QStyle::State_On))
            p.scale(1., -1.);
        p.setPen(QPen(palette().buttonText().color(), 1.55, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{-4.5, -2}, {0, 2.5}, {4.5, -2}});
    }
};

// The startup folder belongs to the account, never to an imported or exported preset.
class DolphinDesignDialog final : public QDialog
{
public:
    explicit DolphinDesignDialog(QWidget *parent, QAction *hiddenAction) : QDialog(parent), hiddenFiles(hiddenAction)
    {
        setObjectName(QStringLiteral("DolphinDesignSettings"));
        setWindowTitle(label("Dolphin Design"));
        setWindowModality(Qt::WindowModal);
        setMinimumWidth(590);

        savedDocument = designDocument(designConfigPath("dolphin-design.json"));
        original = savedDocument && designValidPreset(*savedDocument) ? *savedDocument : designPreferences();
        originalScheme = activeDolphinTheme();
        profiles = original.value("profiles").toObject();
        auto *shell = new QVBoxLayout(this);
        shell->setContentsMargins(0,0,0,0);
        shell->setSpacing(0);
        auto *top = new QHBoxLayout;
        top->setContentsMargins(20,15,14,15);
        top->setSpacing(10);
        auto *brand = new QLabel(this);
        brand->setPixmap(designBrand().pixmap(QSize(38,34),devicePixelRatioF()));
        top->addWidget(brand);
        top->addWidget(heading("Dolphin Design",19));
        top->addStretch();
        search = new QLineEdit(this);
        search->setObjectName("DesignSearch");
        search->setPlaceholderText(label("Search settings…"));
        search->setAccessibleName(search->placeholderText());
        searchIcon=search->addAction(QIcon(),QLineEdit::LeadingPosition);
        connect(searchIcon,&QAction::triggered,this,[this]{ search->setFocus(); search->selectAll(); });
        search->setClearButtonEnabled(true);
        search->setMaximumWidth(294);
        auto *find = new QShortcut(QKeySequence::Find,this);
        connect(find,&QShortcut::activated,this,[this]{search->setFocus();search->selectAll();});
        top->addWidget(search,1);
        shell->addLayout(top);
        auto *body = new QHBoxLayout;
        body->setSpacing(0);
        body->setContentsMargins(0,0,14,0);
        nav = new QListWidget(this);
        nav->setObjectName("DesignPages");
        nav->setItemDelegate(pageDelegate = new StudioPageDelegate(nav));
        nav->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        nav->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        nav->setSpacing(0);
        nav->setAccessibleName(label("Settings"));
        body->addWidget(nav);
        auto *center = new QFrame(this);
        center->setObjectName("DesignCenter");
        auto *column = new QVBoxLayout(center);
        column->setContentsMargins(1,1,1,10);
        column->setSpacing(0);
        auto *head = new QHBoxLayout;
        head->setContentsMargins(22,15,20,9);
        head->setSpacing(3);
        pageTitle = heading({},22);
        head->addWidget(pageTitle,1);
        undo = small("DesignUndo","edit-undo","Undo");
        redo = small("DesignRedo","edit-redo","Redo");
        head->addWidget(undo);
        head->addWidget(redo);
        column->addLayout(head);
        pages = new QStackedWidget(center);
        column->addWidget(pages);
        body->addWidget(center,1);
        shell->addLayout(body,1);
        auto *general = page("General",StudioGlyph::Home);
        auto *look = page("Appearance",StudioGlyph::Palette);
        auto *customize = page("Customization",StudioGlyph::Sliders);
        auto *bar = page("Toolbar",StudioGlyph::Toolbar);
        auto *motion = page("Animations",StudioGlyph::Motion);
        auto *features = page("Features",StudioGlyph::Modules);
        auto *library = page("Profiles",StudioGlyph::Layers);
        auto *about = page("About",StudioGlyph::Info);
        auto *results = page(nullptr);
        hits = new QListWidget(this);
        hits->setObjectName("DesignResults");
        results->addWidget(hits);
        for (const auto &item : designToggles) toggle(item.key,label(item.title));
        toggle("unifiedHeader",label("Unified toolbar"));
        toggle("classicMenus",label("Classic KDE menus"));
        toggle("quickActionColors",label("Color quick actions (Fluent)"));
        toggle("selectionBubble",label("Show the selection bubble"));
        toggle("clipboardFeedback",label("Show copy and cut feedback"));
        toggle("removalFeedback",label("Show deletion feedback for 3 seconds"));
        toggle("singleClick",label("Always open files with one click"));
        toggle("largeText",label("Larger interface text"));
        toggle("navigationHistory",label("Right-click Back or Forward for history"));
        toggle("trashSummary",label("Trash summary and quick restore"));
        hiddenChoice = new DolphinFeatureSwitch(label("Show hidden files in this folder"),this);
        hiddenChoice->setObjectName("DesignHiddenFiles");
        hiddenChoice->setEnabled(hiddenFiles && hiddenFiles->isCheckable() && hiddenFiles->isEnabled());
        hiddenChoice->setChecked(hiddenFiles && hiddenFiles->isChecked());
        connect(hiddenChoice,&QCheckBox::toggled,this,[this]{edited();});
        toggle("tabPeek",label("Tab previews"));
        toggle("organizer",label("Show Organize in the toolbar"));
        toggle("groupDownloads",label("Group Downloads by date in icon view"));
        toggle("richTips",label("Detailed file tooltips"));
        toggle("localDiagnostics",label("Show local diagnostics"));
        toggle("transferPinned",label("Always show the transfer indicator"));
        toggle("transferAutoFold",label("Collapse after completion"));
        toggle("transferGraph",label("Transfer speed graph"));
        toggle("folderPreviews",label("Folder previews"));
        toggle("updateBadge",label("Show available updates on Design"));
        for (const auto &effect : designEffects) toggle(effect.key,label(effect.caption));
        hiddenChoice->setFixedHeight(qMax(42,fontMetrics().height()+18));
        hiddenChoice->setToolTip(hiddenChoice->accessibleName());
        hiddenChoice->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        for (auto *box : boxes) {
            box->setFixedHeight(qMax(42,fontMetrics().height()+18));
            box->setMinimumWidth(0);
            box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
            box->setToolTip(box->accessibleName());
        }
        general->addWidget(heading(label("On startup")));
        options = new QGridLayout;
        options->setSpacing(7);
        const auto option = [&](const char *key, const QString &name, const QIcon &icon) {
            auto *choice = new DolphinStudioChoice(name, icon, general->parentWidget());
            choice->setObjectName(QStringLiteral("DesignStart_") + key);
            options->addWidget(choice,0,options->count());
            connect(choice, &QRadioButton::clicked, this, [this, key] {
                if (QLatin1String(key) != "folder")
                    return setStartup(QString::fromLatin1(key));
                const auto initial = startupLocation.startsWith('/') ? startupLocation : QDir::homePath();
                const auto folder = QFileDialog::getExistingDirectory(this, label("Choose a folder"), initial,
                    QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
                setStartup(folder.isEmpty() ? startupLocation : folder);
            });
            connect(choice,&QRadioButton::clicked,this,[this]{ edited(); });
            return choice;
        };
        computer = option("computer", label("This PC"), {});
        home = option("home", label("Home"), {});
        native = option("dolphin", label("Follow Dolphin"), dolphinDeviceIcon("startup-settings", "preferences-system"));
        custom = option("folder", label("Choose a folder…"), dolphinDeviceIcon("startup-folder", "folder-open"));
        general->addLayout(options);
        documents = new QPushButton(label("Use Documents"),this);
        documents->setObjectName("DesignDocuments");
        const auto folder=QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        documents->setEnabled(QFileInfo(folder).isDir());
        connect(documents,&QPushButton::clicked,this,[this,folder]{ setStartup(folder);edited(); });
        destination = new DolphinElidedLabel(Qt::ElideMiddle, this);
        destination->setObjectName("DesignDestination");
        destination->setMinimumHeight(fontMetrics().height() + 2);
        auto *pathRow = new QHBoxLayout;
        pathRow->addWidget(destination,1);
        pathRow->addWidget(documents);
        general->addLayout(pathRow);

        auto *surface = panel(customize);
        const auto formFor = [](QWidget *host) {
            auto *form = new QGridLayout(host);
            form->setContentsMargins(15,10,15,10);
            form->setColumnStretch(1,1);
            form->setHorizontalSpacing(12);
            form->setVerticalSpacing(8);
            return form;
        };
        auto *form = formFor(surface);
        const auto row = [&](int index, StudioGlyph glyph, const QString &text, QWidget *control) {
            auto *symbol = new StudioSymbol(glyph,surface);
            form->addWidget(symbol, index, 0, Qt::AlignCenter);
            auto *caption = new QLabel(text, surface);
            caption->setWordWrap(true);
            caption->setBuddy(control);
            form->addWidget(caption, index, 1);
            form->addWidget(control, index, 2);
        };
        density = new DolphinDesignCombo(surface);
        density->setObjectName("DesignDensity");
        density->addItems({label("Automatic"), label("Compact"), label("Comfortable")});
        row(0, StudioGlyph::Density, label("Toolbar density"), density);
        const auto pixels = [&](int index, StudioGlyph icon, const QString &title, int maximum,
                                const char *id, const char *minus, const char *plus) {
            auto *editor = new QWidget(surface);
            auto *line = new QHBoxLayout(editor);
            line->setContentsMargins(0, 0, 0, 0);
            line->setSpacing(5);
            auto *value = new QSpinBox(editor);
            value->setObjectName(id);
            value->setRange(0, maximum);
            value->setSuffix(QStringLiteral(" px"));
            value->setButtonSymbols(QAbstractSpinBox::NoButtons);
            value->setAlignment(Qt::AlignCenter);
            value->setAccessibleName(title);
            const int height = qMax(36, fontMetrics().height() + 14);
            value->setFixedHeight(height);
            editor->setFocusProxy(value);
            const auto step = [&](const char *name, int delta) {
                auto *button = new QPushButton(delta < 0 ? QStringLiteral("−") : QStringLiteral("+"), editor);
                button->setObjectName(name);
                const auto caption = (delta < 0 ? label("Decrease %1") : label("Increase %1")).arg(title.toLower());
                button->setAccessibleName(caption);
                button->setToolTip(caption);
                button->setFixedSize(height,height);
                connect(button,&QPushButton::clicked,value,[value,delta]{ value->stepBy(delta); });
                const auto updateStep = [button, value, delta](int n) {
                    button->setEnabled(delta < 0 ? n > value->minimum() : n < value->maximum());
                };
                connect(value,&QSpinBox::valueChanged,button,updateStep);
                updateStep(value->value());
                line->addWidget(button);
            };
            step(minus, -1);
            line->addWidget(value, 1);
            step(plus, 1);
            row(index,icon,title,editor);
            return value;
        };
        padding = pixels(1,StudioGlyph::Height,label("Extra height per row"),12,
                         "DesignRowPadding","DesignDecrease","DesignIncrease");
        radius = pixels(2,StudioGlyph::Radius,label("Corner radius"),16,
                        "DesignRadius","DesignRadiusDecrease","DesignRadiusIncrease");
        customize->addWidget(boxes["largeText"]);
        customize->addStretch();
        general->addWidget(heading(label("Navigation"),16));
        surface = panel(general);
        form = formFor(surface);
        fileSize = new DolphinDesignCombo(surface);
        fileSize->setObjectName("DesignFileSize");
        fileSize->addItems({label("Automatic (KB, MB, GB, TB)"), label("Always in KB")});
        fileSize->setAccessibleName(label("File sizes"));
        fileSize->setToolTip(label("Details view. Automatic uses decimal units. Always in KB rounds up to the next 1,024 bytes."));
        if (!dolphinItemStyleObserved) {
            fileSize->setEnabled(false);
            fileSize->setToolTip(label("This Dolphin build uses native file rendering."));
        }
        row(0, StudioGlyph::Size, label("File sizes"), fileSize);

        auto *clicks = switchGroup(general);
        const auto addOption = [&](const char *key,const char *help) {
            clicks->addWidget(boxes[key]);
            auto *description=note(label(help));
            description->setContentsMargins(10,0,10,7);
            clicks->addWidget(description);
        };
        addOption("singleClick","When off, use the KDE click preference.");
        addOption("unifiedHeader","Always on in Onyx. Optional in other themes.");
        general->addStretch();
        motion->setSpacing(6);
        for (const auto &fx : designEffects) boxes[fx.key]->setFixedHeight(qMax(37,fontMetrics().height()+13));
        motion->addWidget(boxes["animations"]);
        surface = panel(motion);
        form = formFor(surface);
        speed = new DolphinDesignCombo(surface);
        speed->setObjectName("DesignMotionSpeed");
        speed->addItems({label("Fast"), label("Balanced"), label("Smooth"), label("Slow motion ×3")});
        row(0, StudioGlyph::Speed, label("Animation speed"), speed);

        feedback = note({});
        motion->addWidget(feedback);
        // All rows share the same switch edge, duration column and playback column.
        // Reserve four digits even when disabled, including KDE's longest 1440 ms transition.
        auto *effects = new QGridLayout(panel(motion));
        effects->setContentsMargins(5,5,10,5);
        effects->setColumnStretch(0,1);
        effects->setVerticalSpacing(2);
        effects->setHorizontalSpacing(7);
        int effectRow = 0;
        for (const auto &fx : designEffects) {
            auto *play = small(QByteArray("DesignTest_")+fx.key,"media-playback-start","Test effect");
            play->setAccessibleName(label("Test effect")+" · "+label(fx.caption));
            play->setToolTip(play->accessibleName());
            auto *duration = times[fx.key] = new QLabel(this);
            duration->setObjectName(QStringLiteral("DesignTime_")+fx.key);
            duration->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            duration->setMinimumWidth(duration->fontMetrics().horizontalAdvance(QStringLiteral("8888 ms")));
            effects->addWidget(boxes[fx.key],effectRow,0);
            effects->addWidget(duration,effectRow,1);
            effects->addWidget(trials[fx.key]=play,effectRow,2,Qt::AlignCenter);
            connect(play,&QPushButton::clicked,this,[this,fx]{testEffect(fx);});
            ++effectRow;
        }
        motion->addStretch();
        hero = new DesignScene(artwork,0,true,this);
        hero->setObjectName("DesignHero");
        look->addWidget(hero);
        connect(hero,&QPushButton::clicked,this,[this]{nav->setCurrentRow(2);});
        look->setSpacing(10);
        look->addWidget(heading(label("Theme"),16));
        samples = new QGridLayout;
        samples->setSpacing(10);
        for (int i=0;i<4;++i) {
            auto *sample = scenes[i] = new DesignScene(artwork,i,false,this);
            sample->setObjectName("DesignTheme_"+QString::fromLatin1(studioSchemes[i].id));
            samples->addWidget(sample,0,i);
            connect(sample,&QPushButton::clicked,this,[this,i] {
                scheme = studioSchemes[i].id;
                edited();
            });
        }
        look->addLayout(samples);
        auto *iconHeading = heading(label("Icon style"),16);
        iconHeading->setWordWrap(true);
        auto *styleHeader = new QHBoxLayout;
        auto *compare = new QPushButton(label("Compare icons"),this);
        compare->setObjectName("DesignCompareIcons");
        compare->setCheckable(true);
        compare->setIcon(QIcon::fromTheme("go-down-symbolic"));
        resetIcons = small("DesignResetIcons","edit-undo-symbolic","Reset icons");
        styleHeader->addWidget(iconHeading,1);
        styleHeader->addWidget(compare);
        styleHeader->addWidget(resetIcons);
        look->addLayout(styleHeader);
        auto *styles = new QHBoxLayout;
        styles->setSpacing(8);
        const QStringList styleNames{label("Fluent"),label("Minimal"),label("Classic")};
        for (int i=0; i<studioIconStyles.size(); ++i) {
            const auto &id = studioIconStyles.at(i);
            auto *choice = new DolphinStudioChoice(styleNames.at(i),{},look->parentWidget(),id);
            choice->setObjectName("DesignIcon_"+id);
            iconChoices.append(choice);
            styles->addWidget(choice,1);
            connect(choice,&QRadioButton::clicked,this,[this]{ edited(); });
        }
        iconHeading->setBuddy(iconChoices.first());
        look->addLayout(styles);
        connect(compare,&QPushButton::toggled,this,[this,compare](bool expanded) {
            compare->setIcon(QIcon::fromTheme(expanded?"go-up-symbolic":"go-down-symbolic"));
            const bool light = palette().window().color().lightnessF()>.5;
            for (auto *choice : iconChoices)
                choice->setComparison(expanded,light);
            // Let the scroll area lay out the taller samples before revealing them.
            if (expanded) QTimer::singleShot(0,this,[this,compare]{
                if (!compare->isChecked() || !compare->isVisible()) return;
                auto *area=static_cast<QScrollArea *>(pages->widget(1));
                area->widget()->layout()->activate();
                // Scroll the complete section into view, including the last
                // row of examples and the two controls below the cards.
                QTimer::singleShot(0,area,[area,compare]{
                    if (!compare->isChecked() || !compare->isVisible()) return;
                    const int y=compare->mapTo(area->widget(),QPoint()).y();
                    area->verticalScrollBar()->setValue(qMax(0,y-10));
                });
                for (auto *choice : iconChoices) DolphinReveal::play(choice,DolphinReveal::Studio,145);
            });
        });
        connect(resetIcons,&QPushButton::clicked,this,[this] {
            {
                QScopedValueRollback guard(loading,true);
                iconChoices.first()->setChecked(true);
                gridSize->setValue(0);
                boxes["folderPreviews"]->setChecked(true);
            }
            edited();
        });

        auto *iconPanel = panel(look);
        auto *iconRows = new QGridLayout(iconPanel);
        iconRows->setContentsMargins(15,10,15,4);
        iconRows->setColumnStretch(0,1);
        iconRows->setHorizontalSpacing(12);
        iconRows->setVerticalSpacing(4);
        auto *gridCaption = new QLabel(label("Grid icon size"),iconPanel);
        gridCaption->setWordWrap(true);
        gridSize = new QSlider(Qt::Horizontal,iconPanel);
        gridSize->setObjectName("DesignGridIconSize");
        gridSize->setAccessibleName(gridCaption->text());
        gridSize->setRange(0,studioIconSizes.size()-1);
        gridSize->setPageStep(1);
        // Update the readout during a drag, then resize the real view and record one undo step.
        gridSize->setTracking(false);
        gridCaption->setBuddy(gridSize);
        auto *readout = new QLabel(iconPanel);
        readout->setObjectName("DesignGridSizeValue");
        readout->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        const auto displaySize = [this,readout](int step) {
            const int size = studioIconSizes.at(step);
            const auto text = size ? QString::number(size)+" px" : label("Automatic");
            readout->setText(text);
            gridSize->setAccessibleDescription(text);
        };
        displaySize(0);
        connect(gridSize,&QSlider::sliderMoved,this,displaySize);
        connect(gridSize,&QSlider::valueChanged,this,[this,displaySize](int step){displaySize(step);edited();});
        iconRows->addWidget(gridCaption,0,0);
        iconRows->addWidget(readout,0,1);
        iconRows->addWidget(gridSize,1,0,1,2);
        iconRows->addWidget(boxes["folderPreviews"],2,0,1,2);

        auto *colors = panel(look);
        auto *line = accentLayout = new QBoxLayout(QBoxLayout::LeftToRight,colors);
        line->setContentsMargins(14,11,14,11);
        line->setSpacing(9);
        accentTitle=heading(label("Accent color"),15);
        line->addWidget(accentTitle);
        accent = new QPushButton(colors);
        accent->setObjectName("DesignAccent");
        accent->setToolTip(label("Custom color…"));
        line->addStretch();
        paletteRow = new QHBoxLayout;
        paletteRow->setSpacing(9);
        line->addLayout(paletteRow);
        reset = small("DesignThemeAccent","edit-undo-symbolic","Use theme color");
        paletteRow->addWidget(accent);
        for (const auto &[title,hex] : std::array<std::pair<const char *,const char *>,5>{{
                {"Sky","#76bcff"},{"Iris","#b3a5ff"},{"Mint","#66d8bf"},{"Rose","#ff9ead"},{"Honey","#ffca78"}}}) {
            auto *b = new QPushButton(colors);
            b->setFixedSize(28,28);
            b->setObjectName(QStringLiteral("DesignColor_")+title);
            b->setToolTip(label(title));
            b->setAccessibleName(label(title));
            b->setCheckable(true);
            b->setStyleSheet(QStringLiteral("QPushButton{background:%1;border-radius:14px;border:none;padding:0;min-height:0;color:#172131;font-weight:bold;}QPushButton:hover,QPushButton:focus{border:2px solid palette(window-text);}").arg(hex));
            connect(b,&QPushButton::clicked,this,[this,hex]{updateAccent(QColor(hex));edited();});
            swatches.insert(hex,b);
            paletteRow->addWidget(b);
        }
        paletteRow->addWidget(reset);
        connect(reset, &QPushButton::clicked, this, [this] { updateAccent({});edited(); });
        connect(accent, &QPushButton::clicked, this, [this] {
            auto result = QColorDialog::getColor(tint.isValid() ? tint : palette().link().color(), this,
                label("Accent color"), QColorDialog::DontUseNativeDialog);
            if (result.isValid())
                updateAccent(result);
            edited();
        });

        look->addStretch();
        toolbarPage(bar);
        features->addWidget(heading(label("Selection and right-click"),16));
        auto *selection=switchGroup(features);
        for (const auto &id : {"selectionBubble","clipboardFeedback","removalFeedback","quickActionColors","classicMenus"})
            selection->addWidget(boxes[id]);
        features->addWidget(heading(label("Navigation and files"),16));
        auto *navigation=switchGroup(features);
        for (const auto &id : {"tabs","tabPeek","recents","navigationHistory","search","swipe","trashSummary","groupDownloads"}) {
            navigation->addWidget(boxes[id]);
            if (QLatin1String(id)=="navigationHistory") navigation->addWidget(hiddenChoice);
        }
        features->addWidget(heading(label("Previews and effects"),16));
        auto *previews=switchGroup(features);
        for (const auto &id : {"pdf","images","durations","folderColors","richTips"})
            previews->addWidget(boxes[id]);
        features->addWidget(heading(label("Performance"),16));
        auto *performance=switchGroup(features);
        auto *modes=new QFormLayout;
        performanceMode=new DolphinDesignCombo(this);
        performanceMode->setObjectName("DesignPerformanceMode");
        performanceMode->addItems({label("Automatic"), label("Maximum fluidity"), label("Resource saver")});
        modes->addRow(label("Performance mode"),performanceMode);
        iconCache=new QSpinBox(this);
        iconCache->setObjectName("DesignIconCache");
        iconCache->setRange(16,128);
        iconCache->setSuffix(label(" MB"));
        iconCache->setSingleStep(8);
        connect(iconCache,&QSpinBox::valueChanged,this,[this]{edited();});
        modes->addRow(label("Icon cache limit"),iconCache);
        performance->addLayout(modes);
        performance->addWidget(boxes["localDiagnostics"]);
        features->addWidget(note(label("Resource saver limits the icon cache to 24 MB and reduces animation. Diagnostics stay on this computer.")));
        features->addWidget(note(label("Reopen Dolphin to apply all feature changes.")));
        features->addStretch();
        profilePage(library);
        const auto kit = studioKit();
        library->addWidget(heading(label("Import and export"),16));
        auto *load = action(library, "DesignImport", "document-open", label("Import…"),
                            label("Review a profile before applying it."));
        auto *save = action(library, "DesignExport", "document-save-as", label("Export…"),
                            label("Save your appearance and features without personal paths."));
        library->addSpacing(10);
        library->addWidget(heading(label("Restore")));
        auto *defaults = action(library, "DesignDefaults", "edit-undo", label("Defaults"),
                                label("Reset these settings and start on This PC."));
        if (QFileInfo::exists(kit + "/installer.py")) {
            auto *safe = action(library, "DesignNative", "system-reboot-symbolic", label("Switch to native Dolphin"),
                                label("Turn off Dolphin Design without uninstalling it."));
            connect(safe, &QPushButton::clicked, this, [this] { nativeMode(); });
        }
        library->addStretch();


        auto *identity=new QHBoxLayout(panel(about));
        identity->setContentsMargins(14,16,16,16);
        identity->setSpacing(16);
        auto *logo=new QLabel(this);
        logo->setPixmap(designBrand().pixmap(QSize(62,58),devicePixelRatioF()));
        identity->addWidget(logo);
        auto *details=new QVBoxLayout;
        details->addWidget(heading("Dolphin Design " DOLPHIN_DESIGN_VERSION,18));
        details->addWidget(note(label("Settings are saved for this account. Manage updates and backups in Dolphin Design.")));
        identity->addLayout(details,1);
        about->addWidget(boxes["updateBadge"]);
        auto *manage = action(about,"DesignManager","system-software-update",label("Open manager"),label("Updates and backups"));
        manage->setEnabled(QFileInfo::exists(kit+"/installer.py"));
        connect(manage,&QPushButton::clicked,this,[this,kit] {
            auto env = QProcessEnvironment::systemEnvironment();
            for (auto key : {"LD_PRELOAD","DOLPHIN_DESIGN_TERMINAL","DOLPHIN_DESIGN_TRANSLATIONS"}) env.remove(key);
            QProcess manager;
            manager.setProcessEnvironment(env);
            manager.setProgram("python3");
            manager.setArguments({"-B",kit+"/installer.py"});
            if (!manager.startDetached()) reportError();
        });
        about->addStretch();
        auto *foot = new QHBoxLayout;
        foot->setContentsMargins(21,12,14,12);
        peek = new QPushButton(label("View window"),this);
        peek->setObjectName("DesignPeek");
        foot->addWidget(peek);
        foot->addStretch();
        status = note({});
        foot->addWidget(status);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,this);
        buttons->setObjectName("DesignActions");
        ok = buttons->button(QDialogButtonBox::Ok);
        ok->setText(label("Save"));
        ok->setIcon({});
        buttons->button(QDialogButtonBox::Cancel)->setIcon({});
        foot->addWidget(buttons);
        shell->addLayout(foot);
        for (auto *b : findChildren<QPushButton *>()) {
            b->setAutoDefault(false);
            b->setDefault(false);
            b->setCursor(Qt::PointingHandCursor);
        }
        for (auto *box : boxes)
            connect(box,&QCheckBox::toggled,this,[this,box](bool on){
                if (!loading && box==boxes["unifiedHeader"]) optionalBar=on;
                edited();
            });
        for (auto *control : findChildren<QComboBox *>())
            connect(control,&QComboBox::currentIndexChanged,this,[this]{edited();});
        for (auto *n : {radius,padding})
            connect(n,&QSpinBox::valueChanged,this,[this]{edited();});
        connect(buttons,&QDialogButtonBox::accepted,this,[this]{saveSettings();});
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(peek,&QPushButton::clicked,this,[this]{previewWindow();});
        connect(nav,&QListWidget::itemClicked,this,[this](QListWidgetItem *i){
            if (pages->currentIndex()==nav->count()) navigate(nav->row(i));
        });
        connect(nav,&QListWidget::currentRowChanged,this,[this](int page){navigate(page);});
        connect(undo,&QPushButton::clicked,this,[this]{this->step(true);});
        connect(redo,&QPushButton::clicked,this,[this]{this->step(false);});
        connect(search,&QLineEdit::textChanged,this,[this]{findOptions();});
        connect(search,&QLineEdit::returnPressed,this,[this]{jump(hits->currentItem());});
        connect(hits,&QListWidget::itemClicked,this,[this](auto *hit){jump(hit);});
        connect(hits,&QListWidget::itemActivated,this,[this](auto *hit){jump(hit);});
        connect(defaults, &QPushButton::clicked, this, [this] {
            auto values = designDefaults();
            values["scheme"] = studioSchemes[0].id;
            restore(values);
            setStartup("computer");
            edited();
            nav->setCurrentRow(0);
        });
        connect(save, &QPushButton::clicked, this, [this] {
            auto path = QFileDialog::getSaveFileName(this, label("Export design preferences"),
                QStringLiteral("dolphin-design.json"), QStringLiteral("JSON (*.json)"));
            if (path.isEmpty())
                return;
            if (!designWriteJson(path, values()))
                reportError();
        });
        connect(load, &QPushButton::clicked, this, [this] {
            const auto path = QFileDialog::getOpenFileName(this, label("Import design preferences"),
                QString(), QStringLiteral("JSON (*.json)"));
            if (path.isEmpty())
                return;
            const auto preset = designReadJson(path);
            if (designValidPreset(preset)) {
                restore(preset); edited();
                nav->setCurrentRow(0);
            } else
                QMessageBox::warning(this, windowTitle(), label("Invalid or incompatible Dolphin Design preset."));
        });

        original.remove("scheme");
        restore(original);
        setStartup(original.value("startupLocation").toString());
        nav->setCurrentRow(1);
        nav->setFocus();
        loading=false;
        initial=previous=snapshot();
        updateUi();
        resize(QSize(954,690).boundedTo(parent->screen()->availableGeometry().size()-QSize(36,76)));
    }

    ~DolphinDesignDialog() override
    {
        if (!settled && !QCoreApplication::closingDown()) revert();
    }
private:
    QPointer<QAction> hiddenFiles;
    QCheckBox *hiddenChoice;
    QHash<QString, QCheckBox *> boxes;
    QColor tint;
    DolphinStudioChoice *computer, *home, *native, *custom;
    QList<DolphinStudioChoice *> iconChoices;
    QPushButton *resetIcons, *documents;
    QSlider *gridSize;
    DolphinElidedLabel *destination;
    QString startupLocation;
    QComboBox *density;
    QComboBox *fileSize;
    QComboBox *speed;
    QSpinBox *padding;
    QPushButton *accent;
    QPushButton *reset;


    QGridLayout *options, *samples;
    QBoxLayout *accentLayout;
    QHBoxLayout *paletteRow;
    QLabel *accentTitle;
    int cardColumns = 0;
    QStackedWidget *pages;
    QListWidget *nav,*hits,*tools,*names;
    StudioPageDelegate *pageDelegate;
    QAction *searchIcon;
    QLineEdit *search,*nameEdit;
    QComboBox *basketChoice, *performanceMode;
    BasketShortcut::Editor *basketShortcut;
    QSpinBox *iconCache;
    QComboBox *toolStyle;
    QComboBox *transferPosition;
    QSlider *transferTransparency;
    QSpinBox *radius;
    QPushButton *undo,*redo,*peek,*ok;
    QLabel *pageTitle,*status,*feedback,*profileStatus;
    StudioArtwork artwork;
    DesignScene *hero,*scenes[4];
    QHash<QString,QPushButton *> swatches,trials;
    QHash<QString,QLabel *> times;
    QList<QPointer<QWidget>> targets;
    QString scheme,originalScheme;
    QJsonObject original,initial,previous,profiles;
    std::optional<QJsonObject> savedDocument;
    QList<QJsonObject> past,future;
    bool loading=true, settled=false, optionalBar=false;
    QPushButton *small(QByteArray id,const char *icon,const char *title)
    {
        auto *button = new QPushButton(QIcon::fromTheme(icon),{},this);
        button->setObjectName(QString::fromLatin1(id));
        button->setAccessibleName(label(title));
        button->setToolTip(label(title));
        button->setFixedSize(32,32);
        return button;
    }
    QVBoxLayout *page(const char *name,StudioGlyph icon = StudioGlyph::Search)
    {
        auto *scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto *widget = new QWidget;
        widget->setObjectName("DesignPaper");
        auto *stack = new QVBoxLayout(widget);
        stack->setContentsMargins(22,6,22,10);
        stack->setSpacing(10);
        scroll->setWidget(widget);
        pages->addWidget(scroll);
        if (name) {
            auto *item=new QListWidgetItem(label(name),nav);
            item->setData(Qt::UserRole,int(icon));
            item->setData(Qt::AccessibleTextRole,label(name));
            item->setToolTip(label(name));
            item->setSizeHint(QSize(0,qMax(48,nav->fontMetrics().height()+18)));
        }
        return stack;
    }
    QLabel *heading(const QString &title, int size = 17)
    {
        auto *label = new QLabel(title, this);
        auto font = label->font();
        font.setPixelSize(qMax(size, label->fontMetrics().height()));
        font.setWeight(QFont::DemiBold);
        label->setFont(font);
        label->setMinimumWidth(0);
        return label;
    }

    QLabel *note(const QString &text)
    {
        auto *message = new QLabel(text, this);
        message->setObjectName("DesignNote");
        message->setWordWrap(true);
        return message;
    }

    QFrame *panel(QVBoxLayout *layout)
    {
        auto *frame = new QFrame;
        frame->setObjectName("DesignPanel");
        layout->addWidget(frame);
        return frame;
    }

    QVBoxLayout *switchGroup(QVBoxLayout *layout)
    {
        auto *rows=new QVBoxLayout(panel(layout));
        rows->setContentsMargins(5,4,5,4);
        rows->setSpacing(0);
        return rows;
    }

    QPushButton *action(QVBoxLayout *page, const char *name, const char *icon, const QString &text,
                        const QString &description)
    {
        auto *frame = panel(page);
        auto *layout = new QHBoxLayout(frame);
        layout->setContentsMargins(14, 11, 14, 11);
        layout->setSpacing(20);
        auto *button = new QPushButton(QIcon::fromTheme(QString::fromLatin1(icon)), text, frame);
        button->setObjectName(QString::fromLatin1(name));
        button->setAutoDefault(false);
        button->setMinimumWidth(155);
        layout->addWidget(note(description), 1);
        layout->addWidget(button);
        return button;
    }

    QCheckBox *toggle(const char *id, const QString &text)
    {
        auto *box = new DolphinFeatureSwitch(text, this);
        const auto key = QString::fromLatin1(id);
        box->setObjectName(QStringLiteral("Design_") + key);
        boxes.insert(key, box);
        return box;
    }

    void setStartup(const QString &value)
    {
        const bool folder = value.startsWith('/');
        startupLocation = folder || value == "home" || value == "dolphin" ? value : QStringLiteral("computer");
        auto *selected = folder ? custom : value == "home" ? home : value == "dolphin" ? native : computer;
        selected->setChecked(true);
        const auto description = folder ? value
            : selected == home ? label("Open your personal folder.")
            : selected == native ? label("Use Dolphin’s startup folder or restore its previous tabs.")
            : label("Show drives and network locations.");
        destination->setWordWrap(!folder);
        destination->setText(description);
        destination->setToolTip(folder ? value : QString());
        custom->setToolTip(folder ? value : label("Choose a folder"));
        for (auto *choice : {computer,home,native,custom})
            choice->setAccessibleDescription(choice == selected ? description : QString());
    }

    void updateAccent(QColor color)
    {
        tint = color;
        QPixmap swatch(QSize(16,16)*devicePixelRatioF());
        swatch.setDevicePixelRatio(devicePixelRatioF());
        reset->setEnabled(color.isValid());
        swatch.fill(Qt::transparent);
        QPainter painter(&swatch);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color.isValid() ? color : palette().link().color());
        painter.drawEllipse(QRectF(1, 1, 14, 14));
        painter.end();
        accent->setIcon(QIcon(swatch));
        accent->setText(color.isValid() ? color.name().toUpper() : label("Theme accent"));
    }

#include "dolphin-studio-controls.h"
    void reportError()
    {
        QMessageBox::warning(this, windowTitle(), label("Could not save these preferences."));
    }
    void nativeMode()
    {
        const auto kit = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
            + QStringLiteral("/dolphin-design-kit/installer.py");
        if (!QFileInfo::exists(kit)) {
            QMessageBox::information(this, windowTitle(), label("This preview is already separate from your Dolphin profile."));
            return;
        }
        if (QMessageBox::question(this, windowTitle(),
                label("Restore native settings and open a new Dolphin window? Existing windows remain open. Use Re-enable Dolphin Design in the applications menu to switch back."))
            != QMessageBox::Yes)
            return;
        auto *process = new QProcess(this);
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("DOLPHIN_DESIGN_TERMINAL"), QStringLiteral("1"));
        process->setProcessEnvironment(env);
        connect(process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                setEnabled(true);
                reportError();
            }
        });
        connect(process, &QProcess::finished, this, [this, process](int code, QProcess::ExitStatus status) {
            setEnabled(true);
            if (code || status != QProcess::NormalExit) {
                QMessageBox::warning(this, windowTitle(), QString::fromUtf8(process->readAllStandardError()));
                return;
            }
            if (QFileInfo::exists(designConfigPath("dolphin-design-safe-mode")))
                QProcess::startDetached(QStringLiteral("/usr/bin/dolphin"), {QStringLiteral("--new-window")});
            reject();
        });
        setEnabled(false);
        process->start(QStringLiteral("python3"), {kit, QStringLiteral("safe")});
    }
};
