#include <KFilePlacesView>

#include <QAbstractScrollArea>
#include <QAbstractButton>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCache>
#include <QCheckBox>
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
#include <QImageReader>
#include <QInputDialog>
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
#include <QScrollBar>
#include <QScrollArea>
#include <QScreen>
#include <QScopedValueRollback>
#include <QSettings>
#include <QShortcut>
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
#include <kio/listjob.h>
#include <kio/statjob.h>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <functional>
#include <optional>

namespace {

bool layoutEnabled;
constexpr auto HistoryIndex = "_ZNK13KUrlNavigator12historyIndexEv";
thread_local const QWidget **historyNavigatorProbe = nullptr;

template<class Function> Function symbol(const char *name, void *scope = RTLD_DEFAULT)
{
    return reinterpret_cast<Function>(dlsym(scope, name));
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


#include "dolphin-elided-label.h"
#include "dolphin-drives.h"
#include "dolphin-computer.h"
#include "dolphin-drive-tree.h"
static QIcon dolphinLocationIcon(const QUrl &url);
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
        const auto *widget = qobject_cast<QWidget *>(watched);
        if (!widget || widget == ring || widget->window() != window)
            return false;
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

// The dock and the file area have different animation costs. Only the dock
// changes geometry. A short overlay on the new page leaves the live file view
// interactive, without taking or retaining a screenshot of the old folder.
static bool dolphinMotionEnabled(const QWidget *widget)
{
    if (!widget->isVisible() || widget->window()->isMinimized() ||
        widget->style()->styleHint(QStyle::SH_Widget_Animation_Duration, nullptr, widget) <= 0)
        return false;
    // Some styles report their default duration even with KDE animations off.
    static const QSettings desktop(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/kdeglobals"), QSettings::IniFormat);
    return desktop.value(QStringLiteral("KDE/AnimationDurationFactor"), 1.).toDouble() > 0;
}

class DolphinPageFade final : public QWidget
{
public:
    explicit DolphinPageFade(QWidget *page) : QWidget(page)
    {
        setObjectName(QStringLiteral("DolphinPageTransition"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        hide();
        fade.setDuration(175);
        fade.setEasingCurve(QEasingCurve::OutCubic);
        fade.setStartValue(.56);
        fade.setEndValue(0.);
        connect(&fade, &QVariantAnimation::valueChanged, this, [this] { update(); });
        connect(&fade, &QVariantAnimation::finished, this, &QWidget::hide);
    }

    void reveal()
    {
        fade.stop();
        setGeometry(parentWidget()->rect());
        show();
        raise();
        fade.start();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        auto tint = palette().base().color();
        tint.setAlphaF(fade.currentValue().toReal());
        QPainter(this).fillRect(rect(), tint);
    }
private:
    QVariantAnimation fade;
};

class WindowLayout : public QObject {
public:
    explicit WindowLayout(QMainWindow *owner)
        : QObject(owner), window(owner), refresh(this), revealSelection(this), searchRefresh(this)
    {
        // The inspector changes dock edges at a width breakpoint. Updating the
        // dock layout immediately keeps Qt from restarting its geometry animation.
        window->setAnimated(false);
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
        revealSelection.setSingleShot(true);
        revealSelection.setInterval(90);
        connect(&revealSelection, &QTimer::timeout, this, [this] { keepCurrentSelectionVisible(); });
        window->installEventFilter(this);
        searchRefresh.setSingleShot(true);
        searchRefresh.setInterval(90);
        connect(&searchRefresh, &QTimer::timeout, this, [this] { updateSearchResults(); });
        setupTabs();
        setupCommandBar();
        setupFavorites();
        setupPreview();
        setupSelection();
        if (tabs && fileFrame) {
            connect(tabs, &QTabWidget::currentChanged, this, [this](int index) {
                if (index < 0 || !fileFrame || !tabs || tabs->count() < 2 || !dolphinMotionEnabled(fileFrame))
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
        if (watched == window && resizeEdges[0] &&
            (event->type() == QEvent::WindowStateChange || event->type() == QEvent::PaletteChange))
            syncWindowChrome();
        if (watched == nativeFind && event->type() == QEvent::Shortcut && searchInput) {
            focusSearch();
            return true;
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
        if ((watched == navigatorSplit && event->type() == QEvent::ChildAdded) ||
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
    QTimer revealSelection;
    QTimer searchRefresh;
    QSignalMapper loadingStarted;
    QSignalMapper loadingFinished;
    QPointer<QToolBar> toolbar;
    QPointer<QToolBar> commands;
    QPointer<QSplitter> navigatorSplit;
    QPointer<QObject> collection;
    QPointer<QTabWidget> tabs;
    QPointer<QToolBar> tabBand;
    QPointer<DolphinHeaderTabs> headerTabs;
    QPointer<QToolButton> allTabsButton;
    QPointer<QMenu> allTabsMenu;
    QPointer<DolphinLocationTrail> locationTrail;
    QList<QAction *> clipboardPlacements;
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
    QPointer<QToolButton> appearanceButton;
    QPointer<QToolButton> previewButton;
    QPointer<QToolButton> searchShortcut;
    QPointer<QAction> searchClose;
    QPointer<QAction> searchEditPlacement;
    QPointer<QAction> searchButtonPlacement;
    QPointer<QAction> commandTail;
    QPointer<QWidgetAction> galleryOptions;
    QPointer<QAction> detailDensity;
    QPointer<QToolButton> compactButton;
    QPointer<QToolButton> pinButton;
    QPointer<QAction> createPlacement;
    QPointer<QAction> sortPlacement;
    QPointer<QAction> previewPlacement;
    QPointer<QAction> searchGapPlacement;
    QPointer<QToolButton> enlargePreview;
    bool searchExpanded = false;
    QPointer<QSlider> zoom;
    QPointer<QAction> nativeFind;
    QPointer<QLineEdit> searchInput;
    QPointer<QWidget> nativeArea;
    QPointer<DolphinSearchPanel> searchPanel;
    QStackedLayout *contentStack = nullptr;
    QUrl selectedSearchUrl;
    QUrl observedSearchUrl;
    QPointer<QWidget> observedSearchView;
    bool inSearch = false;
    bool inComputer = false;
    bool restoreComputerPreview = false;
    QPointer<DolphinComputerView> computerView;
    QPointer<QLabel> computerCount;
    QPointer<QAction> computerCountPlacement;
    QPointer<QAction> commandGap;
    QPointer<KFilePlacesView> places;
    QPointer<QDockWidget> placesDock;
    QPointer<DolphinSidebar> sidebar;
    QPointer<QWidget> favoriteHeader;
    QVBoxLayout *favoriteRows = nullptr;
    QList<QPair<QString, QPushButton *>> favoriteButtons;
    QPointer<QDockWidget> previewDock;
    QPointer<QWidget> previewMetadata;
    QPointer<QToolButton> previewDetails;
    QPointer<QAction> previewAction;
    QPointer<QAction> splitAction;
    QPointer<QToolButton> gridButton;
    QPointer<QToolButton> listButton;
    QPointer<QToolButton> previewOpen;
    QPointer<QToolButton> previewShow;
    QPointer<QToolButton> previewMore;
    QPointer<DolphinImageInspector> imagePreview;
    QPointer<QLabel> imageCaption;
    QPointer<DolphinPdfPreview> pdfPreview;
    QPointer<DolphinPdfTitle> pdfTitle;
    QPointer<QLabel> pdfBadge;
    QUrl lastPreviewedUrl;
    bool hasInteractivePdf = false;
    bool hasImage = false;
    std::optional<bool> compactSidebar;
    QPointer<DolphinPageFade> pageFade;
    QVariantAnimation sidebarMotion;
    bool toggleRequested = false;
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
    QPointer<QWidget> selectionBar;
    QPointer<QWidget> fileArea;
    QPointer<QWidget> fileFrame;
    QPointer<QWidget> emptyFolder;
    QPointer<QToolButton> emptyCreate;
    QPointer<QLabel> emptyPlaceholder;
    QUrl checkedEmptyUrl;
    bool directoryEmpty = false;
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

    QToolButton *iconButton(QWidget *parent, const char *name, const char *icon, const char *title)
    {
        auto *button = new QToolButton(parent);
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
        constexpr int corner = 11;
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
        if (inComputer)
            return;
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
        const bool inlineSearch = !inComputer && (!narrow || searchExpanded || inSearch);
        const auto *extraPath = navigatorSplit && navigatorSplit->count() > 1 ? navigatorSplit->widget(1) : nullptr;
        const bool labelSearch = narrow && window->width() >= 560 && (!extraPath || extraPath->isHidden());
        const auto searchStyle = labelSearch ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly;
        if (searchShortcut->toolButtonStyle() != searchStyle)
            searchShortcut->setToolButtonStyle(searchStyle);
        const int shortcutWidth = labelSearch ? qMax(114, searchShortcut->fontMetrics().horizontalAdvance(label("Find")) + 42)
                                              : navigationFieldHeight;
        if (searchShortcut->width() != shortcutWidth)
            searchShortcut->setFixedWidth(shortcutWidth);
        const int width = narrow ? qBound(108, window->width() * 3 / 8 + 6, 225) :
            qBound(175, window->width() / 5, 230);
        if (searchInput->minimumWidth() != width)
            searchInput->setFixedWidth(width);
        if (searchEditPlacement->isVisible() != inlineSearch)
            searchEditPlacement->setVisible(inlineSearch);
        searchButtonPlacement->setVisible(!inlineSearch && !inComputer);
        searchGapPlacement->setVisible(!inComputer);
        if (searchClose)
            searchClose->setVisible(searchExpanded || inSearch);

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
        const bool searching = url.scheme() == QLatin1String("filenamesearch");
        static const auto editable = symbol<bool (*)(const void *)>("_ZNK13KUrlNavigator13isUrlEditableEv");
        static const auto badge = symbol<QWidget *(*)(const void *)>("_ZNK13KUrlNavigator11badgeWidgetEv");
        const auto *indicator = badge ? badge(navigator) : nullptr;
        locationTrail->sync(searching ? searchBase(url) : url,
                            (!secondary || secondary->isHidden() || inComputer) && editable && !editable(navigator) &&
                                (!indicator || !indicator->isVisible() || searching || inComputer), searching || inComputer);
    }

    void setupTabs()
    {
        if (!tabs || !toolbar)
            return;
        auto *band = new QToolBar(window);
        band->setObjectName(QStringLiteral("DolphinTabBand"));
        band->setMovable(false);
        band->setFloatable(false);
        tabBand = band;
        auto *header = new QWidget(band);
        header->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        auto *row = new QHBoxLayout(header);
        // Keep the bottom of the active tab flush with the navigation band.
        row->setContentsMargins(9, 9, 9, 0);
        row->setSpacing(4);
        headerTabs = new DolphinHeaderTabs(header, tabs);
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
        const int available = qMax(92, window->width() - 189);
        headerTabs->sync(available, window->width() < 690);
        const int height = headerTabs->preferredHeight();
        if (tabBand->minimumHeight() != height + 9) {
            headerTabs->setFixedHeight(height);
            tabBand->setFixedHeight(height + 9);
        }
        if (headerTabs->hasOverflow()) {
            const int count = headerTabs->extraCount();
            const auto description = label("All tabs (%1 hidden)").arg(count);
            allTabsButton->setText(QStringLiteral("+%1").arg(count));
            allTabsButton->setAccessibleName(description);
            allTabsButton->setToolTip(description);
        }
        allTabsButton->setVisible(headerTabs->hasOverflow());
        headerTabs->fitVisibleTabs();
    }

    void showAllTabs()
    {
        if (!tabs || !headerTabs->hasOverflow())
            return;
        auto *menu = allTabsMenu.data();
        auto *button = allTabsButton.data();
        menu->clear();
        menu->addSection(label("Open tabs"));
        QAction *current = nullptr;
        for (int index = 0; index < tabs->count(); ++index) {
            const QPointer<QWidget> page = tabs->widget(index);
            auto *action = menu->addAction(headerTabs->tabIcon(index), headerTabs->tabText(index));
            action->setToolTip(headerTabs->tabToolTip(index));
            if (index == tabs->currentIndex()) {
                action->setCheckable(true);
                action->setChecked(true);
                action->setIcon(QIcon::fromTheme(QStringLiteral("dialog-ok-apply-symbolic"), action->icon()));
                auto font = menu->font();
                font.setWeight(QFont::DemiBold);
                action->setFont(font);
                current = action;
            }
            connect(action, &QAction::triggered, menu, [this, page] {
                if (tabs && page && tabs->indexOf(page) >= 0) {
                    tabs->setCurrentWidget(page);
                    syncHeaderTabs();
                }
            });
        }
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
        commands = new QToolBar(window);
        commands->setObjectName(QStringLiteral("DolphinCommands"));
        commands->setMovable(false);
        commands->setFloatable(false);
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
                    button->setFixedSize(30, 32);
                }
            }
        }

        if (auto *create = nativeAction("new_menu")) {
            create->setIconText(label("New"));
            // Only hide our placement on This PC. The native action also lives in other menus.
            createButton = new QToolButton(commands);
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
            clipboardPlacements.append(commands->addWidget(separator));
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
                clipboardPlacements.append(commands->addWidget(button));
            }
        }
        addDivider();
        if (auto *sort = nativeAction("sort")) {
            sortButton = iconButton(commands, "DolphinSort", "view-sort-ascending-symbolic", "Sort");
            if (auto *menu = sort->menu()) {
                menu->setProperty("dolphinSortMenu", true);
                sortButton->setMenu(DolphinSortMenu::create(menu, sortButton));
            }
            sortButton->setPopupMode(QToolButton::InstantPopup);
            sortPlacement = commands->addWidget(sortButton);
        }
        computerCount = new QLabel(commands);
        computerCount->setObjectName(QStringLiteral("DolphinComputerTotal"));
        computerCount->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        computerCountPlacement = commands->addWidget(computerCount);
        computerCountPlacement->setVisible(false);
        setupAppearanceMenu();
        for (auto *action : additional) {
            if (!commands->actions().contains(action))
                commands->addAction(action);
        }
        // The Preview and More buttons are a single trailing group. Let
        // this gap disappear completely before hiding the clipboard group.
        auto *gap = new QWidget(commands);
        gap->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
        gap->setMinimumWidth(0);
        commandGap = commands->addWidget(gap);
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
        if (nativeFind)
            nativeFind->installEventFilter(this);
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
        if (auto *paste = nativeAction("edit_paste")) {
            // The native action can carry the clipboard contents in its label.
            auto *shortcut = menu->addAction(paste->icon(), label("Paste"));
            const auto updatePaste = [paste, shortcut] { shortcut->setEnabled(paste->isEnabled()); };
            connect(shortcut, &QAction::triggered, paste, &QAction::trigger);
            connect(paste, &QAction::changed, shortcut, updatePaste);
            updatePaste();
        }
        addActions(menu, {"show_filter_bar", "show_hidden_files"});
        menu->addSeparator();
        addActions(menu, {"panels"});
        auto *editing = menu->addMenu(QIcon::fromTheme(QStringLiteral("document-edit")), label("Edit"));
        addActions(editing, {"edit_undo", "edit_redo", "edit_cut", "edit_copy", "toggle_selection_mode",
                             "basic_actions"});
        auto *tools = menu->addMenu(QIcon::fromTheme(QStringLiteral("applications-utilities")), label("Tools"));
        addActions(tools, {"file_new", "closed_tabs", "open_terminal", "open_terminal_here", "manage_disk_space",
                           "compare_files", "additional_info", "zoom"});
        auto *settings = menu->addMenu(QIcon::fromTheme(QStringLiteral("configure")), label("Configure"));
        addActions(settings, {"options_configure", "options_configure_keybinding", "options_configure_toolbars",
                              "window_color_sheme", "switch_application_language", "options_show_menubar"});
        auto *help = menu->addMenu(QIcon::fromTheme(QStringLiteral("help-contents")), label("Help"));
        addActions(help, {"help_contents", "help_report_bug", "help_about_app", "help_about_kde"});
        button->setMenu(menu);
        button->setPopupMode(QToolButton::InstantPopup);
        commandTail = commands->addWidget(button);
    }

    int currentViewMode()
    {
        static const auto modeOf = symbol<int (*)(const void *)>("_ZNK11DolphinView8viewModeEv");
        const auto *view = activeFileView();
        return modeOf && view ? modeOf(view) : -1;
    }

    void changeZoom(int level)
    {
        static const auto set = symbol<void (*)(void *, int)>("_ZN11DolphinView12setZoomLevelEi");
        if (auto *view = activeFileView(); view && set)
            set(view, level);
    }

    void setupAppearanceMenu()
    {
        appearanceButton = iconButton(commands, "DolphinAppearance", "view-grid-symbolic", "View");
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
        connect(gridButton, &QToolButton::clicked, this, [this, menu] { activate("icons"); menu->close(); refresh.start(); });
        connect(listButton, &QToolButton::clicked, this, [this, menu] { activate("details"); menu->close(); refresh.start(); });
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
        if (splitAction)
            menu->addAction(splitAction);
        if (auto *settings = nativeAction("view_settings"); settings && settings->menu())
            menu->addAction(label("View options"))->setMenu(settings->menu());
        addDolphinThemeMenu(menu);
        connect(menu, &QMenu::aboutToShow, this, [this, menu] { updateAppearanceMenu(menu); });
        appearanceButton->setMenu(menu);
        appearanceButton->setPopupMode(QToolButton::InstantPopup);
        commands->addWidget(appearanceButton);
    }

    void updateAppearanceMenu(QMenu *menu)
    {
        const int mode = currentViewMode();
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
        gridButton->setEnabled(!inSearch && !inComputer);
        listButton->setEnabled(!inSearch && !inComputer);
        if (inGrid) {
            static const auto level = symbol<int (*)(const void *)>("_ZNK11DolphinView9zoomLevelEv");
            if (const auto *view = activeFileView(); view && level) {
                const QSignalBlocker block(zoom);
                zoom->setValue(level(view));
            }
        }
    }

    void updateToolbar()
    {
        if (!commands)
            return;
        if (previewAction && !previewButton) {
            previewButton = iconButton(commands, "DolphinPreviewShortcut", "document-preview-symbolic", "Preview");
            previewButton->setDefaultAction(previewAction);
            previewButton->setAccessibleName(label("Preview (F11)"));
            previewButton->setToolTip(previewButton->accessibleName());
            previewPlacement = commands->insertWidget(commandTail, previewButton);
        }
        for (auto *placement : {createPlacement.data(), sortPlacement.data(), previewPlacement.data()}) {
            if (placement)
                placement->setVisible(!inComputer);
        }
        // Plasma may supply a separate, smaller toolbar font. Keep the KDE
        // text size while retaining each control's own font weight.
        const auto textSize = window->font().pointSizeF();
        for (auto *button : {createButton.data(), sortButton.data(), appearanceButton.data(), previewButton.data(),
                             searchShortcut.data(), gridButton.data(), listButton.data(), compactButton.data()}) {
            if (button && textSize > 0 && !qFuzzyCompare(button->font().pointSizeF(), textSize)) {
                auto font = button->font();
                font.setPointSizeF(textSize);
                button->setFont(font);
            }
        }
        // Keep text for the main actions before adding the optional clipboard group.
        const int width = window->width();
        int labelled = 66; // outer margins and the overflow button
        for (auto *button : {createButton.data(), sortButton.data(), appearanceButton.data(), previewButton.data()}) {
            if (button && (!inComputer || button == appearanceButton)) {
                // KDE inserts mnemonic markers after the toolbar is visible.
                // Counting those as text made the clipboard group disappear at 580 px.
                const int caption = button->fontMetrics().size(Qt::TextSingleLine | Qt::TextShowMnemonic, button->text()).width();
                labelled += caption + 49; // icon, padding and inter-button spacing
            }
        }
        const auto style = width < labelled ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon;
        for (auto *placement : std::as_const(clipboardPlacements))
            placement->setVisible(!inComputer && width >= labelled + 130);
        for (auto *button : {createButton.data(), sortButton.data(), appearanceButton.data(), previewButton.data()}) {
            if (button && button->toolButtonStyle() != style)
                button->setToolButtonStyle(style);
        }
        if (createButton && createButton->defaultAction()) {
            createButton->setEnabled(!inComputer && createButton->defaultAction()->isEnabled());
            const auto ink = createButton->isEnabled() ? dolphinCommandInk(window->palette())
                : window->palette().color(QPalette::Disabled, QPalette::ButtonText);
            const auto scale = window->devicePixelRatioF();
            if (createInk != ink || createScale != scale || createIconKey != createButton->icon().cacheKey()) {
                createButton->setIcon(dolphinNewIcon(ink, scale));
                createIconKey = createButton->icon().cacheKey();
                createInk = ink;
                createScale = scale;
            }
        }
        if (sortButton)
            sortButton->setEnabled(!inComputer);
        if (auto *action = nativeAction("go_up"); action && inComputer)
            action->setEnabled(false);
        updateNavigation();
    }

    QWidget *activeNavigator() const
    {
        static const auto isActive = symbol<bool (*)(const void *)>("_ZNK13KUrlNavigator8isActiveEv");
        QWidget *fallback = nullptr;
        if (toolbar) {
            for (auto *widget : toolbar->findChildren<QWidget *>()) {
                if (!widget->inherits("KUrlNavigator") || !widget->isVisibleTo(toolbar))
                    continue;
                if (isActive && isActive(widget))
                    return widget;
                if (!fallback)
                    fallback = widget;
            }
        }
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

    void openUrl(const QUrl &url)
    {
        if (url == dolphinComputerUrl() && !QDir().mkpath(url.toLocalFile())) {
            QMessageBox::warning(window, label("This PC"), label("Could not open This PC."));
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
        if (places)
            Q_EMIT places->tabRequested(url);
    }

    void setupFavorites()
    {
        if (!places || !placesDock)
            return;
        sidebar = new DolphinSidebar(placesDock, places, [this](const QUrl &url) { openUrl(url); },
                                     [this](const QUrl &url) { openDriveTab(url); }, favoritePaths, [this] { refresh.start(); });
        if (auto *toggle = placesDock->findChild<QToolButton *>(QStringLiteral("DolphinSidebarToggle")))
            connect(toggle, &QToolButton::clicked, this, [this] { toggleRequested = true; });
        sidebarMotion.setObjectName(QStringLiteral("DolphinSidebarMotion"));
        sidebarMotion.setDuration(175);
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
            auto *favorite = new QPushButton(favoriteRows->parentWidget());
            favorite->setObjectName(QStringLiteral("DolphinFavorite"));
            const auto icon = dolphinLocationIcon(QUrl::fromLocalFile(path));
            favorite->setIcon(icon.isNull() ? QIcon::fromTheme(QStringLiteral("folder")) : icon);
            favorite->setIconSize(QSize(20, 20));
            const auto name = path == QDir::homePath() ? label("Home") : entry.fileName();
            favorite->setText(name);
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
        refresh.start();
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
        connect(close, &QToolButton::clicked, previewDock, &QWidget::hide);
        previewDock->setTitleBarWidget(titleBar);
        previewAction = new QAction(QIcon::fromTheme(QStringLiteral("document-preview-symbolic")), label("Preview"), this);
        previewAction->setObjectName(QStringLiteral("DolphinPreviewAction"));
        previewAction->setCheckable(true);
        previewAction->setToolTip(label("Show or hide preview (F11)"));
        connect(previewAction, &QAction::triggered, this, [this] { activate("show_information_panel"); });
        connect(previewDock, &QDockWidget::visibilityChanged, previewAction, &QAction::setChecked);
        connect(previewDock, &QDockWidget::visibilityChanged, &refresh, qOverload<>(&QTimer::start));
        connect(previewDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
            if (visible) {
                revealSelection.start();
            } else {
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
        if (!view || count != 1 || !selectedUrls)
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
                    hasImage = type.name().startsWith(QLatin1String("image/")) && supported.contains(type.name().toUtf8());
                    hasInteractivePdf = type.inherits(QStringLiteral("application/pdf"));
                    if (!hasImage && !hasInteractivePdf && type.isDefault() && file.isReadable()) {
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
            imageCaption = new QLabel(panel);
            imageCaption->setObjectName(QStringLiteral("DolphinImageCaption"));
            imageCaption->setTextFormat(Qt::PlainText);
            imageCaption->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            imagePreview = new DolphinImageInspector(panel, [caption = imageCaption](const QSize &original) {
                if (!caption || !original.isValid())
                    return;
                const auto dimensions = label("%1 × %2 px").arg(original.width()).arg(original.height());
                caption->setText(caption->text().section(QLatin1Char('\n'), 0, 0) + QLatin1Char('\n') + dimensions);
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
            if (imagePreview->setPath(path) && showImage) {
                const QFileInfo image(path);
                imageCaption->setText(label("%1 · %2").arg(image.fileName(), QLocale().formattedDataSize(image.size())));
                imageCaption->setToolTip(path);
            }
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

    QWidget *activeFileView()
    {
        static const auto isActive = symbol<bool (*)(const void *)>("_ZNK11DolphinView8isActiveEv");
        if (!tabs || !tabs->currentWidget() || !isActive)
            return nullptr;
        QWidget *visible = nullptr;
        QWidget *active = nullptr;
        for (auto *view : tabs->currentWidget()->findChildren<QWidget *>()) {
            if (!view->inherits("DolphinView") || view->isHidden())
                continue;
            QObject::connect(view, SIGNAL(selectionChanged(KFileItemList)), &refresh, SLOT(start()), Qt::UniqueConnection);
            QObject::connect(view, SIGNAL(activated()), &refresh, SLOT(start()), Qt::UniqueConnection);
            QObject::connect(view, SIGNAL(modeChanged(DolphinView::Mode,DolphinView::Mode)), &refresh, SLOT(start()), Qt::UniqueConnection);
            if (!view->property("dolphinSignalsInstalled").toBool()) {
                view->setProperty("dolphinSignalsInstalled", true);
                view->installEventFilter(this);
                QObject::connect(view, SIGNAL(zoomLevelChanged(int,int)), &refresh, SLOT(start()));
                QObject::connect(view, SIGNAL(itemCountChanged()), &searchRefresh, SLOT(start()));
                QObject::connect(view, SIGNAL(itemCountChanged()), &refresh, SLOT(start()));
                QObject::connect(view, SIGNAL(sortRoleChanged(QByteArray)), &searchRefresh, SLOT(start()));
                QObject::connect(view, SIGNAL(sortOrderChanged(Qt::SortOrder)), &searchRefresh, SLOT(start()));
                loadingStarted.setMapping(view, view);
                loadingFinished.setMapping(view, view);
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
            if (!bar->inherits("Search::Bar"))
                continue;
            if (!bar->isHidden() || bar->isEnabled()) {
                // The native pane is hidden behind our results, so Dolphin's
                // visibility check cannot close its bar when the URL changes.
                bar->setEnabled(false);
                bar->hide();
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
        if (searchInput)
            searchInput->clear();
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
                selectedSearchUrl.clear();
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
            selectedSearchUrl.clear();
        }
        if (active != inSearch) {
            inSearch = active;
            contentStack->setCurrentWidget(active ? static_cast<QWidget *>(searchPanel) : nativeArea.data());
            if (!active && searchPanel->list->hasFocus() && nativeArea) {
                nativeArea->setFocus(Qt::OtherFocusReason);
            }
        }
        if (enteringSearch) {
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
        static const auto viewUrl = symbol<QUrl (*)(const void *)>("_ZNK11DolphinView3urlEv");
        static const auto items = symbol<KFileItemList (*)(const void *)>("_ZNK11DolphinView5itemsEv");
        if (view && viewUrl && items && viewUrl(view) == observedSearchUrl)
            searchPanel->setResults(items(view), view->property("dolphinLoadedSearch").toUrl() == observedSearchUrl);
    }

    void openSearchItem(const QModelIndex &item, bool containingFolder = false)
    {
        const auto url = item.data(DolphinSearchResults::Url).toUrl();
        if (!url.isValid())
            return;
        if (containingFolder)
            openUrl(url.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash));
        else if (item.data(DolphinSearchResults::Directory).toBool())
            openUrl(url);
        else
            QDesktopServices::openUrl(url);
    }

    void setupSearch(QWidget *center)
    {
        searchPanel = new DolphinSearchPanel(center);
        contentStack->addWidget(searchPanel);
        // Completion belongs to one URL in one view. Background tabs can finish
        // while a different query is still receiving results.
        connect(&loadingStarted, &QSignalMapper::mappedObject, this, [](QObject *view) {
            view->setProperty("dolphinLoadedSearch", QVariant());
        });
        connect(&loadingFinished, &QSignalMapper::mappedObject, this, [this](QObject *view) {
            static const auto viewUrl = symbol<QUrl (*)(const void *)>("_ZNK11DolphinView3urlEv");
            const auto url = viewUrl ? viewUrl(view) : QUrl();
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
        connect(list, &QListView::activated, this, [this](const auto &item) { openSearchItem(item); });
        connect(list, &QListView::customContextMenuRequested, this, [this, list](const QPoint &point) {
            const auto row = list->indexAt(point);
            if (!row.isValid())
                return;
            QMenu menu(list);
            auto *open = menu.addAction(label("Open"));
            auto *parent = menu.addAction(label("Open parent folder"));
            auto *path = menu.addAction(label("Copy path"));
            const auto *action = menu.exec(list->viewport()->mapToGlobal(point));
            if (action == open || action == parent)
                openSearchItem(row, action == parent);
            else if (action == path)
                QApplication::clipboard()->setText(row.data(DolphinSearchResults::Url).toUrl().toDisplayString(QUrl::PreferLocalFile));
        });
        connect(list->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
            if (!inSearch)
                return;
            const auto url = searchPanel->selectedUrl();
            if (url != selectedSearchUrl) {
                selectedSearchUrl = url;
                auto *view = activeFileView();
                static const auto clear = symbol<void (*)(void *)>("_ZN11DolphinView14clearSelectionEv");
                static const auto select = symbol<void (*)(void *, const QList<QUrl> &)>("_ZN11DolphinView18markUrlsAsSelectedERK5QListI4QUrlE");
                static const auto makeCurrent = symbol<void (*)(void *, const QUrl &)>("_ZN11DolphinView16markUrlAsCurrentERK4QUrl");
                static const auto apply = symbol<void (*)(void *)>("_ZN11DolphinView15updateViewStateEv");
                if (view && clear && select && makeCurrent && apply) {
                    clear(view);
                    if (url.isValid()) {
                        select(view, {url});
                        makeCurrent(view, url);
                        apply(view);
                    }
                }
            }
            refresh.start();
        });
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
        computerView = new DolphinComputerView(model, computerCount, [this](const QUrl &url) { openUrl(url); },
                                               [this](const QUrl &url) { openDriveTab(url); }, frame);
        contentStack->addWidget(computerView);
        if (auto *reload = nativeAction("view_redisplay"))
            connect(reload, &QAction::triggered, computerView, &DolphinComputerView::reload);
        contentStack->setCurrentWidget(tabArea);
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
        emptyFolder = new QWidget(frame);
        emptyFolder->setObjectName(QStringLiteral("DolphinEmptyFolder"));
        emptyFolder->setAttribute(Qt::WA_StyledBackground);
        emptyFolder->setMinimumWidth(226);
        auto *emptyLayout = new QVBoxLayout(emptyFolder);
        emptyLayout->setContentsMargins(8, 3, 8, 3);
        emptyLayout->setSpacing(9);
        auto *emptyIcon = new QLabel(emptyFolder);
        emptyIcon->setObjectName(QStringLiteral("DolphinEmptyIcon"));
        emptyIcon->setPixmap(QIcon::fromTheme(QStringLiteral("folder-open")).pixmap(50, 50));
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
        if (back && forward) {
            new DolphinHistorySwipe(frame, tabs, back, forward, [this]() -> QAbstractScrollArea * {
                if (inComputer)
                    return computerView;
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

    void updateEmptyFolder()
    {
        static const auto itemCount = symbol<int (*)(const void *)>("_ZNK11DolphinView10itemsCountEv");
        static const auto nameFilter = symbol<QString (*)(const void *)>("_ZNK11DolphinView10nameFilterEv");
        static const auto viewUrl = symbol<QUrl (*)(const void *)>("_ZNK11DolphinView3urlEv");
        if (!emptyFolder || !itemCount || !nameFilter || !viewUrl)
            return;
        auto *view = inSearch || inComputer ? nullptr : activeFileView();
        const auto url = view ? viewUrl(view) : QUrl();
        if (!view || !url.isLocalFile() || itemCount(view) > 0 || !nameFilter(view).isEmpty()) {
            checkedEmptyUrl.clear();
            setEmptyPlaceholder(nullptr);
            emptyFolder->hide();
            return;
        }
        if (url != checkedEmptyUrl) {
            checkedEmptyUrl = url;
            const auto path = url.toLocalFile();
            const QFileInfo folder(path);
            const auto entries = QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot;
            directoryEmpty = folder.isDir() && folder.isReadable() && !QDirIterator(path, entries).hasNext();
        }
        if (!directoryEmpty) {
            setEmptyPlaceholder(nullptr);
            emptyFolder->hide();
            return;
        }
        setEmptyPlaceholder(view);
        const auto *create = nativeAction("create_dir");
        emptyCreate->setVisible(create && create->isEnabled() && QFileInfo(url.toLocalFile()).isWritable());
        emptyFolder->adjustSize();
        const auto origin = view->mapTo(emptyFolder->parentWidget(), QPoint());
        emptyFolder->move(origin + QPoint((view->width() - emptyFolder->width()) / 2,
                                          (view->height() - emptyFolder->height()) / 2));
        emptyFolder->show();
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
        const bool show = (floatingStatus || count > 0) && !inspectorOwnsSelection;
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
        for (auto *button : selectionButtons) {
            if (button->isHidden() == (count > 0))
                button->setVisible(count > 0);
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
        const bool active = location == dolphinComputerUrl();
        if (active == inComputer)
            return;
        inComputer = active;
        if (computerCountPlacement && commandGap) {
            commandGap->setVisible(!active);
            computerCountPlacement->setVisible(active);
        }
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
        if (searchShortcut)
            searchShortcut->setEnabled(!active);
        if (active)
            searchExpanded = false;
        auto *target = active ? static_cast<QWidget *>(computerView) :
            inSearch ? static_cast<QWidget *>(searchPanel) : nativeArea.data();
        if (target && contentStack->currentWidget() != target)
            contentStack->setCurrentWidget(target);
    }

    void updateLayout()
    {
        if (maximizeButton)
            syncWindowChrome();
        updateSearchMode();
        updateComputerMode();
        updateToolbar();
        if (!inComputer)
            polishDetails();
        int sidebarWidth = 0;
        if (sidebar && placesDock && placesDock->isVisible()) {
            const int preferred = sidebar->preferredWidth();
            const bool rail = sidebar->useRail(window->width(), preferred);
            sidebarWidth = placesDock->width();
            const bool moving = sidebarMotion.state() == QAbstractAnimation::Running;
            if (compactSidebar != rail || (!rail && sidebarWidth < preferred && !moving)) {
                if (rail && compactSidebar && !*compactSidebar && !moving)
                    wideSidebar = sidebarWidth;
                compactSidebar = rail;
                const int target = rail ? 48 : qMax(preferred, qMin(wideSidebar, window->width() / 3));
                sidebarMotion.stop();
                if (toggleRequested && !placesDock->isFloating() && dolphinMotionEnabled(placesDock) &&
                    target != sidebarWidth) {
                    sidebarMotion.setStartValue(sidebarWidth);
                    sidebarMotion.setEndValue(target);
                    sidebarMotion.start();
                } else {
                    window->resizeDocks({placesDock}, {target}, Qt::Horizontal);
                }
                sidebarWidth = target;
            } else if (moving) {
                // Decide the PDF orientation once, at the destination width.
                sidebarWidth = sidebarMotion.endValue().toInt();
            }
        }
        toggleRequested = false;
        if (inComputer && computerCount) {
            const int indent = placesDock && !placesDock->isFloating() ? qMin(sidebarWidth, window->width() / 2) + 10 : 10;
            if (computerCount->indent() != indent)
                computerCount->setIndent(indent);
        }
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
        static const auto countSelected = symbol<int (*)(const void *)>("_ZNK11DolphinView18selectedItemsCountEv");
        auto *view = inSearch || inComputer ? nullptr : activeFileView();
        const int count = view && countSelected ? countSelected(view) : 0;
        const auto selected = singleSelection(view, count);
        const bool wasPdf = hasInteractivePdf;
        updateInteractivePreview(narrow, inSearch ? searchPanel->selectedUrl() : selected);
        const int reserve = previewReserve(dockPreviewBelow);
        const bool changedReserve = fileArea && fileArea->minimumHeight() != reserve;
        if (changedReserve)
            fileArea->setMinimumHeight(reserve);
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
            for (auto *widget : toolbar ? toolbar->findChildren<QWidget *>() : QList<QWidget *>()) {
                if (widget->inherits("KUrlNavigator"))
                    QObject::connect(widget, SIGNAL(urlChanged(QUrl)), &refresh, SLOT(start()), Qt::UniqueConnection);
            }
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
                QTimer::singleShot(650, window, [window] {
                    auto *tabs = window->findChild<QTabBar *>(QStringLiteral("DolphinHeaderTabs"));
                    auto *view = window->findChild<QToolButton *>(QStringLiteral("DolphinAppearance"));
                    bool ready = tabs && tabs->count() && view && window->isVisible();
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

extern "C" __attribute__((visibility("default"))) void dolphin_draw_selection(
    QGraphicsWidget *, QPainter *, QWidget *, QStyle::State)
    asm("_ZN15KItemListWidget19drawItemStyleOptionEP8QPainterP7QWidget6QFlagsIN6QStyle9StateFlagEE");
void dolphin_draw_selection(QGraphicsWidget *item, QPainter *painter, QWidget *view, QStyle::State state)
{
    static const auto draw = symbol<void (*)(QGraphicsWidget *, QPainter *, QWidget *, QStyle::State)>(
        "_ZN15KItemListWidget19drawItemStyleOptionEP8QPainterP7QWidget6QFlagsIN6QStyle9StateFlagEE", RTLD_NEXT);
    static const auto selectionRect = symbol<QRectF (*)(const void *)>(
        "_ZNK23KStandardItemListWidget17selectionRectFullEv");
    static const auto isCurrent = symbol<bool (*)(const void *)>("_ZNK15KItemListWidget9isCurrentEv");
    if (!layoutEnabled || !selectionRect || !isCurrent || !view || !item->inherits("KFileItemListWidget")) {
        draw(item, painter, view, state);
        return;
    }
    const bool selected = state.testFlag(QStyle::State_Selected);
    const bool hover = state.testFlag(QStyle::State_MouseOver);
    const bool active = state.testFlag(QStyle::State_Active);
    const bool focused = active && isCurrent(item) &&
        view->window()->property("dolphinKeyboardNavigation").toBool();
    if (!selected && !hover && !focused)
        return;
    // Grids have their own inter-cell gap. Use the whole tile so long labels
    // never sit on its outline. Keep a small gap between adjacent list rows.
    const bool grid = dolphinItemLayout(item->parentWidget()) == 0;
    const auto bounds = selectionRect(item).intersected(item->rect());
    const auto rect = grid ? bounds.adjusted(.5, .5, -.5, -.5) : bounds.adjusted(1.5, 1.5, -1.5, -1.5);
    if (rect.width() < 12 || rect.height() < 12)
        return;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const auto colors = view->palette();
    const auto base = colors.base().color();
    const auto accent = colors.link().color();
    const auto fill = selected ? dolphinMixColor(base, colors.highlight().color(), active ? 1. : .78)
                               : dolphinMixColor(base, colors.text().color(), .075);
    const auto edge = dolphinMixColor(fill, accent, active ? .43 : .25);
    painter->setPen(focused ? QPen(accent, 1.5) : selected ? QPen(edge, 1.) : QPen(Qt::NoPen));
    painter->setBrush(selected || hover ? QBrush(fill) : QBrush(Qt::NoBrush));
    const qreal radius = grid ? 10. : 8.;
    painter->drawRoundedRect(rect, radius, radius);
    painter->restore();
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

#include "dolphin-gallery.h"

extern "C" __attribute__((visibility("default"))) void dolphin_apply_column_widths(QGraphicsWidget *)
    asm("_ZN13KItemListView26applyAutomaticColumnWidthsEv");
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
    constexpr qreal metadataSpace = 2 * comfortablePadding + 8;
    // Folders display an item count in this column. The localized count can
    // be wider than a size, especially in French. Keep a one-digit count in
    // the narrowest split instead of taking away the filename extension.
    const auto countSample = available < 340 ? label("1 item") : label("99 items");
    const auto sizeTextWidth = qMax(metrics.horizontalAdvance(label("99.9 GiB")),
                                    metrics.horizontalAdvance(countSample));
    qreal sizeWidth = size ? qMax(minimumWidth, sizeTextWidth + metadataSpace) : 0;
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
    return preferred ? preferred(header, role) : 0;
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
// Only read metadata from the file already held by Dolphin. The data hash
// itself changed in 26.12 and is deliberately treated as opaque here.
using ItemRoleText = QString (*)(const QGraphicsWidget *, const QByteArray &, const void *);
QString dolphinRoleText(const QGraphicsWidget *item, const QByteArray &role, const void *values, ItemRoleText native)
{
    const auto *list = item->parentWidget();
    if (layoutEnabled && role == "size" && fileItemLayout(item) == 2) {
        // Keep Dolphin's localized size (including item counts for folders)
        // with the display cache. Painting never needs to query the file.
        const auto text = native ? native(item, role, values) : QString();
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
