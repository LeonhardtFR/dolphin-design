// Display the existing Dolphin actions in a compact menu. Leave the native
// Sort menu, its priorities, shortcuts and context-menu connections intact.
class DolphinSortMenu final : public QMenu
{
public:
    static QMenu *create(QMenu *native, QToolButton *button)
    {
        const auto actions = native->actions();
        QHash<QString, QAction *> byName;
        for (auto *action : actions)
            byName.insert(action->objectName(), action);
        // Keep the original menu if a different Dolphin version supplies
        // another structure. Never leave a sort command unreachable.
        for (const auto *name : {"sort_by_text", "sort_by_size", "sort_by_modificationtime",
                                "sort_by_creationtime", "sort_by_type", "ascending", "descending",
                                "folders_first", "hidden_last"}) {
            if (!byName.contains(QString::fromLatin1(name)))
                return native;
        }
        return new DolphinSortMenu(button, actions, byName);
    }

private:
    QMenu *other;
    QWidgetAction *direction;
    QToolButton *up;
    QToolButton *down;
    QHash<const QAction *, QIcon> icons;

    DolphinSortMenu(QToolButton *button, const QList<QAction *> &source, const QHash<QString, QAction *> &byName)
        : QMenu(button)
    {
        setObjectName(QStringLiteral("DolphinSortMenu"));
        setMinimumWidth(282);
        auto *heading = new QWidgetAction(this);
        auto *title = new QLabel(label("Sort by"));
        title->setObjectName(QStringLiteral("DolphinSortHeading"));
        heading->setDefaultWidget(title);
        heading->setEnabled(false);
        addAction(heading);
        auto *ascending = byName.value(QStringLiteral("ascending"));
        auto *descending = byName.value(QStringLiteral("descending"));
        auto *folders = byName.value(QStringLiteral("folders_first"));
        auto *hidden = byName.value(QStringLiteral("hidden_last"));
        const auto criterion = [this, &byName](const char *id, const char *icon) {
            auto *action = byName.value(QString::fromLatin1(id));
            icons.insert(action, QIcon::fromTheme(QString::fromLatin1(icon)));
            addAction(action);
        };
        criterion("sort_by_text", "sort-name");
        criterion("sort_by_size", "zoom-fit-width");
        criterion("sort_by_modificationtime", "change-date-symbolic");
        criterion("sort_by_creationtime", "document-new");
        criterion("sort_by_type", "view-list-icons");

        other = addMenu(QIcon::fromTheme(QStringLiteral("view-list-details")), label("Other criteria"));
        other->setObjectName(QStringLiteral("DolphinSortOther"));
        other->setProperty("dolphinSortMenu", true);
        for (auto *action : source) {
            if (!action->isSeparator() && !icons.contains(action) && action != folders && action != hidden &&
                action != ascending && action != descending)
                other->addAction(action);
        }
        addSeparator();
        direction = new QWidgetAction(this);
        auto *bar = new QWidget;
        bar->setObjectName(QStringLiteral("DolphinSortOrder"));
        auto *row = new QHBoxLayout(bar);
        row->setSpacing(3);
        row->setContentsMargins(3, 3, 3, 3);
        const auto makeButton = [this, row, bar](QAction *native, const char *id, const char *icon) {
            auto *option = new QToolButton(bar);
            option->setObjectName(QString::fromLatin1(id));
            option->setCheckable(true);
            option->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            option->setIcon(QIcon::fromTheme(QString::fromLatin1(icon)));
            option->setIconSize(QSize(16, 16));
            option->setFocusPolicy(Qt::StrongFocus);
            option->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            QObject::connect(option, &QToolButton::clicked, native, [this, native] {
                close();
                if (!native->isChecked())
                    native->trigger();
            });
            QObject::connect(native, &QAction::changed, option, [native, option] {
                option->setChecked(native->isChecked());
                option->setEnabled(native->isEnabled());
            });
            row->addWidget(option, 1);
            return option;
        };
        up = makeButton(ascending, "DolphinSortAscending", "view-sort-ascending");
        down = makeButton(descending, "DolphinSortDescending", "view-sort-descending");
        direction->setDefaultWidget(bar);
        addAction(direction);
        addSeparator();
        addAction(folders);
        addAction(hidden);
        connect(this, &QMenu::aboutToShow, this,
                [this, first = QPointer<QAction>(ascending), last = QPointer<QAction>(descending)] {
            if (first && last)
                updateOrder(first, last);
        });
    }

    static QAction *activeCriterion(const QMenu *menu)
    {
        for (auto *item : menu->actions()) {
            if (!item->isVisible())
                continue;
            // Dolphin's nested metadata actions have no objectName, only a
            // sort role in data(). Skip the independent preference toggles.
            if (item->isChecked() && !item->data().toString().isEmpty())
                return item;
            if (item->menu()) {
                if (auto *active = activeCriterion(item->menu()))
                    return active;
            }
        }
        return nullptr;
    }

    void updateOrder(QAction *ascending, QAction *descending)
    {
        const auto *selected = activeCriterion(this);
        const auto title = label("Other criteria");
        other->setTitle(selected && !icons.contains(selected)
            ? title + QStringLiteral(" · ") + selected->text().remove(QLatin1Char('&')) : title);
        const auto role = selected ? selected->data().toString() : QString();
        const bool time = role.endsWith(QLatin1String("time"), Qt::CaseInsensitive);
        const bool amount = role == QLatin1String("size") || role == QLatin1String("rating");
        const auto update = [time, amount](QToolButton *option, QAction *native, bool reverse) {
            const auto full = native->text().remove(QLatin1Char('&'));
            const auto text = time ? (reverse ? label("Newest") : label("Oldest"))
                : amount || full.size() > 14 ? (reverse ? label("Descending") : label("Ascending")) : full;
            option->setText(text);
            option->setToolTip(full);
            option->setAccessibleName(full);
            option->setEnabled(native->isEnabled());
            option->setChecked(native->isChecked());
        };
        update(up, ascending, false);
        update(down, descending, true);
    }

    void initStyleOption(QStyleOptionMenuItem *option, const QAction *action) const override
    {
        QMenu::initStyleOption(option, action);
        if (const auto it = icons.constFind(action); it != icons.cend())
            option->icon = it.value();
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        // QMenu navigates a QWidgetAction as a single row. Accept both
        // horizontal directions and Enter even on styles that focus the menu.
        if (activeAction() == direction) {
            if (event->key() == Qt::Key_Left || event->key() == Qt::Key_Right) {
                const bool right = (event->key() == Qt::Key_Right) != isRightToLeft();
                (right ? down : up)->setFocus(Qt::TabFocusReason);
                return;
            }
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space) {
                (down->hasFocus() || (!up->hasFocus() && down->isChecked()) ? down : up)->click();
                return;
            }
        }
        QMenu::keyPressEvent(event);
    }
};
