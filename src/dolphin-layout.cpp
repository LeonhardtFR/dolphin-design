#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusMessage>
#include <QtDBus/QDBusPendingReply>
#include <QtDBus/QDBusPendingCallWatcher>
#include <QtDBus/QDBusError>
#include <KFilePlacesView>
#include <KFileCopyToMenu>
#include <KIO/UDSEntry>
#include <KIO/RestoreJob>
#include <KFormat>
#include "dolphin-transfer-jobs.h"
#include <Solid/Block>
#include <Solid/Device>
#include <Solid/StorageVolume>

#include <QAbstractScrollArea>
#include <QAbstractButton>
#include <QAction>
#include <QElapsedTimer>
#include <QtMath>
#include <QActionEvent>
#include <QActionGroup>
#include <QApplication>
#include <QCache>
#include <QCheckBox>
#include <QColorDialog>
#include <QFormLayout>
#include <QFontDatabase>
#include <QGraphicsView>
#include <QGroupBox>
#include <QLockFile>
#include <QPlainTextEdit>
#include <QSaveFile>
#include <QSpinBox>
#include <QClipboard>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDateTime>
#include <QCollator>
#include <QCryptographicHash>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QDockWidget>
#include <QDesktopServices>
#include <QEvent>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QHelpEvent>
#include <QPropertyAnimation>
#include <QDragMoveEvent>
#include <QJsonObject>
#include <cstdio>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFocusEvent>
#include <QFontInfo>
#include <QGraphicsWidget>
#include <QGraphicsScene>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QGridLayout>
#include <QIcon>
#include <QIconEngine>
#include <QButtonGroup>
#include <QImageReader>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLabel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMessageBox>
#include <KFilePlacesModel>
#include <QLocale>
#include <QMainWindow>
#include <QMimeDatabase>
#include <QMimeData>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QProcess>
#include <QProgressBar>
#include <QProxyStyle>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QScrollArea>
#include <QScreen>
#include <QScopedValueRollback>
#include <QSettings>
#include <QFutureWatcher>
#include <QPromise>
#include <QThreadPool>
#include <memory>
#include <QSet>
#include <QShortcut>
#include <QShortcutEvent>
#include <QListWidget>
#include <QStackedWidget>
#include <QVersionNumber>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSignalMapper>
#include <QSlider>
#include <QSplitter>
#include <QStackedLayout>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QStyledItemDelegate>
#include <QStyleOptionHeader>
#include <QTabBar>
#include <QTabWidget>
#include <QTextEdit>
#include <QTextDocument>
#include <QTextLayout>
#include <QThreadPool>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QToolTip>
#include <QTreeWidget>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <QWidgetAction>
#include <typeinfo>
#include <QWindow>
#include <algorithm>
#include <array>
#include <memory>
#include <cmath>
#include <QPdfDocument>
#include <QPdfPageNavigator>
#include <QPdfView>
#include <kfileitem.h>
#include <kio/global.h>
#include <kio/filesystemfreespacejob.h>
#include <kio/listjob.h>
#include <kio/statjob.h>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <limits>
#include <functional>
#include <optional>
#include <unistd.h>

namespace {

bool layoutEnabled;
constexpr auto HistoryIndex = "_ZNK13KUrlNavigator12historyIndexEv";
thread_local const QWidget **historyNavigatorProbe = nullptr;

template<class Function> Function symbol(const char *name, void *scope = RTLD_DEFAULT)
{
    return reinterpret_cast<Function>(dlsym(scope, name));
}

bool selectionApiAvailable()
{
    static const bool available = symbol<void *>("_ZNK11DolphinView18selectedItemsCountEv") &&
                                  symbol<void *>("_ZNK11DolphinView13selectedItemsEv") &&
                                  symbol<void *>("_ZN11DolphinView14clearSelectionEv");
    return available;
}

bool previewApiAvailable()
{
    static const bool available = symbol<void *>("_ZNK11DolphinView22simplifiedSelectedUrlsEv") &&
                                  symbol<void *>("_ZNK11DolphinView18selectedItemsCountEv");
    return available;
}

QString label(const char *text)
{
    static const auto catalog = [] {
        QFile file(qEnvironmentVariable("DOLPHIN_DESIGN_TRANSLATIONS"));
        if (file.fileName().isEmpty() || !file.open(QIODevice::ReadOnly))
            return QJsonObject{};
        return QJsonDocument::fromJson(file.readAll()).object();
    }();
    const auto key = QString::fromUtf8(text);
    return catalog.value(key).toString(key);
}

QColor dolphinMixColor(const QColor &base, const QColor &accent, qreal weight)
{
    const auto mix = [weight](int from, int to) { return qRound(from + (to - from) * weight); };
    return QColor(mix(base.red(), accent.red()), mix(base.green(), accent.green()), mix(base.blue(), accent.blue()));
}
}

#include "dolphin-item-layout.h"

// Keep the native size column and the status bar in sync with This PC.
// KIO can resolve the user's dialect before calling KFormat. Apply SI
// whenever the unit is automatic. Leave explicit units and the desktop's
// global settings untouched.
extern "C" __attribute__((visibility("default")))
QString dolphin_byte_size(const KFormat *, double, int, KFormat::BinaryUnitDialect, KFormat::BinarySizeUnits)
    asm("_ZNK7KFormat14formatByteSizeEdiNS_17BinaryUnitDialectENS_15BinarySizeUnitsE");
QString dolphin_byte_size(const KFormat *formatter, double bytes, int digits, KFormat::BinaryUnitDialect dialect,
                          KFormat::BinarySizeUnits units)
{
    static const auto format = symbol<decltype(&dolphin_byte_size)>(
        "_ZNK7KFormat14formatByteSizeEdiNS_17BinaryUnitDialectENS_15BinarySizeUnitsE", RTLD_NEXT);
    if (!format)
        return QLocale().formattedDataSize(qint64(bytes), digits, QLocale::DataSizeSIFormat);
    if (layoutEnabled && units == KFormat::DefaultBinaryUnits)
        dialect = KFormat::MetricBinaryDialect;
    return format(formatter, bytes, digits, dialect, units);
}

extern "C" __attribute__((visibility("default"))) void dolphin_apply_column_widths(QGraphicsWidget *)
    asm("_ZN13KItemListView26applyAutomaticColumnWidthsEv");

namespace {

struct CompactColumns {
    qreal name;
    qreal size;
    qreal date;
    bool collapseMetadata;
};

constexpr int navigationFieldHeight = 36;
constexpr int compactListWidth = 560;
thread_local const CompactColumns *compactColumns = nullptr;
thread_local qreal sizeColumnFloor = 0;


#include "dolphin-design-state.h"
#include "dolphin-preferences.h"

static int &designGridPixels()
{
    static int committed=designPreferences().value("gridIconSize").toInt();
    return committed;
}
#include "dolphin-onyx.h"
static bool dolphinMotionEnabled(const QWidget *widget);
static int dolphinDuration(int ms);
static qreal dolphinMotionScale();
#include "dolphin-elided-label.h"
#include "dolphin-motion.h"
#include "dolphin-feedback.h"
static QColor designReadableAccent(QColor requested, QColor base, QColor text);
#include "dolphin-feature-switch.h"
#include "dolphin-drives.h"
#include "dolphin-computer.h"
static QIcon dolphinLocationIcon(const QUrl &url);
#include "dolphin-drive-tree.h"
#include "dolphin-sidebar.h"
#include "dolphin-history-swipe.h"
#include "dolphin-pdf-preview.h"
#include "dolphin-location-trail.h"
#include "dolphin-theme.h"
#include "dolphin-header.h"
#include "dolphin-window-chrome.h"
#include "dolphin-search.h"
#include "dolphin-sort.h"
#include "dolphin-image-inspector.h"
#include "dolphin-studio-preview.h"
#include "dolphin-studio-navigation.h"
#include "dolphin-design-dialog.h"
#include "dolphin-quick-look.h"
#include "dolphin-folder-dialog.h"
#include "dolphin-context.h"
#include "dolphin-file-motion.h"

// Paint outside the buttons whose style can mask a native focus indicator.
// One transparent window child preserves both toolbar geometry and hit areas.
class DolphinFocusRing final : public QWidget
{
public:
    explicit DolphinFocusRing(QWidget *owner) : QWidget(owner)
    {
        setObjectName(QStringLiteral("DolphinFocusRing"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        hide();
    }

    void follow(QWidget *button)
    {
        if (!button || !button->isVisible() || !button->hasFocus()) {
            hide();
            return;
        }
        const QRect bounds(button->mapTo(parentWidget(), QPoint()), button->size());
        setGeometry(bounds.adjusted(-4, -4, 4, 4));
        show();
        raise();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(palette().link(), 2.0));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 10, 10);
    }
};

class DolphinFocusFeedback final : public QObject
{
public:
    explicit DolphinFocusFeedback(QWidget *window) : QObject(window), window(window), ring(new DolphinFocusRing(window))
    {
        qApp->installEventFilter(this);
        connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) { updateTarget(now); });
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        // A single observer sees every Qt event in the process. Skip
        // paint, hover, timer and model traffic before walking widget parents.
        switch (event->type()) {
        case QEvent::Shortcut:
            return resolvePaste(watched,static_cast<QShortcutEvent *>(event));
        case QEvent::ActionAdded: case QEvent::Show: case QEvent::Enter:
        case QEvent::FocusIn: case QEvent::MouseButtonPress:
        case QEvent::TouchBegin: case QEvent::KeyPress:
            break;
        case QEvent::Move: case QEvent::Resize: case QEvent::Hide:
            if (!ring || !target) return false;
            break;
        default: return false;
        }
        auto *widget = qobject_cast<QWidget *>(watched);
        // KDE advertises its hidden toolbar menu inside Dolphin's context
        // menus. Only detach that borrowed action from this particular popup.
        // Leave the shared action, service menus and shortcuts intact.
        if (event->type() == QEvent::ActionAdded && widget && widget->parentWidget() == window &&
            widget->inherits("DolphinContextMenu")) {
            auto *menu = qobject_cast<QMenu *>(widget);
            QPointer<QAction> action = static_cast<QActionEvent *>(event)->action();
            if (menu && action && action->parent() && action->parent()->inherits("KHamburgerMenuPrivate") &&
                window->findChild<QMenu *>(QStringLiteral("DolphinOverflowMenu"))) {
                connect(menu, &QMenu::aboutToShow, menu, [menu, action] {
                    if (action)
                        menu->removeAction(action);
                }, Qt::SingleShotConnection);
            }
            if (menu)
                DolphinContext::watch(menu, window);
        }
        if (event->type() == QEvent::Show && qobject_cast<QMenu *>(widget)) {
            // Menus are separate Qt windows, even when they have a parent.
            auto *owner = widget->parentWidget();
            while (owner && owner != window)
                owner = owner->parentWidget();
            if (owner == window || (!widget->parentWidget() && QApplication::activeWindow() == window))
                DolphinReveal::play(widget, DolphinReveal::Menu, 130);
        }
        if (!widget || widget == ring || widget->window() != window)
            return false;
        if (event->type() == QEvent::Show) {
            if (auto *bar = qobject_cast<QScrollBar *>(widget); bar && bar->orientation() == Qt::Vertical &&
                !bar->findChild<QObject *>(QStringLiteral("DolphinScrollFeedback"), Qt::FindDirectChildrenOnly))
                new DolphinScrollFeedback(bar);
            if (widget->objectName() == QLatin1String("DolphinSearchFilter"))
                DolphinReveal::play(widget, DolphinReveal::Filters, 180);
        }
        if ((event->type() == QEvent::Enter && qobject_cast<QToolButton *>(widget) &&
             (qobject_cast<QToolBar *>(widget->parentWidget()) || widget->objectName().startsWith("Dolphin")) &&
             widget->isEnabled()) ||
            (event->type() == QEvent::FocusIn && (widget->objectName() == QLatin1String("DolphinSearchInput") ||
                                                  widget->objectName() == QLatin1String("DolphinComputerFilter")))) {
            auto *ink = widget->findChild<QWidget *>(QStringLiteral("DolphinControlFeedback"), Qt::FindDirectChildrenOnly);
            (ink ? static_cast<DolphinInk *>(ink) : new DolphinInk(widget))->enter();
        }
        if (ring && target && (event->type() == QEvent::Move || event->type() == QEvent::Resize ||
                               event->type() == QEvent::Hide || event->type() == QEvent::Show) &&
            (widget == target || widget->isAncestorOf(target)) && needsRing(target))
            ring->follow(target);
        if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::TouchBegin) {
            setKeyboard(false);
        } else if (event->type() == QEvent::KeyPress) {
            const auto key = static_cast<QKeyEvent *>(event)->key();
            if (key != Qt::Key_Shift && key != Qt::Key_Control && key != Qt::Key_Alt && key != Qt::Key_Meta)
                setKeyboard(true);
        } else if (event->type() == QEvent::FocusIn) {
            const auto reason = static_cast<QFocusEvent *>(event)->reason();
            if (reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason || reason == Qt::ShortcutFocusReason)
                setKeyboard(true);
        }
        return false;
    }

private:
    QWidget *const window;
    QPointer<DolphinFocusRing> ring;
    QPointer<QWidget> target;
    bool keyboard = false;

    // Dolphin can leave its disabled-action shortcut registered after the
    // real Paste action becomes available. Qt alternates between both owners.
    // Resolve only that pair in the file view, without changing key bindings.
    bool resolvePaste(QObject *target, QShortcutEvent *event) const
    {
        if (!event->isAmbiguous() || QApplication::activeModalWidget() || QApplication::activePopupWidget())
            return false;
        auto *focus=QApplication::focusWidget();
        if (!focus || focus->window()!=window || !focus->isVisible() ||
            (!focus->inherits("KItemListContainer") && !focus->inherits("KItemListContainerViewport"))) return false;
        auto *view=focus->parentWidget();
        while (view && !view->inherits("DolphinView")) view=view->parentWidget();
        if (!view) return false;
        QAction *paste=nullptr;
        for (auto *action : window->actions()) {
            if (!action->isEnabled() || !action->isVisible() || !action->shortcuts().contains(event->key())) continue;
            if (action->objectName()!=QLatin1String("edit_paste")) return false;
            paste=action;
        }
        if (!paste) return false;
        for (auto *other : window->findChildren<QShortcut *>(QString(),Qt::FindDirectChildrenOnly)) {
            if ((target!=paste && target!=other) || !other->isEnabled() || !other->objectName().isEmpty() ||
                other->context()!=Qt::WindowShortcut || !other->keys().contains(event->key())) continue;
            event->accept();
            paste->trigger();
            return true;
        }
        return false;
    }

    static bool needsRing(const QWidget *widget)
    {
        const QString name = widget->objectName();
        return name == QLatin1String("DolphinNew") || name == QLatin1String("DolphinAddTab") ||
               name == QLatin1String("DolphinAllTabs");
    }

    void setKeyboard(bool enabled)
    {
        if (keyboard == enabled)
            return;
        keyboard = enabled;
        window->setProperty("dolphinKeyboardNavigation", enabled);
        updateTarget(QApplication::focusWidget());
        for (auto *area : window->findChildren<QAbstractScrollArea *>()) {
            if (area->isVisible() && area->inherits("KItemListContainer"))
                area->viewport()->update();
        }
    }

    void updateTarget(QWidget *now)
    {
        if (!keyboard || !now || now->window() != window ||
            (!qobject_cast<QAbstractButton *>(now) && !qobject_cast<QTabBar *>(now)))
            now = nullptr;
        if (target == now)
            return;
        apply(target, false);
        target = now;
        apply(target, true);
        if (ring)
            ring->follow(target && needsRing(target) ? target.data() : nullptr);
    }

    static void apply(QWidget *widget, bool enabled)
    {
        if (!widget)
            return;
        widget->setProperty("dolphinKeyboardFocus", enabled);
        widget->style()->unpolish(widget);
        widget->style()->polish(widget);
        widget->update();
    }
};

static qreal dolphinMotionScale()
{
    static const QSettings desktop(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/kdeglobals"), QSettings::IniFormat);
    const auto factor = desktop.value(QStringLiteral("KDE/AnimationDurationFactor"), 1.).toDouble();
    if (!designFlag("animations") || factor <= 0.)
        return 0.;
    const auto speed = designPreferences().value("motionSpeed").toString();
    const auto multiplier = speed == "fast" ? .65 : speed == "soft" ? 1.45 : speed == "slow" ? 3. : 1.;
    return qBound(.05, factor * multiplier, 6.);
}

static bool dolphinMotionEnabled(const QWidget *widget)
{
    return widget && widget->isVisible() && !widget->window()->isMinimized() &&
        dolphinMotionScale() > 0. &&
        widget->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, widget) > 0;
}

static int dolphinDuration(int ms)
{
    return qMax(1, qRound(ms * dolphinMotionScale()));
}

#include "dolphin-transfers.h"

class DolphinPageFade final : public QWidget
{
public:
    explicit DolphinPageFade(QWidget *page) : QWidget(page)
    {
        setObjectName(QStringLiteral("DolphinPageTransition"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
        fade.setEasingCurve(QEasingCurve::OutCubic);
        fade.setStartValue(.35);
        fade.setEndValue(0.);
        connect(&fade, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            if (!sweep) {
                update();
                return;
            }
            // Also erase the previous edge as the gradient retreats. Avoid
            // repainting unrelated file rows under the transparent remainder.
            const int span = qMin(width(), qCeil(washSpan(value.toReal())) + 1);
            const int dirty = qMax(lastSpan, span);
            lastSpan = span;
            update(sweep > 0 ? 0 : width() - dirty, 0, dirty, height());
        });
        connect(&fade, &QVariantAnimation::finished, this, &QWidget::hide);
    }

    void reveal(int direction=0)
    {
        fade.stop();
        const int duration = dolphinDuration(direction ? 165 : 155);
        if (direction) {
            // Repeated clicks should expose the latest folder immediately.
            const bool rapid = lastNavigation.isValid() && lastNavigation.elapsed() < duration;
            lastNavigation.start();
            if (rapid) {
                hide();
                return;
            }
        }
        lastSpan = 0;
        sweep=direction;
        QRect region=parentWidget()->rect();
        if (sweep) {
            // Paint a soft transition above the live viewport. A graphics
            // effect on the viewport itself invalidates a full-size pixmap
            // whenever KIO supplies a thumbnail or an icon changes.
            const int span=qMin(region.width(),qRound(560./devicePixelRatioF()));
            if (sweep>0) region.setWidth(span);
            else region.setLeft(region.right()+1-span);
        }
        setGeometry(region);
        show();
        raise();
        fade.setDuration(duration);
        fade.start();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        auto tint = palette().base().color();
        const qreal amount=fade.currentValue().toReal();
        tint.setAlphaF(amount);
        if (!sweep) {
            QPainter(this).fillRect(rect(), tint);
            return;
        }
        const int from=sweep>0?0:width();
        QLinearGradient wash(from,0,from+sweep*washSpan(amount),0);
        wash.setColorAt(0,tint);
        tint.setAlphaF(0);
        wash.setColorAt(1,tint);
        QPainter(this).fillRect(rect(),wash);
    }
private:
    qreal washSpan(qreal amount) const { return width() * (.32 + 1.94 * amount); }
    QElapsedTimer lastNavigation;
    int lastSpan = 0;
    int sweep=0;
    QVariantAnimation fade;
};

// Request transparency during construction, before Qt creates the native
// surface for session restoration. Recreating a Wayland surface later loses
// window-manager state, including the maximize request.
class DolphinWindowFormat final : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if ((event->type() == QEvent::ChildAdded || event->type() == QEvent::Polish)
            && object->isWidgetType() && object->inherits("DolphinMainWindow")) {
            auto *widget = static_cast<QWidget *>(object);
            if (!widget->testAttribute(Qt::WA_TranslucentBackground) &&
                !widget->testAttribute(Qt::WA_WState_Created))
                widget->setAttribute(Qt::WA_TranslucentBackground);
        }
        return false;
    }
};

static void prepareDolphinWindowFormat()
{
    if (layoutEnabled)
        qApp->installEventFilter(new DolphinWindowFormat(qApp));
}
Q_COREAPP_STARTUP_FUNCTION(prepareDolphinWindowFormat)

class WindowLayout : public QObject {
public:
    explicit WindowLayout(QMainWindow *owner)
        : QObject(owner), window(owner), refresh(this), revealSelection(this), searchRefresh(this)
    {
        // The inspector changes dock edges at a width breakpoint. Updating the
        // dock layout immediately keeps Qt from restarting its geometry animation.
        window->setAnimated(false);
        searchWidth.setParent(this);
        new DolphinFocusFeedback(window);
        toolbar = window->findChild<QToolBar *>(QStringLiteral("mainToolBar"));
        for (auto *candidate : window->findChildren<QTabWidget *>()) {
            if (candidate->inherits("DolphinTabWidget")) {
                tabs = candidate;
                break;
            }
        }
        for (auto *candidate : window->findChildren<KFilePlacesView *>()) {
            if (candidate->inherits("PlacesPanel")) {
                places = candidate;
                placesDock = qobject_cast<QDockWidget *>(candidate->parentWidget());
                break;
            }
        }
        previewDock = window->findChild<QDockWidget *>(QStringLiteral("infoDock"));
        refresh.setSingleShot(true);
        connect(&refresh, &QTimer::timeout, this, [this] { updateLayout(); });
        // DolphinView batches selectionChanged for up to several hundred
        // milliseconds. Coalesce the live changes for the small toolbar only.
        checkEmpty.setSingleShot(true);
        checkEmpty.setInterval(85);
        connect(&checkEmpty,&QTimer::timeout,this,[this]{ probeEmptyDirectory(); });
        batchRefresh.setSingleShot(true);
        connect(&batchRefresh, &QTimer::timeout, this, [this] {
            feedbackAttached=false;
            if (inComputer || inSearch) {
                if (feedback!=ClipboardFeedback::None) refresh.start();
                return;
            }
            auto *view = activeFileView();
            updateBatchBar(view, selectedCount(view));
        });
        revealSelection.setSingleShot(true);
        revealSelection.setInterval(90);
        connect(&revealSelection, &QTimer::timeout, this, [this] { keepCurrentSelectionVisible(); });
        window->installEventFilter(this);
        searchRefresh.setSingleShot(true);
        searchRefresh.setInterval(90);
        connect(&searchRefresh, &QTimer::timeout, this, [this] { updateSearchResults(); });
        setupTabs();
        setupCommandBar();
        initialFont = window->font();
        applyInterfaceOptions();
        if (tabBand && toolbar && commands) {
            for (auto *bar : {tabBand.data(), toolbar.data(), commands.data()})
                bar->installEventFilter(this);
            headerCheck.setSingleShot(true);
            connect(&headerCheck, &QTimer::timeout, this, [this] { restoreHeaderOrder(); });
        }
        for (const auto *name : {"go_back", "go_up"}) {
            if (auto *action = nativeAction(name))
                connect(action, &QAction::triggered, this, [this] { reverseNavigation.start(); });
        }
        // Some releases create the Places model in the first showEvent.
        // Leave the native dock intact until it can actually be shared.
        if (places)
            places->installEventFilter(this);
        setupFavorites();
        setupPreview();
        setupSelection();
        new DolphinContextCommands(window, [this](const QUrl &url) { openUrl(url); },
            [this](const QUrl &url) { showQuickLook(url); }, [this] { dismissClipboard(); });
        new DolphinQuickLookKeys(window, [this](QWidget *focus) -> QUrl {
            if (inComputer)
                return {};
            if (inSearch && searchPanel && (focus == searchPanel->list || searchPanel->list->isAncestorOf(focus)))
                return searchPanel->selectedUrl();
            auto *view = activeFileView();
            if (!view || !view->isAncestorOf(focus))
                return {};
            for (auto *parent = focus; parent && parent != view; parent = parent->parentWidget()) {
                if (parent->inherits("KItemListContainer")) {
                    return singleSelection(view, selectedCount(view));
                }
            }
            return {};
        }, [this](const QUrl &url) { showQuickLook(url); });
        if (tabs && fileFrame) {
            connect(tabs, &QTabWidget::currentChanged, this, [this](int index) {
                if (index < 0 || !fileFrame || !tabs || tabs->count() < 2 || !designFlag("fxTabs") || !dolphinMotionEnabled(fileFrame))
                    return;
                if (!pageFade)
                    pageFade = new DolphinPageFade(fileFrame);
                pageFade->reveal();
            });
        }
        updateLayout();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type()==QEvent::ContextMenu && watched->property("designHistory").toBool() &&
            designFlag("navigationHistory")) {
            auto *button = qobject_cast<QToolButton *>(watched);
            // Use Dolphin's own history for the active pane, including redirects.
            auto *menu = button ? button->menu() : nullptr;
            if (!menu && button && button->defaultAction()) menu=button->defaultAction()->menu();
            if (menu && button->isEnabled()) {
                menu->popup(button->mapToGlobal(QPoint(0,button->height())));
                return true;
            }
        }
        if (watched == window && event->type() == QEvent::WindowActivate && designFlag("updateBadge",false))
            syncUpdateBadge();
        if (watched==window && event->type()==DolphinRemovalEvent::kind()) {
            const auto *removal=static_cast<DolphinRemovalEvent *>(event);
            if (clipboardNotice && designFlag("selectionBubble") && designFlag("removalFeedback")) {
                removalName=noticeName(removal->name);
                removalVerb=removal->count==1 ? label(removal->trashed?"Moved to Trash":"Deleted")
                    : label(removal->trashed?"%1 moved to Trash":"%1 deleted").arg(removal->count);
                removalTimer.start(3000);
                refresh.start();
            }
            return true;
        }
        if (watched == window && event->type() == studioChangedEvent()) {
            applyInterfaceOptions();
            refresh.start();
        }
        if (watched == window && event->type() == QEvent::Paint && window->testAttribute(Qt::WA_TranslucentBackground)) {
            // WA_TranslucentBackground disables the usual palette fill.
            QPainter p(window);
            p.fillRect(window->rect(), window->palette().window());
        }
        if (watched == tabBand || watched == toolbar || watched == commands) {
            // A saved QMainWindow state can move whole rows after setupTabs().
            // Wait for all three geometries to settle before changing the layout.
            if ((event->type() == QEvent::Move || event->type() == QEvent::Show ||
                 event->type() == QEvent::Hide) && !headerCheck.isActive())
                headerCheck.start(0);
            return false;
        }
        if ((event->type() == QEvent::Show || event->type() == QEvent::Hide ||
             event->type() == QEvent::EnabledChange) && watched->property("dolphinTrashSource").toBool())
            refresh.start();
        if (event->type() == QEvent::Show && watched->property("dolphinConnectCommand").toBool()) {
            static_cast<QWidget *>(watched)->hide();
            return true;
        }
        if (watched == placesDock && (event->type() == QEvent::Resize || event->type() == QEvent::Move ||
                                      event->type() == QEvent::Show || event->type() == QEvent::Hide))
            syncSidebarDivider();
        if (sidebarDivider && (watched == sidebarInput || watched == sidebarDivider || watched == window) &&
            sidebarEvent(watched, event))
            return true;
        if (watched == places && !sidebar && event->type() == QEvent::Show)
            refresh.start();
        if (watched == window && (event->type() == QEvent::PaletteChange ||
                                  event->type() == QEvent::DevicePixelRatioChange)) {
            paletteDirty=true;
            refresh.start();
        } else if (watched == window && event->type() == QEvent::LayoutRequest && sharedChrome != unifiedNavigation())
            refresh.start();
        if (watched == window && resizeEdges[0] &&
            (event->type() == QEvent::WindowStateChange || event->type() == QEvent::Resize ||
             event->type() == QEvent::PaletteChange))
            syncWindowChrome();
        if (watched == nativePreview && event->type() == QEvent::Shortcut &&
            previewDock && previewDock->isVisible() && !previewDock->isFloating() && !inComputer) {
            togglePreview();
            return true;
        }
        if (watched == nativePaste && event->type() == QEvent::Shortcut &&
            (inComputer || currentLocation() == dolphinComputerUrl()))
            return true;
        if (inSearch && searchPanel && event->type() == QEvent::Shortcut &&
            (watched == nativeSelectAll || watched == nativeInvert) &&
            !qobject_cast<QLineEdit *>(QApplication::focusWidget())) {
            searchPanel->selectVisible(watched == nativeInvert);
            return true;
        }
        // Drive cards have their own view. Do not silently change the hidden folder.
        if (inComputer && event->type() == QEvent::Shortcut &&
            (watched == nativeGrid || watched == nativeDetails || watched == nativeCompact)) {
            if (watched != nativeCompact)
                chooseView(watched == nativeDetails);
            return true;
        }
        if (watched == nativeFind && event->type() == QEvent::Shortcut && searchInput && (customSearch || inComputer)) {
            focusSearch();
            return true;
        }
        if (watched == computerFilter && event->type() == QEvent::KeyPress &&
            static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
            const bool dismiss = computerFilter->text().isEmpty() || (sharedChrome && window->width() < 690);
            computerFilter->clear();
            if (dismiss && computerView) {
                searchExpanded = false;
                computerView->setFocus(Qt::ShortcutFocusReason);
                refresh.start();
            }
            return true;
        }
        if ((watched == searchInput || watched == computerFilter) && event->type() == QEvent::FocusIn)
            refresh.start();
        if ((watched == searchInput || watched == computerFilter) && event->type() == QEvent::FocusOut) {
            // Give the paths back to the panes after a click or Tab, without
            // discarding a draft when the user returns with the Find shortcut.
            const auto reason = static_cast<QFocusEvent *>(event)->reason();
            if (watched == searchInput && locationReplacedBySearch && !inSearch &&
                (reason == Qt::MouseFocusReason || reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason))
                searchExpanded = false;
            refresh.start();
        }
        if (watched == searchInput && event->type() == QEvent::KeyPress &&
            static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
            leaveSearch();
            return true;
        }
        if ((watched == fileArea || watched == fileFrame) && event->type() == QEvent::Close && tabs && tabs->count() == 1) {
            // Dolphin closes the tab widget's parent when the last tab is closed.
            // The quick-action footer made that parent the central file area.
            event->ignore();
            QTimer::singleShot(0, window, [owner = window] { owner->close(); });
            return true;
        }
        if (watched == emptyPlaceholder && emptyFolder && !emptyFolder->isHidden()) {
            if (event->type() == QEvent::Paint)
                return true;
            if (event->type() == QEvent::Show) {
                QTimer::singleShot(0, this, [this, placeholder = emptyPlaceholder] {
                    if (placeholder && placeholder == emptyPlaceholder && emptyFolder && !emptyFolder->isHidden())
                        placeholder->hide();
                });
            }
        }
        if (watched == previewHandle && compactPreview) {
            if (event->type() == QEvent::KeyPress) {
                const auto key = static_cast<QKeyEvent *>(event)->key();
                if (key == Qt::Key_Up || key == Qt::Key_Down) {
                    const int height = previewDock->height();
                    enlargePreview->setChecked(false);
                    compactHeight = qMax(122, height + (key == Qt::Key_Up ? 24 : -24));
                    window->resizeDocks({previewDock}, {compactPreviewHeight()}, Qt::Vertical);
                    return true;
                }
            }
            if (event->type() == QEvent::MouseButtonPress) {
                const auto *mouse = static_cast<QMouseEvent *>(event);
                if (mouse->button() == Qt::LeftButton) {
                    previewDragY = qRound(mouse->globalPosition().y());
                    previewDragHeight = previewDock->height();
                    return true;
                }
            } else if (event->type() == QEvent::MouseMove) {
                const auto *mouse = static_cast<QMouseEvent *>(event);
                if (mouse->buttons() & Qt::LeftButton) {
                    enlargePreview->setChecked(false);
                    compactHeight = qMax(122, previewDragHeight + previewDragY - qRound(mouse->globalPosition().y()));
                    window->resizeDocks({previewDock}, {compactPreviewHeight()}, Qt::Vertical);
                    return true;
                }
            }
        }
        if (((watched == navigatorSplit || watched->property("dolphinNavigatorPane").toBool()) &&
             event->type() == QEvent::ChildAdded) ||
            (event->type() == QEvent::Hide && watched->property("dolphinNavigatorPane").toBool()))
            refresh.start();
        switch (event->type()) {
        case QEvent::StyleChange:
        case QEvent::FontChange:
        case QEvent::Resize:
        case QEvent::Show:
        case QEvent::FocusIn:
            if (!refresh.isActive())
                refresh.start();
            break;
        default:
            break;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QMainWindow *const window;
    QTimer refresh;
    QTimer headerCheck;
    QTimer batchRefresh;
    QTimer revealSelection;
    QTimer searchRefresh;
    QSignalMapper loadingStarted;
    QSignalMapper loadingFinished;
    QSignalMapper nativeSearchChanges;
    QPointer<QToolBar> toolbar;
    QPointer<QToolBar> commands;
    QPointer<QSplitter> navigatorSplit;
    QPointer<QAction> navigatorPlacement;
    bool locationReplacedBySearch = false;
    QPointer<QObject> collection;
    QPointer<QTabWidget> tabs;
    QPointer<QToolBar> tabBand;
    QPointer<DolphinHeaderTabs> headerTabs;
    QPointer<QToolButton> allTabsButton;
    QPointer<QMenu> allTabsMenu;
    QPointer<DolphinLocationTrail> locationTrail;
    QList<QAction *> clipboardPlacements;
    QList<QPointer<QToolButton>> editButtons;
    QPointer<QToolButton> minimizeButton;
    QPointer<QToolButton> maximizeButton;
    QPointer<QToolButton> closeWindowButton;
    std::array<DolphinResizeEdge *, 8> resizeEdges{};
    QColor titleIconTint;
    qreal titleIconScale = 0;
    bool maximizeIconRestores = false;
    QPointer<QToolButton> createButton;
    QColor createInk;
    qreal createScale = 0;
    qint64 createIconKey = 0;
    QPointer<QToolButton> sortButton;
    QPointer<QToolButton> appearanceButton, designButton, compactDesign;
    QPointer<QAction> designEntry, toolbarGap;
    QHash<QString, QAction *> placements;
    QStringList renderedTools;
    bool orderInitialized = false;
    QList<QAction *> dividers;
    QPointer<QToolButton> previewButton;
    QPointer<QToolButton> searchShortcut;
    QPointer<QAction> searchClose;
    QPointer<QAction> searchEditPlacement;
    QPointer<QAction> searchButtonPlacement;
    QPointer<QAction> commandTail;
    QPointer<QAction> managePlacement;
    QPointer<QToolButton> manageDrives, manageClassic, undoDrive;
    QPointer<DolphinElidedLabel> driveMessage;
    QPointer<QWidgetAction> galleryOptions;
    QPointer<QAction> detailDensity;
    QPointer<QToolButton> compactButton;
    QPointer<QToolButton> pinButton;
    QPointer<QPushButton> pinFirst;
    QPointer<QAction> createPlacement;
    QPointer<QAction> sortPlacement;
    QPointer<QAction> previewPlacement;
    QPointer<QAction> trashPlacement;
    QPointer<QToolButton> trashButton;
    QPointer<QAction> searchGapPlacement;
    QPointer<QToolButton> enlargePreview;
    bool searchExpanded = false;
    QPointer<QSlider> zoom;
    QPointer<QAction> nativeFind, nativeGrid, nativeDetails, nativeCompact;
    QList<QPointer<QAction>> suspendedSplitActions;
    QPointer<QAction> nativeSelectAll;
    QPointer<QAction> nativeInvert;
    QPointer<QAction> nativePaste;
    bool pasteWasEnabled = false;
    struct ComputerAction {
        QPointer<QAction> action;
        bool enabled;
    };
    QList<ComputerAction> computerActions;
    QPointer<QLineEdit> searchInput;
    bool searchGrowing = false;
    DolphinTransition searchWidth{window, 180, [this](qreal) { refresh.start(); }};
    QPointer<QWidget> nativeArea;
    QPointer<DolphinSearchPanel> searchPanel;
    QStackedLayout *contentStack = nullptr;
    const DolphinSearchApi searchApi;
    const bool customSearch = designFlag("search") && searchApi.available();
    bool syncingSearch = false;
    QUrl observedSearchUrl;
    QPointer<QWidget> observedSearchView;
    bool inSearch = false;
    bool inComputer = false;
    bool restoreComputerPreview = false;
    QPointer<DolphinComputerView> computerView;
    QUrl motionLocation;
    QElapsedTimer reverseNavigation;
    QPointer<QLineEdit> computerFilter;
    QPointer<QToolButton> computerSort;
    QPointer<QToolButton> driveGrid, driveList;
    QPointer<QMenu> folderSortMenu;
    QPointer<QWidget> navigationFilterHost;
    QPointer<QAction> navigationFilterPlacement;
    QPointer<QHBoxLayout> titleRow;
    QPointer<QToolButton> footerGrid, footerList;
    QList<QAction *> onyxEdits;
    std::optional<bool> renderedComputer;
    bool sharedChrome = false;
    bool onyx = false;
    QPointer<QAction> computerTools;
    int driveCount = 0;
    int visibleDrives = 0;
    QString driveSummary, driveTrailSummary;
    QPointer<KFilePlacesView> places;
    QPointer<QDockWidget> placesDock;
    QPointer<DolphinSidebar> sidebar;
    QPointer<QWidget> favoriteHeader;
    QVBoxLayout *favoriteRows = nullptr;
    QList<QPair<QString, QPushButton *>> favoriteButtons;
    QPointer<QDockWidget> previewDock;
    QPointer<QWidget> previewMetadata;
    QPointer<QToolButton> previewDetails;
    QPointer<QAction> previewAction, nativePreview;
    bool previewClosing = false;
    QPointer<QAction> splitAction, splitShortcut;
    QPointer<QToolButton> gridButton;
    QPointer<QToolButton> listButton;
    QPointer<QToolButton> previewOpen;
    QPointer<QToolButton> previewShow;
    QPointer<QToolButton> previewMore;
    QPointer<DolphinImageInspector> imagePreview;
    QPointer<DolphinImageCaption> imageCaption;
    QPointer<DolphinPdfPreview> pdfPreview;
    QPointer<DolphinPdfTitle> pdfTitle;
    QPointer<QLabel> pdfBadge;
    QUrl lastPreviewedUrl;
    bool hasInteractivePdf = false;
    bool hasImage = false;
    std::optional<bool> compactSidebar;
    QPointer<DolphinPageFade> pageFade;
    QVariantAnimation sidebarMotion;
    QPointer<QWidget> sidebarDivider;
    struct SidebarDrag {
        int x;
        int width;
        int preferred;
        bool fromRail;
    };
    std::optional<SidebarDrag> sidebarDrag;
    QPointer<QWindow> sidebarInput;
    int wideSidebar = 200;
    bool previewSized = false;
    bool compactPreview = false;
    QPointer<QWidget> previewBody;
    std::optional<QSizePolicy> previewPanelPolicy;
    QPointer<QWidget> previewHandle;
    QPointer<QBoxLayout> compactPreviewRow;
    QList<QWidget *> previewWidgets;
    QList<QSize> previewMinimums;
    QList<QSizePolicy> previewPolicies;
    int compactHeight = 0; // A drag overrides the automatic height for this window.
    int previewDragY = 0;
    int previewDragHeight = 0;
    QPointer<TransferUI::Panel> transfers;
    QPointer<QAction> transferHistory;
    QPointer<QWidget> selectionBar;
    QPointer<QWidget> batchBar, batchView, batchSurface;
    QPointer<QLabel> batchCount;
    QPointer<QToolButton> batchCopy, batchTrash;
    enum class ClipboardFeedback { None, Copy, Cut };
    ClipboardFeedback feedback=ClipboardFeedback::None;
    int feedbackCount=0;
    QPointer<const QMimeData> feedbackSource;
    bool feedbackAttached=false;
    QString feedbackName, removalName, removalVerb;
    QTimer removalTimer;
    QPointer<QWidget> clipboardNotice;
    QPointer<QLabel> clipboardStatus, clipboardName;
    QList<QUrl> pressedUrls;
    QPointer<QWidget> fileArea;
    QPointer<QWidget> fileFrame;
    QPointer<QWidget> emptyFolder;
    QPointer<QToolButton> emptyCreate;
    QPointer<QLabel> emptyPlaceholder;
    QUrl checkedEmptyUrl;
    QTimer checkEmpty;
    QFutureWatcher<QPair<bool,bool>> emptyCheck;
    bool directoryEmpty = false, directoryWritable = false;
    bool probingEmpty = false;
    quint64 emptyRevision = 0;
    // Cache discovery only during a synchronous layout pass. A tab change,
    // a split or a redirected URL on the next event must always be observed.
    struct LayoutPass {
        QPointer<QWidget> view;
        QPointer<QWidget> navigator;
        bool checkedNavigator=false;
    };
    mutable QList<QPointer<QWidget>> observedNavigators;
    LayoutPass *pass = nullptr;
    QPointer<QLabel> selectionCount;
    QPointer<QLabel> selectionName;
    QList<QPointer<QWidget>> hiddenStatusBars;
    QPointer<QWidget> statusView;
    QMetaObject::Connection statusText;
    QList<QToolButton *> selectionButtons;

    QAction *toolbarAction(const char *name) const
    {
        for (const auto *bar : {toolbar.data(), commands.data()}) {
            if (!bar)
                continue;
            for (auto *action : bar->actions()) {
                if (action->objectName() == QLatin1String(name))
                    return action;
            }
        }
        return nullptr;
    }

    QAction *nativeAction(const char *name)
    {
        static const auto get = symbol<QAction *(*)(const void *, const QString &)>("_ZNK17KActionCollection6actionERK7QString");
        static const auto factory = symbol<void *(*)(void *)>("_ZN13KXmlGuiWindow10guiFactoryEv");
        static const auto clients = symbol<QList<const void *> (*)(const void *)>("_ZNK14KXMLGUIFactory7clientsEv");
        static const auto actions = symbol<QObject *(*)(const void *)>("_ZNK13KXMLGUIClient16actionCollectionEv");
        if (!get)
            return nullptr;
        if (!collection && factory && clients && actions) {
            if (auto *gui = factory(window)) {
                for (const auto *client : clients(gui)) {
                    auto *candidate = actions(client);
                    if (candidate && get(candidate, QStringLiteral("url_navigators"))) {
                        collection = candidate;
                        break;
                    }
                }
            }
        }
        return collection ? get(collection, QString::fromLatin1(name)) : nullptr;
    }

    bool activate(const char *name)
    {
        const QString actionName = QString::fromLatin1(name);
        for (auto *object : window->children()) {
            if (object->metaObject()->indexOfMethod("activateAction(QString)") >= 0) {
                bool result = false;
                QMetaObject::invokeMethod(object, "activateAction", Qt::DirectConnection,
                                          Q_RETURN_ARG(bool, result), Q_ARG(QString, actionName));
                return result;
            }
        }
        return false;
    }

    template<class Button = QToolButton>
    QToolButton *iconButton(QWidget *parent, const char *name, const char *icon, const char *title)
    {
        auto *button = new Button(parent);
        button->setObjectName(QString::fromLatin1(name));
        button->setIcon(QIcon::fromTheme(QString::fromLatin1(icon)));
        button->setIconSize(QSize(16, 16));
        button->setText(label(title));
        button->setToolTip(label(title));
        button->setAccessibleName(label(title));
        button->setFocusPolicy(Qt::StrongFocus);
        button->setAutoRaise(true);
        return button;
    }

    void toggleWindowSize()
    {
        if (window->isMaximized() || window->isFullScreen())
            window->showNormal();
        else
            window->showMaximized();
    }

    QIcon windowIcon(const char *shape, const char *fallback) const
    {
        const QString file = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
            QStringLiteral("icons/Adwaita/symbolic/ui/window-") +
            QString::fromLatin1(shape) + QStringLiteral("-symbolic.svg"));
        const QIcon original(file);
        auto pixmap = original.pixmap(QSize(17, 17), window->devicePixelRatioF());
        if (pixmap.isNull())
            return QIcon::fromTheme(QString::fromLatin1(fallback));
        QPainter color(&pixmap);
        color.setCompositionMode(QPainter::CompositionMode_SourceIn);
        color.fillRect(QRectF(QPointF(), pixmap.deviceIndependentSize()), window->palette().windowText());
        color.end();
        return QIcon(pixmap);
    }

    void syncWindowChrome()
    {
        if (!maximizeButton)
            return;
        const bool maximized = window->isMaximized() || window->isFullScreen();
        const auto title = label(maximized ? "Restore window" : "Maximize window");
        if (maximizeButton->accessibleName() != title) {
            maximizeButton->setToolTip(title);
            maximizeButton->setAccessibleName(title);
        }
        const auto tint = window->palette().color(QPalette::WindowText);
        const qreal dpr = window->devicePixelRatioF();
        if (tint != titleIconTint || dpr != titleIconScale || maximizeIconRestores != maximized) {
            minimizeButton->setIcon(windowIcon("minimize", "window-minimize"));
            maximizeButton->setIcon(windowIcon(maximized ? "restore" : "maximize", maximized ? "window-restore" : "window-maximize"));
            closeWindowButton->setIcon(windowIcon("close", "window-close"));
            titleIconTint = tint;
            titleIconScale = dpr;
            maximizeIconRestores = maximized;
        }
        const int w = window->width();
        const int h = window->height();
        constexpr int edge = 5;
        constexpr int corner = DolphinResizeEdge::Radius + 1;
        const std::array<QRect, 8> bounds{
            QRect(0, 0, corner, corner), QRect(w - corner, 0, corner, corner),
            QRect(w - corner, h - corner, corner, corner), QRect(0, h - corner, corner, corner),
            QRect(corner, 0, qMax(0, w - 2 * corner), edge),
            QRect(w - edge, corner, edge, qMax(0, h - 2 * corner)),
            QRect(corner, h - edge, qMax(0, w - 2 * corner), edge),
            QRect(0, corner, edge, qMax(0, h - 2 * corner))
        };
        for (size_t i = 0; i < resizeEdges.size(); ++i) {
            auto *strip = resizeEdges[i];
            if (strip->geometry() != bounds[i])
                strip->setGeometry(bounds[i]);
            if (strip->isHidden() == !maximized)
                strip->setVisible(!maximized);
            if (!maximized && window->isVisible())
                strip->raise();
        }
    }

    void installWindowControls(QWidget *header, QHBoxLayout *row)
    {
        window->setWindowFlag(Qt::FramelessWindowHint, true);
        auto *drag = new DolphinTitleDragArea(header, window, [this] { toggleWindowSize(); });
        row->addWidget(drag, 1);
        computerFilter = new QLineEdit(header);
        computerFilter->setObjectName(QStringLiteral("DolphinComputerFilter"));
        computerFilter->setPlaceholderText(label("Filter drives"));
        computerFilter->setAccessibleName(computerFilter->placeholderText());
        computerFilter->addAction(QIcon::fromTheme(QStringLiteral("system-search-symbolic")), QLineEdit::LeadingPosition);
        computerFilter->setClearButtonEnabled(true);
        computerFilter->setMaxLength(256);
        computerFilter->installEventFilter(this);
        computerFilter->hide();
        connect(computerFilter, &QLineEdit::textChanged, this, [this](const QString &text) {
            if (computerView)
                computerView->setFilter(text);
        });
        titleRow = row;
        row->addWidget(computerFilter);
        minimizeButton = iconButton(header, "DolphinWindowMinimize", "window-minimize", "Minimize window");
        maximizeButton = iconButton(header, "DolphinWindowMaximize", "window-maximize", "Maximize window");
        closeWindowButton = iconButton(header, "DolphinWindowClose", "window-close", "Close window");
        for (auto *button : {minimizeButton.data(), maximizeButton.data(), closeWindowButton.data()}) {
            button->setProperty("dolphinWindowControl", true);
            button->setFixedSize(30, 32);
            row->addWidget(button);
        }
        connect(minimizeButton, &QToolButton::clicked, window, &QWidget::showMinimized);
        connect(maximizeButton, &QToolButton::clicked, this, [this] { toggleWindowSize(); });
        connect(closeWindowButton, &QToolButton::clicked, window, &QWidget::close);
        resizeEdges = {
            new DolphinResizeEdge(window, Qt::LeftEdge | Qt::TopEdge, Qt::SizeFDiagCursor),
            new DolphinResizeEdge(window, Qt::RightEdge | Qt::TopEdge, Qt::SizeBDiagCursor),
            new DolphinResizeEdge(window, Qt::RightEdge | Qt::BottomEdge, Qt::SizeFDiagCursor),
            new DolphinResizeEdge(window, Qt::LeftEdge | Qt::BottomEdge, Qt::SizeBDiagCursor),
            new DolphinResizeEdge(window, Qt::TopEdge, Qt::SizeVerCursor),
            new DolphinResizeEdge(window, Qt::RightEdge, Qt::SizeHorCursor),
            new DolphinResizeEdge(window, Qt::BottomEdge, Qt::SizeVerCursor),
            new DolphinResizeEdge(window, Qt::LeftEdge, Qt::SizeHorCursor)
        };
        syncWindowChrome();
    }

    void focusSearch()
    {
        if (inComputer && computerFilter) {
            if (sharedChrome) {
                searchExpanded = true;
                updateNavigation();
            }
            computerFilter->setFocus(Qt::ShortcutFocusReason);
            computerFilter->selectAll();
            return;
        }
        if (!customSearch) {
            if (nativeFind)
                nativeFind->trigger();
            return;
        }
        searchExpanded = true;
        updateNavigation();
        searchInput->setFocus(Qt::ShortcutFocusReason);
        searchInput->selectAll();
    }

    void updateNavigation()
    {
        if (!searchInput)
            return;
        if (navigatorSplit && navigatorSplit->count() > 0) {
            for (int i = 0; i < navigatorSplit->count(); ++i) {
                auto *pane = navigatorSplit->widget(i);
                // Dolphin owns one command per navigation pane. Keep it
                // connected to KDE, without taking space from the path.
                if (auto *button = connectCommand(pane); button && !button->property("dolphinConnectCommand").toBool()) {
                    button->setProperty("dolphinConnectCommand", true);
                    button->installEventFilter(this);
                    button->hide();
                }
                if (!pane->property("dolphinNavigatorPane").toBool()) {
                    pane->setProperty("dolphinNavigatorPane", true);
                    pane->installEventFilter(this);
                }
            }
            const auto *secondary = navigatorSplit->widget(1);
            const bool single = !secondary || secondary->isHidden();
            auto *layout = navigatorSplit->widget(0)->layout();
            const auto *primary = layout && layout->count() == 6 ? layout->itemAt(1)->widget() : nullptr;
            if (primary && primary->inherits("KUrlNavigator")) {
                for (int index : {0, 5}) {
                    if (auto *spacer = layout->itemAt(index)->widget(); spacer && spacer->isHidden() != single)
                        spacer->setVisible(!single);
                }
            }
        }
        const bool narrow = window->width() < 690;
        // A click in a wide field bypasses focusSearch(). Keep the same editor
        // and its draft through a resize, even while the window loses activation.
        const auto *editor = inComputer ? computerFilter.data() : searchInput.data();
        const bool editing = editor && (window->focusWidget() == editor || !editor->text().isEmpty());
        const bool expanded = searchExpanded || editing;
        // The two native paths plus the editor cannot fit on a narrow split.
        // Temporarily give the paths' slot to the active editor. Keep a draft
        // without hiding navigation when focus has moved to the other pane.
        const bool tightSplit = narrow && splitVisible() && navigatorPlacement;
        const bool showDraft = editing && (!tightSplit || window->focusWidget() == editor);
        const bool inlineSearch = customSearch && !inComputer && (!narrow || searchExpanded || showDraft || inSearch);
        const bool replacePaths = tightSplit && inlineSearch;
        if (replacePaths != locationReplacedBySearch) {
            locationReplacedBySearch = replacePaths;
            if (navigatorPlacement)
                navigatorPlacement->setVisible(!replacePaths);
        }
        const auto *extraPath = navigatorSplit && navigatorSplit->count() > 1 ? navigatorSplit->widget(1) : nullptr;
        const bool labelSearch = narrow && window->width() >= 560 && (!extraPath || extraPath->isHidden());
        const auto searchStyle = labelSearch ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly;
        if (searchShortcut->toolButtonStyle() != searchStyle)
            searchShortcut->setToolButtonStyle(searchStyle);
        const int shortcutWidth = labelSearch ? qMax(114, searchShortcut->fontMetrics().horizontalAdvance(label("Find")) + 42)
                                              : navigationFieldHeight;
        if (searchShortcut->width() != shortcutWidth)
            searchShortcut->setFixedWidth(shortcutWidth);
        const int baseWidth = replacePaths ? qMax(108, window->width() - 150) :
            narrow ? qBound(108, window->width() * 3 / 8 + 6, 225) :
            onyx ? qBound(190, window->width() / 4, 310) : qBound(175, window->width() / 5, 230);
        // Avoid compressing split navigators or moving a compact shortcut.
        const bool grow = !narrow && !splitVisible() && editor && editor->hasFocus() &&
                          window->width() >= 850 && (!inComputer || sharedChrome);
        if (grow != searchGrowing) {
            searchGrowing = grow;
            searchWidth.move(grow ? 1. : 0., !narrow);
        }
        const int width = baseWidth + (!narrow && !splitVisible() ? qRound(searchWidth.value() * 48.) : 0);
        const bool driveField = sharedChrome && inComputer && (!narrow || expanded);
        if (sharedChrome && computerFilter) {
            if (navigationFilterHost->minimumWidth() != width)
                navigationFilterHost->setFixedWidth(width);
            if (computerFilter->minimumWidth() != width)
                computerFilter->setFixedWidth(width);
            const auto full = computerFilter->accessibleName();
            computerFilter->setPlaceholderText(width < computerFilter->fontMetrics().horizontalAdvance(full) + 52 ?
                                                label("Filter") : full);
        }
        if (onyx && !inComputer) {
            const auto url = currentLocation();
            const auto folder = (inSearch ? searchBase(url) : url).fileName();
            const auto hint = folder.isEmpty() ? label("Find") : label("Search in %1").arg(folder);
            searchInput->setPlaceholderText(searchInput->fontMetrics().elidedText(hint, Qt::ElideMiddle, width - 46));
        } else if (searchInput->placeholderText() != label("Find")) {
            searchInput->setPlaceholderText(label("Find"));
        }
        // A fixed width from the previous resize can overflow before this
        // deferred layout pass, which also takes focus away from the editor.
        if (replacePaths) {
            if (searchInput->minimumWidth() != 108)
                searchInput->setMinimumWidth(108);
            if (searchInput->maximumWidth() != QWIDGETSIZE_MAX)
                searchInput->setMaximumWidth(QWIDGETSIZE_MAX);
        } else if (searchInput->minimumWidth() != width || searchInput->maximumWidth() != width) {
            searchInput->setFixedWidth(width);
        }
        if (searchEditPlacement->isVisible() != inlineSearch)
            searchEditPlacement->setVisible(inlineSearch);
        navigationFilterPlacement->setVisible(driveField);
        if (sharedChrome) {
            const auto shortcut = inComputer ? label("Filter drives") : label("Find (Ctrl+F)");
            searchShortcut->setAccessibleName(shortcut);
            searchShortcut->setToolTip(shortcut);
            searchShortcut->setText(inComputer ? label("Filter") : label("Find"));
        }
        searchButtonPlacement->setVisible(!inlineSearch && !driveField && (!inComputer || sharedChrome));
        searchGapPlacement->setVisible(!inComputer || sharedChrome);
        if (searchClose)
            searchClose->setVisible(expanded || inSearch);

        auto *navigator = activeNavigator();
        if (!navigator)
            return;
        if (!locationTrail || locationTrail->parentWidget() != navigator) {
            if (locationTrail) {
                locationTrail->sync({}, false, false);
                delete locationTrail.data();
            }
            locationTrail = new DolphinLocationTrail(navigator, [this](const QUrl &url) { openUrl(url); },
                [this] { activate("editable_location"); }, [this](const QUrl &url, QDropEvent *event, QWidget *target) {
                    static const auto drop = symbol<void (*)(void *, const QUrl &, QDropEvent *, QWidget *)>(
                        "_ZN11DolphinView8dropUrlsERK4QUrlP10QDropEventP7QWidget");
                    if (auto *view = activeFileView(); view && drop)
                        drop(view, url, event, target);
                });
            if (!navigator->property("dolphinTrailObserved").toBool()) {
                navigator->setProperty("dolphinTrailObserved", true);
                navigator->installEventFilter(this);
                QObject::connect(navigator, SIGNAL(editableStateChanged(bool)), &refresh, SLOT(start()));
                QObject::connect(navigator, SIGNAL(urlChanged(QUrl)), &refresh, SLOT(start()), Qt::UniqueConnection);
            }
        }
        const auto *secondary = navigatorSplit ? navigatorSplit->widget(1) : nullptr;
        const auto url = currentLocation();
        const bool searching = customSearch && url.scheme() == QLatin1String("filenamesearch");
        static const auto editable = symbol<bool (*)(const void *)>("_ZNK13KUrlNavigator13isUrlEditableEv");
        static const auto badge = symbol<QWidget *(*)(const void *)>("_ZNK13KUrlNavigator11badgeWidgetEv");
        const auto *indicator = badge ? badge(navigator) : nullptr;
        locationTrail->sync(searching ? searchBase(url) : url,
                            (!secondary || secondary->isHidden() || inComputer) && editable && !editable(navigator) &&
                                (!indicator || !indicator->isVisible() || searching || inComputer), searching || inComputer);
        if (inComputer)
            locationTrail->setDriveTotal(driveTrailSummary);
    }

    void restoreHeaderOrder()
    {
        if (!tabBand || !toolbar || !commands || !window->isVisible())
            return;
        // Older saved layouts can have either internal row unchecked.
        // Leave the native toolbar and the compact This PC layout alone.
        if (tabBand->isHidden())
            tabBand->show();
        if (commands->isHidden() && (!inComputer || sharedChrome))
            commands->show();
        if (!toolbar->isVisible())
            return;
        // Keep the native navigation widget and all user docks. Only repair
        // misplaced rows, including a command bar revealed on leaving This PC.
        const auto top = Qt::TopToolBarArea;
        const bool moveNavigation = window->toolBarArea(toolbar) != top;
        const bool moveTabs = moveNavigation || window->toolBarArea(tabBand) != top ||
                              tabBand->geometry().bottom() >= toolbar->y();
        const bool moveCommands = moveNavigation || window->toolBarArea(commands) != top ||
                                  (commands->isVisible() && toolbar->geometry().bottom() >= commands->y());
        if (moveNavigation)
            window->addToolBar(top, toolbar);
        if (moveTabs) {
            window->insertToolBar(toolbar, tabBand);
            window->insertToolBarBreak(toolbar);
        }
        if (moveCommands) {
            window->addToolBar(top, commands);
            window->insertToolBarBreak(commands);
        }
    }

    QToolBar *createHeaderBar(const QString &name)
    {
        auto *bar = new QToolBar(window);
        bar->setObjectName(name);
        bar->setMovable(false);
        bar->setFloatable(false);
        // Qt lists toolbars in the window popup. These two rows belong to
        // the layout, so only expose the native toolbar and panel toggles.
        bar->toggleViewAction()->setVisible(false);
        return bar;
    }

    void setupTabs()
    {
        if (!tabs || !toolbar)
            return;
        auto *band = createHeaderBar(QStringLiteral("DolphinTabBand"));
        tabBand = band;
        auto *header = new QWidget(band);
        header->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        auto *row = new QHBoxLayout(header);
        // Keep the bottom of the active tab flush with the navigation band.
        row->setContentsMargins(9, 9, 9, 0);
        row->setSpacing(4);
        headerTabs = new DolphinHeaderTabs(header, tabs,
            [this](const QUrl &url) { openUrl(url); }, [this] { refresh.start(); },
            [this](const QUrl &url) { openDriveTab(url); });
        headerTabs->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        headerTabs->setFixedHeight(headerTabs->preferredHeight());
        row->addWidget(headerTabs, 0, Qt::AlignBottom);
        auto *addTab = iconButton(header, "DolphinAddTab", "list-add-symbolic", "New tab (Ctrl+T)");
        addTab->setFixedSize(32, 32);
        row->addWidget(addTab);
        allTabsButton = iconButton(header, "DolphinAllTabs", "view-list-details-symbolic", "All tabs");
        allTabsButton->setFixedSize(52, 30);
        allTabsButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        row->addWidget(allTabsButton);
        allTabsMenu = new QMenu(allTabsButton);
        allTabsMenu->setObjectName(QStringLiteral("DolphinAllTabsMenu"));
        allTabsMenu->setMinimumWidth(245);
        allTabsMenu->setToolTipsVisible(true);
        connect(allTabsButton, &QToolButton::clicked, this, [this] { showAllTabs(); });
        installWindowControls(header, row);
        connect(addTab, &QToolButton::clicked, this, [this] { activate("new_tab"); });
        band->addWidget(header);
        window->insertToolBar(toolbar, band);
        window->insertToolBarBreak(toolbar);
        tabs->setTabBarAutoHide(false);
        tabs->tabBar()->hide();
        syncHeaderTabs();
        connect(tabs, &QTabWidget::currentChanged, &refresh, qOverload<>(&QTimer::start));
        QObject::connect(tabs, SIGNAL(tabCountChanged(int)), &refresh, SLOT(start()));
        tabs->installEventFilter(this);
        tabs->tabBar()->installEventFilter(this);
    }

    void syncHeaderTabs()
    {
        // The layout also reserves the system buttons and the minimum window drag area.
        const bool tabFilter = inComputer && !sharedChrome;
        const int filterWidth = tabFilter ? qBound(96, window->width() / 4, 236) : 0;
        if (tabFilter) {
            if (computerFilter->width() != filterWidth)
                computerFilter->setFixedWidth(filterWidth);
            const auto full = computerFilter->accessibleName();
            const bool shortPrompt = filterWidth < computerFilter->fontMetrics().horizontalAdvance(full) + 52;
            const auto prompt = shortPrompt ? label("Filter") : full;
            if (computerFilter->placeholderText() != prompt)
                computerFilter->setPlaceholderText(prompt);
        }
        const int available = qMax(92, window->width() - 189 - (tabFilter ? filterWidth + 4 : 0));
        headerTabs->sync(available, window->width() < 690, currentLocation());
        const int height = headerTabs->preferredHeight();
        const int extra = designPreferences().value("padding").toInt();
        const bool slim = designSlim(window);
        const bool tight = sharedChrome || inComputer;
        const int top = (slim ? 4 : tight ? 5 : 9) + extra;
        if (tabFilter && computerFilter->height() != qMin(30, height - 4))
            computerFilter->setFixedHeight(qMin(30, height - 4));
        if (tabBand->minimumHeight() != height + top || headerTabs->height() != height) {
            headerTabs->parentWidget()->layout()->setContentsMargins(9, top, 9, 0);
            headerTabs->setFixedHeight(height);
            tabBand->setFixedHeight(height + top);
        }
        // QToolBarLayout uses its left margin to position the row vertically.
        // Set all four edges together so the last pixels are never clipped.
        for (auto *bar : {toolbar.data(), commands.data()}) {
            if (!bar || !bar->layout())
                continue;
            const int inset = slim ? 2 : tight ? 3 : 7;
            const QMargins margins(inset, inset, inset, inset);
            if (bar->layout()->contentsMargins() != margins)
                bar->layout()->setContentsMargins(margins);
        }
        const int nav = navigationFieldHeight + (slim ? 6 : tight ? 8 : 16) + extra;
        if (toolbar && toolbar->minimumHeight() != nav)
            toolbar->setFixedHeight(nav);
        const int actions = (slim ? 39 : sharedChrome ? 41 : 49) + extra;
        if (commands && commands->minimumHeight() != actions)
            commands->setFixedHeight(actions);
        headerTabs->configureMenuButton(allTabsButton);
        const int switchWidth = tight && allTabsButton->text().isEmpty() ? 28 : 52;
        if (allTabsButton->width() != switchWidth)
            allTabsButton->setFixedWidth(switchWidth);
        headerTabs->fitVisibleTabs();
    }

    void showAllTabs()
    {
        if (!tabs || !headerTabs)
            return;
        auto *menu = allTabsMenu.data();
        auto *button = allTabsButton.data();
        menu->clear();
        auto *current = headerTabs->fillMenu(menu);
        const int left = button->width() - qMax(menu->minimumWidth(), menu->sizeHint().width());
        menu->popup(button->mapToGlobal(QPoint(left, button->height() + 3)));
        menu->setActiveAction(current);
    }

    void setupCommandBar()
    {
        if (!toolbar)
            return;
        toolbar->setMovable(false);
        toolbar->setFloatable(false);
        toolbar->setIconSize(QSize(16, 16));
        toolbar->setFixedHeight(navigationFieldHeight + 16);
        commands = createHeaderBar(QStringLiteral("DolphinCommands"));
        commands->setIconSize(QSize(16, 16));
        commands->setFixedHeight(49);
        commands->setContentsMargins(4, 0, 4, 0);
        window->addToolBarBreak(Qt::TopToolBarArea);
        window->addToolBar(Qt::TopToolBarArea, commands);

        const auto original = toolbar->actions();
        QList<QAction *> additional;
        for (auto *action : original) {
            const auto name = action->objectName();
            if (name == QLatin1String("go_back") || name == QLatin1String("go_forward") ||
                name == QLatin1String("go_up") || name == QLatin1String("view_redisplay") ||
                name == QLatin1String("url_navigators"))
                continue;
            toolbar->removeAction(action);
            if (!action->isSeparator() && name != QLatin1String("toggle_search") && name != QLatin1String("search") &&
                name != QLatin1String("hamburger_menu") && name != QLatin1String("view_settings") &&
                name != QLatin1String("new_menu") && name != QLatin1String("split_view") &&
                name != QLatin1String("edit_cut") && name != QLatin1String("edit_copy") && name != QLatin1String("edit_paste"))
                additional.append(action);
        }
        auto *location = toolbarAction("url_navigators");
        navigatorPlacement = location;
        navigatorSplit = qobject_cast<QSplitter *>(toolbar->widgetForAction(location));
        if (navigatorSplit) {
            navigatorSplit->setFixedHeight(navigationFieldHeight);
            navigatorSplit->installEventFilter(this);
        }
        if (auto *up = nativeAction("go_up"); up && !toolbar->actions().contains(up))
            toolbar->insertAction(location, up);
        if (auto *reload = nativeAction("view_redisplay")) {
            toolbar->removeAction(reload);
            toolbar->insertAction(location, reload);
            if (auto *button = qobject_cast<QToolButton *>(toolbar->widgetForAction(reload))) {
                button->setObjectName(QStringLiteral("DolphinRefresh"));
                button->setIcon(QIcon::fromTheme(QStringLiteral("view-refresh-symbolic"), reload->icon()));
                button->setAccessibleName(label("Refresh (F5)"));
                button->setToolTip(button->accessibleName());
            }
        }
        for (const auto *name : {"go_back", "go_forward", "go_up", "view_redisplay"}) {
            if (auto *action = toolbarAction(name)) {
                if (auto *button = toolbar->widgetForAction(action)) {
                    button->setProperty("dolphinNavigationButton", true);
                    if (action->objectName()=="go_back" || action->objectName()=="go_forward") {
                        button->setProperty("designHistory",true);
                        button->installEventFilter(this);
                    }
                    button->setFixedSize(30, 32);
                }
            }
        }

        if (auto *create = nativeAction("new_menu")) {
            create->setIconText(label("New"));
            // Only hide our placement on This PC. The native action also lives in other menus.
            createButton = new OnyxMenuButton(commands);
            createButton->setDefaultAction(create);
            createButton->setAutoRaise(true);
            createPlacement = commands->addWidget(createButton);
            createButton->setObjectName(QStringLiteral("DolphinNew"));
            createButton->setAccessibleName(label("New"));
            createButton->setPopupMode(QToolButton::InstantPopup);
        }
        const auto addDivider = [this] {
            auto *separator = new QWidget(commands);
            separator->setFixedWidth(9);
            separator->setAttribute(Qt::WA_TransparentForMouseEvents);
            auto *middle = new QHBoxLayout(separator);
            middle->setContentsMargins(0, 0, 0, 0);
            auto *line = new QFrame(separator);
            line->setObjectName(QStringLiteral("DolphinCommandSeparator"));
            line->setFixedSize(1, 18);
            middle->addWidget(line, 0, Qt::AlignCenter);
            dividers << commands->addWidget(separator);
        };
        addDivider();
        for (const auto &[id, icon, caption] : std::array<std::array<const char *, 3>, 3>{{
                 {{"edit_cut", "edit-cut-symbolic", "Cut"}},
                 {{"edit_copy", "edit-copy-symbolic", "Copy"}},
                 {{"edit_paste", "edit-paste-symbolic", "Paste"}},
             }}) {
            if (auto *action = nativeAction(id)) {
                auto *button = iconButton(commands, "DolphinClipboard", icon, caption);
                button->setDefaultAction(action);
                button->setAccessibleName(label(caption));
                button->setToolButtonStyle(Qt::ToolButtonIconOnly);
                button->setFixedSize(30, 30);
                auto *slot = commands->addWidget(button);
                placements[QString::fromLatin1(id).mid(5)] = slot;
                clipboardPlacements.append(slot);
                editButtons.append(button);
            }
        }
        for (auto *id : {"renamefile", "movetotrash"}) {
            if (auto *action = nativeAction(id)) {
                auto *button = new QToolButton(commands);
                button->setObjectName(QStringLiteral("DolphinClipboard"));
                button->setDefaultAction(action);
                button->setAutoRaise(true);
                button->setFixedSize(30, 30);
                auto *slot = commands->addWidget(button);
                slot->setVisible(false);
                placements[QLatin1String(id) == "renamefile" ? "rename" : "trash"] = slot;
                onyxEdits.append(slot);
                editButtons.append(button);
            }
        }
        addDivider();
        if (auto *sort = nativeAction("sort")) {
            sortButton = iconButton<OnyxMenuButton>(commands, "DolphinSort", "view-sort-ascending-symbolic", "Sort");
            if (auto *menu = sort->menu()) {
                menu->setProperty("dolphinSortMenu", true);
                folderSortMenu = DolphinSortMenu::create(menu, sortButton);
                sortButton->setMenu(folderSortMenu);
            }
            sortButton->setPopupMode(QToolButton::InstantPopup);
            sortPlacement = commands->addWidget(sortButton);
        }
        setupAppearanceMenu();
        designButton = studioButton(commands);
        placements["design"] = commands->addWidget(designButton);
        placements["new"] = createPlacement;
        placements["sort"] = sortPlacement;
        for (const auto &[key,id] : std::array<std::pair<const char *,const char *>,3>{
             {{"terminal","open_terminal"},{"hidden","show_hidden_files"},{"split","split_view"}}}) {
            if (auto *a = nativeAction(id)) {
                auto *control = new QToolButton(commands);
                control->setDefaultAction(a);
                control->setAutoRaise(true);
                placements[key] = commands->addWidget(control);
                placements[key]->setVisible(false);
            }
        }
        trashButton = iconButton(commands, "DolphinTrashCommand", "edit-delete", "Empty Trash");
        trashPlacement = commands->addWidget(trashButton);
        trashPlacement->setVisible(false);
        connect(trashButton, &QToolButton::clicked, this, [this] {
            // Resolve again after a tab or split-pane change. Only Dolphin
            // owns the confirmation dialog and the actual trash operation.
            if (auto *source = activeTrashCommand(); source && source->isEnabled())
                source->click();
        });
        restoreTrash = iconButton(commands, "DolphinRestoreTrash", "edit-undo", "Restore");
        restorePlacement = commands->addWidget(restoreTrash);
        restorePlacement->setVisible(false);
        connect(restoreTrash,&QToolButton::clicked,this,[this]{ confirmRestore(); });
        trashSummary = new QLabel(commands);
        trashSummary->setObjectName("DolphinTrashSummary");
        trashSummary->setTextFormat(Qt::PlainText);
        trashSummary->setContentsMargins(8,0,6,0);
        summaryPlacement = commands->addWidget(trashSummary);
        summaryPlacement->setVisible(false);
        for (auto *action : additional) {
            if (!commands->actions().contains(action))
                commands->addAction(action);
        }
        // The Preview and More buttons are a single trailing group. Let
        // this gap disappear completely before hiding the clipboard group.
        auto *gap = new QWidget(commands);
        gap->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
        gap->setMinimumWidth(0);
        toolbarGap = commands->addWidget(gap);
        setupOverflowMenu();

        auto *searchGap = new QWidget(toolbar);
        searchGap->setFixedWidth(6);
        searchGapPlacement = toolbar->addWidget(searchGap);
        searchInput = new QLineEdit(toolbar);
        searchInput->setObjectName(QStringLiteral("DolphinSearchInput"));
        searchInput->setPlaceholderText(label("Find"));
        searchInput->setAccessibleName(label("Search files"));
        searchInput->setMaxLength(2048);
        searchInput->setFixedHeight(navigationFieldHeight);
        searchInput->addAction(QIcon::fromTheme(QStringLiteral("system-search-symbolic")), QLineEdit::LeadingPosition);
        searchClose = searchInput->addAction(QIcon::fromTheme(QStringLiteral("window-close-symbolic")), QLineEdit::TrailingPosition);
        searchClose->setObjectName(QStringLiteral("DolphinCloseSearch"));
        searchClose->setText(label("Close search (Esc)"));
        searchClose->setToolTip(searchClose->text());
        connect(searchClose, &QAction::triggered, this, [this] { leaveSearch(); });
        searchInput->installEventFilter(this);
        searchEditPlacement = toolbar->addWidget(searchInput);
        // Keep a single drive filter (text, focus and signals) when changing theme.
        navigationFilterHost = new QWidget(toolbar);
        auto *hostLayout = new QHBoxLayout(navigationFilterHost);
        hostLayout->setContentsMargins(0, 0, 0, 0);
        navigationFilterPlacement = toolbar->addWidget(navigationFilterHost);
        navigationFilterPlacement->setVisible(false);
        searchShortcut = iconButton(toolbar, "DolphinCompactSearch", "system-search-symbolic", "Find (Ctrl+F)");
        searchShortcut->setText(label("Find"));
        searchShortcut->setFixedSize(navigationFieldHeight, navigationFieldHeight);
        searchButtonPlacement = toolbar->addWidget(searchShortcut);
        connect(searchShortcut, &QToolButton::clicked, this, [this] { focusSearch(); });
        connect(searchInput, &QLineEdit::returnPressed, this, [this] {
            if (searchInput->text().trimmed().isEmpty())
                leaveSearch();
            else
                submitSearch();
        });
        nativeFind = nativeAction("edit_find");
        nativeGrid = nativeAction("icons");
        nativeDetails = nativeAction("details");
        nativeCompact = nativeAction("compact");
        for (auto *action : {nativeFind.data(), nativeGrid.data(), nativeDetails.data(), nativeCompact.data()})
            if (action)
                action->installEventFilter(this);
    }

    static QPushButton *connectCommand(QWidget *pane)
    {
        return pane ? pane->findChild<QPushButton *>(QStringLiteral("KdeConnectButton"),
                                                    Qt::FindDirectChildrenOnly) : nullptr;
    }

    QPushButton *activeConnectCommand() const
    {
        auto *navigator = activeNavigator();
        return navigator ? connectCommand(navigator->parentWidget()) : nullptr;
    }

    void setupOverflowMenu()
    {
        auto *button = iconButton(commands, "DolphinOverflow", "view-more-horizontal-symbolic", "More commands");
        auto *menu = new QMenu(button);
        menu->setObjectName(QStringLiteral("DolphinOverflowMenu"));
        const auto addActions = [this](QMenu *target, std::initializer_list<const char *> actions) {
            for (const auto *name : actions) {
                if (auto *action = nativeAction(name))
                    target->addAction(action);
            }
        };
        // This PC is a dashboard. The backing directory must never become
        // a silent target of file edits or shortcuts while it is hidden.
        for (auto *name : {"create_dir", "new_menu", "edit_select_all", "invert_selection",
                           "edit_cut", "edit_copy", "renamefile", "movetotrash", "deletefile"}) {
            auto *action = nativeAction(name);
            if (!action)
                continue;
            const auto index = computerActions.size();
            computerActions.append({action, false});
            connect(action, &QAction::enabledChanged, this, [this, action, index](bool enabled) {
                if (inComputer && enabled) {
                    refresh.start();
                    computerActions[index].enabled = true;
                    action->setEnabled(false);
                }
            });
        }
        if (auto *paste = nativeAction("edit_paste")) {
            nativePaste = paste;
            paste->installEventFilter(this);
            // Dolphin can re-enable Paste whenever the clipboard changes. Keep
            // the actual action disabled, including in the native Edit menu.
            connect(paste, &QAction::enabledChanged, this, [this](bool enabled) {
                if (inComputer && enabled && nativePaste) {
                    refresh.start();
                    pasteWasEnabled = true;
                    nativePaste->setEnabled(false);
                }
            });
            // The native action can carry the clipboard contents in its label.
            auto *shortcut = menu->addAction(paste->icon(), label("Paste"));
            const auto updatePaste = [paste, shortcut] { shortcut->setEnabled(paste->isEnabled()); };
            connect(shortcut, &QAction::triggered, this, [this] {
                if (nativePaste && !inComputer && currentLocation() != dolphinComputerUrl())
                    nativePaste->trigger();
            });
            connect(paste, &QAction::changed, shortcut, updatePaste);
            updatePaste();
        }
        addActions(menu, {"show_filter_bar", "show_hidden_files"});
        menu->addSeparator();
        addActions(menu, {"panels"});
        if (headerTabs)
            headerTabs->addWorkspaces(menu);
        auto *editing = menu->addMenu(QIcon::fromTheme(QStringLiteral("document-edit")), label("Edit"));
        addActions(editing, {"edit_undo", "edit_redo", "edit_cut", "edit_copy", "toggle_selection_mode",
                             "basic_actions"});
        auto *tools = menu->addMenu(QIcon::fromTheme(QStringLiteral("applications-utilities")), label("Tools"));
        addActions(tools, {"file_new", "closed_tabs", "open_terminal", "open_terminal_here", "manage_disk_space",
                           "compare_files", "additional_info", "zoom"});
        transferHistory = new QAction(QIcon::fromTheme("folder-download"),label("Transfers"),window);
        transferHistory->setObjectName("DolphinTransferHistory");
        transferHistory->setEnabled(false);
        menu->addAction(transferHistory);
        auto *phone = tools->addAction(QIcon::fromTheme(QStringLiteral("kdeconnect")), label("Open KDE Connect"));
        phone->setObjectName(QStringLiteral("DolphinConnectCommand"));
        phone->setVisible(false);
        connect(tools, &QMenu::aboutToShow, this, [this, phone] {
            auto *button = activeConnectCommand();
            phone->setVisible(button != nullptr);
            phone->setEnabled(button && button->isEnabled());
        });
        connect(phone, &QAction::triggered, this, [this] {
            if (auto *button = activeConnectCommand(); button && button->isEnabled())
                button->click();
        });
        auto *settings = menu->addMenu(QIcon::fromTheme(QStringLiteral("configure")), label("Configure"));
        settings->addAction(designEntry);
        addActions(settings, {"options_configure", "options_configure_keybinding", "options_configure_toolbars",
                              "window_color_sheme", "switch_application_language", "options_show_menubar"});
        auto *help = menu->addMenu(QIcon::fromTheme(QStringLiteral("help-contents")), label("Help"));
        addActions(help, {"help_contents", "help_report_bug", "help_about_app", "help_about_kde"});
        button->setMenu(menu);
        button->setPopupMode(QToolButton::InstantPopup);
        commandTail = commands->addWidget(button);
        setupComputerTools(menu);
    }

    void setupComputerTools(QMenu *overflow)
    {
        auto *tools = new QWidget(toolbar);
        tools->setObjectName(QStringLiteral("DolphinComputerTools"));
        auto *row = new QHBoxLayout(tools);
        row->setContentsMargins(0, 0, 4, 0);
        row->setSpacing(4);
        auto *action = new QAction(QIcon::fromTheme(QStringLiteral("configure-symbolic")),
                                   label("Manage drives"), window);
        action->setObjectName(QStringLiteral("DolphinManageDrivesAction"));
        connect(action, &QAction::triggered, this, [this] {
            if (!computerView) return;
            if (!inComputer) openUrl(dolphinComputerUrl());
            computerView->manage(true);
        });
        overflow->addAction(action);
        manageDrives = iconButton(commands, "DolphinManageDrives", "configure-symbolic", "Manage drives");
        managePlacement = commands->insertWidget(commandTail, manageDrives);
        manageClassic = iconButton(tools, "DolphinManageClassic", "configure-symbolic", "Manage drives");
        for (auto *button : {manageDrives.data(), manageClassic.data()}) {
            button->setCheckable(true);
            button->setIcon(QIcon::fromTheme(QStringLiteral("configure-symbolic"),
                QIcon::fromTheme(QStringLiteral("preferences-system-symbolic"), dolphinSidebarComputerIcon())));
            connect(button, &QToolButton::clicked, this, [this](bool on) {
                if (computerView) computerView->manage(on);
            });
        }
        row->addWidget(manageClassic);
        computerSort = iconButton(tools, "DolphinComputerSort", "view-sort-ascending-symbolic", "Sort");
        computerSort->setPopupMode(QToolButton::InstantPopup);
        auto *sort = new QMenu(computerSort);
        auto *order = new QActionGroup(sort);
        for (const auto &name : {label("Default order"), label("Name (A–Z)"), label("Name (Z–A)")}) {
            auto *action = sort->addAction(name);
            const int mode = order->actions().size();
            action->setCheckable(true);
            order->addAction(action);
            action->setChecked(mode == 0);
            connect(action, &QAction::triggered, this, [this, mode] {
                if (computerView)
                    computerView->setSortMode(mode);
            });
        }
        computerSort->setMenu(sort);
        row->addWidget(computerSort);
        auto *divider = new QFrame(tools);
        divider->setObjectName(QStringLiteral("DolphinComputerRule"));
        divider->setFixedSize(1, 21);
        row->addWidget(divider);
        auto *grid = iconButton(tools, "DolphinComputerGrid", "view-grid-symbolic", "Grid");
        auto *list = iconButton(tools, "DolphinComputerList", "application-menu-symbolic", "List");
        for (auto *button : {grid, list}) {
            button->setCheckable(true);
            button->setAutoExclusive(true);
            button->setFixedSize(34, 29);
            row->addWidget(button);
        }
        driveGrid = grid;
        driveList = list;
        grid->setChecked(true);
        connect(list, &QToolButton::toggled, this, [this](bool compact) {
            if (computerView)
                computerView->setListMode(compact);
        });
        compactDesign = studioButton(tools);
        compactDesign->setObjectName("DolphinCompactDesign");
        compactDesign->setFixedSize(32,29);
        row->addWidget(compactDesign);
        auto *more = iconButton(tools, "DolphinComputerMore", "view-more-horizontal-symbolic", "More commands");
        more->setFixedSize(31, 29);
        auto *menu = new QMenu(more);
        // Share the existing menus, including theme and recovery settings.
        menu->addAction(appearanceButton->icon(), appearanceButton->text())->setMenu(appearanceButton->menu());
        menu->addSeparator();
        menu->addActions(overflow->actions());
        more->setMenu(menu);
        more->setPopupMode(QToolButton::InstantPopup);
        row->addWidget(more);
        computerTools = toolbar->addWidget(tools);
        computerTools->setVisible(false);
    }

    int currentViewMode()
    {
        static const auto modeOf = symbol<int (*)(const void *)>("_ZNK11DolphinView8viewModeEv");
        const auto *view = activeFileView();
        return modeOf && view ? modeOf(view) : -1;
    }

    // Set the starting zoom once per grid view. Never fight Ctrl+wheel,
    // modify Details/Compact, or persist a temporary Studio preview in KDE.
    void syncGridZoom()
    {
        if (inComputer || inSearch || !tabs || !tabs->currentWidget()) return;
        static const auto levelOf=symbol<int (*)(const QSize &)>("_ZN13ZoomLevelInfo20zoomLevelForIconSizeERK5QSize");
        static const auto modeOf=symbol<int (*)(const void *)>("_ZNK11DolphinView8viewModeEv");
        static const auto level=symbol<int (*)(const void *)>("_ZNK11DolphinView9zoomLevelEv");
        static const auto set=symbol<void (*)(void *,int)>("_ZN11DolphinView12setZoomLevelEi");
        if (!modeOf || !level || !set) return;
        const int pixels=designGridPixels();
        for (auto *view:tabs->currentWidget()->findChildren<QWidget *>()) {
            if (!view->inherits("DolphinView") || !view->isVisible() || modeOf(view)!=0) continue;
            const int last=view->property("designGridPixels").toInt();
            if (last==pixels) continue;
            const int current=level(view);
            if (!last) view->setProperty("designOriginalZoom",current);
            // Dolphin 25.x does not export ZoomLevelInfo. Its zoom stops
            // for the seven supported presets run from 32 px at level 2
            // to 128 px at level 8, in 16 px steps.
            const auto target = !pixels ? view->property("designOriginalZoom").toInt()
                : levelOf ? levelOf(QSize(pixels, pixels)) : pixels / 16;
            view->setProperty("designGridPixels",pixels);
            if (target!=current) {
                set(view,target);
            } else if (pixels==48 || last==48) {
                // Both explicit 48 px and the 60 px automatic layout use
                // KDE's 48 px zoom level. A no-op setZoomLevel will not
                // rebuild the grid when switching between those layouts.
                static const auto update=symbol<void (*)(QGraphicsWidget *)>(
                    "_ZN19DolphinItemListView14updateGridSizeEv");
                if (!update) continue;
                for (auto *canvas : view->findChildren<QGraphicsView *>()) {
                    if (!canvas->scene()) continue;
                    for (auto *item : canvas->scene()->items()) {
                        auto *list=qobject_cast<QGraphicsWidget *>(item->toGraphicsObject());
                        if (dolphinItemLayout(list)==0) {
                            update(list);
                            break;
                        }
                    }
                }
            }
        }
    }

    void changeZoom(int level)
    {
        static const auto set = symbol<void (*)(void *, int)>("_ZN11DolphinView12setZoomLevelEi");
        if (auto *view = activeFileView(); view && set)
            set(view, level);
    }

    QUrl colorTarget()
    {
        if (inComputer)
            return {};
        auto *view = activeFileView();
        const int count = selectedCount(view);
        if (count > 1)
            return {};
        const auto choice = inSearch && searchPanel ? searchPanel->selectedUrl() : singleSelection(view, count);
        if (choice.isValid())
            return choice.isLocalFile() && QFileInfo(choice.toLocalFile()).isDir() ? choice : QUrl();
        const auto here = currentLocation();
        return here.isLocalFile() && here != dolphinComputerUrl() ? here : QUrl();
    }

    // Dolphin caches role text in the visible and recycled file cells.
    // Invalidate that cache only when the preference actually changes.
    static void refreshSizeLabels(QWidget *window)
    {
        static const auto invalidate = symbol<void (*)(void *)>("_ZN23KStandardItemListWidget15invalidateCacheEv");
        static const auto headerOf = symbol<const void *(*)(const QGraphicsWidget *)>("_ZNK13KItemListView6headerEv");
        static const auto automatic = symbol<bool (*)(const void *)>("_ZNK15KItemListHeader23automaticColumnResizingEv");
        if (!invalidate)
            return;
        for (auto *view : window->findChildren<QGraphicsView *>()) {
            if (!view->scene())
                continue;
            QSet<QGraphicsWidget *> lists;
            for (auto *item : view->scene()->items()) {
                auto *cell = item->toGraphicsObject();
                if (cell && cell->inherits("KFileItemListWidget") && dolphinItemLayout(cell->parentWidget()) == 2) {
                    lists.insert(cell->parentWidget());
                    invalidate(cell);
                    cell->update();
                }
            }
            for (auto *list : std::as_const(lists)) {
                const auto *header = headerOf ? headerOf(list) : nullptr;
                if (header && automatic && automatic(header))
                    dolphin_apply_column_widths(list);
            }
        }
    }

    void addDesignActions(QMenu *menu)
    {
        auto *colors = menu->addMenu(QIcon::fromTheme(QStringLiteral("folder")), label("Folder color"));
        colors->setObjectName(QStringLiteral("DolphinFolderColors"));
        connect(menu, &QMenu::aboutToShow, this, [this, colors] {
            colors->menuAction()->setVisible(designFlag("folderColors"));
            colors->setEnabled(colorTarget().isLocalFile());
        });
        connect(colors, &QMenu::aboutToShow, this, [this, colors] {
            colors->clear();
            const auto target = colorTarget();
            if (!target.isLocalFile())
                return;
            const auto path = QDir::cleanPath(target.toLocalFile());
            auto title = QFontMetrics(colors->font()).elidedText(path, Qt::ElideMiddle, 300);
            colors->addSection(title.replace("&", "&&"));
            const auto current = designFolderColor(target);
            connect(colors->addAction(designArtwork("folder"),label("Customize folder")),
                    &QAction::triggered,this,[this,target]{ designCustomizeFolders(window,{target}); });
            colors->addSeparator();
            const auto apply = [this, target](QColor color) {
                if (!designSetFolderColor(target, color)) {
                    QMessageBox::warning(window, label("Dolphin Design"), label("Could not save these preferences."));
                    return;
                }
                if (favoriteRows)
                    buildFavorites();
                refresh.start();
            };
            const std::pair<const char *, const char *> swatches[] = {
                {"Ocean", "#509cee"}, {"Lagoon", "#35b8ac"}, {"Meadow", "#77bf5f"},
                {"Honey", "#f5b634"}, {"Coral", "#ef785d"}, {"Rose", "#e774a7"},
                {"Iris", "#a484ec"}, {"Stone", "#8592a1"}};
            for (const auto &[name, value] : swatches) {
                const QColor color(value);
                auto *choice = colors->addAction(designFolderIcon(color), label(name));
                choice->setCheckable(true);
                choice->setChecked(current == color);
                connect(choice, &QAction::triggered, this, [apply, color] { apply(color); });
            }
            colors->addSeparator();
            connect(colors->addAction(label("Custom color…")), &QAction::triggered, this, [this, current, apply] {
                auto color = QColorDialog::getColor(current.isValid() ? current : window->palette().link().color(),
                    window, label("Folder color"), QColorDialog::DontUseNativeDialog);
                if (color.isValid())
                    apply(color);
            });
            auto *remove = colors->addAction(label("Restore folder icon"));
            remove->setEnabled(current.isValid() || !designFolderEmblem(target).isEmpty());
            connect(remove, &QAction::triggered, this, [apply] { apply({}); });
        });
        menu->addSeparator();
        auto *settings = menu->addAction(QIcon::fromTheme(QStringLiteral("preferences-desktop-theme")),
                                          label("Dolphin Design settings…"));
        settings->setObjectName(QStringLiteral("DolphinDesignPreferences"));
        designEntry = settings;
        settings->setIcon(designBrand());
        connect(settings, &QAction::triggered, this, [this] {
            for (auto *w : QApplication::topLevelWidgets()) {
                if (w->objectName() == QLatin1String("DolphinDesignSettings") && w->isVisible()) {
                    w->raise();
                    w->activateWindow();
                    return;
                }
            }
            auto *dialog = new DolphinDesignDialog(window, inComputer || inSearch ? nullptr : nativeAction("show_hidden_files"));
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            connect(dialog, &QDialog::accepted, this, [this, wasKB = designSizeInKB()] {
                designGridPixels()=designPreferences().value("gridIconSize").toInt();
                lastPreviewedUrl.clear();
                if (favoriteRows)
                    buildFavorites();
                for (auto *top : QApplication::topLevelWidgets()) {
                    if (top->inherits("DolphinMainWindow")) {
                        if (wasKB != designSizeInKB())
                            refreshSizeLabels(top);
                        QEvent change(QEvent::LayoutRequest);
                        QApplication::sendEvent(top, &change);
                        top->update();
                    }
                }
                refresh.start();
            });
            dialog->open();
        });
    }

    void setupAppearanceMenu()
    {
        appearanceButton = iconButton<OnyxMenuButton>(commands, "DolphinAppearance", "view-grid-symbolic", "View");
        auto *menu = new QMenu(appearanceButton);
        menu->setObjectName(QStringLiteral("DolphinAppearanceMenu"));
        menu->addSection(label("Layout"));
        auto *switchAction = new QWidgetAction(menu);
        auto *group = new QWidget(menu);
        group->setObjectName(QStringLiteral("DolphinViewSwitch"));
        auto *row = new QHBoxLayout(group);
        row->setContentsMargins(6, 3, 6, 3);
        row->setSpacing(4);
        gridButton = iconButton(group, "DolphinGridMode", "view-grid-symbolic", "Grid");
        listButton = iconButton(group, "DolphinListMode", "view-list-details-symbolic", "List");
        if (auto *compact = nativeAction("compact")) {
            compactButton = iconButton(group, "DolphinCompactMode", "view-list-icons", "Compact view");
            compactButton->setIcon(compact->icon());
            compactButton->setToolTip(compactButton->text() + QStringLiteral(" (") +
                                      compact->shortcut().toString(QKeySequence::NativeText) + QLatin1Char(')'));
            connect(compactButton, &QToolButton::clicked, this, [this, menu] { activate("compact"); menu->close(); refresh.start(); });
        }
        for (auto *button : {gridButton.data(), listButton.data(), compactButton.data()}) {
            if (!button)
                continue;
            button->setCheckable(true);
            button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            button->setMinimumSize(86, 30);
            button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            row->addWidget(button);
        }
        connect(gridButton, &QToolButton::clicked, this, [this, menu] { chooseView(false); menu->close(); });
        connect(listButton, &QToolButton::clicked, this, [this, menu] { chooseView(true); menu->close(); });
        switchAction->setDefaultWidget(group);
        menu->addAction(switchAction);

        galleryOptions = new QWidgetAction(menu);
        auto *gallery = new QWidget;
        auto *galleryLayout = new QVBoxLayout(gallery);
        galleryLayout->setContentsMargins(12, 7, 12, 7);
        galleryLayout->setSpacing(3);
        galleryLayout->addWidget(new QLabel(label("Thumbnail size"), gallery));
        zoom = new QSlider(Qt::Horizontal, gallery);
        zoom->setObjectName(QStringLiteral("DolphinGalleryDensity"));
        zoom->setAccessibleName(label("Icon and thumbnail size"));
        zoom->setToolTip(zoom->accessibleName());
        zoom->setTracking(false);
        zoom->setPageStep(2);
        static const auto minimum = symbol<int (*)()>("_ZN13ZoomLevelInfo12minimumLevelEv");
        static const auto maximum = symbol<int (*)()>("_ZN13ZoomLevelInfo12maximumLevelEv");
        if (minimum && maximum)
            zoom->setRange(minimum(), maximum());
        connect(zoom, &QSlider::valueChanged, this, [this](int level) { changeZoom(level); });
        galleryLayout->addWidget(zoom);
        galleryOptions->setDefaultWidget(gallery);

        auto *density = menu->addMenu(label("List density"));
        detailDensity = density->menuAction();
        const auto chooseDensity = [this](int pixels) {
            static const auto levelOf = symbol<int (*)(const QSize &)>("_ZN13ZoomLevelInfo20zoomLevelForIconSizeERK5QSize");
            if (levelOf)
                changeZoom(levelOf(QSize(pixels, pixels)));
        };
        connect(density->addAction(label("Compact")), &QAction::triggered, this, [chooseDensity] { chooseDensity(24); });
        connect(density->addAction(label("Comfortable")), &QAction::triggered, this, [chooseDensity] { chooseDensity(32); });

        menu->addSeparator();
        splitAction = nativeAction("split_view");
        splitShortcut = nativeAction("split_view_menu");
        if (splitAction)
            menu->addAction(splitAction);
        if (auto *settings = nativeAction("view_settings"); settings && settings->menu())
            menu->addAction(label("View options"))->setMenu(settings->menu());
        addDolphinThemeMenu(menu);
        addDesignActions(menu);
        connect(menu, &QMenu::aboutToShow, this, [this, menu] { updateAppearanceMenu(menu); });
        appearanceButton->setMenu(menu);
        appearanceButton->setPopupMode(QToolButton::InstantPopup);
        placements["view"] = commands->addWidget(appearanceButton);
    }

    void chooseView(bool details)
    {
        if (inComputer) {
            // The compact toolbar is hidden in this layout. A hidden
            // QWidgetAction disables its buttons, but their state stays live.
            if (auto button = details ? driveList : driveGrid)
                button->setChecked(true);
        } else if (!inSearch) {
            activate(details ? "details" : "icons");
        }
        refresh.start();
    }

    int displayedMode()
    {
        return inComputer && driveList ? (driveList->isChecked() ? 1 : 0) : currentViewMode();
    }

    void updateAppearanceMenu(QMenu *menu)
    {
        const int mode = displayedMode();
        const bool inGrid = mode == 0 && !inSearch && !inComputer;
        gridButton->setChecked(mode == 0);
        listButton->setChecked(mode == 1);
        detailDensity->setVisible(mode == 1 && !inSearch && !inComputer);
        if (compactButton) {
            compactButton->setChecked(mode == 2);
            compactButton->setEnabled(!inSearch && !inComputer);
        }

        // Hiding a QWidgetAction can leave its widget painted over another row.
        // Removing the action releases the widget from the menu layout.
        if (menu->actions().contains(galleryOptions)) {
            if (!inGrid)
                menu->removeAction(galleryOptions);
        } else if (inGrid) {
            menu->insertAction(detailDensity, galleryOptions);
        }
        gridButton->setEnabled(!inSearch && (!inComputer || sharedChrome));
        listButton->setEnabled(!inSearch && (!inComputer || sharedChrome));
        if (inGrid) {
            static const auto level = symbol<int (*)(const void *)>("_ZNK11DolphinView9zoomLevelEv");
            if (const auto *view = activeFileView(); view && level) {
                const QSignalBlocker block(zoom);
                zoom->setValue(level(view));
            }
        }
    }

    #include "dolphin-trash-summary.h"

    QPushButton *activeTrashCommand() const
    {
        if (inComputer || inSearch)
            return nullptr;
        auto *navigator = activeNavigator();
        if (!navigator || !navigator->parentWidget())
            return nullptr;
        const auto url = currentLocation();
        if (url.scheme() != QLatin1String("trash") || !(url.path().isEmpty() || url.path() == QLatin1String("/")))
            return nullptr;
        for (auto *button : navigator->parentWidget()->findChildren<QPushButton *>(QString(), Qt::FindDirectChildrenOnly)) {
            if (!button->isHidden() && button->property("dolphinTrashSource").toBool())
                return button;
        }
        return nullptr;
    }

    bool syncTrashCommand()
    {
        if (!trashPlacement || !navigatorSplit)
            return false;
        // Keep the native button in its original pane so Dolphin can still
        // change its visibility, enabled state and localized text independently.
        for (int i = 0; i < navigatorSplit->count(); ++i) {
            auto *pane = navigatorSplit->widget(i);
            for (auto *button : pane->findChildren<QPushButton *>(QString(), Qt::FindDirectChildrenOnly)) {
                if (button->property("dolphinTrashSource").toBool() ||
                    button->icon().name() != QLatin1String("edit-delete"))
                    continue;
                button->setProperty("dolphinTrashSource", true);
                button->setFocusPolicy(Qt::NoFocus);
                button->setFixedSize(0, 0);
                button->installEventFilter(this);
            }
        }
        auto *source = activeTrashCommand();
        trashPlacement->setVisible(source != nullptr);
        if (!source)
            return false;
        QString caption = source->text();
        caption.remove(QLatin1Char('&'));
        if (trashButton->accessibleName() != caption || trashButton->toolTip() != caption) {
            trashButton->setText(caption);
            trashButton->setAccessibleName(caption);
            trashButton->setToolTip(caption);
        }
        trashButton->setEnabled(source->isEnabled());
        return true;
    }

    QToolButton *studioButton(QWidget *parent)
    {
        auto *button = iconButton(parent, "DolphinDesignButton", "preferences-desktop-theme", "Design");
        button->setIcon(designBrand());
        button->setIconSize(QSize(23, 22));
        button->setToolTip(label("Dolphin Design settings…"));
        connect(button, &QToolButton::clicked, designEntry, &QAction::trigger);
        return button;
    }

    QFont initialFont;
    bool enlarged = false;
    bool paletteDirty=false, iconsOnLight=false, batchColors=false;
    QString renderedIcons;
    QJsonObject renderedFolders;
    void applyInterfaceOptions()
    {
        iconsOnLight=designLightIcons();
        const auto id=designIconStyle()+QString::number(iconsOnLight)+QString::number(designFlag("folderColors"))
            +QString::number(designFlag("folderPreviews"));
        const bool changed=renderedIcons!=id;
        // Toggling the two quick-action rows must not invalidate file thumbnails.
        const bool colors=coloredQuickActions();
        if (changed || batchColors!=colors) {
            batchColors=colors;
            refreshBatchIcons();
        }
        if (changed || renderedFolders!=designFolderColors()) {
            renderedIcons=id;
            renderedFolders=designFolderColors();
            if (sidebar) sidebar->refreshIcons(changed);
            if (computerView && changed) computerView->refreshIcons();
            if (favoriteRows) buildFavorites();
            static const auto invalidate=symbol<void (*)(void *)>("_ZN23KStandardItemListWidget15invalidateCacheEv");
            for (auto *canvas : window->findChildren<QGraphicsView *>()) {
                if (!canvas->scene()) continue;
                if (invalidate) for (auto *item : canvas->scene()->items()) {
                    auto *cell=item->toGraphicsObject();
                    if (cell && cell->inherits("KFileItemListWidget")) invalidate(cell);
                }
                canvas->viewport()->update();
            }
            for (auto *list : window->findChildren<QAbstractItemView *>()) list->viewport()->update();
        }
        if (enlarged != designFlag("largeText", false)) {
            enlarged = !enlarged;
            auto font = initialFont;
            if (enlarged) {
                if (font.pointSizeF()>0) font.setPointSizeF(font.pointSizeF()+1.5);
                else font.setPixelSize(font.pixelSize()+2);
            }
            window->setFont(font);
        }
        for (auto *item : window->findChildren<QWidget *>())
            if (item->inherits("KItemListContainer")) dolphinClickPolicy(item);
        syncUpdateBadge();
    }

    void syncUpdateBadge()
    {
        const auto root = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation)+"/dolphin-design/";
        bool show=false;
        if (designFlag("updateBadge",false)) {
            const auto state=designManagerState(root+"update-state.json");
            const auto settings=designManagerState(root+"manager.json");
            show=designUpdateAvailable(settings,state,QStringLiteral(DOLPHIN_DESIGN_VERSION),
                                       QDateTime::currentSecsSinceEpoch());
        }
        for (auto *b : {designButton.data(), compactDesign.data()}) {
            if (!b) continue;
            const auto key=renderedIcons+QString::number(show)+QString::number(b->devicePixelRatioF());
            if (b->property("designBadgeKey").toString()==key) continue;
            b->setProperty("designBadgeKey",key);
            b->setProperty("updateBadge",show);
            auto image=designSymbol("design",designBrand()).pixmap(QSize(22,22),b->devicePixelRatioF());
            if (show) {
                QPainter painter(&image);
                painter.setRenderHint(QPainter::Antialiasing);
                painter.setBrush(QColor("#f7ac53"));
                painter.setPen(QPen(b->palette().window().color(),1.25));
                painter.drawEllipse(QPointF(image.deviceIndependentSize().width()-4,4),3.6,3.6);
            }
            b->setIcon(QIcon(image));
            b->setToolTip(show?label("Update available"):label("Dolphin Design settings…"));
        }
    }

    void arrangeCommands()
    {
        const auto &prefs = designPreferences();
        const auto order = prefs.contains("tools") ? prefs["tools"].toVariant().toStringList() : designTools();
        if (orderInitialized && order == renderedTools) return;
        renderedTools = order;
        orderInitialized = true;
        for (auto it = placements.cbegin(); it != placements.cend(); ++it)
            if (it.value() && !order.contains(it.key())) it.value()->setVisible(false);
        for (auto *divider : dividers) divider->setVisible(false);
        compactDesign->setVisible(order.contains("design"));
        // Move the existing QWidgetActions, never duplicate native shortcuts.
        for (const auto &key : order) {
            auto *placement = placements.value(key);
            if (!placement) continue;
            if (key == "preview" && key == order.last())
                commands->insertAction(commandTail, placement);
            else
                commands->insertAction(toolbarGap, placement);
        }
        if (trashPlacement) commands->insertAction(toolbarGap,trashPlacement);
        if (restorePlacement) commands->insertAction(toolbarGap,restorePlacement);
        if (summaryPlacement) commands->insertAction(toolbarGap,summaryPlacement);
        if (order == designTools() && dividers.size() == 2) {
            if (auto *cut = placements.value("cut")) commands->insertAction(cut, dividers.first());
            if (sortPlacement) commands->insertAction(sortPlacement, dividers.last());
        }
    }

    void updateToolbar()
    {
        if (!commands)
            return;
        const bool trash = syncTrashCommand();
        updateTrashSummary(trash);
        if (previewAction && !previewButton) {
            previewButton = iconButton(commands, "DolphinPreviewShortcut", "document-preview-symbolic", "Preview");
            previewButton->setDefaultAction(previewAction);
            previewButton->setAccessibleName(label("Preview (F11)"));
            previewButton->setToolTip(previewButton->accessibleName());
            previewPlacement = commands->insertWidget(commandTail, previewButton);
            placements["preview"] = previewPlacement;
            orderInitialized = false;
        }
        if (toolbarGap && commandTail && compactDesign) arrangeCommands();
        // Plasma may supply a separate, smaller toolbar font. Keep the KDE
        // text size while retaining each control's own font weight.
        const auto textSize = window->font().pointSizeF();
        for (auto *button : {createButton.data(), sortButton.data(), appearanceButton.data(), designButton.data(), previewButton.data(),
                             trashButton.data(), manageDrives.data(), manageClassic.data(), searchShortcut.data(), gridButton.data(), listButton.data(), compactButton.data()}) {
            if (button && textSize > 0 && !qFuzzyCompare(button->font().pointSizeF(), textSize)) {
                auto font = button->font();
                font.setPointSizeF(textSize);
                button->setFont(font);
            }
        }
        // Keep text for the main actions before adding the optional clipboard group.
        const int width = window->width();
        if (managePlacement) {
            managePlacement->setVisible(sharedChrome && inComputer);
            for (auto *button : {manageDrives.data(), manageClassic.data()}) {
                const auto style = width >= (sharedChrome ? 920 : 970) ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly;
                if (button && button->toolButtonStyle() != style) button->setToolButtonStyle(style);
            }
        }
        if (inComputer && computerSort) {
            const auto style = width >= 620 ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly;
            auto *tools = computerSort->parentWidget();
            if (computerSort->toolButtonStyle() != style)
                computerSort->setToolButtonStyle(style);
            // Once Qt puts the group in overflow it stops propagating layout
            // requests from hidden children. Recompute the size before the
            // toolbar decides whether the compact group fits.
            if (tools && (tools->property("commandWidth").toInt() != width)) {
                tools->setProperty("commandWidth", width);
                tools->layout()->invalidate();
                tools->updateGeometry();
                if (toolbar->layout()) toolbar->layout()->invalidate();
            }
        }
        int labelled = 66 + (transfers ? transfers->toolbarWidth() : 0) + (inComputer && sharedChrome && manageDrives ? manageDrives->sizeHint().width() + 6 : 0); // outer margins and the overflow button
        for (auto *button : {createButton.data(), sortButton.data(), appearanceButton.data(), designButton.data(), previewButton.data(),
                             trash ? trashButton.data() : nullptr}) {
            if (button && (sharedChrome || !inComputer || button == appearanceButton)) {
                // KDE inserts mnemonic markers after the toolbar is visible.
                // Counting those as text made the clipboard group disappear at 580 px.
                const int caption = button->fontMetrics().size(Qt::TextSingleLine | Qt::TextShowMnemonic, button->text()).width();
                labelled += caption + 49; // icon, padding and inter-button spacing
            }
        }
        const auto styleKey = designPreferences().value("toolStyle").toString();
        const auto style = width < labelled + (onyx ? 30 : 0) || styleKey == "icons"
            ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon;
        const bool standard = renderedTools == designTools();
        const bool full = styleKey == "full" && width > labelled + 730;
        const bool showEdits = width >= labelled + (onyx ? 170 : 130);
        for (auto *divider : std::as_const(dividers))
            divider->setVisible(standard && showEdits && (sharedChrome || !inComputer));
        for (auto it = placements.cbegin(); it != placements.cend(); ++it) {
            auto *placement = it.value();
            if (!placement) continue;
            const auto k = it.key();
            const bool extra = k == "terminal" || k == "hidden" || k == "split";
            const bool edit = clipboardPlacements.contains(placement) || onyxEdits.contains(placement);
            bool visible = renderedTools.contains(k) && (!inComputer || sharedChrome || k == "view");
            if (edit) visible &= showEdits && (!onyxEdits.contains(placement) || ((!standard || onyx) && width >= labelled + 250));
            if (extra) visible &= !inComputer && width >= labelled + 330;
            placement->setVisible(visible);
            auto *button = qobject_cast<QToolButton *>(commands->widgetForAction(placement));
            if (!button) continue;
            const auto desired = (edit || extra) && !full ? Qt::ToolButtonIconOnly : style;
            if (button->toolButtonStyle() != desired) button->setToolButtonStyle(desired);
            if (edit) {
                const int extent = full ? button->fontMetrics().horizontalAdvance(button->text()) + 48 : 30;
                if (button->maximumWidth() != extent) button->setFixedWidth(extent);
            }
        }
        if (trashButton && trashButton->toolButtonStyle() != style) trashButton->setToolButtonStyle(style);
        if (createButton && createButton->defaultAction()) {
            createButton->setEnabled(!inComputer && createButton->defaultAction()->isEnabled());
            const auto ink = createButton->isEnabled() ?
                (onyx ? window->palette().windowText().color() : dolphinCommandInk(window->palette()))
                : window->palette().color(QPalette::Disabled, QPalette::ButtonText);
            const auto scale = window->devicePixelRatioF();
            if (createInk != ink || createScale != scale || createIconKey != createButton->icon().cacheKey()) {
                createButton->setIcon(onyx ? onyxNewIcon(ink, scale) : dolphinNewIcon(ink, scale));
                createIconKey = createButton->icon().cacheKey();
                createInk = ink;
                createScale = scale;
            }
        }
        const auto useSymbol=[](QToolButton *button,const QString &name) {
            if (!button) return;
            if (!button->defaultAction() && !button->property("originalGlyph").isValid())
                button->setProperty("originalGlyph",button->icon());
            const auto native=button->defaultAction()?button->defaultAction()->icon():button->property("originalGlyph").value<QIcon>();
            const auto glyph=designSymbol(name,native);
            if (button->icon().cacheKey()!=glyph.cacheKey()) button->setIcon(glyph);
        };
        useSymbol(appearanceButton,"view");
        useSymbol(sortButton,"sort");
        useSymbol(previewButton,"preview");
        // A native QAction can be re-enabled and immediately disabled by the
        // drive guard in one signal delivery. Sync the visual state afterwards.
        for (const auto &button : std::as_const(editButtons)) {
            if (!button) continue;
            if (auto *action = button->defaultAction()) {
                const auto symbol=action->objectName();
                if (symbol=="renamefile") useSymbol(button,"rename");
                else if (symbol=="movetotrash") useSymbol(button,"delete");
                else if (symbol.startsWith("edit_")) useSymbol(button,symbol.mid(5));
            }
            if (auto *action = button->defaultAction())
                button->setEnabled(!inComputer && action->isEnabled());
        }
        if (sortButton)
            sortButton->setEnabled(!inComputer || sharedChrome);
        if (auto *action = nativeAction("go_up"); action && inComputer)
            action->setEnabled(false);
        updateNavigation();
    }

    QWidget *activeNavigator() const
    {
        if (pass && pass->checkedNavigator) return pass->navigator;
        static const auto isActive = symbol<bool (*)(const void *)>("_ZNK13KUrlNavigator8isActiveEv");
        QWidget *fallback = nullptr;
        if (toolbar) {
            bool found=false;
            for (auto *widget : toolbar->findChildren<QWidget *>()) {
                if (!widget->inherits("KUrlNavigator"))
                    continue;
                // The splitter may replace one of its navigators. Observe each
                // only once, while walking the toolbar we already need.
                if (pass && !observedNavigators.contains(widget)) {
                    observedNavigators.removeAll(nullptr);
                    observedNavigators.append(widget);
                    QObject::connect(widget,SIGNAL(urlChanged(QUrl)),&refresh,SLOT(start()),Qt::UniqueConnection);
                }
                if (found) continue;
                // The native navigator still owns the URL while the editor is visible.
                const bool useHiddenHost = locationReplacedBySearch && navigatorSplit &&
                    navigatorSplit->isAncestorOf(widget);
                if (!widget->isVisibleTo(useHiddenHost ? static_cast<QWidget *>(navigatorSplit.data()) : toolbar.data()))
                    continue;
                if (isActive && isActive(widget)) {
                    fallback = widget;
                    found = true;
                    if (!pass) break;
                }
                if (!fallback)
                    fallback = widget;
            }
        }
        if (pass) { pass->navigator = fallback; pass->checkedNavigator=true; }
        return fallback;
    }

    QUrl currentLocation() const
    {
        static const auto location = symbol<QUrl (*)(const void *, int)>("_ZNK13KUrlNavigator11locationUrlEi");
        auto *navigator = activeNavigator();
        return navigator && location ? location(navigator, -1) : QUrl();
    }

    QString historyDestination(bool previous) const
    {
        static const auto location = symbol<QUrl (*)(const void *, int)>("_ZNK13KUrlNavigator11locationUrlEi");
        static const auto locationState = symbol<QByteArray (*)(const void *, int)>("_ZNK13KUrlNavigator13locationStateEi");
        static const auto index = symbol<int (*)(const void *)>(HistoryIndex, RTLD_NEXT);
        static const auto size = symbol<int (*)(const void *)>("_ZNK13KUrlNavigator11historySizeEv");
        if (!location || !index || !size)
            return {};

        const QWidget *navigator = nullptr;
        {
            // Dolphin's own history action reads the active pane's private navigator here.
            // The navigator in the address bar only mirrors the current location.
            QScopedValueRollback probe(historyNavigatorProbe, &navigator);
            if (!QMetaObject::invokeMethod(window, "updateHistory", Qt::DirectConnection) || !navigator)
                return {};
        }
        const int count = size(navigator);
        int target = index(navigator) + (previous ? 1 : -1);
        if (target < 0 || target >= count)
            return {};
        // The native Back action skips one redirect with an empty saved state.
        if (previous && target + 1 < count && locationState && locationState(navigator, target).isEmpty())
            ++target;
        const auto url = location(navigator, target).adjusted(QUrl::StripTrailingSlash);
        if (url.scheme().endsWith(QLatin1String("search"))) {
            const auto title = QUrlQuery(url).queryItemValue(QStringLiteral("title"), QUrl::FullyDecoded);
            if (!title.isEmpty())
                return title;
        }
        if (url.isLocalFile() && url.toLocalFile() == QDir::homePath())
            return label("Home");
        const auto name = url.fileName(QUrl::FullyDecoded);
        return name.isEmpty() ? url.toDisplayString(QUrl::PreferLocalFile | QUrl::RemoveUserInfo | QUrl::RemoveQuery) : name;
    }

    void openLocation(const QString &path)
    {
        openUrl(QUrl::fromLocalFile(path));
    }

    bool splitVisible() const
    {
        const auto *secondary = navigatorSplit && navigatorSplit->count() > 1 ? navigatorSplit->widget(1) : nullptr;
        return secondary && !secondary->isHidden();
    }

    bool prepareLocation(const QUrl &url)
    {
        if (url != dolphinComputerUrl() || QDir().mkpath(url.toLocalFile()))
            return true;
        QMessageBox::warning(window, label("This PC"), label("Could not open This PC."));
        return false;
    }

    void openUrl(const QUrl &url)
    {
        if (!prepareLocation(url))
            return;
        // The dashboard replaces the whole central area. Preserve both open folders.
        if (url == dolphinComputerUrl() && splitVisible() && places) {
            Q_EMIT places->activeTabRequested(url);
            return;
        }
        static const auto setLocation = symbol<void (*)(void *, const QUrl &)>("_ZN13KUrlNavigator14setLocationUrlERK4QUrl");
        auto *navigator = activeNavigator();
        if (navigator && setLocation)
            setLocation(navigator, url);
    }

    static QString favoritesFile()
    {
        return QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + QStringLiteral("/dolphin-favorites.ini");
    }

    static QStringList favoritePaths()
    {
        QSettings settings(favoritesFile(), QSettings::IniFormat);
        return settings.value(QStringLiteral("paths")).toStringList();
    }

    void saveFavorites(const QStringList &paths)
    {
        QSettings settings(favoritesFile(), QSettings::IniFormat);
        settings.setValue(QStringLiteral("paths"), paths);
        settings.sync();
        buildFavorites();
    }

    void openDriveTab(const QUrl &url)
    {
        if (places && prepareLocation(url))
            Q_EMIT places->tabRequested(url);
    }

    void setupFavorites()
    {
        if (sidebar || !places || !placesDock || !qobject_cast<KFilePlacesModel *>(places->model()))
            return;
        places->removeEventFilter(this);
        if (computerView)
            computerView->bindPlaces(places->model());
        sidebar = new DolphinSidebar(placesDock, places, [this](const QUrl &url) { openUrl(url); },
                                     [this](const QUrl &url) { openDriveTab(url); }, favoritePaths);
        sidebar->linkDrives(computerView);
        sidebar->setComputerCount(driveCount);
        // The native separator can be only one pixel across. Extend its
        // hit area into the transparent scrollbar margins, without painting.
        sidebarDivider = new QWidget(window);
        sidebarDivider->setObjectName(QStringLiteral("DolphinSidebarDivider"));
        sidebarDivider->setAttribute(Qt::WA_NoSystemBackground);
        sidebarDivider->setCursor(Qt::SplitHCursor);
        sidebarDivider->installEventFilter(this);
        placesDock->installEventFilter(this);
        connect(placesDock, &QDockWidget::topLevelChanged, this, [this] { syncSidebarDivider(); });
        connect(placesDock, &QDockWidget::dockLocationChanged, this, [this] { syncSidebarDivider(); });
        sidebarMotion.setObjectName(QStringLiteral("DolphinSidebarMotion"));
        sidebarMotion.setEasingCurve(QEasingCurve::OutCubic);
        connect(&sidebarMotion, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            if (placesDock && sidebarMotion.state() == QAbstractAnimation::Running &&
                placesDock->isVisible() && !placesDock->isFloating() && placesDock->width() != value.toInt())
                window->resizeDocks({placesDock}, {value.toInt()}, Qt::Horizontal);
        });
        connect(&sidebarMotion, &QVariantAnimation::finished, &refresh, qOverload<>(&QTimer::start));
        if (auto *reload = nativeAction("view_redisplay"))
            connect(reload, &QAction::triggered, sidebar, &DolphinSidebar::reloadDrives);
        favoriteHeader = sidebar->addFavorites();
        favoriteHeader->setObjectName(QStringLiteral("DolphinFavoriteHeader"));
        auto *row = sidebar->favoritesHeading();
        auto *pin = iconButton(row->parentWidget(), "DolphinPinFavorite", "bookmark-new-symbolic", "Pin current folder");
        pinButton = pin;
        pin->setFixedSize(26, 26);
        row->insertWidget(row->count() - 1, pin);
        sidebar->revealOnInteraction(row->parentWidget(), pin);
        connect(pin, &QToolButton::clicked, this, [this] {
            const auto url = currentLocation();
            if (!url.isLocalFile() || url == dolphinComputerUrl())
                return;
            const auto path = QDir::cleanPath(url.toLocalFile());
            auto paths = favoritePaths();
            if (QFileInfo(path).isDir() && !paths.contains(path)) {
                paths << path;
                saveFavorites(paths);
            }
        });
        auto *rows = new QWidget(favoriteHeader);
        favoriteRows = new QVBoxLayout(rows);
        favoriteRows->setContentsMargins(0, 0, 0, 0);
        favoriteRows->setSpacing(2);
        sidebar->attachFavoritesRows(rows);
        buildFavorites();
        favoriteHeader->show();
    }

    void buildFavorites()
    {
        while (auto *item = favoriteRows->takeAt(0)) {
            if (auto *widget = item->widget()) {
                widget->hide();
                widget->deleteLater();
            }
            delete item;
        }
        favoriteButtons.clear();
        const auto paths = favoritePaths();
        for (const auto &path : paths) {
            const QFileInfo entry(path);
            if (!entry.isDir())
                continue;
            auto *favorite = new DolphinFavoriteButton(favoriteRows->parentWidget());
            favorite->setObjectName(QStringLiteral("DolphinFavorite"));
            const auto icon = dolphinLocationIcon(QUrl::fromLocalFile(path));
            favorite->setIcon(icon.isNull() ? designArtwork("folder") : icon);
            favorite->setIconSize(QSize(20, 20));
            const auto name = dolphinFavoriteName(path);
            favorite->setText(QString(name).replace("&", "&&"));
            favorite->setToolTip(path);
            favorite->setAccessibleName(name);
            favorite->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            favorite->setFixedHeight(qMax(34, favorite->fontMetrics().height() + 12));
            favorite->setCheckable(true);
            favorite->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(favorite, &QPushButton::clicked, this, [this, path] {
                openLocation(path);
                refresh.start();
            });
            connect(favorite, &QWidget::customContextMenuRequested, this, [this, favorite, path](const QPoint &point) {
                QMenu menu;
                auto *remove = menu.addAction(label("Remove from favorites"));
                if (menu.exec(favorite->mapToGlobal(point)) == remove) {
                    auto paths = favoritePaths();
                    paths.removeAll(path);
                    saveFavorites(paths);
                }
            });
            favoriteRows->addWidget(favorite);
            favoriteButtons.append({path, favorite});
        }
        pinFirst=nullptr;
        if (favoriteButtons.isEmpty() && pinButton) {
            pinFirst=new QPushButton(favoriteRows->parentWidget());
            pinFirst->setObjectName("DolphinPinFirst");
            pinFirst->setText(label("Pin this folder"));
            pinFirst->setIcon(designSymbol("pin",QIcon::fromTheme("bookmark-new-symbolic")));
            pinFirst->setFlat(true);
            pinFirst->setFixedHeight(qMax(32,pinFirst->fontMetrics().height()+12));
            pinFirst->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
            pinFirst->setStyleSheet("QPushButton {text-align:left;padding-left:9px;border-radius:6px;}"
                                    "QPushButton:hover {background:palette(midlight);}");
            connect(pinFirst,&QPushButton::clicked,pinButton,&QToolButton::click);
            favoriteRows->addWidget(pinFirst);
        }
        refresh.start();
    }

    DolphinReveal::Kind previewEdge() const
    {
        return window->dockWidgetArea(previewDock) == Qt::BottomDockWidgetArea ?
            DolphinReveal::DockBelow : DolphinReveal::DockSide;
    }

    void togglePreview()
    {
        if (!previewDock || inComputer)
            return;
        if (!previewDock->isVisible() || previewDock->isFloating()) {
            activate("show_information_panel");
        } else if (previewClosing) {
            previewClosing = false;
            previewAction->setChecked(true);
            DolphinReveal::play(previewDock, previewEdge(), 200);
        } else {
            previewClosing = true;
            DolphinReveal::play(previewDock, previewEdge(), 200, true, [owner = QPointer<WindowLayout>(this)] {
                if (owner && owner->previewDock && owner->previewClosing)
                    owner->previewDock->hide();
            });
        }
    }

    void setupPreview()
    {
        if (!previewDock)
            return;
        previewDock->hide();
        auto *titleBar = new QWidget(previewDock);
        titleBar->setObjectName(QStringLiteral("DolphinPreviewTitleBar"));
        auto *row = new QHBoxLayout(titleBar);
        row->setContentsMargins(8, 4, 5, 4);
        row->setSpacing(3);
        pdfBadge = new QLabel(titleBar);
        pdfBadge->setObjectName(QStringLiteral("DolphinPdfIcon"));
        pdfBadge->setFixedSize(22, 24);
        pdfBadge->setPixmap(QIcon::fromTheme(QStringLiteral("application-pdf")).pixmap(22, 22));
        pdfBadge->hide();
        row->addWidget(pdfBadge);
        pdfTitle = new DolphinPdfTitle(titleBar);
        row->addWidget(pdfTitle, 1);
        previewShow = iconButton(titleBar, "DolphinInspectorTab", "document-preview-symbolic", "Preview");
        previewShow->setCheckable(true);
        previewShow->setChecked(true);
        previewShow->setToolButtonStyle(Qt::ToolButtonTextOnly);
        previewDetails = iconButton(titleBar, "DolphinInspectorTab", "view-list-details-symbolic", "Details");
        previewDetails->setCheckable(true);
        previewDetails->setToolButtonStyle(Qt::ToolButtonTextOnly);
        row->addWidget(previewShow);
        row->addWidget(previewDetails);
        row->addStretch();
        connect(previewShow, &QToolButton::clicked, this, [this] {
            previewDetails->setChecked(false);
            previewShow->setChecked(true);
        });
        connect(previewDetails, &QToolButton::toggled, this, [this](bool showDetails) {
            previewShow->setChecked(!showDetails);
            refresh.start();
        });
        previewHandle = new QWidget(titleBar);
        previewHandle->setObjectName(QStringLiteral("DolphinPreviewHandle"));
        previewHandle->setFixedSize(54, 11);
        previewHandle->setCursor(Qt::SizeVerCursor);
        previewHandle->setToolTip(label("Adjust preview height"));
        previewHandle->setFocusPolicy(Qt::StrongFocus);
        previewHandle->setAccessibleName(label("Preview height (Up / Down)"));
        previewHandle->setToolTip(previewHandle->accessibleName());
        previewHandle->installEventFilter(this);
        previewHandle->hide();
        titleBar->installEventFilter(this);
        enlargePreview = iconButton(titleBar, "DolphinEnlargePreview", "view-fullscreen-symbolic", "Enlarge preview");
        enlargePreview->setProperty("dolphinInspectorAction", true);
        enlargePreview->setFixedSize(28, 26);
        enlargePreview->setCheckable(true);
        enlargePreview->hide();
        row->addWidget(enlargePreview);
        connect(enlargePreview, &QToolButton::toggled, this, [this](bool large) {
            enlargePreview->setIcon(QIcon::fromTheme(QString::fromLatin1(large ? "view-restore-symbolic" : "view-fullscreen-symbolic")));
            enlargePreview->setAccessibleName(label(large ? "Restore preview size" : "Enlarge preview"));
            enlargePreview->setToolTip(enlargePreview->accessibleName());
            if (fileArea) {
                fileArea->setMinimumHeight(previewReserve(compactPreview));
                if (compactPreview && previewDock && previewDock->isVisible())
                    window->resizeDocks({previewDock}, {compactPreviewHeight()}, Qt::Vertical);
            }
            refresh.start();
        });
        previewOpen = iconButton(titleBar, "DolphinInspectorOpen", "document-open-symbolic", "Open");
        previewOpen->setProperty("dolphinInspectorAction", true);
        previewOpen->setToolButtonStyle(Qt::ToolButtonIconOnly);
        previewOpen->setFixedSize(28, 26);
        previewOpen->hide();
        connect(previewOpen, &QToolButton::clicked, this, [this] {
            const auto url = lastPreviewedUrl;
            if (!url.isValid())
                return;
            if (url.isLocalFile() && QFileInfo(url.toLocalFile()).isDir())
                openUrl(url);
            else
                QDesktopServices::openUrl(url);
        });
        row->addWidget(previewOpen);
        previewMore = iconButton(titleBar, "DolphinInspectorMore", "view-more-horizontal-symbolic", "More actions");
        previewMore->setProperty("dolphinInspectorAction", true);
        previewMore->setFixedSize(28, 26);
        previewMore->hide();
        setupSelectionMenu(previewMore, true);
        row->addWidget(previewMore);
        auto *close = iconButton(titleBar, "DolphinClosePreview", "window-close-symbolic", "Close preview");
        close->setFixedSize(26, 26);
        row->addWidget(close);
        connect(close, &QToolButton::clicked, this, [this] {
            if (previewDock && previewDock->isFloating())
                previewDock->hide();
            else if (!previewClosing)
                togglePreview();
        });
        previewDock->setTitleBarWidget(titleBar);
        previewAction = new QAction(QIcon::fromTheme(QStringLiteral("document-preview-symbolic")), label("Preview"), this);
        previewAction->setObjectName(QStringLiteral("DolphinPreviewAction"));
        previewAction->setCheckable(true);
        previewAction->setToolTip(label("Show or hide preview (F11)"));
        nativePreview = nativeAction("show_information_panel");
        if (nativePreview)
            nativePreview->installEventFilter(this);
        connect(previewAction, &QAction::triggered, this, &WindowLayout::togglePreview);
        connect(previewDock, &QDockWidget::visibilityChanged, previewAction, &QAction::setChecked);
        connect(previewDock, &QDockWidget::visibilityChanged, &refresh, qOverload<>(&QTimer::start));
        connect(previewDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
            if (visible) {
                QTimer::singleShot(0, this, [this] {
                    if (previewDock && previewDock->isVisible() && !previewDock->isFloating() && !previewClosing)
                        DolphinReveal::play(previewDock, previewEdge(), 200);
                });
                revealSelection.start();
            } else {
                previewClosing = false;
                previewSized = false;
                enlargePreview->setChecked(false);
            }
        });
    }

    void locatePreviewBody()
    {
        if (!previewDock || !previewDock->isVisible() || previewBody)
            return;
        for (auto *candidate : previewDock->findChildren<QWidget *>()) {
            if (!candidate->inherits("InformationPanelContent"))
                continue;
            auto *box = qobject_cast<QBoxLayout *>(candidate->layout());
            if (!box || box->count() != 7)
                return;
            previewBody = candidate;
            previewWidgets.clear();
            previewMinimums.clear();
            previewPolicies.clear();
            for (int index = 0; index < box->count(); ++index) {
                auto *widget = box->itemAt(index)->widget();
                if (!widget) {
                    previewBody = nullptr;
                    previewWidgets.clear();
                    previewMinimums.clear();
                    previewPolicies.clear();
                    return;
                }
                previewWidgets.append(widget);
                previewMinimums.append(widget->minimumSize());
                previewPolicies.append(widget->sizePolicy());
            }
            break;
        }
    }

    void constrainPreviewPanel(bool narrow)
    {
        // The native panel creates its content when first shown. In the bottom
        // dock, its temporary size hint must not become a window minimum.
        auto *panel = previewDock->widget();
        if (!panel || narrow == previewPanelPolicy.has_value())
            return;
        if (narrow) {
            previewPanelPolicy = panel->sizePolicy();
            auto compactPolicy = *previewPanelPolicy;
            compactPolicy.setVerticalPolicy(QSizePolicy::Ignored);
            panel->setSizePolicy(compactPolicy);
        } else {
            panel->setSizePolicy(*previewPanelPolicy);
            previewPanelPolicy.reset();
        }
    }

    int previewReserve(bool below)
    {
        if (!below || !previewDock || !previewDock->isVisible())
            return 0;
        if (enlargePreview && enlargePreview->isChecked())
            return inSearch ? 185 : 135;
        if (!hasInteractivePdf || inSearch)
            return 0;
        // The native stack includes the hidden pages in minimumSizeHint().
        // Keep three rows even when the size is displayed below the name.
        const auto height = window->fontMetrics().height();
        int row = qMax(38, height + 14);
        static const auto controller = symbol<void *(*)(const void *)>("_ZNK18KItemListContainer10controllerEv");
        static const auto listView = symbol<QGraphicsWidget *(*)(const void *)>("_ZNK19KItemListController4viewEv");
        if (controller && listView && currentViewMode() == 1) {
            if (const auto *view = activeFileView()) {
                for (auto *container : view->findChildren<QAbstractScrollArea *>()) {
                    if (!container->inherits("KItemListContainer"))
                        continue;
                    auto *manager = controller(container);
                    if (manager && sizeColumnStacked(listView(manager)))
                        row = 2 * height + 12;
                    break;
                }
            }
        }
        return 56 + 3 * row;
    }

    int compactPreviewHeight() const
    {
        const int preferred = compactHeight ? compactHeight : (hasInteractivePdf ? 312 : 222);
        if (!fileArea)
            return preferred;
        const int contentTop = fileArea->mapTo(window, QPoint()).y();
        const bool large = enlargePreview && enlargePreview->isChecked();
        const int reserve = fileArea->minimumHeight() ? fileArea->minimumHeight() : fileArea->minimumSizeHint().height();
        const int available = qMax(0, window->height() - contentTop - reserve - 1);
        return large ? available : qMin(available, preferred);
    }

    void orientPreview(bool narrow)
    {
        if (!previewBody)
            return;
        auto *body = qobject_cast<QBoxLayout *>(previewBody->layout());
        if (narrow && !compactPreviewRow) {
            while (auto *item = body->takeAt(0))
                delete item;
            compactPreviewRow = new QHBoxLayout;
            compactPreviewRow->setSpacing(12);
            auto *media = new QVBoxLayout;
            auto *details = new QVBoxLayout;
            details->setSpacing(3);
            compactPreviewRow->addLayout(media);
            compactPreviewRow->addLayout(details, 1);
            body->addLayout(compactPreviewRow);
            for (int i = 0; i < 2; ++i) {
                previewWidgets[i]->setMinimumSize(95, 52);
                previewWidgets[i]->setMaximumSize(118, 130);
                previewWidgets[i]->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
                media->addWidget(previewWidgets[i], 1, Qt::AlignHCenter);
            }
            for (int i = 2; i < previewWidgets.size(); ++i)
                details->addWidget(previewWidgets[i], i == 5 ? 1 : 0);
            previewWidgets[3]->hide();
        } else if (!narrow && compactPreviewRow) {
            for (auto *widget : previewWidgets)
                body->removeWidget(widget);
            delete body->takeAt(0);
            compactPreviewRow = nullptr;
            for (int i = 0; i < previewWidgets.size(); ++i) {
                if (i < 2) {
                    previewWidgets[i]->setMinimumSize(previewMinimums[i]);
                    previewWidgets[i]->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
                    previewWidgets[i]->setSizePolicy(previewPolicies[i]);
                }
                body->addWidget(previewWidgets[i]);
            }
            previewWidgets[3]->show();
        }
    }

    void updatePreviewDetails()
    {
        if (!previewMetadata && previewDock && previewDock->isVisible()) {
            for (auto *candidate : previewDock->findChildren<QWidget *>()) {
                if (candidate->inherits("Baloo::FileMetaDataWidget")) {
                    previewMetadata = candidate;
                    candidate->installEventFilter(this);
                    QObject::connect(candidate, SIGNAL(metaDataRequestFinished(KFileItemList)), &refresh, SLOT(start()));
                    previewDetails->show();
                    break;
                }
            }
        }
        if (!previewMetadata || !previewDetails)
            return;
        const bool expanded = previewDetails->isChecked() || previewMetadata->findChild<QCheckBox *>();
        auto policy = previewMetadata->sizePolicy();
        const auto heightPolicy = expanded ? QSizePolicy::Minimum : QSizePolicy::Ignored;
        if (policy.verticalPolicy() != heightPolicy) {
            policy.setVerticalPolicy(heightPolicy);
            previewMetadata->setSizePolicy(policy);
        }
        for (auto *field : previewMetadata->findChildren<QLabel *>(QString(), Qt::FindDirectChildrenOnly)) {
            const auto key = field->objectName();
            if (!key.startsWith(QLatin1String("L_")) || !field->buddy())
                continue;
            const bool visible = expanded || key == QLatin1String("L_kfileitem#type") ||
                key == QLatin1String("L_kfileitem#size") || key == QLatin1String("L_kfileitem#totalSize");
            if (field->isHidden() == visible)
                field->setVisible(visible);
            if (field->buddy()->isHidden() == visible)
                field->buddy()->setVisible(visible);
        }
    }

    QUrl singleSelection(QWidget *view, int count) const
    {
        static const auto selectedUrls = symbol<QList<QUrl> (*)(const void *)>("_ZNK11DolphinView22simplifiedSelectedUrlsEv");
        if (!view || count != 1 || !previewApiAvailable() || !selectedUrls)
            return {};
        const auto files = selectedUrls(view);
        return files.size() == 1 ? files.first() : QUrl();
    }

    void updateInteractivePreview(bool narrow, const QUrl &selected)
    {
        if (!previewDock || !previewDock->isVisible() || !previewBody)
            return;
        if (selected != lastPreviewedUrl) {
            lastPreviewedUrl = selected;
            hasInteractivePdf = false;
            hasImage = false;
            if (selected.isLocalFile()) {
                const QFileInfo file(selected.toLocalFile());
                if (file.isFile()) {
                    const auto type = QMimeDatabase().mimeTypeForFile(file, QMimeDatabase::MatchExtension);
                    static const auto supported = QImageReader::supportedMimeTypes();
                    hasImage = designFlag("images") && type.name().startsWith(QLatin1String("image/")) && supported.contains(type.name().toUtf8());
                    hasInteractivePdf = designFlag("pdf") && type.inherits(QStringLiteral("application/pdf"));
                    if (designFlag("pdf") && !hasImage && !hasInteractivePdf && type.isDefault() && file.isReadable()) {
                        QFile data(file.absoluteFilePath());
                        if (data.open(QIODevice::ReadOnly))
                            hasInteractivePdf = data.read(5) == "%PDF-";
                    }
                }
            }
            if (hasInteractivePdf)
                pdfTitle->setFile(selected, inSearch ? nullptr : activeFileView());
        }
        auto *panel = previewBody->parentWidget();
        if (hasInteractivePdf && !pdfPreview && panel && panel->layout()) {
            pdfPreview = new DolphinPdfPreview(panel);
            panel->layout()->addWidget(pdfPreview);
        }
        if (hasImage && !imagePreview && panel && panel->layout()) {
            imageCaption = new DolphinImageCaption(panel);
            imagePreview = new DolphinImageInspector(panel, [caption = imageCaption](const QSize &original) {
                if (caption && original.isValid())
                    caption->setDimensions(original);
            });
            panel->layout()->addWidget(imagePreview);
            panel->layout()->addWidget(imageCaption);
            imageCaption->hide();
        }
        const bool details = previewDetails->isChecked();
        const bool showPdf = hasInteractivePdf && pdfPreview && !details;
        const bool showImage = hasImage && imagePreview && !details;
        const bool badge = showPdf && previewDock->width() >= 402;
        if (pdfBadge->isHidden() == badge)
            pdfBadge->setVisible(badge);
        if (pdfTitle->isHidden() == showPdf) {
            pdfTitle->setVisible(showPdf);
            previewShow->setVisible(!showPdf);
            previewDetails->setToolButtonStyle(showPdf ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextOnly);
        }
        // Keep the bottom dock's resize grip out of the filename and buttons.
        auto *titleLayout = previewDock->titleBarWidget()->layout();
        const QMargins titleMargins(8, narrow ? 11 : 4, 5, 4);
        if (titleLayout->contentsMargins() != titleMargins)
            titleLayout->setContentsMargins(titleMargins);
        if (pdfPreview) {
            pdfPreview->setCompact(narrow && !enlargePreview->isChecked());
            pdfPreview->setPath(hasInteractivePdf ? selected.toLocalFile() : QString());
            if (pdfPreview->isHidden() == showPdf)
                pdfPreview->setVisible(showPdf);
        }
        if (imagePreview) {
            const auto path = showImage ? selected.toLocalFile() : QString();
            if (imagePreview->setPath(path) && showImage)
                imageCaption->setFile(QFileInfo(path));
            if (imagePreview->isHidden() == showImage) {
                imagePreview->setVisible(showImage);
                imageCaption->setVisible(showImage);
            }
        }
        if (previewBody->isHidden() != (showPdf || showImage))
            previewBody->setVisible(!showPdf && !showImage);
        for (auto *button : {previewOpen.data(), previewMore.data()}) {
            if (button->isHidden() == selected.isValid())
                button->setVisible(selected.isValid());
        }
    }

    void showQuickLook(const QUrl &url)
    {
        if (inComputer || !designFlag("quickLook") || !url.isLocalFile() ||
            window->findChild<QDialog *>(QStringLiteral("DolphinQuickLook")))
            return;
        const QFileInfo target(url.toLocalFile());
        if (!target.isFile() || !target.isReadable())
            return;
        // Only use the live model's ordering. Never enumerate a directory or fetch remote files.
        QList<QUrl> files;
        auto *view = activeFileView();
        if (inSearch && searchPanel) {
            auto *model = searchPanel->list->model();
            for (int i = 0; i < model->rowCount(); ++i) {
                const auto index = model->index(i, 0);
                const auto file = index.data(DolphinSearchResults::Url).toUrl();
                if (file.isLocalFile() && !index.data(DolphinSearchResults::Directory).toBool())
                    files.append(file);
            }
        } else if (view && searchApi.items) {
            const auto items = searchApi.items(view);
            for (const auto &item : items)
                if (item.isLocalFile() && !item.isDir())
                    files.append(item.url());
        }
        auto *dialog = new DolphinQuickLook(window, url, std::move(files),
            [this, source = QPointer<QWidget>(view)](const QUrl &next) {
                if (inSearch && searchPanel) {
                    auto *list = searchPanel->list;
                    auto *model = list->model();
                    for (int i = 0; i < model->rowCount(); ++i) {
                        auto index = model->index(i, 0);
                        if (index.data(DolphinSearchResults::Url).toUrl() == next) {
                            list->setCurrentIndex(index);
                            break;
                        }
                    }
                } else if (source && source == activeFileView() && searchApi.available() &&
                           searchApi.mirror(source, {next})) {
                    if (searchApi.notify)
                        searchApi.notify(source);
                    keepCurrentSelectionVisible();
                    refresh.start();
                }
            });
        dialog->open();
    }

    QWidget *activeFileView()
    {
        if (pass && pass->view) return pass->view;
        static const auto isActive = symbol<bool (*)(const void *)>("_ZNK11DolphinView8isActiveEv");
        if (!tabs || !tabs->currentWidget() || !isActive)
            return nullptr;
        QWidget *visible = nullptr;
        QWidget *active = nullptr;
        for (auto *view : tabs->currentWidget()->findChildren<QWidget *>()) {
            if (!view->inherits("DolphinView") || view->isHidden())
                continue;
            if (!view->property("dolphinSignalsInstalled").toBool()) {
                view->setProperty("dolphinSignalsInstalled", true);
                QObject::connect(view, SIGNAL(selectionChanged(KFileItemList)), &refresh, SLOT(start()));
                QObject::connect(view, SIGNAL(activated()), &refresh, SLOT(start()));
                QObject::connect(view, SIGNAL(modeChanged(DolphinView::Mode,DolphinView::Mode)), &refresh, SLOT(start()));
                // Keep the high-level signal above as the fallback and for
                // the inspector, footer and commands that need the full list.
                for (auto *object : view->findChildren<QObject *>()) {
                    if (object->inherits("KItemListSelectionManager") &&
                        object->metaObject()->indexOfSignal("selectionChanged(KItemSet,KItemSet)") >= 0) {
                        QObject::connect(object, SIGNAL(selectionChanged(KItemSet,KItemSet)), &batchRefresh, SLOT(start()));
                        break;
                    }
                }
                dolphinAttachFileMotion(view);
                view->installEventFilter(this);
                QObject::connect(view, SIGNAL(zoomLevelChanged(int,int)), &refresh, SLOT(start()));
                QObject::connect(view, SIGNAL(itemCountChanged()), &searchRefresh, SLOT(start()));
                QObject::connect(view, SIGNAL(itemCountChanged()), &refresh, SLOT(start()));
                QObject::connect(view, SIGNAL(sortRoleChanged(QByteArray)), &searchRefresh, SLOT(start()));
                QObject::connect(view, SIGNAL(sortOrderChanged(Qt::SortOrder)), &searchRefresh, SLOT(start()));
                loadingStarted.setMapping(view, view);
                loadingFinished.setMapping(view, view);
                if (customSearch) {
                    nativeSearchChanges.setMapping(view, view);
                    QObject::connect(view, SIGNAL(selectionChanged(KFileItemList)), &nativeSearchChanges, SLOT(map()));
                }
                QObject::connect(view, SIGNAL(directoryLoadingStarted()), &loadingStarted, SLOT(map()));
                QObject::connect(view, SIGNAL(directoryLoadingCompleted()), &loadingFinished, SLOT(map()));
                QObject::connect(view, SIGNAL(directoryLoadingCanceled()), &loadingFinished, SLOT(map()));
                QObject::connect(view, SIGNAL(directoryLoadingCompleted()), &refresh, SLOT(start()));
                QObject::connect(view, SIGNAL(directoryLoadingCanceled()), &refresh, SLOT(start()));
            }
            if (isActive(view))
                active = view;
            if (!visible)
                visible = view;
        }
        if (pass) pass->view = active ? active : visible;
        return active ? active : visible;
    }

    void keepCurrentSelectionVisible()
    {
        static const auto controller = symbol<void *(*)(const void *)>("_ZNK18KItemListContainer10controllerEv");
        static const auto selectionManager = symbol<const void *(*)(const void *)>("_ZNK19KItemListController16selectionManagerEv");
        static const auto currentItem = symbol<int (*)(const void *)>("_ZNK25KItemListSelectionManager11currentItemEv");
        static const auto selected = symbol<bool (*)(const void *, int)>("_ZNK25KItemListSelectionManager10isSelectedEi");
        static const auto itemView = symbol<void *(*)(const void *)>("_ZNK19KItemListController4viewEv");
        static const auto scrollTo = symbol<void (*)(void *, int, int)>("_ZN13KItemListView12scrollToItemEiNS_16ViewItemPositionE");
        const auto *view = activeFileView();
        if (!view || !controller || !selectionManager || !currentItem || !selected || !itemView || !scrollTo)
            return;
        for (auto *container : view->findChildren<QWidget *>()) {
            if (!container->inherits("KItemListContainer"))
                continue;
            auto *items = controller(container);
            if (!items)
                return;
            const auto *selection = selectionManager(items);
            auto *grid = itemView(items);
            if (selection && grid) {
                const int current = currentItem(selection);
                constexpr int nearest = 3; // KItemListView::Nearest in the guarded Dolphin build.
                if (current >= 0 && selected(selection, current))
                    scrollTo(grid, current, nearest);
            }
            return;
        }
    }

    void submitSearch()
    {
        if (!searchInput || !searchPanel)
            return;
        const auto current = currentLocation();
        const auto term = searchInput->text().trimmed();
        if (term.isEmpty() || !current.isValid())
            return;
        auto *tab = tabs ? tabs->currentWidget() : nullptr;
        const auto home = QUrl::fromLocalFile(QDir::homePath());
        QUrl base = current;
        if (current.scheme() == QLatin1String("filenamesearch")) {
            base = tab ? tab->property("dolphinSearchBase").toUrl() : QUrl();
            if (!base.isValid())
                base = QUrl(QUrlQuery(current).queryItemValue(QStringLiteral("url"), QUrl::FullyDecoded));
        }
        if (!base.isValid())
            base = home;
        if (tab)
            tab->setProperty("dolphinSearchBase", base);
        const auto from = current.scheme() != QLatin1String("filenamesearch") ||
            searchPanel->scope->currentIndex() == 0 ? base : home;
        QUrl url;
        url.setScheme(QStringLiteral("filenamesearch"));
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("search"), QString::fromLatin1(QUrl::toPercentEncoding(term)));
        query.addQueryItem(QStringLiteral("url"), QString::fromLatin1(QUrl::toPercentEncoding(from.toString())));
        query.addQueryItem(QStringLiteral("title"), QString::fromLatin1(QUrl::toPercentEncoding(label("Search: %1").arg(term))));
        url.setQuery(query);
        if (url == current)
            return;
        // Switching the stack first prevents the native search bar from
        // flashing while Dolphin handles the new URL synchronously.
        if (!inSearch)
            contentStack->setCurrentWidget(searchPanel);
        openUrl(url);
        if (!inSearch && currentLocation().scheme() != QLatin1String("filenamesearch"))
            contentStack->setCurrentWidget(nativeArea);
        refresh.start();
    }

    void hideNativeSearchBar(QWidget *view)
    {
        auto *container = view ? view->parentWidget() : nullptr;
        if (!container)
            return;
        for (auto *bar : container->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            // Dolphin 25.04 uses DolphinSearchBox. Its delayed search can
            // replace the title and clear a selection the user just made.
            if (!bar->inherits("Search::Bar") && !bar->inherits("DolphinSearchBox"))
                continue;
            if (!bar->isHidden() || bar->isEnabled()) {
                // The native pane is hidden behind our results, so Dolphin's
                // visibility check cannot close its bar when the URL changes.
                bar->setEnabled(false);
                bar->hide();
                if (bar->metaObject()->indexOfMethod("visibilityChanged(bool)") >= 0)
                    QMetaObject::invokeMethod(bar, "visibilityChanged", Qt::DirectConnection, Q_ARG(bool, false));
            }
            return;
        }
    }

    void leaveSearch()
    {
        const auto url = currentLocation();
        searchExpanded = false;
        if (url.scheme() == QLatin1String("filenamesearch")) {
            hideNativeSearchBar(activeFileView());
            openUrl(searchBase(url));
        }
        if (searchInput) {
            searchInput->clear();
            searchInput->clearFocus();
        }
        updateSearchMode();
        updateNavigation();
        QTimer::singleShot(0, this, [this] {
            if (!inSearch && !searchExpanded && searchShortcut && searchShortcut->isVisible())
                searchShortcut->setFocus(Qt::ShortcutFocusReason);
        });
        refresh.start();
    }

    QUrl searchBase(const QUrl &url) const
    {
        const auto *tab = tabs ? tabs->currentWidget() : nullptr;
        auto base = tab ? tab->property("dolphinSearchBase").toUrl() : QUrl();
        if (!base.isValid() || base.isEmpty())
            base = QUrl(QUrlQuery(url).queryItemValue(QStringLiteral("url"), QUrl::FullyDecoded));
        return base.isValid() && !base.isEmpty() ? base : QUrl::fromLocalFile(QDir::homePath());
    }

    void updateSearchMode()
    {
        if (!searchPanel || !searchInput)
            return;
        const auto url = currentLocation();
        const auto name = QStringLiteral("filenamesearch");
        const bool active = url.scheme() == name;
        auto *view = active || inSearch ? activeFileView() : nullptr;
        const bool enteringSearch = active && (!inSearch || observedSearchView != view);
        // The panel is shared by the window. Park filters only when leaving
        // the search in another pane or tab, never on Escape in the same view.
        constexpr auto savedFilters = "dolphinSearchFilters";
        if (observedSearchView && observedSearchView != view) {
            observedSearchView->setProperty(savedFilters, QVariantMap{
                {QStringLiteral("url"), observedSearchUrl},
                {QStringLiteral("indexes"), searchPanel->filterIndexes()}});
        }
        if (active) {
            const QUrlQuery query(url);
            const auto term = query.queryItemValue(QStringLiteral("search"), QUrl::FullyDecoded);
            const auto scope = QUrl(query.queryItemValue(QStringLiteral("url"), QUrl::FullyDecoded));
            if (observedSearchUrl != url || observedSearchView != view) {
                hideNativeSearchBar(view);
                if (observedSearchView != view) {
                    const auto saved = view ? view->property(savedFilters).toMap() : QVariantMap{};
                    searchPanel->setFilterIndexes(saved.value(QStringLiteral("url")).toUrl() == url
                        ? saved.value(QStringLiteral("indexes")).toList() : QVariantList{});
                    if (view && !saved.isEmpty())
                        view->setProperty(savedFilters, QVariant());
                } else if (term != QUrlQuery(observedSearchUrl).queryItemValue(QStringLiteral("search"), QUrl::FullyDecoded)) {
                    // A change of scope alone should keep the existing filters.
                    searchPanel->setFilterIndexes({});
                }
                observedSearchUrl = url;
                observedSearchView = view;
                if (searchInput->text() != term)
                    searchInput->setText(term);
                if (auto *tab = tabs ? tabs->currentWidget() : nullptr;
                    tab && !tab->property("dolphinSearchBase").toUrl().isValid())
                    tab->setProperty("dolphinSearchBase", scope);
                {
                    const QSignalBlocker block(searchPanel->scope);
                    searchPanel->scope->setCurrentIndex(scope == QUrl::fromLocalFile(QDir::homePath()) ? 1 : 0);
                }
                searchPanel->setScope(scope);
                searchPanel->setQuery(term);
                searchPanel->setResults({}, false);
                searchRefresh.start();
            }
        } else if (inSearch) {
            hideNativeSearchBar(observedSearchView);
            searchRefresh.stop();
            searchPanel->setFilterIndexes({});
            searchPanel->setResults({}, true);
            searchInput->clear();
            observedSearchUrl.clear();
            searchExpanded = false;
            observedSearchView = nullptr;
        }
        if (active != inSearch) {
            inSearch = active;
            contentStack->setCurrentWidget(active ? static_cast<QWidget *>(searchPanel) : nativeArea.data());
            if (!active && searchPanel->list->hasFocus() && nativeArea) {
                nativeArea->setFocus(Qt::OtherFocusReason);
            }
        }
        if (enteringSearch) {
            // Until the first batch arrives there are no actionable rows.
            syncSearchSelection();
            // Dolphin also focuses its hidden file view when switching
            // directly between two searches. Keep Escape in the visible UI.
            QTimer::singleShot(0, this, [this] {
                if (inSearch && searchInput && searchInput->isVisible() && !QApplication::activePopupWidget())
                    searchInput->setFocus(Qt::ShortcutFocusReason);
            });
        }
    }

    void updateSearchResults()
    {
        if (!inSearch || !searchPanel)
            return;
        const auto *view = activeFileView();
        if (view && view == observedSearchView && searchApi.url(view) == observedSearchUrl)
            searchPanel->setResults(searchApi.items(view), view->property("dolphinLoadedSearch").toUrl() == observedSearchUrl);
    }

    bool syncSearchSelection()
    {
        if (!inSearch || syncingSearch || !searchPanel || !observedSearchView ||
            observedSearchView != activeFileView() || searchApi.url(observedSearchView) != observedSearchUrl ||
            currentLocation() != observedSearchUrl)
            return false;
        const QScopedValueRollback guard(syncingSearch, true);
        const auto urls = searchPanel->selectedUrls();
        if (searchApi.mirror(observedSearchView, urls))
            return true;
        // Avoid recursively changing the selection inside selectionChanged.
        // Only clear the failed batch if it still belongs to this query.
        QTimer::singleShot(0, this, [this, urls, view = observedSearchView, query = observedSearchUrl] {
            if (inSearch && view && view == observedSearchView && query == observedSearchUrl &&
                searchPanel && urls == searchPanel->selectedUrls()) {
                searchPanel->list->clearSelection();
                searchRefresh.start();
                QToolTip::showText(QCursor::pos(), label("Results changed. Select the files again."), window);
            }
        });
        return false;
    }

    void openSearchItem(const QUrl &url, bool directory)
    {
        if (!url.isValid())
            return;
        if (directory)
            openUrl(url);
        else
            QDesktopServices::openUrl(url);
    }

    void searchContextMenu(const QPoint &point)
    {
        if (!inSearch || !searchPanel)
            return;
        auto *list = searchPanel->list;
        const auto row = list->indexAt(point);
        if (!row.isValid())
            return;
        const auto url = row.data(DolphinSearchResults::Url).toUrl();
        const bool directory = row.data(DolphinSearchResults::Directory).toBool();
        if (!list->selectionModel()->isSelected(row))
            list->selectionModel()->setCurrentIndex(row, QItemSelectionModel::ClearAndSelect);
        if (!url.isValid() || !syncSearchSelection())
            return;
        // Dolphin normally delays the edit-action update. Flush it before
        // reading permissions, just as its native context menu does.
        const QPointer<QWidget> view = observedSearchView;
        const auto query = observedSearchUrl;
        const auto urls = searchPanel->selectedUrls();
        if (!urls.contains(url))
            return;
        if (searchApi.notify)
            searchApi.notify(view);
        auto *menu = new QMenu(list);
        menu->setObjectName(QStringLiteral("DolphinSearchMenu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        // Results can arrive, reorder or disappear while a menu is open.
        // Never retain an index across that event loop, even a persistent one.
        const auto valid = [this, view, query, urls] {
            if (view && view == observedSearchView && query == observedSearchUrl &&
                searchPanel && urls == searchPanel->selectedUrls() && syncSearchSelection())
                return true;
            QToolTip::showText(QCursor::pos(), label("Results changed. Select the files again."), window);
            return false;
        };
        const auto add = [this, menu, valid](const QIcon &icon, const QString &title, auto action) {
            auto *item = menu->addAction(icon, title);
            connect(item, &QAction::triggered, this, [valid, action] {
                if (valid())
                    action();
            });
            return item;
        };
        const auto native = [this, add](const char *id, const QString &title) {
            const QPointer<QAction> action = nativeAction(id);
            if (!action || !action->isVisible())
                return;
            auto *item = add(action->icon(), title, [action] {
                if (action && action->isEnabled() && action->isVisible())
                    action->trigger();
            });
            item->setEnabled(action->isEnabled());
            connect(action, &QAction::enabledChanged, item, &QAction::setEnabled);
        };
        if (urls.size() == 1) {
            add(QIcon::fromTheme(QStringLiteral("document-open-symbolic")), label("Open"),
                [this, url, directory] { openSearchItem(url, directory); });
            if (directory && places)
                add(QIcon::fromTheme(QStringLiteral("tab-new-symbolic")), label("Open in new tab"),
                    [this, url] { openDriveTab(url); });
            add(QIcon::fromTheme(QStringLiteral("go-up-symbolic")), label("Open parent folder"),
                [this, url] { openUrl(url.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash)); });
            menu->addSeparator();
        } else {
            menu->addSection(label("%1 selected").arg(urls.size()));
        }
        native("edit_cut", label("Cut"));
        native("edit_copy", label("Copy"));
        add(QIcon::fromTheme(QStringLiteral("edit-copy-path-symbolic")),
            urls.size() == 1 ? label("Copy path") : label("Copy paths"), [urls] {
                QStringList paths;
                for (const auto &entry : urls)
                    paths << entry.toDisplayString(QUrl::PreferLocalFile | QUrl::RemovePassword);
                QApplication::clipboard()->setText(paths.join(QLatin1Char('\n')));
            })->setObjectName(QStringLiteral("DolphinCopyResultPath"));
        menu->addSeparator();
        // A single-item rename can start an inline editor in the hidden view.
        // Batch rename always uses Dolphin's dialog.
        if (urls.size() > 1)
            native("renamefile", label("Rename…"));
        native("movetotrash", label("Move to Trash"));
        native("properties", label("Properties"));
        menu->addSeparator();
        menu->addAction(label("Select all results"), this, [this, valid] {
            if (valid())
                searchPanel->selectVisible(false);
        });
        menu->addAction(label("Invert selection"), this, [this, valid] {
            if (valid())
                searchPanel->selectVisible(true);
        });
        menu->popup(list->viewport()->mapToGlobal(point));
    }

    void setupSearch(QWidget *center)
    {
        if (!customSearch)
            return;
        searchPanel = new DolphinSearchPanel(center, [owner = QPointer<WindowLayout>(this)] {
            if (owner && owner->inSearch) {
                owner->syncSearchSelection();
                owner->refresh.start();
            }
        });
        contentStack->addWidget(searchPanel);
        connect(&nativeSearchChanges, &QSignalMapper::mappedObject, this, [this](QObject *view) {
            if (inSearch && view == observedSearchView)
                syncSearchSelection();
        });
        nativeSelectAll = nativeAction("edit_select_all");
        nativeInvert = nativeAction("invert_selection");
        for (auto *action : {nativeSelectAll.data(), nativeInvert.data()}) {
            if (!action)
                continue;
            action->installEventFilter(this);
            // The Edit menu can trigger the native action directly, bypassing
            // Shortcut events. Restrict its effect to the filtered result set.
            connect(action, &QAction::triggered, this, [this, action] {
                if (!inSearch || !searchPanel)
                    return;
                if (!qobject_cast<QLineEdit *>(QApplication::focusWidget()))
                    searchPanel->selectVisible(action == nativeInvert);
                syncSearchSelection();
            });
        }
        // Completion belongs to one URL in one view. Background tabs can finish
        // while a different query is still receiving results.
        connect(&loadingStarted, &QSignalMapper::mappedObject, this, [](QObject *view) {
            view->setProperty("dolphinLoadedSearch", QVariant());
        });
        connect(&loadingFinished, &QSignalMapper::mappedObject, this, [this](QObject *view) {
            const auto url = searchApi.url(view);
            if (url.scheme() == QLatin1String("filenamesearch")) {
                view->setProperty("dolphinLoadedSearch", url);
                if (view == observedSearchView)
                    searchRefresh.start();
            }
        });
        auto *escape = new QShortcut(QKeySequence(Qt::Key_Escape), searchPanel);
        escape->setContext(Qt::WidgetWithChildrenShortcut);
        connect(escape, &QShortcut::activated, this, [this] { leaveSearch(); });
        connect(searchPanel->scope, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
            if (inSearch)
                submitSearch();
        });
        auto *list = searchPanel->list;
        connect(list, &QListView::activated, this, [this](const QModelIndex &item) {
            if (QApplication::keyboardModifiers() & (Qt::ControlModifier | Qt::ShiftModifier))
                return;
            openSearchItem(item.data(DolphinSearchResults::Url).toUrl(), item.data(DolphinSearchResults::Directory).toBool());
        });
        connect(list, &QListView::customContextMenuRequested, this, &WindowLayout::searchContextMenu);
    }

    void setupSelectionMenu(QToolButton *button, bool inspector)
    {
        auto *menu = new QMenu(button);
        QList<QAction *> nativeActions;
        auto add = [this, menu, &nativeActions](const char *text, const char *action) {
            auto *item = menu->addAction(label(text));
            nativeActions.append(item);
            connect(item, &QAction::triggered, this, [this, action] { activate(action); });
        };
        if (inspector)
            add("Copy", "edit_copy");
        add("Cut", "edit_cut");
        add("Rename…", "renamefile");
        if (inspector) {
            auto *path = menu->addAction(label("Copy location"));
            connect(path, &QAction::triggered, this, [this] {
                if (lastPreviewedUrl.isValid())
                    QApplication::clipboard()->setText(lastPreviewedUrl.toDisplayString(QUrl::PreferLocalFile));
            });
        } else {
            add("Copy location", "copy_location");
        }
        nativeActions.append(menu->addSeparator());
        add("Properties", "properties");
        if (inspector) {
            connect(menu, &QMenu::aboutToShow, this, [this, nativeActions] {
                for (auto *action : nativeActions)
                    action->setVisible(!inSearch);
            });
        }
        button->setMenu(menu);
        button->setPopupMode(QToolButton::InstantPopup);
    }

    void syncDriveSummary()
    {
        driveSummary = sharedChrome && visibleDrives != driveCount ? label("%1 of %2 drives").arg(visibleDrives).arg(driveCount)
            : visibleDrives == 1 ? label("1 drive") : label("%1 drives").arg(visibleDrives);
        driveTrailSummary = driveSummary;
        const int offline = computerView ? computerView->unmountedCount() : 0;
        if (offline && visibleDrives == driveCount && sharedChrome) {
            const int online = driveCount - offline;
            driveSummary = (online == 1 ? label("1 drive") : label("%1 drives").arg(online))
                + QStringLiteral(" · ") + (offline == 1 ? label("1 unmounted volume") :
                                             label("%1 unmounted volumes").arg(offline));
            driveTrailSummary = label("%1 volumes").arg(driveCount);
        }
        if (locationTrail)
            locationTrail->setDriveTotal(driveTrailSummary);
        if (onyx && inComputer && selectionCount)
            selectionCount->setText(driveSummary);
    }

    QList<QUrl> batchUrls()
    {
        if (inComputer || !batchView || batchView != activeFileView() || !searchApi.selected)
            return {};
        return searchApi.selected(batchView).urlList();
    }

    void refreshBatchIcons()
    {
        if (!batchCopy || !batchTrash) return;
        batchCopy->setIcon(quickSymbol(QuickGlyph::Copy,QIcon::fromTheme("edit-copy-symbolic")));
        batchTrash->setIcon(quickSymbol(QuickGlyph::Trash,QIcon::fromTheme("user-trash-symbolic")));
    }

    static QString noticeName(QString name)
    {
        return name.replace(QChar::LineFeed,' ').replace(QChar::CarriageReturn,' ').replace(QChar::Tabulation,' ');
    }

    // Only verify a clipboard write after Dolphin's own Copy or Cut action.
    // Never poll for URLs while painting, navigating or updating the footer.
    void confirmClipboard(ClipboardFeedback kind)
    {
        if (!batchBar || inComputer || !searchApi.selected || !designFlag("selectionBubble") ||
            !designFlag("clipboardFeedback")) return;
        auto *view=activeFileView();
        if (!view || (inSearch && view!=observedSearchView)) return;
        const auto *mime=QApplication::clipboard()->mimeData();
        if (!mime || !mime->hasUrls()) return;
        const bool cut=mime->data("application/x-kde-cutselection")=="1";
        if (cut!=(kind==ClipboardFeedback::Cut)) return;
        const auto urls=mime->urls();
        const auto selected=searchApi.selected(view).urlList();
        if (urls.isEmpty() || urls.size()!=selected.size()) return;
        if (urls!=selected && QSet<QUrl>(urls.cbegin(),urls.cend())!=QSet<QUrl>(selected.cbegin(),selected.cend())) return;
        feedback=kind;
        feedbackSource=mime;
        feedbackCount=int(urls.size());
        feedbackName=urls.size()==1 ? noticeName(urls.first().fileName()) : QString();
        removalTimer.stop();
        // The selection was checked above, including a copy made in the same
        // event loop turn as the last selection change.
        batchRefresh.stop();
        feedbackAttached=feedbackCount>1 && batchView==view;
        updateBatchBar(view,feedbackCount);
        if (feedbackAttached && !batchBar->graphicsEffect())
            DolphinReveal::play(batchCount,DolphinReveal::Actions,120);
    }

    void dismissClipboard()
    {
        if (feedback==ClipboardFeedback::None) return;
        feedback=ClipboardFeedback::None;
        feedbackSource.clear();
        feedbackName.clear();
        feedbackCount=0;
        feedbackAttached=false;
        refresh.start();
    }

    // The clipboard belongs to the window, not to the current folder. Never
    // attach file commands to an item left behind in a different view.
    void updateClipboardNotice(QWidget *surface, int bottom)
    {
        if (!clipboardNotice) return;
        const bool removed=removalTimer.isActive();
        if (!removed && !removalName.isEmpty()) removalName.clear();
        if ((!removed && (feedback==ClipboardFeedback::None || feedbackAttached)) || !surface || !surface->isVisible() ||
            !fileFrame->isAncestorOf(surface) || surface->height()<bottom+52 || surface->width()<156) {
            if (!clipboardNotice->isHidden()) clipboardNotice->hide();
            if (!clipboardNotice->accessibleName().isEmpty()) {
                clipboardName->clear();
                clipboardName->setToolTip({});
                clipboardName->setAccessibleName({});
                clipboardNotice->setAccessibleName({});
            }
            return;
        }
        const bool cutting=!removed && feedback==ClipboardFeedback::Cut;
        const auto verb=removed ? removalVerb : feedbackCount==1 ? label(cutting?"Cut to clipboard":"Copied")
                                         : label(cutting?"%1 cut":"%1 copied").arg(feedbackCount);
        const auto &name=removed ? removalName : feedbackName;
        const auto title=verb+(name.isEmpty()?QString():QStringLiteral(" · ")+name);
        const bool changed=clipboardNotice->accessibleName()!=title;
        if (changed) {
            clipboardNotice->setAccessibleName(title);
            clipboardStatus->setText((cutting?QStringLiteral("✂︎  "):QStringLiteral("✓  "))+verb);
            clipboardName->setAccessibleName(name);
            clipboardName->setVisible(!name.isEmpty());
        }
        const auto glyph=removed?QuickGlyph::Trash:cutting?QuickGlyph::Cut:QuickGlyph::Copy;
        const auto ink=coloredQuickActions() ? quickInk(glyph,designLightIcons())
                                              : clipboardNotice->palette().color(QPalette::WindowText);
        if (clipboardStatus->palette().color(QPalette::WindowText)!=ink) {
            auto pal=clipboardStatus->palette();
            pal.setColor(QPalette::WindowText,ink);
            clipboardStatus->setPalette(pal);
        }
        clipboardNotice->ensurePolished();
        const int room=surface->width()-16;
        const int base=clipboardNotice->sizeHint().width();
        const auto fm=clipboardName->fontMetrics();
        const int limit=qBound(0,room-base,24*fm.horizontalAdvance('n'));
        const auto text=fm.elidedText(name,Qt::ElideRight,limit);
        if (changed || clipboardName->text()!=text) {
            clipboardName->setText(text);
            clipboardName->setToolTip(text==name?QString():Qt::convertFromPlainText(name));
        }
        const int width=qMin(room,base+fm.horizontalAdvance(text)+1);
        const int height=clipboardNotice->sizeHint().height();
        const auto origin=surface->mapTo(fileFrame,QPoint((surface->width()-width)/2,surface->height()-bottom-height));
        clipboardNotice->setGeometry(QRect(origin,QSize(width,height)));
        const bool entering=clipboardNotice->isHidden();
        if (entering) clipboardNotice->show();
        if (entering || changed) clipboardNotice->raise();
        if (entering || changed) DolphinReveal::play(clipboardNotice,DolphinReveal::Actions,105);
    }

    void setupBatchBar(QWidget *frame)
    {
        if (!selectionApiAvailable()) return;
        // Only the toolbar itself sits above the files. A row in the frame
        // layout would shrink the viewport and intercept both side margins.
        batchBar = new QWidget(frame);
        batchBar->setObjectName(QStringLiteral("DolphinBatchBar"));
        batchBar->setAttribute(Qt::WA_StyledBackground);
        auto *row = new QHBoxLayout(batchBar);
        row->setContentsMargins(14, 4, 6, 4);
        row->setSpacing(4);
        batchCount = new DolphinElidedLabel(Qt::ElideRight, batchBar);
        row->addWidget(batchCount, 1);
        const auto add = [this, row](const char *name, const char *icon, const char *title, const char *id) {
            auto *button = iconButton(batchBar, name, icon, title);
            button->setFixedSize(30, 30);
            row->addWidget(button);
            const QPointer<QAction> action = id ? nativeAction(id) : nullptr;
            if (id) {
                button->setEnabled(action && action->isEnabled() && action->isVisible());
                if (action)
                    connect(action, &QAction::changed, button, [button, action] {
                        button->setEnabled(action && action->isEnabled() && action->isVisible());
                    });
            }
            connect(button, &QToolButton::pressed, this, [this] { pressedUrls = batchUrls(); });
            connect(button, &QToolButton::clicked, this, [this, action, id] {
                const auto urls = std::exchange(pressedUrls, QList<QUrl>{});
                if (urls.size() < 2 || urls != batchUrls() || (inSearch && !syncSearchSelection()))
                    return;
                if (!id) {
                    if (feedbackAttached) dismissClipboard();
                    if (inSearch)
                        searchPanel->list->clearSelection();
                    else if (searchApi.clear)
                        searchApi.clear(batchView);
                } else if (action && action->isEnabled() && action->isVisible() && urls == batchUrls()) {
                    action->trigger();
                }
            });
            return button;
        };
        batchCopy=add("DolphinBatchCopy", "edit-copy-symbolic", "Copy", "edit_copy");
        batchTrash=add("DolphinBatchTrash", "user-trash-symbolic", "Move to Trash", "movetotrash");
        refreshBatchIcons();
        add("DolphinBatchClear", "window-close-symbolic", "Clear selection", nullptr);
        batchBar->hide();
        clipboardNotice=new QWidget(frame);
        clipboardNotice->setObjectName("DolphinClipboardNotice");
        clipboardNotice->setAttribute(Qt::WA_StyledBackground);
        auto *noticeRow=new QHBoxLayout(clipboardNotice);
        noticeRow->setContentsMargins(14,4,6,4);
        noticeRow->setSpacing(9);
        clipboardStatus=new QLabel(clipboardNotice);
        clipboardStatus->setObjectName("DolphinClipboardStatus");
        clipboardStatus->setTextFormat(Qt::PlainText);
        noticeRow->addWidget(clipboardStatus);
        clipboardName=new QLabel(clipboardNotice);
        clipboardName->setObjectName("DolphinClipboardName");
        clipboardName->setTextFormat(Qt::PlainText);
        clipboardName->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        noticeRow->addWidget(clipboardName,1);
        auto *close=iconButton(clipboardNotice,"DolphinClipboardDismiss","window-close-symbolic","Hide confirmation");
        close->setFixedSize(30,30);
        noticeRow->addWidget(close);
        clipboardNotice->hide();
        removalTimer.setSingleShot(true);
        removalTimer.setTimerType(Qt::PreciseTimer);
        connect(&removalTimer,&QTimer::timeout,this,[this]{refresh.start();});
        connect(close,&QToolButton::clicked,this,[this]{
            if (removalTimer.isActive()) {
                removalTimer.stop();
                refresh.start();
            } else dismissClipboard();
        });
        if (auto *paste=nativeAction("edit_paste"))
            connect(paste,&QAction::triggered,this,[this]{dismissClipboard();});
        for (auto kind : {ClipboardFeedback::Copy,ClipboardFeedback::Cut}) {
            if (auto *action=nativeAction(kind==ClipboardFeedback::Copy?"edit_copy":"edit_cut"))
                connect(action,&QAction::triggered,this,[this,kind]{confirmClipboard(kind);},Qt::QueuedConnection);
        }
        connect(QApplication::clipboard(),&QClipboard::dataChanged,this,[this] {
            if (feedback==ClipboardFeedback::None) return;
            // Qt Wayland can announce the same write again when the compositor
            // acknowledges it. Track identity only, without retaining its data.
            if (feedbackSource && feedbackSource==QApplication::clipboard()->mimeData()) return;
            dismissClipboard();
        });
    }

    static int selectedCount(const QWidget *view)
    {
        static const auto count = symbol<int (*)(const void *)>("_ZNK11DolphinView18selectedItemsCountEv");
        return view && count ? count(view) : 0;
    }

    void updateBatchBar(QWidget *view, int count)
    {
        if (!batchBar)
            return;
        if (inSearch && searchPanel) {
            count = searchPanel->selectedUrls().size();
            view = observedSearchView;
        }
        const bool enabled=designFlag("selectionBubble");
        if (feedback!=ClipboardFeedback::None && (!enabled || !designFlag("clipboardFeedback") || !feedbackSource))
            dismissClipboard();
        if (removalTimer.isActive() && (!enabled || !designFlag("removalFeedback"))) removalTimer.stop();
        if (batchView!=view || count!=feedbackCount) feedbackAttached=false;
        const bool notice=removalTimer.isActive() || feedback!=ClipboardFeedback::None;
        QWidget *surface = nullptr;
        if (inComputer && notice && computerView && computerView->driveArea())
            surface=computerView->driveArea()->viewport();
        else if (!inComputer && view && enabled && (count>=2 || notice)) {
            if (inSearch && searchPanel)
                surface = searchPanel->list->viewport();
            else if (auto *files = view->findChild<QGraphicsView *>())
                surface = files->viewport();
        }
        // Track the viewport, including changes to scrollbars and split panes.
        if (surface != batchSurface) {
            if (batchSurface)
                batchSurface->removeEventFilter(this);
            batchSurface = surface;
            if (batchSurface)
                batchSurface->installEventFilter(this);
        }
        const int room = surface ? surface->width() - 12 : 0;
        if (inComputer || count<2 || !surface || !surface->isVisible() || !fileFrame->isAncestorOf(surface) || room < 175 || surface->height() < 90 ||
            !searchApi.selected || !searchApi.clear) {
            if (batchView && batchBar->isVisible() && batchView == view && !inComputer) {
                batchBar->setEnabled(false);
                DolphinReveal::play(batchBar, DolphinReveal::Actions, 80, true,
                                    [bar = batchBar] { if (bar && !bar->isEnabled()) bar->hide(); });
            } else if (batchBar->isEnabled() || !view || inComputer) {
                batchBar->hide();
            }
            feedbackAttached=false;
            updateClipboardNotice(surface,8);
            batchView.clear();
            pressedUrls.clear();
            return;
        }
        const bool changedView = batchView != view;
        if (changedView)
            pressedUrls.clear();
        batchView = view;
        batchBar->ensurePolished();
        const bool confirmed=feedbackAttached && feedback!=ClipboardFeedback::None;
        const bool cutting=feedback==ClipboardFeedback::Cut;
        const auto selected=label("%1 selected").arg(count);
        const auto copied=label("%1 copied").arg(count);
        const auto cut=label("%1 cut").arg(count);
        const auto title=confirmed ? (cutting?cut:copied) : selected;
        // Keep room for filenames in narrow windows and split panes. The
        // ignored-width label is the only part missing from the layout hint.
        const auto hint = batchBar->sizeHint();
        const int controls = hint.width() + 8;
        const auto metrics = batchCount->fontMetrics();
        // Reserve the longest label so Copy and Trash never move under the
        // pointer. In tight spaces distinguish Cut without relying on color.
        const auto tick=QStringLiteral("✓  ");
        const auto scissors=QStringLiteral("✂︎  ");
        const auto shortCount=QString::number(count);
        const int full=std::max({metrics.horizontalAdvance(selected),metrics.horizontalAdvance(tick+copied),
                                 metrics.horizontalAdvance(tick+cut)});
        const bool compact=room<controls+full+360;
        const int span=compact ? qMax(metrics.horizontalAdvance(tick+shortCount),
                                      metrics.horizontalAdvance(scissors+shortCount)) : full;
        const auto prefix=confirmed ? (compact && cutting ? scissors : tick) : QString();
        const auto text=prefix+(compact?shortCount:title);
        if (batchCount->text()!=text || batchCount->accessibleName()!=title) {
            batchCount->setText(text);
            batchCount->setAccessibleName(title);
            batchCount->setToolTip(compact ? title : QString());
        }
        const auto ink=confirmed && coloredQuickActions()
            ? quickInk(cutting?QuickGlyph::Cut:QuickGlyph::Copy,designLightIcons())
            : batchBar->palette().color(QPalette::WindowText);
        if (batchCount->palette().color(QPalette::WindowText)!=ink) {
            auto pal=batchCount->palette();
            pal.setColor(QPalette::WindowText,ink);
            batchCount->setPalette(pal);
        }
        const int width = qMin(room, controls + span);
        const int height = hint.height();
        const auto topLeft = surface->mapTo(fileFrame, QPoint((surface->width() - width) / 2,
                                                             surface->height() - height - 8));
        batchBar->setGeometry(QRect(topLeft, QSize(width, height)));
        const bool entering = batchBar->isHidden() || !batchBar->isEnabled();
        if (entering) {
            batchBar->setEnabled(true);
            batchBar->show();
        }
        if (entering || changedView)
            batchBar->raise();
        if (entering)
            DolphinReveal::play(batchBar, DolphinReveal::Actions, 95);
        updateClipboardNotice(surface,height+14);
    }

    void setupSelection()
    {
        auto *tabArea = window->takeCentralWidget();
        if (!tabArea)
            return;
        auto *center = new QWidget(window);
        center->setObjectName(QStringLiteral("DolphinFileArea"));
        fileArea = center;
        fileArea->installEventFilter(this);
        auto *inset = new QVBoxLayout(center);
        inset->setContentsMargins(0, 8, 8, 8);
        auto *frame = new DolphinFileFrame(center);
        frame->setObjectName(QStringLiteral("DolphinFileFrame"));
        frame->setAttribute(Qt::WA_StyledBackground);
        frame->installEventFilter(this);
        fileFrame = frame;
        inset->addWidget(frame);
        auto *column = new QVBoxLayout(frame);
        column->setContentsMargins(1, 1, 1, 1);
        column->setSpacing(0);
        nativeArea = tabArea;
        contentStack = new QStackedLayout;
        column->addLayout(contentStack, 1);
        contentStack->addWidget(tabArea);
        setupSearch(frame);
        auto *model = places && places->model() && places->model()->inherits("KFilePlacesModel") ? places->model() : nullptr;
        const auto updateCounts = [this](int total, int visible) {
            driveCount = total;
            visibleDrives = visible;
            syncDriveSummary();
            if (sidebar)
                sidebar->setComputerCount(total);
        };
        computerView = new DolphinComputerView(model, updateCounts, [this](const QUrl &url) { openUrl(url); },
                                               [this](const QUrl &url) { openDriveTab(url); }, frame);
        computerView->visibilityChanged = [this] {
            if (!computerView) return;
            for (auto *button : {manageDrives.data(), manageClassic.data()})
                if (button) button->setChecked(computerView->managing());
            const auto *registry = computerView->registry.data();
            if (registry && registry->unreachable(currentLocation()))
                openUrl(dolphinComputerUrl());
            refresh.start();
        };
        contentStack->addWidget(computerView);
        if (sidebar)
            sidebar->linkDrives(computerView);
        if (auto *reload = nativeAction("view_redisplay"))
            connect(reload, &QAction::triggered, computerView, &DolphinComputerView::reload);
        contentStack->setCurrentWidget(tabArea);
        setupBatchBar(frame);
        selectionBar = new QWidget(frame);
        selectionBar->setObjectName(QStringLiteral("DolphinSelectionBar"));
        selectionBar->setMinimumHeight(35);
        selectionBar->hide();
        column->addWidget(selectionBar);
        auto *row = new QHBoxLayout(selectionBar);
        row->setContentsMargins(9, 3, 6, 3);
        row->setSpacing(5);
        selectionCount = new DolphinElidedLabel(Qt::ElideRight, selectionBar);
        selectionCount->setObjectName(QStringLiteral("DolphinSelectionCount"));
        row->addWidget(selectionCount, 1);
        selectionName = new DolphinSelectionName(selectionBar);
        selectionName->setObjectName(QStringLiteral("DolphinSelectedFilename"));
        selectionName->hide();
        row->addWidget(selectionName, 1);
        driveMessage = new DolphinElidedLabel(Qt::ElideMiddle, selectionBar);
        driveMessage->setObjectName(QStringLiteral("DolphinDriveMessage"));
        driveMessage->hide();
        row->addWidget(driveMessage, 2);
        undoDrive = iconButton(selectionBar, "DolphinDriveUndo", "edit-undo-symbolic", "Undo");
        undoDrive->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        undoDrive->hide();
        row->addWidget(undoDrive);
        connect(undoDrive, &QToolButton::clicked, this, [this] {
            if (computerView && computerView->registry) computerView->registry->undo();
        });

        auto *open = iconButton(selectionBar, "DolphinSelectionOpen", "document-open-symbolic", "Open");
        auto *copy = iconButton(selectionBar, "DolphinSelectionCopy", "edit-copy-symbolic", "Copy");
        auto *more = iconButton(selectionBar, "DolphinSelectionMore", "view-more-horizontal-symbolic", "More actions");
        for (auto *button : {open, copy}) {
            button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            button->setFixedHeight(28);
        }
        more->setFixedSize(30, 28);
        for (auto *button : {open, copy, more}) {
            selectionButtons.append(button);
            row->addWidget(button);
        }
        connect(open, &QToolButton::clicked, this, [this] {
            if (auto *view = activeFileView()) {
                for (auto *candidate : view->findChildren<QWidget *>()) {
                    if (candidate->inherits("KItemListContainer")) {
                        QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
                        QApplication::sendEvent(candidate, &enter);
                        break;
                    }
                }
            }
        });
        connect(copy, &QToolButton::clicked, this, [this] { activate("edit_copy"); });
        setupSelectionMenu(more, false);
        if (commands && commandTail && transferHistory) {
            transfers = new TransferUI::Panel(window,selectionBar,row,commands,commandTail,transferHistory,
                [this]{refresh.start();},[this](const QUrl &url){openUrl(url);});
        }
        footerList = iconButton(selectionBar, "DolphinFooterList", "view-list-details-symbolic", "List");
        footerGrid = iconButton(selectionBar, "DolphinFooterGrid", "view-grid-symbolic", "Grid");
        for (auto *button : {footerList.data(), footerGrid.data()}) {
            button->setFixedSize(28, 27);
            button->setCheckable(true);
            button->hide();
            row->addWidget(button);
        }
        connect(footerList, &QToolButton::clicked, this, [this] { chooseView(true); });
        connect(footerGrid, &QToolButton::clicked, this, [this] { chooseView(false); });
        emptyFolder = new QWidget(frame);
        emptyFolder->setObjectName(QStringLiteral("DolphinEmptyFolder"));
        emptyFolder->setAttribute(Qt::WA_StyledBackground);
        emptyFolder->setMinimumWidth(226);
        auto *emptyLayout = new QVBoxLayout(emptyFolder);
        emptyLayout->setContentsMargins(8, 3, 8, 3);
        emptyLayout->setSpacing(9);
        auto *emptyIcon = new DolphinEmptyArt(emptyFolder);
        emptyIcon->setObjectName(QStringLiteral("DolphinEmptyIcon"));
        emptyLayout->addWidget(emptyIcon, 0, Qt::AlignHCenter);
        auto *emptyTitle = new QLabel(label("This folder is empty"), emptyFolder);
        emptyTitle->setObjectName(QStringLiteral("DolphinEmptyTitle"));
        emptyLayout->addWidget(emptyTitle, 0, Qt::AlignHCenter);
        emptyCreate = iconButton(emptyFolder, "DolphinEmptyCreate", "folder-new-symbolic", "New folder");
        emptyCreate->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        emptyLayout->addWidget(emptyCreate, 0, Qt::AlignHCenter);
        if (auto *create = nativeAction("create_dir")) {
            connect(emptyCreate, &QToolButton::clicked, create, &QAction::trigger);
            connect(create, &QAction::changed, this, [this] { refresh.start(); });
        }
        emptyFolder->hide();
        window->setCentralWidget(center);
        auto *back = nativeAction("go_back");
        auto *forward = nativeAction("go_forward");
        if (back && forward && designFlag("swipe")) {
            new DolphinHistorySwipe(frame, tabs, back, forward, [this]() -> QAbstractScrollArea * {
                if (inComputer)
                    return computerView ? computerView->driveArea() : nullptr;
                if (inSearch)
                    return searchPanel->list;
                if (const auto *view = activeFileView()) {
                    for (auto *area : view->findChildren<QAbstractScrollArea *>()) {
                        if (area->inherits("KItemListContainer"))
                            return area;
                    }
                }
                return nullptr;
            }, [this](bool previous) { return historyDestination(previous); });
        }
    }

    // A view briefly has zero rows while KIO is loading a directory. Do
    // not open it again on the input thread. Probe only settled empty views
    // for hidden files. At most one request per window can be in flight.
    void probeEmptyDirectory()
    {
        if (probingEmpty || !checkedEmptyUrl.isLocalFile()) return;
        probingEmpty = true;
        auto work = std::make_shared<QPromise<QPair<bool,bool>>>();
        work->start();
        connect(&emptyCheck, &QFutureWatcherBase::finished, this, [this, revision=emptyRevision] {
            probingEmpty = false;
            if (revision != emptyRevision) {
                if (checkedEmptyUrl.isLocalFile() && !checkEmpty.isActive()) checkEmpty.start();
                return;
            }
            const auto result = emptyCheck.result();
            directoryEmpty = result.first;
            directoryWritable = result.second;
            if (directoryEmpty) refresh.start();
        }, Qt::SingleShotConnection);
        emptyCheck.setFuture(work->future());
        QThreadPool::globalInstance()->start([work,path=checkedEmptyUrl.toLocalFile()] {
            const QFileInfo folder(path);
            const auto entries = QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot;
            const bool empty = folder.isDir() && folder.isReadable() && !QDirIterator(path, entries).hasNext();
            work->addResult(qMakePair(empty, empty && folder.isWritable()));
            work->finish();
        });
    }

    void updateEmptyFolder()
    {
        static const auto itemCount = symbol<int (*)(const void *)>("_ZNK11DolphinView10itemsCountEv");
        static const auto nameFilter = symbol<QString (*)(const void *)>("_ZNK11DolphinView10nameFilterEv");
        static const auto viewUrl = symbol<QUrl (*)(const void *)>("_ZNK11DolphinView3urlEv");
        if (!emptyFolder || !itemCount || !nameFilter || !viewUrl)
            return;
        // The extra empty-state widget belongs to the whole frame. In split
        // view let Dolphin draw its own message within each pane.
        auto *view = inSearch || inComputer || splitVisible() ? nullptr : activeFileView();
        const auto url = view ? viewUrl(view) : QUrl();
        if (!view || !url.isLocalFile() || itemCount(view) > 0 || !nameFilter(view).isEmpty()) {
            if (!checkedEmptyUrl.isEmpty()) {
                checkedEmptyUrl.clear();
                ++emptyRevision;
                checkEmpty.stop();
            }
            setEmptyPlaceholder(nullptr);
            emptyFolder->hide();
            return;
        }
        if (url != checkedEmptyUrl) {
            checkedEmptyUrl = url;
            directoryEmpty = directoryWritable = false;
            ++emptyRevision;
            checkEmpty.start();
        }
        if (!directoryEmpty) {
            setEmptyPlaceholder(nullptr);
            emptyFolder->hide();
            return;
        }
        const auto *create = nativeAction("create_dir");
        emptyCreate->setVisible(create && create->isEnabled() && directoryWritable);
        emptyFolder->adjustSize();
        auto overlay = emptyFolder->rect();
        overlay.moveCenter(view->contentsRect().center());
        const int top = currentViewMode() == 1 ? view->fontMetrics().height() + 16 : 6;
        if (!view->contentsRect().adjusted(6, top, -6, -6).contains(overlay)) {
            setEmptyPlaceholder(nullptr);
            emptyFolder->hide();
            return;
        }
        setEmptyPlaceholder(view);
        emptyFolder->move(view->mapTo(emptyFolder->parentWidget(), overlay.topLeft()));
        const bool entering = emptyFolder->isHidden();
        emptyFolder->show();
        if (entering)
            DolphinReveal::play(emptyFolder, DolphinReveal::Empty, 160);
        emptyFolder->raise();
    }

    void setEmptyPlaceholder(QWidget *view)
    {
        if (emptyPlaceholder && emptyPlaceholder->parentWidget() != view) {
            auto *previousView = emptyPlaceholder->parentWidget();
            emptyPlaceholder->removeEventFilter(this);
            emptyPlaceholder = nullptr;
            static const auto restore = symbol<void (*)(void *)>("_ZN11DolphinView22updatePlaceholderLabelEv");
            if (restore && previousView)
                restore(previousView);
        }
        if (!view)
            return;
        if (!emptyPlaceholder) {
            // DolphinView builds its native loading and empty label with this attribute.
            for (auto *label : view->findChildren<QLabel *>(QString(), Qt::FindDirectChildrenOnly)) {
                if (label->testAttribute(Qt::WA_TransparentForMouseEvents)) {
                    emptyPlaceholder = label;
                    label->installEventFilter(this);
                    break;
                }
            }
        }
        if (emptyPlaceholder)
            emptyPlaceholder->hide();
    }

    void polishDetails()
    {
        if (currentViewMode() != 1)
            return;
        auto *view = activeFileView();
        if (!view || view->property("dolphinDetailsInsetApplied").toBool())
            return;
        static const auto controller = symbol<void *(*)(const void *)>("_ZNK18KItemListContainer10controllerEv");
        static const auto listView = symbol<QGraphicsWidget *(*)(const void *)>("_ZNK19KItemListController4viewEv");
        static const auto header = symbol<void *(*)(const void *)>("_ZNK13KItemListView6headerEv");
        static const auto pad = symbol<void (*)(void *, qreal, qreal)>("_ZN15KItemListHeader14setSidePaddingEdd");
        static const auto stripes = symbol<void (*)(void *, bool)>("_ZN13KItemListView23setAlternateBackgroundsEb");
        if (!controller || !listView || !header || !pad)
            return;
        for (auto *container : view->findChildren<QWidget *>()) {
            if (!container->inherits("KItemListContainer"))
                continue;
            if (auto *manager = controller(container)) {
                if (auto *list = listView(manager)) {
                    if (auto *columns = header(list)) {
                        pad(columns, 0, 0);
                        if (stripes)
                            stripes(list, false);
                        for (auto *child : list->childItems()) {
                            auto *item = child->toGraphicsObject();
                            if (item && item->inherits("KItemListHeaderWidget")) {
                                auto *heading = static_cast<QGraphicsWidget *>(item);
                                heading->setStyle(new DolphinDetailsHeaderStyle(heading, list));
                                break;
                            }
                        }
                        view->setProperty("dolphinDetailsInsetApplied", true);
                    }
                }
            }
            break;
        }
    }

    static QWidget *floatingStatusFor(QWidget *view)
    {
        auto *container = view ? view->parentWidget() : nullptr;
        if (!container || !container->layout())
            return nullptr;
        for (auto *child : container->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            if (child->inherits("DolphinStatusBar") && container->layout()->indexOf(child) < 0)
                return child;
        }
        return nullptr;
    }

    void updateFloatingStatus(QWidget *view)
    {
        static const auto setOffset = symbol<void (*)(void *, int)>("_ZN11DolphinView18setStatusBarOffsetEi");
        QList<QPointer<QWidget>> managed;
        if (view) {
            const auto *page = tabs ? tabs->currentWidget() : nullptr;
            const auto views = page ? page->findChildren<QWidget *>() : QList<QWidget *>{view};
            for (auto *candidate : views) {
                if (!candidate->inherits("DolphinView") || !candidate->isVisible())
                    continue;
                if (auto *status = floatingStatusFor(candidate)) {
                    managed.append(status);
                    status->hide();
                    if (setOffset)
                        setOffset(candidate, 0);
                }
            }
        }
        for (const auto &status : std::as_const(hiddenStatusBars)) {
            if (status && !managed.contains(status))
                status->show();
        }
        hiddenStatusBars = std::move(managed);
    }

    void updateSelection(QWidget *view, int count, const QUrl &selected, bool narrow)
    {
        static const auto request = symbol<void (*)(void *)>("_ZN11DolphinView20requestStatusBarTextEv");
        if (!selectionBar || !selectionCount)
            return;
        const auto *floatingStatus = floatingStatusFor(view);
        updateFloatingStatus(view);
        if (statusView != view) {
            QObject::disconnect(statusText);
            statusView = view;
            selectionCount->clear();
            if (view) {
                statusText = QObject::connect(view, SIGNAL(statusBarTextChanged(QString)),
                                              selectionCount, SLOT(setText(QString)));
                if (request)
                    request(view);
            }
        }
        const bool inspectorOwnsSelection = selected.isValid() && selected == lastPreviewedUrl &&
            previewDock && previewDock->isVisible() && previewOpen && !previewOpen->isHidden();
        const bool showViews = onyx && !inSearch;
        auto *registry = computerView ? computerView->registry.data() : nullptr;
        const bool message = registry && !registry->notice.isEmpty();
        if (message) {
            driveMessage->setText(registry->notice);
            driveMessage->setToolTip(Qt::convertFromPlainText(registry->notice));
        }
        driveMessage->setVisible(message);
        undoDrive->setVisible(message && !registry->pending.isEmpty());
        const bool show = (transfers && transfers->inFooter()) || message || ((floatingStatus || count > 0 || (showViews && inComputer)) && !inspectorOwnsSelection);
        if (inComputer && selectionCount->text() != driveSummary)
            selectionCount->setText(driveSummary);
        if (showViews) {
            const int mode = displayedMode();
            footerList->setChecked(mode == 1);
            footerGrid->setChecked(mode == 0);
        }
        footerList->setVisible(showViews);
        footerGrid->setVisible(showViews);
        const auto filename = selected.fileName();
        const bool useFilename = !filename.isEmpty();
        if (useFilename) {
            if (selectionName->text() != filename)
                selectionName->setText(filename);
            selectionName->setToolTip(selected.toDisplayString(QUrl::PreferLocalFile));
        }
        if (selectionCount->isHidden() != useFilename) {
            selectionCount->setVisible(!useFilename);
            selectionName->setVisible(useFilename);
        }
        if (selectionBar->isHidden() == show) {
            selectionBar->setVisible(show);
            if (count > 0)
                revealSelection.start();
        }
        const auto style = narrow ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon;
        const bool showActions = count > 0 && !showViews;
        for (auto *button : selectionButtons) {
            if (button->objectName() == QLatin1String("DolphinSelectionCopy") && batchView) {
                button->hide();
                continue;
            }
            if (button->isHidden() == showActions)
                button->setVisible(showActions);
            if (button != selectionButtons.last() && button->toolButtonStyle() != style) {
                button->setToolButtonStyle(style);
                button->setMinimumWidth(narrow ? 32 : 0);
                button->setMaximumWidth(narrow ? 32 : QWIDGETSIZE_MAX);
            }
        }
    }

    void updateComputerMode()
    {
        if (!computerView)
            return;
        const auto location = currentLocation();
        if (location.isValid() && motionLocation != location) {
            if (designFlag("fxFolder") && motionLocation.isValid() && !inSearch && fileFrame && dolphinMotionEnabled(fileFrame)) {
                const bool back = location.isParentOf(motionLocation) ||
                    (reverseNavigation.isValid() && reverseNavigation.elapsed() < 450);
                // Animate the live viewport only. The sidebar, split divider,
                // selection and drop coordinates stay in place during navigation.
                auto *view = activeFileView();
                auto *scene = view ? view->findChild<QGraphicsView *>() : nullptr;
                auto *surface = scene ? scene->viewport() : nullptr;
                if (pageFade && pageFade->isVisible()) {
                    // Switching tabs already plays the lighter page transition.
                } else if (surface && surface->isVisible() && location != dolphinComputerUrl()) {
                    auto *veil = static_cast<DolphinPageFade *>(surface->findChild<QWidget *>(
                        QStringLiteral("DolphinFolderTransition"), Qt::FindDirectChildrenOnly));
                    if (!veil) {
                        veil = new DolphinPageFade(surface);
                        veil->setObjectName(QStringLiteral("DolphinFolderTransition"));
                    }
                    veil->reveal(surface->isRightToLeft()!=back ? -1 : 1);
                } else {
                    if (!pageFade)
                        pageFade = new DolphinPageFade(fileFrame);
                    pageFade->reveal();
                }
            }
            reverseNavigation.invalidate();
            motionLocation = location;
        }
        const bool active = location == dolphinComputerUrl();
        // A pre-existing split (e.g. restored session) must remain closable.
        if (active && !splitVisible()) {
            // Dolphin assigns F3 to a separate QAction, not to the submenu.
            for (auto *action : {splitAction.data(), splitShortcut.data()}) {
                if (action && action->isEnabled()) {
                    if (!suspendedSplitActions.contains(action))
                        suspendedSplitActions.append(action);
                    action->setEnabled(false);
                }
            }
        } else if (!suspendedSplitActions.isEmpty()) {
            for (const auto &action : std::as_const(suspendedSplitActions))
                if (action)
                    action->setEnabled(true);
            suspendedSplitActions.clear();
        }
        if (active == inComputer)
            return;
        inComputer = active;
        for (auto &entry : computerActions) {
            if (entry.action) {
                if (active)
                    entry.enabled = entry.action->isEnabled();
                entry.action->setEnabled(!active && entry.enabled);
            }
        }
        if (nativePaste) {
            if (active) {
                pasteWasEnabled = nativePaste->isEnabled();
                nativePaste->setEnabled(false);
            } else if (window->metaObject()->indexOfMethod("updatePasteAction()") >= 0) {
                QMetaObject::invokeMethod(window, "updatePasteAction", Qt::DirectConnection);
            } else {
                nativePaste->setEnabled(pasteWasEnabled);
            }
        }
        if (!active && computerFilter)
            computerFilter->clear();
        if (previewDock) {
            if (active) {
                restoreComputerPreview = previewDock->isVisible();
                previewDock->hide();
            } else if (restoreComputerPreview) {
                previewDock->show();
            }
        }
        if (auto *action = nativeAction("show_information_panel"))
            action->setEnabled(!active);
        if (previewAction)
            previewAction->setEnabled(!active);
        if (auto *action = nativeAction("go_up"))
            action->setEnabled(!active && KIO::upUrl(location) != location);
        if (searchInput)
            searchInput->setEnabled(!active);
        searchExpanded = false;
        auto *target = active ? static_cast<QWidget *>(computerView) :
            inSearch ? static_cast<QWidget *>(searchPanel) : nativeArea.data();
        if (target && contentStack->currentWidget() != target)
            contentStack->setCurrentWidget(target);
    }

    void syncNavigationFrame()
    {
        if (!commands || !computerTools || !computerFilter)
            return;
        const bool unified = unifiedNavigation();
        const bool useOnyx = onyxTheme();
        const bool driveOnly = inComputer && !unified;
        if (renderedComputer == inComputer && sharedChrome == unified && onyx == useOnyx)
            return;
        renderedComputer = inComputer;
        if (onyx != useOnyx) {
            onyx = useOnyx;
            createIconKey = 0;
            appearanceButton->setIcon(QIcon::fromTheme(onyx ? QStringLiteral("view-list-details-symbolic")
                                                               : QStringLiteral("view-grid-symbolic")));
            if (computerView)
                computerView->refreshTheme();
        }
        if (sharedChrome != unified) {
            sharedChrome = unified;
            syncDriveSummary();
            if (!sharedChrome) {
                searchShortcut->setText(label("Find"));
                searchShortcut->setAccessibleName(label("Find (Ctrl+F)"));
                searchShortcut->setToolTip(label("Find (Ctrl+F)"));
            }
            if (sharedChrome) {
                navigationFilterHost->layout()->addWidget(computerFilter);
                computerFilter->setFixedHeight(navigationFieldHeight);
                if (inComputer && !computerFilter->text().isEmpty())
                    searchExpanded = true;
            } else {
                titleRow->insertWidget(titleRow->indexOf(minimizeButton), computerFilter);
            }
        }
        searchShortcut->setEnabled(!driveOnly);
        commands->setVisible(!driveOnly);
        computerTools->setVisible(driveOnly);
        if (sortButton && computerSort)
            sortButton->setMenu(inComputer && unified ? computerSort->menu() : folderSortMenu.data());
        computerFilter->setVisible(inComputer);
        const bool compactTabs = driveOnly || sharedChrome;
        allTabsButton->setIcon(QIcon::fromTheme(compactTabs ? QStringLiteral("arrow-down-symbolic")
                                                          : QStringLiteral("view-list-details-symbolic")));
        allTabsButton->setProperty("computerMode", compactTabs);
        toolbar->setProperty("computerMode", driveOnly);
        if (fileArea) {
            const int inset = onyx || driveOnly ? 0 : 8;
            fileArea->layout()->setContentsMargins(0, inset, inset, inset);
            fileArea->setProperty("computerMode", driveOnly);
        }
        for (auto *widget : {static_cast<QWidget *>(toolbar.data()), static_cast<QWidget *>(allTabsButton.data()),
                             fileArea.data(), static_cast<QWidget *>(computerFilter.data())}) {
            if (widget) {
                widget->style()->unpolish(widget);
                widget->style()->polish(widget);
                widget->update();
            }
        }
    }

    void syncSidebarDivider()
    {
        if (!sidebarDivider)
            return;
        const auto area = placesDock ? window->dockWidgetArea(placesDock) : Qt::NoDockWidgetArea;
        if (!placesDock || !placesDock->isVisible() || placesDock->isFloating() ||
            (area != Qt::LeftDockWidgetArea && area != Qt::RightDockWidgetArea)) {
            endSidebarDrag();
            sidebarMotion.stop();
            sidebarDivider->hide();
            return;
        }
        const QRect dock = placesDock->geometry();
        const int extent = window->style()->pixelMetric(QStyle::PM_DockWidgetSeparatorExtent, nullptr, window);
        const int center = area == Qt::LeftDockWidgetArea ? dock.right() + 1 + extent / 2 : dock.left() - 1 - extent / 2;
        const int radius = qMax(3, extent / 2 + 2);
        const QRect bounds(center - radius, dock.top(), radius * 2 + 1, dock.height());
        if (sidebarDivider->isHidden() || sidebarDivider->geometry() != bounds) {
            sidebarDivider->setGeometry(bounds);
            sidebarDivider->show();
            sidebarDivider->raise();
        }
    }

    void endSidebarDrag()
    {
        if (!sidebarDrag)
            return;
        sidebarDrag.reset();
        if (sidebarInput)
            sidebarInput->removeEventFilter(this);
        sidebarInput = nullptr;
        refresh.start();
    }

    bool sidebarEvent(QObject *receiver, QEvent *event)
    {
        if (!sidebar || !placesDock || !sidebarDivider->isVisible())
            return false;
        const bool native = receiver == sidebarInput;
        const auto type = event->type();
        if (type == QEvent::WindowDeactivate || type == QEvent::Hide) {
            endSidebarDrag();
            return false;
        }
        if (type != QEvent::MouseButtonPress && type != QEvent::MouseButtonDblClick &&
            type != QEvent::MouseButtonRelease && type != QEvent::MouseMove)
            return false;
        auto *mouse = static_cast<QMouseEvent *>(event);
        const auto point = native ? mouse->position().toPoint() : window->mapFromGlobal(mouse->globalPosition().toPoint());
        if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick) {
            if (mouse->button() != Qt::LeftButton)
                return false;
            endSidebarDrag();
            if (native || !sidebarDivider->geometry().contains(point))
                return false;
            // Qt can replace or move the native separator during a layout
            // pass. Follow the rest of this gesture on the owning window.
            sidebarDrag = SidebarDrag{point.x(), placesDock->width(), sidebar->preferredWidth(),
                                      compactSidebar.value_or(false)};
            sidebarInput = window->windowHandle();
            if (sidebarInput)
                sidebarInput->installEventFilter(this);
            event->accept();
            return true;
        }
        if (!sidebarDrag)
            return false;
        const bool release = type == QEvent::MouseButtonRelease;
        if (release && mouse->button() != Qt::LeftButton)
            return false;
        // A hover synthesized when the divider moves is not a release.
        if (!release && !mouse->buttons().testFlag(Qt::LeftButton)) {
            if (native && !QGuiApplication::mouseButtons().testFlag(Qt::LeftButton))
                endSidebarDrag();
            return false;
        }
        const auto drag = *sidebarDrag;
        const int direction = window->dockWidgetArea(placesDock) == Qt::LeftDockWidgetArea ? 1 : -1;
        const int delta = direction * (point.x() - drag.x);
        const int width = qBound(DolphinSidebar::railWidth, drag.width + delta, window->width());
        const bool current = compactSidebar.value_or(false);
        // Keep both thresholds tied to the initial layout. Crossing one
        // changes mode immediately, even if the final release never arrives.
        // Leave a small dead band for reversing direction with the button down.
        const int threshold = drag.fromRail ? DolphinSidebar::railWidth + 16 : drag.preferred - 16;
        const bool rail = qAbs(delta) < 3 ? drag.fromRail
            : current ? width < threshold + (drag.fromRail ? 0 : 8)
                      : width <= threshold - (drag.fromRail ? 8 : 0);
        if (rail != current) {
            if (rail && !drag.fromRail)
                wideSidebar = qMax(drag.preferred, drag.width);
            compactSidebar = sidebar->useRail(window->width(), drag.preferred, rail);
        }
        const int target = rail ? DolphinSidebar::railWidth
            : (release || drag.fromRail) ? qMax(drag.preferred, width) : width;
        sizeSidebar(target, rail || target != width);
        if (release) {
            endSidebarDrag();
            // Let Qt clear the widget's implicit grab on a native release.
            if (native)
                return false;
        }
        event->accept();
        return true;
    }

    void sizeSidebar(int target, bool animate)
    {
        if (sidebarMotion.state() == QAbstractAnimation::Running && sidebarMotion.endValue().toInt() == target)
            return;
        sidebarMotion.stop();
        const int width = placesDock->width();
        if (width == target)
            return;
        if (animate && designFlag("fxPanel") && dolphinMotionEnabled(placesDock)) {
            sidebarMotion.setStartValue(width);
            sidebarMotion.setEndValue(target);
            sidebarMotion.setDuration(dolphinDuration(175));
            sidebarMotion.start();
        } else {
            window->resizeDocks({placesDock}, {target}, Qt::Horizontal);
        }
    }

    int updateSidebarWidth()
    {
        syncSidebarDivider();
        if (!sidebar || !placesDock || !placesDock->isVisible() || placesDock->isFloating())
            return 0;
        const int width = placesDock->width();
        if (sidebarDrag)
            return width;
        const int preferred = sidebar->preferredWidth();
        const bool rail = sidebar->useRail(window->width(), preferred);
        const bool switching = compactSidebar != rail;
        if (!switching && sidebarMotion.state() == QAbstractAnimation::Running)
            return sidebarMotion.endValue().toInt();
        if (!switching && (rail ? width == DolphinSidebar::railWidth : width >= preferred))
            return width;
        if (rail && compactSidebar && !*compactSidebar)
            wideSidebar = width;
        compactSidebar = rail;
        const int target = rail ? DolphinSidebar::railWidth : qMax(preferred, qMin(wideSidebar, window->width() / 3));
        sizeSidebar(target, false);
        return target;
    }

    void updateLayout()
    {
        LayoutPass context;
        QScopedValueRollback use(pass, &context);
        if (paletteDirty) {
            // The theme menu can change the palette without opening Design.
            // Refresh cached monochrome artwork once the change has settled.
            paletteDirty=false;
            if (iconsOnLight!=designLightIcons()) applyInterfaceOptions();
            else syncUpdateBadge();
        }
        if (!sidebar && places && window->isVisible())
            setupFavorites();
        if (maximizeButton)
            syncWindowChrome();
        updateSearchMode();
        updateComputerMode();
        syncGridZoom();
        syncNavigationFrame();
        if (transfers) transfers->layoutChanged(commands && !commands->isHidden());
        updateToolbar();
        if (!inComputer)
            polishDetails();
        const int sidebarWidth = updateSidebarWidth();
        // Keep room for name, size, date and the scrollbars on either side.
        const int listWidth = qMax(420, window->fontMetrics().averageCharWidth() * 48);
        const int rightWidth = qMax(qBound(260, window->width() * 3 / 10, 340), window->fontMetrics().height() * 14);
        const int spareWidth = window->width() - sidebarWidth - listWidth - rightWidth - 26;
        const bool narrow = spareWidth < (compactPreview ? 10 : 0);
        const bool dockPreviewBelow = previewDock && narrow && !previewDock->isFloating();
        if (dockPreviewBelow)
            constrainPreviewPanel(true);
        locatePreviewBody();
        updatePreviewDetails();
        orientPreview(narrow);
        auto *view = inSearch || inComputer ? nullptr : activeFileView();
        const int count = selectedCount(view);
        const auto selected = singleSelection(view, count);
        const bool wasPdf = hasInteractivePdf;
        updateInteractivePreview(narrow, inSearch ? searchPanel->selectedUrl() : selected);
        const int reserve = previewReserve(dockPreviewBelow);
        const bool changedReserve = fileArea && fileArea->minimumHeight() != reserve;
        if (changedReserve)
            fileArea->setMinimumHeight(reserve);
        // A full layout can consume the pending selection signal before
        // batchRefresh fires, including replacements with the same count.
        if (batchRefresh.isActive()) {
            feedbackAttached=false;
            batchRefresh.stop();
        }
        updateBatchBar(view, count);
        updateSelection(view, count, selected, narrow);
        updateEmptyFolder();
        if (previewDock) {
            const auto area = narrow ? Qt::BottomDockWidgetArea : Qt::RightDockWidgetArea;
            if (!previewDock->isFloating() && window->dockWidgetArea(previewDock) != area) {
                const bool hidden = previewDock->isHidden();
                window->setCorner(Qt::BottomLeftCorner, narrow ? Qt::LeftDockWidgetArea : Qt::BottomDockWidgetArea);
                window->addDockWidget(area, previewDock);
                if (hidden)
                    previewDock->hide();
            }
            if (!dockPreviewBelow)
                constrainPreviewPanel(false);
            if (previewDock->isVisible() && (!previewSized || narrow != compactPreview ||
                    (dockPreviewBelow && !compactHeight && (changedReserve || wasPdf != hasInteractivePdf)))) {
                const int previousWidth = previewSized && !compactPreview ? previewDock->width() : 0;
                previewSized = true;
                compactPreview = narrow;
                window->resizeDocks({previewDock}, {narrow ? compactPreviewHeight() : qMax(rightWidth, previousWidth)},
                                    narrow ? Qt::Vertical : Qt::Horizontal);
                revealSelection.start();
                if (narrow) {
                    QTimer::singleShot(35, this, [this] {
                        if (previewDock && compactPreview && previewDock->isVisible())
                            window->resizeDocks({previewDock}, {compactPreviewHeight()}, Qt::Vertical);
                    });
                }
            }
        }
        if (previewHandle) {
            if (previewHandle->isHidden() == compactPreview)
                previewHandle->setVisible(compactPreview);
            previewHandle->move((previewHandle->parentWidget()->width() - previewHandle->width()) / 2, 0);
            previewHandle->raise();
        }
        if (enlargePreview) {
            const bool canExpand = dockPreviewBelow && previewDock->isVisible();
            if (!canExpand)
                enlargePreview->setChecked(false);
            enlargePreview->setVisible(canExpand);
        }
        if (headerTabs && tabs) {
            if (!tabs->tabBar()->isHidden())
                tabs->tabBar()->hide();
            syncHeaderTabs();
        }
        if (places && favoriteHeader) {
            const auto url = currentLocation();
            sidebar->syncLocation(url);
            const auto path = QDir::cleanPath(url.toLocalFile());
            QString match;
            for (const auto &[favorite, button] : favoriteButtons) {
                if (favorite.size() > match.size() && (path == favorite || path.startsWith(favorite + QLatin1Char('/'))))
                    match = favorite;
            }
            for (const auto &[favorite, button] : favoriteButtons)
                button->setChecked(favorite == match);
            if (pinButton) {
                const bool pinned = !match.isEmpty() && match == path;
                const bool available = url.isLocalFile() && !path.isEmpty() && !inComputer && !inSearch;
                const auto hint = label(pinned ? "Already pinned" : available ? "Pin current folder" : "Choose a local folder to pin");
                if (pinButton->toolTip() != hint) {
                    pinButton->setToolTip(hint);
                    pinButton->setAccessibleName(hint);
                    pinButton->setIcon(QIcon::fromTheme(QString::fromLatin1(pinned ? "bookmark-symbolic" : "bookmark-new-symbolic")));
                }
                pinButton->setEnabled(available && !pinned);
                if (pinFirst) pinFirst->setVisible(available);
            }
        }
    }
};

__attribute__((constructor)) void initialize()
{
    const char *inherited = std::getenv("DOLPHIN_LAYOUT_PARENT_PRELOAD");
    if (!inherited)
        return;
    layoutEnabled = true;
    if (*inherited)
        setenv("LD_PRELOAD", inherited, 1);
    else
        unsetenv("LD_PRELOAD");
    unsetenv("DOLPHIN_LAYOUT_PARENT_PRELOAD");
}

} // namespace

extern "C" __attribute__((visibility("default"))) int dolphin_history_index(const QWidget *navigator)
    asm("_ZNK13KUrlNavigator12historyIndexEv");
int dolphin_history_index(const QWidget *navigator)
{
    static const auto index = symbol<decltype(&dolphin_history_index)>(HistoryIndex, RTLD_NEXT);
    if (historyNavigatorProbe && !*historyNavigatorProbe)
        *historyNavigatorProbe = navigator;
    return index(navigator);
}

extern "C" __attribute__((visibility("default"))) void styled_dolphin_show(QWidget *widget) asm("_ZN7QWidget4showEv");
void styled_dolphin_show(QWidget *widget)
{
    static const auto show = symbol<void (*)(QWidget *)>("_ZN7QWidget4showEv", RTLD_NEXT);
    if (layoutEnabled && widget->inherits("DolphinMainWindow") && !widget->property("dolphinLayoutAttached").toBool()) {
        if (auto *window = qobject_cast<QMainWindow *>(widget)) {
            window->setProperty("dolphinLayoutAttached", true);
            new WindowLayout(window);
            if (qEnvironmentVariableIsSet("DOLPHIN_DESIGN_PROBE")) {
                // Both probes run in the temporary profile. Exercise real layout
                // changes and inspect the native API before caching a new build.
                QTimer::singleShot(90, window, [window] { window->resize(580, 650); });
                QTimer::singleShot(350, window, [window] { window->resize(1100, 800); });
                QTimer::singleShot(750, window, [window] {
                    auto *tabs = window->findChild<QTabBar *>(QStringLiteral("DolphinHeaderTabs"));
                    auto *view = window->findChild<QToolButton *>(QStringLiteral("DolphinAppearance"));
                    const auto folderApi = symbol<bool (*)()>("dolphin_design_folder_api");
                    bool ready = folderApi && folderApi() && dolphinSchemes().available() && tabs && tabs->count() && view && window->isVisible() &&
                        window->findChild<QToolButton *>(QStringLiteral("DolphinDesignButton")) &&
                        window->findChild<QAction *>(QStringLiteral("DolphinDesignPreferences")) &&
                        window->findChild<QToolButton *>(QStringLiteral("DolphinAllTabs")) &&
                        symbol<void *>("_ZNK11DolphinView3urlEv") &&
                        symbol<void *>("_ZNK11DolphinView8isActiveEv");
                    // Optional APIs can disappear independently. The same
                    // capability checks gate the corresponding live controls.
                    if (!DolphinSearchApi{}.available())
                        std::puts("DOLPHIN_DESIGN_LIMIT=search");
                    if (!dolphinItemStyleObserved)
                        std::puts("DOLPHIN_DESIGN_LIMIT=items");
                    if (!selectionApiAvailable())
                        std::puts("DOLPHIN_DESIGN_LIMIT=selection");
                    if (!previewApiAvailable())
                        std::puts("DOLPHIN_DESIGN_LIMIT=preview");
                    if (qgetenv("QT_STYLE_OVERRIDE").toLower() == "union") {
                        // The application style is wrapped by QStyleSheetStyle.
                        // Verify the actual plugin, not just a successful Qt fallback.
                        QFile mappings(QStringLiteral("/proc/self/maps"));
                        ready = ready && mappings.open(QIODevice::ReadOnly) &&
                                mappings.readAll().contains("/UnionWidgetsStyle.so");
                    }
                    if (ready)
                        std::puts("DOLPHIN_DESIGN_OK");
                    QCoreApplication::exit(ready ? 0 : 1);
                });
            }
        }
    }
    show(widget);
}

namespace {
// KDE omits the native background call on the last frame of deselection.
// Paint before the delegate so an outgoing transition can run to completion.
// Allocate state only for cells that have actually been interacted with.
class DolphinCellMotion final : public QVariantAnimation
{
public:
    explicit DolphinCellMotion(QGraphicsWidget *cell) : QVariantAnimation(cell)
    {
        setObjectName(QStringLiteral("DolphinCellMotion"));
        setEasingCurve(QEasingCurve::OutCubic);
        connect(this, &QVariantAnimation::valueChanged, cell, [cell] { cell->update(); });
    }

    QPointF sample(int index, QPointF end, QWidget *view)
    {
        if (row != index || goal != end) {
            const auto from = row == index ? currentValue().toPointF() : QPointF();
            row = index;
            goal = end;
            stop();
            const bool animate = from != end && designFlag("fxHover") && dolphinMotionEnabled(view);
            QSignalBlocker block(this);
            setStartValue(animate ? from : end);
            setEndValue(end);
            setDuration(dolphinDuration(end.y() != from.y() ? 120 : 100));
            setCurrentTime(0);
            if (animate)
                start();
        }
        return currentValue().toPointF();
    }
private:
    int row = -1;
    QPointF goal;
};

bool dolphinPaintBackdrop(QGraphicsWidget *item, QPainter *painter, QWidget *view)
{
    if (!layoutEnabled || !view || !item->inherits("KFileItemListWidget"))
        return false;
    using Flag = bool (*)(const void *);
    static const auto isSelected = symbol<Flag>("_ZNK15KItemListWidget10isSelectedEv");
    static const auto isHovered = symbol<Flag>("_ZNK15KItemListWidget9isHoveredEv");
    static const auto index = symbol<int (*)(const void *)>("_ZNK15KItemListWidget5indexEv");
    static const auto selectionRect = [] {
        using Rect = QRectF (*)(const void *);
        const auto full = symbol<Rect>("_ZNK23KStandardItemListWidget17selectionRectFullEv", RTLD_NEXT);
        return full ? full : symbol<Rect>("_ZNK23KStandardItemListWidget13selectionRectEv", RTLD_NEXT);
    }();
    static const auto isCurrent = symbol<bool (*)(const void *)>("_ZNK15KItemListWidget9isCurrentEv");
    if (!selectionRect || !isCurrent || !index || !isHovered || !isSelected)
        return false;
    // Dolphin recycles a removed cell after fading it out. Use that same
    // timeline for the exit, never move, hide or destroy the cell ourselves.
    if (item->opacity() < 1. && index(item) < 0 && dolphinMotionEnabled(view))
        filePaint.fade = 1. - item->opacity();
    const bool selected = isSelected(item);
    const int drop = item->property("dolphinFileDropState").toInt();
    const bool hover = drop || isHovered(item);
    const bool active = view->isActiveWindow();
    const bool focused = active && isCurrent(item) &&
        view->window()->property("dolphinKeyboardNavigation").toBool();
    auto *motion = static_cast<DolphinCellMotion *>(item->property("dolphinCellMotion").value<QObject *>());
    if (!motion && !selected && !hover && !focused)
        return true;
    if (!motion) {
        motion = new DolphinCellMotion(item);
        item->setProperty("dolphinCellMotion", QVariant::fromValue(static_cast<QObject *>(motion)));
    }
    const auto level = motion->sample(index(item), QPointF(hover ? 1. : 0., selected ? 1. : 0.), view);
    if (level.isNull() && !focused && !drop)
        return true;
    // Grids have their own inter-cell gap. Use the whole tile so long labels
    // never sit on its outline. Keep a small gap between adjacent list rows.
    const bool grid = dolphinItemLayout(item->parentWidget()) == 0;
    if (grid && level.x() > 0. && designFlag("fxHover") && dolphinMotionEnabled(view))
        filePaint.lift = 1.5 * level.x();
    const auto bounds = selectionRect(item).intersected(item->rect());
    const auto rect = grid ? bounds.adjusted(.5, .5, -.5, -.5) : bounds.adjusted(1.5, 1.5, -1.5, -1.5);
    if (rect.width() < 12 || rect.height() < 12)
        return true;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const auto colors = view->palette();
    const auto base = colors.base().color();
    const auto accent = drop < 0 ? QColor(base.lightness() > 130 ? "#b42331" : "#ff9098") : colors.link().color();
    // Make highlighted text legible immediately on strongly inverted palettes.
    const bool inverted = qAbs(colors.highlightedText().color().lightness() - colors.text().color().lightness()) > 120;
    const auto strength = inverted ? (selected ? .8 + .2 * level.y() : .2 * level.y()) : level.y();
    const auto tint = dolphinMixColor(base, colors.text().color(), .08 * level.x());
    const auto fill = dolphinMixColor(tint, colors.highlight().color(), strength * (active ? 1. : .78));
    const auto edge = dolphinMixColor(fill, accent, qMax(.22 * level.x(), (active ? .48 : .3) * level.y()));
    painter->setPen(focused || drop ? QPen(accent, 1.5) : QPen(edge, 1.));
    painter->setBrush(drop ? dolphinMixColor(fill, accent, .1) : fill);
    const qreal radius = grid ? 10. : 8.;
    painter->drawRoundedRect(rect, radius, radius);
    painter->restore();
    return true;
}
}

extern "C" __attribute__((visibility("default"))) void dolphin_draw_selection(
    QGraphicsWidget *, QPainter *, QWidget *, QStyle::State)
    asm("_ZN15KItemListWidget19drawItemStyleOptionEP8QPainterP7QWidget6QFlagsIN6QStyle9StateFlagEE");
void dolphin_draw_selection(QGraphicsWidget *item, QPainter *painter, QWidget *view, QStyle::State state)
{
    static const auto draw = symbol<void (*)(QGraphicsWidget *, QPainter *, QWidget *, QStyle::State)>(
        "_ZN15KItemListWidget19drawItemStyleOptionEP8QPainterP7QWidget6QFlagsIN6QStyle9StateFlagEE", RTLD_NEXT);
    if (!item || item != paintedBackdrop)
        draw(item, painter, view, state);

}

namespace {
int fileItemLayout(const QGraphicsWidget *item)
{
    static const auto itemLayout = symbol<int (*)(const void *)>("_ZNK21KStandardItemListView10itemLayoutEv");
    const auto *view = item->parentWidget();
    return itemLayout && view && view->inherits("KStandardItemListView") ? itemLayout(view) : -1;
}
}

extern "C" __attribute__((visibility("default"))) QString dolphin_tab_label(const QString &, int)
    asm("_ZN14KStringHandler8rsqueezeERK7QStringi");
QString dolphin_tab_label(const QString &name, int limit)
{
    static const auto squeeze = symbol<decltype(&dolphin_tab_label)>(
        "_ZN14KStringHandler8rsqueezeERK7QStringi", RTLD_NEXT);
    Dl_info caller{};
    // Dolphin has one call site with this character cap, for its hidden tab bar.
    // The visible tab bar measures and elides the full label at its actual width.
    if (layoutEnabled && limit == 40 && name.size() > limit &&
        dladdr(__builtin_extract_return_addr(__builtin_return_address(0)), &caller) &&
        QFileInfo(QString::fromLocal8Bit(caller.dli_fname)).fileName() == QLatin1String("dolphin"))
        return name;
    return squeeze(name, limit);
}

extern "C" __attribute__((visibility("default"))) void dolphin_hide_place_row(QListView *, int, bool)
    asm("_ZN9QListView12setRowHiddenEib");
void dolphin_hide_place_row(QListView *view, int row, bool hidden)
{
    static const auto setHidden = symbol<void (*)(QListView *, int, bool)>(
        "_ZN9QListView12setRowHiddenEib", RTLD_NEXT);
    static const auto groupFor = symbol<int (*)(const void *, const QModelIndex &)>(
        "_ZNK16KFilePlacesModel9groupTypeERK11QModelIndex");
    if (layoutEnabled && !hidden && view->model() && groupFor) {
        const auto group = view->property("dolphinSidebarGroup");
        if (group.isValid()) {
            const auto index = view->model()->index(row, 0);
            hidden = index.isValid() && groupFor(view->model(), index) != group.toInt();
        }
    }
    setHidden(view, row, hidden);
}

// Limit the override to the places model attached to our own sidebar.
// Non-decoration roles, device state and arbitrary bookmarks stay native.
extern "C" __attribute__((visibility("default")))
QVariant dolphin_place_data(const KFilePlacesModel *model,const QModelIndex &index,int role)
    asm("_ZNK16KFilePlacesModel4dataERK11QModelIndexi");
QVariant dolphin_place_data(const KFilePlacesModel *model,const QModelIndex &index,int role)
{
    static const auto original=symbol<decltype(&dolphin_place_data)>("_ZNK16KFilePlacesModel4dataERK11QModelIndexi",RTLD_NEXT);
    if (!layoutEnabled || role!=Qt::DecorationRole || !index.isValid() ||
        !model->property("dolphinDesignPlaces").toBool()) return original(model,index,role);
    const auto url=model->url(index);
    const auto location=dolphinLocationIcon(url);
    if (!location.isNull()) return location;
    const auto native=original(model,index,role);
    if (designIconStyle()=="classic") return native;
    const auto key=url.scheme()=="trash"?QStringLiteral("trash"):url.scheme()=="remote"?QStringLiteral("network"):
        designPlaceKey(native.value<QIcon>().name());
    const auto art=designArtwork(key);
    return art.isNull()?native:QVariant::fromValue(art);
}

#include "dolphin-gallery.h"

void dolphin_apply_column_widths(QGraphicsWidget *list)
{
    static const auto apply = symbol<void (*)(QGraphicsWidget *)>("_ZN13KItemListView26applyAutomaticColumnWidthsEv", RTLD_NEXT);
    static const auto rolesOf = symbol<QList<QByteArray> (*)(const QGraphicsWidget *)>("_ZNK13KItemListView12visibleRolesEv");
    static const auto headerOf = symbol<const void *(*)(const QGraphicsWidget *)>("_ZNK13KItemListView6headerEv");
    static const auto left = symbol<qreal (*)(const void *)>("_ZNK15KItemListHeader11leftPaddingEv");
    static const auto right = symbol<qreal (*)(const void *)>("_ZNK15KItemListHeader12rightPaddingEv");
    static const auto minimum = symbol<qreal (*)(const QGraphicsWidget *)>("_ZNK21KItemListHeaderWidget18minimumColumnWidthEv");
    if (!apply)
        return;
    const auto width = list->size().width();
    // KIO estimates the width from its own short, automatic labels. Reserve
    // room for grouped KB values only during automatic Details layout.
    constexpr qreal metadataSpace = 2 * comfortablePadding + 8;
    const bool details = layoutEnabled && width >= 260 && dolphinItemLayout(list) == 2;
    const auto sizeSample = details && designSizeInKB() ? QLocale().toString(999999999999LL) + QChar::Nbsp + label("KB")
                                                        : QStringLiteral("999.99 MB");
    const qreal sizeFloor = details ? QFontMetrics(list->font()).horizontalAdvance(sizeSample) + metadataSpace : 0;
    const QScopedValueRollback sizeScope(sizeColumnFloor, sizeFloor);
    if (!layoutEnabled || width < 260 || width >= compactListWidth || !list->inherits("DolphinItemListView") ||
        !rolesOf || !headerOf || !left || !right) {
        if (layoutEnabled)
            stackSizeColumn(list, false);
        apply(list);
        return;
    }

    const auto roles = rolesOf(list);
    const auto *header = headerOf(list);
    const bool date = roles.contains("modificationtime");
    const bool size = roles.contains("size");
    // Keep Dolphin's sizing for any additional columns the user has enabled.
    if (!header || roles.value(0) != "text" || roles.size() != 1 + date + size || (!date && !size)) {
        stackSizeColumn(list, false);
        apply(list);
        return;
    }

    qreal minimumWidth = 0;
    for (auto *child : list->childItems()) {
        auto *object = child->toGraphicsObject();
        if (minimum && object && object->inherits("KItemListHeaderWidget")) {
            minimumWidth = minimum(static_cast<QGraphicsWidget *>(object));
            break;
        }
    }
    const auto metrics = QFontMetrics(list->font());
    const auto available = width - left(header) - right(header);
    const auto locale = QLocale();
    auto format = locale.dateFormat(QLocale::ShortFormat);
    format.replace(QStringLiteral("yyyy"), QStringLiteral("yy"));
    const auto sample = locale.toString(QDate(2088, 12, 28), format);
    // Include the comfortable row's two insets and a gap between adjacent
    // metadata columns, even when the header has a smaller native minimum.
    // Folders display an item count in this column. The localized count can
    // be wider than a size, especially in French. Keep a one-digit count in
    // the narrowest split instead of taking away the filename extension.
    const auto countSample = available < 340 ? label("1 item") : label("99 items");
    qreal sizeWidth = size ? qMax(minimumWidth, qMax(sizeFloor, metrics.horizontalAdvance(countSample) + metadataSpace)) : 0;
    qreal dateWidth = date ? qMax(minimumWidth, metrics.horizontalAdvance(sample) + metadataSpace) : 0;
    // Leave room for the disclosure, icon, extension and a readable name.
    // Collapse the last metadata column only in the default automatic layout.
    // No roles or saved column settings change when the pane is resized.
    const int minName = 76 + 18 * metrics.averageCharWidth();
    if (date && size && available - sizeWidth - dateWidth < minName)
        dateWidth = 0;
    // At large font sizes a narrow pane cannot keep a meaningful prefix,
    // distinguishing word and extension alongside a separate size column.
    stackSizeColumn(list, size && list->layoutDirection() == Qt::LeftToRight &&
                           available - sizeWidth < minName + 2 * metrics.averageCharWidth() &&
                           dolphinItemLayout(list) == 2 && dolphinItemPaintAvailable());
    if (sizeColumnStacked(list))
        sizeWidth = 0;
    const auto nameWidth = available - sizeWidth - dateWidth;
    if (nameWidth < minimumWidth) {
        stackSizeColumn(list, false);
        apply(list);
        return;
    }
    const CompactColumns widths{nameWidth, sizeWidth, dateWidth, (date && dateWidth == 0) || (size && sizeWidth == 0)};
    const QScopedValueRollback scope(compactColumns, &widths);
    apply(list);
}

extern "C" __attribute__((visibility("default"))) qreal dolphin_preferred_column_width(const void *, const QByteArray &)
    asm("_ZNK21KItemListHeaderWidget20preferredColumnWidthERK10QByteArray");
qreal dolphin_preferred_column_width(const void *header, const QByteArray &role)
{
    static const auto preferred = symbol<qreal (*)(const void *, const QByteArray &)>(
        "_ZNK21KItemListHeaderWidget20preferredColumnWidthERK10QByteArray", RTLD_NEXT);
    if (compactColumns) {
        if (role == "text")
            return compactColumns->name;
        if (role == "size")
            return compactColumns->size;
        if (role == "modificationtime")
            return compactColumns->date;
    }
    const auto width = preferred ? preferred(header, role) : 0;
    return role == "size" ? qMax(width, sizeColumnFloor) : width;
}

// Allow only our automatic layout pass to collapse a column. Keep Dolphin's
// original minimum for manual resizing and views with custom metadata.
extern "C" __attribute__((visibility("default"))) qreal dolphin_column_minimum(const void *)
    asm("_ZNK21KItemListHeaderWidget18minimumColumnWidthEv");
qreal dolphin_column_minimum(const void *header)
{
    static const auto minimum = symbol<decltype(&dolphin_column_minimum)>(
        "_ZNK21KItemListHeaderWidget18minimumColumnWidthEv", RTLD_NEXT);
    if (compactColumns && compactColumns->collapseMetadata)
        return 0;
    return minimum ? minimum(header) : 0;
}

namespace {
// Only the Details label changes. Sorting and file operations use the original byte count.
QString detailsSizeText(qint64 bytes)
{
    const QLocale locale;
    if (designSizeInKB())
        return locale.toString(bytes / 1024 + (bytes % 1024 != 0)) + QChar::Nbsp + label("KB");
    if (bytes < 1000)
        return locale.toString(bytes) + QChar::Nbsp + label("B");
    static const QStringList units{label("KB"), label("MB"), label("GB"), label("TB"), label("PB"), label("EB")};
    // Round in integer hundredths before localizing. Carry 1000 KB to
    // 1 MB without losing half-way values to binary floating point.
    quint64 step = 10;
    int unit = 0;
    auto scaled = (quint64(bytes) + step / 2) / step;
    while (scaled >= 100000 && unit + 1 < units.size()) {
        step *= 1000;
        scaled = (quint64(bytes) + step / 2) / step;
        ++unit;
    }
    const int decimals = scaled % 100 == 0 ? 0 : scaled % 10 == 0 ? 1 : 2;
    return locale.toString(double(scaled) / 100., 'f', decimals) + QChar::Nbsp + units.at(unit);
}

// Only read metadata from the file already held by Dolphin. The data hash
// itself changed in 26.12 and is deliberately treated as opaque here.
using ItemRoleText = QString (*)(const QGraphicsWidget *, const QByteArray &, const void *);
QString dolphinRoleText(const QGraphicsWidget *item, const QByteArray &role, const void *values, ItemRoleText native)
{
    const auto *list = item->parentWidget();
    if (layoutEnabled && role == "size" && fileItemLayout(item) == 2) {
        // Preserve folder counts and unknown sizes. Use cached metadata even on remote shares.
        const auto file = dolphinItemFile(item);
        const auto bytes = file.isNull() || file.isDir() ? -1 : file.entry().numberValue(KIO::UDSEntry::UDS_SIZE, -1);
        const auto text = bytes >= 0 ? detailsSizeText(bytes) : (native ? native(item, role, values) : QString());
        const_cast<QGraphicsWidget *>(item)->setProperty(sizeLabelKey, text);
        return text;
    }
    if (layoutEnabled && role == "modificationtime" && list && list->size().width() >= 260 &&
        list->size().width() < compactListWidth && fileItemLayout(item) == 2) {
        static const auto headerOf = symbol<const void *(*)(const QGraphicsWidget *)>("_ZNK13KItemListView6headerEv");
        static const auto automatic = symbol<bool (*)(const void *)>("_ZNK15KItemListHeader23automaticColumnResizingEv");
        const auto *header = headerOf ? headerOf(list) : nullptr;
        if (!header || !automatic || !automatic(header))
            return native ? native(item, role, values) : QString();
        const auto file = dolphinItemFile(item);
        if (!file.isNull()) {
            const auto time = file.time(KFileItem::ModificationTime);
            if (time.isValid()) {
                const QLocale locale;
                auto format = locale.dateFormat(QLocale::ShortFormat);
                format.replace(QStringLiteral("yyyy"), QStringLiteral("yy"));
                return locale.toString(time.toLocalTime().date(), format);
            }
        }
    }
    return native ? native(item, role, values) : QString();
}
}

extern "C" __attribute__((visibility("default")))
QString dolphin_item_role(const QGraphicsWidget *, const QByteArray &, const void *)
    asm("_ZNK23KStandardItemListWidget8roleTextERK10QByteArrayRK9SmallHash");
QString dolphin_item_role(const QGraphicsWidget *item, const QByteArray &role, const void *values)
{
    static const auto native = symbol<ItemRoleText>(
        "_ZNK23KStandardItemListWidget8roleTextERK10QByteArrayRK9SmallHash", RTLD_NEXT);
    return dolphinRoleText(item, role, values, native);
}

extern "C" __attribute__((visibility("default")))
QString dolphin_item_role_legacy(const QGraphicsWidget *, const QByteArray &, const void *)
    asm("_ZNK23KStandardItemListWidget8roleTextERK10QByteArrayRK5QHashIS0_8QVariantE");
QString dolphin_item_role_legacy(const QGraphicsWidget *item, const QByteArray &role, const void *values)
{
    static const auto native = symbol<ItemRoleText>(
        "_ZNK23KStandardItemListWidget8roleTextERK10QByteArrayRK5QHashIS0_8QVariantE", RTLD_NEXT);
    return dolphinRoleText(item, role, values, native);
}

#include "dolphin-archive.h"

// Ark uses KPtyProcess for interactive extraction. Do not change unrelated
// Qt processes (thumbnails, editors, compression or user-defined commands).
extern "C" __attribute__((visibility("default")))
void dolphin_archive_start(QProcess *) asm("_ZN8KProcess5startEv");
void dolphin_archive_start(QProcess *process)
{
    static const auto start = symbol<decltype(&dolphin_archive_start)>("_ZN8KProcess5startEv", RTLD_NEXT);
    if (!start) return;
    if (!layoutEnabled || !process->inherits("KPtyProcess") || process->state() != QProcess::NotRunning ||
        !DolphinArchive::supported(process->program(),process->arguments())) {
        start(process);
        return;
    }
    DolphinArchive::startLimited(process,start,DolphinArchive::availableBudget());
}
