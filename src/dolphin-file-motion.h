#include "dolphin-drop-action.h"

// Scope the decoration to the file scene. Dolphin still calculates the rubber
// band, selection, autoscroll, and the lifetime of removed or repositioned cells.
class DolphinFileViewStyle final : public QProxyStyle
{
public:
    DolphinFileViewStyle(QGraphicsWidget *list, QWidget *surface) : list(list), surface(surface)
    {
        setObjectName(QStringLiteral("DolphinFileViewStyle"));
    }

    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                  QStyleHintReturn *result) const override
    {
        // KItemListViewAnimation reads this hint on the cells before starting
        // its own opacity and position animations, including a confirmed delete.
        if (hint == SH_Widget_Animation_Duration && surface)
            return dolphinMotionEnabled(surface) ? dolphinDuration(175) : 0;
        return QProxyStyle::styleHint(hint, option, widget, result);
    }

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter,
                       const QWidget *widget) const override
    {
        // The Details gutter is reserved for rubber-band selection. Dolphin
        // paints the tree separately from expansionToggleRect(), including
        // connectors for ordinary files. Never draw inert disclosure controls.
        if (element == PE_IndicatorBranch && dolphinItemLayout(list) == 2)
            return;
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter,
                     const QWidget *widget) const override
    {
        if (element != CE_RubberBand || !option || !list) {
            QProxyStyle::drawControl(element, option, painter, widget);
            return;
        }
        if (option->rect.isEmpty())
            return;
        QRectF box(option->rect);
        box.setWidth(qMax(2., box.width()));
        box.setHeight(qMax(2., box.height()));
        box.adjust(.5, .5, -.5, -.5);
        const auto radius = qMin(7., qMin(box.width(), box.height()) / 2.);
        auto tint = list->palette().link().color();
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        tint.setAlpha(180);
        painter->setPen(QPen(tint, 1.));
        tint.setAlpha(36);
        painter->setBrush(tint);
        painter->drawRoundedRect(box, radius, radius);
        painter->restore();
    }

private:
    QPointer<QGraphicsWidget> list;
    QPointer<QWidget> surface;
};

// An observer only. Do not accept, forward or change any drag event. Dolphin
// and KIO retain their own choice menu, transfer jobs and permission checks.
class DolphinFileDropHint final : public QWidget
{
public:
    QGraphicsWidget *fileList() const { return list; }

    DolphinFileDropHint(QWidget *view, QObject *controller, QGraphicsWidget *list, QGraphicsView *graphics,
                        QAbstractScrollArea *area)
        : QWidget(graphics->viewport()), view(view), controller(controller), list(list), graphics(graphics),
          fade(this, 110, [this](qreal) { update(); })
    {
        setObjectName(QStringLiteral("DolphinFileDropHint"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        hide();
        parentWidget()->installEventFilter(this);
        // Dolphin prepares its QDrag immediately before this signal. The
        // signal is optional on older builds. Never replace the drag itself.
        if (controller->metaObject()->indexOfSignal("draggingStarted()") >= 0) {
            auto *started = new QSignalMapper(this);
            started->setMapping(controller, controller);
            connect(started, &QSignalMapper::mappedObject, this, [this] { preparePreview(); });
            connect(controller, SIGNAL(draggingStarted()), started, SLOT(map()), Qt::DirectConnection);
        }
        // During native edge scrolling and spring loading, the item under a
        // stationary pointer can change without another DragMove from Qt.
        refresh.setSingleShot(true);
        connect(&refresh, &QTimer::timeout, this, [this] {
            if (source) {
                // A reload can change drop support without changing the URL.
                lastRoot.clear();
                updateDestination();
            } else
                finish();
        });
        if (area) {
            for (auto *bar : {area->verticalScrollBar(), area->horizontalScrollBar()})
                connect(bar, &QScrollBar::valueChanged, this, [this] {
                    if (source && !refresh.isActive())
                        refresh.start();
                });
        }
    }

protected:
    bool eventFilter(QObject *, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::ToolTip: {
            if (!designFlag("richTips") || !graphics || !view || !list || !controller || source) break;
            auto *help=static_cast<QHelpEvent *>(event);
            static const auto hit=symbol<QGraphicsWidget *(*)(const void *,const QPointF &)>(
                "_ZNK19KItemListController16widgetForDropPosERK7QPointF");
            if (!hit) break;
            const auto pos=list->mapFromScene(graphics->mapToScene(help->pos()));
            const auto item=dolphinItemFile(hit(controller,pos));
            if (item.isNull() || !item.isLocalFile()) break;
            // Keep the tooltip cheap, even over an archive or a very large launcher.
            const auto name=graphics->fontMetrics().elidedText(item.name(),Qt::ElideMiddle,400);
            const auto bytes=item.isDir()?label("Folder"):QLocale().formattedDataSize(item.size(),1,QLocale::DataSizeSIFormat);
            const auto date=QLocale().toString(item.time(KFileItem::ModificationTime),QLocale::ShortFormat);
            QToolTip::showText(help->globalPos(),"<b>"+name.toHtmlEscaped()+"</b><br>"+bytes.toHtmlEscaped()+
                               " · "+date.toHtmlEscaped(),graphics->viewport(),QRect(help->pos()-QPoint(4,4),QSize(9,9)));
            return true;
        }
        case QEvent::DragEnter:
        case QEvent::DragMove:
            track(static_cast<QDropEvent *>(event));
            break;
        case QEvent::DragLeave:
        case QEvent::Drop:
        case QEvent::Hide:
            finish();
            break;
        default:
            break;
        }
        return false;
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setOpacity(fade.value());
        const QRectF box = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
        const auto colors = palette();
        const auto ink = blocked ? QColor(colors.window().color().lightness() > 130 ? "#b42331" : "#ff9098")
                                 : colors.link().color();
        const auto panel = dolphinMixColor(colors.window().color(), ink, .08);
        p.setPen(QPen(dolphinMixColor(panel, ink, .48), 1.));
        p.setBrush(panel);
        p.drawRoundedRect(box, 10., 10.);
        p.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap));
        const QPointF center(18., height() / 2.);
        if (blocked) {
            p.drawEllipse(center, 6., 6.);
            p.drawLine(center + QPointF(-4., -4.), center + QPointF(4., 4.));
        } else if (copy) {
            p.drawLine(center - QPointF(5., 0.), center + QPointF(5., 0.));
            p.drawLine(center - QPointF(0., 5.), center + QPointF(0., 5.));
        } else {
            p.drawLine(center - QPointF(6., 0.), center + QPointF(5., 0.));
            p.drawLine(center + QPointF(1., -4.), center + QPointF(5., 0.));
            p.drawLine(center + QPointF(1., 4.), center + QPointF(5., 0.));
        }
        p.setPen(colors.windowText().color());
        const QRect text = rect().adjusted(32, 0, -13, 0);
        p.drawText(text, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                   fontMetrics().elidedText(message, Qt::ElideMiddle, text.width()));
    }

private:
    // A native drag crosses tab, pane and window boundaries. Keep only a
    // guarded pointer to the current file drag, never a copy of its payload.
    inline static QPointer<QDrag> previewDrag;
    static constexpr int cursorGap = 32;
    static constexpr int cardGap = 4;
    int chipHeight() const { return qMax(36, fontMetrics().height() + 16); }

    void preparePreview()
    {
        static const auto selected = symbol<KFileItemList (*)(const void *)>("_ZNK11DolphinView13selectedItemsEv");
        static const auto selection = symbol<QList<QUrl> (*)(const void *)>("_ZNK11DolphinView22simplifiedSelectedUrlsEv");
        if (!view || !selected || !selection || view->window() != QApplication::activeWindow())
            return;
        // A window can still own a previous QDrag pending deferred deletion.
        // Match only the newest direct child, and only for this file selection.
        const auto drags = view->window()->findChildren<QDrag *>(QString(), Qt::FindDirectChildrenOnly);
        if (drags.isEmpty())
            return;
        auto *drag = drags.constLast();
        if (drag->source() != view->window() || !drag->mimeData() || !drag->mimeData()->hasUrls())
            return;
        const auto paths = drag->mimeData()->urls();
        if (paths.isEmpty() || paths != selection(view))
            return;

        QString title;
        QIcon icon;
        if (paths.size() == 1) {
            const auto files = selected(view);
            if (files.isEmpty() || files.first().isNull())
                return;
            const auto &file = files.first();
            title = file.text();
            if (title.isEmpty())
                return;
            icon = designItemIcon(file, file.isDir() ? QStringLiteral("folder") : QStringLiteral("text-x-generic"));
        } else {
            title = label("%1 items").arg(QLocale().toString(paths.size()));
            icon = QIcon::fromTheme(QStringLiteral("edit-copy"));
        }

        const QFontMetrics metrics(view->font());
        const int h = chipHeight();
        const int w = qBound(88, metrics.horizontalAdvance(title) + 56, 254);
        const qreal scale = view->devicePixelRatioF();
        QPixmap preview(QSize(w, h) * scale);
        preview.setDevicePixelRatio(scale);
        preview.fill(Qt::transparent);
        const auto colors = palette();
        const auto base = colors.window().color();
        const auto ink = colors.windowText().color();
        QPainter p(&preview);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        p.setPen(QPen(dolphinMixColor(base, ink, .23), 1.));
        p.setBrush(dolphinMixColor(base, ink, .055));
        p.drawRoundedRect(QRectF(1.5, 1.5, w - 3., h - 3.), 10., 10.);
        icon.paint(&p, QRect(11, (h - 22) / 2, 22, 22));
        p.setPen(ink);
        p.setFont(view->font());
        const QRect text(41, 0, w - 54, h);
        p.drawText(text, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
                   metrics.elidedText(title, Qt::ElideMiddle, text.width()));
        p.end();
        drag->setPixmap(preview);
        drag->setHotSpot(QPoint(-16, -cursorGap));
        previewDrag = drag;
    }

    // Reuse KDE's spring-loading timer. Never start a competing timer or
    // navigate on behalf of the user when they explicitly disabled expansion.
    void autoOpen(bool enabled)
    {
        static const auto active = symbol<bool (*)(const void *)>("_ZNK19KItemListController23isAutoActivationEnabledEv");
        static const auto set = symbol<void (*)(void *, bool)>("_ZN19KItemListController24setAutoActivationEnabledEb");
        if (!controller || !active || !set || enabled == temporaryActivation)
            return;
        if (enabled) {
            if (active(controller) || !allowActivation)
                return;
        }
        set(controller, enabled);
        temporaryActivation = enabled;
    }

    void highlight(QGraphicsWidget *cell)
    {
        if (target && target != cell) {
            target->setProperty("dolphinFileDropState", QVariant());
            target->update();
        }
        target = cell;
        const int state = blocked ? -1 : 1;
        if (target && target->property("dolphinFileDropState").toInt() != state) {
            target->setProperty("dolphinFileDropState", state);
            target->update();
        }
    }

    void clearHint()
    {
        autoOpen(false);
        highlight(nullptr);
        if (!message.isEmpty()) {
            hide();
            fade.move(0., false);
            setAccessibleName({});
            message.clear();
        }
    }

    void finish()
    {
        clearHint();
        QObject::disconnect(loaded);
        QObject::disconnect(sourceGone);
        refresh.stop();
        source = nullptr;
        urls.clear();
        lastRoot.clear();
        lastItem.clear();
        overSource = false;
    }

    void track(QDropEvent *event)
    {
        const auto *mime = event->mimeData();
        if (event->type() == QEvent::DragEnter || !source || source != mime) {
            finish();
            if (!view || !mime || !mime->hasUrls())
                return;
            source = mime;
            sourceGone = connect(mime, &QObject::destroyed, this, [this] { finish(); });
            urls = mime->urls();
            const QSettings settings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
                + QStringLiteral("/dolphinrc"), QSettings::IniFormat);
            // QSettings maps the INI [General] group to its root.
            allowActivation = settings.value(QStringLiteral("AutoExpandFolders"), true).toBool();
            loaded = QObject::connect(view, SIGNAL(directoryLoadingCompleted()), &refresh, SLOT(start()));
        }
        ownPreview = previewDrag && (previewDrag->mimeData() == mime ||
            (event->source() && previewDrag->source() == event->source()));
        at = event->position().toPoint();
        mods = event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier);
        actions = event->possibleActions();
        updateDestination();
    }

    void updateDestination()
    {
        static const auto hit = symbol<QGraphicsWidget *(*)(const void *, const QPointF &)>(
            "_ZNK19KItemListController16widgetForDropPosERK7QPointF");
        static const auto current = symbol<QUrl (*)(const void *)>("_ZNK11DolphinView3urlEv");
        if (!view || !controller || !list || !graphics || !hit || !current) {
            finish();
            return;
        }
        const auto pos = list->mapFromScene(graphics->mapToScene(at));
        auto *cell = hit(controller, pos);
        const auto item = dolphinItemFile(cell);
        const bool folder = !item.isNull() && item.isDir();
        const auto root = current(view);
        const auto url = item.isNull() ? QUrl() : item.url();
        if (lastRoot != root || lastItem != url || (message.isEmpty() && !overSource) ||
            lastModifiers != mods || lastActions != actions) {
            lastRoot = root;
            lastItem = url;
            lastModifiers = mods;
            lastActions = actions;
            // Crossing the source row is how almost every drag starts. Do not
            // flash an error or start spring loading while still on a source.
            overSource = !url.isEmpty() && std::any_of(urls.cbegin(), urls.cend(), [&url](const QUrl &from) {
                return from.matches(url, QUrl::StripTrailingSlash);
            });
            if (overSource) {
                clearHint();
                return;
            }
            // The same model decides if a directory is writable or a file
            // handles drops itself. Row -1 is the current folder in Dolphin.
            static const auto model = symbol<const QObject *(*)(const void *)>("_ZNK13KItemListView5modelEv");
            static const auto index = symbol<int (*)(const void *)>("_ZNK15KItemListWidget5indexEv");
            static const auto supports = symbol<bool (*)(const void *, int)>("_ZNK14KFileItemModel16supportsDroppingEi");
            const auto *files = model ? model(list) : nullptr;
            const bool available = files && files->inherits("KFileItemModel") && index && supports;
            const bool accepts = available && !item.isNull() && supports(files, index(cell));
            direct = folder || accepts;
            const bool allowed = !available || (direct ? accepts : supports(files, -1));
            const auto hint = dolphinDropAction(urls, direct ? url : root, mods, actions, allowed, direct && !folder);
            blocked = hint.blocked;
            copy = hint.copy;
            message = hint.message;
            setAccessibleName(message);
            update();
        }
        if (overSource)
            return;
        highlight(direct ? cell : nullptr);
        autoOpen(folder && !blocked);
        positionHint();
    }

    void positionHint()
    {
        const auto bounds = parentWidget()->rect().adjusted(6, 6, -6, -6);
        const int h = chipHeight();
        const int w = std::min({bounds.width(), 340, fontMetrics().horizontalAdvance(message) + 48});
        if (w < 86 || h > bounds.height()) {
            hide();
            return;
        }

        // Align the target with the native file preview on one baseline. If
        // there is no space on the right, place it on the other side of the
        // pointer. External drags may have arbitrary hotspots and sizes.
        const int right = bounds.right() + 1 - w;
        const int bottom = bounds.bottom() + 1 - h;
        const int above = at.y() - cursorGap - h;
        QPoint pos(qBound(bounds.left(), at.x() + 16, right), above);
        if (ownPreview && previewDrag) {
            const QPoint start = at - previewDrag->hotSpot();
            const int width = qCeil(previewDrag->pixmap().deviceIndependentSize().width());
            const int after = start.x() + width + cardGap;
            const int before = at.x() - 16 - w;
            if (start.y() <= bottom && after <= right)
                pos = QPoint(after, start.y());
            else if (start.y() <= bottom && before >= bounds.left())
                pos = QPoint(before, start.y());
            else if (above < bounds.top())
                pos.setY(start.y() + h + cardGap);
        } else if (above < bounds.top()) {
            pos.setY(at.y() + 64);
        }
        if (pos.y() < bounds.top() || pos.y() > bottom) {
            hide();
            return;
        }
        setGeometry(QRect(pos, QSize(w, h)));
        if (isHidden()) {
            show();
            raise();
            fade.move(1.);
        }
    }

    QPointer<QWidget> view;
    QPointer<QObject> controller;
    QPointer<QGraphicsWidget> list;
    QPointer<QGraphicsView> graphics;
    DolphinTransition fade;
    QPointer<const QMimeData> source;
    QPointer<QGraphicsWidget> target;
    QMetaObject::Connection loaded, sourceGone;
    QTimer refresh;
    QPoint at;
    Qt::KeyboardModifiers mods, lastModifiers;
    Qt::DropActions actions, lastActions;
    QUrl lastRoot, lastItem;
    QList<QUrl> urls;
    QString message;
    bool allowActivation = false;
    bool temporaryActivation = false;
    bool ownPreview = false;
    bool overSource = false;
    bool direct = false;
    bool blocked = false;
    bool copy = false;
};

// Only opt the file controller into single-click. Retain its native value
// so cancelling the preview never changes KDE's global click policy.
static void dolphinClickPolicy(QWidget *container)
{
    static const auto controller = symbol<QObject *(*)(const void *)>("_ZNK18KItemListContainer10controllerEv");
    static const auto get = symbol<bool (*)(const void *)>("_ZNK19KItemListController29singleClickActivationEnforcedEv");
    static const auto set = symbol<void (*)(void *,bool)>("_ZN19KItemListController32setSingleClickActivationEnforcedEb");
    auto *target=controller?controller(container):nullptr;
    if (!target || !get || !set) return;
    if (!target->property("designNativeClick").isValid()) target->setProperty("designNativeClick",get(target));
    set(target, designFlag("singleClick",false) || target->property("designNativeClick").toBool());
}

static void dolphinAttachFileMotion(QWidget *view)
{
    static const auto manager = symbol<QObject *(*)(const void *)>("_ZNK18KItemListContainer10controllerEv");
    static const auto contents = symbol<QGraphicsWidget *(*)(const void *)>("_ZNK19KItemListController4viewEv");
    if (!layoutEnabled || !manager || !contents)
        return;
    for (auto *container : view->findChildren<QWidget *>()) {
        if (!container->inherits("KItemListContainer"))
            continue;
        dolphinClickPolicy(container);
        auto *controller = manager(container);
        auto *list = controller ? contents(controller) : nullptr;
        if (!list || !list->inherits("DolphinItemListView") || !list->scene())
            continue;
        auto *scene = list->scene();
        for (auto *graphics : scene->views()) {
            if (!view->isAncestorOf(graphics) || !graphics->viewport())
                continue;
            auto *style = new DolphinFileViewStyle(list, graphics->viewport());
            if (scene->style() == QApplication::style()) {
                // Inherit only on this private scene's cells. Explicit styles
                // such as our Details header keep taking precedence.
                scene->setStyle(style);
            } else {
                style->setParent(list);
                list->setStyle(style);
            }
            new DolphinFileDropHint(view, controller, list, graphics, qobject_cast<QAbstractScrollArea *>(container));
            return;
        }
    }
}
