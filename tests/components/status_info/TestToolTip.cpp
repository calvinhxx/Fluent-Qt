#include <gtest/gtest.h>
#include <QApplication>
#include <QGraphicsOpacityEffect>
#include <QHelpEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>
#include <QWheelEvent>
#include "QtTestEnvironment.h"
#include "components/status_info/ToolTip.h"
#include "components/status_info/private/ToolTipService_p.h"
#include "components/basicinput/Button.h"
#include "components/basicinput/RangeSlider.h"
#include "components/basicinput/Slider.h"
#include "components/textfields/Label.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/QMLPlus.h" // For AnchorLayout

using namespace fluent::status_info;
using namespace fluent::basicinput;
using namespace fluent::textfields;
using namespace fluent;

namespace {

QGraphicsOpacityEffect* opacityEffectFor(ToolTip& tooltip)
{
    return qobject_cast<QGraphicsOpacityEffect*>(tooltip.graphicsEffect());
}

void requestHelp(QWidget* target)
{
    const QPoint point = target->rect().center();
    QHelpEvent help(QEvent::ToolTip, point, target->mapToGlobal(point));
    QApplication::sendEvent(target, &help);
}

class FirstTipShow final : public QObject {
public:
    QPoint position;
    QString text;

    bool eventFilter(QObject* object, QEvent* event) override
    {
        if (event->type() == QEvent::Show && text.isEmpty()) {
            if (auto* tip = qobject_cast<ToolTip*>(object)) {
                text = tip->text();
                position = tip->pos();
            }
        }
        return false;
    }
};

} // namespace

// Window tailored for ToolTip testing
class ToolTipTestWindow : public QWidget, public fluent::FluentElement {
public:
    using QWidget::QWidget;
    void onThemeUpdated() override
    {
        const auto& c = themeColors();
        setStyleSheet(QString("background-color: %1;").arg(c.bgCanvas.name()));
    }
};

class ToolTipTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
        scrollArea = new QScrollArea();
        scrollArea->setWindowTitle("ToolTip Gallery (WinUI 3 Inspired)");
        scrollArea->resize(600, 400);

        container = new ToolTipTestWindow();
        container->resize(600,
            600); // Should differ from scrollarea size to show scrolling if needed

        layout = new AnchorLayout(container);
        container->setLayout(layout);
        container->onThemeUpdated();

        scrollArea->setWidget(container);
    }

    void TearDown() override
    {
        delete scrollArea; // Deletes container as well
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    }

    QScrollArea* scrollArea;
    ToolTipTestWindow* container;
    AnchorLayout* layout;
};

TEST_F(ToolTipTest, InitialState)
{
    ToolTip tooltip;
    EXPECT_TRUE(tooltip.text().isEmpty());
    EXPECT_TRUE(tooltip.windowFlags() & Qt::ToolTip);
    EXPECT_TRUE(tooltip.windowFlags() & Qt::FramelessWindowHint);
    ASSERT_NE(opacityEffectFor(tooltip), nullptr);
    EXPECT_DOUBLE_EQ(tooltip.windowOpacity(), 1.0);
    EXPECT_DOUBLE_EQ(opacityEffectFor(tooltip)->opacity(), 0.0);
    auto* textBlock = tooltip.findChild<Label*>();
    ASSERT_NE(textBlock, nullptr);
    EXPECT_TRUE(textBlock->styleSheet().contains(QStringLiteral("color:")));
}

TEST_F(ToolTipTest, SetText)
{
    ToolTip tooltip;
    QString text = "Hello ToolTip";
    tooltip.setText(text);
    EXPECT_EQ(tooltip.text(), text);
}

TEST_F(ToolTipTest, AttachedToolTipUsesFluentBubbleAboveTarget)
{
    auto* target = new Button("Target", container);
    target->setGeometry(240, 180, 120, 36);
    auto* tip = ToolTip::attach(target, QStringLiteral("Attached help"));
    ASSERT_NE(tip, nullptr);
    EXPECT_EQ(ToolTip::attach(target, QStringLiteral("Updated help")), tip);
    EXPECT_EQ(tip->text(), QStringLiteral("Updated help"));

    scrollArea->show();
    QApplication::processEvents();
    QHelpEvent help(QEvent::ToolTip, target->rect().center(), target->mapToGlobal(target->rect().center()));
    QApplication::sendEvent(target, &help);
    QApplication::processEvents();

    ASSERT_TRUE(tip->isVisible());
    const QRect bubble = tip->geometry().adjusted(tip->shadowMargin(), tip->shadowMargin(), -tip->shadowMargin(),
        -tip->shadowMargin());
    const QRect targetGlobal(target->mapToGlobal(QPoint(0, 0)), target->size());
    EXPECT_NEAR(bubble.center().x(), targetGlobal.center().x(), 1);
    EXPECT_LT(bubble.bottom(), targetGlobal.top());

    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(target, &leave);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !tip->isVisible(); }, 1000));
}

TEST_F(ToolTipTest, DeferredHelpSurvivesMatchingTextAndYieldsToExplicitAttachment)
{
    using fluent::status_info::detail::ToolTipService;
    ToolTipService::setHelp(nullptr, "No target");
    EXPECT_EQ(ToolTipService::attachment(nullptr), nullptr);
    Button target("Target", container);
    scrollArea->show();
    target.setToolTip("Existing");
    ToolTipService::setHelp(&target, "Existing");
    EXPECT_EQ(target.findChild<ToolTip*>(), nullptr);
    requestHelp(&target);
    auto* tip = target.findChild<ToolTip*>();
    ASSERT_NE(tip, nullptr);
    EXPECT_TRUE(tip->isVisible());
    EXPECT_EQ(tip->text(), "Existing");
    delete tip;

    ToolTipService::setHelp(&target, "Deferred");
    auto* explicitTip = ToolTip::attach(&target, "Explicit", ToolTip::Below);
    requestHelp(&target);
    ASSERT_TRUE(explicitTip->isVisible());
    delete explicitTip;
    EXPECT_TRUE(target.toolTip().isEmpty());
    requestHelp(&target);
    EXPECT_EQ(target.findChild<ToolTip*>(), nullptr);
    auto* old = ToolTip::attach(&target, "Old");
    target.setToolTip("Caller replacement");
    delete old;
    EXPECT_EQ(target.toolTip(), "Caller replacement");
}

TEST_F(ToolTipTest, WheelTrafficAndFadeOutDoNotRelayoutActiveHints)
{
    using fluent::status_info::detail::ToolTipService;
    Button target("Target", container);
    QWidget other;
    ToolTip tip(&target);
    tip.setText("Current value");
    tip.setAnimationEnabled(false);
    scrollArea->show();
    int positions = 0;
    ToolTipService::show(&tip, &target, ToolTipService::Trigger::Hover, [&] { ++positions; });
    ASSERT_TRUE(tip.isVisible());
    const int start = positions;
    for (int i = 0; i < 120; ++i) {
        QWheelEvent wheel(QPointF(), QPointF(), QPoint(0, -1), QPoint(), Qt::NoButton, Qt::NoModifier, Qt::ScrollUpdate,
            false);
        QApplication::sendEvent(&other, &wheel);
    }
    EXPECT_TRUE(tip.isVisible());
    EXPECT_EQ(positions, start);
    target.move(20, 10);
    EXPECT_GT(positions, start);
    tip.setAnimationEnabled(true);
    tip.hide();
    const int fading = positions;
    target.move(20, 25);
    EXPECT_EQ(positions, fading);
    EXPECT_TRUE(tip.isVisible());
    target.move(-target.width(), 25);
    EXPECT_FALSE(tip.isVisible());
    EXPECT_EQ(positions, fading);
}

TEST_F(ToolTipTest, VisibleHelpRecentersWhenItsContentChangesAndFollowsScrolling)
{
    Button target("Target", container);
    target.setGeometry(230, 152, 100, 32);
    auto* tip = ToolTip::attach(&target, "A");
    scrollArea->show();
    QApplication::processEvents();
    requestHelp(&target);
    ASSERT_TRUE(tip->isVisible());
    const auto centerX = target.mapToGlobal(target.rect().center()).x();
    tip->setText("A wider description of this command");
    EXPECT_NEAR(tip->geometry().center().x(), centerX, 1);
    tip->setMargins(QMargins(22, 6, 22, 6));
    EXPECT_NEAR(tip->geometry().center().x(), centerX, 1);
    const auto top = tip->y();
    scrollArea->verticalScrollBar()->setValue(32);
    EXPECT_EQ(tip->y(), top - 32);
    scrollArea->verticalScrollBar()->setValue(scrollArea->verticalScrollBar()->maximum());
    EXPECT_FALSE(tip->isVisible());
}

TEST_F(ToolTipTest, ValueBubblesHaveFinalGeometryAtShowAndFollowTheirOwner)
{
    QWidget panel(container);
    panel.setGeometry(40, 140, 400, 160);
    Slider slider(&panel);
    RangeSlider range(&panel);
    slider.setGeometry(10, 10, 360, 36);
    range.setGeometry(10, 70, 360, 36);
    slider.setRange(0, 100);
    range.setRange(0, 100);
    range.setValues(10, 90);
    scrollArea->show();
    QApplication::processEvents();
    for (QWidget* control : {static_cast<QWidget*>(&slider), static_cast<QWidget*>(&range)}) {
        FirstTipShow first;
        qApp->installEventFilter(&first);
        const QPoint point(112, 18);
        QTest::mousePress(control, Qt::LeftButton, Qt::NoModifier, point);
        auto* tip = control->findChild<ToolTip*>();
        ASSERT_NE(tip, nullptr);
        ASSERT_TRUE(tip->isVisible());
        EXPECT_EQ(first.text, QString::number(control == &slider ? slider.sliderPosition() : range.lowerPosition()));
        EXPECT_EQ(first.position, tip->pos());
        EXPECT_NEAR(tip->geometry().center().x(), control->mapToGlobal(point).x(), 3);
        const auto before = tip->pos();
        panel.move(panel.pos() + QPoint(15, 20));
        EXPECT_EQ(tip->pos(), before + QPoint(15, 20));
        QTest::mouseRelease(control, Qt::LeftButton, Qt::NoModifier, point);
    }
}

TEST_F(ToolTipTest, SwitchingTargetsRetiresEvenAFadingBubble)
{
    Button a("First", container);
    Button b("Second", container);
    a.move(12, 12);
    b.move(12, 86);
    auto* first = ToolTip::attach(&a, "First");
    auto* second = ToolTip::attach(&b, "Second");
    first->setObjectName("customName");
    EXPECT_EQ(ToolTip::attach(&a, "Updated"), first);
    first->setAnimationEnabled(false);
    scrollArea->show();
    requestHelp(&a);
    ASSERT_TRUE(first->isVisible());
    first->setAnimationEnabled(true);
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(&a, &leave);
    EXPECT_TRUE(first->isVisible());
    requestHelp(&b);
    EXPECT_FALSE(first->isVisible());
    EXPECT_DOUBLE_EQ(opacityEffectFor(*first)->opacity(), 0.0);
    EXPECT_TRUE(second->isVisible());

    // No intervening Leave, then an out-of-order Leave on the old target.
    requestHelp(&a);
    QApplication::sendEvent(&b, &leave);
    EXPECT_FALSE(second->isVisible());
    ASSERT_TRUE(QTest::qWaitFor([&] { return opacityEffectFor(*first)->opacity() == 1.0; }, 1000));
    EXPECT_TRUE(first->isVisible());
    EXPECT_TRUE(first->isAnimationEnabled());
}

TEST_F(ToolTipTest, InvalidatingTheOwnerClearsOnlyItsOwnHint)
{
    Button a("First", container);
    auto* b = new Button("Second", container);
    auto* first = ToolTip::attach(&a, "Help");
    QPointer<ToolTip> second = ToolTip::attach(b, "Help");
    scrollArea->show();
    requestHelp(&a);
    ASSERT_TRUE(first->isVisible());
    first->setText({});
    EXPECT_FALSE(first->isVisible());
    first->setText("New help");
    requestHelp(&a);
    a.setDisabled(true);
    EXPECT_FALSE(first->isVisible());
    requestHelp(&a);
    EXPECT_FALSE(first->isVisible());
    a.setEnabled(true);
    requestHelp(b);
    ASSERT_TRUE(second->isVisible());
    a.hide();
    EXPECT_TRUE(second->isVisible());
    delete b;
    EXPECT_TRUE(second.isNull());
    requestHelp(&a);
    EXPECT_FALSE(first->isVisible());
    a.show();
    requestHelp(&a);
    ASSERT_TRUE(first->isVisible());
    QEvent deactivate(QEvent::WindowDeactivate);
    QApplication::sendEvent(scrollArea, &deactivate);
    EXPECT_FALSE(first->isVisible());
}

TEST_F(ToolTipTest, DragValueWinsOverDelayedHoverUntilRelease)
{
    Slider slider(container);
    slider.setGeometry(20, 40, 200, 36);
    auto* attached = ToolTip::attach(&slider, "Drag to change");
    scrollArea->show();
    const auto center = slider.rect().center();
    QTest::mousePress(&slider, Qt::LeftButton, Qt::NoModifier, center);
    const auto tips = slider.findChildren<ToolTip*>(QString(), Qt::FindDirectChildrenOnly);
    ASSERT_EQ(tips.size(), 2);
    auto* value = tips.first() == attached ? tips.last() : tips.first();
    ASSERT_TRUE(value->isVisible());
    EXPECT_EQ(value->text(), QString::number(slider.value()));
    requestHelp(&slider);
    EXPECT_FALSE(attached->isVisible());
    EXPECT_TRUE(value->isVisible());
    QTest::mouseRelease(&slider, Qt::LeftButton, Qt::NoModifier, center);
    requestHelp(&slider);
    EXPECT_TRUE(attached->isVisible());
    EXPECT_FALSE(value->isVisible());
}

TEST_F(ToolTipTest, ExplicitlyPresentedIndependentBubblesStayCallerOwned)
{
    ToolTip manual;
    manual.setText("Pinned");
    manual.setAnimationEnabled(false);
    Button button("Target", container);
    auto* tip = ToolTip::attach(&button, "Automatic");
    scrollArea->show();
    manual.show();
    requestHelp(&button);
    EXPECT_TRUE(manual.isVisible());
    EXPECT_TRUE(tip->isVisible());
    button.hide();
    EXPECT_FALSE(tip->isVisible());
    EXPECT_TRUE(manual.isVisible());
}

TEST_F(ToolTipTest, SwitchingHostsDoesNotLetOldOwnerDismissNewHint)
{
    Button other("Other");
    Button button("Target", container);
    auto* first = ToolTip::attach(&button, "First");
    auto* second = ToolTip::attach(&other, "Second");
    scrollArea->show();
    other.show();
    requestHelp(&button);
    ASSERT_TRUE(first->isVisible());
    requestHelp(&other);
    EXPECT_FALSE(first->isVisible());
    ASSERT_TRUE(second->isVisible());
    scrollArea->hide();
    EXPECT_TRUE(second->isVisible());
    other.hide();
    EXPECT_FALSE(second->isVisible());
}

TEST_F(ToolTipTest, StylingPropertiesRemainStable)
{
    ToolTip tooltip;
    tooltip.setText("Styled ToolTip");

    const QMargins margins(20, 10, 18, 8);
    tooltip.setMargins(margins);
    EXPECT_EQ(tooltip.margins(), margins);

    QFont font;
    font.setPixelSize(15);
    font.setItalic(true);
    tooltip.setFont(font);

    EXPECT_EQ(tooltip.text(), QStringLiteral("Styled ToolTip"));
    EXPECT_EQ(tooltip.font().pixelSize(), 15);
    EXPECT_TRUE(tooltip.font().italic());
    EXPECT_TRUE(tooltip.windowFlags() & Qt::ToolTip);
    EXPECT_TRUE(tooltip.windowFlags() & Qt::FramelessWindowHint);
}

TEST_F(ToolTipTest, ThemeSourceInheritsLocalOverride)
{
    fluent::FluentElement::setTheme(fluent::FluentElement::Dark);
    container->onThemeUpdated();

    auto* host = new QWidget(container);
    host->setProperty("fluentThemeOverride", static_cast<int>(fluent::FluentElement::Light));
    host->setGeometry(24, 24, 220, 120);
    host->show();

    auto* target = new Button(QStringLiteral("Target"), host);
    target->setGeometry(16, 16, 96, 32);
    target->show();

    ToolTip tooltip;
    tooltip.setText(QStringLiteral("Local theme"));
    tooltip.setThemeSource(target);

    EXPECT_EQ(tooltip.effectiveTheme(), fluent::FluentElement::Light);
    EXPECT_EQ(tooltip.themeColors().bgLayer, QColor("#FFFFFF"));
    EXPECT_EQ(target->effectiveTheme(), fluent::FluentElement::Light);
}

TEST_F(ToolTipTest, AnimationEnabledDefaultAndDisabledBehavior)
{
    ToolTip tooltip;
    tooltip.setText("Animation disabled");

    EXPECT_TRUE(tooltip.isAnimationEnabled());

    QSignalSpy animationSpy(&tooltip, &ToolTip::animationEnabledChanged);
    tooltip.setAnimationEnabled(false);
    EXPECT_FALSE(tooltip.isAnimationEnabled());
    EXPECT_EQ(animationSpy.count(), 1);

    tooltip.show();
    QApplication::processEvents();
    EXPECT_TRUE(tooltip.isVisible());
    ASSERT_NE(opacityEffectFor(tooltip), nullptr);
    EXPECT_NEAR(opacityEffectFor(tooltip)->opacity(), 1.0, 0.001);
    EXPECT_DOUBLE_EQ(tooltip.windowOpacity(), 1.0);

    tooltip.hide();
    QApplication::processEvents();
    EXPECT_FALSE(tooltip.isVisible());
    EXPECT_NEAR(opacityEffectFor(tooltip)->opacity(), 0.0, 0.001);
    EXPECT_DOUBLE_EQ(tooltip.windowOpacity(), 1.0);
}

TEST_F(ToolTipTest, MotionPolicyDisabledSettlesShowAndHideSynchronously)
{
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);
    ToolTip tooltip;
    tooltip.setText(QStringLiteral("No motion"));

    tooltip.show();

    EXPECT_TRUE(tooltip.isVisible());
    ASSERT_NE(opacityEffectFor(tooltip), nullptr);
    EXPECT_NEAR(opacityEffectFor(tooltip)->opacity(), 1.0, 0.001);

    tooltip.hide();

    EXPECT_FALSE(tooltip.isVisible());
    EXPECT_NEAR(opacityEffectFor(tooltip)->opacity(), 0.0, 0.001);
}

TEST_F(ToolTipTest, AnimatedHideKeepsVisibleUntilFadeOutCompletes)
{
    ToolTip tooltip;
    tooltip.setText("Animated hide");

    tooltip.setAnimationEnabled(false);
    tooltip.show();
    QApplication::processEvents();
    ASSERT_TRUE(tooltip.isVisible());
    ASSERT_NE(opacityEffectFor(tooltip), nullptr);
    EXPECT_NEAR(opacityEffectFor(tooltip)->opacity(), 1.0, 0.001);

    tooltip.setAnimationEnabled(true);
    tooltip.hide();
    QApplication::processEvents();

    EXPECT_TRUE(tooltip.isVisible());
    ASSERT_TRUE(QTest::qWaitFor([&] { return !tooltip.isVisible(); }, 1000));
    EXPECT_NEAR(opacityEffectFor(tooltip)->opacity(), 0.0, 0.001);
    EXPECT_DOUBLE_EQ(tooltip.windowOpacity(), 1.0);
}

TEST_F(ToolTipTest, HideDuringEntryReversesCleanly)
{
    ToolTip tooltip;
    tooltip.setText("Reverse during entry");

    tooltip.show();
    QApplication::processEvents();
    ASSERT_TRUE(tooltip.isVisible());
    ASSERT_NE(opacityEffectFor(tooltip), nullptr);
    ASSERT_TRUE(QTest::qWaitFor([&] { return opacityEffectFor(tooltip)->opacity() > 0.0; }, 1000));

    tooltip.hide();
    QApplication::processEvents();

    EXPECT_TRUE(tooltip.isVisible());
    ASSERT_TRUE(QTest::qWaitFor([&] { return !tooltip.isVisible(); }, 1000));
    EXPECT_NEAR(opacityEffectFor(tooltip)->opacity(), 0.0, 0.001);
    EXPECT_DOUBLE_EQ(tooltip.windowOpacity(), 1.0);
}

TEST_F(ToolTipTest, VisualGallery)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST")) {
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    }
    if (qEnvironmentVariableIsSet("QT_QPA_PLATFORM") && qEnvironmentVariable("QT_QPA_PLATFORM") == "offscreen") {
        GTEST_SKIP() << "Skipping visual test in offscreen mode";
    }

    using Edge = AnchorLayout::Edge;

    // --- Title ---
    Label* title = new Label("ToolTip Gallery", container);
    QFont f = title->font();
    f.setPixelSize(20);
    f.setBold(true);
    title->setFont(f);
    title->anchors()->top = {container, Edge::Top, 20};
    title->anchors()->left = {container, Edge::Left, 40};
    layout->addWidget(title);

    // --- 1. Simple ToolTip ---
    Label* section1 = new Label("1. Button with a simple ToolTip", container);
    section1->anchors()->top = {title, Edge::Bottom, 30};
    section1->anchors()->left = {container, Edge::Left, 40};
    layout->addWidget(section1);

    Button* btn1 = new Button("Hover me", container);
    btn1->anchors()->top = {section1, Edge::Bottom, 10};
    btn1->anchors()->left = {container, Edge::Left, 40};
    layout->addWidget(btn1);

    ToolTip::attach(btn1, "Button with a simple ToolTip");

    // --- 2. Custom Config ToolTip ---
    Label* section2 = new Label("2. Custom Config (Margins, Font)", container);
    section2->anchors()->top = {btn1, Edge::Bottom, 60};
    section2->anchors()->left = {container, Edge::Left, 40};
    layout->addWidget(section2);

    Button* btn2 = new Button("Hover for Custom ToolTip", container);
    btn2->anchors()->top = {section2, Edge::Bottom, 10};
    btn2->anchors()->left = {container, Edge::Left, 40};
    layout->addWidget(btn2);

    ToolTip* tip2 = ToolTip::attach(btn2, "Custom Font & Large Margins");
    QFont customFont;
    customFont.setItalic(true);
    customFont.setPixelSize(16);
    tip2->setFont(customFont);
    tip2->setMargins(QMargins(20, 10, 20, 10));

    scrollArea->show();
    if (tests::support::shouldCaptureVisualSnapshot()) {
        ASSERT_TRUE(tests::support::captureVisualSnapshot(scrollArea));
        tip2->setAnimationEnabled(false);
        requestHelp(btn2);
        ASSERT_TRUE(tip2->isVisible());
        tests::support::VisualSnapshotOptions options;
        options.variant = QStringLiteral("custom");
        ASSERT_TRUE(tests::support::captureVisualSnapshot(tip2, options));
        return;
    }

    QApplication::exec();
}

TEST_F(ToolTipTest, DisabledStateAppliesDisabledTextColor)
{
    ToolTip tip;
    tip.setText(QStringLiteral("Tooltip copy"));
    auto* label = tip.findChild<Label*>();
    ASSERT_NE(label, nullptr);

    const QString enabledStyle = label->styleSheet();
    tip.setEnabled(false);
    EXPECT_NE(label->styleSheet(), enabledStyle);
}
