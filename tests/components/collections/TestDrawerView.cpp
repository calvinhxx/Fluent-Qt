#include <gtest/gtest.h>

#include <QApplication>
#include <QCoreApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPointer>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTest>
#include <QVBoxLayout>
#include <QWidget>

#include "compatibility/QtCompat.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/QMLPlus.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/foundation/overlay/OverlayScrim.h"
#include "components/basicinput/Button.h"
#include "components/basicinput/ToggleSwitch.h"
#include "components/collections/DrawerView.h"
#include "components/collections/FlipView.h"
#include "components/collections/ListView.h"
#include "components/layout/Divider.h"
#include "components/scrolling/ScrollView.h"
#include "components/status_info/Avatar.h"
#include "components/status_info/InfoBadge.h"
#include "components/textfields/Label.h"
#include "components/windowing/WindowBackdrop.h"
#include <QScrollBar>
#include "QtTestEnvironment.h"

using fluent::basicinput::Button;
using fluent::basicinput::ToggleSwitch;
using fluent::collections::DrawerView;
using fluent::textfields::Label;
using fluent::WidgetOwnership;

namespace {

using Edge = fluent::AnchorLayout::Edge;

class DrawerTestWindow : public QWidget, public fluent::FluentElement {
public:
    using QWidget::QWidget;

    void onThemeUpdated() override
    {
        QPalette palette = this->palette();
        palette.setColor(QPalette::Window, themeColors().bgCanvas);
        setPalette(palette);
        setAutoFillBackground(true);
    }
};

class ContentPane : public QWidget, public fluent::FluentElement {
public:
    explicit ContentPane(const QString& title, QWidget* parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(80, 60);
        setAutoFillBackground(true);

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 16, 16, 16);
        auto* label = new Label(title, this);
        label->setFluentTypography(Typography::FontRole::Subtitle);
        layout->addWidget(label);
        layout->addStretch();
        onThemeUpdated();
    }

    QSize sizeHint() const override { return QSize(220, 180); }
    QSize minimumSizeHint() const override { return QSize(90, 70); }

    void onThemeUpdated() override
    {
        QPalette palette = this->palette();
        palette.setColor(QPalette::Window, themeColors().bgLayerAlt);
        setPalette(palette);
    }
};

class DrawerDemoContent : public QWidget {
public:
    explicit DrawerDemoContent(QWidget* parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(260, 210);

        auto* layout = new fluent::AnchorLayout();
        setLayout(layout);

        auto* title = new Label(QStringLiteral("Drawer actions"), this);
        title->setFluentTypography(Typography::FontRole::Subtitle);

        auto* description = new Label(QStringLiteral("Adjust quick settings, then apply or reset the drawer state."),
            this);
        description->setWordWrap(true);
        description->setTextElideMode(Qt::ElideRight);

        auto* notificationLabel = new Label(QStringLiteral("Notifications"), this);
        auto* notificationSwitch = new ToggleSwitch(this);
        notificationSwitch->setOnContent(QStringLiteral("On"));
        notificationSwitch->setOffContent(QStringLiteral("Off"));
        notificationSwitch->setIsOn(true);

        auto* compactLabel = new Label(QStringLiteral("Compact mode"), this);
        auto* compactSwitch = new ToggleSwitch(this);
        compactSwitch->setOnContent(QStringLiteral("On"));
        compactSwitch->setOffContent(QStringLiteral("Off"));

        auto* status = new Label(QStringLiteral("Ready"), this);
        status->setTextElideMode(Qt::ElideRight);

        auto* resetButton = new Button(QStringLiteral("Reset"), this);
        resetButton->setFixedSize(76, 32);

        auto* applyButton = new Button(QStringLiteral("Apply"), this);
        applyButton->setFluentStyle(Button::Accent);
        applyButton->setFixedSize(76, 32);

        fluent::AnchorLayout::Anchors titleAnchors;
        titleAnchors.left = {this, Edge::Left, 20};
        titleAnchors.top = {this, Edge::Top, 18};
        titleAnchors.right = {this, Edge::Right, -20};
        layout->addAnchoredWidget(title, titleAnchors);

        fluent::AnchorLayout::Anchors descriptionAnchors;
        descriptionAnchors.left = {this, Edge::Left, 20};
        descriptionAnchors.top = {title, Edge::Bottom, 6};
        descriptionAnchors.right = {this, Edge::Right, -20};
        layout->addAnchoredWidget(description, descriptionAnchors);

        fluent::AnchorLayout::Anchors notificationLabelAnchors;
        notificationLabelAnchors.left = {this, Edge::Left, 20};
        notificationLabelAnchors.top = {description, Edge::Bottom, 16};
        layout->addAnchoredWidget(notificationLabel, notificationLabelAnchors);

        fluent::AnchorLayout::Anchors notificationAnchors;
        notificationAnchors.left = {notificationLabel, Edge::Left, 0};
        notificationAnchors.top = {notificationLabel, Edge::Bottom, 4};
        layout->addAnchoredWidget(notificationSwitch, notificationAnchors);

        fluent::AnchorLayout::Anchors compactLabelAnchors;
        compactLabelAnchors.left = {notificationSwitch, Edge::Left, 0};
        compactLabelAnchors.top = {notificationSwitch, Edge::Bottom, 12};
        layout->addAnchoredWidget(compactLabel, compactLabelAnchors);

        fluent::AnchorLayout::Anchors compactAnchors;
        compactAnchors.left = {compactLabel, Edge::Left, 0};
        compactAnchors.top = {compactLabel, Edge::Bottom, 4};
        layout->addAnchoredWidget(compactSwitch, compactAnchors);

        fluent::AnchorLayout::Anchors applyAnchors;
        applyAnchors.right = {this, Edge::Right, -20};
        applyAnchors.bottom = {this, Edge::Bottom, -18};
        layout->addAnchoredWidget(applyButton, applyAnchors);

        fluent::AnchorLayout::Anchors resetAnchors;
        resetAnchors.right = {applyButton, Edge::Left, -8};
        resetAnchors.bottom = {applyButton, Edge::Bottom, 0};
        layout->addAnchoredWidget(resetButton, resetAnchors);

        fluent::AnchorLayout::Anchors statusAnchors;
        statusAnchors.left = {this, Edge::Left, 20};
        statusAnchors.right = {resetButton, Edge::Left, -12};
        statusAnchors.verticalCenter = {applyButton, Edge::VCenter, 0};
        layout->addAnchoredWidget(status, statusAnchors);

        auto updateStatus = [status, notificationSwitch, compactSwitch]() {
            status->setText(QStringLiteral("%1 / %2")
                    .arg(notificationSwitch->isOn() ? QStringLiteral("Notify on") : QStringLiteral("Notify off"))
                    .arg(compactSwitch->isOn() ? QStringLiteral("Compact") : QStringLiteral("Detailed")));
        };

        QObject::connect(notificationSwitch, &ToggleSwitch::toggled, status, updateStatus);
        QObject::connect(compactSwitch, &ToggleSwitch::toggled, status, updateStatus);
        QObject::connect(applyButton, &Button::clicked, status, [status]() {
            status->setText(QStringLiteral("Applied"));
        });
        QObject::connect(resetButton, &Button::clicked, status, [notificationSwitch, compactSwitch, updateStatus]() {
            notificationSwitch->setIsOn(true);
            compactSwitch->setIsOn(false);
            updateStatus();
        });

        updateStatus();
    }

    QSize sizeHint() const override { return QSize(320, 260); }
    QSize minimumSizeHint() const override { return QSize(260, 210); }
};

class PressProbe : public QWidget {
public:
    int presses = 0;

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        ++presses;
        QWidget::mousePressEvent(event);
    }
};

void showAndProcess(QWidget& widget)
{
    widget.show();
    QApplication::processEvents();
}

void processEvents()
{
    QApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QApplication::processEvents();
}

void prepareWindow(DrawerTestWindow& window, const QSize& size = QSize(800, 600))
{
    window.resize(size);
    window.onThemeUpdated();
    showAndProcess(window);
}

void openWithoutAnimation(DrawerView& drawer)
{
    drawer.setAnimationEnabled(false);
    drawer.open();
    processEvents();
}

void sendMouse(QWidget* target,
    QEvent::Type type,
    const QPoint& localPos,
    Qt::MouseButton button,
    Qt::MouseButtons buttons)
{
    FLUENT_MAKE_MOUSE_EVENT(event, type, target, localPos, button, buttons, Qt::NoModifier);
    QApplication::sendEvent(target, &event);
    processEvents();
}

int renderedCenterAlpha(QWidget* widget)
{
    QImage image(widget->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    widget->render(&painter);
    painter.end();
    return QColor::fromRgba(image.pixel(image.width() / 2, image.height() / 2)).alpha();
}

int renderedAlphaAt(QWidget* widget, const QPoint& point)
{
    QImage image(widget->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    widget->render(&painter);
    painter.end();
    return QColor::fromRgba(image.pixel(point)).alpha();
}

} // namespace

class DrawerViewTest : public ::testing::Test {
protected:
    static void SetUpTestSuite()
    {
        qRegisterMetaType<fluent::collections::DrawerView::DrawerEdge>("fluent::collections::DrawerView::DrawerEdge");
        qRegisterMetaType<fluent::collections::DrawerView::ClosePolicy>("fluent::collections::DrawerView::ClosePolicy");
    }

    void SetUp() override
    {
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    }

    void TearDown() override
    {
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }
};

TEST_F(DrawerViewTest, DefaultPropertiesAndInheritance)
{
    DrawerView drawer;

    EXPECT_FALSE(drawer.isOpen());
    EXPECT_EQ(drawer.position(), 0.0);
    EXPECT_EQ(drawer.edge(), DrawerView::DrawerEdge::Left);
    EXPECT_GT(drawer.drawerLength(), 0);
    EXPECT_EQ(drawer.availableMargins(), QMargins());
    EXPECT_TRUE(drawer.isModal());
    EXPECT_TRUE(drawer.isDim());
    EXPECT_TRUE(drawer.isInteractive());
    EXPECT_TRUE(drawer.isAnimationEnabled());
    EXPECT_EQ(drawer.outerCornerRadius(), 8);
    EXPECT_TRUE(drawer.closePolicy() & DrawerView::CloseOnPressOutside);
    EXPECT_TRUE(drawer.closePolicy() & DrawerView::CloseOnEscape);
    EXPECT_FALSE(drawer.isVisible());
    EXPECT_FALSE(drawer.sizeHint().isEmpty());
    EXPECT_FALSE(drawer.minimumSizeHint().isEmpty());
    EXPECT_NE(dynamic_cast<QWidget*>(&drawer), nullptr);
    EXPECT_NE(dynamic_cast<fluent::FluentElement*>(&drawer), nullptr);
    EXPECT_NE(dynamic_cast<fluent::QMLPlus*>(&drawer), nullptr);
}

TEST_F(DrawerViewTest, DuplicatePropertyValuesSuppressSignals)
{
    DrawerView drawer;
    QSignalSpy edgeSpy(&drawer, &DrawerView::edgeChanged);
    QSignalSpy lengthSpy(&drawer, &DrawerView::drawerLengthChanged);
    QSignalSpy positionSpy(&drawer, &DrawerView::positionChanged);
    QSignalSpy modalSpy(&drawer, &DrawerView::modalChanged);
    QSignalSpy dimSpy(&drawer, &DrawerView::dimChanged);
    QSignalSpy interactiveSpy(&drawer, &DrawerView::interactiveChanged);
    QSignalSpy dragMarginSpy(&drawer, &DrawerView::dragMarginChanged);
    QSignalSpy radiusSpy(&drawer, &DrawerView::outerCornerRadiusChanged);
    QSignalSpy availableMarginsSpy(&drawer, &DrawerView::availableMarginsChanged);

    drawer.setEdge(DrawerView::DrawerEdge::Right);
    drawer.setEdge(DrawerView::DrawerEdge::Right);
    EXPECT_EQ(edgeSpy.count(), 1);

    drawer.setDrawerLength(280);
    drawer.setDrawerLength(280);
    EXPECT_EQ(lengthSpy.count(), 1);

    drawer.setAvailableMargins(QMargins(1, 2, 3, 4));
    drawer.setAvailableMargins(QMargins(1, 2, 3, 4));
    drawer.setAvailableMargins(QMargins(-1, -2, -3, -4));
    drawer.setAvailableMargins(QMargins());
    EXPECT_EQ(availableMarginsSpy.count(), 2);

    drawer.setPosition(0.25);
    drawer.setPosition(0.25);
    EXPECT_EQ(positionSpy.count(), 1);

    drawer.setModal(false);
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setDim(false);
    drawer.setInteractive(false);
    drawer.setInteractive(false);
    drawer.setDragMargin(-10);
    drawer.setDragMargin(0);
    drawer.setOuterCornerRadius(12);
    drawer.setOuterCornerRadius(12);
    drawer.setOuterCornerRadius(-4);
    drawer.setOuterCornerRadius(0);
    EXPECT_EQ(modalSpy.count(), 1);
    EXPECT_EQ(dimSpy.count(), 1);
    EXPECT_EQ(interactiveSpy.count(), 1);
    EXPECT_EQ(drawer.dragMargin(), 0);
    EXPECT_EQ(dragMarginSpy.count(), 1);
    EXPECT_EQ(drawer.outerCornerRadius(), 0);
    EXPECT_EQ(radiusSpy.count(), 2);
}

TEST_F(DrawerViewTest, AnimationDisabledOpenCloseLifecycleAndAttachment)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setAnimationEnabled(false);

    QSignalSpy aboutToShowSpy(&drawer, &DrawerView::aboutToShow);
    QSignalSpy openedSpy(&drawer, &DrawerView::opened);
    QSignalSpy openChangedSpy(&drawer, &DrawerView::isOpenChanged);
    QSignalSpy aboutToHideSpy(&drawer, &DrawerView::aboutToHide);
    QSignalSpy closedSpy(&drawer, &DrawerView::closed);

    drawer.open();
    processEvents();

    EXPECT_EQ(drawer.parentWidget(), &window);
    EXPECT_FALSE(drawer.isWindow());
    EXPECT_NE(drawer.windowType(), Qt::Dialog);
    EXPECT_TRUE(drawer.isVisible());
    EXPECT_TRUE(drawer.isOpen());
    EXPECT_EQ(drawer.position(), 1.0);
    EXPECT_EQ(drawer.panelGeometry(), QRect(0, 0, drawer.drawerLength(), window.height()));
    EXPECT_EQ(aboutToShowSpy.count(), 1);
    EXPECT_EQ(openedSpy.count(), 1);
    ASSERT_EQ(openChangedSpy.count(), 1);
    EXPECT_TRUE(openChangedSpy.at(0).at(0).toBool());

    drawer.close();
    processEvents();

    EXPECT_FALSE(drawer.isVisible());
    EXPECT_FALSE(drawer.isOpen());
    EXPECT_EQ(drawer.position(), 0.0);
    EXPECT_EQ(aboutToHideSpy.count(), 1);
    EXPECT_EQ(closedSpy.count(), 1);
    ASSERT_EQ(openChangedSpy.count(), 2);
    EXPECT_FALSE(openChangedSpy.at(1).at(0).toBool());
}

TEST_F(DrawerViewTest, MotionPolicyDisabledSettlesOpenCloseAndLifecycleSynchronously)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    drawer.setModal(false);
    drawer.setDim(false);
    ASSERT_TRUE(drawer.isAnimationEnabled());
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);

    QSignalSpy openedSpy(&drawer, &DrawerView::opened);
    QSignalSpy closedSpy(&drawer, &DrawerView::closed);

    drawer.open();

    EXPECT_TRUE(drawer.isOpen());
    EXPECT_TRUE(drawer.isVisible());
    EXPECT_EQ(drawer.position(), 1.0);
    EXPECT_EQ(openedSpy.count(), 1);

    drawer.close();

    EXPECT_FALSE(drawer.isOpen());
    EXPECT_FALSE(drawer.isVisible());
    EXPECT_EQ(drawer.position(), 0.0);
    EXPECT_EQ(closedSpy.count(), 1);
}

TEST_F(DrawerViewTest, DisabledMotionCompletionSignalsCanSynchronouslyDeleteDrawer)
{
    DrawerTestWindow window;
    prepareWindow(window);
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);

    auto* openingDrawer = new DrawerView(&window);
    openingDrawer->setModal(false);
    openingDrawer->setDim(false);
    QPointer<DrawerView> openingGuard(openingDrawer);
    QObject::connect(openingDrawer, &DrawerView::opened, &window, [openingDrawer]() { delete openingDrawer; });

    openingDrawer->open();
    EXPECT_TRUE(openingGuard.isNull());

    auto* closingDrawer = new DrawerView(&window);
    closingDrawer->setModal(false);
    closingDrawer->setDim(false);
    closingDrawer->open();
    ASSERT_TRUE(closingDrawer->isOpen());
    QPointer<DrawerView> closingGuard(closingDrawer);
    QObject::connect(closingDrawer, &DrawerView::closed, &window, [closingDrawer]() { delete closingDrawer; });

    closingDrawer->close();
    EXPECT_TRUE(closingGuard.isNull());
}

TEST_F(DrawerViewTest, DisablingAnimationSettlesRunningOpenCloseAndScrimLifecycle)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    drawer.setModal(true);
    drawer.setDim(true);

    QSignalSpy openedSpy(&drawer, &DrawerView::opened);
    QSignalSpy closedSpy(&drawer, &DrawerView::closed);
    QSignalSpy animationEnabledSpy(&drawer, &DrawerView::animationEnabledChanged);

    drawer.setSnapRatios({0.25, 0.5, 1.0});
    drawer.openToDetent(2);
    ASSERT_TRUE(drawer.isVisible());
    drawer.setSnapRatios({1.0});
    drawer.setAnimationEnabled(false);

    EXPECT_TRUE(drawer.isOpen());
    EXPECT_EQ(drawer.activeDetent(), 0);
    EXPECT_TRUE(drawer.isVisible());
    EXPECT_EQ(drawer.position(), 1.0);
    EXPECT_EQ(openedSpy.count(), 1);
    EXPECT_NE(window.findChild<QWidget*>(QStringLiteral("DrawerViewScrim")), nullptr);

    drawer.setAnimationEnabled(true);
    drawer.close();
    drawer.setAnimationEnabled(false);

    EXPECT_FALSE(drawer.isOpen());
    EXPECT_FALSE(drawer.isVisible());
    EXPECT_EQ(drawer.position(), 0.0);
    EXPECT_EQ(closedSpy.count(), 1);
    EXPECT_EQ(animationEnabledSpy.count(), 3);

    processEvents();
    EXPECT_EQ(window.findChild<QWidget*>(QStringLiteral("DrawerViewScrim")), nullptr);
}

TEST_F(DrawerViewTest, AboutToShowCannotRecursivelyOpenDrawer)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setAnimationEnabled(false);

    int callbackCount = 0;
    QObject::connect(&drawer, &DrawerView::aboutToShow, &drawer, [&] {
        ++callbackCount;
        drawer.open();
    });

    drawer.open();

    EXPECT_EQ(callbackCount, 1);
    EXPECT_TRUE(drawer.isOpen());
    EXPECT_TRUE(drawer.isVisible());
}

TEST_F(DrawerViewTest, PositionHandlerCanSynchronouslyDeleteDrawer)
{
    DrawerTestWindow window;
    prepareWindow(window);
    auto* drawer = new DrawerView(&window);
    drawer->setModal(false);
    drawer->setDim(false);
    drawer->setAnimationEnabled(false);
    QPointer<DrawerView> guard(drawer);
    QObject::connect(drawer, &DrawerView::positionChanged, &window, [drawer](qreal) { delete drawer; });

    drawer->open();

    EXPECT_TRUE(guard.isNull());
}

TEST_F(DrawerViewTest, OpenReResolvesOwnerAndPreservesAvailableMarginsAfterHostJoinsFinalWindow)
{
    DrawerTestWindow window;
    auto* page = new QWidget;
    auto* host = new QWidget(page);
    host->setGeometry(0, 0, 320, 240);

    {
        DrawerView drawer(host);
        drawer.setModal(false);
        drawer.setDim(false);
        drawer.setAnimationEnabled(false);
        drawer.setDrawerLength(200);
        drawer.setAvailableMargins(QMargins(0, 42, 0, 0));

        page->setParent(&window);
        page->setGeometry(180, 0, 620, 600);
        prepareWindow(window);
        page->show();
        host->show();
        processEvents();

        drawer.open();
        processEvents();

        EXPECT_EQ(drawer.parentWidget(), &window);
        EXPECT_EQ(drawer.mapTo(&window, QPoint(0, 0)), QPoint(0, 42));
        EXPECT_EQ(drawer.panelGeometry(), QRect(0, 42, 200, window.height() - 42));

        drawer.close();
        processEvents();
    }

    delete page;
}

TEST_F(DrawerViewTest, EdgeGeometryAndPartialPosition)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setDrawerLength(320);
    drawer.open();
    processEvents();

    EXPECT_EQ(drawer.panelGeometry(), QRect(0, 0, 320, 600));

    drawer.setEdge(DrawerView::DrawerEdge::Right);
    EXPECT_EQ(drawer.panelGeometry(), QRect(480, 0, 320, 600));

    drawer.setDrawerLength(240);
    drawer.setEdge(DrawerView::DrawerEdge::Top);
    EXPECT_EQ(drawer.panelGeometry(), QRect(0, 0, 800, 240));

    drawer.setEdge(DrawerView::DrawerEdge::Bottom);
    EXPECT_EQ(drawer.panelGeometry(), QRect(0, 360, 800, 240));

    drawer.setEdge(DrawerView::DrawerEdge::Left);
    drawer.setDrawerLength(320);
    drawer.setPosition(0.5);
    EXPECT_EQ(drawer.panelGeometry(), QRect(-160, 0, 320, 600));
    EXPECT_EQ(drawer.geometry(), drawer.panelGeometry());
}

TEST_F(DrawerViewTest, AvailableMarginsInsetPanelGeometry)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setAvailableMargins(QMargins(0, 42, 0, 0));
    drawer.setDrawerLength(320);
    drawer.open();
    processEvents();

    EXPECT_EQ(drawer.panelGeometry(), QRect(0, 42, 320, 558));

    drawer.setEdge(DrawerView::DrawerEdge::Right);
    EXPECT_EQ(drawer.panelGeometry(), QRect(480, 42, 320, 558));

    drawer.setDrawerLength(240);
    drawer.setEdge(DrawerView::DrawerEdge::Top);
    EXPECT_EQ(drawer.panelGeometry(), QRect(0, 42, 800, 240));

    drawer.setEdge(DrawerView::DrawerEdge::Bottom);
    EXPECT_EQ(drawer.panelGeometry(), QRect(0, 360, 800, 240));
}

TEST_F(DrawerViewTest, DrawerLengthClampsToAvailableGeometryAndResizeRecomputes)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setDrawerLength(1200);
    drawer.open();
    processEvents();

    EXPECT_EQ(drawer.drawerLength(), 1200);
    EXPECT_EQ(drawer.panelGeometry(), QRect(0, 0, 800, 600));

    window.resize(640, 480);
    processEvents();
    EXPECT_EQ(drawer.panelGeometry(), QRect(0, 0, 640, 480));

    drawer.setDrawerLength(-4);
    EXPECT_EQ(drawer.drawerLength(), 1);
}

TEST_F(DrawerViewTest, RoundedFloatingCornersStayTransparent)
{
    DrawerTestWindow window;
    prepareWindow(window, QSize(420, 300));
    ContentPane content(QStringLiteral("Rounded content"));
    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setDrawerLength(220);
    drawer.setContentWidget(&content);
    openWithoutAnimation(drawer);

    EXPECT_EQ(renderedAlphaAt(&drawer, QPoint(drawer.width() - 1, 0)), 0);
    EXPECT_EQ(renderedAlphaAt(&drawer, QPoint(drawer.width() - 1, drawer.height() - 1)), 0);

    drawer.setEdge(DrawerView::DrawerEdge::Bottom);
    drawer.setDrawerLength(140);
    processEvents();
    EXPECT_EQ(renderedAlphaAt(&drawer, QPoint(0, 0)), 0);
    EXPECT_EQ(renderedAlphaAt(&drawer, QPoint(drawer.width() - 1, 0)), 0);
}

TEST_F(DrawerViewTest, ContentWidgetHostingReplacesAndClearsWithoutDeleting)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setModal(false);
    drawer.setDim(false);

    auto* first = new ContentPane(QStringLiteral("First"));
    auto* second = new ContentPane(QStringLiteral("Second"));
    QPointer<QWidget> firstPointer = first;
    QSignalSpy contentSpy(&drawer, &DrawerView::contentWidgetChanged);

    drawer.setContentWidget(first);
    openWithoutAnimation(drawer);
    EXPECT_EQ(drawer.contentWidget(), first);
    EXPECT_EQ(drawer.contentOwnership(), WidgetOwnership::Borrowed);
    EXPECT_EQ(first->parentWidget(), &drawer);
    EXPECT_TRUE(first->isVisible());
    EXPECT_EQ(first->geometry(), drawer.contentGeometry());

    drawer.setContentWidget(second);
    EXPECT_EQ(drawer.contentWidget(), second);
    EXPECT_EQ(second->parentWidget(), &drawer);
    EXPECT_EQ(first->parentWidget(), nullptr);
    EXPECT_FALSE(firstPointer.isNull());
    EXPECT_EQ(second->geometry(), drawer.contentGeometry());

    drawer.setContentWidget(nullptr);
    EXPECT_EQ(drawer.contentWidget(), nullptr);
    EXPECT_EQ(second->parentWidget(), nullptr);
    EXPECT_FALSE(firstPointer.isNull());
    EXPECT_EQ(contentSpy.count(), 3);

    delete first;
    delete second;
}

TEST_F(DrawerViewTest, ContentWidgetRejectsHostAndAncestorCycles)
{
    QWidget owner;
    DrawerView drawer(&owner);
    QWidget content;
    QSignalSpy contentSpy(&drawer, &DrawerView::contentWidgetChanged);

    ASSERT_TRUE(drawer.setContentWidget(&content, WidgetOwnership::Borrowed));
    EXPECT_FALSE(drawer.setContentWidget(&drawer, WidgetOwnership::Borrowed));
    EXPECT_FALSE(drawer.setContentWidget(&owner, WidgetOwnership::Reparented));
    EXPECT_EQ(drawer.contentWidget(), &content);
    EXPECT_EQ(drawer.contentOwnership(), WidgetOwnership::Borrowed);
    EXPECT_EQ(contentSpy.count(), 1);
    EXPECT_EQ(content.parentWidget(), &drawer);
    EXPECT_EQ(drawer.parentWidget(), &owner);
}

TEST_F(DrawerViewTest, ContentOwnershipPoliciesReleaseDeterministically)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    QWidget originalParent;

    auto* reparented = new ContentPane(QStringLiteral("Reparented"), &originalParent);
    ASSERT_TRUE(drawer.setContentWidget(reparented, WidgetOwnership::Reparented));
    EXPECT_EQ(reparented->parentWidget(), &drawer);
    EXPECT_EQ(drawer.contentOwnership(), WidgetOwnership::Reparented);

    QPointer<QWidget> owned = new ContentPane(QStringLiteral("Owned"));
    ASSERT_TRUE(drawer.setContentWidget(owned, WidgetOwnership::Owned));
    EXPECT_EQ(reparented->parentWidget(), &originalParent);
    ASSERT_FALSE(owned.isNull());
    EXPECT_EQ(owned->parentWidget(), &drawer);
    EXPECT_EQ(drawer.contentOwnership(), WidgetOwnership::Owned);

    drawer.setContentWidget(nullptr);
    EXPECT_TRUE(owned.isNull());
    EXPECT_EQ(drawer.contentOwnership(), WidgetOwnership::Borrowed);
}

TEST_F(DrawerViewTest, TakeContentTransfersEvenOwnedWidgetToCaller)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    auto* content = new ContentPane(QStringLiteral("Transferred"));
    ASSERT_TRUE(drawer.setContentWidget(content, WidgetOwnership::Owned));

    QWidget* taken = drawer.takeContentWidget();

    EXPECT_EQ(taken, content);
    EXPECT_EQ(taken->parentWidget(), nullptr);
    EXPECT_EQ(drawer.contentWidget(), nullptr);
    EXPECT_EQ(drawer.contentOwnership(), WidgetOwnership::Borrowed);
    delete taken;
}

TEST_F(DrawerViewTest, ModalDimAndClosePolicies)
{
    DrawerTestWindow window;
    prepareWindow(window);
    auto* background = new PressProbe();
    background->setParent(&window);
    background->setGeometry(window.rect());
    background->show();

    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setDrawerLength(280);
    drawer.setModal(true);
    drawer.setDim(true);
    drawer.open();
    processEvents();

    QWidget* childAtBackground = window.childAt(QPoint(500, 300));
    EXPECT_NE(childAtBackground, nullptr);
    EXPECT_NE(childAtBackground, background);
    EXPECT_NE(childAtBackground, &drawer);
    EXPECT_EQ(drawer.scrimGeometry(), window.rect());
    QPointer<QWidget> scrim = window.findChild<QWidget*>(QStringLiteral("DrawerViewScrim"));
    ASSERT_FALSE(scrim.isNull());

    drawer.close();
    processEvents();
    EXPECT_TRUE(scrim.isNull());
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setClosePolicy(DrawerView::ClosePolicy(DrawerView::CloseOnPressOutside | DrawerView::CloseOnEscape));
    drawer.open();
    processEvents();

    sendMouse(background, QEvent::MouseButtonPress, QPoint(500, 300), Qt::LeftButton, Qt::LeftButton);
    EXPECT_EQ(background->presses, 1);
    EXPECT_FALSE(drawer.isOpen());

    drawer.open();
    processEvents();
    QKeyEvent escapePress(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&window, &escapePress);
    processEvents();
    EXPECT_FALSE(drawer.isOpen());

    drawer.setClosePolicy(DrawerView::ClosePolicy(DrawerView::NoAutoClose));
    drawer.open();
    processEvents();
    sendMouse(background, QEvent::MouseButtonPress, QPoint(500, 300), Qt::LeftButton, Qt::LeftButton);
    EXPECT_TRUE(drawer.isOpen());
    QKeyEvent secondEscape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&window, &secondEscape);
    processEvents();
    EXPECT_TRUE(drawer.isOpen());
}

TEST_F(DrawerViewTest, ModalScrimLightDismissClosesOnOutsidePress)
{
    DrawerTestWindow window;
    prepareWindow(window);

    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setEdge(DrawerView::DrawerEdge::Right);
    drawer.setDrawerLength(280);
    drawer.setModal(true);
    drawer.setDim(true);
    drawer.open();
    processEvents();

    auto* scrim = window.findChild<QWidget*>(QStringLiteral("DrawerViewScrim"));
    ASSERT_NE(scrim, nullptr);
    auto* overlayScrim = qobject_cast<fluent::overlay::OverlayScrim*>(scrim);
    ASSERT_NE(overlayScrim, nullptr);
    QSignalSpy pressedSpy(overlayScrim, &fluent::overlay::OverlayScrim::pressed);
    sendMouse(scrim, QEvent::MouseButtonPress, QPoint(20, 20), Qt::LeftButton, Qt::LeftButton);

    EXPECT_EQ(pressedSpy.count(), 1);
    EXPECT_FALSE(drawer.isOpen());
}

TEST_F(DrawerViewTest, TopLevelResizeKeepsOverlayStackAboveSiblings)
{
    if (tests::support::isHeadlessPlatform()) {
        GTEST_SKIP()
            << "Requires a real windowing platform; offscreen cannot deliver "
               "synthetic pointer/keyboard input or show native popups.";
    }
    DrawerTestWindow window;
    prepareWindow(window);
    auto* sibling = new QWidget(&window);
    sibling->setGeometry(window.rect());
    sibling->show();

    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setModal(true);
    drawer.setDim(true);
    drawer.setDrawerLength(260);
    openWithoutAnimation(drawer);

    sibling->raise();
    window.resize(840, 640);
    processEvents();

    EXPECT_EQ(window.childAt(QPoint(20, 20)), &drawer);
    QWidget* outsidePanelChild = window.childAt(QPoint(500, 300));
    EXPECT_NE(outsidePanelChild, nullptr);
    EXPECT_NE(outsidePanelChild, sibling);
    EXPECT_NE(outsidePanelChild, &drawer);
    EXPECT_EQ(drawer.scrimGeometry(), window.rect());
}

TEST_F(DrawerViewTest, DimScrimOpacityFollowsPosition)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setModal(true);
    drawer.setDim(true);
    drawer.open();
    processEvents();

    auto* scrim = window.findChild<QWidget*>(QStringLiteral("DrawerViewScrim"));
    ASSERT_NE(scrim, nullptr);
    const int openAlpha = renderedCenterAlpha(scrim);
    EXPECT_GT(openAlpha, 0);

    drawer.setPosition(0.5);
    processEvents();
    const int halfAlpha = renderedCenterAlpha(scrim);
    EXPECT_GT(halfAlpha, 0);
    EXPECT_LT(halfAlpha, openAlpha);

    drawer.setPosition(0.0);
    processEvents();
    EXPECT_LT(renderedCenterAlpha(scrim), halfAlpha);
}

TEST_F(DrawerViewTest, DisabledBehaviorIgnoresPointerDismissAndDrag)
{
    DrawerTestWindow window;
    prepareWindow(window);
    auto* background = new PressProbe();
    background->setParent(&window);
    background->setGeometry(window.rect());
    background->show();

    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setModal(false);
    drawer.setDim(false);
    openWithoutAnimation(drawer);
    drawer.setEnabled(false);

    sendMouse(background, QEvent::MouseButtonPress, QPoint(500, 300), Qt::LeftButton, Qt::LeftButton);
    EXPECT_TRUE(drawer.isOpen());

    drawer.close();
    processEvents();
    sendMouse(background, QEvent::MouseButtonPress, QPoint(2, 120), Qt::LeftButton, Qt::LeftButton);
    sendMouse(background, QEvent::MouseMove, QPoint(220, 120), Qt::NoButton, Qt::LeftButton);
    sendMouse(background, QEvent::MouseButtonRelease, QPoint(220, 120), Qt::LeftButton, Qt::NoButton);
    EXPECT_FALSE(drawer.isOpen());
    EXPECT_EQ(drawer.position(), 0.0);
}

TEST_F(DrawerViewTest, InteractiveDragOpensAndClosesWithThresholds)
{
    DrawerTestWindow window;
    prepareWindow(window);
    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setDrawerLength(320);

    sendMouse(&window, QEvent::MouseButtonPress, QPoint(2, 140), Qt::LeftButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseMove, QPoint(220, 140), Qt::NoButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseButtonRelease, QPoint(220, 140), Qt::LeftButton, Qt::NoButton);
    EXPECT_TRUE(drawer.isOpen());
    EXPECT_EQ(drawer.position(), 1.0);

    sendMouse(&window, QEvent::MouseButtonPress, QPoint(220, 140), Qt::LeftButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseMove, QPoint(40, 140), Qt::NoButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseButtonRelease, QPoint(40, 140), Qt::LeftButton, Qt::NoButton);
    EXPECT_FALSE(drawer.isOpen());
    EXPECT_EQ(drawer.position(), 0.0);

    drawer.setInteractive(false);
    sendMouse(&window, QEvent::MouseButtonPress, QPoint(2, 140), Qt::LeftButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseMove, QPoint(220, 140), Qt::NoButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseButtonRelease, QPoint(220, 140), Qt::LeftButton, Qt::NoButton);
    EXPECT_FALSE(drawer.isOpen());
}

TEST_F(DrawerViewTest, WindowResizeBorderTakesPriorityOverClosedEdgeDrag)
{
    DrawerTestWindow window;
    prepareWindow(window);
    window.setProperty(fluent::overlay::windowResizeBorderWidthPropertyName(), 8);

    DrawerView drawer(&window);
    drawer.setEdge(DrawerView::DrawerEdge::Right);
    drawer.setAnimationEnabled(false);
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setDrawerLength(320);

    const int right = window.rect().right();
    sendMouse(&window, QEvent::MouseButtonPress, QPoint(right, 140), Qt::LeftButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseMove, QPoint(right - 220, 140), Qt::NoButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseButtonRelease, QPoint(right - 220, 140), Qt::LeftButton, Qt::NoButton);
    EXPECT_FALSE(drawer.isOpen());
    EXPECT_EQ(drawer.position(), 0.0);

    sendMouse(&window, QEvent::MouseButtonPress, QPoint(right - 9, 140), Qt::LeftButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseMove, QPoint(right - 220, 140), Qt::NoButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseButtonRelease, QPoint(right - 220, 140), Qt::LeftButton, Qt::NoButton);
    EXPECT_TRUE(drawer.isOpen());
}

TEST_F(DrawerViewTest, HiddenLogicalHostDoesNotReceiveTopLevelEdgeGestures)
{
    DrawerTestWindow window;
    prepareWindow(window);

    QWidget page(&window);
    page.setGeometry(window.rect());
    page.show();
    processEvents();

    DrawerView drawer(&page);
    drawer.setAnimationEnabled(false);
    drawer.setModal(false);
    drawer.setDim(false);
    drawer.setDrawerLength(320);

    page.hide();
    processEvents();

    sendMouse(&window, QEvent::MouseButtonPress, QPoint(2, 140), Qt::LeftButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseMove, QPoint(220, 140), Qt::NoButton, Qt::LeftButton);
    sendMouse(&window, QEvent::MouseButtonRelease, QPoint(220, 140), Qt::LeftButton, Qt::NoButton);

    EXPECT_FALSE(drawer.isOpen());
    EXPECT_FALSE(drawer.isVisible());
    EXPECT_EQ(drawer.position(), 0.0);
}

TEST_F(DrawerViewTest, ThemeRefreshAndParentDestructionAreSafe)
{
    auto* window = new DrawerTestWindow();
    prepareWindow(*window);
    auto* drawer = new DrawerView(window);
    drawer->setAnimationEnabled(false);
    drawer->open();
    processEvents();

    const QRect geometryBeforeTheme = drawer->panelGeometry();
    fluent::FluentElement::setTheme(fluent::FluentElement::Dark);
    processEvents();
    EXPECT_TRUE(drawer->isOpen());
    EXPECT_EQ(drawer->panelGeometry(), geometryBeforeTheme);

    delete window;
    processEvents();
    SUCCEED();
}

TEST_F(DrawerViewTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST")) {
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    }
    if (qEnvironmentVariableIsSet("QT_QPA_PLATFORM") && qEnvironmentVariable("QT_QPA_PLATFORM") == "offscreen") {
        GTEST_SKIP() << "Skipping visual test in offscreen mode";
    }

    auto* window = new DrawerTestWindow();
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->setWindowTitle(QStringLiteral("DrawerView VisualCheck"));
    window->resize(900, 620);
    window->onThemeUpdated();

    auto* layout = new fluent::AnchorLayout();
    window->setLayout(layout);

    auto* title = new Label(QStringLiteral("Fluent DrawerView"), window);
    title->setFluentTypography(Typography::FontRole::Title);

    auto* leftButton = new Button(QStringLiteral("Left"), window);
    leftButton->setFixedSize(76, 32);
    auto* rightButton = new Button(QStringLiteral("Right"), window);
    rightButton->setFixedSize(76, 32);
    auto* topButton = new Button(QStringLiteral("Top"), window);
    topButton->setFixedSize(76, 32);
    auto* bottomButton = new Button(QStringLiteral("Bottom"), window);
    bottomButton->setFixedSize(88, 32);
    auto* themeButton = new Button(QStringLiteral("Theme"), window);
    themeButton->setFixedSize(84, 32);

    auto* modalLabel = new Label(QStringLiteral("Modal"), window);
    auto* modalSwitch = new ToggleSwitch(window);
    modalSwitch->setIsOn(true);
    auto* dimLabel = new Label(QStringLiteral("Dim"), window);
    auto* dimSwitch = new ToggleSwitch(window);
    dimSwitch->setIsOn(true);
    auto* interactiveLabel = new Label(QStringLiteral("Interactive"), window);
    auto* interactiveSwitch = new ToggleSwitch(window);
    interactiveSwitch->setIsOn(true);

    auto* preview = new ContentPane(QStringLiteral("Use the buttons above or drag from an edge."), window);
    auto* drawer = new DrawerView(window);
    drawer->setContentWidget(new DrawerDemoContent());

    fluent::AnchorLayout::Anchors titleAnchors;
    titleAnchors.left = {window, Edge::Left, 28};
    titleAnchors.top = {window, Edge::Top, 24};
    layout->addAnchoredWidget(title, titleAnchors);

    fluent::AnchorLayout::Anchors themeAnchors;
    themeAnchors.right = {window, Edge::Right, -28};
    themeAnchors.top = {window, Edge::Top, 24};
    layout->addAnchoredWidget(themeButton, themeAnchors);

    fluent::AnchorLayout::Anchors leftAnchors;
    leftAnchors.left = {window, Edge::Left, 28};
    leftAnchors.top = {title, Edge::Bottom, 22};
    layout->addAnchoredWidget(leftButton, leftAnchors);

    fluent::AnchorLayout::Anchors rightAnchors;
    rightAnchors.left = {leftButton, Edge::Right, 8};
    rightAnchors.top = {leftButton, Edge::Top, 0};
    layout->addAnchoredWidget(rightButton, rightAnchors);

    fluent::AnchorLayout::Anchors topAnchors;
    topAnchors.left = {rightButton, Edge::Right, 8};
    topAnchors.top = {leftButton, Edge::Top, 0};
    layout->addAnchoredWidget(topButton, topAnchors);

    fluent::AnchorLayout::Anchors bottomAnchors;
    bottomAnchors.left = {topButton, Edge::Right, 8};
    bottomAnchors.top = {leftButton, Edge::Top, 0};
    layout->addAnchoredWidget(bottomButton, bottomAnchors);

    fluent::AnchorLayout::Anchors modalLabelAnchors;
    modalLabelAnchors.left = {window, Edge::Left, 28};
    modalLabelAnchors.top = {leftButton, Edge::Bottom, 18};
    layout->addAnchoredWidget(modalLabel, modalLabelAnchors);

    fluent::AnchorLayout::Anchors modalAnchors;
    modalAnchors.left = {modalLabel, Edge::Left, 0};
    modalAnchors.top = {modalLabel, Edge::Bottom, 4};
    layout->addAnchoredWidget(modalSwitch, modalAnchors);

    fluent::AnchorLayout::Anchors dimLabelAnchors;
    dimLabelAnchors.left = {modalSwitch, Edge::Right, 32};
    dimLabelAnchors.top = {modalLabel, Edge::Top, 0};
    layout->addAnchoredWidget(dimLabel, dimLabelAnchors);

    fluent::AnchorLayout::Anchors dimAnchors;
    dimAnchors.left = {dimLabel, Edge::Left, 0};
    dimAnchors.top = {dimLabel, Edge::Bottom, 4};
    layout->addAnchoredWidget(dimSwitch, dimAnchors);

    fluent::AnchorLayout::Anchors interactiveLabelAnchors;
    interactiveLabelAnchors.left = {dimSwitch, Edge::Right, 32};
    interactiveLabelAnchors.top = {modalLabel, Edge::Top, 0};
    layout->addAnchoredWidget(interactiveLabel, interactiveLabelAnchors);

    fluent::AnchorLayout::Anchors interactiveAnchors;
    interactiveAnchors.left = {interactiveLabel, Edge::Left, 0};
    interactiveAnchors.top = {interactiveLabel, Edge::Bottom, 4};
    layout->addAnchoredWidget(interactiveSwitch, interactiveAnchors);

    fluent::AnchorLayout::Anchors previewAnchors;
    previewAnchors.left = {window, Edge::Left, 28};
    previewAnchors.right = {window, Edge::Right, -28};
    previewAnchors.top = {modalSwitch, Edge::Bottom, 28};
    previewAnchors.bottom = {window, Edge::Bottom, -28};
    layout->addAnchoredWidget(preview, previewAnchors);

    auto openDrawer = [drawer, modalSwitch, dimSwitch, interactiveSwitch](DrawerView::DrawerEdge edge) {
        drawer->setEdge(edge);
        drawer->setModal(modalSwitch->isOn());
        drawer->setDim(dimSwitch->isOn());
        drawer->setInteractive(interactiveSwitch->isOn());
        drawer->setDrawerLength(
            edge == DrawerView::DrawerEdge::Top || edge == DrawerView::DrawerEdge::Bottom ? 260 : 340);
        drawer->open();
    };

    QObject::connect(leftButton, &Button::clicked, drawer, [openDrawer]() {
        openDrawer(DrawerView::DrawerEdge::Left);
    });
    QObject::connect(rightButton, &Button::clicked, drawer, [openDrawer]() {
        openDrawer(DrawerView::DrawerEdge::Right);
    });
    QObject::connect(topButton, &Button::clicked, drawer, [openDrawer]() { openDrawer(DrawerView::DrawerEdge::Top); });
    QObject::connect(bottomButton, &Button::clicked, drawer, [openDrawer]() {
        openDrawer(DrawerView::DrawerEdge::Bottom);
    });
    QObject::connect(themeButton, &Button::clicked, window, [window]() {
        fluent::FluentElement::setTheme(fluent::FluentElement::currentTheme() == fluent::FluentElement::Light
                ? fluent::FluentElement::Dark
                : fluent::FluentElement::Light);
        window->onThemeUpdated();
    });

    window->show();
    qApp->exec();
}

TEST_F(DrawerViewTest, MultiDetentSnapRatiosOpenDragAndInnerScrollHandoff)
{
    DrawerTestWindow window;
    prepareWindow(window, QSize(600, 600));

    DrawerView drawer(&window);
    drawer.setAnimationEnabled(false);
    drawer.setEdge(DrawerView::DrawerEdge::Bottom);
    drawer.setDrawerLength(400);
    drawer.setModal(false);
    drawer.setDim(false);

    auto* scroll = new fluent::scrolling::ScrollView;
    auto* tallContent = new QWidget;
    tallContent->setFixedSize(560, 1200);
    scroll->setContentWidget(tallContent, WidgetOwnership::Owned);
    ASSERT_TRUE(drawer.setContentWidget(scroll, WidgetOwnership::Owned));

    QSignalSpy snapSpy(&drawer, &DrawerView::snapRatiosChanged);
    QSignalSpy detentSpy(&drawer, &DrawerView::activeDetentChanged);

    drawer.setSnapRatios({0.999, 0.5, -0.2, 0.505}); // Deduped and normalized -> {0.5, 0.999..} or {0.5, 1.0}
    EXPECT_EQ(snapSpy.count(), 1);
    ASSERT_GE(drawer.snapRatios().size(), 2);
    EXPECT_NEAR(drawer.snapRatios().first(), 0.5, 0.01);
    EXPECT_EQ(drawer.activeDetent(), -1);

    drawer.openToDetent(0);
    processEvents();
    EXPECT_TRUE(drawer.isOpen());
    EXPECT_EQ(drawer.activeDetent(), 0);
    EXPECT_NEAR(drawer.position(), 0.5, 0.01);
    EXPECT_EQ(drawer.panelGeometry().top(), 400);

    // Wheel scrolling down (delta < 0) at half detent promotes Bottom drawer to full open first.
    FLUENT_MAKE_WHEEL_EVENT(expandWheel, 200, 100, -120, Qt::NoModifier);
    QApplication::sendEvent(scroll->viewport(), &expandWheel);
    processEvents();
    EXPECT_EQ(drawer.activeDetent(), 1);
    EXPECT_DOUBLE_EQ(drawer.position(), 1.0);

    // Once fully open and inner scroll is scrolled down, scrolling up (delta > 0) scrolls inner view first.
    scroll->verticalScrollBar()->setValue(120);
    FLUENT_MAKE_WHEEL_EVENT(innerUpWheel, 200, 100, 120, Qt::NoModifier);
    QApplication::sendEvent(scroll->viewport(), &innerUpWheel);
    processEvents();
    EXPECT_EQ(drawer.activeDetent(), 1) << "Inner scrollable content takes wheel priority while off top";

    // When inner ScrollView is back at top, scrolling up retreats drawer to half detent, then closes.
    scroll->verticalScrollBar()->setValue(0);
    FLUENT_MAKE_WHEEL_EVENT(collapseToHalfWheel, 200, 100, 120, Qt::NoModifier);
    QApplication::sendEvent(scroll->viewport(), &collapseToHalfWheel);
    processEvents();
    EXPECT_EQ(drawer.activeDetent(), 0);

    FLUENT_MAKE_WHEEL_EVENT(collapseClosedWheel, 200, 100, 120, Qt::NoModifier);
    QApplication::sendEvent(scroll->viewport(), &collapseClosedWheel);
    processEvents();
    EXPECT_FALSE(drawer.isOpen());
    EXPECT_EQ(drawer.activeDetent(), -1);
    EXPECT_GE(detentSpy.count(), 4);
}

TEST_F(DrawerViewTest, PublishesOpaqueSurfaceColorAndPreservesSurfaceUnderDivider)
{
    DrawerTestWindow window;
    window.setAttribute(Qt::WA_TranslucentBackground, true);
    fluent::windowing::BackdropState backdrop;
    backdrop.surfaceMode = fluent::windowing::BackdropSurfaceMode::CompositedTransparent;
    fluent::windowing::publishWindowBackdropState(&window, backdrop);
    prepareWindow(window, QSize(480, 320));

    DrawerView drawer(&window);
    auto* content = new QWidget;
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(16, 16, 16, 16);
    auto* divider = new fluent::layout::Divider(content);
    divider->setFixedHeight(3);
    layout->addWidget(divider);
    ASSERT_TRUE(drawer.setContentWidget(content, WidgetOwnership::Owned));
    openWithoutAnimation(drawer);

    for (const char* theme : {"Light", "Dark"}) {
        SCOPED_TRACE(theme);
        drawer.setProperty("fluentThemeOverride", theme);
        drawer.onThemeUpdated();
        processEvents();

        const QColor expectedSurface = drawer.themeColorsRef().bgLayer;
        const QColor publishedSurface = drawer.property("fluentSurfaceColor").value<QColor>();
        EXPECT_TRUE(publishedSurface.isValid());
        EXPECT_EQ(publishedSurface.alpha(), 255);
        EXPECT_EQ(publishedSurface, expectedSurface);

        ASSERT_TRUE(divider->isVisibleTo(&drawer));
        ASSERT_GE(divider->width(), 20);
        ASSERT_GE(divider->height(), 3);

        QImage canvas(divider->size(), QImage::Format_ARGB32_Premultiplied);
        canvas.fill(expectedSurface);
        {
            QPainter painter(&canvas);
            divider->render(&painter, QPoint(), QRegion(), QWidget::DrawChildren);
        }
        EXPECT_EQ(canvas.pixelColor(divider->width() / 2, 0).alpha(), 255);
        EXPECT_EQ(canvas.pixelColor(divider->width() / 2, divider->height() - 1).alpha(), 255);
    }
}

TEST_F(DrawerViewTest, ChildCornersAndPresenceRingMatchSkippedTransparentAndTintedPanel)
{
    const auto theme = fluent::FluentElement::Light;
    auto& registry = fluent::ThemeRegistry::instance();
    const auto original = registry.colors(theme);
    const auto restore = qScopeGuard([&] { registry.setColors(theme, original); });
    QWidget host;
    host.resize(480, 320);
    const QColor backing(12, 102, 214);
    QPalette palette = host.palette();
    palette.setColor(QPalette::Window, backing);
    host.setPalette(palette);
    host.setAutoFillBackground(true);
    host.setProperty("fluentSurfaceColor", backing);
    DrawerView drawer(&host);
    drawer.setDim(false);
    drawer.setModal(false);
    auto* body = new QWidget;
    auto* flip = new fluent::collections::FlipView(body);
    flip->setGeometry(32, 32, 100, 70);
    auto* red = new QWidget;
    palette.setColor(QPalette::Window, Qt::red);
    red->setPalette(palette);
    red->setAutoFillBackground(true);
    flip->addPage(red);
    auto* list = new fluent::collections::ListView(body);
    list->setGeometry(32, 120, 100, 70);
    list->setBorderVisible(false);
    auto* avatar = new fluent::status_info::Avatar(body);
    avatar->move(32, 210);
    avatar->setPresence(fluent::status_info::Avatar::PresenceStatus::Available);
    ASSERT_TRUE(drawer.setContentWidget(body, WidgetOwnership::Owned));
    host.show();
    openWithoutAnimation(drawer);

    auto expectPanel = [&](const QColor& fill) {
        processEvents();
        QImage image(host.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(backing);
        QPainter painter(&image);
        host.render(&painter, QPoint(), QRegion(), QWidget::DrawChildren);
        painter.end();
        const QPoint corner = flip->mapTo(&host, QPoint());
        ASSERT_TRUE(image.rect().contains(corner - QPoint(3, 0)));
        QImage reference(1, 1, QImage::Format_ARGB32_Premultiplied);
        reference.fill(backing);
        QPainter referencePainter(&reference);
        referencePainter.fillRect(reference.rect(), fill);
        referencePainter.end();
        const QColor expected = reference.pixelColor(0, 0);
        EXPECT_EQ(image.pixelColor(corner - QPoint(3, 0)), expected);
        EXPECT_EQ(image.pixelColor(corner), expected);
        EXPECT_EQ(image.pixelColor(list->viewport()->mapTo(&host, QPoint())), expected);
        auto* badge = avatar->presenceBadge();
        EXPECT_EQ(image.pixelColor(badge->mapTo(&host, QPoint(badge->width() / 2, 1))), expected);
        EXPECT_EQ(image.pixelColor(corner + QPoint(20, 20)), QColor(Qt::red));
    };

    drawer.setProperty("fluentSkipSurfacePaint", true);
    EXPECT_FALSE(drawer.property("fluentSurfaceColor").isValid());
    expectPanel(Qt::transparent);
    drawer.setProperty("fluentSkipSurfacePaint", false);
    EXPECT_EQ(drawer.property("fluentSurfaceColor").value<QColor>(), original.bgLayer);
    expectPanel(original.bgLayer);
    for (const int alpha : {128, 0, 255}) {
        SCOPED_TRACE(alpha);
        auto colors = original;
        colors.bgLayer = QColor(246, 201, 108, alpha);
        registry.setColors(theme, colors);
        drawer.onThemeUpdated();
        EXPECT_EQ(drawer.property("fluentSurfaceColor").isValid(), alpha == 255);
        expectPanel(colors.bgLayer);
    }
}
