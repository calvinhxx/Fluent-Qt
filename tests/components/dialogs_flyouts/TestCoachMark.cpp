
#include <QApplication>
#include <QGuiApplication>
#include <QLabel>
#include <QMenu>
#include <QPointer>
#include <QScreen>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>
#include <QVBoxLayout>
#include <gtest/gtest.h>

#include <cstdlib>

#include "components/basicinput/Button.h"
#include "components/dialogs_flyouts/CoachMark.h"
#include "components/dialogs_flyouts/Popup.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/QMLPlus.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/textfields/Label.h"
#include "design/Typography.h"

#include <QImage>

using namespace fluent::dialogs_flyouts;
using fluent::basicinput::Button;
using fluent::textfields::Label;

// Shadow margin baked into the outer window size by CoachMark (see OverlayGeometry).
static constexpr int kShadowMargin = ::fluent::overlay::defaultShadowMargin(); // 16

namespace {

// ── FluentTestWindow ─────────────────────────────────────────────────────────
class FluentTestWindow : public QWidget, public fluent::FluentElement {
public:
    using QWidget::QWidget;
    void onThemeUpdated() override
    {
        const auto& c = themeColors();
        setStyleSheet(QString("background-color: %1;").arg(c.bgCanvas.name()));
    }
};

} // namespace

// ── Fixture ──────────────────────────────────────────────────────────────────
class CoachMarkTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
        // Centre the host on screen so a coach mark fits on every side without clamping.
        // zh_CN: 把宿主窗口放在屏幕中央，使 coach mark 在任意方向都放得下、不被裁剪。
        const QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
        window = new FluentTestWindow();
        window->setFixedSize(640, 480);
        window->move(avail.center() - QPoint(320, 240));
        window->setWindowTitle("CoachMark Test");
        window->onThemeUpdated();
        window->show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window));
    }

    void TearDown() override
    {
        delete window;
        window = nullptr;
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    }

    Button* makeTarget(const QPoint& pos, const QSize& size = QSize(120, 32))
    {
        auto* btn = new Button("Target", window);
        btn->setFixedSize(size);
        btn->move(pos);
        btn->show();
        return btn;
    }

    QRect targetGlobalRect(QWidget* target) const { return QRect(target->mapToGlobal(QPoint(0, 0)), target->size()); }

    // Visible card rect of the coach mark in global coordinates.
    QRect cardGlobalRect(CoachMark* coach) const
    {
        const QRect card = ::fluent::overlay::visibleCardRect(coach->rect());
        return QRect(coach->mapToGlobal(card.topLeft()), card.size());
    }

    FluentTestWindow* window = nullptr;
};

TEST_F(CoachMarkTest, OversizedCardRemainsOpenWhenTheOwnerShrinks)
{
    auto* target = makeTarget(QPoint(10, 10));
    CoachMark coach(window);
    coach.setCardSize(QSize(300, 140));
    coach.setTarget(target);
    coach.open();
    window->setFixedSize(150, 90);
    QApplication::processEvents();
    EXPECT_TRUE(coach.isOpen());
    EXPECT_EQ(coach.pos(), ::fluent::overlay::overlaySurfaceRect(window).topLeft());

    coach.setCardSize(QSize(12, 12));
    for (auto placement : {CoachMark::Bottom, CoachMark::Right}) {
        coach.setPlacement(placement);
        EXPECT_TRUE(coach.isOpen());
        EXPECT_FALSE(coach.grab().isNull());
    }
    coach.close();
}

// ── 1. Default property values match the documented contract ─────────────────
TEST_F(CoachMarkTest, DefaultProperties)
{
    CoachMark coach(window);

    EXPECT_FALSE(coach.isOpen());
    EXPECT_EQ(coach.target(), nullptr);
    EXPECT_EQ(coach.placement(), CoachMark::Auto);
    EXPECT_EQ(coach.surfaceMode(), CoachMark::SameWindowSurface);
    EXPECT_EQ(coach.cardSize(), QSize(330, 168));
    EXPECT_NE(coach.contentHost(), nullptr);

    // Outer window already sized for the default card + shadow margin on each side.
    EXPECT_EQ(coach.size(), QSize(330 + 2 * kShadowMargin, 168 + 2 * kShadowMargin));
}

// ── 2. cardSize resizes the outer window and is a no-op when unchanged ────────
TEST_F(CoachMarkTest, CardSizeResizesOuterWindowAndIsIdempotent)
{
    CoachMark coach(window);

    coach.setCardSize(QSize(300, 160));
    EXPECT_EQ(coach.cardSize(), QSize(300, 160));
    EXPECT_EQ(coach.size(), QSize(300 + 2 * kShadowMargin, 160 + 2 * kShadowMargin));

    // Re-setting the same value must keep state stable (convention: no-op setter).
    coach.setCardSize(QSize(300, 160));
    EXPECT_EQ(coach.cardSize(), QSize(300, 160));
    EXPECT_EQ(coach.size(), QSize(300 + 2 * kShadowMargin, 160 + 2 * kShadowMargin));

    // contentHost fills the visible card area.
    EXPECT_EQ(coach.contentHost()->size(), QSize(300, 160));
}

// ── 3. open()/close() flip isOpen and emit the state signals once ────────────
TEST_F(CoachMarkTest, OpenCloseToggleStateAndEmitOnce)
{
    auto* target = makeTarget(QPoint(260, 220));

    CoachMark coach(window);
    coach.setTarget(target);

    QSignalSpy openChangedSpy(&coach, &CoachMark::openChanged);
    QSignalSpy openedSpy(&coach, &CoachMark::opened);
    QSignalSpy closedSpy(&coach, &CoachMark::closed);

    coach.open();
    EXPECT_TRUE(coach.isOpen());
    ASSERT_EQ(openChangedSpy.count(), 1);
    EXPECT_TRUE(openChangedSpy.last().at(0).toBool());
    ASSERT_TRUE(QTest::qWaitFor([&]() { return openedSpy.count() == 1; }, 1000));

    // Opening again while open is a no-op — no duplicate signals.
    coach.open();
    EXPECT_EQ(openedSpy.count(), 1);
    EXPECT_EQ(openChangedSpy.count(), 1);

    coach.close();
    EXPECT_FALSE(coach.isOpen());
    ASSERT_EQ(openChangedSpy.count(), 2);
    EXPECT_FALSE(openChangedSpy.last().at(0).toBool());
    EXPECT_EQ(closedSpy.count(), 0);
    ASSERT_TRUE(QTest::qWaitFor([&]() { return closedSpy.count() == 1; }, 1000));

    // Closing again while closed is a no-op.
    coach.close();
    EXPECT_EQ(closedSpy.count(), 1);
    EXPECT_EQ(openChangedSpy.count(), 2);
}

TEST_F(CoachMarkTest, MotionPolicyDisabledSettlesOpenAndCloseSynchronously)
{
    auto* target = makeTarget(QPoint(260, 220));
    CoachMark coach(window);
    coach.setTarget(target);
    QSignalSpy openChangedSpy(&coach, &CoachMark::openChanged);
    QSignalSpy openedSpy(&coach, &CoachMark::opened);
    QSignalSpy closedSpy(&coach, &CoachMark::closed);

    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);
    coach.open();

    EXPECT_TRUE(coach.isOpen());
    EXPECT_EQ(openChangedSpy.count(), 1);
    EXPECT_EQ(openedSpy.count(), 1);

    coach.close();

    EXPECT_FALSE(coach.isOpen());
    EXPECT_FALSE(coach.isVisible());
    EXPECT_EQ(openChangedSpy.count(), 2);
    EXPECT_EQ(closedSpy.count(), 1);
}

// ── 4. setOpen() delegates to open()/close() ─────────────────────────────────
TEST_F(CoachMarkTest, OpenChangedHandlerCanSynchronouslyDeleteCoachMark)
{
    auto* target = makeTarget(QPoint(260, 220));
    auto* coach = new CoachMark(window);
    coach->setTarget(target);
    QPointer<CoachMark> guard(coach);
    QObject::connect(coach, &CoachMark::openChanged, window, [coach](bool open) {
        if (open)
            delete coach;
    });

    coach->open();

    EXPECT_TRUE(guard.isNull());
}

TEST_F(CoachMarkTest, SetOpenDelegates)
{
    auto* target = makeTarget(QPoint(260, 220));

    CoachMark coach(window);
    coach.setTarget(target);

    coach.setOpen(true);
    EXPECT_TRUE(coach.isOpen());
    coach.setOpen(false);
    EXPECT_FALSE(coach.isOpen());
}

TEST_F(CoachMarkTest, EscapeInUnrelatedWindowDoesNotDismiss)
{
    auto* target = makeTarget(QPoint(260, 220));
    target->setFocus(Qt::OtherFocusReason);

    CoachMark coach(window);
    coach.setTarget(target);
    coach.open();

    QWidget otherWindow;
    otherWindow.resize(240, 120);
    Button otherTarget(QStringLiteral("Other window"), &otherWindow);
    otherTarget.setGeometry(24, 24, 140, 32);
    otherWindow.show();
    otherTarget.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&otherWindow));

    QTest::keyClick(&otherTarget, Qt::Key_Escape);

    EXPECT_TRUE(coach.isOpen());
    coach.close();
}

TEST_F(CoachMarkTest, ActiveMenuHandlesEscapeBeforeCoachMark)
{
    auto* target = makeTarget(QPoint(260, 220));
    target->setFocus(Qt::OtherFocusReason);

    CoachMark coach(window);
    coach.setTarget(target);
    coach.open();

    QMenu menu(target);
    menu.addAction(QStringLiteral("Action"));
    menu.popup(target->mapToGlobal(QPoint(0, target->height())));
    ASSERT_TRUE(QTest::qWaitFor([&menu]() { return menu.isVisible(); }, 1000));

    QTest::keyClick(&menu, Qt::Key_Escape);

    EXPECT_TRUE(QTest::qWaitFor([&menu]() { return !menu.isVisible(); }, 1000));
    EXPECT_TRUE(coach.isOpen());

    QTest::keyClick(target, Qt::Key_Escape);
    EXPECT_FALSE(coach.isOpen());
}

TEST_F(CoachMarkTest, RaisedSameWindowPopupHandlesEscapeBeforeCoachMark)
{
    auto* target = makeTarget(QPoint(260, 220));
    target->setFocus(Qt::OtherFocusReason);

    Popup popup(window);
    popup.setAnimationEnabled(false);
    popup.setClosePolicy(Popup::CloseOnEscape);
    popup.open();

    CoachMark coach(window);
    coach.setTarget(target);
    coach.open();
    popup.raise();

    QTest::keyClick(&popup, Qt::Key_Escape);

    EXPECT_FALSE(popup.isOpen());
    EXPECT_TRUE(coach.isOpen());
    coach.close();
}

TEST_F(CoachMarkTest, HostsAsChildOfOwnerTopLevel)
{
    auto* target = makeTarget(QPoint(260, 220));

    CoachMark coach(window);
    coach.setTarget(target);
    coach.open();
    QApplication::processEvents();

    EXPECT_EQ(coach.parentWidget(), window);
    EXPECT_EQ(coach.windowType(), Qt::Widget);
    EXPECT_EQ(coach.surfaceMode(), CoachMark::SameWindowSurface);

    coach.close();
}

TEST_F(CoachMarkTest, DoesNotPromoteOwnerContentToNative)
{
    // Same-window CoachMark must not sticky-promote overlapping owner content to WA_NativeWindow.
    // zh_CN: 同窗口 CoachMark 不得把重叠宿主内容粘性提升为 WA_NativeWindow。
    auto* content = new QWidget(window);
    content->setObjectName(QStringLiteral("ownerContent"));
    content->setGeometry(0, 0, 600, 500);
    window->show();
    QApplication::processEvents();
    ASSERT_FALSE(content->testAttribute(Qt::WA_NativeWindow));

    CoachMark coach(window);
    coach.setTarget(content);
    coach.open();
    QApplication::processEvents();
    coach.close();
    QApplication::processEvents();

    EXPECT_FALSE(content->testAttribute(Qt::WA_NativeWindow));
    EXPECT_EQ(content->windowHandle(), nullptr);
}

// ── 5. Bottom placement: card sits below the target, horizontally centred ────
TEST_F(CoachMarkTest, BottomPlacementSitsBelowTarget)
{
    auto* target = makeTarget(QPoint(260, 180));

    CoachMark coach(window);
    coach.setCardSize(QSize(300, 140));
    coach.setPlacement(CoachMark::Bottom);
    coach.setTarget(target);
    coach.open();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(window));

    const QRect tgt = targetGlobalRect(target);
    const QRect card = cardGlobalRect(&coach);

    EXPECT_GT(card.top(), tgt.bottom());
    EXPECT_NEAR(card.center().x(), tgt.center().x(), 2);
}

// ── 6. Right placement: card sits to the right of the target, vert. centred ──
TEST_F(CoachMarkTest, RightPlacementSitsRightOfTarget)
{
    auto* target = makeTarget(QPoint(180, 200));

    CoachMark coach(window);
    coach.setCardSize(QSize(280, 130));
    coach.setPlacement(CoachMark::Right);
    coach.setTarget(target);
    coach.open();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(window));

    const QRect tgt = targetGlobalRect(target);
    const QRect card = cardGlobalRect(&coach);

    EXPECT_GT(card.left(), tgt.right());
    EXPECT_NEAR(card.center().y(), tgt.center().y(), 2);
}

// ── 7. No target → centred over the owner window ─────────────────────────────
TEST_F(CoachMarkTest, NoTargetCentersOverOwner)
{
    CoachMark coach(window);
    coach.setCardSize(QSize(300, 140));
    coach.open();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(window));

    EXPECT_NEAR(coach.geometry().center().x(), window->rect().center().x(), 2);
    EXPECT_NEAR(coach.geometry().center().y(), window->rect().center().y(), 2);
}

TEST_F(CoachMarkTest, SameWindowSurfaceCentersInsideOwnerAndTracksResize)
{
    window->setMinimumSize(0, 0);
    window->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);

    CoachMark coach(window, CoachMark::SameWindowSurface);
    coach.setCardSize(QSize(260, 128));
    coach.open();
    QApplication::processEvents();

    EXPECT_TRUE(coach.isOpen());
    EXPECT_EQ(coach.surfaceMode(), CoachMark::SameWindowSurface);
    EXPECT_EQ(coach.parentWidget(), window);
    EXPECT_EQ(coach.windowType(), Qt::Widget);
    EXPECT_NEAR(coach.geometry().center().x(), window->rect().center().x(), 2);
    EXPECT_NEAR(coach.geometry().center().y(), window->rect().center().y(), 2);

    window->resize(760, 560);
    const bool recentered = QTest::qWaitFor(
        [&]() {
            return std::abs(coach.geometry().center().x() - window->rect().center().x()) <= 2
                && std::abs(coach.geometry().center().y() - window->rect().center().y()) <= 2;
        },
        1000);
    EXPECT_TRUE(recentered);
}

// ── 8. Retargeting while open keeps it open and glides to the new target ─────
TEST_F(CoachMarkTest, RetargetWhileOpenGlidesToNewTarget)
{
    auto* first = makeTarget(QPoint(160, 200));
    auto* second = makeTarget(QPoint(420, 200));

    CoachMark coach(window);
    coach.setCardSize(QSize(240, 120));
    coach.setPlacement(CoachMark::Bottom);
    coach.setTarget(first);
    coach.open();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(window));
    ASSERT_TRUE(QTest::qWaitFor([&coach] { return coach.isVisible(); }, 1000));
    ASSERT_TRUE(QTest::qWaitFor(
        [this, &coach, first] {
            return std::abs(cardGlobalRect(&coach).center().x() - targetGlobalRect(first).center().x()) <= 2;
        },
        1000));
    const QPoint initialPosition = coach.pos();

    coach.setTarget(second);
    EXPECT_TRUE(coach.isOpen());
    EXPECT_EQ(coach.target(), second);

    // The move is animated; wait for the card to settle under the new target.
    const bool glided = QTest::qWaitFor(
        [&]() {
            const QRect card = cardGlobalRect(&coach);
            // A compositor may finish placing the owner after exposure. Compare both
            // objects in the same current coordinate frame, not a startup snapshot.
            // zh_CN: 合成器可在曝光后继续放置宿主；比较当前坐标，避免使用启动时的旧全局位置。
            return std::abs(card.center().x() - targetGlobalRect(second).center().x()) <= 2;
        },
        1500);
    EXPECT_TRUE(glided);
    EXPECT_NE(coach.pos(), initialPosition);
}

// ── 9. Destroyed target is handled safely (QPointer auto-clears) ─────────────
TEST_F(CoachMarkTest, TracksMovingTargetAncestorAndClosesWhenClipped)
{
    auto* scrollingContent = new QWidget(window);
    scrollingContent->setGeometry(0, 0, window->width(), 900);
    scrollingContent->show();

    auto* target = new Button("Target", scrollingContent);
    target->setGeometry(260, 220, 120, 32);
    target->show();

    CoachMark coach(window);
    coach.setCardSize(QSize(240, 120));
    coach.setPlacement(CoachMark::Bottom);
    coach.setTarget(target);
    coach.open();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(window));
    const QPoint initialPosition = coach.pos();

    scrollingContent->move(0, -64);
    ASSERT_TRUE(QTest::qWaitFor([&] { return (coach.pos()) == (initialPosition - QPoint(0, 64)); }, 1000));

    scrollingContent->move(0, -500);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !coach.isOpen(); }, 1000));
}

TEST_F(CoachMarkTest, TargetDestroyedClearsPointer)
{
    auto* target = makeTarget(QPoint(260, 220));

    CoachMark coach(window);
    coach.setTarget(target);
    EXPECT_EQ(coach.target(), target);

    delete target;
    EXPECT_EQ(coach.target(), nullptr);

    // Opening with a cleared target falls back to centring — must not crash.
    coach.open();
    EXPECT_TRUE(coach.isOpen());
    coach.close();
}

// ── 10. The Placement enum is registered for the meta-object / QML ───────────
TEST_F(CoachMarkTest, OpenInheritsThemeOverrideFromTarget)
{
    fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    window->onThemeUpdated();

    auto* host = new QWidget(window);
    host->setProperty("fluentThemeOverride", static_cast<int>(fluent::FluentElement::Dark));
    host->setGeometry(120, 120, 260, 180);
    host->show();

    auto* target = new Button("Target", host);
    target->setGeometry(24, 24, 120, 32);
    target->show();

    CoachMark coach(window);
    coach.setTarget(target);
    coach.open();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(window));

    EXPECT_TRUE(coach.isOpen());
    EXPECT_EQ(coach.effectiveTheme(), fluent::FluentElement::Dark);
    EXPECT_EQ(coach.themeColors().bgLayer, QColor("#2C2C2C"));
    coach.close();
}

TEST_F(CoachMarkTest, PlacementEnumIsRegistered)
{
    const int index = CoachMark::staticMetaObject.indexOfEnumerator("Placement");
    ASSERT_GE(index, 0);
    const QMetaEnum meta = CoachMark::staticMetaObject.enumerator(index);
    EXPECT_EQ(meta.keyToValue("Bottom"), static_cast<int>(CoachMark::Bottom));
    EXPECT_EQ(meta.keyToValue("Right"), static_cast<int>(CoachMark::Right));

    const int surfaceIndex = CoachMark::staticMetaObject.indexOfEnumerator("SurfaceMode");
    ASSERT_GE(surfaceIndex, 0);
    const QMetaEnum surfaceMeta = CoachMark::staticMetaObject.enumerator(surfaceIndex);
    EXPECT_EQ(surfaceMeta.keyToValue("TopLevelSurface"), static_cast<int>(CoachMark::TopLevelSurface));
    EXPECT_EQ(surfaceMeta.keyToValue("SameWindowSurface"), static_cast<int>(CoachMark::SameWindowSurface));
}

TEST_F(CoachMarkTest, OpenWhenTargetReadyResolvesImmediateAndDelayedTargets)
{
    auto* immediateTarget = makeTarget(QPoint(180, 110));
    CoachMark immediateCoach(window);
    immediateCoach.openWhenTargetReady([immediateTarget]() { return immediateTarget; }, 500);
    EXPECT_TRUE(immediateCoach.isOpen());
    EXPECT_EQ(immediateCoach.target(), immediateTarget);
    immediateCoach.close();

    auto* delayedTarget = makeTarget(QPoint(220, 180));
    delayedTarget->hide();

    CoachMark delayedCoach(window);
    delayedCoach.setTargetTimeout(1000);
    EXPECT_EQ(delayedCoach.targetTimeout(), 1000);
    delayedCoach.openWhenTargetReady([delayedTarget]() { return delayedTarget; });
    EXPECT_FALSE(delayedCoach.isOpen());

    QTimer::singleShot(60, delayedTarget, [delayedTarget]() { delayedTarget->show(); });
    ASSERT_TRUE(QTest::qWaitFor([&]() { return delayedCoach.isOpen(); }, 1000));
    EXPECT_EQ(delayedCoach.target(), delayedTarget);
    delayedCoach.close();
}

TEST_F(CoachMarkTest, OpenWhenTargetReadyEmitsTimeoutAndHonorsCancel)
{
    CoachMark coach(window);
    QSignalSpy timedOutSpy(&coach, &CoachMark::targetTimedOut);
    coach.openWhenTargetReady([]() -> QWidget* { return nullptr; }, 80);
    EXPECT_FALSE(coach.isOpen());
    ASSERT_TRUE(QTest::qWaitFor([&]() { return timedOutSpy.count() == 1; }, 800));
    EXPECT_FALSE(coach.isOpen());

    auto* target = makeTarget(QPoint(160, 140));
    target->hide();
    CoachMark cancelledCoach(window);
    QSignalSpy cancelledTimeoutSpy(&cancelledCoach, &CoachMark::targetTimedOut);
    cancelledCoach.openWhenTargetReady([target]() { return target; }, 120);
    cancelledCoach.cancelPendingTarget();
    target->show();
    QTest::qWait(180);
    EXPECT_FALSE(cancelledCoach.isOpen());
    EXPECT_EQ(cancelledTimeoutSpy.count(), 0);
}

TEST_F(CoachMarkTest, Contract_PendingTargetKeepsResolverStateAndHonorsReplacement)
{
    auto* first = makeTarget(QPoint(80, 80));
    auto* second = makeTarget(QPoint(160, 120));
    CoachMark coach(window);
    QSignalSpy timedOut(&coach, &CoachMark::targetTimedOut);
    coach.openWhenTargetReady([first, attempt = 0]() mutable -> QWidget* { return ++attempt == 3 ? first : nullptr; },
        500);
    ASSERT_TRUE(QTest::qWaitFor([&] { return coach.isOpen(); }, 1000));
    EXPECT_EQ(coach.target(), first);
    EXPECT_EQ(timedOut.count(), 0);
    coach.close();

    coach.openWhenTargetReady([&]() -> QWidget* {
        coach.openWhenTargetReady([second] { return second; });
        return first;
    });
    EXPECT_EQ(coach.target(), second);
    EXPECT_TRUE(coach.isOpen());
}

TEST_F(CoachMarkTest, Contract_PendingTargetCanCancelFromItsOwnPoll)
{
    auto* target = makeTarget(QPoint(80, 80));
    CoachMark coach(window);
    int calls = 0;
    QSignalSpy timedOut(&coach, &CoachMark::targetTimedOut);
    coach.openWhenTargetReady(
        [&]() -> QWidget* {
            if (++calls == 1)
                return nullptr;
            coach.cancelPendingTarget();
            return target;
        },
        1000);
    ASSERT_TRUE(QTest::qWaitFor([&] { return calls >= 2; }, 1000));
    EXPECT_FALSE(coach.isOpen());
    EXPECT_EQ(coach.target(), nullptr);
    EXPECT_EQ(timedOut.count(), 0);
}

TEST_F(CoachMarkTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST")) {
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    }

    window->hide();

    auto* visual = new FluentTestWindow();
    visual->setFixedSize(720, 520);
    visual->setWindowTitle("CoachMark VisualCheck — click a target to point the coach mark at it");
    visual->onThemeUpdated();

    auto* coach = new CoachMark(visual);
    coach->setCardSize(QSize(320, 150));
    {
        auto* host = coach->contentHost();
        auto* layout = new QVBoxLayout(host);
        layout->setContentsMargins(18, 14, 14, 14);
        layout->setSpacing(8);
        auto* title = new Label("Bottom placement", host);
        title->setFluentTypography(Typography::FontRole::BodyStrong);
        layout->addWidget(title);
        auto* body = new Label(
            "The tail points back at the control you clicked. "
            "Pick another target to watch it glide.",
            host);
        body->setFluentTypography(Typography::FontRole::Body);
        body->setWordWrap(true);
        layout->addWidget(body);
        layout->addStretch(1);
        auto* gotIt = new Button("Got it", host);
        gotIt->setFluentStyle(Button::Accent);
        QObject::connect(gotIt, &Button::clicked, coach, [coach]() { coach->close(); });
        layout->addWidget(gotIt, 0, Qt::AlignRight);

        auto addTarget = [&](const QString& label, CoachMark::Placement placement, int x, int y) {
            auto* btn = new Button(label, visual);
            btn->setFixedSize(140, 32);
            btn->move(x, y);
            btn->show();
            QObject::connect(btn, &Button::clicked, coach, [coach, btn, title, placement, label]() {
                title->setText(label + QStringLiteral(" placement"));
                coach->setPlacement(placement);
                coach->setTarget(btn);
                coach->open();
            });
        };

        addTarget("Bottom", CoachMark::Bottom, 290, 120);
        addTarget("Top", CoachMark::Top, 290, 380);
        addTarget("Right", CoachMark::Right, 120, 250);
        addTarget("Left", CoachMark::Left, 460, 250);
    }

    visual->show();
    qApp->exec();
    delete visual;
}
