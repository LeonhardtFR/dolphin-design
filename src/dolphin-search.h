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
            auto it = icons.constFind(name);
            if (it == icons.cend())
                it = icons.insert(name, QIcon::fromTheme(name));
            return *it;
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
        case Size: return item.isDir() ? QVariant() : QVariant(QLocale().formattedDataSize(item.size()));
        case Url: return item.url();
        case Directory: return item.isDir();
        default: return {};
        }
    }

    void setItems(KFileItemList next, int type, int period, int size)
    {
        beginResetModel();
        items = std::move(next);
        visible.clear();
        visible.reserve(items.size());
        const auto cutoff = QDateTime::currentDateTime().addDays(period == 1 ? -7 : -30);
        for (int i = 0; i < items.size(); ++i) {
            const auto &item = items.at(i);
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
                if (*cached != type)
                    continue;
            }
            if (period && item.time(KFileItem::ModificationTime) < cutoff)
                continue;
            if (size && (item.isDir() || (size == 1 && item.size() >= 1024 * 1024) ||
                         (size == 2 && item.size() < 1024 * 1024) ||
                         (size == 3 && item.size() < 100 * 1024 * 1024)))
                continue;
            visible.append(i);
        }
        endResetModel();
    }

    const KFileItemList &allItems() const { return items; }
    void setScope(const QUrl &scope) { base = scope; }
    void setQuery(const QString &term) { query = term; }

    QModelIndex indexFor(const QUrl &url) const
    {
        if (url.isValid()) {
            for (int row = 0; row < visible.size(); ++row) {
                if (items.at(visible.at(row)).url() == url)
                    return index(row);
            }
        }
        return {};
    }

private:
    KFileItemList items;
    QUrl base;
    QString query;
    QList<int> visible;
    mutable QHash<QString, QIcon> icons;
    QHash<QString, int> types;
};

class DolphinSearchRow : public QStyledItemDelegate
{
public:
    explicit DolphinSearchRow(QListView *view) : QStyledItemDelegate(view), view(view), viewport(view->viewport())
    {
        connect(view->model(), &QAbstractItemModel::modelReset, this, &DolphinSearchRow::prepareTitles);
        viewport->installEventFilter(this);
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override
    {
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
        const auto text = selected ? option.palette.highlightedText().color() : option.palette.text().color();
        const auto fill = selected ? option.palette.highlight().color() :
            option.state & QStyle::State_MouseOver ? dolphinMixColor(base, text, .08) : base;
        const auto secondary = dolphinMixColor(text, fill, selected ? .16 : .26);
        if (fill != base || focused) {
            painter->setPen(focused ? QPen(option.palette.link().color()) : QPen(Qt::NoPen));
            painter->setBrush(fill);
            painter->drawRoundedRect(rect.adjusted(0, 0, -1, -1), 7, 7);
        }
        const auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        icon.paint(painter, QRect(rect.left() + 11, rect.center().y() - 13, 26, 26));
        const QRect title = rect.adjusted(textInset, 6, -trailingInset - sizeColumn, -rect.height() / 2);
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
            match.setForeground(option.palette.color(QPalette::Link));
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
    QStringList titles;
    int cachedWidth = -1;
    int sizeColumn = 0;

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
        const auto *model = view->model();
        if (!model)
            return;
        cachedWidth = viewport->width();
        auto font = view->font();
        font.setWeight(QFont::DemiBold); // include the highlighted query in the width budget
        const QFontMetrics fm(font, viewport);
        const int available = cachedWidth - 8 - textInset - trailingInset;
        const int sizeWidth = fm.horizontalAdvance(QLocale().formattedDataSize(1023LL * 1024 * 1024)) + 18;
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

class DolphinSearchPanel : public QWidget
{
public:
    explicit DolphinSearchPanel(QWidget *parent) : QWidget(parent), model(this)
    {
        setObjectName(QStringLiteral("DolphinSearchPanel"));
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        auto *column = new QVBoxLayout(this);
        column->setContentsMargins(10, 7, 10, 5);
        column->setSpacing(5);
        filters = new QGridLayout;
        filters->setSpacing(4);
        filters->setColumnStretch(5, 1);
        column->addLayout(filters);
        scope = combo("Search scope", {"This folder", "Home folder"});
        type = combo("Type", {"Type", "Folders", "Pictures", "Videos", "Audio", "PDF", "Other"});
        date = combo("Date modified", {"Date", "7 days", "30 days"});
        size = combo("Size", {"Size", "< 1 MB", "≥ 1 MB", "≥ 100 MB"});
        clear = new QToolButton(this);
        clear->setObjectName(QStringLiteral("DolphinSearchClearFilters"));
        clear->setAutoRaise(true);
        clear->setFocusPolicy(Qt::StrongFocus);
        clear->setIcon(QIcon::fromTheme(QStringLiteral("edit-clear-symbolic")));
        clear->setToolTip(label("Clear filters"));
        clear->setAccessibleName(clear->toolTip());
        arrangeFilters(false);
        connect(clear, &QToolButton::clicked, this, [this] { clearFilters(); });
        chipRow = new QWidget(this);
        auto *chipsLayout = new QHBoxLayout(chipRow);
        chipsLayout->setContentsMargins(0, 0, 0, 0);
        chipsLayout->setSpacing(5);
        for (auto *box : {type, date, size}) {
            auto *chip = new QToolButton(chipRow);
            chip->setObjectName(QStringLiteral("DolphinSearchChip"));
            chip->setProperty("filterName", box->accessibleName());
            chip->setFocusPolicy(Qt::StrongFocus);
            chipsLayout->addWidget(chip);
            chips.append(chip);
            connect(chip, &QToolButton::clicked, this, [box] {
                box->setCurrentIndex(0);
                box->setFocus(Qt::OtherFocusReason);
            });
        }
        chipsLayout->addStretch(1);
        column->addWidget(chipRow);
        updateChips();
        count = new QLabel(this);
        count->setObjectName(QStringLiteral("DolphinSearchCount"));
        column->addWidget(count);
        list = new QListView(this);
        list->setAccessibleName(label("Search results"));
        list->setObjectName(QStringLiteral("DolphinSearchResults"));
        list->setUniformItemSizes(true);
        list->setMouseTracking(true);
        list->setSelectionMode(QAbstractItemView::SingleSelection);
        list->setModel(&model);
        list->setItemDelegate(new DolphinSearchRow(list));
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setContextMenuPolicy(Qt::CustomContextMenu);
        list->setFrameShape(QFrame::NoFrame);
        column->addWidget(list, 1);
        for (auto *box : {type, date, size}) {
            connect(box, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
                setResults(model.allItems(), complete);
            });
        }
    }

    QVariantList filterIndexes() const
    {
        return {type->currentIndex(), date->currentIndex(), size->currentIndex()};
    }

    // Apply all controls before rebuilding the result list, so no intermediate
    // filter can affect the previous tab's selection or preview.
    void setFilterIndexes(const QVariantList &indexes)
    {
        int i = 0;
        for (auto *box : {type, date, size}) {
            const QSignalBlocker block(box);
            box->setCurrentIndex(indexes.value(i++).toInt());
        }
    }

    void clearFilters()
    {
        setFilterIndexes({});
        setResults(model.allItems(), complete);
    }

    void setScope(const QUrl &url) { model.setScope(url); }
    void setQuery(const QString &term) { model.setQuery(term); }

    QComboBox *scope;
    QListView *list;

    QUrl selectedUrl() const
    {
        const auto selected = list->selectionModel()->selectedIndexes();
        return selected.isEmpty() ? QUrl() : selected.first().data(DolphinSearchResults::Url).toUrl();
    }

    void setResults(KFileItemList items, bool finished)
    {
        const auto selected = selectedUrl();
        complete = finished;
        updateChips();
        model.setItems(std::move(items), type->currentIndex(), date->currentIndex(), size->currentIndex());
        const auto index = model.indexFor(selected);
        if (index.isValid()) {
            list->setCurrentIndex(index);
            list->selectionModel()->select(index, QItemSelectionModel::ClearAndSelect);
        }
        const int rows = model.rowCount();
        const int total = model.allItems().size();
        if (!finished) {
            count->setText(label("Searching…"));
        } else if (rows == 0) {
            count->setText(label("No results"));
        } else if (rows < total) {
            count->setText(label("%1 of %2 results").arg(rows).arg(total));
        } else {
            count->setText(rows == 1 ? label("1 result") : label("%1 results").arg(rows));
        }
    }

protected:
    bool event(QEvent *event) override
    {
        // A live font or theme change can alter the controls without resizing
        // the panel. Reserve Clear up front so setting a filter does not move it.
        if (clear && (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest)) {
            const auto margins = layout()->contentsMargins();
            int space = margins.left() + margins.right() + clear->sizeHint().width();
            for (auto *box : {scope, type, date, size})
                space += box->sizeHint().width() + filters->horizontalSpacing();
            const bool wrap = width() < space;
            if (wrap != wrappedFilters)
                arrangeFilters(wrap);
        }
        return QWidget::event(event);
    }

private:
    DolphinSearchResults model;
    QGridLayout *filters;
    QToolButton *clear = nullptr;
    QWidget *chipRow;
    QList<QToolButton *> chips;
    bool wrappedFilters = false;
    QComboBox *type;
    QComboBox *date;
    QComboBox *size;
    QLabel *count;
    bool complete = false;

    void updateChips()
    {
        bool anyFilter = false;
        int index = 0;
        for (const auto *box : {type, date, size}) {
            auto *chip = chips.at(index++);
            const bool active = box->currentIndex() != 0;
            chip->setVisible(active);
            if (active) {
                chip->setText(label("%1  ×").arg(box->currentText()));
                chip->setAccessibleName(label("Remove %1 filter").arg(box->currentText()));
                chip->setToolTip(chip->accessibleName());
                anyFilter = true;
            }
        }
        chipRow->setVisible(anyFilter);
        clear->setVisible(anyFilter);
    }

    void arrangeFilters(bool wrap)
    {
        wrappedFilters = wrap;
        filters->addWidget(scope, 0, 0);
        filters->addWidget(type, 0, 1);
        filters->addWidget(date, wrap ? 1 : 0, wrap ? 0 : 2);
        filters->addWidget(size, wrap ? 1 : 0, wrap ? 1 : 3);
        filters->addWidget(clear, wrap ? 1 : 0, wrap ? 2 : 4);
    }

    QComboBox *combo(const char *title, std::initializer_list<const char *> choices)
    {
        auto *box = new QComboBox(this);
        box->setAccessibleName(label(title));
        box->setToolTip(label(title));
        box->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        for (auto *choice : choices)
            box->addItem(label(choice));
        return box;
    }
};
