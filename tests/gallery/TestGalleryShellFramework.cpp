#include <gtest/gtest.h>
#include "QtTestEnvironment.h"

#include <QAbstractItemView>
#include <QAction>
#include <QAccessible>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEvent>
#include <QFile>
#include <QFontMetrics>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHelpEvent>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QListView>
#include <QLockFile>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPropertyAnimation>
#include <QRect>
#include <QScrollArea>
#include <QScrollBar>
#include <QScreen>
#include <QSettings>
#include <QSignalSpy>
#include <QSizePolicy>
#include <QSplitter>
#include <QStandardPaths>
#include <QStringList>
#include <QTest>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVector>
#include <QWindow>
#include <QtGlobal>
#include <memory>

#include "VisualGeometryTestUtils.h"
#include "compatibility/QtCompat.h"
#include "compatibility/WindowChromeCompat.h"
#include "components/basicinput/Button.h"
#include "components/basicinput/ComboBox.h"
#include "components/collections/TreeView.h"
#include "components/dialogs_flyouts/ContentDialog.h"
#include "components/dialogs_flyouts/Flyout.h"
#include "components/dialogs_flyouts/Popup.h"
#include "components/foundation/FluentElement.h"
#include "components/menus_toolbars/CommandPalette.h"
#include "components/foundation/FontIcon.h"
#include "components/foundation/MotionPolicy.h"
#include "components/basicinput/ToggleSwitch.h"
#include "components/foundation/QMLPlus.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/foundation/UserTheme.h"
#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/foundation/overlay/OverlayScrim.h"
#include "components/navigation/NavigationView.h"
#include "components/navigation/StackContentHost.h"
#include "components/scrolling/ScrollBar.h"
#include "components/scrolling/ScrollView.h"
#include "design/Spacing.h"
#include "components/status_info/Shimmer.h"
#include "components/status_info/ToolTip.h"
#include "components/textfields/AutoSuggestBox.h"
#include "components/textfields/Label.h"
#include "components/windowing/TitleBar.h"
#include "components/windowing/WindowBackdrop.h"
#include "design/Oklch.h"
#include "design/Typography.h"
#include "model/GalleryContentCatalog.h"
#include "platform/GalleryPlatform.h"
#include "view/pages/GalleryContentPage.h"
#include "view/pages/GalleryComponentPage.h"
#include "view/pages/SettingsPage.h"
#include "view/shell/AppIcon.h"
#include "view/shell/GalleryApplicationController.h"
#include "view/shell/GalleryContentPresenter.h"
#include "view/shell/GalleryIntroTour.h"
#include "view/shell/GalleryNavigationMetrics.h"
#include "view/shell/GalleryNavigationPane.h"
#include "view/shell/GalleryTopNavigationPane.h"
#include "view/shell/GalleryPageSkeleton.h"
#include "view/shell/GallerySearchService.h"
#include "view/shell/GallerySingleInstance.h"
#include "view/shell/GalleryTitleBarController.h"
#include "view/shell/GalleryWindow.h"
#include "view/shell/GalleryWindowMetrics.h"
#include "view/shell/GalleryWindowPlacement.h"
#include "view/support/GalleryCloseBehaviorPrompt.h"
#include "view/widgets/GalleryEntryGrid.h"
#include "view/widgets/samples/WindowingSamples.h"
#include <FluentQt/InterfaceZoom.h>
#include "viewmodel/GalleryNavigationViewModel.h"
#include "viewmodel/GallerySettings.h"
#include "viewmodel/GalleryUserTheme.h"

using fluent::basicinput::Button;
using fluent::basicinput::ComboBox;
using fluent::collections::TreeView;
using fluent::dialogs_flyouts::ContentDialog;
using fluent::dialogs_flyouts::Popup;
using fluent::gallery::CloseBehaviorPromptContent;
using fluent::gallery::GalleryApplicationController;
using fluent::gallery::GalleryContentPage;
using fluent::gallery::GalleryContentPresenter;
using fluent::gallery::GalleryEntryGrid;
using fluent::gallery::GalleryIntroTour;
using fluent::gallery::GalleryNavigationPane;
using fluent::gallery::GalleryNavigationViewModel;
using fluent::gallery::GalleryPageSkeleton;
using fluent::gallery::GallerySettings;
using fluent::gallery::GallerySingleInstance;
using fluent::gallery::GalleryWindow;
using fluent::gallery::GalleryWindowPlacement;
using fluent::gallery::SettingsPage;
using fluent::navigation::NavigationView;
using fluent::navigation::StackContentHost;
using fluent::overlay::OverlayScrim;
using fluent::scrolling::ScrollView;
using fluent::status_info::Shimmer;
using fluent::status_info::ToolTip;
using fluent::textfields::AutoSuggestBox;
using fluent::windowing::TitleBar;
namespace vg = fluent::testutils::visual_geometry;

namespace {

class GallerySettingsRestorer {
public:
    explicit GallerySettingsRestorer(GallerySettings& settings)
        : m_settings(settings), m_themeMode(settings.themeMode()), m_motionMode(settings.motionMode()),
          m_navigationStyle(settings.navigationStyle()), m_closeBehavior(settings.closeBehavior()),
          m_closeBehaviorConfirmed(settings.closeBehaviorConfirmed()),
          m_homeParticlesEnabled(settings.homeParticlesEnabled()), m_introCompleted(settings.introCompleted())
    {}

    ~GallerySettingsRestorer()
    {
        m_settings.setNavigationStyle(m_navigationStyle);
        m_settings.setThemeMode(m_themeMode);
        m_settings.setMotionMode(m_motionMode);
        m_settings.setCloseBehavior(m_closeBehavior);
        m_settings.setCloseBehaviorConfirmed(m_closeBehaviorConfirmed);
        m_settings.setHomeParticlesEnabled(m_homeParticlesEnabled);
        m_settings.setIntroCompleted(m_introCompleted);
    }

private:
    GallerySettings& m_settings;
    GallerySettings::ThemeMode m_themeMode;
    GallerySettings::MotionMode m_motionMode;
    GallerySettings::NavigationStyle m_navigationStyle;
    GallerySettings::CloseBehavior m_closeBehavior;
    bool m_closeBehaviorConfirmed = false;
    bool m_homeParticlesEnabled = true;
    bool m_introCompleted = false;
};

bool showInteractiveGallery(GalleryWindow& window)
{
    window.show();
    return QTest::qWaitFor([&] { return !window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")); }, 10000);
}

class GalleryZoomPlacementRestorer {
public:
    GalleryZoomPlacementRestorer()
        : m_percent(GallerySettings::instance().interfaceZoomPercent()),
          m_geometry(GallerySettings::instance().windowNormalGeometry()),
          m_screenName(GallerySettings::instance().windowScreenName()),
          m_maximized(GallerySettings::instance().windowMaximized())
    {}

    ~GalleryZoomPlacementRestorer()
    {
        fluent::gallery::platform::applyInterfaceZoom(m_percent / 100.0);
        auto& settings = GallerySettings::instance();
        settings.setInterfaceZoomPercent(m_percent);
        settings.setWindowPlacement(m_geometry, m_screenName, m_maximized);
    }

private:
    int m_percent;
    QRect m_geometry;
    QString m_screenName;
    bool m_maximized;
};

bool containsAll(const QStringList& values, const QStringList& expectedValues)
{
    for (const QString& expectedValue : expectedValues) {
        if (!values.contains(expectedValue))
            return false;
    }
    return true;
}

QRect mappedGeometry(const QWidget* widget, const QWidget* ancestor)
{
    return QRect(widget->mapTo(const_cast<QWidget*>(ancestor), QPoint(0, 0)), widget->size());
}

::testing::AssertionResult centerYWithinAncestor(const QWidget* widget, const QWidget* ancestor, int tolerance = 1)
{
    if (!widget || !ancestor) {
        return ::testing::AssertionFailure() << "Cannot compare mapped centerY with null widget";
    }

    const int actual = mappedGeometry(widget, ancestor).center().y();
    const int expected = ancestor->rect().center().y();
    if (qAbs(actual - expected) <= qMax(0, tolerance))
        return ::testing::AssertionSuccess();

    return ::testing::AssertionFailure()
        << "Expected mapped centerY within " << tolerance << " px. actual=" << actual << " expected=" << expected;
}

TreeView* navigationTree(GalleryNavigationPane* pane)
{
    return pane ? pane->findChild<TreeView*>() : nullptr;
}

Popup* visiblePopupByName(QWidget* root, const QString& objectName)
{
    if (!root)
        return nullptr;
    const auto popups = root->findChildren<Popup*>(objectName);
    for (Popup* popup : popups) {
        if (popup && popup->isVisible())
            return popup;
    }
    return nullptr;
}

void settleTreeAnimations()
{
    QApplication::processEvents();
    QTest::qWait(360);
    QApplication::processEvents();
}

void settleNavigationViewAnimation()
{
    QApplication::processEvents();
    QTest::qWait(320);
    QApplication::processEvents();
}

::testing::AssertionResult routeVisibleInTree(GalleryNavigationPane* pane, const QString& routeId)
{
    TreeView* tree = navigationTree(pane);
    if (!tree)
        return ::testing::AssertionFailure() << "Missing navigation TreeView";

    const QModelIndex index = pane->indexForRouteId(routeId);
    if (!index.isValid())
        return ::testing::AssertionFailure() << "Missing route index: " << routeId.toStdString();

    const QRect visualRect = tree->visualRect(index);
    if (!visualRect.isEmpty() && tree->viewport()->rect().intersects(visualRect))
        return ::testing::AssertionSuccess();

    return ::testing::AssertionFailure()
        << "Route is not visible: " << routeId.toStdString() << " visual=" << visualRect.x() << "," << visualRect.y()
        << " " << visualRect.width() << "x" << visualRect.height();
}

void clickNavigationRoute(GalleryNavigationPane* pane, const QString& routeId)
{
    TreeView* tree = navigationTree(pane);
    ASSERT_NE(tree, nullptr);
    const QModelIndex index = pane->indexForRouteId(routeId);
    ASSERT_TRUE(index.isValid()) << routeId.toStdString();
    QModelIndex parentIndex = index.parent();
    while (parentIndex.isValid()) {
        tree->expand(parentIndex);
        parentIndex = parentIndex.parent();
    }
    settleTreeAnimations();
    const QRect visualRect = tree->visualRect(index);
    ASSERT_FALSE(visualRect.isEmpty()) << routeId.toStdString();
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, visualRect.center());
    settleTreeAnimations();
}

} // namespace

TEST(GalleryMotionPersistenceTest, ColdLoadProbe)
{
    const QString scenario = qEnvironmentVariable("FLUENTQT_GALLERY_MOTION_COLD_LOAD");
    if (scenario.isEmpty())
        GTEST_SKIP() << "Only exercised by the isolated cold-load parent test";

    // Persistence deliberately requires the Gallery identity. Serialize this one fixed-identity
    // probe inside QStandardPaths test mode; all ordinary tests keep their per-process identity.
    ASSERT_TRUE(QStandardPaths::isTestModeEnabled());
    QCoreApplication::setOrganizationName(QStringLiteral("Fluent-Qt"));
    QCoreApplication::setApplicationName(fluent::gallery::platform::capabilities().applicationName);
    const QString dataPath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    ASSERT_TRUE(QDir().mkpath(dataPath));
    QLockFile persistenceLock(QDir(dataPath).filePath(QStringLiteral("settings-cold-load.lock")));
    ASSERT_TRUE(persistenceLock.tryLock(10000));

    QSettings storage = fluent::gallery::platform::createSettings();
    const bool hadMotionMode = storage.contains(QStringLiteral("settings/motionMode"));
    const QVariant previousMotionMode = storage.value(QStringLiteral("settings/motionMode"));
    storage.remove(QStringLiteral("settings/motionMode"));
    if (scenario == QStringLiteral("reduced"))
        storage.setValue(QStringLiteral("settings/motionMode"), 1);
    storage.sync();

    auto& settings = GallerySettings::instance();
    const auto expected = scenario == QStringLiteral("reduced")
        ? GallerySettings::MotionMode::Reduced
        : GallerySettings::MotionMode::Full;
    EXPECT_EQ(settings.motionMode(), expected);
    EXPECT_EQ(fluent::MotionPolicy::instance().mode(), expected);

    if (hadMotionMode)
        storage.setValue(QStringLiteral("settings/motionMode"), previousMotionMode);
    else
        storage.remove(QStringLiteral("settings/motionMode"));
    storage.sync();
}

TEST(GalleryMotionPersistenceTest, LegacyDefaultAndPersistedModeLoadInFreshProcess)
{
    EXPECT_EQ(static_cast<int>(GallerySettings::MotionMode::Full), 0);
    EXPECT_EQ(static_cast<int>(GallerySettings::MotionMode::Reduced), 1);
    EXPECT_EQ(static_cast<int>(GallerySettings::MotionMode::Disabled), 2);

    for (const QString& scenario : {QStringLiteral("missing"), QStringLiteral("reduced")}) {
        QProcess probe;
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("FLUENTQT_GALLERY_MOTION_COLD_LOAD"), scenario);
        probe.setProcessEnvironment(environment);
        probe.start(QCoreApplication::applicationFilePath(),
            {QStringLiteral("--gtest_filter=GalleryMotionPersistenceTest.ColdLoadProbe")});
        ASSERT_TRUE(probe.waitForStarted(10000));
        ASSERT_TRUE(probe.waitForFinished(60000));
        EXPECT_EQ(probe.exitStatus(), QProcess::NormalExit);
        EXPECT_EQ(probe.exitCode(), 0)
            << scenario.toStdString() << "\n"
            << probe.readAllStandardOutput().toStdString() << probe.readAllStandardError().toStdString();
    }
}

class GalleryShellFrameworkTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        auto& settings = GallerySettings::instance();
        m_themeMode = settings.themeMode();
        m_motionMode = settings.motionMode();
        m_navigationStyle = settings.navigationStyle();
        m_spatialEnabled = settings.spatialModeEnabled();
        settings.setSpatialModeEnabled(false);
        settings.setThemeMode(GallerySettings::ThemeMode::Light);
        settings.setMotionMode(GallerySettings::MotionMode::Full);
        settings.setNavigationStyle(GallerySettings::NavigationStyle::Auto);
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }

    void TearDown() override
    {
        auto& settings = GallerySettings::instance();
        settings.setNavigationStyle(m_navigationStyle);
        settings.setThemeMode(m_themeMode);
        settings.setMotionMode(m_motionMode);
        settings.setSpatialModeEnabled(m_spatialEnabled);
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }

private:
    GallerySettings::ThemeMode m_themeMode = GallerySettings::ThemeMode::System;
    GallerySettings::MotionMode m_motionMode = GallerySettings::MotionMode::Full;
    GallerySettings::NavigationStyle m_navigationStyle = GallerySettings::NavigationStyle::Auto;
    bool m_spatialEnabled = false;
};

TEST_F(GalleryShellFrameworkTest, WindowConstructsInitialHomeContentPage)
{
    GalleryWindow window;

    EXPECT_EQ(window.objectName(), QStringLiteral("galleryWindow"));
    EXPECT_EQ(window.windowTitle(), QStringLiteral("Fluent-Qt Gallery"));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("home"));
    EXPECT_NE(window.findChild<QWidget*>(QStringLiteral("galleryNavigationView")), nullptr);
    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    auto* footerPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryFooterNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    ASSERT_NE(footerPane, nullptr);
    EXPECT_NE(dynamic_cast<fluent::QMLPlus*>(mainPane), nullptr);
    EXPECT_EQ(mainPane->selectedRouteId(), QStringLiteral("home"));
    EXPECT_EQ(footerPane->selectedRouteId(), QStringLiteral("home"));

    auto* searchBox = window.findChild<AutoSuggestBox*>(QStringLiteral("GalleryTitleBar.SearchBox"));
    ASSERT_NE(searchBox, nullptr);
    EXPECT_EQ(searchBox->placeholderText(), QStringLiteral("Search components and examples..."));

    // Home now resolves to a real content page rather than a placeholder.
    GalleryContentPage* page = window.currentContentPage();
    ASSERT_NE(page, nullptr);
    EXPECT_NE(dynamic_cast<fluent::QMLPlus*>(page), nullptr);
    EXPECT_EQ(page->routeId(), QStringLiteral("home"));
    ASSERT_NE(page->titleLabel(), nullptr);
    EXPECT_EQ(page->titleLabel()->text(), QStringLiteral("Home"));
}

TEST_F(GalleryShellFrameworkTest, Contract_TitleBarControllerSurvivesWatchedTitleBarTeardown)
{
    for (const bool ownedByBar : {false, true}) {
        SCOPED_TRACE(ownedByBar);
        auto* host = new QWidget;
        auto* bar = new TitleBar(host);
        bar->resize(800, 48);

        auto* controller = new fluent::gallery::GalleryTitleBarController(bar, {}, {}, ownedByBar ? bar : host);
        QPointer<QObject> controllerGuard(controller);
        QPointer<QObject> barGuard(bar);

        // QWidget deletes the title-bar layout after TitleBar's destructor.
        // The filter must tolerate those events whether the controller is
        // owned by the bar or outlives it under the host.
        // zh_CN: 标题栏派生类析构后 QWidget 才删除布局；两种控制器归属都必须安全。
        delete bar;
        EXPECT_TRUE(barGuard.isNull());
        EXPECT_EQ(controllerGuard.isNull(), ownedByBar);
        QEvent event(QEvent::User);
        QApplication::sendEvent(host, &event);
        if (controllerGuard) {
            controller->updateLayout();
            controller->setMenuEnabled(false);
            controller->setBackAvailable(false);
        }

        delete host;
        EXPECT_TRUE(controllerGuard.isNull());
    }
}

TEST_F(GalleryShellFrameworkTest, HomeHeroStartsWithFluentResourceCards)
{
    GalleryWindow window;

    auto* linkStrip = window.findChild<QAbstractItemView*>(QStringLiteral("galleryHomeHeroLinksView"));
    ASSERT_NE(linkStrip, nullptr);
    ASSERT_NE(linkStrip->model(), nullptr);
    ASSERT_GE(linkStrip->model()->rowCount(), 3);
    EXPECT_TRUE(linkStrip->property("fluentPreserveParentSurface").toBool());
    ASSERT_NE(linkStrip->viewport(), nullptr);
    EXPECT_TRUE(linkStrip->viewport()->property("fluentPreserveParentSurface").toBool());
    const QString externalLinkIconName = linkStrip->property("externalLinkIconName").toString();
    EXPECT_EQ(externalLinkIconName, QStringLiteral("ic_fluent_open_16_regular"));
    const QString externalLinkGlyph = Typography::Icons::glyph(externalLinkIconName);
    ASSERT_FALSE(externalLinkGlyph.isEmpty());
    EXPECT_NE(externalLinkGlyph, QString::fromUtf16(u"\uE8A7"));

    struct ExpectedLink {
        QString title;
        QUrl url;
        QString imagePath;
    };
    const QVector<ExpectedLink> expectedLinks{
        {QStringLiteral("Design"), QUrl(QStringLiteral("https://aka.ms/WinUI/3.0-figma-toolkit")),
            QStringLiteral(":/app/assets/home_header_tiles/Header-WindowsDesign.png")},
        {QStringLiteral("WinUI Gallery"), QUrl(QStringLiteral("https://github.com/microsoft/WinUI-Gallery")),
            QStringLiteral(":/app/assets/home_header_tiles/GitHub-Mark.png")},
        {QStringLiteral("Fluent UI"),
            QUrl(QStringLiteral("https://developer.microsoft.com/en-us/fluentui#/controls/web")),
            QStringLiteral(":/app/assets/home_header_tiles/Header-Toolkit.png")},
        {QStringLiteral("FluentQt"), QUrl(QStringLiteral("https://github.com/calvinhxx/Fluent-Qt")),
            QStringLiteral(":/app/assets/app-icon.png")},
    };
    constexpr int kHomeLinkUrlRole = Qt::UserRole + 3;
    constexpr int kHomeLinkImageRole = Qt::UserRole + 4;

    for (int row = 0; row < expectedLinks.size(); ++row) {
        const QModelIndex index = linkStrip->model()->index(row, 0);
        ASSERT_TRUE(index.isValid()) << row;
        EXPECT_EQ(index.data(Qt::DisplayRole).toString(), expectedLinks.at(row).title);
        EXPECT_EQ(index.data(kHomeLinkUrlRole).toUrl(), expectedLinks.at(row).url);
        EXPECT_EQ(index.data(kHomeLinkImageRole).toString(), expectedLinks.at(row).imagePath);
    }
}

TEST_F(GalleryShellFrameworkTest, HomeHeroAndSectionHeadersKeepTheirContentHeight)
{
    GalleryWindow window;
    window.resize(1592, 996);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* hero = window.findChild<QWidget*>(QStringLiteral("galleryHomeHero"));
    auto* icon = window.findChild<QLabel*>(QStringLiteral("galleryHomeHeroIcon"));
    auto* title = window.findChild<fluent::textfields::Label*>(QStringLiteral("galleryHomeHeroTitle"));
    auto* tagline = window.findChild<fluent::textfields::Label*>(QStringLiteral("galleryHomeHeroTagline"));
    auto* links = window.findChild<QWidget*>(QStringLiteral("galleryHomeHeroLinksView"));
    auto* featuredHeader = window.findChild<fluent::textfields::Label*>(QStringLiteral("galleryHomeFeaturedHeader"));
    auto* featuredGrid = window.findChild<QWidget*>(QStringLiteral("galleryHomeCards"));
    ASSERT_NE(hero, nullptr);
    ASSERT_NE(icon, nullptr);
    ASSERT_NE(title, nullptr);
    ASSERT_NE(tagline, nullptr);
    ASSERT_NE(links, nullptr);
    ASSERT_NE(featuredHeader, nullptr);
    ASSERT_NE(featuredGrid, nullptr);

    const QRect iconInHero = mappedGeometry(icon, hero);
    const QRect titleInHero = mappedGeometry(title, hero);
    const QRect taglineInHero = mappedGeometry(tagline, hero);
    const QRect linksInHero = mappedGeometry(links, hero);
    EXPECT_GT(titleInHero.height(), 0);
    EXPECT_GE(titleInHero.height(), title->sizeHint().height());
    EXPECT_GT(taglineInHero.height(), 0);
    EXPECT_GT(titleInHero.top(), iconInHero.bottom());
    EXPECT_LT(taglineInHero.bottom(), linksInHero.top());

    QWidget* body = featuredHeader->parentWidget();
    ASSERT_NE(body, nullptr);
    ASSERT_EQ(featuredGrid->parentWidget(), body);
    const QRect headerInBody = mappedGeometry(featuredHeader, body);
    const QRect gridInBody = mappedGeometry(featuredGrid, body);
    EXPECT_LE(featuredHeader->height(), featuredHeader->sizeHint().height() + 2);
    EXPECT_GE(gridInBody.top(), headerInBody.bottom());
    EXPECT_LE(gridInBody.top() - headerInBody.bottom() - 1, 20);
}

TEST_F(GalleryShellFrameworkTest, IntroTourLocksAndRestoresWindowChrome)
{
    GalleryWindow window;
    window.resize(900, 700);
    window.show();
    QApplication::processEvents();

    GalleryIntroTour tour(&window);
    GalleryIntroTour::Step step;
    step.title = QStringLiteral("Welcome");
    step.body = QStringLiteral("Intro content");
    step.centered = true;
    tour.setSteps({step});
    tour.start();

    EXPECT_FALSE(window.isChromeInteractive());
    // A centered (target-less) step dims uniformly — no spotlight cut-out.
    auto* scrim = window.findChild<OverlayScrim*>(QStringLiteral("GalleryIntroTour.Scrim"));
    ASSERT_NE(scrim, nullptr);
    EXPECT_FALSE(scrim->spotlightEnabled());
    auto* coach = window.findChild<fluent::dialogs_flyouts::CoachMark*>();
    ASSERT_NE(coach, nullptr);
    EXPECT_EQ(coach->surfaceMode(), fluent::dialogs_flyouts::CoachMark::SameWindowSurface);
    EXPECT_EQ(coach->parentWidget(), &window);
    EXPECT_EQ(coach->windowType(), Qt::Widget);
    window.onThemeUpdated();
    QApplication::processEvents();
    EXPECT_FALSE(window.isChromeInteractive());
    auto* closeButton = window.findChild<Button*>(QStringLiteral("GalleryIntroTour.CloseButton"));
    ASSERT_NE(closeButton, nullptr);
    QTest::mouseClick(closeButton, Qt::LeftButton);
    EXPECT_TRUE(window.isChromeInteractive());

    window.close();
}

TEST_F(GalleryShellFrameworkTest, IntroTourExposesStepTextAndTrapsActionFocus)
{
#if !QT_CONFIG(accessibility)
    GTEST_SKIP() << "Qt accessibility support is disabled";
#else
    // The test supplies its own tour. Do not start a second one when the splash closes.
    GallerySettingsRestorer restore(GallerySettings::instance());
    GallerySettings::instance().setIntroCompleted(true);
    GalleryWindow window;
    window.resize(900, 700);
    ASSERT_TRUE(showInteractiveGallery(window));
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    // Native compositors may reject foreground activation for a test launched
    // from a background terminal.  Give this logical focus-contract test a
    // deterministic Qt active window without weakening the focus assertions.
    QT_WARNING_PUSH
    QT_WARNING_DISABLE_DEPRECATED
    QApplication::setActiveWindow(&window);
    QT_WARNING_POP
    window.activateWindow();
    QApplication::processEvents();

    GalleryIntroTour tour(&window);
    GalleryIntroTour::Step first;
    first.title = QStringLiteral("Search");
    first.body = QStringLiteral("Find any component by name.");
    first.centered = true;
    GalleryIntroTour::Step second;
    second.title = QStringLiteral("Browse");
    second.body = QStringLiteral("Explore controls by category.");
    second.centered = true;
    tour.setSteps({first, second});
    tour.start();

    auto* coach = window.findChild<fluent::dialogs_flyouts::CoachMark*>();
    auto* closeButton = window.findChild<Button*>(QStringLiteral("GalleryIntroTour.CloseButton"));
    auto* previousButton = window.findChild<Button*>(QStringLiteral("GalleryIntroTour.PreviousButton"));
    auto* nextButton = window.findChild<Button*>(QStringLiteral("GalleryIntroTour.NextButton"));
    ASSERT_NE(coach, nullptr);
    ASSERT_NE(closeButton, nullptr);
    ASSERT_NE(previousButton, nullptr);
    ASSERT_NE(nextButton, nullptr);

    QAccessibleInterface* accessibleCoach = QAccessible::queryAccessibleInterface(coach);
    ASSERT_NE(accessibleCoach, nullptr);
    EXPECT_EQ(accessibleCoach->role(), QAccessible::HelpBalloon);
    EXPECT_EQ(accessibleCoach->text(QAccessible::Name), QStringLiteral("Search"));
    EXPECT_TRUE(accessibleCoach->text(QAccessible::Description).contains(QStringLiteral("Step 1 of 2")));
    EXPECT_EQ(closeButton->accessibleName(), QStringLiteral("Skip tour"));
    EXPECT_FALSE(previousButton->isVisible());
    EXPECT_EQ(QApplication::focusWidget(), nextButton);

    QTest::keyClick(nextButton, Qt::Key_Tab);
    EXPECT_EQ(QApplication::focusWidget(), closeButton);
    QTest::keyClick(closeButton, Qt::Key_Tab);
    EXPECT_EQ(QApplication::focusWidget(), nextButton);

    QTest::mouseClick(nextButton, Qt::LeftButton);
    EXPECT_EQ(accessibleCoach->text(QAccessible::Name), QStringLiteral("Browse"));
    EXPECT_TRUE(accessibleCoach->text(QAccessible::Description).contains(QStringLiteral("Step 2 of 2")));
    EXPECT_TRUE(previousButton->isVisible());
    EXPECT_EQ(nextButton->text(), QStringLiteral("Finish"));

    QTest::keyClick(nextButton, Qt::Key_Tab);
    EXPECT_EQ(QApplication::focusWidget(), closeButton);
    QSignalSpy finished(&tour, &GalleryIntroTour::finished);
    QTest::keyClick(closeButton, Qt::Key_Escape);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !finished.isEmpty(); }, 1000));
    EXPECT_EQ(finished.size(), 1);
    EXPECT_TRUE(window.isChromeInteractive());
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<OverlayScrim*>(QStringLiteral("GalleryIntroTour.Scrim")) == nullptr; }, 1500));

    window.close();
#endif
}

TEST_F(GalleryShellFrameworkTest, IntroTourRestoresPrimaryActionOnHostActivation)
{
    GalleryWindow window;
    window.resize(900, 700);
    QWidget foregroundWindow;
    foregroundWindow.resize(240, 120);
    Button foregroundAction(QStringLiteral("Foreground action"), &foregroundWindow);
    foregroundAction.setGeometry(24, 24, 160, 32);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    foregroundWindow.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&foregroundWindow));
    QT_WARNING_PUSH
    QT_WARNING_DISABLE_DEPRECATED
    QApplication::setActiveWindow(&foregroundWindow);
    QT_WARNING_POP
    QApplication::processEvents();
    foregroundAction.setFocus(Qt::OtherFocusReason);
    QApplication::processEvents();
    ASSERT_EQ(QApplication::activeWindow(), &foregroundWindow);
    ASSERT_EQ(QApplication::focusWidget(), &foregroundAction);

    GalleryIntroTour tour(&window);
    GalleryIntroTour::Step step;
    step.title = QStringLiteral("Welcome");
    step.body = QStringLiteral("Intro content");
    step.centered = true;
    tour.setSteps({step});
    tour.start();

    auto* nextButton = window.findChild<Button*>(QStringLiteral("GalleryIntroTour.NextButton"));
    auto* closeButton = window.findChild<Button*>(QStringLiteral("GalleryIntroTour.CloseButton"));
    ASSERT_NE(nextButton, nullptr);
    ASSERT_NE(closeButton, nullptr);

    // Both immediate and queued startup focus passes must respect the inactive
    // host instead of stealing focus from whichever application is foreground.
    ASSERT_TRUE(QTest::qWaitFor([&] { return (QApplication::activeWindow()) == (&foregroundWindow); }, 1000));
    const auto focusIsOutsideHost = [&]() {
        QWidget* focused = QApplication::focusWidget();
        return !focused || (focused != &window && !window.isAncestorOf(focused));
    };
    ASSERT_TRUE(QTest::qWaitFor([&] { return focusIsOutsideHost(); }, 1000));
    QWidget* focusedAfterStart = QApplication::focusWidget();
    ASSERT_TRUE(!focusedAfterStart || focusedAfterStart == &foregroundAction
        || foregroundWindow.isAncestorOf(focusedAfterStart));

    // Qt's logical activation emits the same WindowActivate event delivered
    // after a native compositor finally foregrounds the first-launch window.
    QT_WARNING_PUSH
    QT_WARNING_DISABLE_DEPRECATED
    QApplication::setActiveWindow(&window);
    QT_WARNING_POP
    ASSERT_TRUE(QTest::qWaitFor([&] { return (QApplication::focusWidget()) == (nextButton); }, 1000));

    QTest::mouseClick(closeButton, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.isChromeInteractive(); }, 1000));
    window.close();
}

TEST_F(GalleryShellFrameworkTest, IntroTourSpotlightsAnchoredTarget)
{
    GalleryWindow window;
    window.resize(900, 700);
    window.show();
    QApplication::processEvents();

    // A plain child with a known geometry stands in for a highlight target (search box, nav, etc.).
    auto* target = new QWidget(&window);
    target->setObjectName(QStringLiteral("introSpotlightTarget"));
    target->setGeometry(120, 90, 240, 44);
    target->show();

    GalleryIntroTour tour(&window);
    GalleryIntroTour::Step anchored;
    anchored.title = QStringLiteral("Search");
    anchored.target = target;
    tour.setSteps({anchored});
    tour.start(); // a single anchored step is applied immediately by start()

    auto* scrim = window.findChild<OverlayScrim*>(QStringLiteral("GalleryIntroTour.Scrim"));
    ASSERT_NE(scrim, nullptr);
    EXPECT_TRUE(scrim->spotlightEnabled());

    // The cut-out covers the target with a little breathing room around it.
    const QRect targetInWindow(target->mapTo(&window, QPoint(0, 0)), target->size());
    const QRect targetInScrim = targetInWindow.translated(-scrim->geometry().topLeft());
    EXPECT_TRUE(scrim->spotlightRect().contains(targetInScrim));
    EXPECT_GT(scrim->spotlightRect().width(), targetInScrim.width());
    EXPECT_GT(scrim->spotlightRect().height(), targetInScrim.height());

    window.close();
}

TEST_F(GalleryShellFrameworkTest, IntroTourResolvesAsyncTargetAndHandlesTimeoutPolicies)
{
    QWidget window;
    window.resize(900, 700);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));

    auto* delayedTarget = new fluent::basicinput::Button(QStringLiteral("Delayed"), &window);
    delayedTarget->setGeometry(140, 120, 160, 40);
    delayedTarget->hide();

    GalleryIntroTour resolveTour(&window);
    GalleryIntroTour::Step asyncStep;
    asyncStep.title = QStringLiteral("Async target");
    asyncStep.body = QStringLiteral("Waits for target to become visible.");
    asyncStep.targetResolver = [delayedTarget]() { return delayedTarget; };
    asyncStep.targetTimeoutMs = 1000;
    asyncStep.skipOnTimeout = true;
    resolveTour.setSteps({asyncStep});
    resolveTour.start();

    auto* scrim = window.findChild<OverlayScrim*>(QStringLiteral("GalleryIntroTour.Scrim"));
    ASSERT_NE(scrim, nullptr);
    EXPECT_FALSE(scrim->spotlightEnabled());

    QTimer::singleShot(60, delayedTarget, [delayedTarget]() { delayedTarget->show(); });
    ASSERT_TRUE(QTest::qWaitFor([&]() { return scrim->spotlightEnabled(); }, 1200));

    window.close();
    QApplication::processEvents();

    QWidget skipWindow;
    skipWindow.resize(900, 700);
    skipWindow.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&skipWindow));

    GalleryIntroTour skipTour(&skipWindow);
    GalleryIntroTour::Step missingStep;
    missingStep.title = QStringLiteral("Missing step");
    missingStep.targetResolver = []() -> QWidget* { return nullptr; };
    missingStep.targetTimeoutMs = 70;
    missingStep.skipOnTimeout = true;
    GalleryIntroTour::Step fallbackCentered;
    fallbackCentered.title = QStringLiteral("Fallback step");
    fallbackCentered.centered = true;
    skipTour.setSteps({missingStep, fallbackCentered});
    skipTour.start();

    auto* card = skipWindow.findChild<fluent::dialogs_flyouts::CoachMark*>();
    ASSERT_NE(card, nullptr);
    ASSERT_TRUE(QTest::qWaitFor([&]() { return card->accessibleName() == QStringLiteral("Fallback step"); }, 1000));
    skipWindow.close();
    QApplication::processEvents();

    QWidget holdWindow;
    holdWindow.resize(900, 700);
    holdWindow.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&holdWindow));

    GalleryIntroTour holdTour(&holdWindow);
    GalleryIntroTour::Step stayCentered;
    stayCentered.title = QStringLiteral("Keep centered");
    stayCentered.targetResolver = []() -> QWidget* { return nullptr; };
    stayCentered.targetTimeoutMs = 70;
    stayCentered.skipOnTimeout = false;
    holdTour.setSteps({stayCentered});
    holdTour.start();

    QTest::qWait(140);
    auto* holdCard = holdWindow.findChild<fluent::dialogs_flyouts::CoachMark*>();
    auto* holdScrim = holdWindow.findChild<OverlayScrim*>(QStringLiteral("GalleryIntroTour.Scrim"));
    ASSERT_NE(holdCard, nullptr);
    ASSERT_NE(holdScrim, nullptr);
    EXPECT_TRUE(holdCard->isOpen());
    EXPECT_EQ(holdCard->accessibleName(), QStringLiteral("Keep centered"));
    EXPECT_FALSE(holdScrim->spotlightEnabled());
    holdWindow.close();
}

TEST_F(GalleryShellFrameworkTest, IntroTourScrimHonorsWindowSurfaceRadius)
{
    QWidget window;
    window.resize(900, 700);
    window.show();
    QApplication::processEvents();
    window.setProperty(::fluent::overlay::clientSideFrameRadiusPropertyName(), 18);

    GalleryIntroTour tour(&window);
    GalleryIntroTour::Step step;
    step.title = QStringLiteral("Welcome");
    step.body = QStringLiteral("Intro content");
    step.centered = true;
    tour.setSteps({step});
    tour.start();

    auto* scrim = window.findChild<OverlayScrim*>(QStringLiteral("GalleryIntroTour.Scrim"));
    ASSERT_NE(scrim, nullptr);
    scrim->setProgress(1.0);

    QImage image(scrim->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    scrim->render(&painter);
    painter.end();

    EXPECT_EQ(image.pixelColor(0, 0).alpha(), 0);
    EXPECT_GT(image.pixelColor(image.rect().center()).alpha(), 0);

    window.close();
}

TEST_F(GalleryShellFrameworkTest, ContentPageUsesFloatingVisibleVerticalScrollbar)
{
    GalleryWindow window;
    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));

    auto* scrollView = window.findChild<ScrollView*>(QStringLiteral("galleryContentScrollArea"));
    ASSERT_NE(scrollView, nullptr);
    EXPECT_EQ(scrollView->verticalScrollBarVisibility(), ScrollView::ScrollBarVisibility::Visible);
    EXPECT_EQ(scrollView->verticalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);

    auto* floatingBar = scrollView->viewport()->findChild<fluent::scrolling::ScrollBar*>(
        QStringLiteral("fluentScrollViewFloatingVerticalBar"));
    ASSERT_NE(floatingBar, nullptr);
    EXPECT_EQ(floatingBar->orientation(), Qt::Vertical);
    EXPECT_EQ(floatingBar->parentWidget(), scrollView->viewport());
}

TEST_F(GalleryShellFrameworkTest, ClickingHomeFeaturedCardNavigatesWithoutUseAfterFree)
{
    // Featured entries now share one painted grid. Its mouseReleaseEvent still
    // re-enters navigation; the sending grid and cached home page must survive.
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* featuredCards = window.findChild<GalleryEntryGrid*>(QStringLiteral("galleryHomeCards"));
    ASSERT_NE(featuredCards, nullptr);
    ASSERT_GT(featuredCards->entryCount(), 0);
    const auto* homeEntry = fluent::gallery::galleryContentEntry(QStringLiteral("home"));
    ASSERT_NE(homeEntry, nullptr);
    ASSERT_FALSE(homeEntry->relatedRouteIds.isEmpty());
    const QString targetRouteId = homeEntry->relatedRouteIds.first();
    ASSERT_FALSE(targetRouteId.isEmpty());

    QPointer<GalleryContentPage> homePage = window.currentContentPage();
    ASSERT_NE(homePage.data(), nullptr);
    QPointer<GalleryEntryGrid> gridGuard = featuredCards;
    auto* scrollView = homePage->findChild<ScrollView*>(QStringLiteral("galleryContentScrollArea"));
    ASSERT_NE(scrollView, nullptr);
    const QPoint firstCardPoint(24, 24);
    const QPoint inContent = featuredCards->mapTo(scrollView->widget(), firstCardPoint);
    scrollView->ensureVisible(inContent.x(), inContent.y());
    ASSERT_TRUE(QTest::qWaitFor([&] { return featuredCards->visibleRegion().contains(firstCardPoint); }, 2000));
    QSignalSpy activated(featuredCards, &GalleryEntryGrid::activated);

    GalleryContentPage* homeRaw = homePage.data();

    // Deliver a real click: this synchronously re-enters navigation and replaces the page
    // that owns the grid. Surviving to the next statement is itself the crash assertion.
    QTest::mouseClick(featuredCards, Qt::LeftButton, Qt::NoModifier, firstCardPoint);
    ASSERT_EQ(activated.count(), 1);
    EXPECT_EQ(activated.first().first().toString(), targetRouteId);
    EXPECT_EQ(window.currentRouteId(), targetRouteId);

    // The previous page and its sending grid must still be alive after the event...
    EXPECT_FALSE(homePage.isNull());
    EXPECT_FALSE(gridGuard.isNull());

    // ...and, because pages are now cached for reuse (built once, swapped as the model drives
    // navigation) rather than rebuilt per click, the home page is retained — not deleted —
    // even after the event loop drains deferred deletes.
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_FALSE(homePage.isNull());
    EXPECT_FALSE(gridGuard.isNull());

    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            const auto* page = window.currentContentPage();
            return page && page->routeId() == targetRouteId;
        },
        5000));
    GalleryContentPage* newPage = window.currentContentPage();
    ASSERT_NE(newPage, nullptr);
    EXPECT_EQ(newPage->routeId(), targetRouteId);

    // Navigating back to home reuses the cached page instance instead of constructing a new one.
    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    clickNavigationRoute(mainPane, QStringLiteral("home"));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("home"));
    EXPECT_EQ(window.currentContentPage(), homeRaw);
}

TEST_F(GalleryShellFrameworkTest, TitleBarContentUsesAnchorsAndCentersControls)
{
    EXPECT_EQ(fluent::gallery::metrics::TitleBar::ButtonIconSize, Typography::IconSize::Standard);
    EXPECT_EQ(fluent::gallery::kRouteIconPixelSize, Typography::IconSize::Standard);
    EXPECT_EQ(fluent::gallery::kChevronIconPixelSize, Typography::IconSize::Standard);

    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    TitleBar* titleBar = window.titleBar();
    ASSERT_NE(titleBar, nullptr);
    EXPECT_EQ(titleBar->titleBarHeight(), fluent::gallery::metrics::TitleBar::Height);

    EXPECT_NE(qobject_cast<fluent::AnchorLayout*>(titleBar->layout()), nullptr);

    const QStringList centeredWidgetNames{QStringLiteral("GalleryTitleBar.BackButton"),
        QStringLiteral("GalleryTitleBar.MenuButton"), QStringLiteral("GalleryTitleBar.AppIcon"),
        QStringLiteral("GalleryTitleBar.Title"), QStringLiteral("GalleryTitleBar.SearchBox")};
    vg::maybeDumpNamedWidgets(titleBar, centeredWidgetNames);

    auto* backButton = vg::findRequiredChild<Button>(titleBar, QStringLiteral("GalleryTitleBar.BackButton"));
    auto* menuButton = vg::findRequiredChild<Button>(titleBar, QStringLiteral("GalleryTitleBar.MenuButton"));
    auto* appIcon = vg::findRequiredChild<QLabel>(titleBar, QStringLiteral("GalleryTitleBar.AppIcon"));
    auto* title = vg::findRequiredChild<QWidget>(titleBar, QStringLiteral("GalleryTitleBar.Title"));
    auto* searchBox = vg::findRequiredChild<AutoSuggestBox>(titleBar, QStringLiteral("GalleryTitleBar.SearchBox"));
    ASSERT_NE(backButton, nullptr);
    ASSERT_NE(menuButton, nullptr);
    ASSERT_NE(appIcon, nullptr);
    ASSERT_NE(title, nullptr);
    ASSERT_NE(searchBox, nullptr);
    ASSERT_TRUE(QTest::qWaitFor([&] { return searchBox->isVisible(); }, 1000));
    ASSERT_TRUE(QTest::qWaitFor([&] { return menuButton->isEnabled(); }, 1000));

    EXPECT_EQ(backButton->parentWidget(), titleBar);
    EXPECT_EQ(menuButton->parentWidget(), titleBar);
    EXPECT_EQ(appIcon->parentWidget(), titleBar);
    EXPECT_EQ(title->parentWidget(), titleBar);

    EXPECT_TRUE(centerYWithinAncestor(backButton, titleBar, 1));
    EXPECT_TRUE(centerYWithinAncestor(menuButton, titleBar, 1));
    EXPECT_TRUE(centerYWithinAncestor(appIcon, titleBar, 1));
    EXPECT_TRUE(centerYWithinAncestor(title, titleBar, 1));
    EXPECT_TRUE(vg::centerYWithin(searchBox, titleBar, 1));

    EXPECT_EQ(backButton->height(), 24);
    EXPECT_EQ(backButton->width(), 0);
    EXPECT_EQ(backButton->font().pixelSize(), Typography::FontSize::Caption);
    EXPECT_EQ(backButton->iconOffset(), QPoint(0, 0));
    EXPECT_EQ(menuButton->iconOffset(), QPoint(0, 0));
    EXPECT_FALSE(backButton->isEnabled());
    EXPECT_TRUE(menuButton->isEnabled());
    QEvent menuEnterEvent(QEvent::Enter);
    QApplication::sendEvent(menuButton, &menuEnterEvent);
    QApplication::processEvents();
    EXPECT_EQ(menuButton->findChild<QPropertyAnimation*>(QStringLiteral("galleryTitleBarButtonPressAnimation")),
        nullptr);
    QTest::mousePress(menuButton, Qt::LeftButton, Qt::NoModifier, menuButton->rect().center());
    QApplication::processEvents();
    auto* menuJitterAnimation = menuButton->findChild<QPropertyAnimation*>(
        QStringLiteral("galleryTitleBarButtonPressAnimation"));
    ASSERT_NE(menuJitterAnimation, nullptr);
    EXPECT_EQ(menuJitterAnimation->state(), QAbstractAnimation::Running);

    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    QApplication::processEvents();
    ASSERT_TRUE(backButton->isEnabled());
    ASSERT_TRUE(QTest::qWaitFor([&] { return (backButton->width()) == (24); }, 1000));
    QEvent backEnterEvent(QEvent::Enter);
    QApplication::sendEvent(backButton, &backEnterEvent);
    QApplication::processEvents();
    EXPECT_EQ(backButton->findChild<QPropertyAnimation*>(QStringLiteral("galleryTitleBarButtonPressAnimation")),
        nullptr);
    QTest::mousePress(backButton, Qt::LeftButton, Qt::NoModifier, backButton->rect().center());
    QApplication::processEvents();
    auto* backJitterAnimation = backButton->findChild<QPropertyAnimation*>(
        QStringLiteral("galleryTitleBarButtonPressAnimation"));
    ASSERT_NE(backJitterAnimation, nullptr);
    EXPECT_EQ(backJitterAnimation->state(), QAbstractAnimation::Running);
    QTest::qWait(220);
    QApplication::processEvents();
    EXPECT_EQ(backButton->iconOffset(), QPoint(0, 0));
    EXPECT_EQ(menuButton->iconOffset(), QPoint(0, 0));
    EXPECT_TRUE(vg::sizeIs(menuButton, QSize(24, 24)));
    EXPECT_TRUE(vg::sizeIs(appIcon, QSize(18, 18)));
    EXPECT_EQ(mappedGeometry(appIcon, titleBar).center().y(), mappedGeometry(menuButton, titleBar).center().y());
    EXPECT_EQ(title->height(), 24);
    EXPECT_TRUE(vg::sizeIs(searchBox, QSize(360, 28)));
    EXPECT_TRUE(vg::spacingXIs(backButton, menuButton, 8));
    EXPECT_TRUE(vg::spacingXIs(menuButton, appIcon, 8));
    EXPECT_TRUE(vg::spacingXIs(appIcon, title, 8));
    EXPECT_GE(mappedGeometry(backButton, titleBar).left(), titleBar->systemReservedLeadingWidth());
    EXPECT_TRUE(vg::containedIn(searchBox, titleBar, 0));

    const QPixmap iconPixmap = fluentLabelPixmapValue(appIcon);
    ASSERT_FALSE(iconPixmap.isNull());
    const QSize logicalPixmapSize = fluentPixmapLogicalSize(iconPixmap);
    EXPECT_EQ(logicalPixmapSize, QSize(18, 18));
}

TEST_F(GalleryShellFrameworkTest, ApplicationIconRetainsResolutionForRetinaDockSizes)
{
    const QIcon icon = fluent::gallery::appicon::icon();
    ASSERT_FALSE(icon.isNull());
    for (const int size : {256, 512, 1024}) {
        const QSize requestedSize(size, size);
        EXPECT_EQ(icon.actualSize(requestedSize), requestedSize);
    }
}

TEST_F(GalleryShellFrameworkTest, WhatsNewLeavesRoomForCaptionControlsAndSearch)
{
    fluent::windowing::TitleBar bar;
    fluent::gallery::GalleryTitleBarController controller(&bar, {}, {}, &bar);
    controller.setMenuEnabled(true);
    controller.setBackAvailable(true);
    bar.resize(460, 42);
    bar.show();
    auto* entry = bar.findChild<Button*>(QStringLiteral("GalleryTitleBar.WhatsNew"));
    auto* search = bar.findChild<AutoSuggestBox*>(QStringLiteral("GalleryTitleBar.SearchBox"));
    ASSERT_NE(entry, nullptr);
    ASSERT_NE(search, nullptr);
    auto* back = bar.findChild<Button*>(QStringLiteral("GalleryTitleBar.BackButton"));
    ASSERT_NE(back, nullptr);
    ASSERT_TRUE(QTest::qWaitFor([&] { return back->width() == 24; }));

    // A 460-pixel window with 16-pixel frame margins has a 428-pixel title bar.
    for (const int barWidth : {460, 428}) {
        bar.resize(barWidth, 42);
        for (const auto& insets : {QPoint(0, 138), QPoint(72, 0)}) {
            bar.setSystemReservedLeadingWidth(insets.x());
            bar.setSystemReservedTrailingWidth(insets.y());
            controller.updateLayout();
            EXPECT_TRUE(search->isVisible());
            EXPECT_GE(search->width(), barWidth == 460 ? 180 : 160);
            EXPECT_GE(search->x(), insets.x());
            EXPECT_LT(search->geometry().right(), entry->x());
            EXPECT_EQ(bar.width() - entry->geometry().right() - 1 - insets.y(), insets.y() ? 12 : 10);
            EXPECT_EQ(entry->fluentLayout(), Button::IconOnly);
        }
    }
}

TEST_F(GalleryShellFrameworkTest, WhatsNewReadsOfflineHistoryAndFitsAResizedWindow)
{
    GalleryWindow window;
    window.resize(1180, 760);
    GallerySettingsRestorer restore(GallerySettings::instance());
    GallerySettings::instance().setIntroCompleted(true);
    ASSERT_TRUE(showInteractiveGallery(window));
    ASSERT_TRUE(window.selectRoute(QStringLiteral("settings")));
    auto* bar = window.titleBar();
    auto* entry = bar->findChild<Button*>(QStringLiteral("GalleryTitleBar.WhatsNew"));
    auto* search = bar->findChild<AutoSuggestBox*>(QStringLiteral("GalleryTitleBar.SearchBox"));
    ASSERT_NE(entry, nullptr);
    ASSERT_NE(search, nullptr);
    ASSERT_TRUE(QTest::qWaitFor([&] { return entry->isVisible() && search->isVisible(); }));
    EXPECT_EQ(entry->fluentLayout(), Button::IconBefore);
    EXPECT_LT(search->geometry().right(), entry->x());
    EXPECT_LT(entry->geometry().right(), bar->width() - bar->systemReservedTrailingWidth());
    QTest::mouseClick(entry, Qt::LeftButton);
    QPointer<fluent::dialogs_flyouts::Dialog> dialog = window.findChild<fluent::dialogs_flyouts::Dialog*>(
        QStringLiteral("GalleryWhatsNew"));
    ASSERT_TRUE(dialog);
    ASSERT_TRUE(dialog->isOpen());
    auto* close = dialog->findChild<Button*>(QStringLiteral("GalleryWhatsNew.Close"));
    auto* scroll = dialog->findChild<QListView*>(QStringLiteral("GalleryWhatsNew.History"));
    ASSERT_NE(close, nullptr);
    ASSERT_NE(scroll, nullptr);
    const auto* model = scroll->model();
    ASSERT_NE(model, nullptr);
    ASSERT_GT(model->rowCount(), 1);
    QStringList text;
    for (int row = 0; row < model->rowCount(); ++row) {
        const auto index = model->index(row, 0);
        EXPECT_EQ(scroll->indexWidget(index), nullptr);
        text << index.data(Qt::AccessibleTextRole).toString() << index.data(Qt::AccessibleDescriptionRole).toString();
    }
    const QString history = text.join(QLatin1Char('\n'));
    EXPECT_TRUE(history.contains(QStringLiteral("v1.11.4")));
    EXPECT_FALSE(history.contains(QStringLiteral("Snap Layouts")));
    // This release has a long paragraph that wraps at the compact width.
    const auto matches = model->match(model->index(0, 0), Qt::AccessibleTextRole,
        QStringLiteral("Report a problem from Gallery"), 1, Qt::MatchContains);
    ASSERT_FALSE(matches.isEmpty());
    const auto longNote = matches.first();
    const int wideHeight = scroll->visualRect(longNote).height();
    ASSERT_GT(wideHeight, 0);
    auto snapshot = [&](const QString& variant) {
        if (tests::support::shouldCaptureVisualSnapshot()) {
            const QSize minimum = window.minimumSize();
            const QSize maximum = window.maximumSize();
            tests::support::VisualSnapshotOptions options;
            options.windowSize = window.size();
            options.variant = variant;
            EXPECT_TRUE(tests::support::captureVisualSnapshot(&window, options));
            window.setMinimumSize(minimum);
            window.setMaximumSize(maximum);
        }
    };
    ASSERT_TRUE(QTest::qWaitFor([&] { return dialog->animationProgress() >= 1.0; }));
    snapshot(QStringLiteral("desktop"));
    window.resize(460, 500);
    ASSERT_TRUE(QTest::qWaitFor([&] {
        return entry->fluentLayout() == Button::IconOnly && dialog->width() <= window.width()
            && dialog->y() + dialog->shadowSize() >= bar->mapTo(&window, QPoint(0, bar->height())).y() + 12;
    }));
    EXPECT_TRUE(search->isVisible());
    EXPECT_LT(search->geometry().right(), entry->x());
    EXPECT_TRUE(bar->dragExclusionRects().contains(entry->geometry()));
    EXPECT_LT(entry->geometry().right(), bar->width() - bar->systemReservedTrailingWidth());
    EXPECT_GT(scroll->verticalScrollBar()->maximum(), 0);
    EXPECT_TRUE(QTest::qWaitFor([&] { return scroll->visualRect(longNote).height() > wideHeight; }));
    snapshot(QStringLiteral("compact"));
    scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    const auto last = model->index(model->rowCount() - 1, 0);
    EXPECT_LE(scroll->visualRect(last).bottom(), scroll->viewport()->rect().bottom());
    EXPECT_TRUE(close->isVisible());
    QTest::keyClick(close, Qt::Key_Escape);
    ASSERT_TRUE(QTest::qWaitFor([&] { return dialog.isNull(); }));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("settings"));
    QTest::mouseClick(entry, Qt::LeftButton);
    auto* reopened = window.findChild<QListView*>(QStringLiteral("GalleryWhatsNew.History"));
    ASSERT_NE(reopened, nullptr);
    EXPECT_EQ(reopened->verticalScrollBar()->value(), 0);
    auto* closeAgain = window.findChild<Button*>(QStringLiteral("GalleryWhatsNew.Close"));
    ASSERT_NE(closeAgain, nullptr);
    QTest::mouseClick(closeAgain, Qt::LeftButton);
}

TEST_F(GalleryShellFrameworkTest, TitleBarAppIconRefreshesAfterDisplayScaleChange)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* appIcon = vg::findRequiredChild<QLabel>(window.titleBar(), QStringLiteral("GalleryTitleBar.AppIcon"));
    ASSERT_NE(appIcon, nullptr);
    const QPixmap before = fluentLabelPixmapValue(appIcon);
    ASSERT_FALSE(before.isNull());

    QEvent screenChange(QEvent::ScreenChangeInternal);
    QApplication::sendEvent(&window, &screenChange);
    ASSERT_TRUE(QTest::qWaitFor([&] { return fluentLabelPixmapValue(appIcon).cacheKey() != before.cacheKey(); }, 1000));

    const QPixmap refreshed = fluentLabelPixmapValue(appIcon);
    const qreal dpr = qMax<qreal>(1.0, appIcon->devicePixelRatioF());
    EXPECT_EQ(fluentPixmapLogicalSize(refreshed), QSize(18, 18));
    EXPECT_NEAR(refreshed.devicePixelRatioF(), dpr, 0.01);
    EXPECT_EQ(refreshed.size(), QSize(qRound(18 * dpr), qRound(18 * dpr)));
}

TEST(GalleryInterfaceZoomLevelsTest, StepsThroughBrowserLevels)
{
    namespace zoom = fluent::interfacezoom;
    EXPECT_EQ(zoom::nearestLevel(zoom::DefaultPercent), 100);
    EXPECT_EQ(zoom::logicalMinimumSize(QSize(780, 560), 110), QSize(710, 510));
    EXPECT_EQ(zoom::logicalMinimumSize(QSize(780, 560), 50), QSize(1560, 1120));
    EXPECT_EQ(zoom::nearestLevel(112), 110);
    EXPECT_EQ(zoom::nearestLevel(0), zoom::Levels.front());
    EXPECT_EQ(zoom::nearestLevel(1000), zoom::Levels.back());
    EXPECT_EQ(zoom::zoomedIn(100), 110);
    EXPECT_EQ(zoom::zoomedIn(112), 125);
    EXPECT_EQ(zoom::zoomedIn(zoom::Levels.back()), zoom::Levels.back());
    EXPECT_EQ(zoom::zoomedOut(100), 90);
    EXPECT_EQ(zoom::zoomedOut(zoom::Levels.front()), zoom::Levels.front());
}

TEST_F(GalleryShellFrameworkTest, InterfaceZoomQueueKeepsOnlyTheLatestLiveRequest)
{
    namespace zoom = fluent::interfacezoom;
    ASSERT_TRUE(zoom::isSupported());
    QWidget owner;
    const int initial = zoom::requestedLevel();
    const int next = initial == 110 ? 125 : 110;
    int result = 0;
    {
        QWidget transient;
        zoom::queueLevel(&transient, next, [&](int) { result = -1; });
        EXPECT_EQ(zoom::requestedLevel(), next);
    }
    EXPECT_EQ(zoom::requestedLevel(), initial);
    zoom::queueLevel(&owner, next, [&](int) { result = -2; });
    zoom::queueLevel(&owner, next, [&](int level) { result = level; });
    ASSERT_TRUE(QTest::qWaitFor([&] { return result != 0; }));
    EXPECT_EQ(result, next);
    EXPECT_EQ(zoom::requestedLevel(), initial);
}

namespace {
struct RestoreZoomMotion {
    fluent::MotionPolicy::Mode mode = fluent::MotionPolicy::instance().mode();
    qreal factor = fluent::interfacezoom::appliedZoom();
    ~RestoreZoomMotion()
    {
        fluent::MotionPolicy::instance().setMode(mode);
        fluent::interfacezoom::apply(factor);
    }
};
} // namespace

TEST_F(GalleryShellFrameworkTest, InterfaceZoomFadesOnlyTheContentOfQtWindows)
{
    namespace zoom = fluent::interfacezoom;
    RestoreZoomMotion restore;
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    ASSERT_TRUE(zoom::apply(1.0));
    for (bool main : {false, true}) {
        SCOPED_TRACE(main);
        std::unique_ptr<QWidget> host;
        QWidget* content = nullptr;
        if (main) {
            auto* window = new QMainWindow;
            host.reset(window);
            window->setMenuWidget(new QLabel(QStringLiteral("Menu")));
            content = new QWidget;
            window->setCentralWidget(content);
        } else {
            host = std::make_unique<QWidget>();
            content = host.get();
        }
        host->setProperty("fluentThemeOverride", QStringLiteral("Dark"));
        auto* button = new Button(QStringLiteral("Focus"), content);
        host->resize(540, 360);
        host->show();
        host->activateWindow();
        ASSERT_TRUE(QTest::qWaitForWindowActive(host.get()));
        button->setFocus();
        ASSERT_TRUE(QTest::qWaitFor([&] { return button->hasFocus() && host->windowHandle()->isExposed(); }));
        ASSERT_TRUE(zoom::applyAnimated(main ? 1.0 : 1.10, host.get()));
        auto* layer = host->findChild<QWidget*>(QStringLiteral("fluentInterfaceZoomTransition"));
        ASSERT_NE(layer, nullptr);
        ASSERT_TRUE(layer->isVisible());
        EXPECT_FALSE(layer->isWindow());
        EXPECT_EQ(layer->parentWidget(), host.get());
        EXPECT_EQ(layer->geometry(), main ? content->geometry() : content->rect());
        EXPECT_TRUE(layer->testAttribute(Qt::WA_TransparentForMouseEvents));
        EXPECT_TRUE(button->hasFocus());
        auto* themed = dynamic_cast<fluent::FluentElement*>(layer);
        ASSERT_NE(themed, nullptr);
        EXPECT_EQ(themed->effectiveTheme(), fluent::FluentElement::Dark);
        host->resize(460, 320);
        EXPECT_EQ(layer->geometry(), main ? content->geometry() : content->rect());
        host->hide();
        EXPECT_TRUE(layer->isHidden());
    }
    QSplitter splitter;
    splitter.addWidget(new QWidget);
    splitter.resize(400, 250);
    splitter.show();
    splitter.activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&splitter));
    ASSERT_TRUE(zoom::applyAnimated(1.10, &splitter));
    EXPECT_EQ(splitter.count(), 1);
}

TEST_F(GalleryShellFrameworkTest, InterfaceZoomMotionRetargetsWithoutTakingFocus)
{
    namespace zoom = fluent::interfacezoom;
    using Policy = fluent::MotionPolicy;
    RestoreZoomMotion restore;

    auto& policy = Policy::instance();
    policy.setMode(Policy::Mode::Full);
    ASSERT_TRUE(zoom::apply(1.0));
    fluent::windowing::Window window;
    auto* button = new fluent::basicinput::Button(QStringLiteral("Focus"), &window);
    window.setContentWidget(button);
    window.resize(850, 610);
    window.show();
    window.activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&window));
    button->setFocus();
    ASSERT_TRUE(QTest::qWaitFor([&] { return button->hasFocus() && window.windowHandle()->isExposed(); }));
    QTest::qWait(30);

    const auto layers = [&] {
        QList<QWidget*> visible;
        for (auto* layer : window.findChildren<QWidget*>(QStringLiteral("fluentInterfaceZoomTransition"))) {
            if (layer->isVisible())
                visible.append(layer);
        }
        return visible;
    };
    ASSERT_TRUE(zoom::applyAnimated(1.10, &window));
    EXPECT_NEAR(zoom::appliedZoom(), 1.10, 0.001);
    EXPECT_TRUE(button->hasFocus());
    if (layers().isEmpty() && QGuiApplication::platformName() != QStringLiteral("cocoa"))
        GTEST_SKIP() << "The window system does not expose a raster frame.";
    ASSERT_EQ(layers().size(), 1);
    QPointer<QWidget> first = layers().first();
    EXPECT_TRUE(first->testAttribute(Qt::WA_TransparentForMouseEvents));
    EXPECT_EQ(first->focusPolicy(), Qt::NoFocus);
    QPointer<QVariantAnimation> animation = first->findChild<QVariantAnimation*>();
    ASSERT_TRUE(QTest::qWaitFor([&] { return animation && animation->state() == QAbstractAnimation::Running; }));
    animation->pause();
    const int fullDuration = animation->duration();
    EXPECT_EQ(fullDuration, 250);
    animation->setCurrentTime(fullDuration / 2);
    ASSERT_TRUE(zoom::applyAnimated(1.0));
    EXPECT_EQ(first.data(), layers().value(0));
    ASSERT_EQ(layers().size(), 1);
    EXPECT_EQ(animation->currentTime(), fullDuration / 2);
    animation->resume();
    EXPECT_TRUE(button->hasFocus());

    QList<int> committed;
    const auto commit = [&](int level) {
        committed.append(level);
        EXPECT_TRUE(zoom::applyAnimated(level / 100.0, &window));
    };
    for (int level : {110, 125, 150, 125, 110}) {
        zoom::queueLevel(&window, level, commit);
        EXPECT_EQ(zoom::requestedLevel(), level);
        EXPECT_DOUBLE_EQ(zoom::appliedZoom(), 1.0);
        EXPECT_EQ(layers().value(0), first.data());
    }
    EXPECT_TRUE(committed.isEmpty());
    ASSERT_TRUE(QTest::qWaitFor([&] { return !committed.isEmpty() && layers().isEmpty(); }));
    EXPECT_EQ(committed, QList<int>{110});
    EXPECT_DOUBLE_EQ(zoom::appliedZoom(), 1.10);
    zoom::queueLevel(&window, 125, commit);
    zoom::queueLevel(&window, 110, commit);
    ASSERT_TRUE(QTest::qWaitFor([&] { return layers().isEmpty(); }));
    EXPECT_EQ(committed, QList<int>{110});
    EXPECT_TRUE(button->hasFocus());

    // Keep delivering new commands faster than a layout. A trailing debounce
    // would leave the window at 110% until the input timer stops.
    // zh_CN: 持续输入快于重排速度的指令，尾部防抖会让窗口一直停在 110%。
    QTimer repeat;
    repeat.setInterval(20);
    int steps = 0;
    QObject::connect(&repeat, &QTimer::timeout, &window, [&] {
        const int levels[] = {125, 150, 175, 200};
        zoom::queueLevel(&window, levels[steps++ % 4], commit);
    });
    repeat.start();
    ASSERT_TRUE(QTest::qWaitFor([&] { return steps >= 6 && committed.size() >= 3; }, 2000));
    repeat.stop();
    EXPECT_GT(zoom::appliedZoom(), 1.10);
    zoom::queueLevel(&window, 100, commit);
    ASSERT_TRUE(QTest::qWaitFor([&] { return qFuzzyCompare(zoom::appliedZoom(), 1.0); }));
    EXPECT_EQ(zoom::requestedLevel(), 100);
    EXPECT_EQ(committed.last(), 100);
    EXPECT_TRUE(button->hasFocus());

    policy.setMode(Policy::Mode::Reduced);
    EXPECT_TRUE(layers().isEmpty());
    ASSERT_TRUE(zoom::applyAnimated(0.90));
    ASSERT_EQ(layers().size(), 1);
    auto* reduced = layers().first()->findChild<QVariantAnimation*>();
    ASSERT_NE(reduced, nullptr);
    EXPECT_EQ(reduced->duration(), policy.resolvedDuration(fullDuration));
    EXPECT_TRUE(QTest::qWaitFor([&] { return layers().isEmpty(); }));
    policy.setMode(Policy::Mode::Disabled);
    ASSERT_TRUE(zoom::applyAnimated(1.0));
    EXPECT_TRUE(layers().isEmpty());
    EXPECT_TRUE(button->hasFocus());
}

TEST_F(GalleryShellFrameworkTest, InterfaceZoomRescalesContentWithoutResizingNativeWindow)
{
    ASSERT_TRUE(fluent::gallery::platform::supportsLiveInterfaceZoom())
        << "The live zoom test lane requires matching Qt private headers.";

    auto& settings = GallerySettings::instance();
    const int savedPercent = settings.interfaceZoomPercent();
    settings.setInterfaceZoomPercent(fluent::interfacezoom::DefaultPercent);
    struct ZoomRestorer {
        int percent;
        ~ZoomRestorer()
        {
            fluent::gallery::platform::applyInterfaceZoom(1.0);
            GallerySettings::instance().setInterfaceZoomPercent(percent);
        }
    } restorer{savedPercent};

    GalleryWindow window;
    window.resize(1000, 700);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));
    EXPECT_EQ(window.minimumSize(), QSize(460, 500));

    auto* zoomIn = window.findChild<QAction*>(QStringLiteral("galleryZoomInAction"));
    auto* actualSize = window.findChild<QAction*>(QStringLiteral("galleryActualSizeAction"));
    ASSERT_NE(zoomIn, nullptr);
    ASSERT_NE(actualSize, nullptr);
    EXPECT_TRUE(zoomIn->shortcuts().contains(QKeySequence(Qt::CTRL | Qt::Key_Equal)));

    const qreal dpr = window.windowHandle()->devicePixelRatio();
    const QSize logical = window.size();
    const QSize device(qRound(logical.width() * dpr), qRound(logical.height() * dpr));

    zoomIn->trigger();
    EXPECT_EQ(settings.interfaceZoomPercent(), 110);
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.width() < logical.width(); }, 2000));
    EXPECT_NEAR(window.windowHandle()->devicePixelRatio(), dpr * 1.1, 0.001);
    const qreal zoomedDpr = window.windowHandle()->devicePixelRatio();
    EXPECT_NEAR(window.width() * zoomedDpr, device.width(), zoomedDpr);
    EXPECT_NEAR(window.height() * zoomedDpr, device.height(), zoomedDpr);
    // 460 x 500 native pixels at 110%: ceil(460 / 1.1) x ceil(500 / 1.1).
    EXPECT_EQ(window.minimumSize(), QSize(419, 455));

    // A zoom command opens the transient zoom bubble without taking focus or adding a title-bar chip.
    EXPECT_EQ(window.findChild<QWidget*>(QStringLiteral("GalleryTitleBar.ZoomButton")), nullptr);
    auto* bubble = window.findChild<fluent::dialogs_flyouts::Popup*>(QStringLiteral("galleryInterfaceZoomBubble"));
    ASSERT_NE(bubble, nullptr);
    EXPECT_TRUE(bubble->isOpen());
    EXPECT_FALSE(bubble->isAncestorOf(QApplication::focusWidget()));
    auto* level = bubble->findChild<fluent::textfields::Label*>(QStringLiteral("galleryZoomLevelLabel"));
    auto* zoomInButton = bubble->findChild<Button*>(QStringLiteral("galleryZoomInButton"));
    auto* reset = bubble->findChild<Button*>(QStringLiteral("galleryZoomResetButton"));
    ASSERT_NE(level, nullptr);
    ASSERT_NE(zoomInButton, nullptr);
    ASSERT_NE(reset, nullptr);
    EXPECT_EQ(level->text(), QStringLiteral("110%"));
    EXPECT_TRUE(reset->isEnabled());
    EXPECT_TRUE(bubble->findChild<QWidget*>(QStringLiteral("galleryZoomRestartHint"))->isHidden());
    // The visible card sits below the title bar at the trailing edge.
    const QSize card = ::fluent::overlay::visibleCardSize(bubble->size());
    const QPoint cardTopLeft = bubble->mapTo(&window,
        QPoint(bubble->contentsMargins().left(), bubble->contentsMargins().top()));
    EXPECT_EQ(cardTopLeft.y(), fluent::gallery::metrics::TitleBar::Height + 4);
    EXPECT_EQ(cardTopLeft.x() + card.width(), window.width() - 12);

    zoomInButton->click();
    EXPECT_EQ(settings.interfaceZoomPercent(), 125);
    EXPECT_EQ(level->text(), QStringLiteral("125%"));
    reset->click();
    EXPECT_EQ(settings.interfaceZoomPercent(), 100);
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.size() == logical; }, 2000));
    EXPECT_NEAR(window.windowHandle()->devicePixelRatio(), dpr, 0.001);
    EXPECT_EQ(window.minimumSize(), QSize(460, 500));
    EXPECT_EQ(level->text(), QStringLiteral("100%"));
    EXPECT_FALSE(reset->isEnabled());

    actualSize->trigger();
    EXPECT_EQ(settings.interfaceZoomPercent(), 100);
    EXPECT_TRUE(bubble->isOpen());
    // The bubble closes on its own once zooming stops.
    ASSERT_TRUE(QTest::qWaitFor([&] { return !bubble->isOpen(); }, 5000));
}

TEST_F(GalleryShellFrameworkTest, InterfaceZoomPreservesMaximizedPlacementAfterRecreation)
{
    ASSERT_TRUE(fluent::gallery::platform::supportsLiveInterfaceZoom())
        << "The live zoom test lane requires matching Qt private headers.";

    GalleryZoomPlacementRestorer restore;
    auto& settings = GallerySettings::instance();
    settings.setInterfaceZoomPercent(100);
    ASSERT_TRUE(fluent::gallery::platform::applyInterfaceZoom(1.0));
    settings.setMotionMode(GallerySettings::MotionMode::Disabled);

    QRect normalGeometry;
    qreal originalDpr = 1.0;
    QPoint screenOrigin;
    {
        GalleryWindow window;
        GalleryWindowPlacement placement(&window, &settings);
        const QRect available = window.screen()->availableGeometry();
        window.setGeometry(
            QRect(available.topLeft() + QPoint(30, 30), QSize(800, 600).boundedTo(available.size() - QSize(60, 60))));
        window.show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
        ASSERT_TRUE(
            QTest::qWaitFor([&] { return !window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")); }, 5000));
        normalGeometry = window.geometry();
        originalDpr = window.windowHandle()->devicePixelRatio();
        screenOrigin = window.screen()->geometry().topLeft();

        // Maximize before the placement save timer fires: the last normal size must already be known.
        window.showMaximized();
        ASSERT_TRUE(QTest::qWaitFor([&] { return window.isMaximized(); }, 2000));
        for (int percent : {200, 67, 150, 100, 200}) {
            SCOPED_TRACE(percent);
            settings.setInterfaceZoomPercent(percent);
            placement.saveNow();
            const QRect saved = settings.windowNormalGeometry();
            const qreal ratio = percent / 100.0;
            EXPECT_NEAR(saved.width() * ratio, normalGeometry.width(), 1.0);
            EXPECT_NEAR(saved.height() * ratio, normalGeometry.height(), 1.0);
            EXPECT_NEAR((saved.x() - screenOrigin.x()) * ratio, normalGeometry.x() - screenOrigin.x(), 1.0);
            EXPECT_NEAR((saved.y() - screenOrigin.y()) * ratio, normalGeometry.y() - screenOrigin.y(), 1.0);
            EXPECT_TRUE(settings.windowMaximized());
        }
    }

    // Recreate from saved placement at the new process scale, then restore the normal window.
    GalleryWindow reopened;
    GalleryWindowPlacement placement(&reopened, &settings);
    ASSERT_TRUE(placement.restore());
    // The first frame must already be maximized rather than flashing the normal size.
    struct FirstShowState final : QObject {
        Qt::WindowStates state;
        bool seen = false;
        bool eventFilter(QObject* watched, QEvent* event) override
        {
            if (event->type() == QEvent::Show && !seen) {
                seen = true;
                state = static_cast<QWidget*>(watched)->windowState();
            }
            return false;
        }
    } firstShow;
    reopened.installEventFilter(&firstShow);
    fluent::gallery::platform::showTopLevelWindow(&reopened, reopened.geometry(), true);
    reopened.removeEventFilter(&firstShow);
    ASSERT_TRUE(firstShow.seen);
    EXPECT_TRUE(firstShow.state.testFlag(Qt::WindowMaximized));
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&reopened));
    ASSERT_TRUE(QTest::qWaitFor([&] { return reopened.isMaximized(); }, 2000));
    reopened.showNormal();
    EXPECT_TRUE(QTest::qWaitFor(
        [&] {
            return !reopened.isMaximized() && qAbs(reopened.width() - normalGeometry.width() / 2.0) <= 1.0
                && qAbs(reopened.height() - normalGeometry.height() / 2.0) <= 1.0;
        },
        2000));
    const qreal newDpr = reopened.windowHandle()->devicePixelRatio();
    EXPECT_NEAR(reopened.width() * newDpr, normalGeometry.width() * originalDpr, newDpr);
    EXPECT_NEAR(reopened.height() * newDpr, normalGeometry.height() * originalDpr, newDpr);

    // A subsequent normal resize becomes the next restore target rather than retaining the old cache.
    reopened.resize(reopened.size() + QSize(20, 10));
    const QSize resized = reopened.size();
    reopened.showMaximized();
    settings.setInterfaceZoomPercent(100);
    placement.saveNow();
    EXPECT_NEAR(settings.windowNormalGeometry().width(), resized.width() * 2.0, 1.0);
    EXPECT_NEAR(settings.windowNormalGeometry().height(), resized.height() * 2.0, 1.0);
}

TEST_F(GalleryShellFrameworkTest, InterfaceZoomPreservesPlacementWhileMinimizedOrFullScreen)
{
    ASSERT_TRUE(fluent::gallery::platform::supportsLiveInterfaceZoom())
        << "The live zoom test lane requires matching Qt private headers.";

    auto& settings = GallerySettings::instance();
    settings.setMotionMode(GallerySettings::MotionMode::Disabled);
    for (const auto state : {Qt::WindowMinimized, Qt::WindowFullScreen}) {
        SCOPED_TRACE(static_cast<int>(state));
        GalleryZoomPlacementRestorer restore;
        settings.setInterfaceZoomPercent(100);
        ASSERT_TRUE(fluent::gallery::platform::applyInterfaceZoom(1.0));
        GalleryWindow window;
        GalleryWindowPlacement placement(&window, &settings);
        window.resize(700, 600);
        window.show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
        const QSize normalSize = window.size();
        window.setWindowState(state);
        ASSERT_TRUE(QTest::qWaitFor([&] { return window.windowState().testFlag(state); }, 2000));
        settings.setInterfaceZoomPercent(200);
        placement.saveNow();
        EXPECT_EQ(settings.windowNormalGeometry().size(), normalSize / 2);
        placement.saveNow();
        EXPECT_EQ(settings.windowNormalGeometry().size(), normalSize / 2);
    }
}

TEST_F(GalleryShellFrameworkTest, WindowCommandsAreListedWithTheirShortcuts)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* palette = window.findChild<fluent::menus_toolbars::CommandPalette*>(QStringLiteral("galleryCommandPalette"));
    ASSERT_NE(palette, nullptr);
    QStringList listed;
    for (QAction* action : palette->commands())
        listed.append(action->objectName());
    for (const QString& name : {QStringLiteral("galleryToggleNavigationAction"), QStringLiteral("galleryBackAction"),
             QStringLiteral("gallerySearchAction"), QStringLiteral("galleryHomeAction"),
             QStringLiteral("gallerySettingsAction"), QStringLiteral("galleryKeyboardShortcutsAction")}) {
        EXPECT_TRUE(listed.contains(name)) << name.toStdString();
        auto* action = window.findChild<QAction*>(name);
        ASSERT_NE(action, nullptr) << name.toStdString();
        EXPECT_TRUE(window.actions().contains(action)) << name.toStdString();
    }
    if (fluent::gallery::platform::supportsInterfaceZoom()) {
        for (const QString& name : {QStringLiteral("galleryZoomInAction"), QStringLiteral("galleryZoomOutAction"),
                 QStringLiteral("galleryActualSizeAction")})
            EXPECT_TRUE(listed.contains(name)) << name.toStdString();
    }

    auto* back = window.findChild<QAction*>(QStringLiteral("galleryBackAction"));
    EXPECT_FALSE(back->isEnabled());
    EXPECT_FALSE(back->shortcuts().contains(QKeySequence(Qt::Key_Backspace)));
    EXPECT_TRUE(window.findChild<QAction*>(QStringLiteral("galleryToggleNavigationAction"))->isEnabled());
    EXPECT_TRUE(window.findChild<QAction*>(QStringLiteral("gallerySearchAction"))
            ->shortcuts()
            .contains(QKeySequence(Qt::CTRL | Qt::Key_K)));
    auto* settingsCommand = window.findChild<QAction*>(QStringLiteral("gallerySettingsAction"));
    EXPECT_EQ(settingsCommand->menuRole(), QAction::PreferencesRole);
    EXPECT_EQ(settingsCommand->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_Comma));

    if (compatibility::WindowChromeCompat::currentPlatform() == compatibility::WindowChromeCompat::Platform::MacOS) {
        QMenuBar* menuBar = nullptr;
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (widget->objectName() == QStringLiteral("galleryMenuBar"))
                menuBar = qobject_cast<QMenuBar*>(widget);
        }
        ASSERT_NE(menuBar, nullptr);
        QStringList titles;
        for (QAction* menu : menuBar->actions())
            titles.append(menu->text());
        EXPECT_EQ(titles, QStringList({QStringLiteral("View"), QStringLiteral("Go"), QStringLiteral("Help")}));
        auto* help = menuBar->findChild<QMenu*>(QStringLiteral("galleryMenuHelp"));
        ASSERT_NE(help, nullptr);
        EXPECT_TRUE(
            help->actions().contains(window.findChild<QAction*>(QStringLiteral("galleryKeyboardShortcutsAction"))));
    }

    window.findChild<QAction*>(QStringLiteral("gallerySearchAction"))->trigger();
    EXPECT_EQ(window.focusWidget(), window.findChild<QWidget*>(QStringLiteral("GalleryTitleBar.SearchBox")));

    window.findChild<QAction*>(QStringLiteral("galleryKeyboardShortcutsAction"))->trigger();
    EXPECT_TRUE(palette->isOpen());
    palette->close();
}

TEST_F(GalleryShellFrameworkTest, TitleBarForegroundTracksWindowActivationWithoutReflow)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    TitleBar* titleBar = window.titleBar();
    ASSERT_NE(titleBar, nullptr);
    auto* menuButton = vg::findRequiredChild<Button>(titleBar, QStringLiteral("GalleryTitleBar.MenuButton"));
    auto* appIcon = vg::findRequiredChild<QLabel>(titleBar, QStringLiteral("GalleryTitleBar.AppIcon"));
    auto* title = vg::findRequiredChild<QWidget>(titleBar, QStringLiteral("GalleryTitleBar.Title"));
    auto* searchBox = vg::findRequiredChild<AutoSuggestBox>(titleBar, QStringLiteral("GalleryTitleBar.SearchBox"));
    ASSERT_NE(menuButton, nullptr);
    ASSERT_NE(appIcon, nullptr);
    ASSERT_NE(title, nullptr);
    ASSERT_NE(searchBox, nullptr);

    QEvent activateEvent(QEvent::WindowActivate);
    QApplication::sendEvent(titleBar, &activateEvent);
    ASSERT_TRUE(QTest::qWaitFor([&] { return menuButton->graphicsEffect() == nullptr; }, 500));

    const QRect menuGeometry = menuButton->geometry();
    const QRect iconGeometry = appIcon->geometry();
    const QRect titleGeometry = title->geometry();
    const QRect searchGeometry = searchBox->geometry();

    QEvent deactivateEvent(QEvent::WindowDeactivate);
    QApplication::sendEvent(titleBar, &deactivateEvent);

    const QList<QWidget*> customChrome{menuButton, appIcon, title, searchBox};
    for (QWidget* widget : customChrome) {
        auto* effect = qobject_cast<QGraphicsOpacityEffect*>(widget->graphicsEffect());
        ASSERT_NE(effect, nullptr) << widget->objectName().toStdString();
        EXPECT_DOUBLE_EQ(effect->opacity(), 0.55) << widget->objectName().toStdString();
    }
    EXPECT_EQ(menuButton->geometry(), menuGeometry);
    EXPECT_EQ(appIcon->geometry(), iconGeometry);
    EXPECT_EQ(title->geometry(), titleGeometry);
    EXPECT_EQ(searchBox->geometry(), searchGeometry);

    QApplication::sendEvent(titleBar, &activateEvent);
    for (QWidget* widget : customChrome)
        EXPECT_EQ(widget->graphicsEffect(), nullptr) << widget->objectName().toStdString();
}

TEST_F(GalleryShellFrameworkTest, MenuButtonTogglesLeftCompactNavigationMode)
{
    GallerySettings::instance().setNavigationStyle(GallerySettings::NavigationStyle::Left);
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();

    auto* navigationView = window.findChild<NavigationView*>(QStringLiteral("galleryNavigationView"));
    ASSERT_NE(navigationView, nullptr);
    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);
    EXPECT_EQ(navigationView->expandedPaneWidth(), 260);
    EXPECT_EQ(navigationView->compactPaneWidth(), 48);
    EXPECT_EQ(navigationView->displayMode(), NavigationView::DisplayMode::Left);
    EXPECT_TRUE(navigationView->isAnimationEnabled());
    EXPECT_TRUE(navigationView->isPaneOpen());
    EXPECT_EQ(navigationView->chromeGeometry().width(), 260);

    auto* menuButton = vg::findRequiredChild<Button>(window.titleBar(), QStringLiteral("GalleryTitleBar.MenuButton"));
    ASSERT_NE(menuButton, nullptr);
    QTest::mouseClick(menuButton, Qt::LeftButton);
    QApplication::processEvents();

    EXPECT_EQ(navigationView->displayMode(), NavigationView::DisplayMode::Left);
    EXPECT_FALSE(navigationView->isPaneOpen());
    EXPECT_LT(navigationView->property("layoutTransitionProgress").toDouble(), 1.0);
    EXPECT_TRUE(mainPane->isCompact());
    EXPECT_TRUE(tree->property("galleryCompact").toBool());
    EXPECT_TRUE(tree->viewport()->property("galleryCompact").toBool());
    settleNavigationViewAnimation();
    EXPECT_EQ(navigationView->chromeGeometry().width(), navigationView->compactPaneWidth());
    EXPECT_EQ(navigationView->contentGeometry().left(), navigationView->compactPaneWidth());

    QTest::mouseClick(menuButton, Qt::LeftButton);
    QApplication::processEvents();

    EXPECT_EQ(navigationView->displayMode(), NavigationView::DisplayMode::Left);
    EXPECT_TRUE(navigationView->isPaneOpen());
    EXPECT_LT(navigationView->property("layoutTransitionProgress").toDouble(), 1.0);
    // Full labels are revealed only once the widen animation settles at full width (otherwise they
    // clip mid-slide). The exact moment of that reveal is animation-timing dependent, so we assert
    // only the settled end state — icon-only collapse is immediate (checked above), label reveal is
    // deferred to settle. zh_CN: 完整标签仅在加宽动画稳定到全宽后才显示（否则滑动中会被裁剪）。该揭示的具体
    // 时刻取决于动画时序，故只断言稳定后的最终状态——折叠为仅图标是立即的（上方已校验），标签揭示延迟到稳定。
    settleNavigationViewAnimation();
    EXPECT_FALSE(mainPane->isCompact());
    EXPECT_FALSE(tree->property("galleryCompact").toBool());
    EXPECT_FALSE(tree->viewport()->property("galleryCompact").toBool());
    EXPECT_EQ(navigationView->chromeGeometry().width(), navigationView->expandedPaneWidth());
    EXPECT_EQ(navigationView->contentGeometry().left(), navigationView->expandedPaneWidth());
}

TEST_F(GalleryShellFrameworkTest, AutoNavigationCollapsesWhenNarrowedAndReexpandsWhenWidened)
{
    GallerySettings::instance().setNavigationStyle(GallerySettings::NavigationStyle::Auto);
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();

    auto* navigationView = window.findChild<NavigationView*>(QStringLiteral("galleryNavigationView"));
    ASSERT_NE(navigationView, nullptr);
    using DisplayMode = NavigationView::DisplayMode;

    // Wide: Auto resolves to the expanded Left rail and the pane is presented inline-open.
    EXPECT_EQ(navigationView->effectiveDisplayMode(), DisplayMode::Left);
    EXPECT_TRUE(navigationView->isPaneOpen());

    // Narrowing past the compact threshold auto-collapses the pane — it must NOT be left open as a
    // stray flyout over the content (the bug this guards). zh_CN: 变窄越过紧凑阈值会自动收起窗格——
    // 不能把它作为残留浮层留在内容之上（此测试守护的 bug）。
    window.resize(520, 760);
    QApplication::processEvents();
    settleNavigationViewAnimation();
    EXPECT_NE(navigationView->effectiveDisplayMode(), DisplayMode::Left);
    EXPECT_FALSE(navigationView->isPaneOpen());

    // Widening back to the Left rail auto-expands it again, like WinUI.
    window.resize(1180, 760);
    QApplication::processEvents();
    settleNavigationViewAnimation();
    EXPECT_EQ(navigationView->effectiveDisplayMode(), DisplayMode::Left);
    EXPECT_TRUE(navigationView->isPaneOpen());
}

TEST_F(GalleryShellFrameworkTest, LeftCompactNavigationHidesHeadersAndInlineChildren)
{
    GallerySettings::instance().setNavigationStyle(GallerySettings::NavigationStyle::Left);
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    auto* navigationView = window.findChild<NavigationView*>(QStringLiteral("galleryNavigationView"));
    ASSERT_NE(navigationView, nullptr);
    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);
    auto* menuButton = vg::findRequiredChild<Button>(window.titleBar(), QStringLiteral("GalleryTitleBar.MenuButton"));
    ASSERT_NE(menuButton, nullptr);

    QTest::mouseClick(menuButton, Qt::LeftButton);
    settleNavigationViewAnimation();

    EXPECT_TRUE(mainPane->isCompact());
    QModelIndex controlsHeader;
    for (int row = 0; row < tree->model()->rowCount(); ++row) {
        const QModelIndex candidate = tree->model()->index(row, 0);
        if (candidate.data(Qt::DisplayRole).toString() == QStringLiteral("Controls")) {
            controlsHeader = candidate;
            break;
        }
    }
    ASSERT_TRUE(controlsHeader.isValid());
    EXPECT_TRUE(tree->visualRect(controlsHeader).isEmpty());

    const QModelIndex categoryIndex = mainPane->indexForRouteId(QStringLiteral("basic-input"));
    const QModelIndex childIndex = mainPane->indexForRouteId(QStringLiteral("button"));
    ASSERT_TRUE(categoryIndex.isValid());
    ASSERT_TRUE(childIndex.isValid());
    EXPECT_FALSE(tree->isExpanded(categoryIndex));
    EXPECT_FALSE(tree->visualRect(categoryIndex).isEmpty());
    EXPECT_TRUE(tree->visualRect(childIndex).isEmpty());
}

TEST_F(GalleryShellFrameworkTest, LeftCompactNavigationShowsFluentToolTips)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    QApplication::processEvents();

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);
    const QModelIndex homeIndex = mainPane->indexForRouteId(QStringLiteral("home"));
    ASSERT_TRUE(homeIndex.isValid());
    const QRect expandedRect = tree->visualRect(homeIndex);
    ASSERT_FALSE(expandedRect.isEmpty());

    QHelpEvent expandedHelp(QEvent::ToolTip, expandedRect.center(),
        tree->viewport()->mapToGlobal(expandedRect.center()));
    QApplication::sendEvent(tree->viewport(), &expandedHelp);
    EXPECT_EQ(mainPane->findChild<ToolTip*>(QStringLiteral("galleryCompactNavigationToolTip")), nullptr);

    auto* menuButton = vg::findRequiredChild<Button>(window.titleBar(), QStringLiteral("GalleryTitleBar.MenuButton"));
    ASSERT_NE(menuButton, nullptr);
    QTest::mouseClick(menuButton, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor(
        [mainPane] { return mainPane->isCompact() && mainPane->compactVisualProgress() >= 0.999; }, 1000));
    QApplication::processEvents();

    const QRect compactRect = tree->visualRect(homeIndex);
    ASSERT_FALSE(compactRect.isEmpty());
    QHelpEvent compactHelp(QEvent::ToolTip, compactRect.center(), tree->viewport()->mapToGlobal(compactRect.center()));
    QApplication::sendEvent(tree->viewport(), &compactHelp);

    // Showing is synchronous with the help event. Do not interleave unrelated native
    // Leave/Resize events before checking it; dismissal is exercised explicitly below.
    // zh_CN: 帮助事件同步显示提示；检查前不插入原生离开/调整大小事件，下面单独验证关闭。
    auto* toolTip = mainPane->findChild<ToolTip*>(QStringLiteral("galleryCompactNavigationToolTip"));
    ASSERT_NE(toolTip, nullptr);
    EXPECT_EQ(toolTip->text(), QStringLiteral("Home"));
    EXPECT_TRUE(toolTip->isVisible());

    const QRect rowGlobal(tree->viewport()->mapToGlobal(compactRect.topLeft()), compactRect.size());
    const QRect bubbleGlobal = toolTip->geometry().adjusted(toolTip->shadowMargin(), toolTip->shadowMargin(),
        -toolTip->shadowMargin(), -toolTip->shadowMargin());
    EXPECT_NEAR(bubbleGlobal.center().x(), rowGlobal.center().x(), 1);
    EXPECT_EQ(rowGlobal.top() - bubbleGlobal.bottom() - 1, 4);

    QEvent leaveEvent(QEvent::Leave);
    QApplication::sendEvent(tree->viewport(), &leaveEvent);
    EXPECT_TRUE(toolTip->parentWidget()->isVisible());
    ASSERT_TRUE(QTest::qWaitFor([&] { return !toolTip->isVisible(); }, 1000));
}

TEST_F(GalleryShellFrameworkTest, LeftCompactNavigationShowsChildrenInFlyout)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    auto* navigationView = window.findChild<NavigationView*>(QStringLiteral("galleryNavigationView"));
    ASSERT_NE(navigationView, nullptr);
    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);
    auto* menuButton = vg::findRequiredChild<Button>(window.titleBar(), QStringLiteral("GalleryTitleBar.MenuButton"));
    ASSERT_NE(menuButton, nullptr);

    QTest::mouseClick(menuButton, Qt::LeftButton);
    settleNavigationViewAnimation();

    const QModelIndex categoryIndex = mainPane->indexForRouteId(QStringLiteral("status-info"));
    ASSERT_TRUE(categoryIndex.isValid());
    tree->scrollTo(categoryIndex, QAbstractItemView::EnsureVisible);
    QApplication::processEvents();
    const QRect categoryRect = tree->visualRect(categoryIndex);
    ASSERT_FALSE(categoryRect.isEmpty());
    ASSERT_TRUE(tree->viewport()->rect().intersects(categoryRect));

    const QPoint categoryPoint(tree->viewport()->rect().center().x(), categoryRect.center().y());
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, categoryPoint);
    QApplication::processEvents();

    auto* flyout = window.findChild<Popup*>(QStringLiteral("galleryCompactNavigationFlyout"));
    ASSERT_NE(flyout, nullptr);
    QPointer<Popup> flyoutPointer(flyout);
    EXPECT_TRUE(flyout->isVisible());
    auto* anchor = mainPane->findChild<QWidget*>(QStringLiteral("galleryCompactNavigationFlyoutAnchor"));
    ASSERT_NE(anchor, nullptr);
    EXPECT_EQ(anchor->geometry().left(), 0);
    EXPECT_EQ(anchor->geometry().width(), navigationView->compactPaneWidth());
    const QRect anchorInWindow = mappedGeometry(anchor, &window);
    const QRect flyoutCard = fluent::overlay::visibleCardGeometry(flyout->geometry());
    EXPECT_GE(flyoutCard.top(), mappedGeometry(tree, &window).top());
    EXPECT_LT(flyoutCard.top(), anchorInWindow.center().y());
    EXPECT_EQ(flyout->findChild<QScrollArea*>(), nullptr);
    for (const QString& childRouteId : {QStringLiteral("info-badge"), QStringLiteral("info-bar"),
             QStringLiteral("progress-bar"), QStringLiteral("progress-ring"), QStringLiteral("shimmer"),
             QStringLiteral("toast"), QStringLiteral("tooltip")}) {
        auto* childRow = flyout->findChild<QWidget*>(
            QStringLiteral("galleryCompactNavigationFlyoutRow_%1").arg(childRouteId));
        ASSERT_NE(childRow, nullptr);
        EXPECT_TRUE(childRow->isVisibleTo(flyout));
    }
    auto* infoBadgeRow = flyout->findChild<QWidget*>(QStringLiteral("galleryCompactNavigationFlyoutRow_info-badge"));
    ASSERT_NE(infoBadgeRow, nullptr);
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("status-info"));

    QTest::mouseClick(infoBadgeRow, Qt::LeftButton, Qt::NoModifier, infoBadgeRow->rect().center());
    QApplication::processEvents();

    EXPECT_EQ(window.currentRouteId(), QStringLiteral("info-badge"));
    ASSERT_TRUE(QTest::qWaitFor([&] { return flyoutPointer.isNull() || !flyoutPointer->isVisible(); }, 1500));
}

TEST_F(GalleryShellFrameworkTest, NavigationEntriesExposeRequiredGroups)
{
    GalleryWindow window;
    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    auto* footerPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryFooterNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    ASSERT_NE(footerPane, nullptr);

    const QStringList titles = mainPane->visibleTitles();
    const QStringList expectedTitles{QStringLiteral("Home"), QStringLiteral("Controls"), QStringLiteral("Basic input"),
        QStringLiteral("Collections"), QStringLiteral("Date & time"), QStringLiteral("Dialogs & flyouts"),
        QStringLiteral("Layout"),
#ifdef FLUENT_QT_HAS_SPATIAL
        QStringLiteral("Spatial"),
#endif
        QStringLiteral("Menus & toolbars"), QStringLiteral("Navigation"), QStringLiteral("Scrolling"),
        QStringLiteral("Status & info"), QStringLiteral("Text fields"), QStringLiteral("Windowing")};
    EXPECT_TRUE(containsAll(titles, expectedTitles));
    EXPECT_TRUE(titles.contains(QStringLiteral("Foundation")));
    EXPECT_FALSE(titles.contains(QStringLiteral("Settings")));
    EXPECT_EQ(Typography::Icons::Message, QString::fromUtf16(u"\uE8BD"));

    const QStringList routeIds = mainPane->routeIds();
    const QStringList expectedRouteIds{QStringLiteral("all-controls"), QStringLiteral("basic-input"),
        QStringLiteral("collections"), QStringLiteral("date-time"), QStringLiteral("dialogs-flyouts"),
        QStringLiteral("layout"),
#ifdef FLUENT_QT_HAS_SPATIAL
        QStringLiteral("spatial"),
#endif
        QStringLiteral("menus-toolbars"), QStringLiteral("navigation"), QStringLiteral("scrolling"),
        QStringLiteral("status-info"), QStringLiteral("text-fields"), QStringLiteral("windowing")};
    EXPECT_TRUE(containsAll(routeIds, expectedRouteIds));
    EXPECT_TRUE(routeIds.contains(QStringLiteral("foundation")));
    EXPECT_FALSE(routeIds.contains(QStringLiteral("settings")));
    EXPECT_EQ(footerPane->routeIds(), QStringList{QStringLiteral("settings")});
}

TEST_F(GalleryShellFrameworkTest, MainNavigationRowsAreVisibleInPane)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);

    const QStringList visibleRouteIds{QStringLiteral("home"), QStringLiteral("all-controls"),
        QStringLiteral("basic-input")};
    for (const QString& routeId : visibleRouteIds) {
        EXPECT_TRUE(routeVisibleInTree(mainPane, routeId)) << routeId.toStdString();
    }

    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);
    tree->expand(mainPane->indexForRouteId(QStringLiteral("basic-input")));
    settleTreeAnimations();
    EXPECT_TRUE(routeVisibleInTree(mainPane, QStringLiteral("button")));
}

TEST_F(GalleryShellFrameworkTest, MainNavigationUsesWinUIGalleryRowMetrics)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);
    EXPECT_EQ(tree->indentation(), 0);
    EXPECT_FALSE(tree->isAnimated());

    const QModelIndex homeIndex = mainPane->indexForRouteId(QStringLiteral("home"));
    const QModelIndex categoryIndex = mainPane->indexForRouteId(QStringLiteral("basic-input"));
    ASSERT_TRUE(homeIndex.isValid());
    ASSERT_TRUE(categoryIndex.isValid());
    EXPECT_EQ(tree->visualRect(homeIndex).height(), 36);
    EXPECT_EQ(tree->visualRect(categoryIndex).height(), 36);

    tree->expand(categoryIndex);
    const QModelIndex childIndex = mainPane->indexForRouteId(QStringLiteral("button"));
    ASSERT_TRUE(childIndex.isValid());
    EXPECT_FALSE(tree->visualRect(childIndex).isEmpty());
    settleTreeAnimations();
    EXPECT_EQ(tree->visualRect(childIndex).height(), 36);
}

TEST_F(GalleryShellFrameworkTest, MainNavigationChildIndicatorAnchorsToTextColumn)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);
    tree->setIndicatorMotionAnimationEnabled(false);
    tree->setSelectionIndicatorVisible(true);

    const QModelIndex categoryIndex = mainPane->indexForRouteId(QStringLiteral("basic-input"));
    const QModelIndex childIndex = mainPane->indexForRouteId(QStringLiteral("button"));
    ASSERT_TRUE(categoryIndex.isValid());
    ASSERT_TRUE(childIndex.isValid());

    tree->expand(categoryIndex);
    settleTreeAnimations();

    tree->setSelectedItem(categoryIndex);
    QApplication::processEvents();
    const QRectF categoryIndicator = tree->selectedIndicatorRect(1.0);

    tree->setSelectedItem(childIndex);
    QApplication::processEvents();
    const QRectF childIndicator = tree->selectedIndicatorRect(1.0);

    EXPECT_FALSE(categoryIndicator.isEmpty());
    EXPECT_FALSE(childIndicator.isEmpty());
    EXPECT_GT(childIndicator.left(), categoryIndicator.left() + 24.0);
    EXPECT_NEAR(childIndicator.left(), tree->visualRect(childIndex).left() + 36.0, 0.01);
    EXPECT_NEAR(tree->visualRect(childIndex).left() + 47.0 - childIndicator.right(), 8.0, 0.01);
    EXPECT_NEAR(childIndicator.height(), 14.0, 0.01);
}

TEST_F(GalleryShellFrameworkTest, MainNavigationRowClickTogglesCategory)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);

    const QModelIndex categoryIndex = mainPane->indexForRouteId(QStringLiteral("basic-input"));
    ASSERT_TRUE(categoryIndex.isValid());
    ASSERT_FALSE(tree->isExpanded(categoryIndex));

    const QRect rowRect = tree->visualRect(categoryIndex);
    ASSERT_FALSE(rowRect.isEmpty());
    const QPoint rowPoint(rowRect.left() + 100, rowRect.center().y());
    QTest::mousePress(tree->viewport(), Qt::LeftButton, Qt::NoModifier, rowPoint);
    QApplication::processEvents();
    EXPECT_TRUE(tree->isExpanded(categoryIndex));
    QTest::mouseRelease(tree->viewport(), Qt::LeftButton, Qt::NoModifier, rowPoint);
    settleTreeAnimations();
    EXPECT_TRUE(tree->isExpanded(categoryIndex));

    const QRect expandedRowRect = tree->visualRect(categoryIndex);
    const QPoint expandedRowPoint(expandedRowRect.left() + 100, expandedRowRect.center().y());
    QTest::mousePress(tree->viewport(), Qt::LeftButton, Qt::NoModifier, expandedRowPoint);
    QApplication::processEvents();
    EXPECT_TRUE(tree->isExpanded(categoryIndex));
    QTest::mouseRelease(tree->viewport(), Qt::LeftButton, Qt::NoModifier, expandedRowPoint);
    settleTreeAnimations();
    EXPECT_FALSE(tree->isExpanded(categoryIndex));
}

TEST_F(GalleryShellFrameworkTest, FooterNavigationHasTopDivider)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();

    auto* footerPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryFooterNavigationPane"));
    ASSERT_NE(footerPane, nullptr);

    auto* divider = footerPane->findChild<QWidget*>(QStringLiteral("galleryFooterNavigationDivider"));
    ASSERT_NE(divider, nullptr);
    EXPECT_EQ(divider->height(), 1);
    EXPECT_TRUE(divider->isVisibleTo(footerPane));
    auto* nav = window.findChild<NavigationView*>(QStringLiteral("galleryNavigationView"));
    ASSERT_NE(nav, nullptr);
    nav->setAnimationEnabled(false);
    nav->setDisplayMode(NavigationView::DisplayMode::LeftCompact);
    nav->setPaneOpen(true);
    QApplication::processEvents();
    ASSERT_TRUE(footerPane->property("fluentNavPaneFloating").toBool());
    fluent::windowing::BackdropState state;
    state.surfaceMode = fluent::windowing::BackdropSurfaceMode::CompositedTransparent;
    window.setAttribute(Qt::WA_TranslucentBackground);
    fluent::windowing::publishWindowBackdropState(&window, state);

    QImage image(nav->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    nav->render(&painter, QPoint(), QRegion(), QWidget::DrawChildren);
    painter.end();
    const QPoint inset = divider->mapTo(nav, QPoint(4, 0));
    ASSERT_TRUE(image.rect().contains(inset));
    EXPECT_EQ(image.pixelColor(inset).alpha(), 255);
    EXPECT_EQ(image.pixelColor(inset), image.pixelColor(inset - QPoint(0, 2)));
}

TEST_F(GalleryShellFrameworkTest, MainNavigationScrollbarUsesInsetOverlay)
{
    GalleryWindow window;
    window.resize(1180, 500);
    window.show();
    QApplication::processEvents();

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);
    tree->expandAll();
    settleTreeAnimations();
    tree->refreshFluentScrollChrome();

    auto* scrollBar = tree->verticalFluentScrollBar();
    ASSERT_NE(scrollBar, nullptr);
    ASSERT_GT(tree->verticalScrollBar()->maximum(), tree->verticalScrollBar()->minimum());
    ASSERT_TRUE(scrollBar->isVisible());
    EXPECT_EQ(scrollBar->thickness(), 5);
    EXPECT_FALSE(tree->isHorizontalFluentScrollBarEnabled());
    ASSERT_NE(tree->horizontalFluentScrollBar(), nullptr);
    EXPECT_FALSE(tree->horizontalFluentScrollBar()->isVisible());

    const QRect barGeometry = scrollBar->geometry();
    EXPECT_GE(barGeometry.left(), tree->rect().left());
    EXPECT_LT(barGeometry.right(), tree->rect().right());
    const int edgeInset = ::Spacing::XSmall / 2;
    EXPECT_EQ(tree->rect().right() - barGeometry.right(), edgeInset);
    EXPECT_EQ(barGeometry.top() - tree->rect().top(), edgeInset);
    EXPECT_EQ(tree->rect().bottom() - barGeometry.bottom(), edgeInset);
}

TEST_F(GalleryShellFrameworkTest, NavigationAutoScrollDoesNotRevealPaneScrollbar)
{
    GalleryWindow window;
    window.resize(1180, 500);
    window.show();
    QApplication::processEvents();

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);
    tree->expandAll();
    settleTreeAnimations();
    tree->refreshFluentScrollChrome();

    auto* scrollBar = tree->verticalFluentScrollBar();
    ASSERT_NE(scrollBar, nullptr);
    ASSERT_GT(tree->verticalScrollBar()->maximum(), tree->verticalScrollBar()->minimum());
    const bool scrollBarSignalsBlocked = scrollBar->signalsBlocked();
    scrollBar->blockSignals(true);
    tree->verticalScrollBar()->setValue(tree->verticalScrollBar()->minimum());
    scrollBar->blockSignals(scrollBarSignalsBlocked);
    scrollBar->setOpacity(0.0);

    const int previousOffset = tree->verticalScrollBar()->value();
    ASSERT_TRUE(window.selectRoute(QStringLiteral("tooltip")));
    QApplication::processEvents();

    EXPECT_GT(tree->verticalScrollBar()->value(), previousOffset);
    EXPECT_DOUBLE_EQ(scrollBar->opacity(), 0.0);
}

TEST_F(GalleryShellFrameworkTest, CurrentContentScrollbarStaysAtRightEdgeAfterNavigationClick)
{
    GalleryWindow window;
    window.resize(1180, 500);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    clickNavigationRoute(mainPane, QStringLiteral("combobox"));
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            auto* current = window.currentContentPage();
            return current && current->routeId() == QStringLiteral("combobox");
        },
        10000));

    auto* page = window.currentContentPage();
    ASSERT_NE(page, nullptr);
    ASSERT_EQ(page->routeId(), QStringLiteral("combobox"));

    auto* scrollView = page->findChild<ScrollView*>(QStringLiteral("galleryContentScrollArea"));
    ASSERT_NE(scrollView, nullptr);
    auto* floatingBar = scrollView->viewport()->findChild<fluent::scrolling::ScrollBar*>(
        QStringLiteral("fluentScrollViewFloatingVerticalBar"));
    ASSERT_NE(floatingBar, nullptr);
    ASSERT_TRUE(floatingBar->isVisible());

    const QRect barGeometry = floatingBar->geometry();
    EXPECT_EQ(barGeometry.right(), scrollView->viewport()->rect().right());
    EXPECT_EQ(barGeometry.left(), qMax(0, scrollView->viewport()->width() - floatingBar->thickness()));
}

TEST_F(GalleryShellFrameworkTest, ComponentRoutesRetainParentCategories)
{
    GalleryNavigationViewModel model;

    struct ExpectedRoute {
        QString id;
        QString parentId;
    };

    const QVector<ExpectedRoute> expectedRoutes{{QStringLiteral("button"), QStringLiteral("basic-input")},
        {QStringLiteral("grid-view"), QStringLiteral("collections")},
        {QStringLiteral("date-picker"), QStringLiteral("date-time")},
        {QStringLiteral("flyout"), QStringLiteral("dialogs-flyouts")},
        {QStringLiteral("menu-bar"), QStringLiteral("menus-toolbars")},
        {QStringLiteral("navigation-view"), QStringLiteral("navigation")},
        {QStringLiteral("scroll-view"), QStringLiteral("scrolling")},
        {QStringLiteral("info-bar"), QStringLiteral("status-info")},
        {QStringLiteral("auto-suggest-box"), QStringLiteral("text-fields")},
        {QStringLiteral("title-bar"), QStringLiteral("windowing")}};

    for (const ExpectedRoute& expectedRoute : expectedRoutes) {
        const auto* item = model.itemById(expectedRoute.id);
        ASSERT_NE(item, nullptr) << expectedRoute.id.toStdString();
        EXPECT_EQ(item->kind, fluent::gallery::GalleryNavigationItem::Kind::ComponentRoute)
            << expectedRoute.id.toStdString();
        EXPECT_EQ(model.parentRouteId(expectedRoute.id), expectedRoute.parentId) << expectedRoute.id.toStdString();
    }

    const auto* settingsItem = model.itemById(QStringLiteral("settings"));
    ASSERT_NE(settingsItem, nullptr);
    EXPECT_EQ(settingsItem->kind, fluent::gallery::GalleryNavigationItem::Kind::FooterRoute);
    EXPECT_TRUE(model.parentRouteId(QStringLiteral("settings")).isEmpty());
}

TEST_F(GalleryShellFrameworkTest, PreparesOneHiddenShimmerBeforeColdNavigation)
{
    GalleryWindow window;

    auto* skeleton = window.findChild<GalleryPageSkeleton*>();
    ASSERT_NE(skeleton, nullptr);
    const QList<Shimmer*> shimmers = skeleton->findChildren<Shimmer*>();
    ASSERT_EQ(shimmers.size(), 1);
    EXPECT_FALSE(skeleton->isVisible());
    EXPECT_FALSE(shimmers.constFirst()->isAnimationRunning());
}

TEST_F(GalleryShellFrameworkTest, ColdRouteSelectionKeepsPreparedSkeletonOffClickPath)
{
    GalleryWindow window;
    auto* preparedSkeleton = window.findChild<GalleryPageSkeleton*>();
    ASSERT_NE(preparedSkeleton, nullptr);

    QElapsedTimer clickTimer;
    clickTimer.start();
    ASSERT_TRUE(window.selectRoute(QStringLiteral("tab-view")));
    const qint64 clickMs = clickTimer.elapsed();

    EXPECT_EQ(window.findChild<GalleryPageSkeleton*>(), preparedSkeleton);
    EXPECT_EQ(preparedSkeleton->findChildren<Shimmer*>().size(), 1);
    EXPECT_LT(clickMs, 100)
        << "Cold navigation should only swap in the prepared "
           "skeleton; page construction is deferred";
}

TEST_F(GalleryShellFrameworkTest, NavigationTimingCoversColdAndWarmTargetFirstPaint)
{
    GalleryNavigationViewModel model;
    StackContentHost host;
    host.resize(900, 700);
    GalleryContentPresenter presenter(&host, model);
    QSignalSpy presentedSpy(&presenter, &GalleryContentPresenter::navigationPresented);

    ASSERT_TRUE(presenter.presentRoute(QStringLiteral("home")));
    host.show();
    ASSERT_TRUE(QTest::qWaitFor([&] { return !presentedSpy.isEmpty(); }, 3000));
    presentedSpy.clear();

    ASSERT_TRUE(presenter.presentRoute(QStringLiteral("password-box")));
    ASSERT_TRUE(QTest::qWaitFor([&] { return !presentedSpy.isEmpty(); }, 5000));
    const QList<QVariant> coldTiming = presentedSpy.takeLast();
    ASSERT_EQ(coldTiming.size(), 5);
    EXPECT_EQ(coldTiming.at(0).toString(), QStringLiteral("password-box"));
    EXPECT_TRUE(coldTiming.at(1).toBool());
    EXPECT_GE(coldTiming.at(2).toLongLong(), 0);
    EXPECT_GE(coldTiming.at(3).toLongLong(), 0);
    EXPECT_GE(coldTiming.at(4).toLongLong(), coldTiming.at(2).toLongLong());

    ASSERT_TRUE(presenter.presentRoute(QStringLiteral("home")));
    ASSERT_TRUE(QTest::qWaitFor([&] { return !presentedSpy.isEmpty(); }, 3000));
    const QList<QVariant> warmTiming = presentedSpy.takeLast();
    ASSERT_EQ(warmTiming.size(), 5);
    EXPECT_EQ(warmTiming.at(0).toString(), QStringLiteral("home"));
    EXPECT_FALSE(warmTiming.at(1).toBool());
    EXPECT_EQ(warmTiming.at(2).toLongLong(), 0);
    EXPECT_GE(warmTiming.at(3).toLongLong(), 0);
    EXPECT_GE(warmTiming.at(4).toLongLong(), warmTiming.at(3).toLongLong());
}

TEST_F(GalleryShellFrameworkTest, DesktopRecyclesPassiveDemosAndPreservesInputAndEditors)
{
    GalleryNavigationViewModel model;
    StackContentHost host;
    host.resize(900, 700);
    host.show();
    GalleryContentPresenter presenter(&host, model);
    auto navigate = [&](const char* id) {
        const auto route = QString::fromLatin1(id);
        return presenter.presentRoute(route)
            && QTest::qWaitFor(
                [&] {
                    auto* page = qobject_cast<GalleryContentPage*>(presenter.currentPage());
                    return page && page->routeId() == route;
                },
                5000);
    };
    ASSERT_TRUE(navigate("button"));
    QPointer<QWidget> oldest = presenter.currentPage();
    ASSERT_TRUE(navigate("checkbox"));
    QPointer<QWidget> interacted = presenter.currentPage();
    auto* toggle = interacted->findChild<QWidget*>(QStringLiteral("galleryComponentPageThemeButton"));
    ASSERT_TRUE(toggle);
    QTest::mouseClick(toggle, Qt::LeftButton);
    const auto theme = toggle->property("gallerySampleTheme");
    ASSERT_TRUE(theme.isValid());
    ASSERT_TRUE(navigate("line-edit"));
    QPointer<QWidget> editor = presenter.currentPage();
    for (const auto* id : {"slider", "rating-control", "toggle-button", "toggle-switch", "compound-button",
             "radio-button", "card", "divider", "expander", "progress-ring", "progress-bar", "info-badge"})
        ASSERT_TRUE(navigate(id)) << id;
    EXPECT_TRUE(oldest.isNull());
    ASSERT_TRUE(interacted);
    ASSERT_TRUE(editor);
    EXPECT_EQ(host.count(), 15); // 12 untouched demos, two protected pages, one skeleton.
    ASSERT_TRUE(navigate("checkbox"));
    EXPECT_EQ(presenter.currentPage(), interacted.data());
    EXPECT_EQ(toggle->property("gallerySampleTheme"), theme);
    ASSERT_TRUE(navigate("line-edit"));
    EXPECT_EQ(presenter.currentPage(), editor.data());
    ASSERT_TRUE(navigate("button"));
    EXPECT_EQ(host.count(), 15);
}

TEST_F(GalleryShellFrameworkTest, BoundedRouteCacheEvictsLeastRecentlyUsedPage)
{
    GalleryNavigationViewModel model;
    StackContentHost host;
    host.resize(900, 700);
    host.show();
    GalleryContentPresenter presenter(&host, model, nullptr, 2);
    QSignalSpy presentedSpy(&presenter, &GalleryContentPresenter::navigationPresented);

    auto navigate = [&](const QString& routeId) -> QList<QVariant> {
        presentedSpy.clear();
        EXPECT_TRUE(presenter.presentRoute(routeId));
        QElapsedTimer waitTimer;
        waitTimer.start();
        while (presentedSpy.isEmpty() && waitTimer.elapsed() < 5000) {
            QApplication::processEvents();
            QTest::qWait(10);
        }
        EXPECT_FALSE(presentedSpy.isEmpty());
        return presentedSpy.isEmpty() ? QList<QVariant>() : presentedSpy.takeLast();
    };

    ASSERT_FALSE(navigate(QStringLiteral("home")).isEmpty());
    ASSERT_FALSE(navigate(QStringLiteral("password-box")).isEmpty());
    ASSERT_FALSE(navigate(QStringLiteral("checkbox")).isEmpty());

    // Two route pages plus the one reusable skeleton remain resident.
    // zh_CN: 常驻两个路由页和一个复用骨架页。
    EXPECT_LE(host.count(), 3);

    const QList<QVariant> revisitedHome = navigate(QStringLiteral("home"));
    ASSERT_EQ(revisitedHome.size(), 5);
    EXPECT_EQ(revisitedHome.at(0).toString(), QStringLiteral("home"));
    EXPECT_TRUE(revisitedHome.at(1).toBool()) << "The least-recently-used Home page should be rebuilt after eviction";
}

TEST_F(GalleryShellFrameworkTest, StartupKeepsFeaturedComponentsColdUntilRequested)
{
    GalleryWindow window;
    window.show();
    ASSERT_TRUE(
        QTest::qWaitFor([&] { return !window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")); }, 10000));
    EXPECT_TRUE(window.findChildren<fluent::gallery::GalleryComponentPage*>().isEmpty());
    ASSERT_TRUE(window.selectRoute(QStringLiteral("tab-view")));
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            const auto* page = qobject_cast<fluent::gallery::GalleryComponentPage*>(window.currentContentPage());
            return page && page->routeId() == QStringLiteral("tab-view") && !page->hasPendingSamples();
        },
        10000));
    auto* page = window.currentContentPage();
    ASSERT_NE(page, nullptr);
    EXPECT_EQ(page->routeId(), QStringLiteral("tab-view"));
}

TEST_F(GalleryShellFrameworkTest, SelectRouteSwitchesContentPages)
{
    GalleryWindow window;
    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    auto* footerPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryFooterNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    ASSERT_NE(footerPane, nullptr);
    // Home is a concrete documentation page.
    ASSERT_NE(window.currentContentPage(), nullptr);

    // Every catalog route resolves to a concrete documentation page.
    // zh_CN: 每个目录路由都解析为真实的文档页面。
    ASSERT_TRUE(window.selectRoute(QStringLiteral("checkbox")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("checkbox"));
    EXPECT_EQ(mainPane->selectedRouteId(), QStringLiteral("checkbox"));
    EXPECT_EQ(footerPane->selectedRouteId(), QStringLiteral("checkbox"));
    GalleryContentPage* checkboxPage = nullptr;
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            return (checkboxPage = window.currentContentPage())
                && checkboxPage->routeId() == QStringLiteral("checkbox");
        },
        2000));
    EXPECT_EQ(checkboxPage->routeId(), QStringLiteral("checkbox"));
    EXPECT_EQ(checkboxPage->title(), QStringLiteral("CheckBox"));

    ASSERT_TRUE(window.selectRoute(QStringLiteral("combobox")));
    GalleryContentPage* comboboxPage = nullptr;
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            return (comboboxPage = window.currentContentPage())
                && comboboxPage->routeId() == QStringLiteral("combobox");
        },
        2000));
    EXPECT_EQ(comboboxPage->routeId(), QStringLiteral("combobox"));

    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("button"));
    GalleryContentPage* buttonPage = nullptr;
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return (buttonPage = window.currentContentPage()) && buttonPage->routeId() == QStringLiteral("button"); },
        2000));
    EXPECT_EQ(buttonPage->routeId(), QStringLiteral("button"));

    EXPECT_FALSE(window.selectRoute(QStringLiteral("missing-route")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("button"));
}

TEST_F(GalleryShellFrameworkTest, SearchBoxNavigatesToMatchingRoute)
{
    auto& settings = GallerySettings::instance();
    GallerySettingsRestorer restore(settings);
    settings.setIntroCompleted(true);
    GalleryWindow window;

    // Exact (case-insensitive) title match wins.
    EXPECT_TRUE(window.navigateToSearchResult(QStringLiteral("checkbox")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("checkbox"));

    // Partial matches fall back to the first containing title.
    EXPECT_TRUE(window.navigateToSearchResult(QStringLiteral("Progress")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("progress-bar"));

    // Category titles navigate too; unknown text changes nothing.
    EXPECT_TRUE(window.navigateToSearchResult(QStringLiteral("Date & time")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("date-time"));
    EXPECT_TRUE(window.navigateToSearchResult(QStringLiteral("FontIcon")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("font-icon"));
    EXPECT_TRUE(window.navigateToSearchResult(QStringLiteral("Accordion")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("accordion"));
    EXPECT_TRUE(window.navigateToSearchResult(QStringLiteral("Avatar")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("avatar"));
    EXPECT_TRUE(window.navigateToSearchResult(QStringLiteral("CompoundButton")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("compound-button"));
    EXPECT_TRUE(window.navigateToSearchResult(QStringLiteral("Toast")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("toast"));
    EXPECT_FALSE(window.navigateToSearchResult(QStringLiteral("no-such-control")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("toast"));

    // The synchronous helper does not construct the cold example index.
    EXPECT_FALSE(window.navigateToSearchResult(QStringLiteral("project directory")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("toast"));

    // The title-bar search box answers asynchronously with one ranked page at a time.
    auto* searchBox = window.findChild<AutoSuggestBox*>(QStringLiteral("GalleryTitleBar.SearchBox"));
    ASSERT_NE(searchBox, nullptr);
    EXPECT_TRUE(searchBox->isAsyncSuggestionsEnabled());
    QAbstractItemModel* results = searchBox->suggestionModel();
    ASSERT_NE(results, nullptr);
    const auto rowText = [results](int row) { return results->index(row, 0).data(Qt::DisplayRole).toString(); };
    const auto rowRoute = [results](int row) { return results->index(row, 0).data(Qt::UserRole).toString(); };
    const auto searchFor = [&](const QString& query) {
        if (!tests::support::showAndFocusWidget(searchBox))
            return false;
        searchBox->clear();
        QTest::keyClicks(searchBox, query);
        EXPECT_NE(searchBox->loadState(), AutoSuggestBox::LoadState::Ready) << "Typing must not answer synchronously";
        return QTest::qWaitFor([&] { return searchBox->loadState() == AutoSuggestBox::LoadState::Ready; }, 5000);
    };

    ASSERT_TRUE(showInteractiveGallery(window));
    ASSERT_TRUE(searchBox->isVisible());
    ASSERT_TRUE(searchFor(QStringLiteral("progress")));
    ASSERT_GE(results->rowCount(), 2);
    EXPECT_EQ(rowText(0), QStringLiteral("ProgressBar"));
    EXPECT_EQ(rowRoute(0), QStringLiteral("progress-bar"));
    EXPECT_EQ(rowText(1), QStringLiteral("ProgressRing"));
    for (int row = 0; row < results->rowCount(); ++row)
        EXPECT_NE(rowRoute(row), QStringLiteral("checkbox"));

    // Arrow keys only preview a row; submitting it navigates by the row's route id.
    const QString routeBeforePreview = window.currentRouteId();
    QTest::keyClick(searchBox, Qt::Key_Down);
    QApplication::processEvents();
    EXPECT_EQ(window.currentRouteId(), routeBeforePreview);
    QTest::keyClick(searchBox, Qt::Key_Return);
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.currentRouteId() == QStringLiteral("progress-bar"); }, 2000));

    // Example rows name their page and carry that page's route.
    ASSERT_TRUE(searchFor(QStringLiteral("project directory")));
    ASSERT_GE(results->rowCount(), 1);
    EXPECT_EQ(rowText(0), QStringLiteral("Search a project directory · AutoSuggestBox"));
    EXPECT_EQ(rowRoute(0), QStringLiteral("auto-suggest-box"));
    EXPECT_TRUE(window.navigateToSearchResult(QStringLiteral("project directory")));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("auto-suggest-box"));

    // Broad queries page their results through the list's load-more action.
    ASSERT_TRUE(searchFor(QStringLiteral("button")));
    EXPECT_EQ(results->rowCount(), 8);
    EXPECT_TRUE(searchBox->hasMoreSuggestions());
    EXPECT_EQ(rowText(0), QStringLiteral("Button"));
    for (int row = 0; row < results->rowCount(); ++row)
        EXPECT_FALSE(rowText(row).contains(QStringLiteral(" · ")))
            << "Controls lead examples: " << rowText(row).toStdString();
    const QString firstPageLast = rowText(7);
    searchBox->loadMoreSuggestions();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return searchBox->loadState() == AutoSuggestBox::LoadState::Ready && results->rowCount() > 8; }, 5000));
    EXPECT_EQ(rowText(0), QStringLiteral("Button"));
    EXPECT_EQ(rowText(7), firstPageLast) << "A further page appends rather than replacing";

    ASSERT_TRUE(searchFor(QStringLiteral("zzzz no such control")));
    EXPECT_EQ(results->rowCount(), 0);
    EXPECT_FALSE(searchBox->hasMoreSuggestions());
    EXPECT_EQ(searchBox->emptyText(), QStringLiteral("No matches"));
}

TEST(GallerySearchServiceTest, AnswersLaterIndexesExamplesInBatchesAndPages)
{
    using fluent::gallery::GallerySearchService;
    using fluent::gallery::search::Entry;
    QVector<Entry> routes;
    for (int index = 0; index < 10; ++index)
        routes.append({QStringLiteral("route-%1").arg(index), QStringLiteral("Widget %1").arg(index), QString()});
    int loads = 0;
    GallerySearchService service(routes, [&loads](const Entry& route) {
        ++loads;
        return QVector<Entry>{{route.routeId, QStringLiteral("Sample for %1").arg(route.title), route.title}};
    });
    EXPECT_EQ(loads, 0) << "Examples are indexed only after the first request";
    EXPECT_FALSE(service.isIndexComplete());

    struct Reply {
        quint64 token = 0;
        int offset = 0;
        QVector<Entry> page;
        bool hasMore = false;
    };
    QVector<Reply> replies;
    QObject::connect(&service, &GallerySearchService::resultsReady,
        [&replies](quint64 token, int offset, const QVector<Entry>& page, bool hasMore) {
            replies.append({token, offset, page, hasMore});
        });

    service.requestResults(1, QStringLiteral("widget"), 0, 4);
    service.requestResults(2, QStringLiteral("sample"), 0, 4);
    service.cancelRequest(2);
    EXPECT_TRUE(replies.isEmpty()) << "Replies never arrive synchronously";
    QCoreApplication::processEvents();
    EXPECT_GT(loads, 0);
    EXPECT_LT(loads, routes.size()) << "One turn indexes a single batch";
    EXPECT_TRUE(replies.isEmpty()) << "Requests wait for the complete index";
    ASSERT_TRUE(QTest::qWaitFor([&] { return !replies.isEmpty(); }, 2000));
    EXPECT_TRUE(service.isIndexComplete());
    EXPECT_EQ(loads, routes.size());
    ASSERT_EQ(replies.size(), 1) << "A canceled request is not answered";
    EXPECT_EQ(replies.first().token, 1u);
    ASSERT_EQ(replies.first().page.size(), 4);
    EXPECT_TRUE(replies.first().hasMore);
    EXPECT_EQ(replies.first().page.first().title, QStringLiteral("Widget 0"));
    EXPECT_FALSE(replies.first().page.first().isExample()) << "Routes rank ahead of examples";

    service.requestResults(3, QStringLiteral("widget"), 16, 8);
    ASSERT_TRUE(QTest::qWaitFor([&] { return replies.size() == 2; }, 2000));
    EXPECT_EQ(replies.last().offset, 16);
    EXPECT_EQ(replies.last().page.size(), 4);
    EXPECT_FALSE(replies.last().hasMore);
    for (const Entry& entry : replies.last().page)
        EXPECT_TRUE(entry.isExample());

    const QVector<Entry> ranked = service.rankedResults(QStringLiteral("widget 3"));
    ASSERT_FALSE(ranked.isEmpty());
    EXPECT_EQ(ranked.first().routeId, QStringLiteral("route-3"));
    EXPECT_FALSE(ranked.first().isExample());
    EXPECT_TRUE(service.rankedResults(QStringLiteral("   ")).isEmpty());
}

TEST(GallerySearchServiceTest, Contract_ColdLookupAndCancellationDoNotBuildExamples)
{
    using fluent::gallery::GallerySearchService;
    using fluent::gallery::search::Entry;
    QVector<Entry> routes;
    for (int index = 0; index < 12; ++index)
        routes.append({QString::number(index), QStringLiteral("Widget %1").arg(index), {}});
    int loads = 0;
    GallerySearchService service(routes, [&loads](const Entry& route) {
        ++loads;
        return QVector<Entry>{{route.routeId, QStringLiteral("Example"), route.title}};
    });
    const auto known = service.rankedResults(QStringLiteral("Widget 3"));
    ASSERT_FALSE(known.isEmpty());
    EXPECT_EQ(known.first().routeId, QStringLiteral("3"));
    EXPECT_TRUE(service.rankedResults(QStringLiteral("Example")).isEmpty());
    EXPECT_EQ(loads, 0) << "Synchronous lookup must not finish the example index";
    EXPECT_FALSE(service.isIndexComplete());

    service.requestResults(1, QStringLiteral("Example"), 0, 8);
    service.cancelRequest(1);
    QCoreApplication::processEvents();
    EXPECT_EQ(loads, 0) << "Canceling the last request must stop scheduled indexing";
}

TEST(GallerySearchServiceTest, Contract_SlowRouteYieldsBeforeTheNextRoute)
{
    using fluent::gallery::GallerySearchService;
    using fluent::gallery::search::Entry;
    QVector<Entry> routes;
    for (int index = 0; index < 12; ++index)
        routes.append({QString::number(index), QStringLiteral("Widget %1").arg(index), {}});
    int loads = 0;
    GallerySearchService service(routes, [&loads](const Entry&) {
        ++loads;
        QTest::qSleep(8);
        return QVector<Entry>{};
    });
    service.requestResults(1, QStringLiteral("Widget"), 0, 8);
    QCoreApplication::processEvents();
    EXPECT_EQ(loads, 1) << "A slow route must exhaust the time slice rather than loading four routes";
    service.cancelRequest(1);
    QTest::qWait(10);
    EXPECT_EQ(loads, 1);
}

TEST(GallerySearchServiceTest, Contract_ReplyCallbacksCanCancelReplaceAndDestroy)
{
    using fluent::gallery::GallerySearchService;
    using fluent::gallery::search::Entry;
    const QVector<Entry> routes{{QStringLiteral("widget"), QStringLiteral("Widget"), {}}};
    GallerySearchService service(routes, {});
    QVector<quint64> replies;
    QObject::connect(&service, &GallerySearchService::resultsReady, &service,
        [&](quint64 token, int, const QVector<Entry>&, bool) {
            replies.append(token);
            if (token == 1) {
                service.cancelRequest(2);
                service.requestResults(2, QStringLiteral("Widget"), 0, 1);
            }
        });
    service.requestResults(1, QStringLiteral("Widget"), 0, 1);
    service.requestResults(2, QStringLiteral("Widget"), 0, 1);
    QCoreApplication::processEvents();
    EXPECT_EQ(replies, (QVector<quint64>{1})) << "A replacement request must wait for its own event-loop turn";
    ASSERT_TRUE(QTest::qWaitFor([&] { return replies.size() == 2; }, 1000));
    EXPECT_EQ(replies, (QVector<quint64>{1, 2}));

    QPointer<GallerySearchService> transient = new GallerySearchService(routes, {});
    int transientReplies = 0;
    QObject::connect(transient, &GallerySearchService::resultsReady, &service, [&]() {
        ++transientReplies;
        delete transient.data();
    });
    transient->requestResults(1, QStringLiteral("Widget"), 0, 1);
    transient->requestResults(2, QStringLiteral("Widget"), 0, 1);
    ASSERT_TRUE(QTest::qWaitFor([&] { return transient.isNull(); }, 1000));
    EXPECT_EQ(transientReplies, 1);

    QPointer<GallerySearchService> loaderOwned;
    loaderOwned = new GallerySearchService(routes, [&](const Entry&) {
        delete loaderOwned.data();
        return QVector<Entry>{};
    });
    loaderOwned->requestResults(1, QStringLiteral("Widget"), 0, 1);
    ASSERT_TRUE(QTest::qWaitFor([&] { return loaderOwned.isNull(); }, 1000));
}

TEST_F(GalleryShellFrameworkTest, Contract_ColdSearchSubmissionIsDeferredAndCancelable)
{
    using fluent::gallery::GallerySearchService;
    using fluent::gallery::GalleryTitleBarController;
    using fluent::gallery::search::Entry;
    fluent::windowing::Window host;
    host.resize(1180, 760);
    QVector<Entry> routes;
    for (int index = 0; index < 20; ++index)
        routes.append({QStringLiteral("route-%1").arg(index), QStringLiteral("Widget %1").arg(index), {}});
    int loads = 0;
    GallerySearchService search(routes, [&loads](const Entry& route) {
        ++loads;
        return QVector<Entry>{{route.routeId, QStringLiteral("Example %1").arg(route.routeId), route.title}};
    });
    QStringList navigation;
    GalleryTitleBarController::Callbacks callbacks;
    callbacks.onSearchResultChosen = [&](const QString& route) { navigation.append(route); };
    GalleryTitleBarController controller(host.titleBar(), &search, callbacks, &host);
    host.show();
    host.activateWindow();
    auto* box = host.findChild<AutoSuggestBox*>(QStringLiteral("GalleryTitleBar.SearchBox"));
    ASSERT_NE(box, nullptr);
    box->setFocus();
    QApplication::processEvents();

    // Routes are complete already, so submitting one needs no sample construction.
    box->setText(QStringLiteral("Widget 3"));
    QTest::keyClick(box, Qt::Key_Return);
    EXPECT_EQ(navigation, (QStringList{QStringLiteral("route-3")}));
    EXPECT_EQ(loads, 0);
    navigation.clear();

    box->setText(QStringLiteral("Example route-4"));
    QTest::keyClick(box, Qt::Key_Return);
    EXPECT_TRUE(navigation.isEmpty());
    EXPECT_EQ(loads, 0) << "Return must not synchronously finish the index";
    EXPECT_EQ(box->loadState(), AutoSuggestBox::LoadState::Loading);
    box->clear();
    QTest::qWait(20);
    EXPECT_TRUE(navigation.isEmpty());
    EXPECT_EQ(loads, 0) << "Clearing the submitted query cancels its indexing demand";

    box->setText(QStringLiteral("Example route-4"));
    QTest::keyClick(box, Qt::Key_Return);
    QCoreApplication::processEvents();
    EXPECT_LT(loads, routes.size());
    QTest::keyClick(box, Qt::Key_Escape);
    const int canceledLoads = loads;
    QTest::qWait(20);
    EXPECT_EQ(loads, canceledLoads);
    EXPECT_TRUE(navigation.isEmpty());

    // A new query invalidates the old navigation intent, including a rapid second Return.
    box->setText(QStringLiteral("Example route-4"));
    QTest::keyClick(box, Qt::Key_Return);
    box->setText(QStringLiteral("Example route-9"));
    QTest::keyClick(box, Qt::Key_Return);
    EXPECT_TRUE(navigation.isEmpty());
    ASSERT_TRUE(QTest::qWaitFor([&] { return !navigation.isEmpty(); }, 2000));
    EXPECT_EQ(navigation, (QStringList{QStringLiteral("route-9")}));
    EXPECT_TRUE(search.isIndexComplete());
    EXPECT_FALSE(box->isSuggestionListOpen());
    EXPECT_EQ(loads, routes.size());
}

TEST_F(GalleryShellFrameworkTest, BackButtonReturnsThroughNavigationHistory)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* backButton = vg::findRequiredChild<Button>(window.titleBar(), QStringLiteral("GalleryTitleBar.BackButton"));
    ASSERT_NE(backButton, nullptr);
    EXPECT_FALSE(backButton->isEnabled());

    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    QApplication::processEvents();
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("button"));
    EXPECT_TRUE(backButton->isEnabled());
    ASSERT_TRUE(QTest::qWaitFor([&] { return (backButton->width()) == (24); }, 1000));

    ASSERT_TRUE(window.selectRoute(QStringLiteral("settings")));
    QApplication::processEvents();
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("settings"));
    EXPECT_TRUE(backButton->isEnabled());

    QTest::mouseClick(backButton, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor([&] { return (window.currentRouteId()) == (QStringLiteral("button")); }, 1000));
    EXPECT_TRUE(backButton->isEnabled());

    QTest::mouseClick(backButton, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor([&] { return (window.currentRouteId()) == (QStringLiteral("home")); }, 1000));
    ASSERT_TRUE(QTest::qWaitFor([&] { return !backButton->isEnabled(); }, 1000));
}

TEST_F(GalleryShellFrameworkTest, NavigationButtonActivationUpdatesRoute)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    clickNavigationRoute(mainPane, QStringLiteral("button"));
    QApplication::processEvents();

    EXPECT_EQ(window.currentRouteId(), QStringLiteral("button"));
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            const auto* page = window.currentContentPage();
            return page && page->routeId() == QStringLiteral("button");
        },
        5000));
    EXPECT_EQ(window.currentContentPage()->title(), QStringLiteral("Button"));

    auto* footerPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryFooterNavigationPane"));
    ASSERT_NE(footerPane, nullptr);
    auto* settingsRotationAnimation = footerPane->findChild<QPropertyAnimation*>(
        QStringLiteral("gallerySettingsIconRotationAnimation"));
    ASSERT_NE(settingsRotationAnimation, nullptr);
    EXPECT_EQ(settingsRotationAnimation->state(), QAbstractAnimation::Stopped);
    EXPECT_NEAR(footerPane->settingsIconRotation(), 0.0, 0.001);

    TreeView* footerTree = navigationTree(footerPane);
    ASSERT_NE(footerTree, nullptr);
    const QModelIndex settingsIndex = footerPane->indexForRouteId(QStringLiteral("settings"));
    ASSERT_TRUE(settingsIndex.isValid());
    const QRect settingsRect = footerTree->visualRect(settingsIndex);
    ASSERT_FALSE(settingsRect.isEmpty());
    const QPoint settingsPoint = settingsRect.center();
    QTest::mousePress(footerTree->viewport(), Qt::LeftButton, Qt::NoModifier, settingsPoint);
    QApplication::processEvents();

    EXPECT_EQ(window.currentRouteId(), QStringLiteral("settings"));
    EXPECT_EQ(settingsRotationAnimation->state(), QAbstractAnimation::Running);
    ASSERT_TRUE(QTest::qWaitFor([&] { return footerPane->settingsIconRotation() > 0.0; }, 250));
    QTest::mouseRelease(footerTree->viewport(), Qt::LeftButton, Qt::NoModifier, settingsPoint);
    ASSERT_TRUE(
        QTest::qWaitFor([&] { return (settingsRotationAnimation->state()) == (QAbstractAnimation::Stopped); }, 1000));
    EXPECT_NEAR(footerPane->settingsIconRotation(), 0.0, 0.001);
    ASSERT_NE(window.currentSettingsPage(), nullptr);
    EXPECT_NE(dynamic_cast<fluent::QMLPlus*>(window.currentSettingsPage()), nullptr);
    EXPECT_EQ(window.currentSettingsPage()->titleLabel()->text(), QStringLiteral("Settings"));
}

TEST_F(GalleryShellFrameworkTest, NavigationArrowKeysActivateCurrentRoute)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* mainPane = window.findChild<GalleryNavigationPane*>(QStringLiteral("galleryMainNavigationPane"));
    ASSERT_NE(mainPane, nullptr);
    TreeView* tree = navigationTree(mainPane);
    ASSERT_NE(tree, nullptr);
    ASSERT_EQ(tree->currentIndex(), mainPane->indexForRouteId(QStringLiteral("home")));

    tree->setFocus(Qt::OtherFocusReason);
    QTest::keyClick(tree, Qt::Key_Down);

    ASSERT_TRUE(QTest::qWaitFor([&] { return (window.currentRouteId()) == (QStringLiteral("foundation")); }, 1000));
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.currentContentPage() != nullptr; }, 1000));
    EXPECT_EQ(window.currentContentPage()->title(), QStringLiteral("Foundation"));
}

TEST_F(GalleryShellFrameworkTest, WindowPlacementUsesLogicalScreenBounds)
{
    using namespace fluent::gallery::windowplacement;

    EXPECT_EQ(effectiveMinimumSize(QSize(1920, 1080)), QSize(460, 500));
    EXPECT_EQ(effectiveMinimumSize(QSize(640, 360)), QSize(460, 360));
    // Interface zoom keeps the native minimum: 460 x 500 at 150% is 307 x 334 logical pixels.
    EXPECT_EQ(effectiveMinimumSize(QSize(1920, 1080), 150), QSize(307, 334));
    EXPECT_EQ(effectiveMinimumSize(QSize(1920, 1080), 50), QSize(920, 1000));
    EXPECT_EQ(effectiveMinimumSize(QSize(800, 600), 50), QSize(800, 600));
    EXPECT_EQ(recommendedInitialSize(QSize(3840, 2160)), QSize(1440, 900));
    EXPECT_EQ(recommendedInitialSize(QSize(1920, 1080)), QSize(1382, 842));
    EXPECT_EQ(recommendedInitialSize(QSize(1280, 720)), QSize(922, 600));
    EXPECT_EQ(recommendedInitialSize(QSize(640, 360)), QSize(640, 360));
    const QRect available(0, 0, 1280, 720);
    EXPECT_EQ(constrainGeometry(QRect(-200, -100, 1600, 900), available, QSize(460, 500)), available);
    EXPECT_EQ(constrainGeometry(QRect(1800, 1000, 900, 600), available, QSize(460, 500)), QRect(380, 120, 900, 600));

    const QRect saved(100, 80, 900, 600);
    EXPECT_EQ(restoredGeometry(saved, available, QSize(460, 500)), saved);
    // A 500-pixel native minimum becomes 333 rounded geometry pixels but a
    // 334-pixel logical minimum at 150%; keep its position and clamp one pixel.
    EXPECT_EQ(restoredGeometry(QRect(40, 40, 427, 333), QRect(0, 0, 853, 480), QSize(307, 334)),
        QRect(40, 40, 427, 334));

    // Qt/Wayland can report its 640x480 pre-show placeholder as
    // normalGeometry(). A value below the current usable minimum is not a
    // deliberate restore size and must recover to the recommended geometry.
    EXPECT_EQ(restoredGeometry(QRect(0, 0, 640, 480), QRect(0, 0, 1920, 1080), QSize(460, 500)),
        QRect(349, 119, 1382, 842));
}

TEST_F(GalleryShellFrameworkTest, TopModeHidesMenuAndReclaimsItsTitleBarSpace)
{
    QWidget host;
    host.resize(1000, 100);
    auto* bar = new fluent::windowing::TitleBar(&host);
    bar->setGeometry(0, 0, 1000, 48);
    fluent::gallery::GalleryTitleBarController controller(bar, {}, {}, &host);
    controller.setMenuEnabled(true);
    host.show();
    QApplication::processEvents();
    auto* menu = bar->findChild<QWidget*>("GalleryTitleBar.MenuButton");
    auto* icon = bar->findChild<QWidget*>("GalleryTitleBar.AppIcon");
    ASSERT_NE(menu, nullptr);
    ASSERT_NE(icon, nullptr);
    const int withMenu = icon->x();
    controller.setMenuEnabled(false);
    QApplication::processEvents();
    EXPECT_TRUE(menu->isHidden());
    EXPECT_EQ(withMenu - icon->x(), 32);
    controller.setChromeVisible(false);
    controller.setChromeVisible(true);
    EXPECT_TRUE(menu->isHidden());
    controller.setMenuEnabled(true);
    EXPECT_TRUE(menu->isVisible());
    EXPECT_EQ(icon->x(), withMenu);
}

TEST_F(GalleryShellFrameworkTest, SettingsUpdateStatusFitsAfterFirstNarrowResize)
{
    fluent::gallery::GalleryNavigationItem item;
    item.id = "settings";
    item.title = "Settings";
    SettingsPage page(item);
    page.resize(1000, 800);
    page.show();
    QApplication::processEvents();
    auto* status = page.findChild<QLabel*>("gallerySettingsUpdateStatus");
    auto* panel = page.findChild<QWidget*>("gallerySettingsUpdateCheckControl");
    auto* button = page.findChild<Button*>("gallerySettingsCheckUpdatesButton");
    ASSERT_NE(status, nullptr);
    ASSERT_NE(panel, nullptr);
    ASSERT_NE(button, nullptr);
    EXPECT_FALSE(status->alignment().testFlag(Qt::AlignRight));
    EXPECT_TRUE(status->text().startsWith("Version "));
    status->setText("Version 1.8.5 · macOS Apple Silicon");
    for (int width : {556, 460, 1000, 500}) {
        page.resize(width, 800);
        QApplication::processEvents();
        ASSERT_TRUE(QTest::qWaitFor([&] { return status->height() >= status->heightForWidth(status->width()); }, 500));
        EXPECT_TRUE(status->parentWidget()->rect().contains(status->geometry()));
        EXPECT_TRUE(panel->parentWidget()->rect().contains(panel->geometry()));
        const QRect textBounds(status->mapTo(panel->parentWidget(), QPoint()), status->size());
        EXPECT_FALSE(textBounds.intersects(panel->geometry()));
    }
}

TEST_F(GalleryShellFrameworkTest, SettingsChoicesApplyAndDeferredRowsAreOmitted)
{
    auto& settings = GallerySettings::instance();
    GallerySettingsRestorer restore(settings);
    settings.setHomeParticlesEnabled(true);
    settings.setThemeMode(GallerySettings::ThemeMode::Light);
    settings.setMotionMode(GallerySettings::MotionMode::Full);
    settings.setNavigationStyle(GallerySettings::NavigationStyle::Auto);

    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));
    ASSERT_TRUE(window.selectRoute(QStringLiteral("settings")));
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.currentSettingsPage() != nullptr; }, 2000));

    SettingsPage* page = window.currentSettingsPage();
    ASSERT_NE(page, nullptr);
    auto* themeChoice = page->findChild<ComboBox*>(QStringLiteral("gallerySettingsThemeChoice"));
    auto* motionChoice = page->findChild<ComboBox*>(QStringLiteral("gallerySettingsMotionChoice"));
    auto* styleChoice = page->findChild<ComboBox*>(QStringLiteral("gallerySettingsStyleChoice"));
    auto* navigationChoice = page->findChild<ComboBox*>(QStringLiteral("gallerySettingsNavigationChoice"));
    auto* effectChoice = page->findChild<ComboBox*>(QStringLiteral("gallerySettingsEffectChoice"));
    auto* closeBehaviorChoice = page->findChild<ComboBox*>(QStringLiteral("gallerySettingsCloseBehaviorChoice"));
    auto* updateButton = page->findChild<Button*>(QStringLiteral("gallerySettingsCheckUpdatesButton"));
    ASSERT_NE(themeChoice, nullptr);
    ASSERT_NE(motionChoice, nullptr);
    auto* homeParticles = page->findChild<fluent::basicinput::ToggleSwitch*>(
        QStringLiteral("gallerySettingsHomeParticlesToggle"));
    ASSERT_NE(homeParticles, nullptr);
    EXPECT_TRUE(homeParticles->isOn());
    EXPECT_EQ(homeParticles->accessibleName(), QStringLiteral("Home particle effects"));
    QSignalSpy particlesSpy(&settings, &GallerySettings::homeParticlesEnabledChanged);
    homeParticles->setFocus(Qt::OtherFocusReason);
    QTest::keyClick(homeParticles, Qt::Key_Space);
    EXPECT_FALSE(settings.homeParticlesEnabled());
    EXPECT_EQ(particlesSpy.count(), 1);
    settings.setHomeParticlesEnabled(false);
    EXPECT_EQ(particlesSpy.count(), 1);
    settings.setHomeParticlesEnabled(true);
    EXPECT_TRUE(homeParticles->isOn());
    EXPECT_EQ(page->findChild<ComboBox*>(QStringLiteral("gallerySettingsParticleRenderingChoice")), nullptr);
    EXPECT_EQ(styleChoice, nullptr);
    ASSERT_NE(navigationChoice, nullptr);
    ASSERT_NE(effectChoice, nullptr);
    ASSERT_NE(closeBehaviorChoice, nullptr);
    ASSERT_NE(updateButton, nullptr);
    EXPECT_EQ(updateButton->text(), QStringLiteral("Check updates"));
    EXPECT_FALSE(page->autoFillBackground());
    auto* settingsScroll = page->findChild<ScrollView*>(QStringLiteral("gallerySettingsScrollArea"));
    ASSERT_NE(settingsScroll, nullptr);
    ASSERT_NE(settingsScroll->viewport(), nullptr);
    EXPECT_FALSE(settingsScroll->viewport()->autoFillBackground());
    auto* settingsViewport = page->findChild<QWidget*>(QStringLiteral("gallerySettingsViewport"));
    ASSERT_NE(settingsViewport, nullptr);
    EXPECT_FALSE(settingsViewport->autoFillBackground());
    EXPECT_EQ(themeChoice->count(), 4);
    EXPECT_EQ(themeChoice->currentText(), QStringLiteral("Light"));
    EXPECT_EQ(motionChoice->count(), 3);
    EXPECT_EQ(motionChoice->currentText(), QStringLiteral("Full"));
    // Navigation style mirrors the native WinUI Gallery: only "Left" and "Top" are offered. "Left"
    // is the responsive Auto mode, so the Auto config above shows as "Left" (index 0).
    EXPECT_EQ(navigationChoice->count(), 2);
    EXPECT_EQ(navigationChoice->currentText(), QStringLiteral("Left"));
    EXPECT_EQ(effectChoice->count(), 3);
    EXPECT_EQ(closeBehaviorChoice->count(), 3);
    EXPECT_EQ(closeBehaviorChoice->currentIndex(), static_cast<int>(settings.closeBehavior()));
    for (auto* choice : {themeChoice, motionChoice, navigationChoice, effectChoice, closeBehaviorChoice}) {
        EXPECT_EQ(choice->sizePolicy().horizontalPolicy(), QSizePolicy::Preferred);
        EXPECT_EQ(choice->maximumWidth(), QWIDGETSIZE_MAX);
        EXPECT_GE(choice->width(), choice->sizeHint().width());
        const int availableTextWidth = choice->width() - choice->contentPaddingH() - choice->chevronOffset().x()
            - choice->chevronSize() - ::Spacing::Gap::Tight;
        const QFontMetrics metrics(choice->font());
        for (int index = 0; index < choice->count(); ++index) {
            const QString item = choice->itemText(index);
            EXPECT_EQ(metrics.elidedText(item, Qt::ElideRight, availableTextWidth), item);
        }
    }
    // Appearance & behavior (7 rows) + App behavior (1 row) + Updates (1 row) = 9 rows.
    EXPECT_NE(page->findChild<QWidget*>(QStringLiteral("gallerySettingsAccentControl")), nullptr);
    EXPECT_EQ(page->findChildren<QFrame*>(QStringLiteral("gallerySettingsRow")).size(), 9);

    QStringList visibleText;
    for (auto* label : page->findChildren<fluent::textfields::Label*>())
        visibleText.append(label->text());
    EXPECT_FALSE(visibleText.contains(QStringLiteral("Sound")));
    EXPECT_FALSE(visibleText.contains(QStringLiteral("Manage samples")));
    EXPECT_FALSE(visibleText.contains(QStringLiteral("About")));
    EXPECT_FALSE(visibleText.contains(QStringLiteral("Fluent-Qt Gallery")));

    const auto iconViews = page->findChildren<fluent::FontIcon*>(QStringLiteral("gallerySettingsRowIcon"));
    ASSERT_EQ(iconViews.size(), 9);
    for (auto* iconView : iconViews) {
        EXPECT_FALSE(iconView->glyph().isEmpty());
        EXPECT_EQ(iconView->iconSize(), Typography::IconSize::Standard);
    }

    QElapsedTimer themeRequestTimer;
    themeRequestTimer.start();
    themeChoice->setCurrentIndex(2);
    EXPECT_LT(themeRequestTimer.elapsed(), 100);
    ASSERT_TRUE(QTest::qWaitFor([&] { return (settings.themeMode()) == (GallerySettings::ThemeMode::Dark); }, 1000));
    EXPECT_EQ(settings.themeMode(), GallerySettings::ThemeMode::Dark);
    EXPECT_EQ(fluent::FluentElement::currentTheme(), fluent::FluentElement::Dark);
    themeChoice->setCurrentIndex(3);
    ASSERT_TRUE(
        QTest::qWaitFor([&] { return (settings.themeMode()) == (GallerySettings::ThemeMode::HighContrast); }, 1000));
    EXPECT_EQ(fluent::FluentElement::currentTheme(), fluent::FluentElement::HighContrast);
    themeChoice->setCurrentIndex(2);
    ASSERT_TRUE(QTest::qWaitFor([&] { return (settings.themeMode()) == (GallerySettings::ThemeMode::Dark); }, 1000));
    QSignalSpy motionSpy(&settings, &GallerySettings::motionModeChanged);
    motionChoice->setCurrentIndex(1);
    EXPECT_EQ(settings.motionMode(), GallerySettings::MotionMode::Reduced);
    EXPECT_EQ(fluent::MotionPolicy::instance().mode(), fluent::MotionPolicy::Mode::Reduced);
    ASSERT_EQ(motionSpy.count(), 1);
    settings.setMotionMode(GallerySettings::MotionMode::Reduced);
    EXPECT_EQ(motionSpy.count(), 1) << "Setting the active motion mode must be a no-op";
    motionChoice->setCurrentIndex(2);
    EXPECT_EQ(settings.motionMode(), GallerySettings::MotionMode::Disabled);
    EXPECT_EQ(fluent::MotionPolicy::instance().mode(), fluent::MotionPolicy::Mode::Disabled);
    for (auto* iconView : iconViews)
        EXPECT_FALSE(iconView->glyph().isEmpty());
    window.resize(460, 760);
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor([&] { return page->width() < 640; }, 1000));
    for (auto* choice : {themeChoice, motionChoice, navigationChoice, effectChoice, closeBehaviorChoice}) {
        auto* row = qobject_cast<QFrame*>(choice->parentWidget());
        ASSERT_NE(row, nullptr);
        EXPECT_GE(row->height(), 120);
        const QRect choiceInPage(choice->mapTo(page, QPoint(0, 0)), choice->size());
        EXPECT_GE(choiceInPage.left(), page->rect().left());
        EXPECT_LE(choiceInPage.right(), page->rect().right());
    }

    window.resize(1180, 760);
    QApplication::processEvents();

    auto* navigationView = window.findChild<NavigationView*>(QStringLiteral("galleryNavigationView"));
    ASSERT_NE(navigationView, nullptr);
    // Index 1 = "Top". (Index 0 = "Left" → Auto is exercised at the end of this test.) The finer
    // Left/LeftCompact/LeftMinimal modes are no longer user-selectable — Auto resolves them by width.
    navigationChoice->setCurrentIndex(1);
    QApplication::processEvents();
    EXPECT_EQ(settings.navigationStyle(), GallerySettings::NavigationStyle::Top);
    EXPECT_EQ(navigationView->displayMode(), NavigationView::DisplayMode::Top);
    ASSERT_NE(navigationView->mainChromeWidget(), nullptr);
    EXPECT_EQ(navigationView->mainChromeWidget()->objectName(), QStringLiteral("galleryTopMainNavigationPane"));
    auto* topHomeButton = navigationView->mainChromeWidget()->findChild<Button*>(
        QStringLiteral("galleryTopNavigationButton_home"));
    auto* topFoundationButton = navigationView->mainChromeWidget()->findChild<Button*>(
        QStringLiteral("galleryTopNavigationButton_foundation"));
    auto* topDialogsButton = navigationView->mainChromeWidget()->findChild<Button*>(
        QStringLiteral("galleryTopNavigationButton_dialogs-flyouts"));
    ASSERT_NE(topHomeButton, nullptr);
    ASSERT_NE(topFoundationButton, nullptr);
    ASSERT_NE(topDialogsButton, nullptr);
    EXPECT_GE(topFoundationButton->geometry().left() - topHomeButton->geometry().right() - 1, 4);

    auto* topToolTip = topHomeButton->findChild<ToolTip*>(QStringLiteral("FluentAttachedToolTip"),
        Qt::FindDirectChildrenOnly);
    ASSERT_NE(topToolTip, nullptr);
    QHelpEvent topHelp(QEvent::ToolTip, topHomeButton->rect().center(),
        topHomeButton->mapToGlobal(topHomeButton->rect().center()));
    QApplication::sendEvent(topHomeButton, &topHelp);
    QApplication::processEvents();
    EXPECT_TRUE(topToolTip->isVisible());

    QTest::mouseClick(topFoundationButton, Qt::LeftButton);
    QApplication::processEvents();
    auto* topFlyout = window.findChild<Popup*>(QStringLiteral("galleryTopNavigationFlyout"));
    ASSERT_NE(topFlyout, nullptr);
    ASSERT_TRUE(topFlyout->isVisible());
    const QRect foundationButtonInWindow(topFoundationButton->mapTo(&window, QPoint(0, 0)),
        topFoundationButton->size());
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            return fluent::overlay::visibleCardRect(topFlyout->geometry()).top() > foundationButtonInWindow.bottom();
        },
        1000));

    QPointer<Popup> dismissedTopFlyout(topFlyout);
    QTest::mouseClick(topDialogsButton, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !dismissedTopFlyout || !dismissedTopFlyout->isVisible(); }, 1000));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("foundation"));
    EXPECT_EQ(visiblePopupByName(&window, QStringLiteral("galleryTopNavigationFlyout")), nullptr);
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    QTest::mouseClick(topDialogsButton, Qt::LeftButton);
    ASSERT_TRUE(
        QTest::qWaitFor([&] { return (window.currentRouteId()) == (QStringLiteral("dialogs-flyouts")); }, 1000));
    QApplication::processEvents();
    topFlyout = visiblePopupByName(&window, QStringLiteral("galleryTopNavigationFlyout"));
    ASSERT_NE(topFlyout, nullptr);

    auto* topSettingsButton = navigationView->footerChromeWidget()->findChild<Button*>(
        QStringLiteral("galleryTopNavigationButton_settings"));
    ASSERT_NE(topSettingsButton, nullptr);
    dismissedTopFlyout = topFlyout;
    QTest::mouseClick(topSettingsButton, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !dismissedTopFlyout || !dismissedTopFlyout->isVisible(); }, 1000));
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("dialogs-flyouts"));
    EXPECT_EQ(visiblePopupByName(&window, QStringLiteral("galleryTopNavigationFlyout")), nullptr);
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_EQ(
        topSettingsButton->findChild<QPropertyAnimation*>(QStringLiteral("galleryTopSettingsIconRotationAnimation"),
            Qt::FindDirectChildrenOnly),
        nullptr);

    QTest::mouseClick(topSettingsButton, Qt::LeftButton);
    auto* topSettingsAnimation = topSettingsButton->findChild<QPropertyAnimation*>(
        QStringLiteral("galleryTopSettingsIconRotationAnimation"), Qt::FindDirectChildrenOnly);
    ASSERT_NE(topSettingsAnimation, nullptr);
    EXPECT_EQ(topSettingsAnimation->state(), QAbstractAnimation::Stopped);
    EXPECT_NEAR(topSettingsButton->iconRotation(), 0.0, 0.001);
    ASSERT_TRUE(QTest::qWaitFor([&] { return (window.currentRouteId()) == (QStringLiteral("settings")); }, 1000));

    settings.setMotionMode(GallerySettings::MotionMode::Full);
    EXPECT_EQ(motionChoice->currentIndex(), 0);
    QTest::mouseClick(topSettingsButton, Qt::LeftButton);
    EXPECT_EQ(topSettingsAnimation->state(), QAbstractAnimation::Running);
    ASSERT_TRUE(
        QTest::qWaitFor([&] { return (topSettingsAnimation->state()) == (QAbstractAnimation::Stopped); }, 1000));
    EXPECT_NEAR(topSettingsButton->iconRotation(), 0.0, 0.001);
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    QTest::mouseClick(topFoundationButton, Qt::LeftButton);
    QApplication::processEvents();
    topFlyout = visiblePopupByName(&window, QStringLiteral("galleryTopNavigationFlyout"));
    ASSERT_NE(topFlyout, nullptr);
    auto* foundationChild = topFlyout->findChild<QWidget*>(
        QStringLiteral("galleryCompactNavigationFlyoutRow_foundation-qmlplus"));
    ASSERT_NE(foundationChild, nullptr);
    QTest::mouseClick(foundationChild, Qt::LeftButton);
    EXPECT_FALSE(topFlyout->isVisible());
    ASSERT_TRUE(
        QTest::qWaitFor([&] { return (window.currentRouteId()) == (QStringLiteral("foundation-qmlplus")); }, 1000));

    QTest::mouseClick(topHomeButton, Qt::LeftButton);
    QApplication::processEvents();
    EXPECT_EQ(window.currentRouteId(), QStringLiteral("home"));

    navigationChoice->setCurrentIndex(0);
    QApplication::processEvents();
    EXPECT_EQ(navigationView->displayMode(), NavigationView::DisplayMode::Auto);
    EXPECT_EQ(navigationView->effectiveDisplayMode(), NavigationView::DisplayMode::Left);
    EXPECT_TRUE(navigationView->isPaneOpen());

    themeChoice->setCurrentIndex(0);
    ASSERT_TRUE(QTest::qWaitFor([&] { return (settings.themeMode()) == (GallerySettings::ThemeMode::System); }, 1000));
}

TEST_F(GalleryShellFrameworkTest, PaintedMicaHeroPreservesOpaqueWindowBacking)
{
    GalleryWindow window;
    auto* hero = window.findChild<QWidget*>(QStringLiteral("galleryHomeHero"));
    ASSERT_NE(hero, nullptr);
    ASSERT_GT(hero->width(), 2);
    ASSERT_GT(hero->height(), 2);

    fluent::windowing::BackdropState state;
    state.requestedEffect = fluent::windowing::BackdropEffect::Mica;
    state.effectiveEffect = fluent::windowing::BackdropEffect::Mica;
    state.surfaceMode = fluent::windowing::BackdropSurfaceMode::PaintedOpaque;
    state.platformApplied = true;
    fluent::windowing::publishWindowBackdropState(&window, state);

    QImage image(hero->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(QColor(41, 53, 67, 255));
    QPainter painter(&image);
    hero->render(&painter);
    painter.end();

    // The hero fades to transparent artwork at the bottom-right. In a painted
    // material window that must reveal the already-opaque Mica backing, not
    // erase its alpha and expose the desktop.
    // zh_CN: hero 右下角渐隐的是美术图层；在应用侧绘制材质的窗口中必须露出
    // 已经不透明的 Mica 底层，而不能清除 alpha 后露出桌面。
    EXPECT_EQ(qAlpha(image.pixel(image.width() - 2, image.height() - 2)), 255);
}

TEST_F(GalleryShellFrameworkTest, CompositedMicaHeroDissolvesAtRetinaScale)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();

    auto* hero = window.findChild<QWidget*>(QStringLiteral("galleryHomeHero"));
    ASSERT_NE(hero, nullptr);

    fluent::windowing::BackdropState state;
    state.requestedEffect = fluent::windowing::BackdropEffect::Mica;
    state.effectiveEffect = fluent::windowing::BackdropEffect::Mica;
    state.backend = fluent::windowing::BackdropBackend::MacVibrancy;
    state.fidelity = fluent::windowing::BackdropFidelity::Native;
    state.surfaceMode = fluent::windowing::BackdropSurfaceMode::CompositedTransparent;
    state.platformApplied = true;
    fluent::windowing::publishWindowBackdropState(&window, state);
    window.setAttribute(Qt::WA_TranslucentBackground, true);

    const qreal dpr = qMax<qreal>(1.0, hero->devicePixelRatioF());
    QImage image(qMax(1, qRound(hero->width() * dpr)), qMax(1, qRound(hero->height() * dpr)),
        QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    hero->render(&painter);
    painter.end();

    const int centerX = image.width() / 2;
    EXPECT_GT(image.pixelColor(centerX, qMax(0, qRound(24 * dpr))).alpha(), 180);
    EXPECT_LT(image.pixelColor(centerX, image.height() - 2).alpha(), 16)
        << "The hero's device-scaled artwork must reach the transparent end of "
           "its bottom dissolve";
}

TEST_F(GalleryShellFrameworkTest, RapidRouteSwitchingKeepsCurrentPageScrollable)
{
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    // Splash intentionally consumes wheel input for covered descendants. Exercise
    // rapid route reuse once the ordinary interactive surface is available.
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            return window.currentContentPage() && window.currentContentPage()->routeId() == QStringLiteral("button");
        },
        2000));
    ASSERT_TRUE(window.selectRoute(QStringLiteral("combobox")));
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            return window.currentContentPage() && window.currentContentPage()->routeId() == QStringLiteral("combobox");
        },
        2000));

    for (int i = 0; i < 100; ++i) {
        ASSERT_TRUE(window.selectRoute(i % 2 == 0 ? QStringLiteral("button") : QStringLiteral("combobox")));
    }
    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    QApplication::processEvents();

    GalleryContentPage* page = window.currentContentPage();
    ASSERT_NE(page, nullptr);
    ASSERT_EQ(page->routeId(), QStringLiteral("button"));
    auto* scrollView = page->findChild<ScrollView*>(QStringLiteral("galleryContentScrollArea"));
    ASSERT_NE(scrollView, nullptr);
    ASSERT_NE(scrollView->viewport(), nullptr);
    ASSERT_TRUE(scrollView->isVisible());
    ASSERT_GT(scrollView->verticalScrollBar()->maximum(), 0);

    scrollView->verticalScrollBar()->setValue(0);
    FLUENT_MAKE_WHEEL_EVENT(wheel, 96, 96, -120, Qt::NoModifier);
    wheel.setAccepted(false);
    QApplication::sendEvent(scrollView->viewport(), &wheel);

    EXPECT_TRUE(wheel.isAccepted());
    ASSERT_TRUE(QTest::qWaitFor([&] { return scrollView->verticalScrollBar()->value() > 0; }, 1000));
}

TEST_F(GalleryShellFrameworkTest, SettingsThemeSwitchKeepsLabelsReadableInDarkMode)
{
    auto& settings = GallerySettings::instance();
    GallerySettingsRestorer restore(settings);
    settings.setIntroCompleted(true);
    settings.setThemeMode(GallerySettings::ThemeMode::Light);

    GalleryWindow window;
    window.resize(1180, 760);
    ASSERT_TRUE(showInteractiveGallery(window));
    ASSERT_TRUE(window.selectRoute(QStringLiteral("settings")));
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.currentSettingsPage() && window.currentSettingsPage()->isVisible(); }, 2000));

    SettingsPage* page = window.currentSettingsPage();
    ASSERT_NE(page, nullptr);
    auto* themeChoice = page->findChild<ComboBox*>(QStringLiteral("gallerySettingsThemeChoice"));
    ASSERT_NE(themeChoice, nullptr);

    themeChoice->setCurrentIndex(2);
    ASSERT_TRUE(QTest::qWaitFor([&] { return (settings.themeMode()) == (GallerySettings::ThemeMode::Dark); }, 1000));
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return (fluent::FluentElement::currentTheme()) == (fluent::FluentElement::Dark); }, 1000));

    const auto darkColors = page->themeColors();
    const auto cssRgba = [](const QColor& color) {
        return QStringLiteral("rgba(%1, %2, %3, %4)")
            .arg(color.red())
            .arg(color.green())
            .arg(color.blue())
            .arg(color.alpha());
    };
    const auto labels = page->findChildren<fluent::textfields::Label*>();
    ASSERT_FALSE(labels.isEmpty());
    for (auto* label : labels) {
        const QColor expected = label->textColorRole() == fluent::textfields::Label::TextColorRole::Secondary
            ? darkColors.textSecondary
            : darkColors.textPrimary;
        ASSERT_TRUE(QTest::qWaitFor([&] { return label->palette().color(QPalette::WindowText) == expected; }, 1000))
            << label->text().toStdString()
            << ": actual=" << label->palette().color(QPalette::WindowText).name(QColor::HexArgb).toStdString()
            << " expected=" << expected.name(QColor::HexArgb).toStdString();
        ASSERT_TRUE(QTest::qWaitFor([&] { return label->styleSheet().contains(cssRgba(expected)); }, 1000));
    }

    window.close();
}

TEST_F(GalleryShellFrameworkTest, FirstClosePromptsForBehaviorAndKeepsWindowOpenOnCancel)
{
    auto& settings = GallerySettings::instance();
    GallerySettingsRestorer restore(settings);
    settings.setCloseBehavior(GallerySettings::CloseBehavior::Tray);
    settings.setCloseBehaviorConfirmed(false);

    GalleryWindow window;
    GalleryApplicationController applicationController(&window);
    window.resize(900, 700);
    window.show();
    QApplication::processEvents();

    EXPECT_FALSE(window.close());

    ContentDialog* dialog = nullptr;
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            return (dialog = window.findChild<ContentDialog*>(QStringLiteral("galleryCloseBehaviorDialog"))) != nullptr;
        },
        1000));
    ASSERT_NE(dialog, nullptr);
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_EQ(dialog->windowModality(), Qt::ApplicationModal);
    EXPECT_FALSE(window.isChromeInteractive());
    EXPECT_LE(dialog->width(), 380);
    EXPECT_LE(dialog->height(), 304);

    // Selection lives on the row itself (no separate radio control); the prompt
    // content exposes the chosen behavior. zh_CN: 选中态由整行承载（无独立单选控件），
    // 弹窗内容通过 selectedBehavior() 暴露当前选择。
    // The prompt content is a FluentElement mixin widget without Q_OBJECT, so
    // look it up by its unique object name and cast to the known concrete type.
    // zh_CN: 弹窗内容是不含 Q_OBJECT 的 FluentElement 混入控件，按唯一 objectName 查找后转为已知具体类型。
    auto* promptContent = static_cast<CloseBehaviorPromptContent*>(
        dialog->findChild<QWidget*>(QStringLiteral("galleryCloseBehaviorPromptContent")));
    ASSERT_NE(promptContent, nullptr);
    EXPECT_EQ(promptContent->selectedBehavior(), GallerySettings::CloseBehavior::Tray);

    auto* minimizeRow = dialog->findChild<QWidget*>(QStringLiteral("galleryCloseBehaviorRow0"));
    auto* quitRow = dialog->findChild<QWidget*>(QStringLiteral("galleryCloseBehaviorRow2"));
    ASSERT_NE(minimizeRow, nullptr);
    ASSERT_NE(quitRow, nullptr);
    EXPECT_LE(minimizeRow->height(), 42);
    EXPECT_TRUE(promptContent->rect().contains(quitRow->geometry()));

    QTest::mouseClick(minimizeRow, Qt::LeftButton);
    EXPECT_EQ(promptContent->selectedBehavior(), GallerySettings::CloseBehavior::Minimize);

    QPointer<ContentDialog> dialogGuard = dialog;
    dialog->done(ContentDialog::ResultNone);
    ASSERT_TRUE(QTest::qWaitFor([&] { return dialogGuard.isNull() || !dialogGuard->isVisible(); }, 1000));
    EXPECT_TRUE(window.isVisible());
    EXPECT_TRUE(window.isChromeInteractive());
    EXPECT_FALSE(settings.closeBehaviorConfirmed());
}

TEST_F(GalleryShellFrameworkTest, ApplicationQuitAllowsWindowCloseInsteadOfTrayRedirect)
{
    // Repro for macOS Dock Quit / Cmd+Q: Quit must arm exit before Qt closes windows,
    // otherwise the tray Close interceptor ignores those closes and cancels termination.
    // zh_CN: 复现 macOS Dock Quit / Cmd+Q：退出必须在 Qt 关窗前武装，否则托盘 Close 拦截器会
    // ignore 这些关闭并取消终止。
    auto& settings = GallerySettings::instance();
    GallerySettingsRestorer restore(settings);
    settings.setCloseBehavior(GallerySettings::CloseBehavior::Tray);
    settings.setCloseBehaviorConfirmed(true);

    GalleryWindow window;
    GalleryApplicationController applicationController(&window);
    window.resize(900, 700);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(window.isVisible());

    // Arm the same flag QEvent::Quit handling sets; avoid posting a real Quit into the shared
    // test QApplication. zh_CN: 武装与 QEvent::Quit 处理相同的标志；避免向共享测试 QApplication
    // 投递真实 Quit。
    applicationController.armApplicationQuit();

    EXPECT_TRUE(window.close());
    EXPECT_FALSE(window.isVisible());
    EXPECT_TRUE(window.findChildren<ContentDialog*>(QStringLiteral("galleryCloseBehaviorDialog")).isEmpty());
}

TEST_F(GalleryShellFrameworkTest, RestoreFromMinimizedRefreshesFrameBeforeActivation)
{
    GalleryWindow window;
    GalleryApplicationController applicationController(&window);
    window.resize(900, 700);
    window.show();
    QApplication::processEvents();

    window.showMinimized();
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.windowState().testFlag(Qt::WindowMinimized); }, 1000));

    applicationController.restoreWindow();

    if (compatibility::WindowChromeCompat::currentPlatform() == compatibility::WindowChromeCompat::Platform::Linux) {
        EXPECT_FALSE(window.isVisible()) << "Linux restore must initially unmap the minimized surface";

        bool observedZeroTurn = false;
        bool visibleAfterZeroTurn = true;
        QTimer::singleShot(0, [&]() {
            visibleAfterZeroTurn = window.isVisible();
            observedZeroTurn = true;
        });
        ASSERT_TRUE(QTest::qWaitFor([&] { return observedZeroTurn; }, 1000));
        EXPECT_FALSE(visibleAfterZeroTurn)
            << "The minimized surface must stay unmapped through the first "
               "event-loop turn";
    }

    ASSERT_TRUE(QTest::qWaitFor([&] { return window.isVisible(); }, 1000));
    ASSERT_TRUE(QTest::qWaitFor([&] { return !window.windowState().testFlag(Qt::WindowMinimized); }, 1000));
    auto* captionHost = window.findChild<QWidget*>(QStringLiteral("fluentWindowCaptionButtonHost"));
    const auto platform = compatibility::WindowChromeCompat::currentPlatform();
    if (platform == compatibility::WindowChromeCompat::Platform::MacOS) {
        EXPECT_EQ(captionHost, nullptr)
            << "macOS must keep using its native "
               "traffic-light controls after restore";
    } else {
        ASSERT_NE(captionHost, nullptr);
        ASSERT_NE(window.titleBar(), nullptr);
        EXPECT_TRUE(window.titleBar()->rect().contains(captionHost->geometry()))
            << "Restore must not leave the client caption strip outside its title "
               "bar";
    }

    if (platform == compatibility::WindowChromeCompat::Platform::Linux) {
        EXPECT_TRUE(window.windowFlags().testFlag(Qt::FramelessWindowHint))
            << "Linux restore must retain client-side chrome instead of exposing a "
               "native title bar";
    }

    window.close();
}

TEST_F(GalleryShellFrameworkTest, RestoreFromTrayHiddenKeepsClientSideChrome)
{
    GalleryWindow window;
    GalleryApplicationController applicationController(&window);
    window.resize(900, 700);
    window.show();
    QApplication::processEvents();

    window.hide();
    ASSERT_TRUE(QTest::qWaitFor([&] { return !window.isVisible(); }, 1000));

    applicationController.restoreWindow();

    ASSERT_TRUE(QTest::qWaitFor([&] { return window.isVisible(); }, 1000));
    EXPECT_FALSE(window.windowState().testFlag(Qt::WindowMinimized));
    if (compatibility::WindowChromeCompat::currentPlatform() == compatibility::WindowChromeCompat::Platform::Linux) {
        EXPECT_TRUE(window.windowFlags().testFlag(Qt::FramelessWindowHint));
    }

    auto* captionHost = window.findChild<QWidget*>(QStringLiteral("fluentWindowCaptionButtonHost"));
    if (compatibility::WindowChromeCompat::currentPlatform() == compatibility::WindowChromeCompat::Platform::MacOS) {
        EXPECT_EQ(captionHost, nullptr);
    } else {
        ASSERT_NE(captionHost, nullptr);
        ASSERT_NE(window.titleBar(), nullptr);
        EXPECT_TRUE(window.titleBar()->rect().contains(captionHost->geometry()));
    }

    window.close();
}

TEST_F(GalleryShellFrameworkTest, SecondaryInstanceRestoresMinimizedWindow)
{
    const QString instanceKey =
        QStringLiteral("com.fluentqt.gallery.restore-test.%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    GallerySingleInstance primary(instanceKey);
    ASSERT_EQ(primary.start(), GallerySingleInstance::StartResult::Primary) << primary.errorString().toStdString();

    GalleryWindow window;
    GalleryApplicationController applicationController(&window);
    QObject::connect(&primary, &GallerySingleInstance::activationRequested, &applicationController,
        &GalleryApplicationController::restoreWindow);
    window.resize(900, 700);
    window.show();
    QApplication::processEvents();
    window.showMinimized();
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.windowState().testFlag(Qt::WindowMinimized); }, 1000));

    QProcess secondary;
    QProcessEnvironment secondaryEnvironment = QProcessEnvironment::systemEnvironment();
    secondaryEnvironment.insert(QStringLiteral("FLUENT_QT_SINGLE_INSTANCE_TEST_MODE"), QStringLiteral("1"));
    secondaryEnvironment.insert(QStringLiteral("FLUENT_QT_SINGLE_INSTANCE_TEST_APP_NAME"),
        QCoreApplication::applicationName());
    secondaryEnvironment.insert(QStringLiteral("FLUENT_QT_SINGLE_INSTANCE_TEST_ORGANIZATION"),
        QCoreApplication::organizationName());
    secondary.setProcessEnvironment(secondaryEnvironment);
    secondary.setProgram(QString::fromLocal8Bit(FLUENT_QT_GALLERY_SINGLE_INSTANCE_PROBE_PATH));
    secondary.setArguments({instanceKey});
    secondary.start();
    ASSERT_TRUE(secondary.waitForStarted(2000)) << secondary.errorString().toStdString();

    ASSERT_TRUE(QTest::qWaitFor([&] { return secondary.state() == QProcess::NotRunning; }, 3000));
    const QByteArray secondaryOutput = secondary.readAllStandardOutput();
    EXPECT_EQ(secondary.exitStatus(), QProcess::NormalExit);
    EXPECT_EQ(secondary.exitCode(), 0) << secondaryOutput.constData();
    EXPECT_TRUE(secondaryOutput.contains("SECONDARY")) << secondaryOutput.constData();

    ASSERT_TRUE(QTest::qWaitFor([&] { return window.isVisible(); }, 1000));
    ASSERT_TRUE(QTest::qWaitFor([&] { return !window.windowState().testFlag(Qt::WindowMinimized); }, 1000));
    window.hide();
}

TEST_F(GalleryShellFrameworkTest, WaylandInactiveVisibleWindowUsesRemapFallback)
{
    if (!QGuiApplication::platformName().startsWith(QStringLiteral("wayland"), Qt::CaseInsensitive)) {
        GTEST_SKIP() << "Qt 5 Wayland stale-window-state fallback is Wayland-specific";
    }

    GalleryWindow window;
    GalleryApplicationController applicationController(&window);
    window.resize(900, 700);
    window.show();
    QApplication::processEvents();

    QWidget competingWindow;
    if (window.isActiveWindow()) {
        competingWindow.resize(320, 240);
        competingWindow.show();
        competingWindow.activateWindow();
        ASSERT_TRUE(QTest::qWaitFor([&] { return !window.isActiveWindow(); }, 1000));
    }
    ASSERT_TRUE(window.isVisible());
    ASSERT_FALSE(window.windowState().testFlag(Qt::WindowMinimized));
    ASSERT_FALSE(window.isActiveWindow());

    applicationController.restoreWindow();

    EXPECT_FALSE(window.isVisible())
        << "Inactive visible Wayland windows must "
           "use the compositor-state fallback";
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.isVisible(); }, 1000));
    EXPECT_FALSE(window.windowState().testFlag(Qt::WindowMinimized));
    competingWindow.hide();
    window.hide();
}

class GalleryUserThemeAdapterTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        QFile::remove(fluent::UserTheme::filePath());
        QFile::remove(fluent::gallery::GalleryUserTheme::dtcgFilePath());
        fluent::gallery::GallerySettings::instance().setAdaptiveAccentEnabled(true);
        fluent::gallery::GallerySettings::instance().resetAccentColor();
        fluent::ThemeRegistry::instance().resetToDefaults();
    }

    void TearDown() override
    {
        QFile::remove(fluent::UserTheme::filePath());
        QFile::remove(fluent::gallery::GalleryUserTheme::dtcgFilePath());
        fluent::gallery::GallerySettings::instance().setAdaptiveAccentEnabled(true);
        fluent::gallery::GallerySettings::instance().resetAccentColor();
        fluent::ThemeRegistry::instance().resetToDefaults();
    }
};

TEST_F(GalleryUserThemeAdapterTest, DesktopUsesLibraryFileBackend)
{
    namespace adapter = fluent::gallery::GalleryUserTheme;
    ASSERT_TRUE(fluent::gallery::platform::capabilities().editsThemeFiles);
    EXPECT_EQ(adapter::directory(), fluent::UserTheme::directory());
    EXPECT_EQ(adapter::filePath(), fluent::UserTheme::filePath());
    for (bool dark : {false, true})
        EXPECT_EQ(adapter::defaultAccent(dark), fluent::UserTheme::defaultAccent(dark));

    adapter::apply();
    EXPECT_FALSE(QFile::exists(adapter::filePath()));
    ASSERT_TRUE(adapter::exportTemplate());
    EXPECT_TRUE(QFile::exists(fluent::UserTheme::filePath()));
    EXPECT_FALSE(adapter::exportTemplate());
    EXPECT_TRUE(adapter::exportTemplate(true));
}

TEST_F(GalleryUserThemeAdapterTest, DesktopAccentEditsReachTheSharedTheme)
{
    namespace adapter = fluent::gallery::GalleryUserTheme;
    const QColor accent(QStringLiteral("#4DA04D"));
    ASSERT_TRUE(adapter::saveAccent({accent, false}, true));
    ASSERT_TRUE(QFile::exists(fluent::UserTheme::filePath()));
    adapter::apply();
    for (auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark})
        EXPECT_EQ(fluent::ThemeRegistry::instance().colors(theme).accentDefault.rgb(), accent.rgb());

    ASSERT_TRUE(adapter::saveAccent({}, true));
    adapter::apply();
    EXPECT_EQ(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Light).accentDefault,
        fluent::UserTheme::defaultAccent(false));
    EXPECT_EQ(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark).accentDefault,
        fluent::UserTheme::defaultAccent(true));
}

TEST_F(GalleryUserThemeAdapterTest, DesktopBrandSeedDtcgAndAdaptiveSettingsToggle)
{
    namespace adapter = fluent::gallery::GalleryUserTheme;
    auto& settings = fluent::gallery::GallerySettings::instance();
    const QColor amber(QStringLiteral("#FFB900"));

    ASSERT_TRUE(adapter::saveAccent({amber, true}, true));
    adapter::apply();
    const auto light = fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Light);
    const auto dark = fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark);
    EXPECT_EQ(light.textOnAccent, QColor(Qt::black));
    EXPECT_EQ(dark.textOnAccent, QColor(Qt::black));
    EXPECT_GE(Oklch::contrastRatio(light.textAccentPrimary, light.bgLayer), 4.5);
    EXPECT_GE(Oklch::contrastRatio(dark.textAccentPrimary, dark.bgLayer), 7.0);

    ASSERT_TRUE(adapter::exportDtcgTokens(true));
    QFile dtcgFile(adapter::dtcgFilePath());
    ASSERT_TRUE(dtcgFile.exists());
    ASSERT_TRUE(dtcgFile.open(QIODevice::ReadOnly | QIODevice::Text));
    const QJsonDocument dtcgDoc = QJsonDocument::fromJson(dtcgFile.readAll());
    dtcgFile.close();
    ASSERT_TRUE(dtcgDoc.isObject());
    QString parseError;
    const QJsonObject parsed = fluent::UserTheme::parseDtcgOverrides(dtcgDoc.object(), &parseError);
    EXPECT_TRUE(parseError.isEmpty()) << parseError.toStdString();
    EXPECT_EQ(QColor(parsed.value(QStringLiteral("light")).toObject().value(QStringLiteral("textOnAccent")).toString()),
        QColor(Qt::black));

    settings.setAdaptiveAccentEnabled(false);
    settings.setAccentColor(amber);
    EXPECT_EQ(settings.accentSeedColor(), amber);
    EXPECT_EQ(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark).accentDefault, amber);
    EXPECT_EQ(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Light).textAccentPrimary, amber);

    settings.setAdaptiveAccentEnabled(true);
    const auto adaptedLight = fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Light);
    const auto adaptedDark = fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark);
    EXPECT_NE(adaptedLight.textAccentPrimary, amber);
    EXPECT_EQ(adaptedLight.textOnAccent, QColor(Qt::black));
    EXPECT_EQ(adaptedDark.textOnAccent, QColor(Qt::black));
    EXPECT_GE(Oklch::contrastRatio(adaptedDark.accentDefault, adaptedDark.bgLayer), 4.5);

    const QColor cobalt(QStringLiteral("#005FB8"));
    settings.setAccentColor(cobalt);
    EXPECT_NE(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark).accentDefault, cobalt);
    EXPECT_GE(
        Oklch::contrastRatio(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark).textAccentPrimary,
            fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark).bgLayer),
        7.0);

    settings.resetAccentColor();
    EXPECT_EQ(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Light).accentDefault,
        adapter::defaultAccent(false));
}

TEST(GalleryAccentSettingsTest, LegacyAndAdaptiveColorsSurviveColdStart)
{
    namespace adapter = fluent::gallery::GalleryUserTheme;
    const QString scope = qEnvironmentVariable("FLUENTQT_ACCENT_TEST_SCOPE");
    const QColor purple("#6750A4");
    if (scope.isEmpty()) {
        ASSERT_TRUE(QDir().mkpath(adapter::directory()));
        QFile file(adapter::filePath());
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        ASSERT_GT(file.write(R"({"light":{"accentDefault":"#6750A4"},"dark":{"accentDefault":"#6750A4"}})"), 0);
        file.close();
        for (const QString& phase : {QStringLiteral("upgrade"), QStringLiteral("reopen")}) {
            QProcess child;
            auto env = QProcessEnvironment::systemEnvironment();
            env.insert("FLUENTQT_ACCENT_TEST_SCOPE", QCoreApplication::applicationName());
            env.insert("FLUENTQT_ACCENT_TEST_PHASE", phase);
            child.setProcessEnvironment(env);
            child.setProcessChannelMode(QProcess::MergedChannels);
            child.start(QCoreApplication::applicationFilePath(),
                {QStringLiteral("--gtest_filter=GalleryAccentSettingsTest.LegacyAndAdaptiveColorsSurviveColdStart")});
            ASSERT_TRUE(child.waitForFinished(30000));
            ASSERT_EQ(child.exitCode(), 0) << child.readAll().constData();
        }
        return;
    }
    QCoreApplication::setApplicationName(scope);
    auto& settings = GallerySettings::instance();
    EXPECT_EQ(settings.accentSeedColor(), purple);
    if (qEnvironmentVariable("FLUENTQT_ACCENT_TEST_PHASE") == QLatin1String("upgrade")) {
        EXPECT_FALSE(settings.adaptiveAccentEnabled());
        EXPECT_EQ(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark).accentDefault, purple);
        ASSERT_TRUE(settings.setAdaptiveAccentEnabled(true));
    }
    EXPECT_TRUE(settings.adaptiveAccentEnabled());
    EXPECT_EQ(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark).accentDefault,
        Oklch::deriveAccentRamp(purple, true).accentDefault);
}

TEST_F(GalleryUserThemeAdapterTest, IndependentColorsSurviveModeChoiceAndRejectedWritesLeaveSettingsIntact)
{
    namespace adapter = fluent::gallery::GalleryUserTheme;
    ASSERT_TRUE(QDir().mkpath(adapter::directory()));
    QFile file(adapter::filePath());
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(R"({"light":{"accentDefault":"#AA4400"},"dark":{"accentDefault":"#FF9944"}})");
    file.close();
    const auto manual = adapter::apply();
    EXPECT_FALSE(manual.adaptive);
    EXPECT_FALSE(manual.seed.isValid());
    ASSERT_TRUE(adapter::saveAccent({{}, true}, false));
    EXPECT_TRUE(adapter::apply().adaptive);
    EXPECT_EQ(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Light).accentDefault, QColor("#AA4400"));
    EXPECT_EQ(fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark).accentDefault, QColor("#FF9944"));

    auto& settings = GallerySettings::instance();
    ASSERT_TRUE(settings.setAccentColor(QColor("#6750A4")));
    const QColor oldSeed = settings.accentSeedColor();
    const bool oldMode = settings.adaptiveAccentEnabled();
    const auto revision = fluent::ThemeRegistry::instance().revision();
    const QByteArray future(R"({"schemaVersion":999,"theme":"fluent","overrides":{}})");
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(future);
    file.close();
    QSignalSpy colorChanged(&settings, &GallerySettings::accentColorChanged);
    QSignalSpy modeChanged(&settings, &GallerySettings::adaptiveAccentEnabledChanged);
    EXPECT_FALSE(settings.setAccentColor(QColor("#E81123")));
    EXPECT_FALSE(settings.setAdaptiveAccentEnabled(!oldMode));
    EXPECT_FALSE(settings.resetAccentColor());
    EXPECT_EQ(settings.adaptiveAccentEnabled(), oldMode);
    EXPECT_EQ(settings.accentSeedColor(), oldSeed);
    EXPECT_EQ(fluent::ThemeRegistry::instance().revision(), revision);
    EXPECT_TRUE(colorChanged.isEmpty());
    EXPECT_TRUE(modeChanged.isEmpty());
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    EXPECT_EQ(file.readAll(), future);
}

TEST_F(GalleryUserThemeAdapterTest, VisualCheckAdaptiveAccentFlyout)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    if (tests::support::isHeadlessPlatform())
        GTEST_SKIP() << "Requires a native popup";
    SettingsPage page({});
    page.resize(960, 720);
    ASSERT_TRUE(tests::support::showAndFocusWidget(&page));
    auto* control = page.findChild<QWidget*>(QStringLiteral("gallerySettingsAccentControl"));
    ASSERT_TRUE(control);
    control->setFocus(Qt::TabFocusReason);
    QTest::keyClick(control, Qt::Key_Space);
    auto* flyout = page.findChild<fluent::dialogs_flyouts::Flyout*>();
    ASSERT_TRUE(flyout);
    ASSERT_TRUE(QTest::qWaitFor([&] { return flyout->isVisible(); }));
    auto* toggle = flyout->findChild<fluent::basicinput::ToggleSwitch*>();
    ASSERT_TRUE(toggle);
    auto* iface = QAccessible::queryAccessibleInterface(toggle);
    ASSERT_TRUE(iface);
    EXPECT_EQ(iface->text(QAccessible::Name), QStringLiteral("Adaptive contrast (OKLCH)"));
    EXPECT_TRUE(iface->state().checked);
    toggle->setFocus(Qt::TabFocusReason);
    QTest::keyClick(toggle, Qt::Key_Space);
    EXPECT_FALSE(iface->state().checked);
    EXPECT_FALSE(GallerySettings::instance().adaptiveAccentEnabled());
    if (tests::support::shouldCaptureVisualSnapshot()) {
        tests::support::VisualSnapshotOptions options;
        options.windowSize = flyout->size();
        EXPECT_TRUE(tests::support::captureVisualSnapshot(flyout, options));
    }
    QFile future(fluent::UserTheme::filePath());
    ASSERT_TRUE(future.open(QIODevice::WriteOnly));
    future.write(R"({"schemaVersion":999,"theme":"fluent","overrides":{}})");
    future.close();
    QTest::keyClick(toggle, Qt::Key_Space);
    EXPECT_FALSE(iface->state().checked);
    EXPECT_FALSE(GallerySettings::instance().adaptiveAccentEnabled());
    bool reported = false;
    for (auto* label : flyout->findChildren<QLabel*>())
        reported |= label->isVisible() && label->text().contains(QStringLiteral("save the accent"));
    EXPECT_TRUE(reported);
    if (tests::support::shouldCaptureVisualSnapshot()) {
        flyout->close();
        return;
    }
    qApp->exec();
}

TEST(GalleryWindowingSamplesTest, TitleBarSampleReservesTrailingCaptionSpace)
{

    const auto samples = fluent::gallery::windowingSamples(QStringLiteral("title-bar"));
    ASSERT_FALSE(samples.isEmpty());
    ASSERT_TRUE(static_cast<bool>(samples.first().createPreview));

    QScopedPointer<QWidget> preview(samples.first().createPreview(nullptr));
    ASSERT_FALSE(preview.isNull());
    preview->show();
    QApplication::processEvents();

    auto* titleBar = preview->findChild<TitleBar*>();
    ASSERT_NE(titleBar, nullptr);

    EXPECT_GT(titleBar->systemReservedTrailingWidth(), 0);
    EXPECT_EQ(titleBar->systemReservedLeadingWidth(), 0);
}

// Regression: a top-nav child flyout must still collapse on row click AFTER it was light-dismissed
// and reopened. The outgoing flyout's deferred deletion used to clear m_childFlyout out from under
// the freshly reopened flyout, so the next row click's closeChildFlyout() early-returned and the
// flyout stayed open over the navigated page. zh_CN: 顶部子浮窗在「轻关闭后再打开」时点击行仍须收起。
// 旧浮窗的延迟析构曾把 m_childFlyout 从刚重新打开的浮窗下清空,导致下次点击行时 closeChildFlyout() 提前返回,
// 浮窗滞留在已导航的页面上。
TEST_F(GalleryShellFrameworkTest, TopFlyoutRowClickDismissesAfterReopen)
{
    auto& settings = GallerySettings::instance();
    const auto previousStyle = settings.navigationStyle();
    settings.setNavigationStyle(GallerySettings::NavigationStyle::Top);
    GalleryWindow window;
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* navigationView = window.findChild<NavigationView*>(QStringLiteral("galleryNavigationView"));
    ASSERT_NE(navigationView, nullptr);
    ASSERT_NE(navigationView->mainChromeWidget(), nullptr);
    auto* collectionsButton = navigationView->mainChromeWidget()->findChild<Button*>(
        QStringLiteral("galleryTopNavigationButton_collections"));
    ASSERT_NE(collectionsButton, nullptr);

    auto openCollectionsFlyout = [&]() -> Popup* {
        QTest::mouseClick(collectionsButton, Qt::LeftButton);
        QApplication::processEvents();
        QTest::qWait(250); // let the entrance settle
        QApplication::processEvents();
        return visiblePopupByName(&window, QStringLiteral("galleryTopNavigationFlyout"));
    };

    // 1) Open the flyout, then light-dismiss it the way an outside press does: close() leaves the
    //    pane still tracking this popup (it is only cleared on deletion), mirroring the real path.
    Popup* first = openCollectionsFlyout();
    ASSERT_NE(first, nullptr);
    first->close();
    QApplication::processEvents();

    // 2) Reopen the SAME category. This deleteLater()s the old popup and creates a new one; the old
    //    popup's destroyed signal then fires and previously nulled the new popup's tracking pointer.
    Popup* second = openCollectionsFlyout();
    ASSERT_NE(second, nullptr);
    QPointer<Popup> secondPtr(second);
    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QApplication::processEvents();
    ASSERT_FALSE(secondPtr.isNull());
    ASSERT_TRUE(secondPtr->isVisible());

    // 3) Click a child row — the flyout must collapse and the route must change.
    auto* row = second->findChild<QWidget*>(QStringLiteral("galleryCompactNavigationFlyoutRow_tree-view"));
    ASSERT_NE(row, nullptr);
    QTest::mouseClick(row, Qt::LeftButton, Qt::NoModifier, row->rect().center());
    QApplication::processEvents();
    QTest::qWait(50);
    QApplication::processEvents();

    EXPECT_EQ(window.currentRouteId(), QStringLiteral("tree-view"));
    EXPECT_TRUE(secondPtr.isNull() || !secondPtr->isVisible())
        << "flyout stayed open after row click following a light-dismiss + "
           "reopen";

    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    settings.setNavigationStyle(previousStyle);
}

#ifdef FLUENT_QT_HAS_SPATIAL
TEST_F(GalleryShellFrameworkTest, PluginNavigationKeepsThreeLevelsInExpandedAndCompactModes)
{
    GalleryNavigationViewModel model;
    GalleryNavigationPane pane(model.mainPaneItems());
    pane.resize(260, 760);
    pane.show();
    pane.setSelectedRouteId(QStringLiteral("spatial-view"));
    auto* tree = navigationTree(&pane);
    ASSERT_NE(tree, nullptr);
    const auto plugins = pane.indexForRouteId(QStringLiteral("plugins"));
    const auto spatial = pane.indexForRouteId(QStringLiteral("spatial"));
    const auto view = pane.indexForRouteId(QStringLiteral("spatial-view"));
    ASSERT_TRUE(plugins.isValid());
    ASSERT_TRUE(spatial.isValid());
    ASSERT_TRUE(view.isValid());
    EXPECT_EQ(spatial.parent(), plugins);
    EXPECT_EQ(view.parent(), spatial);
    EXPECT_TRUE(tree->isExpanded(plugins));
    EXPECT_TRUE(tree->isExpanded(spatial));
    EXPECT_TRUE(routeVisibleInTree(&pane, QStringLiteral("spatial-view")));
    // Expanded indexes exist before their reveal clip reaches the child. Wait for the actual
    // row and selection bar to be visible before measuring both hierarchy insets.
    ASSERT_TRUE(QTest::qWaitFor([&] {
        const auto row = tree->visualRect(view);
        return tree->indexAt(row.center()) == view
            && qFuzzyCompare(tree->selectedIndicatorRect(1.0).height(), tree->selectionIndicatorStyle().height);
    }));
    tree->setIndicatorMotionAnimationEnabled(false);
    tree->setSelectionIndicatorVisible(true);
    pane.setSelectedRouteId(QStringLiteral("spatial"));
    QApplication::processEvents();
    EXPECT_NEAR(tree->selectedIndicatorRect(1.0).left(), tree->visualRect(spatial).left() + 23.0, 0.01);
    tree->setFocus();
    QTest::keyClick(tree, Qt::Key_Down);
    ASSERT_TRUE(QTest::qWaitFor([&] { return pane.selectedRouteId() == QStringLiteral("spatial-view"); }));
    EXPECT_EQ(tree->currentIndex(), view);
    EXPECT_EQ(tree->indicatorMotionCurrentIndex(), view);
    EXPECT_FALSE(tree->selectedIndicatorRect().isEmpty());
    EXPECT_NEAR(tree->selectedIndicatorRect().left(), tree->visualRect(view).left() + 68.0, 0.01);

    pane.setCompact(true);
    pane.setCompactVisualProgress(1.0);
    QApplication::processEvents();
    EXPECT_EQ(tree->currentIndex(), plugins);
    EXPECT_TRUE(routeVisibleInTree(&pane, QStringLiteral("plugins")));
    QSignalSpy activated(&pane, &GalleryNavigationPane::routeActivated);
    clickNavigationRoute(&pane, QStringLiteral("plugins"));
    auto* popup = visiblePopupByName(&pane, QStringLiteral("galleryCompactNavigationFlyout"));
    ASSERT_NE(popup, nullptr);
    auto* moduleRow = popup->findChild<QWidget*>("galleryCompactNavigationFlyoutRow_spatial");
    ASSERT_NE(moduleRow, nullptr);
    QTest::mouseClick(moduleRow, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor([&] {
        auto* current = visiblePopupByName(&pane, "galleryCompactNavigationFlyout");
        return current && current->findChild<QWidget*>("galleryCompactNavigationFlyoutRow_spatial-view");
    }));
    popup = visiblePopupByName(&pane, "galleryCompactNavigationFlyout");
    auto* viewRow = popup->findChild<QWidget*>("galleryCompactNavigationFlyoutRow_spatial-view");
    ASSERT_NE(viewRow, nullptr);
    QTest::qWait(200);
    QTest::mouseClick(viewRow, Qt::LeftButton);
    ASSERT_FALSE(activated.isEmpty());
    EXPECT_EQ(activated.last().first().toString(), QStringLiteral("spatial-view"));
    EXPECT_EQ(pane.selectedRouteId(), QStringLiteral("spatial-view"));
    EXPECT_EQ(tree->currentIndex(), plugins);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !visiblePopupByName(&pane, "galleryCompactNavigationFlyout"); }));
}

TEST_F(GalleryShellFrameworkTest, PluginTopNavigationDrillsDownAndSelectsTheRoot)
{
    GalleryNavigationViewModel model;
    fluent::gallery::GalleryTopNavigationPane pane(model.mainPaneItems());
    pane.resize(320, 48);
    pane.setSelectedRouteId(QStringLiteral("spatial-view"));
    pane.show();
    QApplication::processEvents();
    auto* plugins = pane.findChild<Button*>("galleryTopNavigationButton_plugins");
    ASSERT_NE(plugins, nullptr);
    EXPECT_TRUE(plugins->isChecked());
    EXPECT_TRUE(plugins->isVisible());
    EXPECT_TRUE(pane.rect().contains(plugins->geometry()));
    EXPECT_EQ(pane.findChild<Button*>("galleryTopNavigationButton_spatial"), nullptr);
    QSignalSpy activated(&pane, &fluent::gallery::GalleryTopNavigationPane::routeActivated);
    QTest::mouseClick(plugins, Qt::LeftButton);
    auto* popup = visiblePopupByName(&pane, "galleryTopNavigationFlyout");
    ASSERT_NE(popup, nullptr);
    auto* moduleRow = popup->findChild<QWidget*>("galleryCompactNavigationFlyoutRow_spatial");
    ASSERT_NE(moduleRow, nullptr);
    QTest::qWait(200);
    QTest::mouseClick(moduleRow, Qt::LeftButton);
    popup = visiblePopupByName(&pane, "galleryTopNavigationFlyout");
    ASSERT_NE(popup, nullptr);
    auto* viewRow = popup->findChild<QWidget*>("galleryCompactNavigationFlyoutRow_spatial-view");
    ASSERT_NE(viewRow, nullptr);
    QTest::qWait(200);
    QTest::mouseClick(viewRow, Qt::LeftButton);
    ASSERT_FALSE(activated.isEmpty());
    EXPECT_EQ(activated.last().first().toString(), QStringLiteral("spatial-view"));
    EXPECT_TRUE(plugins->isChecked());
    EXPECT_EQ(pane.selectedRouteId(), QStringLiteral("spatial-view"));
    EXPECT_EQ(visiblePopupByName(&pane, "galleryTopNavigationFlyout"), nullptr);
}
#endif

TEST_F(GalleryShellFrameworkTest, TopNavigationKeepsActiveCategoryVisibleAndOffersOverflow)
{
    GalleryNavigationViewModel model;
    fluent::gallery::GalleryTopNavigationPane pane(model.mainPaneItems());
    pane.resize(520, 48);
    pane.setSelectedRouteId("date-picker");
    pane.show();
    QApplication::processEvents();
    auto* current = pane.findChild<Button*>("galleryTopNavigationButton_date-time");
    auto* more = pane.findChild<Button*>("galleryTopNavigationMore");
    auto* windowing = pane.findChild<Button*>("galleryTopNavigationButton_windowing");
    ASSERT_NE(current, nullptr);
    ASSERT_NE(more, nullptr);
    ASSERT_NE(windowing, nullptr);
    EXPECT_TRUE(current->isChecked());
    EXPECT_EQ(current->text(), "Date & time");
    EXPECT_TRUE(current->isVisible());
    EXPECT_TRUE(more->isVisible());
    EXPECT_FALSE(windowing->isVisible());
    EXPECT_LE(more->geometry().right(), pane.width() - 1);
    QSignalSpy activated(&pane, &fluent::gallery::GalleryTopNavigationPane::routeActivated);
    QTest::mouseClick(more, Qt::LeftButton);
    auto* popup = visiblePopupByName(&pane, "galleryTopNavigationFlyout");
    ASSERT_NE(popup, nullptr);
    auto* row = popup->findChild<QWidget*>("galleryCompactNavigationFlyoutRow_windowing");
    ASSERT_NE(row, nullptr);
    QTest::mouseClick(row, Qt::LeftButton);
    QApplication::processEvents();
    ASSERT_EQ(activated.size(), 1);
    EXPECT_EQ(activated.first().first().toString(), "windowing");
    EXPECT_TRUE(windowing->isVisible());
    EXPECT_TRUE(windowing->isChecked());
    EXPECT_EQ(windowing->text(), "Windowing");
    EXPECT_FALSE(current->isChecked());
    EXPECT_TRUE(current->text().isEmpty());

    pane.resize(1180, 48);
    QApplication::processEvents();
    EXPECT_FALSE(more->isVisible());
    for (auto* button : pane.findChildren<Button*>()) {
        if (!button->objectName().startsWith("galleryTopNavigationButton_"))
            continue;
        EXPECT_TRUE(button->isVisible());
        EXPECT_FALSE(button->accessibleName().isEmpty());
        EXPECT_TRUE(pane.rect().contains(button->geometry()));
    }
    QTest::mouseClick(windowing, Qt::LeftButton);
    EXPECT_TRUE(windowing->isChecked()) << "Clicking the current category must keep it selected";
    auto* accessible = QAccessible::queryAccessibleInterface(current);
    ASSERT_NE(accessible, nullptr);
    ASSERT_NE(accessible->actionInterface(), nullptr);
    activated.clear();
    accessible->actionInterface()->doAction(QAccessibleActionInterface::toggleAction());
    ASSERT_EQ(activated.size(), 1);
    EXPECT_EQ(activated.first().first().toString(), "date-time");
    EXPECT_TRUE(current->isChecked());
    EXPECT_FALSE(windowing->isChecked());
    pane.setSelectedRouteId("home");
    EXPECT_EQ(activated.size(), 1) << "Synchronizing selection must not activate another route";
    activated.clear();
    QTest::keyClick(current, Qt::Key_Space);
    ASSERT_EQ(activated.size(), 1);
    EXPECT_EQ(activated.first().first().toString(), "date-time");
}
