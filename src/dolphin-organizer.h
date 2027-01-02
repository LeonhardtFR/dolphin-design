// SPDX-License-Identifier: GPL-2.0-or-later
#include "dolphin-organize-plan.h"

class DolphinOrganizer final : public QDialog
{
    Organize::Snapshot folder;
    Organize::Plan current;
    Organize::Result last;
    QList<Organize::Rule> rules, defaults;
    QLabel *heading, *subtitle, *summary, *note, *category, *step;
    QSet<QString> detected;
    QString folderName;
    bool allSelected=false;
    QTreeWidget *list;
    QPushButton *back,*all,*action;
    QComboBox *policy;
    enum Stage { Reading, Types, Preview, Writing, Done, Restored } stage=Reading;

    // Only the list's presentation is custom. Check state, item identity,
    // keyboard focus and the edit button stay accessible via Qt.
    enum Role { Detail=Qt::UserRole+1, Formats };
    class Rows final : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;
        // Preview rows reuse native elision and never resolve MIME types
        // or read files. Only visible rows ask for a bundled icon.
        void paint(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const override
        {
            auto cell=opt;
            const bool rtl=cell.direction==Qt::RightToLeft;
            cell.rect=cell.rect.adjusted(rtl?0:26,0,rtl?-26:0,0);
            QStyledItemDelegate::paint(p,cell,index);
            auto glyph=QStyle::visualRect(opt.direction,opt.rect,
                QRect(opt.rect.left()+4,opt.rect.center().y()-10,20,20));
            if (index.column()==0) {
                auto icon=designFileIcon(index.data().toString());
                if (icon.isNull()) icon=QIcon::fromTheme("text-x-generic");
                icon.paint(p,glyph,Qt::AlignCenter,opt.state.testFlag(QStyle::State_Enabled)?QIcon::Normal:QIcon::Disabled);
            } else if (opt.state.testFlag(QStyle::State_Enabled)) {
                p->save();
                p->setRenderHint(QPainter::Antialiasing);
                p->translate(glyph.center());
                if (rtl) p->scale(-1.,1.);
                const auto ink=dolphinMixColor(opt.palette.window().color(),opt.palette.windowText().color(),.58);
                p->setPen(QPen(ink,1.45,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                p->drawLine(-6,0,6,0);
                p->drawPolyline(QPolygonF{{2,-4},{6,0},{2,4}});
                p->restore();
            }
        }
        // The entire row toggles once on click, including the painted check.
        bool editorEvent(QEvent *,QAbstractItemModel *,const QStyleOptionViewItem &,const QModelIndex &) override
        { return false; }
    };
    class Contents final : public QTreeWidget
    {
    public:
        using QTreeWidget::QTreeWidget;
        void drawRow(QPainter *p,const QStyleOptionViewItem &opt,const QModelIndex &index) const override
        {
            const auto paper=palette().window().color(), ink=palette().windowText().color();
            const auto accent=designReadableAccent(palette().link().color(),paper,ink);
            const bool focus=hasFocus() && currentIndex().row()==index.row();
            const bool hover=opt.state.testFlag(QStyle::State_MouseOver);
            const auto r=opt.rect.adjusted(1,3,-1,-3);
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            if (!isHeaderHidden()) {
                // Both columns use Dolphin's native text elision and tooltips.
                QTreeWidget::drawRow(p,opt,index);
                if (focus) {
                    p->setBrush(Qt::NoBrush);
                    p->setPen(QPen(accent,1.));
                    p->drawRoundedRect(r,6,6);
                }
                p->restore();
                return;
            }
            const bool on=index.data(Qt::CheckStateRole).toInt()==Qt::Checked;
            const auto surface=dolphinMixColor(paper,ink,on?.048:.018);
            const auto fill=hover?dolphinMixColor(surface,accent,.085):surface;
            p->setPen(QPen(focus?accent:dolphinMixColor(paper,ink,hover?.21:.105),1.));
            p->setBrush(fill);
            p->drawRoundedRect(r,11,11);
            const int y=r.center().y();
            // The layout is mirrored with the tree's column order in RTL.
            const auto place=[&](int x,int w,int h) {
                return QStyle::visualRect(layoutDirection(),r,QRect(r.left()+x,y-h/2,w,h));
            };
            auto check=place(14,17,17);
            p->setPen(QPen(on?accent:dolphinMixColor(paper,ink,.50),1.2));
            p->setBrush(on?accent:fill);
            p->drawRoundedRect(check,5,5);
            if (on) {
                p->save();
                p->translate(check.center());
                p->setPen(QPen(QColor(designLuminance(accent)>.18?Qt::black:Qt::white),1.9,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                p->drawPolyline(QPolygonF{{-4.,0.},{-1.,3.},{4.5,-3.}});
                p->restore();
            }
            if (!on) p->setOpacity(.63);
            qvariant_cast<QIcon>(index.data(Qt::DecorationRole)).paint(p,place(44,34,34));
            auto title=font();
            title.setWeight(QFont::DemiBold);
            auto caption=font();
            if (caption.pointSizeF()>9) caption.setPointSizeF(caption.pointSizeF()-1);
            const QFontMetrics tf(title), cf(caption);
            const int lines=tf.height()+cf.height()+2;
            const auto fmt=index.data(Formats).toStringList();
            int right=r.width()-columnWidth(1)-8;
            auto tag=caption;
            tag.setWeight(QFont::DemiBold);
            if (tag.pointSizeF()>8) tag.setPointSizeF(tag.pointSizeF()-1);
            const QFontMetrics fm(tag);
            p->setFont(tag);
            const int limit=right-qMax(230,90+cf.horizontalAdvance(index.data(Detail).toString())+14);
            int used=0, shown=0;
            for (const auto &suffix:fmt) {
                const int w=fm.horizontalAdvance(suffix)+16;
                if (used+w>limit) break;
                used+=w+5;
                ++shown;
            }
            for (int i=shown-1;i>=0;--i) {
                const int w=fm.horizontalAdvance(fmt[i])+16;
                right-=w;
                const auto badge=place(right,w,fm.height()+8);
                p->setPen(Qt::NoPen);
                p->setBrush(dolphinMixColor(fill,ink,.075));
                p->drawRoundedRect(badge,6,6);
                p->setPen(dolphinMixColor(fill,ink,.78));
                p->drawText(badge,Qt::AlignCenter|Qt::TextSingleLine,fmt[i]);
                right-=5;
            }
            const int nameWidth=qMax(0,right-96);
            const auto text=place(90,nameWidth,lines);
            const auto flags=Qt::AlignLeading|Qt::AlignVCenter|Qt::TextSingleLine;
            p->setFont(title);
            p->setPen(ink);
            p->drawText(text.adjusted(0,0,0,-cf.height()-2),flags,tf.elidedText(index.data().toString(),Qt::ElideMiddle,nameWidth));
            p->setFont(caption);
            p->setPen(dolphinMixColor(fill,ink,.74));
            p->drawText(text.adjusted(0,tf.height()+2,0,0),flags,cf.elidedText(index.data(Detail).toString(),Qt::ElideRight,nameWidth));
            p->restore();
        }
        QSize sizeHint() const override
        {
            const int rows=qMin(topLevelItemCount(),isHeaderHidden()?8:9);
            const int head=isHeaderHidden()?0:header()->sizeHint().height();
            return {480,head+(rows ? rows*sizeHintForRow(0) : 0)+frameWidth()*2+4};
        }
        QSize minimumSizeHint() const override
        {
            return {150,(isHeaderHidden()?0:header()->sizeHint().height())+
                        (topLevelItemCount()?sizeHintForRow(0):0)+4};
        }
    };
    class PrimaryButton final : public QPushButton
    {
    public:
        using QPushButton::QPushButton;
        QSize sizeHint() const override
        {
            return {qMax(125,fontMetrics().horizontalAdvance(text())+52),qMax(36,fontMetrics().height()+16)};
        }
        void paintEvent(QPaintEvent *) override
        {
            const auto paper=palette().window().color(), ink=palette().windowText().color();
            const auto accent=designReadableAccent(palette().link().color(),paper,ink);
            auto fill=isEnabled()?accent:dolphinMixColor(paper,ink,.09);
            if (isEnabled() && (isDown() || underMouse()))
                fill=dolphinMixColor(fill,ink,isDown()?.19:.10);
            const auto textColor=isEnabled() ? QColor(designLuminance(fill)>.18?Qt::black:Qt::white)
                                             : dolphinMixColor(paper,ink,.58);
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(fill);
            p.drawRoundedRect(rect().adjusted(1,1,-1,-1),8,8);
            p.setPen(textColor);
            const bool advance=property("advance").toBool();
            p.drawText(rect().adjusted(0,0,advance?-15:0,0),Qt::AlignCenter|Qt::TextSingleLine|Qt::TextHideMnemonic,text());
            if (advance) {
                p.save();
                p.translate(width()-18,height()/2.);
                p.setPen(QPen(textColor,1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                p.drawPolyline(QPolygonF{{-2,-4},{2,0},{-2,4}});
                p.restore();
            }
            if (hasFocus()) {
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(rect().adjusted(4,4,-4,-4),5,5);
            }
        }
    };

    static void emphasize(QWidget *widget)
    {
        auto font=widget->font();
        font.setWeight(QFont::DemiBold);
        widget->setFont(font);
    }
    void secondary(QLabel *widget)
    {
        auto colors=widget->palette();
        colors.setColor(QPalette::WindowText,dolphinMixColor(palette().window().color(),palette().windowText().color(),.74));
        widget->setPalette(colors);
        auto font=widget->font();
        if (font.pointSizeF()>9) font.setPointSizeF(font.pointSizeF()-1);
        widget->setFont(font);
    }
    void fit()
    {
        list->setVisible(list->topLevelItemCount()>0);
        list->updateGeometry();
        layout()->activate();
        const int room=screen()->availableGeometry().height()*.9;
        const int needed=layout()->totalHeightForWidth(width());
        resize(width(),qMin(room,needed>0?needed:layout()->sizeHint().height()));
    }
    static QString countText(qsizetype count)
    {
        return count==1?label("1 file"):label("%1 files").arg(count);
    }

    // Union can suppress an auto-raised button icon in a tree editor.
    // Keep the native button's input, focus and accessibility semantics.
    class RuleButton final : public QToolButton
    {
    public:
        using QToolButton::QToolButton;
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            const auto ink=palette().windowText().color();
            auto fill=ink;
            fill.setAlpha(isDown()?42:underMouse()||hasFocus()?26:0);
            p.translate(QRectF(rect()).center()+QPointF(isRightToLeft()?4.:-4.,0.));
            p.setPen(hasFocus()?QPen(palette().link().color(),1.):QPen(Qt::NoPen));
            p.setBrush(fill);
            p.drawRoundedRect(QRectF(-15,-15,30,30),8,8);
            p.setPen(QPen(dolphinMixColor(palette().window().color(),ink,underMouse()?1.:.77),1.55,
                          Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPolygon(QPolygonF{{-7,7},{-6,3},{4,-7},{7,-4},{-3,6}});
            p.drawLine(1,-4,4,-1);
        }
    };

    void rule(const char *caption,const char *icon,const QString &extensions)
    {
        const auto text=label(caption);
        rules.append({text,text,QString::fromLatin1(icon),extensions.split(' ',Qt::SkipEmptyParts),!extensions.isEmpty()});
    }
    template<typename Work,typename Finished>
    void background(Work work,Finished completed)
    {
        using T=decltype(work());
        auto *watcher=new QFutureWatcher<T>(this);
        QPromise<T> job;
        connect(watcher,&QFutureWatcher<T>::finished,this,[watcher,completed]{
            watcher->deleteLater();
            completed(watcher->result());
        });
        watcher->setFuture(job.future());
        QThreadPool::globalInstance()->start([job=std::move(job),work]() mutable {
            job.start();
            job.addResult(work());
            job.finish();
        });
    }
    static QString amount(int n,qint64 bytes)
    {
        const auto size = QLocale().formattedDataSize(bytes,1,QLocale::DataSizeSIFormat);
        return n==1 ? label("1 file · %1").arg(size) : label("%1 files · %2").arg(n).arg(size);
    }
    void showNote(const QString &value)
    {
        note->setVisible(!value.isEmpty());
        note->setText(value);
    }
    void controls(Stage next)
    {
        stage=next;
        const bool loading=stage==Reading || stage==Writing;
        list->setEnabled(!loading);
        action->setProperty("advance",stage==Types);
        step->setVisible(stage==Types || stage==Preview);
        if (stage==Types || stage==Preview) step->setText(label("Step %1 of 2").arg(stage==Types?1:2));
        action->setEnabled(!loading);
        back->setEnabled(!loading);
        policy->setVisible(stage==Preview && current.conflicts>0);
        all->setVisible(stage==Types && !folder.files.isEmpty());
        category->setVisible(stage==Types && !folder.files.isEmpty());
        if (!loading) back->setText(label(stage==Preview?"Back":"Close"));
        if (loading) action->setText(label("Working…"));
    }
    void rulesView()
    {
        const QSignalBlocker block(list);
        list->clear();
        controls(Types);
        heading->setText(label("Organize files"));
        subtitle->setText(folderName+" · "+countText(folder.files.size()));
        list->setHeaderHidden(true);
        list->setColumnCount(2);
        list->header()->setSectionResizeMode(0,QHeaderView::Stretch);
        list->header()->setSectionResizeMode(1,QHeaderView::Fixed);
        list->setColumnWidth(1,50);
        list->viewport()->setCursor(Qt::PointingHandCursor);
        list->setAccessibleName(label("Destination folders"));
        current=Organize::plan(folder,rules,false,false);
        for (int i=0;i<rules.size();++i) {
            if (!current.count[i]) continue;
            const auto &r=rules[i];
            auto *item=new QTreeWidgetItem(list);
            const auto detail=(r.name==r.category?QString():r.category+" · ")+amount(current.count[i],current.sizes[i]);
            QStringList formats;
            for (const auto &ext:r.suffixes) {
                if (detected.contains(ext)) formats<<ext.toUpper();
                if (formats.size()>=3) break;
            }
            item->setText(0,r.name);
            item->setData(0,Detail,detail);
            item->setData(0,Formats,formats);
            item->setData(0,Qt::AccessibleTextRole,r.name+" · "+detail);
            static const std::array<QColor,8> colors{{QColor("#37b99c"),QColor("#6da8f4"),QColor("#f0a74c"),QColor("#df7d9d"),
                                                      QColor("#a786ed"),QColor("#6eacc7"),QColor("#8b9ae3"),QColor("#abb3bf")}};
            item->setIcon(0,designFolderIcon(designIconStyle()=="fluent"?colors.at(i):QColor(),r.icon));
            item->setData(0,Qt::UserRole,i);
            item->setToolTip(0,Qt::convertFromPlainText(r.category+" · "+r.suffixes.join(", ")));
            item->setSizeHint(0,QSize(0,qMax(62,fontMetrics().height()*2+24)));
            item->setCheckState(0,r.enabled?Qt::Checked:Qt::Unchecked);
            auto *button=new RuleButton(list);
            button->setObjectName("DolphinOrganizeRule");
            button->setAutoRaise(true);
            button->setAccessibleName(label("Change rule")+" · "+r.name);
            button->setToolTip(Qt::convertFromPlainText(button->accessibleName()+"  (F2)"));
            button->setCursor(Qt::PointingHandCursor);
            list->setItemWidget(item,1,button);
            connect(button,&QToolButton::clicked,this,[this,i]{editRule(i);});
        }
        list->setCurrentItem(list->topLevelItem(0),0);
        action->setText(label("Preview moves"));
        action->setVisible(!folder.files.isEmpty());
        step->setVisible(!folder.files.isEmpty());
        updateSummary();
        fit();
        DolphinReveal::play(list,DolphinReveal::Filters,120);
    }
    void updateSummary()
    {
        // Toggling a category only touches the counters, even in a large folder.
        current.active=0;
        current.total=0;
        current.blocked.clear();
        bool selected=true;
        for (int i=0;i<rules.size();++i) {
            if (!current.count[i]) continue;
            const auto &r=rules[i];
            if (!r.enabled) {selected=false;continue;}
            if (!Organize::available(folder,r.name)) {current.blocked=r.name;continue;}
            current.active+=current.count[i];
            current.total+=current.sizes[i];
        }
        summary->setText(current.active?amount(current.active,current.total):label("No files selected"));
        all->setText(label(selected?"Deselect all":"Select all"));
        action->setEnabled(current.active>0 && current.blocked.isEmpty());
        allSelected=selected;
        summary->setVisible(folder.valid && !folder.files.isEmpty());
        showNote(!folder.valid?label("This folder is unavailable."):folder.files.isEmpty()?label("No files to organize")+" · "+label("Subfolders stay in place."):
                 !current.blocked.isEmpty()?label("Choose a different destination for %1.").arg(current.blocked):
                 label("Subfolders stay in place."));
    }
    void editRule(int i)
    {
        auto *dialog=new QDialog(this);
        dialog->setWindowTitle(label("Change rule")+" · "+rules[i].category);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        const auto paper=palette().window().color(), ink=palette().windowText().color();
        dialog->setStyleSheet(QString("QLineEdit {background:%1; border:1px solid %2; border-radius:8px; padding:8px;} "
            "QLineEdit:focus {border-color:%3;}").arg(dolphinMixColor(paper,ink,.055).name(),
            dolphinMixColor(paper,ink,.19).name(),palette().link().color().name()));
        auto *form=new QFormLayout(dialog);
        form->setContentsMargins(18,16,18,16);
        form->setSpacing(10);
        form->setRowWrapPolicy(QFormLayout::WrapAllRows);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        auto *caption=new QLabel(rules[i].category+" · "+countText(current.count[i]),dialog);
        emphasize(caption);
        form->addRow(caption);
        auto *title=new QLineEdit(rules[i].name,dialog);
        title->setMaxLength(70);
        title->setObjectName("DolphinRuleName");
        title->setMinimumWidth(210);
        form->addRow(label("Destination folder"),title);
        auto *ext=new QLineEdit(rules[i].suffixes.join(", "),dialog);
        // Comma-space separators can be longer than the original user input.
        ext->setMaxLength(qMax(180,int(ext->text().size())));
        ext->setObjectName("DolphinRuleExtensions");
        if (i<rules.size()-1) form->addRow(label("Extensions"),ext);
        else ext->hide();
        auto *help=new QLabel(dialog);
        help->setText((i==rules.size()-1?QString():
            label("Separate extensions with commas. Each extension belongs to a single rule.")+" ")+
            label("Rule applies to this operation only."));
        help->setWordWrap(true);
        secondary(help);
        form->addRow(help);
        auto *error=new QLabel(dialog);
        error->setWordWrap(true);
        error->hide();
        form->addRow(error);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel|QDialogButtonBox::Reset,dialog);
        auto *reset=buttons->button(QDialogButtonBox::Reset);
        reset->setText(label("Reset rule"));
        reset->setAutoDefault(false);
        buttons->button(QDialogButtonBox::Ok)->setText(label("Apply"));
        form->addRow(buttons);
        connect(reset,&QPushButton::clicked,dialog,[this,i,title,ext,error]{
            title->setText(defaults[i].name);
            ext->setText(defaults[i].suffixes.join(", "));
            error->hide();
            title->setFocus();
        });
        connect(buttons,&QDialogButtonBox::rejected,dialog,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,dialog,[this,i,title,ext,dialog,error]{
            const auto name=title->text().trimmed();
            const auto pieces=ext->text().toLower().split(QRegularExpression("[,;\\s]+"),Qt::SkipEmptyParts);
            QStringList suffixes;
            static const QRegularExpression valid("^[a-z0-9][a-z0-9_+-]*$");
            for (auto part:pieces) {
                if (part.startsWith('.')) part.remove(0,1);
                if (valid.match(part).hasMatch()) suffixes.append(part);
            }
            if (!Organize::available(folder,name)) {
                error->setText(!Organize::safe(name)?label("A folder name must not contain a slash or start with a dot."):
                               label("A file already uses this name. Choose another folder name."));
                error->show();
                title->setFocus();
                return;
            }
            if (i<rules.size()-1 && (suffixes.isEmpty() || suffixes.size()!=pieces.size())) {
                error->setText(label("Enter a valid folder name and extensions."));error->show();return;
            }
            suffixes.removeDuplicates();
            for(auto &rule:rules)
                for(const auto &part:suffixes) rule.suffixes.removeAll(part);
            rules[i].name=name;
            rules[i].enabled=true;
            rules[i].suffixes=suffixes;
            dialog->accept();
            rulesView();
        });
        title->setFocus();
        title->selectAll();
        dialog->resize(qMin(width(),456),dialog->sizeHint().height());
        dialog->open();
    }
    int previewRevision=0;
    void preview()
    {
        controls(Reading);
        background([s=folder,r=rules,skip=policy->currentIndex()==1]{
            return Organize::plan(s,r,skip,true);
        },[this](const Organize::Plan &plan){
            current=plan;
            controls(Preview);
            list->viewport()->unsetCursor();
            list->setAccessibleName(label("Check destinations"));
            heading->setText(label("Check destinations"));
            action->setText(label("Move files"));
            // The second half of a double click must never confirm a move.
            action->setEnabled(false);
            QTimer::singleShot(QApplication::doubleClickInterval(),this,[this,revision=++previewRevision]{
                if (revision==previewRevision && stage==Preview)
                    action->setEnabled(current.active>0 && current.blocked.isEmpty());
            });
            summary->setText(amount(plan.active,plan.total));
            showNote(!plan.blocked.isEmpty()?label("Choose a different destination for %1.").arg(plan.blocked):
                     plan.conflicts==1 ? label("1 name conflict") : plan.conflicts ? label("%1 name conflicts").arg(plan.conflicts) : label("Review the destinations before moving files."));
            QSignalBlocker block(list);
            list->clear();
            list->setColumnCount(2);
            list->setHeaderLabels({label("File"),label("Destination")});
            list->setHeaderHidden(false);
            list->header()->setSectionResizeMode(0,QHeaderView::Stretch);
            list->header()->setSectionResizeMode(1,QHeaderView::Stretch);
            for (const auto &m:plan.moves) {
                const auto dest=m.skip?label("Leave in place"):m.directory+'/'+m.destination;
                auto *item=new QTreeWidgetItem(list,{m.original.name,dest});
                item->setToolTip(0,Qt::convertFromPlainText(m.original.name));
                item->setToolTip(1,Qt::convertFromPlainText(dest));
                item->setSizeHint(0,{0,qMax(38,fontMetrics().height()+14)});
                if (m.skip) item->setDisabled(true);
                if (m.destination!=m.original.name) item->setForeground(1,palette().link());
            }
            fit();
            back->setFocus(Qt::OtherFocusReason);
            DolphinReveal::play(list,DolphinReveal::Filters,130);
        });
    }
    void apply(bool undo)
    {
        controls(Writing);
        showNote(label("Working…"));
        background([s=folder,m=undo?last.completed:current.moves,undo,dirs=last.created]{
            return Organize::execute(s,m,undo,dirs);
        },[this,undo](const Organize::Result &result){
            last=result;
            controls(undo?Restored:Done);
            action->setVisible(!undo && !last.completed.isEmpty());
            action->setText(label("Undo moves"));
            const auto completed=last.completed.size();
            // The same button changes from Move to Undo. A quick second click
            // must not immediately reverse a successful operation.
            if (!undo && completed) {
                action->setEnabled(false);
                QTimer::singleShot(QApplication::doubleClickInterval(),this,[this]{
                    if (stage==Done) action->setEnabled(true);
                });
            }
            const auto moved=undo ? (!completed?label("No files were restored."):
                completed==1 ? label("1 file restored") : label("%1 files restored").arg(completed)) :
                !completed ? label("No files were moved.") :
                completed==1 ? label("1 file moved") : label("%1 files moved").arg(completed);
            const auto unchanged = last.failed+(undo?0:current.moves.size()-current.active);
            heading->setText(moved);
            subtitle->setText(folderName);
            summary->setText(!unchanged ? QString() :
                unchanged==1 ? label("1 unchanged") : label("%1 unchanged").arg(unchanged));
            showNote(last.failed ? (undo?label("Some files could not be restored. Check the destination folders."):
                     label("Some files could not be moved. No existing files were replaced.")):
                     !undo && completed ? label("You can undo the moves until you close this window.") : QString());
            list->clear();
            if (undo) list->setHeaderLabels({label("File"),label("Original locations")});
            for (const auto &m:last.completed) {
                const auto dest=m.directory+'/'+m.destination;
                const auto from=undo?dest:m.original.name, to=undo?m.original.name:dest;
                auto *item=new QTreeWidgetItem(list,{from,to});
                item->setSizeHint(0,{0,qMax(38,fontMetrics().height()+14)});
                item->setToolTip(0,Qt::convertFromPlainText(from));
                item->setToolTip(1,Qt::convertFromPlainText(to));
            }
            fit();
            back->setFocus(Qt::OtherFocusReason);
        });
    }
public:
    DolphinOrganizer(QWidget *parent, const QString &path):QDialog(parent)
    {
        setObjectName("DolphinOrganizer");
        folderName=QFileInfo(path).fileName();
        setWindowTitle(label("Organize")+" — "+folderName);
        setAttribute(Qt::WA_DeleteOnClose);
        resize(QSize(548,210).boundedTo(parent->screen()->availableGeometry().size()*.9));
        rule("Pictures","image","jpg jpeg png svg webp avif gif heic tiff bmp");
        rule("Documents","list","pdf doc docx odt rtf md txt pptx xlsx ods csv odp");
        rule("Archives","archive","zip 7z tar gz rar bz2 xz tgz zst");
        rule("Videos","video","mp4 mov mkv webm avi m4v");
        rule("Music","music","mp3 wav flac m4a ogg opus");
        rule("Installers","cube","appimage desktop deb rpm run flatpakref exe");
        rule("Code","list","js ts py css html json sh xml c cpp");
        rule("Other files","folder",{});
        defaults=rules;
        const auto paper=palette().window().color(), ink=palette().windowText().color();
        const auto accent=designReadableAccent(palette().link().color(),paper,ink);
        const auto border=dolphinMixColor(paper,ink,.12).name();
        auto *box=new QVBoxLayout(this);
        box->setContentsMargins(0,0,0,0);
        box->setSpacing(0);
        auto *header=new QWidget(this);
        header->setObjectName("DolphinOrganizeHeader");
        auto *top=new QHBoxLayout(header);
        top->setContentsMargins(22,20,22,10);
        top->setSpacing(11);
        auto *logo=new QLabel(header);
        logo->setFixedSize(44,44);
        logo->setAlignment(Qt::AlignCenter);
        logo->setStyleSheet(QString("background:%1; border-radius:11px;").arg(dolphinMixColor(paper,accent,.15).name()));
        logo->setPixmap(designArtwork("organize","symbols",designLightIcons()).pixmap({22,22},devicePixelRatioF()));
        top->addWidget(logo);
        auto *intro=new QVBoxLayout;
        intro->setSpacing(2);
        heading=new QLabel(label("Reading folder…"),header);
        auto font=heading->font();
        font.setPointSizeF(qMax(13.,font.pointSizeF()+3));
        font.setWeight(QFont::DemiBold);
        heading->setFont(font);
        intro->addWidget(heading);
        subtitle=new DolphinElidedLabel(Qt::ElideMiddle,header);
        subtitle->setText(folderName);
        subtitle->setToolTip(Qt::convertFromPlainText(path));
        secondary(subtitle);
        intro->addWidget(subtitle);
        top->addLayout(intro,1);
        step=new QLabel(header);
        secondary(step);
        step->setStyleSheet(QString("background:%1; color:%2; border-radius:9px; padding:5px 10px;")
                            .arg(dolphinMixColor(paper,ink,.065).name(),dolphinMixColor(paper,ink,.82).name()));
        top->addWidget(step,0,Qt::AlignVCenter);
        box->addWidget(header);
        auto *tools=new QHBoxLayout;
        tools->setContentsMargins(22,5,17,3);
        category=new QLabel(label("Destination folders"),this);
        secondary(category);
        emphasize(category);
        tools->addWidget(category,1);
        all=new QPushButton(this);
        all->setFlat(true);
        all->setCursor(Qt::PointingHandCursor);
        all->setAutoDefault(false);
        all->setStyleSheet(QString("QPushButton {color:%1; background:transparent; border:none; padding:5px; border-radius:6px;}"
                                   "QPushButton:hover, QPushButton:focus {background:%2;}")
                           .arg(accent.name(),dolphinMixColor(paper,accent,.12).name()));
        tools->addWidget(all);
        box->addLayout(tools);
        auto *body=new QHBoxLayout;
        body->setContentsMargins(20,0,20,0);
        list=new Contents(this);
        list->setObjectName("DolphinOrganizeList");
        list->setItemDelegate(new Rows(list));
        list->setMouseTracking(true);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list->setColumnCount(2);
        list->setFrameShape(QFrame::NoFrame);
        list->installEventFilter(this);
        list->setRootIsDecorated(false);
        list->setSelectionMode(QAbstractItemView::NoSelection);
        list->setHeaderHidden(true);
        list->header()->setStretchLastSection(false);
        list->setTextElideMode(Qt::ElideMiddle);
        list->setIconSize({30,30});
        list->setUniformRowHeights(true);
        body->addWidget(list);
        box->addLayout(body,1);
        auto *hint=new QHBoxLayout;
        hint->setContentsMargins(22,8,22,15);
        note=new QLabel(this);
        note->setTextFormat(Qt::PlainText);
        note->setWordWrap(true);
        secondary(note);
        note->setObjectName("DolphinOrganizeNote");
        hint->addWidget(note,1);
        policy=new QComboBox(this);
        policy->setObjectName("DolphinOrganizeConflict");
        policy->setAccessibleName(label("Name conflicts"));
        policy->addItems({label("Keep both"),label("Skip conflicts")});
        hint->addWidget(policy);
        box->addLayout(hint);
        auto *footer=new QWidget(this);
        footer->setObjectName("DolphinOrganizeFooter");
        footer->setStyleSheet(QString("QWidget#DolphinOrganizeFooter {border-top:1px solid %1; background:%2;}")
                              .arg(border,dolphinMixColor(paper,ink,.035).name()));
        auto *bottom=new QHBoxLayout(footer);
        bottom->setContentsMargins(22,14,22,14);
        bottom->setSpacing(8);
        summary=new DolphinElidedLabel(Qt::ElideRight,footer);
        emphasize(summary);
        bottom->addWidget(summary,1);
        back=new QPushButton(label("Close"),footer);
        back->setObjectName("DolphinOrganizeBack");
        back->setMinimumWidth(84);
        back->setStyleSheet(QString("QPushButton {border:none; background:%1; border-radius:8px; padding:0 12px;} "
                                    "QPushButton:hover, QPushButton:focus {background:%2;}").arg(
                                    dolphinMixColor(paper,ink,.065).name(),dolphinMixColor(paper,ink,.135).name()));
        action=new PrimaryButton(label("Preview moves"),footer);
        emphasize(action);
        action->setObjectName("DolphinOrganizeNext");
        for (auto *button:{back,action}) {
            button->setMinimumHeight(36);
            button->setCursor(Qt::PointingHandCursor);
            button->setAutoDefault(false);
            bottom->addWidget(button);
        }
        box->addWidget(footer);
        connect(back,&QPushButton::clicked,this,[this]{if(stage==Preview) rulesView(); else reject();});
        connect(policy,&QComboBox::currentIndexChanged,this,[this]{if(stage==Preview)preview();});
        connect(list,&QTreeWidget::itemChanged,this,[this](QTreeWidgetItem *item,int){
            if (stage!=Types) return;
            rules[item->data(0,Qt::UserRole).toInt()].enabled=item->checkState(0)==Qt::Checked;
            updateSummary();
        });
        connect(list,&QTreeWidget::itemClicked,this,[this](QTreeWidgetItem *item,int column){
            if (stage==Types && column==0)
                item->setCheckState(0,item->checkState(0)==Qt::Checked?Qt::Unchecked:Qt::Checked);
        });
        connect(all,&QPushButton::clicked,this,[this]{
            if (stage!=Types) return;
            const bool select=!allSelected;
            const QSignalBlocker block(list);
            for (int row=0;row<list->topLevelItemCount();++row) {
                auto *item=list->topLevelItem(row);
                rules[item->data(0,Qt::UserRole).toInt()].enabled=select;
                item->setCheckState(0,select?Qt::Checked:Qt::Unchecked);
            }
            updateSummary();
        });
        connect(action,&QPushButton::clicked,this,[this]{
            if (stage==Types) preview();
            else if(stage==Preview && current.active && current.blocked.isEmpty()) apply(false);
            else if(stage==Done) apply(true);
        });
        controls(Reading);
        background([path]{
            const auto snapshot=Organize::read(path);
            QSet<QString> suffixes;
            for (const auto &f:snapshot.files) suffixes.insert(QFileInfo(f.name).suffix().toLower());
            return std::make_pair(snapshot,suffixes);
        },[this](const auto &data){
            folder=data.first;
            detected=data.second;
            rulesView();
        });
    }
    bool eventFilter(QObject *watched,QEvent *event) override
    {
        if (watched==list && stage==Types && event->type()==QEvent::KeyPress) {
            const auto *key=static_cast<QKeyEvent *>(event);
            if (key->key()==Qt::Key_F2 && key->modifiers()==Qt::NoModifier) {
                if (auto *item=list->currentItem(); item && !key->isAutoRepeat())
                    editRule(item->data(0,Qt::UserRole).toInt());
                return true;
            }
            if (key->modifiers()==Qt::NoModifier && (key->key()==Qt::Key_Space || key->key()==Qt::Key_Return)) {
                if (auto *item=list->currentItem(); item && !key->isAutoRepeat())
                    item->setCheckState(0,item->checkState(0)==Qt::Checked?Qt::Unchecked:Qt::Checked);
                return true;
            }
        }
        return QDialog::eventFilter(watched,event);
    }
    void reject() override { if (stage!=Writing) QDialog::reject(); }
};
