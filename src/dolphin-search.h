// The native view remains responsible for file operations and their permissions.
// If this Dolphin build cannot mirror the entire selection, keep its own search.
struct DolphinSearchApi {
    using Location = QUrl (*)(const void *);
    using Items = KFileItemList (*)(const void *);
    using Action = void (*)(void *);
    using Select = void (*)(void *, const QList<QUrl> &);
    using Current = void (*)(void *, const QUrl &);
    const Location url = symbol<Location>("_ZNK11DolphinView3urlEv");
    const Items items = symbol<Items>("_ZNK11DolphinView5itemsEv");
    const Items selected = symbol<Items>("_ZNK11DolphinView13selectedItemsEv");
    const Action clear = symbol<Action>("_ZN11DolphinView14clearSelectionEv");
    const Select select = symbol<Select>("_ZN11DolphinView18markUrlsAsSelectedERK5QListI4QUrlE");
    const Current current = symbol<Current>("_ZN11DolphinView16markUrlAsCurrentERK4QUrl");
    const Action apply = symbol<Action>("_ZN11DolphinView15updateViewStateEv");
    const Action notify = symbol<Action>("_ZN11DolphinView26emitSelectionChangedSignalEv");

    bool available() const
    {
        return url && items && selected && clear && select && current && apply &&
               symbol<void *>("_ZNK11DolphinView8isActiveEv");
    }

    bool mirror(QWidget *view, const QList<QUrl> &urls) const
    {
        const QSet<QUrl> wanted(urls.cbegin(), urls.cend());
        const auto matches = [&] {
            const auto actual = selected(view);
            if (actual.size() != urls.size() || wanted.size() != urls.size())
                return false;
            QSet<QUrl> found;
            found.reserve(actual.size());
            for (const auto &file : actual)
                found.insert(file.url());
            return found == wanted;
        };
        if (matches())
            return true;
        clear(view);
        select(view, urls);
        current(view, urls.isEmpty() ? QUrl() : urls.first());
        if (!urls.isEmpty())
            apply(view);
        const bool ok = matches();
        if (!ok) {
            // A file disappeared while the result list was being refreshed.
            // Never run an operation on a subset or leave deferred selections.
            clear(view);
            select(view, {});
            current(view, {});
        }
        return ok;
    }
};

class DolphinSearchResults : public QAbstractListModel
{
public:
    explicit DolphinSearchResults(QObject *parent) : QAbstractListModel(parent) {}
    enum { ParentPath = Qt::UserRole + 1, Size, Url, Directory, DisplayPath, Query };

    int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : visible.size();
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid() || index.row() >= visible.size())
            return {};
        const auto &item = items.at(visible.at(index.row()));
        switch (role) {
        case Qt::DisplayRole: return item.name();
        case Query: return query;
        case Qt::DecorationRole: {
            const QString name = item.iconName();
            return designItemIcon(item,name);
        }
        case Qt::ToolTipRole: return item.url().toDisplayString(QUrl::PreferLocalFile);
        case ParentPath: return item.url().adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash)
                                .toDisplayString(QUrl::PreferLocalFile);
        case DisplayPath: {
            const auto parent = item.url().adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
            if (!base.isLocalFile() || !parent.isLocalFile())
                return parent.toDisplayString(QUrl::PreferLocalFile);
            const QDir root(base.toLocalFile());
            const auto relative = root.relativeFilePath(parent.toLocalFile());
            const auto parentLabel = root.absolutePath() == QDir::homePath() ? label("Home")
                                     : root.dirName().isEmpty() ? root.path() : root.dirName();
            if (relative == QLatin1String("."))
                return parentLabel;
            if (relative == QLatin1String("..") || relative.startsWith(QLatin1String("../")))
                return parent.toLocalFile();
            auto path = relative;
            path.replace(QLatin1Char('/'), label(" › "));
            return parentLabel + label(" › ") + path;
        }
        case Size: {
            const auto bytes=item.entry().numberValue(KIO::UDSEntry::UDS_SIZE,-1);
            return item.isDir() || bytes<0 ? QVariant() : QVariant(detailsSizeText(bytes));
        }
        case Url: return item.url();
        case Directory: return item.isDir();
        default: return {};
        }
    }

    static QString normalized(const QString &text)
    {
        static const QRegularExpression marks(QStringLiteral("\\p{M}"));
        return text.normalized(QString::NormalizationForm_D).toCaseFolded().remove(marks);
    }

    void setItems(KFileItemList next, int type, int period, int size, bool local,
                  const QSet<QUrl> *matching, DolphinDuplicates::Candidates *candidates)
    {
        beginResetModel();
        items = std::move(next);
        visible.clear();
        visible.reserve(items.size());
        const auto now = QDateTime::currentDateTime();
        const auto cutoff = period == 3 ? now.date().startOfDay() :
            period == 4 ? now.date().addDays(1 - now.date().dayOfWeek()).startOfDay() :
            now.addDays(period == 1 ? -7 : -30);
        const auto needle = local ? normalized(query.trimmed()) : QString();
        for (int i = 0; i < items.size(); ++i) {
            const auto &item = items.at(i);
            if (matching && !matching->contains(item.url()))
                continue;
            if (!needle.isEmpty() && !normalized(item.name()).contains(needle))
                continue;
            if (type == 1 && !item.isDir())
                continue;
            if (type >= 2) {
                if (item.isDir())
                    continue;
                const QString extension = QFileInfo(item.name()).suffix().toLower();
                auto cached = types.constFind(extension);
                if (cached == types.cend()) {
                    const auto mime = QMimeDatabase().mimeTypeForFile(item.name(), QMimeDatabase::MatchExtension);
                    const auto name = mime.name();
                    const int group = name.startsWith(QLatin1String("image/")) ? 2 :
                        name.startsWith(QLatin1String("video/")) ? 3 : name.startsWith(QLatin1String("audio/")) ? 4 :
                        mime.inherits(QStringLiteral("application/pdf")) ? 5 : 6;
                    cached = types.insert(extension, group);
                }
                static const QSet<QString> archives{"zip", "7z", "rar", "tar", "gz", "bz2", "xz",
                                                        "tgz", "tbz2", "txz", "zst", "lzma", "cab", "arj"};
                if (type == 7 ? !archives.contains(extension) : *cached != type)
                    continue;
            }
            if (period && (item.time(KFileItem::ModificationTime) < cutoff ||
                           (period >= 3 && item.time(KFileItem::ModificationTime) >= now.date().addDays(1).startOfDay())))
                continue;
            if (size && (item.isDir() || (size == 1 && item.size() >= 1'000'000) ||
                         (size == 2 && item.size() < 1'000'000) ||
                         (size == 3 && item.size() < 100 * 1'000'000) ||
                         (size == 4 && item.size() <= 10 * 1'000'000) ||
                         (size == 5 && item.size() <= 1'000'000'000)))
                continue;
            if (candidates) {
                if (item.url().isLocalFile() && item.isFile() && !item.isLink() && item.size() > 0)
                    (*candidates)[item.size()].append(item.url());
            } else {
                visible.append(i);
            }
        }
        // Only collapse repeated paths when the *visible* results share the
        // actual URL. Equal display names need not refer to the same folder.
        commonParent.clear();
        for (const int row : std::as_const(visible)) {
            const auto parent = items.at(row).url().adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
            if (commonParent.isEmpty()) {
                commonParent = parent;
            } else if (parent != commonParent) {
                commonParent.clear();
                break;
            }
        }
        endResetModel();
    }

    DolphinDuplicates::Candidates candidates() const
    {
        DolphinDuplicates::Candidates result;
        for (const int index : visible) {
            const auto &item = items.at(index);
            if (item.url().isLocalFile() && item.isFile() && !item.isLink() && item.size() > 0)
                result[item.size()].append(item.url());
        }
        return result;
    }

    const KFileItemList &allItems() const { return items; }
    QUrl commonParent;
    void setScope(const QUrl &scope) { base = scope; }
    void setQuery(const QString &term) { query = term; }

    QUrl urlAt(int row) const
    {
        return items.at(visible.at(row)).url();
    }

private:
    KFileItemList items;
    QUrl base;
    QString query;
    QList<int> visible;
    QHash<QString, int> types;
};

class DolphinSearchRow : public QStyledItemDelegate
{
public:
    explicit DolphinSearchRow(QListView *view) : QStyledItemDelegate(view), view(view), viewport(view->viewport())
    {
        connect(view->model(), &QAbstractItemModel::modelReset, this, &DolphinSearchRow::prepareTitles);
        viewport->installEventFilter(this);
        hover.setParent(this);
        select.setParent(this);
        connect(view, &QListView::entered, this, [this](const QModelIndex &index) { pointAt(index); });
        connect(view, &QListView::viewportEntered, this, [this] { pointAt({}); });
        connect(view->model(), &QAbstractItemModel::modelAboutToBeReset, this, [this] {
            previous = current = QModelIndex();
            entered.clear();
            exited.clear();
        });
        connect(view->selectionModel(), &QItemSelectionModel::selectionChanged, this,
                [this](const QItemSelection &added, const QItemSelection &removed) {
            entered = added;
            exited = removed;
            select.move(0., false);
            select.move(1.);
        });
        connect(&select, &QVariantAnimation::finished, this, [this] { entered.clear(); exited.clear(); });
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override
    {
        if (singleLine)
            return {150, qMax(49, option.fontMetrics.height() + 22)};
        return {150, qMax(60, 2 * option.fontMetrics.height() + 18)};
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const auto rect = option.rect.adjusted(4, 1, -4, -1);
        const bool selected = option.state & QStyle::State_Selected;
        const bool focused = option.state & QStyle::State_HasFocus;
        const auto base = option.palette.base().color();
        const qreal glow = index == current ? hover.value() : index == previous ? 1. - hover.value() : 0.;
        const qreal amount = selected ? (entered.contains(index) ? select.value() : 1.)
                                     : (exited.contains(index) ? 1. - select.value() : 0.);
        const auto text = dolphinMixColor(option.palette.text().color(), option.palette.highlightedText().color(), amount);
        const auto fill = dolphinMixColor(dolphinMixColor(base, text, .08 * glow), option.palette.highlight().color(), amount);
        const auto secondary = dolphinMixColor(text, fill, selected ? .16 : .26);
        if (fill != base || focused) {
            const auto ink = option.palette.link().color();
            painter->setPen(focused ? ink : dolphinMixColor(fill, ink, qMax(.22 * glow, .45 * amount)));
            painter->setBrush(fill);
            painter->drawRoundedRect(rect.adjusted(0, 0, -1, -1), 7, 7);
        }
        const auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        icon.paint(painter, QRect(rect.left() + 11, rect.center().y() - 13, 26, 26));
        const QRect title = rect.adjusted(textInset, 6, -trailingInset - sizeColumn, singleLine ? -6 : -rect.height() / 2);
        if (sizeColumn) {
            const auto size = index.data(DolphinSearchResults::Size).toString();
            painter->setFont(option.font);
            painter->setPen(secondary);
            painter->drawText(QRect(title.right() + 12, title.top(), sizeColumn - 12, title.height()),
                              Qt::AlignVCenter | Qt::AlignRight, size);
        }
        const auto name = titles.value(index.row());
        const QString query = index.data(DolphinSearchResults::Query).toString();
        QTextLayout titleLayout(name, option.font, painter->device());
        if (!query.isEmpty()) {
            QList<QTextLayout::FormatRange> marks;
            QTextCharFormat match;
            match.setForeground(selected ? text : option.palette.color(QPalette::Link));
            match.setFontWeight(QFont::DemiBold);
            for (int at = name.indexOf(query, 0, Qt::CaseInsensitive); at >= 0;
                 at = name.indexOf(query, at + query.size(), Qt::CaseInsensitive))
                marks.append({at, int(query.size()), match});
            titleLayout.setFormats(marks);
        }
        titleLayout.beginLayout();
        const auto line = titleLayout.createLine();
        titleLayout.endLayout();
        if (line.isValid()) {
            painter->save();
            painter->setClipRect(title);
            painter->setPen(text);
            titleLayout.draw(painter, QPointF(title.left(), title.center().y() - line.height() / 2));
            painter->restore();
        }
        if (singleLine) {
            if (!selected && index.row() + 1 < index.model()->rowCount()) {
                painter->setPen(dolphinMixColor(base, text, .10));
                painter->drawLine(rect.left()+9, rect.bottom()+1, rect.right()-9, rect.bottom()+1);
            }
            painter->restore();
            return;
        }
        const QRect path = rect.adjusted(textInset, rect.height() / 2, -trailingInset, -6);
        QFont small = option.font;
        if (small.pointSizeF() > 1)
            small.setPointSizeF(small.pointSizeF() * .94);
        painter->setFont(small);
        painter->setPen(secondary);
        painter->drawText(path, Qt::AlignLeft | Qt::AlignVCenter,
                          QFontMetrics(small).elidedText(index.data(DolphinSearchResults::DisplayPath).toString(),
                                                        Qt::ElideMiddle, path.width()));
        painter->restore();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched != viewport)
            return QStyledItemDelegate::eventFilter(watched, event);
        if (event->type() == QEvent::Leave)
            pointAt({});
        if (event->type() == QEvent::FontChange ||
            (event->type() == QEvent::Resize && viewport->width() != cachedWidth))
            prepareTitles();
        return false;
    }

private:
    static constexpr int textInset = 47;
    static constexpr int trailingInset = 12;
    QListView *const view;
    QWidget *const viewport;
    QPersistentModelIndex current, previous;
    QItemSelection entered, exited;
    DolphinTransition hover{viewport, 100, [this](qreal) { viewport->update(); }};
    DolphinTransition select{viewport, 120, [this](qreal) { viewport->update(); }};
    void pointAt(const QModelIndex &index)
    {
        if (current == index)
            return;
        previous = current;
        current = index;
        hover.move(0., false);
        hover.move(1.);
    }
    QStringList titles;
    int cachedWidth = -1;
    int sizeColumn = 0;
    bool singleLine = false;

    static int commonPrefix(const QString &a, const QString &b)
    {
        int at = 0;
        while (at < a.size() && at < b.size() && a.at(at) == b.at(at))
            ++at;
        if (at && at < a.size() && a.at(at).isLowSurrogate())
            --at;
        return at;
    }

    static QString distinctTitle(const QString &name, int at, const QFontMetrics &fm, int width)
    {
        if (at == 0 || at >= name.size())
            return fm.elidedText(name, Qt::ElideMiddle, width);
        // Keep the entire distinguishing word when it is short enough.
        int start = at;
        while (start && name.at(start - 1).isLetterOrNumber())
            --start;
        if (start && fm.horizontalAdvance(name.mid(start, at - start)) < width / 4)
            at = start;
        const auto tail = name.mid(at);
        const int room = width - fm.horizontalAdvance(tail) - fm.horizontalAdvance(QLatin1Char(' '));
        if (room >= fm.horizontalAdvance(QChar(0x2026)))
            return fm.elidedText(name.left(at), Qt::ElideRight, room) + QLatin1Char(' ') + tail;
        // Even a long suffix needs to retain its first differing characters and extension.
        return fm.elidedText(QChar(0x2026) + tail, Qt::ElideMiddle, width);
    }

    // Keep DisplayRole intact for accessibility. Rebuild only on new results,
    // filter, font or viewport-width changes. Painting is a single row lookup.
    void prepareTitles()
    {
        titles.clear();
        const auto *model = static_cast<const DolphinSearchResults *>(view->model());
        if (!model)
            return;
        singleLine = !model->commonParent.isEmpty();
        cachedWidth = viewport->width();
        auto font = view->font();
        font.setWeight(QFont::DemiBold); // include the highlighted query in the width budget
        const QFontMetrics fm(font, viewport);
        const int available = cachedWidth - 8 - textInset - trailingInset;
        const int sizeWidth = fm.horizontalAdvance(QLocale().formattedDataSize(999900000, 1, QLocale::DataSizeSIFormat)) + 18;
        sizeColumn = available >= sizeWidth + 18 * fm.averageCharWidth() ? sizeWidth : 0;
        const int width = qMax(0, available - sizeColumn);
        QHash<QString, QList<int>> groups;
        titles.reserve(model->rowCount());
        for (int row = 0; row < model->rowCount(); ++row) {
            const auto name = model->index(row, 0).data().toString();
            const auto title = fm.elidedText(name, Qt::ElideMiddle, width);
            titles.append(title);
            if (title != name)
                groups[title].append(row);
        }
        for (const auto &rows : std::as_const(groups)) {
            if (rows.size() < 2)
                continue;
            // In sorted order, only the adjacent distinct names can share the
            // longest prefix. Identical names in other directories stay alike.
            QMap<QString, QList<int>> names;
            for (int row : rows)
                names[model->index(row, 0).data().toString()].append(row);
            if (names.size() < 2)
                continue;
            int previous = 0;
            for (auto it = names.cbegin(); it != names.cend(); ++it) {
                const auto next = std::next(it);
                const int following = next == names.cend() ? 0 : commonPrefix(it.key(), next.key());
                const auto title = distinctTitle(it.key(), qMax(previous, following), fm, width);
                for (int row : it.value())
                    titles[row] = title;
                previous = following;
            }
        }
    }
};

// Union gives the scroll area's viewport a window-colored background.
// Paint the panel's base once per exposed area, including below the last row.
class DolphinSearchList final : public QListView
{
public:
    explicit DolphinSearchList(QWidget *parent) : QListView(parent)
    {
        viewport()->setAttribute(Qt::WA_OpaquePaintEvent);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QPainter(viewport()).fillRect(event->rect(), parentWidget()->palette().base());
        QListView::paintEvent(event);
    }
};

class DolphinFilterCombo final : public QComboBox
{
public:
    using QComboBox::QComboBox;
protected:
    void paintEvent(QPaintEvent *event) override
    {
        QComboBox::paintEvent(event);
        if (!isEnabled() || width()<42) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(isRightToLeft()?13:width()-13,height()/2.);
        if (view()->isVisible()) p.scale(1.,-1.);
        const auto ink=parentWidget()->property("active").toBool()?palette().highlightedText():palette().buttonText();
        p.setPen(QPen(ink,1.35,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{-3.5,-1.5},{0,2.},{3.5,-1.5}});
    }
};

class DolphinSearchPanel : public QWidget
{
public:
    DolphinSearchPanel(QWidget *parent, std::function<void()> changed)
        : QWidget(parent), model(this), selectionUpdated(std::move(changed))
    {
        setObjectName(QStringLiteral("DolphinSearchPanel"));
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        auto *column = new QVBoxLayout(this);
        column->setContentsMargins(10, 7, 10, 5);
        column->setSpacing(5);
        filters = new QGridLayout;
        filters->setSpacing(6);
        column->addLayout(filters);
        scope = combo("Search scope", {"This folder", "Home folder"}, false);
        scope->setItemIcon(0, QIcon::fromTheme(QStringLiteral("folder")));
        scope->setItemIcon(1, QIcon::fromTheme(QStringLiteral("folder-home")));
        scope->setIconSize(QSize(18, 18));
        type = combo("Type", {"Type", "Folders", "Pictures", "Videos", "Audio", "PDF", "Other", "Archives"});
        date = combo("Date modified", {"Date", "7 days", "30 days", "Today", "This week"});
        size = combo("Size", {"Size", "< 1 MB", "≥ 1 MB", "≥ 100 MB", "> 10 MB", "> 1 GB"});
        auto *summary = new QHBoxLayout;
        summary->setSpacing(6);
        count = new QLabel(this);
        count->setObjectName(QStringLiteral("DolphinSearchCount"));
        summary->addWidget(count);
        commonPath = new DolphinElidedLabel(Qt::ElideMiddle, this);
        commonPath->setObjectName(QStringLiteral("DolphinSearchFolder"));
        commonPath->installEventFilter(this);
        summary->addWidget(commonPath, 1);
        const auto add = [this, summary](const char *id, const char *text, const char *icon) {
            auto *button = new QToolButton(this);
            button->setObjectName(QString::fromLatin1(id));
            button->setIcon(QIcon::fromTheme(QString::fromLatin1(icon)));
            button->setText(label(text));
            button->setAccessibleName(button->text());
            button->setToolTip(button->text());
            button->setAutoRaise(true);
            button->setMinimumHeight(30);
            button->setCursor(Qt::PointingHandCursor);
            button->setIconSize(QSize(16,16));
            button->setFocusPolicy(Qt::StrongFocus);
            summary->addWidget(button);
            return button;
        };
        duplicates = add("DolphinFindCopies", "Duplicates", "edit-copy-symbolic");
        duplicates->setCheckable(true);
        duplicates->setToolTip(label("Compare non-empty local files by content"));
        review = add("DolphinReviewCopies", "Review copies", "view-list-details");
        review->hide();
        save = add("DolphinSaveSearch", "Save search", "document-save-symbolic");
        save->setEnabled(false);
        connect(duplicates, &QToolButton::toggled, this, [this] { setResults(model.allItems(), complete); });
        connect(review, &QToolButton::clicked, this, [this] { reviewCopies(); });
        clear = new QToolButton(this);
        clear->setObjectName(QStringLiteral("DolphinSearchClearFilters"));
        clear->setAutoRaise(true);
        clear->setFocusPolicy(Qt::StrongFocus);
        clear->setText(label("Clear all"));
        clear->setToolTip(label("Clear filters"));
        clear->setAccessibleName(clear->toolTip());
        summary->addWidget(clear);
        column->addLayout(summary);
        connect(clear, &QToolButton::clicked, this, [this] { clearFilters(); });
        updateChips();
        list = new DolphinSearchList(this);
        list->setAccessibleName(label("Search results"));
        list->setObjectName(QStringLiteral("DolphinSearchResults"));
        list->setUniformItemSizes(true);
        list->setMouseTracking(true);
        list->setSelectionMode(QAbstractItemView::ExtendedSelection);
        list->setModel(&model);
        list->setItemDelegate(new DolphinSearchRow(list));
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setContextMenuPolicy(Qt::CustomContextMenu);
        list->setFrameShape(QFrame::NoFrame);
        column->addWidget(list, 1);
        connect(list->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
            if (!restoring)
                publishSelection();
        });
        for (auto *box : {type, date, size}) {
            connect(box, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
                setResults(model.allItems(), complete);
            });
        }
    }

    ~DolphinSearchPanel() override { cancelScan(); }

    QToolButton *save;

    QString suggestedName(const QString &term) const
    {
        QStringList terms;
        if (!term.isEmpty()) terms << term;
        for (auto *box : {type, date, size})
            if (box->currentIndex() > 0) terms << box->currentText();
        if (duplicates->isChecked()) terms << duplicates->text();
        return terms.join(QStringLiteral(" · ")).left(60);
    }

    QVariantList filterIndexes() const
    {
        return {type->currentIndex(), date->currentIndex(), size->currentIndex(), duplicates->isChecked()};
    }

    // Apply all controls before rebuilding the result list, so no intermediate
    // filter can affect the previous tab's selection or preview.
    void setFilterIndexes(const QVariantList &indexes)
    {
        int i = 0;
        for (auto *box : {type, date, size}) {
            const QSignalBlocker block(box);
            const int value = indexes.value(i++).toInt();
            box->setCurrentIndex(value >= 0 && value < box->count() ? value : 0);
        }
        const QSignalBlocker block(duplicates);
        duplicates->setChecked(indexes.value(3).toBool());
    }

    void clearFilters()
    {
        setFilterIndexes({});
        setResults(model.allItems(), complete);
    }

    void setScope(const QUrl &url, bool local = false)
    {
        localListing = local;
        scope->setEnabled(!local);
        scope->setToolTip(local ? label("Results for this folder only") : label("Search scope"));
        model.setScope(url);
        const bool onDisk = url.isLocalFile() && url.host().isEmpty();
        save->setEnabled(onDisk);
        duplicates->setEnabled(onDisk);
        if (!onDisk) {
            const QSignalBlocker guard(duplicates);
            duplicates->setChecked(false);
        }
    }
    void setQuery(const QString &term) { model.setQuery(term); }
    void focusFilters() { type->setFocus(Qt::ShortcutFocusReason); }

    QComboBox *scope;
    QListView *list;

    const QList<QUrl> &selectedUrls() const { return selection; }

    QUrl selectedUrl() const
    {
        return selection.size() == 1 ? selection.first() : QUrl();
    }

    void selectVisible(bool invert)
    {
        if (model.rowCount() == 0)
            return;
        const QItemSelection all(model.index(0), model.index(model.rowCount() - 1));
        list->selectionModel()->select(all, invert ? QItemSelectionModel::Toggle : QItemSelectionModel::ClearAndSelect);
    }

    void setResults(KFileItemList items, bool finished)
    {
        cancelScan();
        groups.clear();
        review->hide();
        scanning = finished && duplicates->isChecked() && !items.isEmpty();
        // Until all batches are in and verified, no unconfirmed matches
        // should be visible or eligible for keyboard actions.
        DolphinDuplicates::Candidates candidates;
        refreshItems(std::move(items), finished, nullptr, duplicates->isChecked() ? &candidates : nullptr);
        if (!scanning) return;
        auto *watcher = new QFutureWatcher<DolphinDuplicates::Groups>(this);
        currentScan = watcher;
        connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher] {
            watcher->deleteLater();
            if (watcher != currentScan || watcher->isCanceled()) return;
            currentScan = nullptr;
            scanning = false;
            groups = watcher->result();
            review->setVisible(!groups.isEmpty());
            QSet<QUrl> matches;
            for (const auto &files : std::as_const(groups))
                for (const auto &url : files) matches.insert(url);
            refreshItems(model.allItems(), true, &matches);
        });
        watcher->setFuture(DolphinDuplicates::start(std::move(candidates)));
    }

private:
    void refreshItems(KFileItemList items, bool finished, const QSet<QUrl> *matches,
                      DolphinDuplicates::Candidates *candidates = nullptr)
    {
        // A model reset clears the Qt selection silently. Restore by URL, not
        // by row, and notify Dolphin once even if the last match was filtered out.
        const auto current = list->currentIndex().data(DolphinSearchResults::Url).toUrl();
        const QSet<QUrl> keep(selection.cbegin(), selection.cend());
        complete = finished;
        updateChips();
        {
            const QScopedValueRollback guard(restoring, true);
            model.setItems(std::move(items), type->currentIndex(), date->currentIndex(), size->currentIndex(),
                           localListing, matches, candidates);
            restoreSelection(keep, current);
        }
        folderName = model.commonParent.isEmpty() ? QString() :
            model.index(0).data(DolphinSearchResults::DisplayPath).toString();
        updateCommonPath();
        commonPath->setToolTip(model.commonParent.toDisplayString(QUrl::PreferLocalFile));
        count->setToolTip(commonPath->toolTip());
        publishSelection();
    }

private:
    QToolButton *duplicates;
    QToolButton *review;
    bool localListing = false;
    bool scanning = false;
    QPointer<QFutureWatcher<DolphinDuplicates::Groups>> currentScan;
    DolphinDuplicates::Groups groups;

    void cancelScan()
    {
        if (currentScan) {
            currentScan->cancel();
            currentScan = nullptr;
        }
    }

    #include "dolphin-finder-review.h"

    DolphinSearchResults model;
    std::function<void()> selectionUpdated;
    QList<QUrl> selection;
    bool restoring = false;

    void restoreSelection(const QSet<QUrl> &keep, const QUrl &current)
    {
        if (keep.isEmpty() && !current.isValid())
            return;
        QItemSelection ranges;
        QModelIndex cursor;
        int first = -1;
        for (int i = 0; i < model.rowCount(); ++i) {
            const auto url = model.urlAt(i);
            if (url == current)
                cursor = model.index(i);
            if (keep.contains(url)) {
                if (first < 0)
                    first = i;
            } else if (first >= 0) {
                ranges.select(model.index(first), model.index(i - 1));
                first = -1;
            }
        }
        if (first >= 0)
            ranges.select(model.index(first), model.index(model.rowCount() - 1));
        if (!ranges.isEmpty()) {
            list->selectionModel()->select(ranges, QItemSelectionModel::ClearAndSelect);
            if (!cursor.isValid())
                cursor = ranges.first().topLeft();
        }
        if (cursor.isValid())
            list->selectionModel()->setCurrentIndex(cursor, QItemSelectionModel::NoUpdate);
    }

    void publishSelection()
    {
        selection.clear();
        const auto indexes = list->selectionModel()->selectedIndexes();
        selection.reserve(indexes.size());
        for (const auto &index : indexes)
            selection.append(model.urlAt(index.row()));
        const int rows = model.rowCount();
        const int total = model.allItems().size();
        if (!selection.isEmpty()) {
            count->setText(label("%1 selected").arg(selection.size()));
        } else if (scanning) {
            count->setText(label("Comparing files…"));
        } else if (!complete) {
            count->setText(label("Searching…"));
        } else if (rows == 0) {
            count->setText(label("No results"));
        } else if (rows < total) {
            count->setText(label("%1 of %2 results").arg(rows).arg(total));
        } else {
            count->setText(rows == 1 ? label("1 result") : label("%1 results").arg(rows));
        }
        selectionUpdated();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == commonPath && (event->type() == QEvent::Resize || event->type() == QEvent::FontChange))
            updateCommonPath();
        return QWidget::eventFilter(watched, event);
    }

    bool event(QEvent *event) override
    {
        if (clear && (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest))
            arrangeFilters();
        return QWidget::event(event);
    }

private:
    QGridLayout *filters;
    QToolButton *clear = nullptr;
    DolphinElidedLabel *commonPath;
    QString folderName;
    QList<QToolButton *> chips;
    int filterColumns = 0;
    int summaryWidth = -1;
    QComboBox *type;
    QComboBox *date;
    QComboBox *size;
    QLabel *count;
    bool complete = false;

    void updateCommonPath()
    {
        // Keep short names intact. Longer paths need at least eight readable
        // characters beside the count and Clear all; the tooltip always works.
        const auto prefix = QStringLiteral("·  ");
        const auto full = folderName.isEmpty() ? QString() : prefix + folderName;
        const auto visible = commonPath->fontMetrics().elidedText(full, Qt::ElideMiddle, commonPath->contentsRect().width());
        commonPath->setText(visible == full || visible.size() >= prefix.size() + 8 + 1 ? full : QString());
    }

    void updateChips()
    {
        bool anyFilter = duplicates->isChecked();
        int index = 0;
        for (auto *box : {type, date, size}) {
            auto *chip = chips.at(index++);
            const bool active = box->currentIndex() != 0;
            auto *group = box->parentWidget();
            if (group->property("active").toBool() != active) {
                group->setProperty("active", active);
                for (auto *widget : {group, static_cast<QWidget *>(box)}) {
                    widget->style()->unpolish(widget);
                    widget->style()->polish(widget);
                }
            }
            chip->setVisible(active);
            if (active) {
                chip->setAccessibleName(label("Remove %1 filter").arg(box->currentText()));
                chip->setToolTip(chip->accessibleName());
                anyFilter = true;
            }
        }
        clear->setVisible(anyFilter);
        arrangeFilters();
    }

    void arrangeFilters()
    {
        const auto controls = {scope, type, date, size};
        const auto margins = layout()->contentsMargins();
        const int room = qMax(0, width() - margins.left() - margins.right());
        if (summaryWidth != room) {
            summaryWidth = room;
            save->setToolButtonStyle(room > 740 ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
            duplicates->setToolButtonStyle(room > 560 ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
            review->setToolButtonStyle(room > 690 ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
            clear->setText(room > 480 ? label("Clear all") : QString());
            clear->setIcon(room > 480 ? QIcon() : QIcon::fromTheme(QStringLiteral("edit-clear-symbolic")));
        }
        const int gap = filters->horizontalSpacing();
        int required = 3 * gap;
        std::array<int, 4> widths{};
        int i = 0;
        for (auto *box : controls) {
            const int extra = box == scope ? 24 : box->currentIndex() ? 26 : 0;
            const int target = box->fontMetrics().horizontalAdvance(box->currentText()) + 41 + extra;
            widths[i++] = target;
            required += target;
        }
        const int columns = required > room ? 2 : 4;
        i = 0;
        for (auto *box : controls) {
            auto *group = box->parentWidget();
            const int limit = columns == 4 ? room : qMax(60, (room - gap) / 2);
            const int target = qMin(widths[i++], limit);
            if (group->minimumWidth() != target)
                group->setFixedWidth(target);
        }
        if (columns == filterColumns)
            return;
        filterColumns = columns;
        filters->setColumnStretch(2, columns == 2 ? 1 : 0);
        filters->setColumnStretch(4, columns == 4 ? 1 : 0);
        i = 0;
        for (auto *box : controls) {
            filters->addWidget(box->parentWidget(), i / columns, i % columns);
            ++i;
        }
    }

    QComboBox *combo(const char *title, std::initializer_list<const char *> choices, bool removable = true)
    {
        auto *group = new QWidget(this);
        group->setObjectName(QStringLiteral("DolphinSearchFilter"));
        auto *row = new QHBoxLayout(group);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(0);
        auto *box = new DolphinFilterCombo(group);
        box->setCursor(Qt::PointingHandCursor);
        box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        box->setAccessibleName(label(title));
        box->setToolTip(label(title));
        box->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        for (auto *choice : choices)
            box->addItem(label(choice));
        row->addWidget(box, 1);
        if (removable) {
            auto *chip = new QToolButton(group);
            chip->setObjectName(QStringLiteral("DolphinSearchChip"));
            chip->setProperty("filterName", box->accessibleName());
            chip->setFocusPolicy(Qt::StrongFocus);
            chip->setFixedSize(26, 30);
            chip->setIcon(QIcon::fromTheme(QStringLiteral("window-close-symbolic")));
            chip->setIconSize(QSize(14, 14));
            row->addWidget(chip);
            chips.append(chip);
            connect(chip, &QToolButton::clicked, this, [box] {
                box->setCurrentIndex(0);
                box->setFocus(Qt::OtherFocusReason);
            });
        }
        return box;
    }
};
