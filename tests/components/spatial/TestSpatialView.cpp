#include <gtest/gtest.h>
#include <FluentQt/FluentQt.h>
#include <QAccessible>
#include <QApplication>
#include <QElapsedTimer>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsProxyWidget>
#include <QGraphicsOpacityEffect>
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QPointer>
#include <QPainter>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>
#include <QVBoxLayout>
#include <limits>
#include "SpatialTestEnvironment.h"
#include "compatibility/private/spatial/GraphicsEffectRegionCompat_p.h"
#include "compatibility/private/spatial/GraphicsProxyCacheCompat_p.h"
#include <QBackingStore>
#include <QGraphicsEffect>
#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/foundation/overlay/OverlayPresentation_p.h"
#include "components/spatial/SpatialSurface_p.h"

using fluent::spatial::SpatialItem;
using fluent::spatial::SpatialView;
using fluent::WidgetOwnership;
namespace {
class SpatialViewTest : public ::testing::Test {
protected:
    fluent::MotionPolicy::Mode previous;
    fluent::FluentElement::Theme theme;
    void SetUp() override
    {
        previous = fluent::MotionPolicy::instance().mode();
        theme = fluent::FluentElement::currentTheme();
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }
    void TearDown() override
    {
        fluent::MotionPolicy::instance().setMode(previous);
        fluent::FluentElement::setTheme(theme);
    }
};

TEST_F(SpatialViewTest, Contract_ProxyCacheRefreshesEmbeddedPixelsAndPreservesIdleCaching)
{
    class PaintedContent final : public QWidget {
    public:
        QColor color = Qt::red;
        int paints = 0;
        int repaintRequests = 0;

    protected:
        void paintEvent(QPaintEvent*) override
        {
            ++paints;
            QPainter painter(this);
            painter.fillRect(rect(), color);
        }
        bool event(QEvent* event) override
        {
            if (event->type() == QEvent::UpdateRequest)
                ++repaintRequests;
            return QWidget::event(event);
        }
    };

    for (const auto mode : {QGraphicsItem::NoCache, QGraphicsItem::ItemCoordinateCache}) {
        SCOPED_TRACE(int(mode));
        QGraphicsScene scene;
        auto* proxy = new compatibility::detail::GraphicsProxyCacheCompat;
        auto* content = new PaintedContent;
        content->setFixedSize(80, 60);
        proxy->setWidget(content);
        proxy->setCacheMode(mode);
        scene.addItem(proxy);
        scene.setSceneRect(0, 0, 80, 60);
        const auto render = [&] {
            QImage image(80, 60, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            scene.render(&painter);
            return image;
        };
        QApplication::processEvents();
        EXPECT_EQ(render().pixelColor(40, 30), QColor(Qt::red));
        content->color = Qt::blue;
        content->repaintRequests = 0;
        QEvent request(QEvent::UpdateRequest);
        QApplication::sendEvent(content, &request);
        EXPECT_EQ(content->repaintRequests, 1) << "The embedded widget must still receive its repaint request";
        EXPECT_EQ(proxy->cacheMode(), mode);
        EXPECT_EQ(render().pixelColor(40, 30), QColor(Qt::blue));
        if (mode == QGraphicsItem::ItemCoordinateCache) {
            const int paints = content->paints;
            for (int frame = 0; frame < 3; ++frame)
                EXPECT_EQ(render().pixelColor(40, 30), QColor(Qt::blue));
            EXPECT_EQ(content->paints, paints) << "Unchanged content must continue using the proxy cache";
        }
    }
}

TEST_F(SpatialViewTest, Contract_GraphicsEffectDirtyRegionReportsBackingStoreDamage)
{
    class Recorder final : public QGraphicsEffect {
    public:
        QWidget* source = nullptr;
        QList<QRegion> regions;

    protected:
        void draw(QPainter* painter) override
        {
            auto* store = source->backingStore();
            regions.append(
                compatibility::detail::graphicsEffectDirtyRegion(painter, store ? store->paintDevice() : nullptr));
            drawSource(painter);
        }
    };
    QWidget window;
    window.resize(260, 220);
    auto* host = new QWidget(&window);
    host->setGeometry(20, 30, 220, 170);
    auto* child = new QWidget(host);
    child->setGeometry(40, 50, 40, 30);
    auto* recorder = new Recorder;
    recorder->source = host;
    host->setGraphicsEffect(recorder);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    ASSERT_TRUE(QTest::qWaitFor([&] { return !recorder->regions.isEmpty(); }, 3000));
    QTest::qWait(100);

    // A descendant update reaches the effect as that descendant's area in host coordinates.
    recorder->regions.clear();
    child->update(QRect(2, 3, 10, 5));
    ASSERT_TRUE(QTest::qWaitFor([&] { return !recorder->regions.isEmpty(); }, 3000));
    const bool local = std::any_of(recorder->regions.cbegin(), recorder->regions.cend(), [](const QRegion& dirty) {
        return dirty.contains(QRect(42, 53, 10, 5)) && !dirty.contains(QPoint(180, 140));
    });
    EXPECT_TRUE(local) << "A child update must report its own area, not the whole effect source";
    for (const QRegion& dirty : recorder->regions)
        EXPECT_TRUE(dirty.isEmpty() || dirty.contains(QRect(42, 53, 10, 5))) << "Reported damage must cover the change";

    // QWidget::render has no backing-store mapping; callers must repaint everything.
    recorder->regions.clear();
    QImage image(host->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    host->render(&image);
    ASSERT_FALSE(recorder->regions.isEmpty());
    EXPECT_TRUE(recorder->regions.last().isEmpty());
    EXPECT_TRUE(compatibility::detail::graphicsEffectDirtyRegion(nullptr, nullptr).isEmpty());
}

TEST_F(SpatialViewTest, Contract_NormalizedNativeTileKeepsDamageSeparateFromSnapshots)
{
    QImage tile(160, 100, QImage::Format_ARGB32_Premultiplied);
    QImage backing(80, 50, QImage::Format_ARGB32_Premultiplied);
    backing.setDevicePixelRatio(0.5);
    QPainter painter(&tile);
    painter.translate(-30, -20);
    painter.paintEngine()->setSystemClip(QRect(10, 12, 40, 20));
    EXPECT_TRUE(compatibility::detail::graphicsEffectDirtyRegion(&painter, &backing).isEmpty());
    {
        compatibility::detail::ScopedNativeRasterDevice nativePass(&tile);
        EXPECT_EQ(compatibility::detail::graphicsEffectDirtyRegion(&painter, &backing), QRegion(QRect(40, 32, 40, 20)));
    }
    EXPECT_TRUE(compatibility::detail::graphicsEffectDirtyRegion(&painter, &backing).isEmpty());
}

TEST_F(SpatialViewTest, Contract_InheritsHostThemeAndRestoresCallerOverridesOnRelease)
{
    using fluent::FluentElement;
    SpatialView view;
    view.setProperty("fluentThemeOverride", int(FluentElement::Dark));
    auto* card = new fluent::layout::Card;
    auto* button = new fluent::basicinput::Button("Run", card);
    auto* item = view.addWidget(card);
    EXPECT_EQ(card->effectiveTheme(), FluentElement::Dark);
    EXPECT_EQ(button->effectiveTheme(), FluentElement::Dark);
    view.setSpatialEnabled(false);
    EXPECT_EQ(button->effectiveTheme(), FluentElement::Dark);
    view.setSpatialEnabled(true);
    view.setProperty("fluentThemeOverride", int(FluentElement::Light));
    view.onThemeUpdated();
    EXPECT_EQ(button->effectiveTheme(), FluentElement::Light);
    EXPECT_EQ(view.takeWidget(item), card);
    EXPECT_FALSE(card->property("fluentThemeOverride").isValid());
    card->setProperty("fluentThemeOverride", int(FluentElement::Dark));
    item = view.addWidget(card);
    EXPECT_EQ(card->effectiveTheme(), FluentElement::Dark);
    card->setProperty("fluentThemeOverride", int(FluentElement::Light));
    view.setProperty("fluentThemeOverride", int(FluentElement::Dark));
    view.onThemeUpdated();
    EXPECT_EQ(card->effectiveTheme(), FluentElement::Light);
    view.releaseItem(item);
    EXPECT_EQ(card->property("fluentThemeOverride").toInt(), int(FluentElement::Light));
    delete card;
}
TEST_F(SpatialViewTest, Contract_FlatCanvasFollowsHostTheme)
{
    using fluent::FluentElement;
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setSpatialEnabled(false);
    auto* card = new fluent::layout::Card;
    card->setFixedSize(160, 100);
    view.addWidget(card);
    view.resize(600, 360);
    view.show();
    for (const auto theme : {FluentElement::Dark, FluentElement::Light}) {
        view.setProperty("fluentThemeOverride", int(theme));
        view.onThemeUpdated();
        QApplication::processEvents();
        const QPixmap canvas = view.grab();
        const int inset = qRound(12 * canvas.devicePixelRatioF());
        EXPECT_EQ(canvas.toImage().pixelColor(inset, inset), view.themeColors().bgCanvas);
        EXPECT_EQ(card->effectiveTheme(), theme);
    }
}

TEST_F(SpatialViewTest, Contract_EmbeddedChartReadoutUsesPresentedWindow)
{
    QWidget window;
    window.resize(900, 650);
    auto* view = new SpatialView(&window);
    view->setGeometry(40, 50, 800, 540);
    view->setRenderMode(SpatialView::RenderMode::Raster);
    view->setPointerTrackingEnabled(false);
    auto* card = new fluent::layout::Card;
    card->setFixedSize(340, 300);
    auto* chart = new fluent::charts::DonutChart(card);
    chart->setGeometry(20, 16, 300, 230);
    chart->setLegendVisible(false);
    auto* model = new fluent::charts::ChartModel(card);
    model->setPoints({{0, 65}, {1, 35}}, {"Used", "Free"});
    chart->setModel(model);
    auto* item = view->addWidget(card, WidgetOwnership::Owned);
    item->setRotation(QVector3D(5, -12, 0));
    window.show();
    QApplication::processEvents();
    view->grab();
    chart->setCurrentPoint(0, 0);
    fluent::dialogs_flyouts::Popup* readout = nullptr;
    for (auto* widget : QApplication::allWidgets())
        if (widget->objectName() == "FluentChartReadout")
            readout = qobject_cast<fluent::dialogs_flyouts::Popup*>(widget);
    ASSERT_NE(readout, nullptr);
    ASSERT_TRUE(readout->isOpen());
    EXPECT_EQ(readout->parentWidget(), &window) << "A projected card is not the overlay's owning native window";
    EXPECT_TRUE(window.rect().contains(fluent::overlay::visibleCardGeometry(readout->geometry())));
    const QPoint firstPosition = readout->pos();
    item->setRotation(QVector3D(-10, 20, 0));
    ASSERT_TRUE(QTest::qWaitFor([&] { return readout->pos() != firstPosition; }, 1000));
    EXPECT_TRUE(window.rect().contains(fluent::overlay::visibleCardGeometry(readout->geometry())));
    chart->setCurrentPoint(0, 1);
    QApplication::processEvents();
    EXPECT_EQ(readout->parentWidget(), &window);
    view->setSpatialEnabled(false);
    QApplication::processEvents();
    chart->setCurrentPoint(0, 0);
    EXPECT_EQ(readout->parentWidget(), &window);
    view->hide();
    ASSERT_TRUE(QTest::qWaitFor([&] { return !readout->isOpen(); }, 1000));
}

TEST_F(SpatialViewTest, Contract_DeferredDeleteDoesNotInspectDestroyedScene)
{
    QWidget owner;
    for (int pass = 0; pass < 8; ++pass) {
        QPointer<SpatialView> view = new SpatialView(&owner);
        view->setRenderMode(SpatialView::RenderMode::Raster);
        QPointer<QWidget> card = new fluent::layout::Card;
        card->setFixedSize(200, 120);
        view->addWidget(card, WidgetOwnership::Owned);
        view->deleteLater();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        EXPECT_TRUE(view.isNull());
        EXPECT_TRUE(card.isNull());
    }
    QApplication::processEvents();
}

TEST_F(SpatialViewTest, Contract_NativeRevealRestoresTheWholeCanvasWithoutIdleRepaints)
{
    const QString unavailable = tests::support::nativeOpenGLUnavailableReason();
    if (!unavailable.isEmpty())
        GTEST_SKIP() << unavailable.toStdString();
    for (const auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        SCOPED_TRACE(int(theme));
        fluent::scrolling::ScrollView scroll;
        scroll.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto* content = new QWidget;
        auto* column = new QVBoxLayout(content);
        column->addSpacing(600);
        auto* view = new SpatialView(content);
        view->setProperty("fluentThemeOverride", int(theme));
        view->onThemeUpdated();
        view->setPointerTrackingEnabled(false);
        view->setFixedHeight(340);
        auto* card = new fluent::layout::Card;
        card->setFixedSize(180, 120);
        view->addWidget(card, WidgetOwnership::Owned);
        column->addWidget(view);
        column->addSpacing(600);
        scroll.setWidgetResizable(true);
        scroll.setWidget(content);
        scroll.resize(740, 540);
        scroll.show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&scroll));
        const int top = view->mapTo(content, QPoint()).y();
        const auto readFrame = [view] {
            auto* canvas = view->findChild<QGraphicsView*>();
            auto* gl = qobject_cast<QOpenGLWidget*>(canvas->viewport());
            if (!gl || !gl->isValid())
                return QImage();
            QImage image(gl->size() * gl->devicePixelRatioF(), QImage::Format_RGBA8888);
            gl->makeCurrent();
            gl->context()->functions()->glReadPixels(0, 0, image.width(), image.height(), GL_RGBA, GL_UNSIGNED_BYTE,
                image.bits());
            gl->doneCurrent();
            return image.mirrored();
        };
        for (int pass = 0; pass < 4; ++pass) {
            SCOPED_TRACE(pass);
            const bool fromAbove = pass % 2 == 0;
            scroll.verticalScrollBar()->setValue(fromAbove ? top + view->height() + 20 : 0);
            ASSERT_TRUE(QTest::qWaitFor([&] { return view->activeBackend() == SpatialView::Backend::Raster; }, 1000));
            scroll.verticalScrollBar()->setValue(
                fromAbove ? top + view->height() - 30 : top - scroll.viewport()->height() + 30);
            ASSERT_TRUE(QTest::qWaitFor([&] { return view->activeBackend() == SpatialView::Backend::OpenGL; }, 2000))
                << view->fallbackReason().toStdString();
            QTest::qWait(60);
            scroll.verticalScrollBar()->setValue(top - 40);
            QTest::qWait(100);
            // Read the existing FBO: repaint/grabFramebuffer would conceal exposure failures.
            const QImage actual = readFrame();
            ASSERT_FALSE(actual.isNull());
            const QColor background = view->themeColors().bgCanvas;
            for (int y : {0, actual.height() / 2, actual.height() - 1})
                for (int x : {0, actual.width() - 1})
                    EXPECT_EQ(actual.pixelColor(x, y), background) << "x=" << x << " y=" << y;
            for (int y : {0, actual.height() - 1})
                EXPECT_EQ(actual.pixelColor(actual.width() / 2, y), background);
            EXPECT_EQ(actual.pixelColor(actual.width() / 2, actual.height() / 2), card->themeColors().bgLayer);
        }
        auto* gl = view->findChild<QOpenGLWidget*>();
        ASSERT_NE(gl, nullptr);
        QSignalSpy frames(gl, &QOpenGLWidget::frameSwapped);
        QElapsedTimer quiet;
        quiet.start();
        const auto activity = QObject::connect(gl, &QOpenGLWidget::frameSwapped, gl, [&quiet] { quiet.restart(); });
        const bool settled = QTest::qWaitFor([&] { return quiet.elapsed() >= 200; }, 2000);
        QObject::disconnect(activity);
        ASSERT_TRUE(settled) << "Exposure recovery must settle instead of continuously repainting";
        frames.clear();
        QTest::qWait(120);
        EXPECT_EQ(frames.count(), 0) << "Exposure recovery must not start an idle repaint loop";
    }
}

TEST_F(SpatialViewTest, Contract_DefaultsAndNoOpSignals)
{
    static_assert(std::is_base_of<QWidget, SpatialView>::value, "Native widget host");
    static_assert(std::is_base_of<fluent::FluentElement, SpatialView>::value, "Fluent theme");
    static_assert(std::is_base_of<fluent::QMLPlus, SpatialView>::value, "Fluent layout");
    SpatialView view;
    EXPECT_EQ(view.cameraDistance(), 1000);
    EXPECT_EQ(view.zoom(), 1);
    EXPECT_TRUE(view.isSpatialEnabled());
    QSignalSpy distance(&view, &SpatialView::cameraDistanceChanged);
    QSignalSpy mode(&view, &SpatialView::spatialEnabledChanged);
    QSignalSpy backend(&view, &SpatialView::renderModeChanged);
    view.setCameraDistance(1000);
    view.setCameraDistance(std::numeric_limits<qreal>::quiet_NaN());
    EXPECT_EQ(distance.count(), 0);
    view.setCameraDistance(0);
    view.setCameraDistance(100);
    EXPECT_EQ(distance.count(), 1);
    EXPECT_EQ(view.cameraDistance(), 100);
    view.setSpatialEnabled(false);
    view.setSpatialEnabled(false);
    EXPECT_EQ(mode.count(), 1);
    view.setRenderMode(static_cast<SpatialView::RenderMode>(88));
    view.setRenderMode(SpatialView::RenderMode::Auto);
    EXPECT_EQ(backend.count(), 0);
}
TEST_F(SpatialViewTest, Contract_AnnotationPriorityPlacementAndAccessToCollapsedPins)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(560, 340);
    auto* board = new fluent::layout::Card;
    board->setFixedSize(420, 230);
    auto* item = view.addWidget(board, WidgetOwnership::Owned);
    ASSERT_TRUE(item);
    view.show();
    QApplication::processEvents();
    QSignalSpy selected(item, &SpatialItem::currentAnnotationChanged);
    QSignalSpy count(item, &SpatialItem::annotationCountChanged);
    EXPECT_EQ(item->addAnnotation({-1, 0}, "Invalid"), -1);
    EXPECT_EQ(item->addAnnotation({0, 1}, "   "), -1);
    EXPECT_EQ(item->addAnnotation({0, std::numeric_limits<qreal>::quiet_NaN()}, "Invalid"), -1);
    EXPECT_EQ(count.count(), 0);
    for (int i = 0; i < 11; ++i)
        ASSERT_EQ(item->addAnnotation({.5, .5}, "Sensor", i), i);
    EXPECT_EQ(count.count(), 11);
    EXPECT_EQ(item->annotationCount(), 11);
    EXPECT_TRUE(item->annotationRect(0).isEmpty());
    EXPECT_FALSE(item->annotationRect(10).isEmpty());
    item->setCurrentAnnotation(0);
    item->setCurrentAnnotation(0);
    item->setCurrentAnnotation(11);
    EXPECT_EQ(selected.count(), 1);
    const auto box = item->annotationRect(0);
    ASSERT_FALSE(box.isEmpty());
    EXPECT_TRUE(view.rect().contains(box.toAlignedRect()));
    EXPECT_FALSE(box.contains(item->annotationPosition(0)));
    for (int i = 0; i < item->annotationCount(); ++i)
        for (int j = i + 1; j < item->annotationCount(); ++j)
            EXPECT_FALSE(item->annotationRect(i).intersects(item->annotationRect(j)));
    item->setPosition({2, 1, 0});
    EXPECT_NEAR(item->annotationRect(0).x(), box.x() + 2, .01);
    EXPECT_NEAR(item->annotationRect(0).y(), box.y() + 1, .01);
    auto* canvas = view.findChild<QGraphicsView*>();
    ASSERT_TRUE(canvas);
    ASSERT_FALSE(item->annotationRect(10).isEmpty());
    const auto target = canvas->viewport()->mapFrom(&view, item->annotationRect(10).center().toPoint());
    QTest::mouseClick(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, target);
    EXPECT_EQ(item->currentAnnotation(), 10);
    view.setSpatialEnabled(false);
    EXPECT_TRUE(item->annotationRect(10).isEmpty());
    EXPECT_EQ(item->annotationPosition(10), QPointF(-1, -1));
    EXPECT_EQ(item->currentAnnotation(), 10);
    item->clearAnnotations();
    item->clearAnnotations();
    EXPECT_EQ(item->currentAnnotation(), -1);
    EXPECT_EQ(item->annotationCount(), 0);
    EXPECT_EQ(selected.count(), 3);
    EXPECT_EQ(count.count(), 12);
}

TEST_F(SpatialViewTest, Contract_AnnotationConsumesDoubleClickAndDisabledPressAboveButton)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(560, 340);
    auto* button = new fluent::basicinput::Button("Push");
    button->setFixedSize(420, 230);
    auto* back = view.addWidget(button, WidgetOwnership::Owned);
    ASSERT_TRUE(back);
    back->addAnnotation({.5, .5}, "Front");
    view.show();
    QApplication::processEvents();
    auto* canvas = view.findChild<QGraphicsView*>();
    ASSERT_TRUE(canvas);
    auto* viewport = canvas->viewport();
    QSignalSpy pressed(button, &fluent::basicinput::Button::pressed);
    QSignalSpy clicked(button, &fluent::basicinput::Button::clicked);
    const auto doubleClick = [&](SpatialItem* item) {
        const auto box = item->annotationRect(0);
        ASSERT_FALSE(box.isEmpty());
        const auto point = viewport->mapFrom(&view, box.center().toPoint());
        QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, point);
        QTest::mouseDClick(viewport, Qt::LeftButton, Qt::NoModifier, point);
        QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, point);
        EXPECT_EQ(pressed.count(), 0);
        EXPECT_EQ(clicked.count(), 0);
    };
    doubleClick(back);
    EXPECT_EQ(back->currentAnnotation(), 0);
    back->clearAnnotations();
    auto* card = new fluent::layout::Card;
    card->setFixedSize(38, 20);
    auto* front = view.addWidget(card, WidgetOwnership::Owned);
    ASSERT_TRUE(front);
    front->setPosition({0, 0, 10});
    front->addAnnotation({.5, .5}, "Disabled");
    card->setEnabled(false);
    doubleClick(front);
    EXPECT_EQ(front->currentAnnotation(), -1);
    QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, viewport->mapFrom(&view, QPoint(140, 170)));
    EXPECT_EQ(pressed.count(), 1);
    EXPECT_EQ(clicked.count(), 1);
}

TEST_F(SpatialViewTest, Contract_RayRespectsMenuModalAndAnnotationGestures)
{
    QWidget host;
    host.resize(560, 360);
    SpatialView view(&host);
    view.resize(host.size());
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    auto* button = new fluent::basicinput::Button("Background");
    button->setFixedSize(400, 200);
    auto* item = view.addWidget(button, WidgetOwnership::Owned);
    ASSERT_TRUE(item);
    item->addAnnotation({.5, .5}, "Reading");
    host.show();
    QApplication::processEvents();
    auto* canvas = view.findChild<QGraphicsView*>();
    ASSERT_TRUE(canvas);
    auto* viewport = canvas->viewport();
    const auto pin = viewport->mapFrom(&view, item->annotationPosition(0).toPoint());
    QSignalSpy hits(item, &SpatialItem::rayActivated);
    QSignalSpy clicks(button, &fluent::basicinput::Button::clicked);
    const QVector3D origin(0, 0, 1000), direction(0, 0, -1);
    const auto fire = [&] { return view.activateRay(origin, direction); };
    ASSERT_TRUE(fire());

    fluent::menus_toolbars::FluentMenu menu(QStringLiteral("Readings"), &host);
    menu.addAction(QStringLiteral("Pin"));
    menu.popup(host.mapToGlobal(QPoint(16, 16)));
    ASSERT_EQ(QApplication::activePopupWidget(), &menu);
    EXPECT_FALSE(fire());
    EXPECT_NE(item->rayIntersection(origin, direction), QPointF(-1, -1));
    menu.hide();

    fluent::dialogs_flyouts::Popup popup(&host);
    popup.setAnimationEnabled(false);
    popup.setModal(true);
    popup.open();
    ASSERT_TRUE(popup.isOpen());
    EXPECT_FALSE(fire());
    popup.close();
    QApplication::processEvents();

    QTest::mousePress(viewport, Qt::LeftButton, Qt::NoModifier, pin);
    EXPECT_FALSE(fire());
    QTest::mouseRelease(viewport, Qt::LeftButton, Qt::NoModifier, pin + QPoint(100, 0));
    EXPECT_EQ(item->currentAnnotation(), -1);
    QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, pin);
    EXPECT_EQ(item->currentAnnotation(), 0);
    EXPECT_EQ(clicks.count(), 0);
    EXPECT_EQ(hits.count(), 1);
    EXPECT_TRUE(fire());
    EXPECT_EQ(hits.count(), 2);
}

TEST_F(SpatialViewTest, Contract_AnnotationPinCyclesThroughCollapsedReadingsInInsertionOrder)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(560, 340);
    auto* card = new fluent::layout::Card;
    card->setFixedSize(420, 230);
    auto* item = view.addWidget(card, WidgetOwnership::Owned);
    ASSERT_TRUE(item);
    view.show();
    QApplication::processEvents();
    for (int i = 0; i < 12; ++i)
        item->addAnnotation({.5, .5}, QString::number(i), i);
    EXPECT_TRUE(item->annotationRect(0).isEmpty());
    auto* canvas = view.findChild<QGraphicsView*>();
    ASSERT_TRUE(canvas);
    const auto pin = canvas->viewport()->mapFrom(&view, item->annotationPosition(0).toPoint());
    for (int i = -1; i < 12; ++i) {
        QTest::mouseClick(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, pin);
        EXPECT_EQ(item->currentAnnotation(), i < 0 ? 11 : i);
        EXPECT_FALSE(item->annotationRect(item->currentAnnotation()).isEmpty());
    }
}

TEST_F(SpatialViewTest, Contract_AnnotationCollisionKeepsFractionalPinsInTheSamePixel)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(560, 340);
    auto* board = new fluent::layout::Card;
    board->setFixedSize(420, 230);
    auto* item = view.addWidget(board, WidgetOwnership::Owned);
    ASSERT_TRUE(item);
    view.show();
    QApplication::processEvents();
    item->addAnnotation({.5, .5}, "Center", 1);
    // The preferred label's protected edge is two logical pixels above its pin.
    item->addAnnotation({.5, .5 - 1.75 / board->height()}, "Outside");
    const auto center = item->annotationPosition(0);
    ASSERT_LT(item->annotationRect(0).bottom(), center.y());
    item->addAnnotation({.5, .5 - 2.25 / board->height()}, "Inside");
    EXPECT_EQ(item->annotationPosition(1).toPoint(), item->annotationPosition(2).toPoint());
    EXPECT_NEAR(item->annotationPosition(1).y() - item->annotationPosition(2).y(), .5, .001);
    EXPECT_GT(item->annotationRect(0).top(), center.y());
}

TEST_F(SpatialViewTest, Contract_AnnotationBlockedClusterRetainsEveryReading)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(800, 550);
    auto* board = new fluent::layout::Card;
    board->setFixedSize(680, 430);
    auto* item = view.addWidget(board, WidgetOwnership::Owned);
    ASSERT_TRUE(item);
    view.show();
    QApplication::processEvents();
    constexpr int count = 400;
    for (int i = 0; i < count; ++i)
        item->addAnnotation({.5, .5}, "Pin", i);
    for (int x : {-14, 0, 14})
        for (int y : {-14, 0, 14})
            if (x || y)
                item->addAnnotation({.5 + double(x) / board->width(), .5 + double(y) / board->height()}, "H", -1);
    ASSERT_EQ(item->annotationCount(), count + 8);
    auto* canvas = view.findChild<QGraphicsView*>();
    ASSERT_TRUE(canvas);
    const auto point = item->annotationPosition(0);
    const auto pin = canvas->viewport()->mapFrom(&view, point.toPoint());
    for (int i = 0; i < count; ++i) {
        EXPECT_EQ(item->annotationPosition(i), point);
        EXPECT_TRUE(item->annotationRect(i).isEmpty());
    }
    for (int index : {count - 1, 0, 1}) {
        QTest::mouseClick(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, pin);
        EXPECT_EQ(item->currentAnnotation(), index);
        EXPECT_TRUE(item->annotationRect(index).isEmpty());
    }
}

TEST_F(SpatialViewTest, Contract_AnnotationBatchKeepsReadsAndSignalsSynchronous)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(560, 340);
    auto* card = new fluent::layout::Card;
    card->setFixedSize(420, 230);
    auto* item = view.addWidget(card, WidgetOwnership::Owned);
    ASSERT_TRUE(item);
    view.show();
    QApplication::processEvents();
    int changes = 0;
    QObject::connect(item, &SpatialItem::annotationCountChanged, &view, [&](int count) {
        EXPECT_EQ(count, ++changes);
        if (count == 400)
            EXPECT_FALSE(item->annotationRect(count - 1).isEmpty());
    });
    for (int i = 0; i < 400; ++i)
        item->addAnnotation({(i % 20) / 19., (i / 20) / 19.}, "Pin", i);
    EXPECT_EQ(changes, 400);
    EXPECT_NEAR(item->annotationPosition(399).x() - item->annotationPosition(0).x(), 420, .01);
    item->setCurrentAnnotation(0);
    EXPECT_FALSE(item->annotationRect(0).isEmpty());
}

TEST_F(SpatialViewTest, Contract_HidingViewOrParentSuspendsRaysAndLabelsUntilShown)
{
    QWidget host;
    host.resize(560, 340);
    SpatialView view(&host);
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(host.size());
    auto* card = new fluent::layout::Card;
    card->setFixedSize(420, 230);
    auto* item = view.addWidget(card, WidgetOwnership::Owned);
    ASSERT_TRUE(item);
    item->addAnnotation({.5, .5}, "Pin");
    item->setCurrentAnnotation(0);
    const QVector3D origin(0, 0, 1000), direction(0, 0, -1);
    QSignalSpy hits(item, &SpatialItem::rayActivated);
    host.show();
    QApplication::processEvents();
    ASSERT_TRUE(view.activateRay(origin, direction));
    ASSERT_FALSE(item->annotationRect(0).isEmpty());
    for (QWidget* target : {static_cast<QWidget*>(&view), &host}) {
        target->hide();
        EXPECT_FALSE(view.activateRay(origin, direction));
        EXPECT_EQ(item->rayIntersection(origin, direction), QPointF(-1, -1));
        EXPECT_EQ(item->annotationPosition(0), QPointF(-1, -1));
        EXPECT_TRUE(item->annotationRect(0).isEmpty());
        EXPECT_EQ(hits.count(), 1);
        target->show();
        EXPECT_EQ(item->currentAnnotation(), 0);
        EXPECT_FALSE(item->annotationRect(0).isEmpty());
        EXPECT_NE(item->rayIntersection(origin, direction), QPointF(-1, -1));
    }
    EXPECT_TRUE(view.activateRay(origin, direction));
    EXPECT_EQ(hits.count(), 2);
}

TEST_F(SpatialViewTest, Contract_AnnotationLayoutSharesBoundsAndReclaimsSpaceOnRemoval)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.resize(640, 420);
    auto* a = view.addWidget(new fluent::layout::Card, WidgetOwnership::Owned);
    auto* b = view.addWidget(new fluent::layout::Card, WidgetOwnership::Owned);
    a->widget()->setFixedSize(220, 110);
    b->widget()->setFixedSize(220, 110);
    view.show();
    QApplication::processEvents();
    a->addAnnotation({.5, .5}, "A");
    b->addAnnotation({.5, .5}, "B");
    EXPECT_FALSE(a->annotationRect(0).isEmpty());
    EXPECT_FALSE(b->annotationRect(0).isEmpty());
    EXPECT_FALSE(a->annotationRect(0).intersects(b->annotationRect(0)));
    b->setVisible(false);
    EXPECT_TRUE(b->annotationRect(0).isEmpty());
    view.releaseItem(a);
    b->setVisible(true);
    EXPECT_FALSE(b->annotationRect(0).isEmpty());
    b->setPosition({5000, 0, 0});
    EXPECT_EQ(b->annotationPosition(0), QPointF(-1, -1));
    EXPECT_FALSE(view.activateRay({5000, 0, 1000}, {0, 0, -1}));
    b->setPosition({0, 0, 0});
    EXPECT_FALSE(b->annotationRect(0).isEmpty());
    view.setSpatialEnabled(false);
    EXPECT_TRUE(b->annotationRect(0).isEmpty());
    view.setSpatialEnabled(true);
    EXPECT_FALSE(b->annotationRect(0).isEmpty());
}

TEST_F(SpatialViewTest, Contract_RayAndLabelsUseResizedSheetBeforeTheNextEventTurn)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(640, 420);
    auto* board = new fluent::layout::Card;
    board->setFixedSize(248, 268);
    auto* item = view.addWidget(board, WidgetOwnership::Owned);
    view.show();
    QApplication::processEvents();
    const QVector3D origin(0, 0, 1000);
    const QVector3D direction(0, 0, -1);
    QSignalSpy hits(item, &SpatialItem::rayActivated);
    board->setFixedSize(420, 230);
    ASSERT_TRUE(view.activateRay(origin, direction));
    ASSERT_EQ(hits.count(), 1);
    EXPECT_LT(QLineF(hits.at(0).at(0).toPointF(), QPointF(210, 115)).length(), .01);
    board->setFixedSize(280, 180);
    EXPECT_LT(QLineF(item->rayIntersection(origin, direction), QPointF(140, 90)).length(), .01);
    item->addAnnotation({.75, .5}, "A");
    const auto first = item->annotationPosition(0);
    board->setFixedSize(400, 220);
    EXPECT_NEAR(item->annotationPosition(0).x() - first.x(), 30, .01);
    EXPECT_NEAR(item->projectedPolygon().boundingRect().width(), 400, 1);
    EXPECT_EQ(board->minimumSize(), QSize(400, 220));
    EXPECT_EQ(board->maximumSize(), QSize(400, 220));
}

TEST_F(SpatialViewTest, Contract_RayHitsNearestTransformedSheetAndRespectsFallback)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(640, 420);
    auto* back = view.addWidget(new fluent::layout::Card, WidgetOwnership::Owned);
    auto* front = view.addWidget(new fluent::layout::Card, WidgetOwnership::Owned);
    back->widget()->setFixedSize(240, 160);
    front->widget()->setFixedSize(180, 120);
    front->setPosition({12, 18, 130});
    front->setPivot({.25, .75});
    front->setScale(.8);
    front->setRotation({12, 28, -3});
    view.show();
    QApplication::processEvents();
    const QVector3D origin(0, 0, 1000);
    const auto direction = front->position() - origin;
    QSignalSpy hit(front, &SpatialItem::rayActivated);
    QSignalSpy behind(back, &SpatialItem::rayActivated);
    EXPECT_FALSE(view.activateRay(origin, {}));
    EXPECT_FALSE(view.activateRay(origin, -direction));
    EXPECT_FALSE(view.activateRay(origin, {std::numeric_limits<float>::infinity(), 0, -1}));
    EXPECT_FALSE(view.activateRay(origin, {5000, 0, -1}));
    EXPECT_EQ(back->rayIntersection(origin, {1, 0, 0}), QPointF(-1, -1));
    EXPECT_TRUE(view.activateRay(origin, direction));
    ASSERT_EQ(hit.count(), 1);
    EXPECT_LT(QLineF(hit.at(0).at(0).toPointF(), QPointF(45, 90)).length(), .01);
    EXPECT_EQ(behind.count(), 0);
    front->widget()->setEnabled(false);
    EXPECT_FALSE(view.activateRay(origin, direction));
    EXPECT_EQ(behind.count(), 0);
    front->setVisible(false);
    EXPECT_TRUE(view.activateRay(origin, direction));
    EXPECT_EQ(behind.count(), 1);
    view.setSpatialEnabled(false);
    EXPECT_FALSE(view.activateRay(origin, direction));
    EXPECT_EQ(back->rayIntersection(origin, direction), QPointF(-1, -1));
    view.setSpatialEnabled(true);
    QObject::connect(back, &SpatialItem::rayActivated, &view, [&] { view.releaseItem(back); });
    EXPECT_TRUE(view.activateRay(origin, direction));
    EXPECT_EQ(view.itemCount(), 1);
}

TEST_F(SpatialViewTest, Contract_PositionScaleAndCameraHaveIndependentGeometry)
{
    SpatialView view;
    view.resize(600, 500);
    auto* widget = new fluent::layout::Card;
    widget->setFixedSize(200, 100);
    auto* item = view.addWidget(widget, WidgetOwnership::Owned);
    ASSERT_NE(item, nullptr);
    view.show();
    QTest::qWait(40);
    const auto original = item->projectedPolygon().boundingRect();
    EXPECT_NEAR(original.width(), 200, 2);
    item->setPosition({25, -10, 500});
    auto bounds = item->projectedPolygon().boundingRect();
    EXPECT_NEAR(bounds.width(), 400, 2);
    EXPECT_NEAR(bounds.center().x() - original.center().x(), 50, 2);
    EXPECT_NEAR(bounds.center().y() - original.center().y(), -20, 2);
    view.setCameraDistance(2000);
    EXPECT_NEAR(item->projectedPolygon().boundingRect().width(), 200.0 * 4 / 3, 2);
    item->setScale(.5);
    EXPECT_NEAR(item->projectedPolygon().boundingRect().width(), 100.0 * 4 / 3, 2);
    view.hide();
}
TEST_F(SpatialViewTest, Contract_ItemNormalizationVisibilityAndCameraClipping)
{
    SpatialView view;
    auto* card = new fluent::layout::Card;
    card->resize(200, 120);
    auto* item = view.addWidget(card, WidgetOwnership::Owned);
    QSignalSpy position(item, &SpatialItem::positionChanged);
    QSignalSpy scale(item, &SpatialItem::scaleChanged);
    QSignalSpy rotation(item, &SpatialItem::rotationChanged);
    item->setPosition({});
    item->setPosition({std::numeric_limits<float>::infinity(), 0, 0});
    EXPECT_EQ(position.count(), 0);
    item->setScale(0);
    item->setScale(.05);
    EXPECT_EQ(scale.count(), 1);
    item->setRotation({0, 360, 0});
    EXPECT_EQ(rotation.count(), 0);
    item->setPivot({-1, 2});
    EXPECT_EQ(item->pivot(), QPointF(0, 1));
    item->setPosition({0, 0, 2000});
    EXPECT_TRUE(item->projectedPolygon().isEmpty());
    item->setPosition({});
    EXPECT_FALSE(item->projectedPolygon().isEmpty());
    item->setVisible(false);
    EXPECT_TRUE(item->projectedPolygon().isEmpty());
    view.setSpatialEnabled(false);
    EXPECT_TRUE(card->isHidden());
    item->setVisible(true);
    EXPECT_FALSE(card->isHidden());
}
TEST_F(SpatialViewTest, Contract_SurfacePropertiesNormalizeAndPreserveContent)
{
    SpatialView view;
    auto* card = new fluent::layout::Card;
    card->setFixedSize(200, 120);
    auto* item = view.addWidget(card, WidgetOwnership::Owned);
    QSignalSpy intensity(item, &SpatialItem::surfaceIntensityChanged);
    QSignalSpy lift(item, &SpatialItem::hoverLiftChanged);
    EXPECT_EQ(item->surfaceIntensity(), 0);
    EXPECT_EQ(item->hoverLift(), 0);
    item->setSurfaceIntensity(-1);
    item->setHoverLift(-1);
    item->setSurfaceIntensity(std::numeric_limits<qreal>::quiet_NaN());
    item->setHoverLift(std::numeric_limits<qreal>::infinity());
    EXPECT_EQ(intensity.count(), 0);
    EXPECT_EQ(lift.count(), 0);
    item->setSurfaceIntensity(2);
    item->setSurfaceIntensity(1);
    item->setHoverLift(32);
    item->setHoverLift(16);
    EXPECT_EQ(intensity.count(), 1);
    EXPECT_EQ(lift.count(), 1);
    EXPECT_EQ(item->surfaceIntensity(), 1);
    EXPECT_EQ(item->hoverLift(), 16);
    for (bool spatial : {false, true, false}) {
        view.setSpatialEnabled(spatial);
        EXPECT_EQ(item->widget(), card);
        EXPECT_EQ(card->size(), QSize(200, 120));
        EXPECT_EQ(card->graphicsEffect(), nullptr);
        EXPECT_EQ(item->position(), QVector3D());
        EXPECT_EQ(item->surfaceIntensity(), 1);
        EXPECT_EQ(item->hoverLift(), 16);
    }
}

TEST_F(SpatialViewTest, Contract_ShadowSpansMatchRoundedCornerFalloffAtRestAndOnHover)
{
    fluent::layout::Card theme;
    fluent::spatial::SpatialSurfaceDecoration shadow(nullptr);
    constexpr qreal radius = 6;
    for (const auto size : {QSizeF(119, 75), QSizeF(10, 9), QSizeF(151, 82)}) {
        const QRectF card(QPointF(), size);
        shadow.configure(size, 1, radius, theme.themeColorsRef(), false);
        const auto bounds = shadow.boundingRect();
        for (const qreal dpr : {1.0, 1.25, 2.0}) {
            for (const bool raised : {false, true, false}) {
                shadow.setRaised(raised ? 1 : 0);
                QImage image(qCeil(bounds.width() * dpr), qCeil(bounds.height() * dpr),
                    QImage::Format_ARGB32_Premultiplied);
                image.setDevicePixelRatio(dpr);
                image.fill(Qt::transparent);
                QPainter painter(&image);
                painter.translate(-bounds.topLeft());
                shadow.paint(&painter, nullptr, nullptr);
                painter.end();

                // Compare the shadow outside the separate rim against the per-pixel signed distance formula.
                for (int y = 0; y < image.height(); y += 3) {
                    for (int x = 0; x < image.width(); x += 3) {
                        const QPointF point = bounds.topLeft() + QPointF((x + .5) / dpr, (y + .5) / dpr);
                        if (card.adjusted(-2, -2, 2, 2).contains(point))
                            continue;
                        const auto distance = [&](qreal offset) {
                            const qreal dx = std::abs(point.x() - card.center().x()) - card.width() / 2 + radius;
                            const qreal dy = std::abs(point.y() - card.center().y() - offset) - card.height() / 2
                                + radius;
                            return std::hypot(std::max(dx, 0.0), std::max(dy, 0.0)) + std::min(std::max(dx, dy), 0.0)
                                - radius;
                        };
                        const qreal cast = .125 * std::erfc(distance(raised ? 12 : 5) / (raised ? 18 : 10));
                        const qreal contact = .08 * std::erfc(distance(1.5) / 2.4);
                        ASSERT_EQ(qAlpha(image.pixel(x, y)), qRound(255 * (1 - (1 - cast) * (1 - contact))))
                            << "x=" << x << ", y=" << y << ", dpr=" << dpr << ", raised=" << raised;
                    }
                }
            }
        }
    }
}

TEST_F(SpatialViewTest, Contract_SurfaceShadowPreservesContentAndRespondsToTheme)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(500, 360);
    auto* card = new fluent::layout::Card;
    card->setFixedSize(200, 120);
    auto* item = view.addWidget(card, WidgetOwnership::Owned);
    view.show();
    QTest::qWait(40);
    for (const auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        view.setProperty("fluentThemeOverride", int(theme));
        view.onThemeUpdated();
        item->setSurfaceIntensity(0);
        QApplication::processEvents();
        const QPixmap plain = view.grab();
        item->setSurfaceIntensity(.75);
        QApplication::processEvents();
        const QPixmap raised = view.grab();
        const QRectF bounds = item->projectedPolygon().boundingRect();
        const auto pixel = [](const QPixmap& pixmap, const QPointF& point) {
            return pixmap.toImage().pixelColor(qRound(point.x() * pixmap.devicePixelRatioF()),
                qRound(point.y() * pixmap.devicePixelRatioF()));
        };
        EXPECT_EQ(pixel(plain, bounds.center()), pixel(raised, bounds.center()));
        const QPointF below(bounds.center().x(), bounds.bottom() + 7);
        EXPECT_LT(pixel(raised, below).lightness(), pixel(plain, below).lightness());
        const QPointF rim(bounds.center().x(), bounds.top() + 1);
        if (theme == fluent::FluentElement::Dark)
            EXPECT_GT(pixel(raised, rim).lightness(), pixel(plain, rim).lightness());
    }
}

TEST_F(SpatialViewTest, Contract_ProjectedShadowNeverOverpaintsCardContents)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(500, 360);
    auto* card = new fluent::layout::Card;
    card->setFixedSize(220, 150);
    auto* item = view.addWidget(card, WidgetOwnership::Owned);
    item->setRotation(QVector3D(-6, -16, 0));
    item->setPosition(QVector3D(24, 44, 160));
    view.show();
    QTest::qWait(40);
    for (const auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        view.setProperty("fluentThemeOverride", int(theme));
        view.onThemeUpdated();
        for (bool cache : {true, false}) {
            SCOPED_TRACE(cache ? "cached" : "uncached");
            view.setCacheEnabled(cache);
            item->setSurfaceIntensity(0);
            QApplication::processEvents();
            const QPixmap plain = view.grab();
            item->setSurfaceIntensity(.75);
            QApplication::processEvents();
            const QPixmap raised = view.grab();
            const QPointF center = item->projectedPolygon().boundingRect().center();
            const QPoint pixel(qRound(center.x() * plain.devicePixelRatioF()),
                qRound(center.y() * plain.devicePixelRatioF()));
            EXPECT_EQ(plain.toImage().pixelColor(pixel), raised.toImage().pixelColor(pixel));
        }
    }
}

TEST_F(SpatialViewTest, Contract_SurfaceHoverFreezesDuringPointerInputAndSettles)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(500, 360);
    auto* card = new fluent::layout::Card;
    card->setFixedSize(220, 160);
    auto* button = new fluent::basicinput::Button("Advance", card);
    button->setGeometry(25, 50, 170, 36);
    auto* item = view.addWidget(card, WidgetOwnership::Owned);
    item->setSurfaceIntensity(.75);
    view.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&view));
    auto* canvas = view.findChild<QGraphicsView*>();
    ASSERT_NE(canvas, nullptr);
    // QWidget mouseMove uses the real cursor on native platforms, whose moves
    // may coalesce. Use Qt's window input path and record a neutral baseline.
    const auto move = [&](const QPoint& point) {
        QTest::mouseMove(view.windowHandle(), canvas->viewport()->mapTo(&view, point));
    };
    move(QPoint(5, 5));
    const QPointF rest = item->projectedPolygon().boundingRect().center();
    item->setHoverLift(8);
    const auto hit = [&] {
        return canvas->mapFromScene(
            card->graphicsProxyWidget()->mapToScene(button->mapTo(card, button->rect().center())));
    };
    move(hit());
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return bool(item->projectedPolygon().boundingRect().center().y() < rest.y() - 7); }, 1000))
        << "restY=" << rest.y() << " currentY=" << item->projectedPolygon().boundingRect().center().y()
        << " proxyUnderMouse=" << card->graphicsProxyWidget()->isUnderMouse()
        << " viewportUnderMouse=" << canvas->viewport()->underMouse() << " active=" << view.isActiveWindow();
    QSignalSpy clicked(button, &fluent::basicinput::Button::clicked);
    const QPoint down = hit();
    QTest::mousePress(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, down);
    const QPolygonF held = item->projectedPolygon();
    QTest::qWait(220);
    EXPECT_EQ(item->projectedPolygon(), held);
    QTest::mouseRelease(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, down);
    EXPECT_EQ(clicked.count(), 1);
    EXPECT_EQ(item->position(), QVector3D());
    move(QPoint(5, 5));
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return bool(std::abs(item->projectedPolygon().boundingRect().center().y() - rest.y()) < 1); }, 1000));
    view.setSpatialEnabled(false);
    QTest::mouseClick(button, Qt::LeftButton);
    EXPECT_EQ(clicked.count(), 2);
}

TEST_F(SpatialViewTest, Contract_OwnershipReleaseAndTakeInBothModes)
{
    for (bool spatial : {true, false}) {
        QWidget original;
        auto view = std::make_unique<SpatialView>();
        view->setSpatialEnabled(spatial);
        QPointer<QWidget> borrowed = new QWidget;
        QPointer<QWidget> owned = new QWidget;
        auto* reparented = new QWidget(&original);
        view->addWidget(borrowed);
        view->addWidget(owned, WidgetOwnership::Owned);
        view->addWidget(reparented, WidgetOwnership::Reparented);
        view.reset();
        EXPECT_FALSE(borrowed.isNull());
        EXPECT_EQ(borrowed->parentWidget(), nullptr);
        EXPECT_TRUE(owned.isNull());
        EXPECT_EQ(reparented->parentWidget(), &original);
        delete borrowed.data();
        SpatialView taking;
        QPointer<QWidget> transferred = new QWidget;
        auto* item = taking.addWidget(transferred, WidgetOwnership::Owned);
        EXPECT_EQ(taking.takeWidget(item), transferred.data());
        EXPECT_EQ(taking.itemCount(), 0);
        EXPECT_FALSE(transferred.isNull());
        delete transferred.data();

        auto* button = new fluent::basicinput::Button;
        int clicks = 0;
        QObject::connect(button, &fluent::basicinput::Button::clicked, &taking, [&] { ++clicks; });
        item = taking.addWidget(button, WidgetOwnership::Owned);
        taking.takeWidget(item);
        button->click();
        EXPECT_EQ(clicks, 1);
        delete button;
    }
}
TEST_F(SpatialViewTest, Contract_TakeAllowsCountHandlerToDestroyTheHost)
{
    for (const auto ownership : {WidgetOwnership::Borrowed, WidgetOwnership::Owned, WidgetOwnership::Reparented}) {
        QWidget original;
        QPointer<SpatialView> view = new SpatialView;
        QPointer<QWidget> widget = new fluent::basicinput::Button("Transferred", &original);
        QPointer<SpatialItem> item = view->addWidget(widget, ownership);
        int notifications = 0;
        QObject::connect(view, &SpatialView::itemCountChanged, view, [&](int count) {
            EXPECT_EQ(count, 0);
            ++notifications;
            delete view.data();
        });
        EXPECT_EQ(view->takeWidget(item), widget.data());
        EXPECT_EQ(notifications, 1);
        EXPECT_TRUE(view.isNull());
        EXPECT_TRUE(item.isNull());
        ASSERT_FALSE(widget.isNull());
        EXPECT_EQ(widget->parentWidget(), nullptr);
        delete widget.data();
    }
}
TEST_F(SpatialViewTest, Contract_AddReturnsNullWhenTheCountHandlerDestroysTheHost)
{
    for (const auto ownership : {WidgetOwnership::Borrowed, WidgetOwnership::Owned, WidgetOwnership::Reparented}) {
        QWidget original;
        QPointer<SpatialView> view = new SpatialView;
        QPointer<QWidget> widget = new fluent::basicinput::Button("Added", &original);
        QObject::connect(view, &SpatialView::itemCountChanged, view, [&](int count) {
            EXPECT_EQ(count, 1);
            delete view.data();
        });
        EXPECT_EQ(view->addWidget(widget, ownership), nullptr);
        EXPECT_TRUE(view.isNull());
        if (ownership == WidgetOwnership::Owned) {
            EXPECT_TRUE(widget.isNull());
        } else {
            ASSERT_FALSE(widget.isNull());
            EXPECT_EQ(widget->parentWidget(), ownership == WidgetOwnership::Reparented ? &original : nullptr);
            delete widget.data();
        }
    }
}
TEST_F(SpatialViewTest, Contract_ReleaseAllowsCountHandlerToDestroyTheHost)
{
    QPointer<SpatialView> view = new SpatialView;
    QPointer<QWidget> widget = new fluent::basicinput::Button("Owned");
    QPointer<SpatialItem> item = view->addWidget(widget, WidgetOwnership::Owned);
    QObject::connect(view, &SpatialView::itemCountChanged, view, [&](int) { delete view.data(); });
    view->releaseItem(item);
    EXPECT_TRUE(view.isNull());
    EXPECT_TRUE(item.isNull());
    EXPECT_TRUE(widget.isNull());
}
TEST_F(SpatialViewTest, Contract_ContentDestructionDetachesBeforeCountNotification)
{
    for (const bool spatial : {false, true}) {
        for (const bool destroyHost : {false, true}) {
            SCOPED_TRACE(spatial);
            SCOPED_TRACE(destroyHost);
            QPointer<SpatialView> view = new SpatialView;
            view->setRenderMode(SpatialView::RenderMode::Raster);
            view->setSpatialEnabled(spatial);
            QPointer<QWidget> widget = new QWidget;
            QPointer<SpatialItem> item = view->addWidget(widget);
            QPointer<QGraphicsProxyWidget> proxy = widget->graphicsProxyWidget();
            EXPECT_EQ(!proxy.isNull(), spatial);
            QSignalSpy destroyed(widget, &QObject::destroyed);
            int notifications = 0;
            QObject::connect(view, &SpatialView::itemCountChanged, view, [&](int count) {
                ++notifications;
                EXPECT_EQ(count, 0);
                EXPECT_TRUE(view->items().isEmpty());
                EXPECT_TRUE(item.isNull() || item->widget() == nullptr);
                if (destroyHost)
                    delete view.data();
            });
            delete widget.data();
            EXPECT_EQ(view->itemCount(), 0);
            EXPECT_EQ(notifications, 0);
            EXPECT_EQ(destroyed.count(), 1);
            EXPECT_TRUE(widget.isNull());
            EXPECT_TRUE(proxy.isNull());
            QCoreApplication::processEvents();
            EXPECT_EQ(notifications, 1);
            EXPECT_EQ(view.isNull(), destroyHost);
            if (view)
                EXPECT_EQ(view->itemCount(), 0);
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            EXPECT_TRUE(item.isNull());
            EXPECT_EQ(notifications, 1);
            delete view.data();
        }
    }
    SpatialView view;
    auto* first = new QWidget;
    auto* second = new QWidget;
    view.addWidget(first);
    view.addWidget(second);
    QSignalSpy changes(&view, &SpatialView::itemCountChanged);
    delete first;
    delete second;
    EXPECT_EQ(view.itemCount(), 0);
    EXPECT_TRUE(changes.isEmpty());
    QCoreApplication::processEvents();
    ASSERT_EQ(changes.size(), 1);
    EXPECT_EQ(changes.at(0).at(0).toInt(), 0);
}
TEST_F(SpatialViewTest, Contract_DeferredModeChangeKeepsOnlyTheLatestRequest)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.setPointerTrackingEnabled(false);
    view.resize(640, 400);
    auto* button = new fluent::basicinput::Button("Hold");
    button->setFixedSize(160, 48);
    auto* item = view.addWidget(button, WidgetOwnership::Owned);
    view.show();
    QTest::qWait(30);
    auto* canvas = view.findChild<QGraphicsView*>();
    auto* pending = view.findChild<QTimer*>(QStringLiteral("spatialModeChangeTimer"));
    ASSERT_NE(canvas, nullptr);
    ASSERT_NE(pending, nullptr);
    const QPoint hit = canvas->viewport()->mapFrom(&view, item->projectedPolygon().boundingRect().center().toPoint());
    QSignalSpy changed(&view, &SpatialView::spatialEnabledChanged);
    QTest::mousePress(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
    ASSERT_NE(canvas->scene()->mouseGrabberItem(), nullptr);
    view.setSpatialEnabled(false);
    EXPECT_TRUE(pending->isActive());
    view.setSpatialEnabled(true);
    EXPECT_FALSE(pending->isActive());
    QTest::mouseRelease(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
    QTest::qWait(50);
    EXPECT_TRUE(view.isSpatialEnabled());
    EXPECT_EQ(changed.count(), 0);

    QTest::mousePress(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
    ASSERT_NE(canvas->scene()->mouseGrabberItem(), nullptr);
    view.setSpatialEnabled(false);
    view.setSpatialEnabled(true);
    view.setSpatialEnabled(false);
    EXPECT_TRUE(view.isSpatialEnabled());
    QTest::mouseRelease(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
    ASSERT_TRUE(QTest::qWaitFor([&] { return bool(!view.isSpatialEnabled()); }, 1000));
    EXPECT_EQ(changed.count(), 1);
    EXPECT_FALSE(pending->isActive());
}
TEST_F(SpatialViewTest, Contract_HidingAGrabbedSceneCompletesThePendingModeChange)
{
    SpatialView view;
    view.setRenderMode(SpatialView::RenderMode::Raster);
    view.resize(640, 400);
    auto* button = new fluent::basicinput::Button("Hold");
    button->setFixedSize(160, 48);
    auto* item = view.addWidget(button, WidgetOwnership::Owned);
    view.show();
    QTest::qWait(30);
    auto* canvas = view.findChild<QGraphicsView*>();
    auto* pending = view.findChild<QTimer*>(QStringLiteral("spatialModeChangeTimer"));
    ASSERT_NE(canvas, nullptr);
    ASSERT_NE(pending, nullptr);
    const QPoint hit = canvas->viewport()->mapFrom(&view, item->projectedPolygon().boundingRect().center().toPoint());
    QTest::mousePress(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
    ASSERT_NE(canvas->scene()->mouseGrabberItem(), nullptr);
    view.setSpatialEnabled(false);
    view.hide();
    EXPECT_EQ(canvas->scene()->mouseGrabberItem(), nullptr);
    ASSERT_TRUE(QTest::qWaitFor([&] { return bool(!view.isSpatialEnabled()); }, 1000));
    EXPECT_EQ(canvas->scene()->mouseGrabberItem(), nullptr);
    EXPECT_FALSE(pending->isActive());
    EXPECT_EQ(item->widget(), button);
    QTest::mouseRelease(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
    view.show();
    QTest::qWait(30);
    QSignalSpy clicked(button, &fluent::basicinput::Button::clicked);
    QTest::mouseClick(button, Qt::LeftButton);
    EXPECT_EQ(clicked.count(), 1);
}
TEST_F(SpatialViewTest, Contract_ContentDestructionDuplicateAndUnsupportedInputs)
{
    SpatialView view;
    auto* widget = new QWidget;
    auto* item = view.addWidget(widget);
    EXPECT_EQ(view.addWidget(widget), item);
    view.setSpatialEnabled(false);
    EXPECT_EQ(view.addWidget(widget), item);
    EXPECT_EQ(view.itemCount(), 1);
    delete widget;
    EXPECT_EQ(view.itemCount(), 0);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_EQ(view.addWidget(nullptr), nullptr);
    EXPECT_EQ(view.addWidget(&view), nullptr);
    QOpenGLWidget unsupported;
    EXPECT_EQ(view.addWidget(&unsupported), nullptr);
    EXPECT_EQ(unsupported.parentWidget(), nullptr);
}
TEST_F(SpatialViewTest, Contract_AccessibilityFlatModePreservesControlsAndValues)
{
    SpatialView view;
    auto* slider = new fluent::basicinput::Slider(Qt::Horizontal);
    slider->setAccessibleName(QStringLiteral("Application-owned progress"));
    slider->setRange(0, 100);
    slider->setValue(73);
    auto* item = view.addWidget(slider, WidgetOwnership::Owned);
    view.setSpatialEnabled(false);
    EXPECT_EQ(item->widget(), slider);
    EXPECT_EQ(slider->value(), 73);
    EXPECT_TRUE(view.isAncestorOf(slider));
    auto* accessible = QAccessible::queryAccessibleInterface(slider);
    ASSERT_NE(accessible, nullptr);
    EXPECT_EQ(accessible->role(), QAccessible::Slider);
    EXPECT_EQ(accessible->text(QAccessible::Name), QStringLiteral("Application-owned progress"));
    view.setSpatialEnabled(true);
    EXPECT_EQ(slider->value(), 73);
    EXPECT_EQ(item->widget(), slider);
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Reduced);
    EXPECT_FALSE(view.isSpatialEnabled());
    view.setSpatialEnabled(true);
    EXPECT_FALSE(view.isSpatialEnabled());
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    EXPECT_FALSE(view.isSpatialEnabled());
    view.setSpatialEnabled(true);
    fluent::FluentElement::setTheme(fluent::FluentElement::HighContrast);
    view.onThemeUpdated();
    EXPECT_FALSE(view.isSpatialEnabled());
}
TEST_F(SpatialViewTest, Contract_ProjectedPointerInputAndTabReturnToNative)
{
    SpatialView view;
    view.resize(640, 440);
    view.setPointerTrackingEnabled(false);
    auto* button = new fluent::basicinput::Button(QStringLiteral("Run"));
    button->setFixedSize(160, 48);
    auto* item = view.addWidget(button, WidgetOwnership::Owned);
    item->setRotation({12, -24, 8});
    item->setPosition({20, 10, 60});
    QSignalSpy clicks(button, &fluent::basicinput::Button::clicked);
    view.show();
    QTest::qWait(50);
    auto* canvas = view.findChild<QGraphicsView*>();
    ASSERT_NE(canvas, nullptr);
    const QPoint hit = canvas->viewport()->mapFrom(&view, item->projectedPolygon().boundingRect().center().toPoint());
    QTest::mouseClick(canvas->viewport(), Qt::LeftButton, Qt::NoModifier, hit);
    EXPECT_EQ(clicks.count(), 1);
    QTest::keyClick(canvas, Qt::Key_Tab);
    EXPECT_FALSE(view.isSpatialEnabled());
    EXPECT_TRUE(view.isAncestorOf(button));
    view.hide();
}
TEST_F(SpatialViewTest, Contract_KeyboardExitBeforePointerInputPreservesExplicitCursor)
{
    SpatialView view;
    view.resize(640, 440);
    auto* button = new fluent::basicinput::Button(QStringLiteral("Open"));
    button->setCursor(Qt::PointingHandCursor);
    button->setFixedSize(180, 48);
    view.addWidget(button, WidgetOwnership::Owned);
    view.show();
    QApplication::processEvents();
    auto* canvas = view.findChild<QGraphicsView*>();
    QTest::keyClick(canvas, Qt::Key_Escape);
    EXPECT_FALSE(view.isSpatialEnabled());
    EXPECT_TRUE(view.isAncestorOf(button));
    EXPECT_EQ(button->cursor().shape(), Qt::PointingHandCursor);
    QSignalSpy clicks(button, &fluent::basicinput::Button::clicked);
    QTest::mouseClick(button, Qt::LeftButton);
    EXPECT_EQ(clicks.count(), 1);
}
TEST_F(SpatialViewTest, Contract_PresentationSwitchPreservesGeometryAndNativeContentIsNotClipped)
{
    SpatialView view;
    view.resize(640, 480);
    view.setPointerTrackingEnabled(false);
    auto* card = new fluent::layout::Card;
    card->setFixedSize(320, 280);
    auto* item = view.addWidget(card, WidgetOwnership::Owned);
    item->setPosition({20, 15, 70});
    item->setRotation({12, -22, 0});
    view.show();
    QTest::qWait(50);
    const auto projection = item->projectedPolygon().boundingRect();
    view.setSpatialEnabled(false);
    QTest::qWait(50);
    auto* flat = view.findChild<fluent::scrolling::ScrollView*>();
    ASSERT_NE(flat, nullptr);
    ASSERT_NE(flat->contentWidget(), nullptr);
    EXPECT_GE(flat->contentWidget()->width(), card->width() + 48);
    EXPECT_GE(flat->contentWidget()->height(), card->height() + 48);
    const QRect rect(card->mapTo(flat->viewport(), QPoint()), card->size());
    EXPECT_TRUE(flat->viewport()->rect().contains(rect));
    EXPECT_TRUE(card->isVisible());
    view.setSpatialEnabled(true);
    QTest::qWait(50);
    const auto restored = item->projectedPolygon().boundingRect();
    EXPECT_NEAR(restored.center().x(), projection.center().x(), 1);
    EXPECT_NEAR(restored.center().y(), projection.center().y(), 1);
    EXPECT_NEAR(restored.width(), projection.width(), 1);
    EXPECT_NEAR(restored.height(), projection.height(), 1);
    view.hide();
}
TEST_F(SpatialViewTest, Contract_WindowsOpenGLOrExplainedFallbackAndBackendSwitch)
{
    const QString unavailable = tests::support::nativeOpenGLUnavailableReason();
    SpatialView view;
    auto* slider = new fluent::basicinput::Slider(Qt::Horizontal);
    slider->setValue(42);
    view.addWidget(slider, WidgetOwnership::Owned);
    view.setRenderMode(SpatialView::RenderMode::OpenGL);
    view.show();
    ASSERT_TRUE(QTest::qWaitFor([&] {
        return view.activeBackend() == SpatialView::Backend::OpenGL || !view.fallbackReason().isEmpty();
    }));
    if (view.activeBackend() == SpatialView::Backend::OpenGL)
        EXPECT_FALSE(view.rendererName().isEmpty());
    if (!unavailable.isEmpty()) {
        EXPECT_EQ(view.activeBackend(), SpatialView::Backend::Raster);
        EXPECT_EQ(view.findChild<QOpenGLWidget*>(), nullptr);
        const QString failure = view.fallbackReason();
        view.setSpatialEnabled(false);
        QApplication::processEvents();
        view.setSpatialEnabled(true);
        ASSERT_TRUE(QTest::qWaitFor([&] { return view.fallbackReason() == failure; }));
        EXPECT_EQ(view.findChild<QOpenGLWidget*>(), nullptr);
    }
    view.setRenderMode(SpatialView::RenderMode::Raster);
    ASSERT_TRUE(QTest::qWaitFor([&] {
        return view.activeBackend() == SpatialView::Backend::Raster && view.fallbackReason().isEmpty();
    }));
    EXPECT_EQ(slider->value(), 42);
    EXPECT_EQ(view.itemCount(), 1);
    auto* motion = view.findChild<QTimer*>(QStringLiteral("spatialMotionTimer"));
    ASSERT_NE(motion, nullptr);
    view.hide();
    EXPECT_FALSE(motion->isActive());
}

TEST_F(SpatialViewTest, Contract_HiddenInitializationDefersOpenGLUntilShown)
{
    SpatialView view;
    view.resize(480, 320);
    EXPECT_EQ(view.findChild<QOpenGLWidget*>(), nullptr);
    view.setRenderMode(SpatialView::RenderMode::OpenGL);
    view.setSpatialEnabled(false);
    view.setSpatialEnabled(true);
    QTest::qWait(20);
    EXPECT_EQ(view.findChild<QOpenGLWidget*>(), nullptr);
    EXPECT_EQ(view.activeBackend(), SpatialView::Backend::Raster);

    const auto backendReady = [&] {
        return view.activeBackend() == SpatialView::Backend::OpenGL || !view.fallbackReason().isEmpty();
    };
    view.show();
    ASSERT_TRUE(QTest::qWaitFor(backendReady));
    RecordProperty("backend", view.activeBackend() == SpatialView::Backend::OpenGL ? "OpenGL" : "Raster");
    RecordProperty("renderer", view.rendererName().toStdString());
    RecordProperty("fallback", view.fallbackReason().toStdString());
    view.hide();
    view.setRenderMode(SpatialView::RenderMode::Raster);
    ASSERT_TRUE(QTest::qWaitFor([&] { return view.findChild<QOpenGLWidget*>() == nullptr; }));
    view.setRenderMode(SpatialView::RenderMode::OpenGL);
    QTest::qWait(20);
    EXPECT_EQ(view.findChild<QOpenGLWidget*>(), nullptr);
    view.show();
    ASSERT_TRUE(QTest::qWaitFor(backendReady));
}

TEST_F(SpatialViewTest, Contract_AncestorCaptureAndClippingAdaptBackendWithoutChangingRequest)
{
    QWidget host;
    host.resize(600, 420);
    auto* view = new SpatialView(&host);
    view->setGeometry(20, 20, 480, 320);
    auto* slider = new fluent::basicinput::Slider(Qt::Horizontal);
    slider->setValue(42);
    auto* item = view->addWidget(slider, WidgetOwnership::Owned);
    item->setRotation(QVector3D(4, -10, 0));
    auto* effect = new QGraphicsOpacityEffect(&host);
    effect->setOpacity(.9);
    host.setGraphicsEffect(effect);
    host.show();
    QTest::qWait(30);
    EXPECT_EQ(view->renderMode(), SpatialView::RenderMode::Auto);
    EXPECT_EQ(view->activeBackend(), SpatialView::Backend::Raster);
    EXPECT_EQ(view->findChild<QOpenGLWidget*>(), nullptr);
    EXPECT_TRUE(view->isSpatialEnabled());

    const auto backendReady = [&] {
        return view->activeBackend() == SpatialView::Backend::OpenGL || !view->fallbackReason().isEmpty();
    };
    effect->setEnabled(false);
    ASSERT_TRUE(QTest::qWaitFor(backendReady));
    const bool hasOpenGL = view->activeBackend() == SpatialView::Backend::OpenGL;
    for (int pass = 0; pass < 2; ++pass) {
        // Clipping can change through ancestor movement without a hide event.
        view->move(20, host.height() + 20);
        ASSERT_TRUE(QTest::qWaitFor([&] { return view->findChild<QOpenGLWidget*>() == nullptr; }));
        EXPECT_EQ(view->renderMode(), SpatialView::RenderMode::Auto);
        view->move(20, 20);
        ASSERT_TRUE(QTest::qWaitFor(backendReady));
        if (hasOpenGL)
            EXPECT_EQ(view->activeBackend(), SpatialView::Backend::OpenGL);
        effect->setEnabled(true);
        ASSERT_TRUE(QTest::qWaitFor([&] { return view->findChild<QOpenGLWidget*>() == nullptr; }));
        EXPECT_EQ(view->activeBackend(), SpatialView::Backend::Raster);
        effect->setEnabled(false);
        ASSERT_TRUE(QTest::qWaitFor(backendReady));
    }
    EXPECT_EQ(slider->value(), 42);
    EXPECT_EQ(view->items().first(), item);
    EXPECT_EQ(item->rotation(), QVector3D(4, -10, 0));
    EXPECT_TRUE(view->isSpatialEnabled());
}
} // namespace
