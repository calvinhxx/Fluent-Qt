#include <gtest/gtest.h>
#include <limits>
#include <utility>
#include <QSet>
#include <QAccessible>
#include <QPainter>
#include <QPointer>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTest>
#include <QVariantAnimation>
#include "components/collections/Timeline.h"
#include "components/collections/TimeScrubber.h"
#include "components/basicinput/Button.h"
#include "components/basicinput/Slider.h"
#include "components/basicinput/RangeSlider.h"
#include "components/foundation/MotionPolicy.h"

using fluent::collections::Timeline;
using fluent::collections::TimeScrubber;

TEST(TimeScrubberTest, SelectionClampsPlaybackAndKeepsStableBookmarks)
{
    TimeScrubber view;
    view.setDuration(60000);
    QSignalSpy changed(&view, &TimeScrubber::positionChanged);
    QSignalSpy markers(&view, &TimeScrubber::eventsChanged);
    EXPECT_FALSE(view.setEventTime({}, 1000));
    EXPECT_FALSE(view.setEventTime("missing", 60001));
    EXPECT_TRUE(view.setEventTime("fan", 6000));
    EXPECT_TRUE(view.setEventTime("hot", 6000));
    EXPECT_TRUE(view.setEventTime("hot", 6000));
    EXPECT_EQ(markers.count(), 2);
    view.setEventTime("hot", 12000);
    view.setSelection(5000, 15000);
    view.setSelection(19000, 10000);
    EXPECT_EQ(view.position(), 5000);
    EXPECT_EQ(changed.count(), 1);
    EXPECT_TRUE(view.seekToEvent("fan"));
    EXPECT_EQ(view.position(), 6000);
    view.setFrameStep(100);
    view.stepFrames(-1);
    EXPECT_EQ(view.position(), 5900);
    view.stepFrames(std::numeric_limits<int>::max());
    EXPECT_EQ(view.position(), 15000);
    view.stepFrames(std::numeric_limits<int>::min());
    EXPECT_EQ(view.position(), 5000);
    view.setDuration(10000);
    EXPECT_EQ(view.selectionStart(), 0);
    EXPECT_EQ(view.selectionEnd(), 10000);
    EXPECT_FALSE(view.seekToEvent("hot"));
    EXPECT_TRUE(view.seekToEvent("fan"));
    view.clearEvents();
    EXPECT_FALSE(view.seekToEvent("fan"));
}

TEST(TimeScrubberTest, StopCallbacksSeeClampedStateAndCanLoadAnotherRecording)
{
    TimeScrubber view;
    view.setDuration(1000);
    view.setSelection(100, 900);
    view.setPosition(600);
    view.setEventTime("old", 600);
    view.setPlaying(true);
    QSignalSpy duration(&view, &TimeScrubber::durationChanged);
    QSignalSpy position(&view, &TimeScrubber::positionChanged);
    QSignalSpy selection(&view, &TimeScrubber::selectionChanged);
    bool reloaded = false;
    QObject::connect(&view, &TimeScrubber::playingChanged, &view, [&](bool playing) {
        if (playing)
            return;
        EXPECT_EQ(view.duration(), 0);
        EXPECT_EQ(view.position(), 0);
        EXPECT_EQ(view.selectionStart(), 0);
        EXPECT_EQ(view.selectionEnd(), 0);
        EXPECT_FALSE(view.isPlaying());
        view.setDuration(2000);
        EXPECT_FALSE(view.seekToEvent("old"));
        view.setPosition(300);
        reloaded = true;
    });
    view.setDuration(0);
    EXPECT_TRUE(reloaded);
    EXPECT_EQ(view.duration(), 2000);
    EXPECT_EQ(view.position(), 300);
    ASSERT_EQ(position.count(), 1);
    EXPECT_EQ(position.first().first().toInt(), 300);
    ASSERT_EQ(selection.count(), 1);
    EXPECT_EQ(selection.first().last().toInt(), 2000);
    ASSERT_EQ(duration.count(), 1);
    EXPECT_EQ(duration.first().first().toInt(), 2000);
}

TEST(TimeScrubberTest, KeyboardRespectsDirectionAndClampsBeforeIntegerOverflow)
{
    constexpr int end = std::numeric_limits<int>::max();
    TimeScrubber view;
    auto* cursor = view.findChild<fluent::basicinput::Slider*>();
    ASSERT_NE(cursor, nullptr);
    view.setDuration(end);
    view.setSelection(end - 2000, end);
    for (const auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
        view.setLayoutDirection(direction);
        const auto forward = direction == Qt::LeftToRight ? Qt::Key_Right : Qt::Key_Left;
        const auto backward = direction == Qt::LeftToRight ? Qt::Key_Left : Qt::Key_Right;
        view.setFrameStep(40);
        view.setPosition(end - 15);
        view.setPlaying(true);
        QTest::keyClick(cursor, forward);
        EXPECT_FALSE(view.isPlaying());
        EXPECT_EQ(view.position(), end);
        QTest::keyClick(cursor, backward);
        EXPECT_EQ(view.position(), end - 40);
        QTest::keyClick(cursor, Qt::Key_PageUp);
        EXPECT_EQ(view.position(), end);
        view.setFrameStep(end);
        QTest::keyClick(cursor, backward);
        EXPECT_EQ(view.position(), end - 2000);
        QTest::keyClick(cursor, forward);
        EXPECT_EQ(view.position(), end);
    }
}

TEST(TimeScrubberTest, DenseTicksMatchIndividualSliderPositionsAfterRangeAndDirectionChanges)
{
    class ReferenceSlider : public fluent::basicinput::Slider {
    public:
        using Slider::valueToPixelPos;
    } reference;
    TimeScrubber view;
    auto* cursor = view.findChild<fluent::basicinput::Slider*>("timeScrubberCursor");
    ASSERT_TRUE(cursor);
    const int end = std::numeric_limits<int>::max();
    view.setDuration(end);
    view.resize(335, 180);
    view.setAttribute(Qt::WA_DontShowOnScreen, true);
    view.show();
    for (auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
        view.setLayoutDirection(direction);
        reference.setLayoutDirection(direction);
        for (int span : {8192, 8193, 257}) {
            SCOPED_TRACE(span);
            view.clearEvents();
            view.setSelection(end - span, end);
            QApplication::processEvents();
            reference.resize(cursor->size());
            reference.setRange(end - span, end);
            auto expected = cursor->grab();
            QPainter painter(&expected);
            painter.setPen(QPen(cursor->themeColorsRef().textPrimary, 2));
            QSet<int> marks;
            for (int delta = 0; delta <= span; ++delta) {
                if ((delta / 100) % 3 == 1)
                    continue;
                ASSERT_TRUE(view.setEventTime(QString::number(delta), end - delta));
                marks.insert(reference.valueToPixelPos(end - delta));
            }
            for (int x : std::as_const(marks))
                painter.drawLine(x, 1, x, 5);
            painter.end();
            EXPECT_EQ(cursor->grab().toImage(), expected.toImage());
        }
    }
}

TEST(TimeScrubberTest, Contract_TransportKeepsNamesAndHitTargetsWhenPlaying)
{
    using fluent::basicinput::Button;
    TimeScrubber view;
    view.setDuration(30000);
    view.resize(248, 160);
    view.show();
    QApplication::processEvents();
    Button* play = nullptr;
    int icons = 0;
    for (auto* button : view.findChildren<Button*>()) {
        EXPECT_TRUE(view.rect().contains(button->geometry()));
        EXPECT_FALSE(button->accessibleName().isEmpty());
        EXPECT_FALSE(button->toolTip().isEmpty());
        if (button->fluentLayout() == Button::IconOnly) {
            ++icons;
            EXPECT_TRUE(button->hasFocusVisual());
        }
        if (button->fluentStyle() == Button::Accent)
            play = button;
    }
    EXPECT_EQ(icons, 3);
    ASSERT_TRUE(play);
    const QRect hitTarget = play->geometry();
    const QString startName = play->accessibleName();
    QTest::mouseClick(play, Qt::LeftButton);
    EXPECT_TRUE(view.isPlaying());
    EXPECT_NE(play->accessibleName(), startName);
    EXPECT_EQ(play->toolTip(), play->accessibleName());
    QApplication::processEvents();
    EXPECT_EQ(play->geometry(), hitTarget);
    QTest::keyClick(play, Qt::Key_Space);
    EXPECT_FALSE(view.isPlaying());
    EXPECT_EQ(play->accessibleName(), startName);
}

TEST(TimeScrubberTest, Contract_AccessibilityPlaybackAndKeyboard)
{
    TimeScrubber view;
    view.resize(400, 180);
    view.show();
    auto* cursor = view.findChild<fluent::basicinput::Slider*>();
    ASSERT_NE(cursor, nullptr);
    auto* accessible = QAccessible::queryAccessibleInterface(cursor);
    ASSERT_NE(accessible, nullptr);
    EXPECT_EQ(accessible->role(), QAccessible::Slider);
    EXPECT_FALSE(accessible->text(QAccessible::Name).isEmpty());
    auto* interval = view.findChild<fluent::basicinput::RangeSlider*>();
    ASSERT_NE(interval, nullptr);
    view.setDuration(1000);
    view.setPlaying(true);
    QTest::mouseClick(interval, Qt::LeftButton, Qt::NoModifier,
        interval->thumbCenter(fluent::basicinput::RangeSlider::Thumb::Lower));
    EXPECT_FALSE(view.isPlaying());
    interval->setValues(400, 650);
    QTest::keyClick(cursor, Qt::Key_Right);
    EXPECT_EQ(view.position(), 440);
    view.setPlaybackRate(4);
    view.setPlaybackRate(std::numeric_limits<double>::quiet_NaN());
    EXPECT_DOUBLE_EQ(view.playbackRate(), 4.0);
    view.setPlaying(true);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !view.isPlaying(); }, 1500));
    EXPECT_EQ(view.position(), 650);
    view.setPlaying(true);
    EXPECT_EQ(view.position(), 400);
    view.hide();
    EXPECT_FALSE(view.isPlaying());
    view.setDuration(0);
    view.setPlaying(true);
    EXPECT_FALSE(view.isPlaying());
}

namespace {
class CountingTimelineModel final : public QStandardItemModel {
public:
    explicit CountingTimelineModel(int rows) : QStandardItemModel(rows, 1) {}
    mutable int titleReads = 0;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override
    {
        if (role == Qt::DisplayRole) {
            ++titleReads;
            return QStringLiteral("Node %1").arg(index.row());
        }
        return QStandardItemModel::data(index, role);
    }
};

class StatusHeightDelegate final : public QStyledItemDelegate {
public:
    explicit StatusHeightDelegate(QObject* parent) : QStyledItemDelegate(parent) {}
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex& index) const override
    {
        return QSize(320, index.data(Timeline::StatusRole).toInt() == Timeline::Active ? 120 : 48);
    }
};
} // namespace

TEST(TimelineTest, Contract_StatusUpdatesReuseLayoutButTextAndCustomDelegatesReflow)
{
    CountingTimelineModel model(3000);
    Timeline view;
    view.setAnimationEnabled(false);
    view.setLayoutMode(QListView::SinglePass);
    view.resize(320, 240);
    view.setModel(&model);
    auto* base = static_cast<QAbstractItemView*>(&view);
    view.show();
    QTest::qWait(30);
    view.grab();
    model.titleReads = 0;
    model.setData(model.index(0, 0), Timeline::Active, Timeline::StatusRole);
    QTest::qWait(30);
    RecordProperty("title_reads_after_status_update", model.titleReads);
    EXPECT_LT(model.titleReads, 100) << "A color update must not remeasure 3000 rows";
    const int height = base->visualRect(model.index(0, 0)).height();
    model.setData(model.index(0, 0), QStringLiteral("Supporting text ").repeated(60), Timeline::DescriptionRole);
    QTest::qWait(30);
    EXPECT_GT(base->visualRect(model.index(0, 0)).height(), height);

    QStandardItemModel customModel(1, 1);
    Timeline custom;
    custom.setItemDelegate(new StatusHeightDelegate(&custom));
    custom.resize(320, 240);
    custom.setModel(&customModel);
    auto* customBase = static_cast<QAbstractItemView*>(&custom);
    custom.show();
    QTest::qWait(20);
    EXPECT_EQ(customBase->visualRect(customModel.index(0, 0)).height(), 48);
    customModel.setData(customModel.index(0, 0), Timeline::Active, Timeline::StatusRole);
    QTest::qWait(20);
    EXPECT_EQ(customBase->visualRect(customModel.index(0, 0)).height(), 120);
}

TEST(TimelineTest, Contract_ResizePreservesVisibleNodeTransitionAndReflowsText)
{
    const auto previous = fluent::MotionPolicy::instance().mode();
    QStandardItemModel model(1, 1);
    model.setData(model.index(0, 0), QStringLiteral("Node with supporting content"));
    model.setData(model.index(0, 0), QStringLiteral("Supporting content ").repeated(12), Timeline::DescriptionRole);
    Timeline view;
    view.resize(320, 240);
    view.setModel(&model);
    auto* base = static_cast<QAbstractItemView*>(&view);
    view.show();
    QTest::qWait(30);
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    view.grab();
    const int narrowHeight = base->visualRect(model.index(0, 0)).height();
    model.setData(model.index(0, 0), Timeline::Active, Timeline::StatusRole);
    QTest::qWait(20);
    QPointer<QVariantAnimation> motion = view.findChild<QVariantAnimation*>(QStringLiteral("timelineMarkerTransition"));
    ASSERT_TRUE(motion);
    const int elapsed = motion->currentTime();
    view.resize(600, 260);
    QTest::qWait(10);
    EXPECT_TRUE(motion);
    if (motion) {
        EXPECT_EQ(motion->state(), QAbstractAnimation::Running);
        EXPECT_GE(motion->currentTime(), elapsed);
    }
    EXPECT_LT(base->visualRect(model.index(0, 0)).height(), narrowHeight);
    fluent::MotionPolicy::instance().setMode(previous);
}

TEST(TimelineTest, Contract_ModelOwnershipAndPropertyNoOps)
{
    QObject owner;
    auto* model = new QStandardItemModel(3, 1, &owner);
    {
        Timeline view;
        view.setModel(model);
        EXPECT_EQ(model->parent(), &owner);
        QSignalSpy layout(&view, &Timeline::nodeAlignmentChanged);
        view.setNodeAlignment(Timeline::Alternate);
        view.setNodeAlignment(Timeline::Alternate);
        EXPECT_EQ(layout.count(), 1);
        QSignalSpy motion(&view, &Timeline::animationEnabledChanged);
        view.setAnimationEnabled(false);
        view.setAnimationEnabled(false);
        EXPECT_EQ(motion.count(), 1);
        EXPECT_EQ(view.selectionMode(), Timeline::SelectionMode::None);
    }
    EXPECT_EQ(model->rowCount(), 3);
}

TEST(TimelineTest, Contract_WrappedRowsAndNoPersistentItemWidgets)
{
    QStandardItemModel model(3000, 1);
    model.setData(model.index(0, 0), QStringLiteral("A long title that must wrap in a narrow timeline"));
    model.setData(model.index(0, 0), QStringLiteral("Description with additional text and mixed Unicode 示例文字"),
        Timeline::DescriptionRole);
    Timeline view;
    view.resize(320, 240);
    view.setModel(&model);
    view.show();
    QTest::qWait(30);
    auto* base = static_cast<QAbstractItemView*>(&view);
    const int children = view.findChildren<QWidget*>().size();
    const int leadingHeight = base->visualRect(model.index(0, 0)).height();
    EXPECT_GT(leadingHeight, 48);
    view.setNodeAlignment(Timeline::Alternate);
    QTest::qWait(30);
    EXPECT_GT(base->visualRect(model.index(0, 0)).height(), leadingHeight);
    EXPECT_EQ(view.findChildren<QWidget*>().size(), children);
    EXPECT_LT(children, 30);
    view.scrollTo(model.index(2999, 0));
    QTest::qWait(30);
    EXPECT_EQ(view.findChildren<QWidget*>().size(), children);
}

TEST(TimelineTest, Contract_AccessibilityIncludesCallerTextTimestampAndStatus)
{
    QStandardItemModel model(2, 1);
    model.setData(model.index(0, 0), QStringLiteral("Node"));
    model.setData(model.index(0, 0), QStringLiteral("Time label"), Timeline::TimestampRole);
    model.setData(model.index(0, 0), QStringLiteral("Description"), Timeline::DescriptionRole);
    model.setData(model.index(0, 0), Timeline::Warning, Timeline::StatusRole);
    model.setData(model.index(1, 0), QStringLiteral("Caller name"), Qt::AccessibleTextRole);
    Timeline view;
    view.setAccessibleName(QStringLiteral("Caller timeline"));
    view.setModel(&model);
    auto* root = QAccessible::queryAccessibleInterface(&view);
    ASSERT_NE(root, nullptr);
    EXPECT_EQ(root->role(), QAccessible::List);
    ASSERT_EQ(root->childCount(), 2);
    EXPECT_EQ(root->text(QAccessible::Name), QStringLiteral("Caller timeline"));
    EXPECT_EQ(root->child(0)->text(QAccessible::Name), QStringLiteral("Node"));
    const auto description = root->child(0)->text(QAccessible::Description);
    EXPECT_TRUE(description.contains(QStringLiteral("Time label")));
    EXPECT_TRUE(description.contains(QStringLiteral("Description")));
    EXPECT_TRUE(description.contains(QStringLiteral("Warning")));
    EXPECT_EQ(root->child(1)->text(QAccessible::Name), QStringLiteral("Caller name"));
    model.setData(model.index(0, 0), QStringLiteral("Custom detail"), Qt::AccessibleDescriptionRole);
    EXPECT_EQ(root->child(0)->text(QAccessible::Description), QStringLiteral("Custom detail"));
    model.insertRow(0);
    EXPECT_EQ(root->childCount(), 3);
    model.removeRow(0);
    EXPECT_EQ(root->childCount(), 2);
}

TEST(TimelineTest, Contract_InheritedPointerSignalsRemainExactOnce)
{
    QStandardItemModel model(1, 1);
    model.setData(model.index(0, 0), QStringLiteral("Node"));
    Timeline view;
    view.resize(400, 160);
    view.setModel(&model);
    view.show();
    QTest::qWait(20);
    QSignalSpy clicked(&view, &QAbstractItemView::clicked), pressed(&view, &QAbstractItemView::pressed);
    QSignalSpy itemClicked(&view, &Timeline::itemClicked);
    auto* base = static_cast<QAbstractItemView*>(&view);
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, base->visualRect(model.index(0, 0)).center());
    EXPECT_EQ(clicked.count(), 1);
    EXPECT_EQ(pressed.count(), 1);
    EXPECT_EQ(itemClicked.count(), 1);
    EXPECT_EQ(model.data(model.index(0, 0), Timeline::StatusRole), QVariant());
}

TEST(TimelineTest, Contract_MotionReversalPolicyAndModelDestruction)
{
    const auto previous = fluent::MotionPolicy::instance().mode();
    auto* model = new QStandardItemModel(1, 1);
    model->setData(model->index(0, 0), QStringLiteral("Node"));
    Timeline view;
    view.resize(400, 180);
    view.setModel(model);
    view.show();
    QTest::qWait(20);
    view.grab();
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    view.grab();
    model->setData(model->index(0, 0), Timeline::Active, Timeline::StatusRole);
    QTest::qWait(30);
    model->setData(model->index(0, 0), Timeline::Error, Timeline::StatusRole);
    EXPECT_FALSE(view.findChildren<QVariantAnimation*>(QStringLiteral("timelineMarkerTransition")).isEmpty());
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);
    QTest::qWait(10);
    for (auto* animation : view.findChildren<QVariantAnimation*>(QStringLiteral("timelineMarkerTransition")))
        EXPECT_EQ(animation->state(), QAbstractAnimation::Stopped);
    delete model;
    EXPECT_EQ(view.model(), nullptr);
    view.setModel(new QStandardItemModel(2, 1, &view));
    fluent::MotionPolicy::instance().setMode(previous);
}

TEST(TimelineTest, Contract_RapidSeekCancelsObsoleteMarkerBeforeFirstFrame)
{
    const auto previous = fluent::MotionPolicy::instance().mode();
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    QStandardItemModel model(1, 1);
    const auto index = model.index(0, 0);
    model.setData(index, QStringLiteral("Node"));
    Timeline view;
    view.resize(400, 160);
    view.setModel(&model);
    view.show();
    QTest::qWait(20);
    const auto before = view.viewport()->grab().toImage();
    model.setData(index, Timeline::Active, Timeline::StatusRole);
    QPointer<QVariantAnimation> motion = view.findChild<QVariantAnimation*>(QStringLiteral("timelineMarkerTransition"));
    EXPECT_TRUE(motion);
    model.setData(index, QStringLiteral("Event"), Qt::AccessibleTextRole);
    EXPECT_TRUE(motion && motion->state() == QAbstractAnimation::Running);
    model.setData(index, Timeline::Neutral, Timeline::StatusRole);
    for (auto* animation : view.findChildren<QVariantAnimation*>(QStringLiteral("timelineMarkerTransition"))) {
        EXPECT_EQ(animation->state(), QAbstractAnimation::Stopped);
        if (animation->state() == QAbstractAnimation::Running)
            animation->setCurrentTime(animation->duration());
    }
    EXPECT_EQ(view.viewport()->grab().toImage(), before);
    fluent::MotionPolicy::instance().setMode(previous);
}

TEST(TimelineTest, Contract_NodeTransitionRendersAnIntermediateFrame)
{
    const auto previous = fluent::MotionPolicy::instance().mode();
    QStandardItemModel model(1, 1);
    model.setData(model.index(0, 0), QStringLiteral("Node"));
    Timeline view;
    view.resize(400, 160);
    view.setModel(&model);
    view.show();
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    QTest::qWait(30);
    const auto before = view.viewport()->grab().toImage();
    model.setData(model.index(0, 0), Timeline::Active, Timeline::StatusRole);
    QTest::qWait(35);
    const auto intermediate = view.viewport()->grab().toImage();
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);
    const auto final = view.viewport()->grab().toImage();
    EXPECT_NE(before, intermediate);
    EXPECT_NE(intermediate, final);
    fluent::MotionPolicy::instance().setMode(previous);
}

TEST(TimelineTest, Contract_DisabledMarkerPresentationRestoresAfterReenable)
{
    QStandardItemModel model(1, 1);
    model.setData(model.index(0, 0), Timeline::Active, Timeline::StatusRole);
    Timeline view;
    view.resize(400, 160);
    view.setModel(&model);
    view.show();
    QTest::qWait(20);
    const QRect markerArea(14, 16, 12, 12);
    const auto enabled = view.viewport()->grab(markerArea).toImage();
    view.setEnabled(false);
    const auto disabled = view.viewport()->grab(markerArea).toImage();
    EXPECT_NE(enabled, disabled);
    view.setEnabled(true);
    EXPECT_EQ(view.viewport()->grab(markerArea).toImage(), enabled);
    EXPECT_EQ(model.index(0, 0).data(Timeline::StatusRole).toInt(), Timeline::Active);
}
