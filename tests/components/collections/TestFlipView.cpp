#include "compatibility/QtCompat.h"
#include "components/collections/FlipView.h"
#include "components/foundation/MotionPolicy.h"
#include "components/scrolling/ImageViewer.h"
#include <QApplication>
#include <QImage>
#include <QPropertyAnimation>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTest>
#include <QWheelEvent>
#include <gtest/gtest.h>
#include <functional>

using namespace fluent::collections;

namespace {
void moveWithButton(QWidget* target, const QPoint& pos)
{
    FLUENT_MAKE_MOUSE_EVENT(move, QEvent::MouseMove, target, pos, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(target, &move);
}
} // namespace

// ── 默认属性 ─────────────────────────────────────────────────────────────────

TEST(FlipViewTest, DefaultPropertyValues)
{
    FlipView fv;
    EXPECT_EQ(fv.currentIndex(), -1);
    EXPECT_EQ(fv.orientation(), Qt::Horizontal);
    EXPECT_TRUE(fv.showNavigationButtons());
    EXPECT_TRUE(fv.areNavigationButtonsVisible());
    EXPECT_TRUE(fv.showPageIndicator());
    EXPECT_TRUE(fv.isPageIndicatorVisible());
    EXPECT_EQ(fv.pageCount(), 0);
}

// ── 页面管理 ─────────────────────────────────────────────────────────────────

TEST(FlipViewTest, EditingPagesPreservesTheCurrentPageUntilItIsRemoved)
{
    FlipView view;
    QWidget first, middle, last;
    EXPECT_EQ(view.pageAt(-1), nullptr);
    EXPECT_EQ(view.pageAt(0), nullptr);
    view.addPage(&middle);
    EXPECT_EQ(view.pageCount(), 1);
    EXPECT_EQ(view.currentIndex(), 0);
    EXPECT_EQ(view.pageAt(0), &middle);
    view.addPage(&last);
    EXPECT_EQ(view.currentIndex(), 0);
    view.insertPage(0, &first);
    EXPECT_EQ(view.pageCount(), 3);
    EXPECT_EQ(view.pageAt(0), &first);
    EXPECT_EQ(view.pageAt(1), &middle);
    EXPECT_EQ(view.pageAt(2), &last);
    EXPECT_EQ(view.pageAt(5), nullptr);
    EXPECT_EQ(view.currentIndex(), 1);

    view.setCurrentIndex(2);
    view.removePage(0);
    EXPECT_EQ(first.parentWidget(), nullptr);
    EXPECT_EQ(view.pageCount(), 2);
    EXPECT_EQ(view.currentIndex(), 1);
    EXPECT_EQ(view.pageAt(1), &last);
    view.removePage(1);
    EXPECT_EQ(last.parentWidget(), nullptr);
    EXPECT_EQ(view.pageAt(0), &middle);
    EXPECT_EQ(view.currentIndex(), 0);
    view.removePage(0);
    EXPECT_EQ(middle.parentWidget(), nullptr);
    EXPECT_EQ(view.pageCount(), 0);
    EXPECT_EQ(view.currentIndex(), -1);
}

TEST(FlipViewTest, ExplicitOwnershipReleaseAppliesConfiguredPolicy)
{
    FlipView fv;

    QPointer<QWidget> owned = new QWidget;
    ASSERT_TRUE(fv.addPage(owned.data(), fluent::WidgetOwnership::Owned));
    EXPECT_EQ(fv.pageOwnershipAt(0), fluent::WidgetOwnership::Owned);
    EXPECT_TRUE(fv.releasePage(0));
    EXPECT_TRUE(owned.isNull());

    auto* borrowed = new QWidget;
    ASSERT_TRUE(fv.addPage(borrowed, fluent::WidgetOwnership::Borrowed));
    EXPECT_TRUE(fv.releasePage(0));
    EXPECT_EQ(borrowed->parentWidget(), nullptr);
    delete borrowed;

    QWidget originalParent;
    auto* reparented = new QWidget(&originalParent);
    ASSERT_TRUE(fv.addPage(reparented, fluent::WidgetOwnership::Reparented));
    EXPECT_EQ(reparented->parentWidget(), &fv);
    EXPECT_TRUE(fv.releasePage(0));
    EXPECT_EQ(reparented->parentWidget(), &originalParent);

    EXPECT_FALSE(fv.releasePage(-1));
    EXPECT_FALSE(fv.releasePage(0));
}

TEST(FlipViewTest, HostDestructionHonorsExplicitOwnership)
{
    QWidget originalParent;
    QPointer<QWidget> owned = new QWidget;
    auto* borrowed = new QWidget;
    auto* reparented = new QWidget(&originalParent);
    auto* fv = new FlipView;

    ASSERT_TRUE(fv->addPage(owned.data(), fluent::WidgetOwnership::Owned));
    ASSERT_TRUE(fv->addPage(borrowed, fluent::WidgetOwnership::Borrowed));
    ASSERT_TRUE(fv->addPage(reparented, fluent::WidgetOwnership::Reparented));

    delete fv;

    EXPECT_TRUE(owned.isNull());
    EXPECT_EQ(borrowed->parentWidget(), nullptr);
    EXPECT_EQ(reparented->parentWidget(), &originalParent);
    delete borrowed;
}

TEST(FlipViewTest, TakePageTransfersWithoutApplyingOwnership)
{
    QWidget originalParent;
    auto* page = new QWidget(&originalParent);
    FlipView fv;
    ASSERT_TRUE(fv.addPage(page, fluent::WidgetOwnership::Reparented));

    QWidget* taken = fv.takePage(0);

    EXPECT_EQ(taken, page);
    EXPECT_EQ(taken->parentWidget(), nullptr);
    EXPECT_EQ(fv.pageCount(), 0);
    EXPECT_EQ(fv.takePage(0), nullptr);
    delete taken;
}

TEST(FlipViewTest, RejectsInvalidPagesAndTracksExternalDestruction)
{
    FlipView fv;
    auto* page = new QWidget;
    EXPECT_FALSE(fv.addPage(nullptr, fluent::WidgetOwnership::Borrowed));
    ASSERT_TRUE(fv.addPage(page, fluent::WidgetOwnership::Borrowed));
    EXPECT_FALSE(fv.addPage(page, fluent::WidgetOwnership::Owned));

    QSignalSpy currentSpy(&fv, &FlipView::currentIndexChanged);
    delete page;

    EXPECT_EQ(fv.pageCount(), 0);
    EXPECT_EQ(fv.currentIndex(), -1);
    EXPECT_EQ(currentSpy.count(), 1);

    QWidget ancestor;
    auto* nested = new FlipView(&ancestor);
    EXPECT_FALSE(nested->addPage(&ancestor, fluent::WidgetOwnership::Borrowed));
}

// ── currentIndex ─────────────────────────────────────────────────────────────

TEST(FlipViewTest, CurrentIndexClampsAndNotifiesOnlyOnChange)
{
    FlipView view;
    for (int i = 0; i < 3; ++i)
        view.addPage(new QWidget);
    QSignalSpy changes(&view, &FlipView::currentIndexChanged);
    view.setCurrentIndex(1);
    view.setCurrentIndex(1);
    view.setCurrentIndex(100);
    EXPECT_EQ(view.currentIndex(), 2);
    view.setCurrentIndex(-5);
    EXPECT_EQ(view.currentIndex(), 0);
    ASSERT_EQ(changes.count(), 3);
    EXPECT_EQ(changes.at(0).first().toInt(), 1);
    EXPECT_EQ(changes.at(1).first().toInt(), 2);
    EXPECT_EQ(changes.at(2).first().toInt(), 0);
}

// ── 导航 ─────────────────────────────────────────────────────────────────────

TEST(FlipViewTest, NavigationStopsAtBothEnds)
{
    FlipView fv;
    fv.addPage(new QWidget);
    fv.addPage(new QWidget);
    fv.addPage(new QWidget);
    EXPECT_EQ(fv.currentIndex(), 0);
    fv.goNext();
    EXPECT_EQ(fv.currentIndex(), 1);
    fv.goNext();
    EXPECT_EQ(fv.currentIndex(), 2);
    fv.goNext();
    EXPECT_EQ(fv.currentIndex(), 2);
    fv.goPrevious();
    EXPECT_EQ(fv.currentIndex(), 1);
    fv.goPrevious();
    EXPECT_EQ(fv.currentIndex(), 0);
    fv.goPrevious();
    EXPECT_EQ(fv.currentIndex(), 0);
}

// ── 方向 ─────────────────────────────────────────────────────────────────────

TEST(FlipViewTest, SetOrientationEmitsSignal)
{
    FlipView fv;
    QSignalSpy spy(&fv, &FlipView::orientationChanged);
    fv.setOrientation(Qt::Horizontal);
    EXPECT_EQ(spy.count(), 0);
    fv.setOrientation(Qt::Vertical);
    ASSERT_EQ(spy.count(), 1);
    EXPECT_EQ(fv.orientation(), Qt::Vertical);
}

// ── ShowNavigationButtons ────────────────────────────────────────────────────

TEST(FlipViewTest, ToggleNavigationButtons)
{
    FlipView fv;
    QSignalSpy spy(&fv, &FlipView::showNavigationButtonsChanged);
    fv.setShowNavigationButtons(false);
    ASSERT_EQ(spy.count(), 1);
    EXPECT_FALSE(fv.showNavigationButtons());
    EXPECT_FALSE(fv.areNavigationButtonsVisible());
}

// ── ShowPageIndicator ────────────────────────────────────────────────────────

TEST(FlipViewTest, TogglePageIndicator)
{
    FlipView fv;
    QSignalSpy spy(&fv, &FlipView::showPageIndicatorChanged);
    fv.setShowPageIndicator(false);
    ASSERT_EQ(spy.count(), 1);
    EXPECT_FALSE(fv.showPageIndicator());
    EXPECT_FALSE(fv.isPageIndicatorVisible());
}

TEST(FlipViewTest, Contract_IndicatorKeepsFirstMiddleAndLastVisibleAfterResize)
{
    using fluent::MotionPolicy;
    auto& motion = MotionPolicy::instance();
    const auto previous = motion.mode();
    const auto guard = qScopeGuard([&] { motion.setMode(previous); });
    motion.setMode(MotionPolicy::Mode::Disabled);
    FlipView view;
    view.setShowNavigationButtons(false);
    view.show();
    for (int pages : {5, 30, 100}) {
        while (view.pageCount() < pages)
            view.addPage(new QWidget);
        for (auto direction : {Qt::Horizontal, Qt::Vertical}) {
            view.setOrientation(direction);
            for (const auto& size : {QSize(320, 180), QSize(100, 60)}) {
                SCOPED_TRACE(
                    ::testing::Message() << pages << " pages, axis " << direction << ", width " << size.width());
                view.resize(size);
                QApplication::processEvents();
                // Identical empty pages isolate the indicator from page content and navigation chrome.
                const auto render = [&](int index) {
                    view.setCurrentIndex(index);
                    return view.grab().toImage();
                };
                const auto first = render(0);
                const auto middle = render(pages / 2);
                const auto last = render(pages - 1);
                EXPECT_NE(first, middle);
                EXPECT_NE(last, middle);
                EXPECT_NE(first, last);
                view.setShowPageIndicator(false);
                EXPECT_EQ(render(0), render(pages - 1));
                view.setShowPageIndicator(true);
                EXPECT_EQ(render(0), first);
            }
        }
    }
}

TEST(FlipViewTest, DragFollowsPointerUntilReleaseAndReusesTheVisibleOffset)
{
    FlipView view;
    view.resize(401, 240);
    view.addPage(new QWidget);
    view.addPage(new QWidget);
    view.show();
    QApplication::processEvents();
    QSignalSpy enabled(&view, &FlipView::dragToFlipEnabledChanged);
    QSignalSpy changed(&view, &FlipView::currentIndexChanged);
    auto* slide = view.findChild<QPropertyAnimation*>();
    ASSERT_NE(slide, nullptr);
    const QPoint start(280, 120), mid(115, 120);
    EXPECT_FALSE(view.isDragToFlipEnabled());
    QTest::mousePress(&view, Qt::LeftButton, {}, start);
    moveWithButton(&view, mid);
    QTest::mouseRelease(&view, Qt::LeftButton, {}, mid);
    EXPECT_EQ(view.currentIndex(), 0);
    EXPECT_DOUBLE_EQ(view.slideOffset(), 0);
    view.setDragToFlipEnabled(true);
    view.setDragToFlipEnabled(true);
    EXPECT_EQ(enabled.count(), 1);
    QTest::mousePress(&view, Qt::LeftButton, {}, start);
    moveWithButton(&view, mid);
    EXPECT_TRUE(changed.isEmpty());
    EXPECT_EQ(view.currentIndex(), 0);
    EXPECT_EQ(view.pageAt(0)->x(), -165);
    EXPECT_EQ(view.pageAt(1)->x(), 236);
    EXPECT_TRUE(view.pageAt(1)->isVisible());
    QTest::mouseRelease(&view, Qt::LeftButton, {}, mid);
    EXPECT_EQ(changed.count(), 1);
    EXPECT_EQ(view.currentIndex(), 1);
    EXPECT_NEAR(slide->startValue().toReal(), 236.0 / 401, 1e-6);
    ASSERT_TRUE(QTest::qWaitFor([&] { return slide->state() == QAbstractAnimation::Stopped; }));
    EXPECT_DOUBLE_EQ(view.slideOffset(), 0);
    EXPECT_TRUE(view.pageAt(0)->isHidden());
    EXPECT_EQ(view.pageAt(1)->geometry(), view.rect());
}

TEST(FlipViewTest, DragCancelsAtBoundariesAndOnEscapeDisableOrPageChange)
{
    using fluent::MotionPolicy;
    auto& motion = MotionPolicy::instance();
    const auto previous = motion.mode();
    const auto guard = qScopeGuard([&] { motion.setMode(previous); });
    motion.setMode(MotionPolicy::Mode::Disabled);
    FlipView view;
    view.resize(360, 220);
    view.addPage(new QWidget);
    view.addPage(new QWidget);
    view.addPage(new QWidget);
    view.setDragToFlipEnabled(true);
    view.show();
    QApplication::processEvents();
    QSignalSpy changed(&view, &FlipView::currentIndexChanged);
    const QPoint start(190, 100), end(40, 100);
    const auto drag = [&](QPoint point) {
        QTest::mousePress(&view, Qt::LeftButton, {}, start);
        moveWithButton(&view, point);
    };
    const auto release = [&](QPoint point) {
        QTest::mouseRelease(&view, Qt::LeftButton, {}, point);
        EXPECT_DOUBLE_EQ(view.slideOffset(), 0);
        EXPECT_EQ(view.pageAt(view.currentIndex())->geometry(), view.rect());
    };
    drag(QPoint(340, 100));
    EXPECT_DOUBLE_EQ(view.slideOffset(), 0);
    release(QPoint(340, 100));
    drag(QPoint(190, 195));
    release(end);
    drag(QPoint(150, 100));
    EXPECT_LT(view.slideOffset(), 0);
    QTest::qWait(110); // A short drag held past the velocity window must spring back.
    release(QPoint(150, 100));
    drag(end);
    QTest::keyClick(&view, Qt::Key_Escape);
    release(end);
    drag(end);
    view.setEnabled(false);
    view.setEnabled(true);
    release(end);
    drag(end);
    view.setDragToFlipEnabled(false);
    release(end);
    EXPECT_TRUE(changed.isEmpty());

    view.setDragToFlipEnabled(true);
    view.setOrientation(Qt::Vertical);
    drag(QPoint(190, 10));
    EXPECT_EQ(view.pageAt(0)->y(), -90);
    release(QPoint(190, 10));
    EXPECT_EQ(view.currentIndex(), 1);
    EXPECT_EQ(changed.count(), 1);
    drag(QPoint(190, 10));
    ASSERT_TRUE(view.releasePage(2));
    release(QPoint(190, 10));
    EXPECT_EQ(view.currentIndex(), 1);
}

TEST(FlipViewTest, ActiveDragCanReverseDuringASlideWithoutShowingAThirdPage)
{
    using fluent::MotionPolicy;
    auto& motion = MotionPolicy::instance();
    const auto previous = motion.mode();
    const auto guard = qScopeGuard([&] { motion.setMode(previous); });
    motion.setMode(MotionPolicy::Mode::Full);
    FlipView view;
    view.resize(400, 240);
    for (int i = 0; i < 3; ++i)
        view.addPage(new QWidget);
    view.setDragToFlipEnabled(true);
    view.show();
    QApplication::processEvents();
    auto* slide = view.findChild<QPropertyAnimation*>();
    ASSERT_NE(slide, nullptr);
    view.goNext();
    slide->setCurrentTime(slide->duration() / 2);
    const int startX = view.pageAt(1)->x();
    QTest::mousePress(&view, Qt::LeftButton, {}, QPoint(200, 120), 0);
    moveWithButton(&view, QPoint(240, 120));
    EXPECT_EQ(slide->state(), QAbstractAnimation::Stopped);
    EXPECT_NEAR(view.pageAt(1)->x(), startX + 40, 1);
    moveWithButton(&view, QPoint(10, 120));
    EXPECT_TRUE(view.pageAt(0)->isHidden());
    EXPECT_TRUE(view.pageAt(2)->isVisible());
    QTest::keyClick(&view, Qt::Key_Escape);
    QTest::mouseRelease(&view, Qt::LeftButton, {}, QPoint(10, 120));
    ASSERT_TRUE(QTest::qWaitFor([&] { return slide->state() == QAbstractAnimation::Stopped; }));
    EXPECT_EQ(view.currentIndex(), 1);
    EXPECT_EQ(view.pageAt(1)->geometry(), view.rect());
    EXPECT_TRUE(view.pageAt(2)->isHidden());
}

TEST(FlipViewTest, FittedViewerPassesDragThroughButZoomedViewerPans)
{
    FlipView view;
    view.resize(400, 260);
    auto* image = new fluent::scrolling::ImageViewer;
    image->setControlsVisibility(fluent::scrolling::ImageViewer::ControlsVisibility::Hidden);
    QPixmap pixmap(1200, 780);
    pixmap.fill(Qt::darkBlue);
    image->setPixmap(pixmap);
    view.addPage(image);
    class NextPage : public QWidget {
    public:
        Qt::FocusReason reason = Qt::OtherFocusReason;
        void focusInEvent(QFocusEvent* event) override
        {
            reason = event->reason();
            QWidget::focusInEvent(event);
        }
    };
    auto* next = new NextPage;
    next->setFocusPolicy(Qt::StrongFocus);
    view.addPage(next);
    view.setDragToFlipEnabled(true);
    view.show();
    QApplication::processEvents();
    const QPoint start(300, 120), end(120, 120);
    image->zoomToActualSize();
    const auto center = image->viewCenter();
    QTest::mousePress(image, Qt::LeftButton, {}, start);
    moveWithButton(image, end);
    QTest::mouseRelease(image, Qt::LeftButton, {}, end);
    EXPECT_GT(image->viewCenter().x(), center.x());
    EXPECT_EQ(view.currentIndex(), 0);
    EXPECT_DOUBLE_EQ(view.slideOffset(), 0);
    image->fitToView();
    image->setFocus(Qt::MouseFocusReason);
    const bool focused = image->hasFocus();
    QTest::mousePress(image, Qt::LeftButton, {}, start);
    moveWithButton(image, end);
    EXPECT_EQ(image->x(), end.x() - start.x());
    QTest::mouseRelease(image, Qt::LeftButton, {}, image->mapFrom(&view, end));
    EXPECT_EQ(view.currentIndex(), 1);
    if (focused) {
        EXPECT_TRUE(next->hasFocus());
        EXPECT_EQ(next->reason, Qt::MouseFocusReason);
    }
}

// ── SizeHint ─────────────────────────────────────────────────────────────────

TEST(FlipViewTest, SizeHint)
{
    FlipView fv;
    EXPECT_EQ(fv.sizeHint(), QSize(400, 270));
    EXPECT_EQ(fv.minimumSizeHint(), QSize(100, 60));
}

// ── 滚轮/触控板输入 ─────────────────────────────────────────────────────────

TEST(FlipViewTest, MouseWheelDiscreteFlipsImmediately)
{
    // 鼠标滚轮单次 angleDelta=±120 应立即翻页
    FlipView fv;
    fv.setFixedSize(400, 270);
    fv.addPage(new QWidget);
    fv.addPage(new QWidget);
    fv.addPage(new QWidget);
    fv.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&fv));
    EXPECT_EQ(fv.currentIndex(), 0);

    // 向下滚动一格 → goNext
    QWheelEvent wheelDown(QPointF(200, 135), QPointF(200, 135), QPoint(0, 0), QPoint(0, -120), Qt::NoButton,
        Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&fv, &wheelDown);
    EXPECT_EQ(fv.currentIndex(), 1);

    // Wait for the actual slide transition instead of assuming that a fixed
    // delay outlives a cold-start animation on every host.
    // zh_CN: 等待真实滑动动画结束，而不是假设固定延时在所有冷启动环境下
    // 都一定长于动画。
    QPropertyAnimation* slideAnimation = fv.findChild<QPropertyAnimation*>();
    ASSERT_NE(slideAnimation, nullptr);
    EXPECT_EQ(slideAnimation->propertyName(), QByteArrayLiteral("slideOffset"));
    ASSERT_TRUE(QTest::qWaitFor([&] { return (slideAnimation->state()) == (QAbstractAnimation::Stopped); }, 1500));

    // 向上滚动一格 → goPrevious
    QWheelEvent wheelUp(QPointF(200, 135), QPointF(200, 135), QPoint(0, 0), QPoint(0, 120), Qt::NoButton,
        Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&fv, &wheelUp);
    EXPECT_EQ(fv.currentIndex(), 0);
}

TEST(FlipViewTest, WindowsTouchpadHighFreqFlipsOnce)
{
    // 模拟 Windows 触控板：高频 NoScrollPhase 事件（间隔 10ms, angleDelta=30）
    // 整组手势应只翻一页
    FlipView fv;
    fv.setFixedSize(400, 270);
    fv.addPage(new QWidget);
    fv.addPage(new QWidget);
    fv.addPage(new QWidget);
    fv.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&fv));
    EXPECT_EQ(fv.currentIndex(), 0);

    // 发送 10 个高频事件，每个 angleDelta.y = -30, 总计 -300 (远超阈值 50)
    // 应只翻一页
    for (int i = 0; i < 10; ++i) {
        QWheelEvent ev(QPointF(200, 135), QPointF(200, 135), QPoint(0, 0), QPoint(0, -30), Qt::NoButton, Qt::NoModifier,
            Qt::NoScrollPhase, false);
        QApplication::sendEvent(&fv, &ev);
        QTest::qWait(10); // 模拟 10ms 间隔
    }
    EXPECT_EQ(fv.currentIndex(), 1);
}

TEST(FlipViewTest, RdpTouchpadHighFreq120FlipsOnce)
{
    // 模拟 Mac RDP → Windows：触控板事件映射为 WM_MOUSEWHEEL
    // angleDelta=±120 per event, 高频连续到达, NoScrollPhase
    // 一次手势应只翻一页，不能链式翻到底
    FlipView fv;
    fv.setFixedSize(400, 270);
    for (int i = 0; i < 5; ++i)
        fv.addPage(new QWidget);
    fv.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&fv));
    EXPECT_EQ(fv.currentIndex(), 0);

    // 发送 8 个高频 ±120 事件（模拟 Mac 触控板 RDP 传输）
    for (int i = 0; i < 8; ++i) {
        QWheelEvent ev(QPointF(200, 135), QPointF(200, 135), QPoint(0, 0), QPoint(0, -120), Qt::NoButton,
            Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(&fv, &ev);
        QTest::qWait(10);
    }
    // 等动画完成（包括可能的 pending）
    QTest::qWait(500);
    // 应最多翻 1 页，不能翻到底（index 4）
    EXPECT_EQ(fv.currentIndex(), 1);
}

TEST(FlipViewTest, NoScrollPhaseNoPendingDuringAnimation)
{
    // NoScrollPhase 事件在动画期间不设置 pending（防止 RDP 链式翻页）
    // 动画结束后用户可再次操作翻页
    FlipView fv;
    fv.setFixedSize(400, 270);
    fv.addPage(new QWidget);
    fv.addPage(new QWidget);
    fv.addPage(new QWidget);
    fv.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&fv));
    EXPECT_EQ(fv.currentIndex(), 0);

    // 第一次翻页 → 触发动画
    QWheelEvent wheel1(QPointF(200, 135), QPointF(200, 135), QPoint(0, 0), QPoint(0, -120), Qt::NoButton,
        Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&fv, &wheel1);
    EXPECT_EQ(fv.currentIndex(), 1);

    // 动画期间发送第二次事件（新 cluster）→ 应被消费，不设 pending
    QTest::qWait(130); // > 120ms = 新 cluster，但仍在动画中
    QWheelEvent wheel2(QPointF(200, 135), QPointF(200, 135), QPoint(0, 0), QPoint(0, -120), Qt::NoButton,
        Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&fv, &wheel2);

    // 等动画完成 — 不应链式翻页
    QTest::qWait(800);
    EXPECT_EQ(fv.currentIndex(), 1); // 停在 page 1，无 pending

    // 动画结束后再操作 → 正常翻页
    QWheelEvent wheel3(QPointF(200, 135), QPointF(200, 135), QPoint(0, 0), QPoint(0, -120), Qt::NoButton,
        Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&fv, &wheel3);
    EXPECT_EQ(fv.currentIndex(), 2);
}

TEST(FlipViewTest, DisabledStateRendersDistinctly)
{
    FlipView fv;
    fv.addPage(new QWidget());
    fv.addPage(new QWidget());
    fv.resize(220, 140);

    auto renderView = [&fv]() {
        QImage img(fv.size(), QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        fv.render(&img);
        return img;
    };

    const QImage enabledImg = renderView();
    fv.setEnabled(false);
    const QImage disabledImg = renderView();
    EXPECT_NE(enabledImg, disabledImg);
}

namespace {
class FlipChromePaintCounter final : public QObject {
public:
    int paints = 0;
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::Paint)
            ++paints;
        return false;
    }
};
} // namespace

TEST(FlipViewTest, ChromeRepaintsAboveOpaquePagesWhenInteractionChanges)
{
    QWidget window;
    window.resize(640, 700);
    FlipView view(&window);
    view.setGeometry(20, 20, 320, 180);
    for (int i = 0; i < 3; ++i) {
        auto* page = new QWidget;
        page->setAutoFillBackground(true);
        view.addPage(page);
    }
    QWidget* chrome = nullptr;
    for (auto* child : view.findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        if (child->testAttribute(Qt::WA_TransparentForMouseEvents))
            chrome = child;
    }
    ASSERT_NE(chrome, nullptr);
    FlipChromePaintCounter counter;
    chrome->installEventFilter(&counter);
    window.show();
    QTest::qWait(50);
    const auto expectPaint = [&](const std::function<void()>& change) {
        counter.paints = 0;
        change();
        EXPECT_TRUE(QTest::qWaitFor([&] { return counter.paints > 0; }, 500));
    };
    expectPaint([&] {
        FLUENT_MAKE_ENTER_EVENT(enter, 5, 80);
        QApplication::sendEvent(&view, &enter);
    });
    expectPaint([&] { view.setShowNavigationButtons(false); });
    expectPaint([&] { view.setShowNavigationButtons(true); });
    expectPaint([&] { view.setShowPageIndicator(false); });
    expectPaint([&] { view.setShowPageIndicator(true); });
    expectPaint([&] { view.setCurrentIndex(1); });
    QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, QPoint(view.width() - 10, view.height() / 2));
    EXPECT_EQ(view.currentIndex(), 2);
    QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, QPoint(10, view.height() / 2));
    EXPECT_EQ(view.currentIndex(), 1);
    expectPaint([&] { view.setOrientation(Qt::Vertical); });
    expectPaint([&] {
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(&view, &leave);
    });
    chrome->removeEventFilter(&counter);
}
