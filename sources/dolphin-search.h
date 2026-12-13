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
        const QUrl url = item.url();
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
        case Qt::ToolTipRole: return url.toDisplayString(QUrl::PreferLocalFile);
        case ParentPath: return url.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash)
                                .toDisplayString(QUrl::PreferLocalFile);
        case DisplayPath: {
            const auto parent = url.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
            if (!base.isLocalFile() || !parent.isLocalFile())
                return parent.toDisplayString(QUrl::PreferLocalFile);
            const QDir root(base.toLocalFile());
            const auto relative = root.relativeFilePath(parent.toLocalFile());
            if (relative == QLatin1String("."))
                return root.dirName().isEmpty() ? root.path() : root.dirName();
            if (relative.startsWith(QLatin1String("..")))
                return parent.toLocalFile();
            const auto parentLabel = root.dirName().isEmpty() ? root.path() : root.dirName();
            auto path = relative;
            path.replace(QLatin1Char('/'), label(" › "));
            return parentLabel + label(" › ") + path;
        }
        case Size: return item.isDir() ? QVariant() : QVariant(QLocale().formattedDataSize(item.size()));
        case Url: return url;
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
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        return {150, 46};
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const auto rect = option.rect.adjusted(4, 1, -4, -1);
        const bool selected = option.state & QStyle::State_Selected;
        if (selected || option.state & QStyle::State_MouseOver) {
            QColor fill = option.palette.color(QPalette::Highlight);
            fill.setAlpha(selected ? 65 : 25);
            painter->setPen(selected ? option.palette.color(QPalette::Highlight) : Qt::NoPen);
            painter->setBrush(fill);
            painter->drawRoundedRect(rect.adjusted(0, 0, -1, -1), 7, 7);
        }
        const auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        icon.paint(painter, QRect(rect.left() + 11, rect.center().y() - 13, 26, 26));
        QRect title = rect.adjusted(47, 3, -12, -rect.height() / 2 + 1);
        const QFontMetrics fm(option.font);
        if (rect.width() > 420) {
            const auto size = index.data(DolphinSearchResults::Size).toString();
            painter->setPen(option.palette.color(QPalette::PlaceholderText));
            painter->drawText(rect.adjusted(0, 3, -13, -rect.height() / 2 + 1), Qt::AlignVCenter | Qt::AlignRight, size);
            title.adjust(0, 0, -fm.horizontalAdvance(size) - (size.isEmpty() ? 0 : 18), 0);
        }
        const QString name = fm.elidedText(index.data().toString(), Qt::ElideMiddle, title.width());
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
            painter->setPen(option.palette.color(QPalette::Text));
            titleLayout.draw(painter, QPointF(title.left(), title.center().y() - line.height() / 2));
            painter->restore();
        }
        const QRect path = rect.adjusted(47, rect.height() / 2, -12, -4);
        QFont small = option.font;
        if (small.pointSizeF() > 1)
            small.setPointSizeF(small.pointSizeF() * .88);
        painter->setFont(small);
        painter->setPen(option.palette.color(QPalette::PlaceholderText));
        painter->drawText(path, Qt::AlignLeft | Qt::AlignVCenter,
                          QFontMetrics(small).elidedText(index.data(DolphinSearchResults::DisplayPath).toString(),
                                                        Qt::ElideMiddle, path.width()));
        painter->restore();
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
        scope = combo("Zone de recherche", {"Ce dossier", "Personnel"});
        type = combo("Type", {"Type", "Dossiers", "Images", "Vidéos", "Audio", "PDF", "Autres"});
        date = combo("Date de modification", {"Date", "7 jours", "30 jours"});
        size = combo("Taille", {"Taille", "< 1 Mo", "≥ 1 Mo", "≥ 100 Mo"});
        clear = new QToolButton(this);
        clear->setObjectName(QStringLiteral("DolphinSearchClearFilters"));
        clear->setAutoRaise(true);
        clear->setFocusPolicy(Qt::StrongFocus);
        clear->setIcon(QIcon::fromTheme(QStringLiteral("edit-clear-symbolic")));
        clear->setToolTip(label("Effacer les filtres"));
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
        list->setAccessibleName(label("Résultats de la recherche"));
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

    void clearFilters()
    {
        for (auto *box : {type, date, size}) {
            const QSignalBlocker block(box);
            box->setCurrentIndex(0);
        }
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
        if (!finished && total == 0) {
            count->setText(label("Recherche en cours…"));
        } else if (rows == 0) {
            count->setText(label("Aucun résultat"));
        } else if (rows < total) {
            count->setText(label("%1 sur %2 résultats").arg(rows).arg(total));
        } else {
            count->setText(rows == 1 ? label("1 résultat") : label("%1 résultats").arg(rows));
        }
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        int space = 40;
        for (auto *box : {scope, type, date, size})
            space += box->sizeHint().width() + filters->spacing();
        const bool wrap = width() < space;
        if (wrap != wrappedFilters)
            arrangeFilters(wrap);
    }

private:
    DolphinSearchResults model;
    QGridLayout *filters;
    QToolButton *clear;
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
                chip->setAccessibleName(label("Retirer le filtre %1").arg(box->currentText()));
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
