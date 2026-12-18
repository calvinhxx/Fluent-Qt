#include <FluentQt/ChartProtocol.h>
#include <gtest/gtest.h>
#include <type_traits>

using namespace fluent::charts;

namespace {
static_assert(std::is_abstract_v<ChartViewContract>);
static_assert(std::is_abstract_v<HeatMapChartContract>);
static_assert(std::is_same_v<decltype(&ChartViewContract::option), ChartOption (ChartViewContract::*)() const>);
static_assert(std::is_same_v<decltype(&ChartViewContract::setOption),
    ChartOptionResult (ChartViewContract::*)(const ChartOption&)>);
static_assert(std::is_same_v<decltype(&HeatMapChartContract::option), HeatMapOption (HeatMapChartContract::*)() const>);
static_assert(std::is_same_v<decltype(&HeatMapChartContract::setOption),
    ChartOptionResult (HeatMapChartContract::*)(const HeatMapOption&)>);
static_assert(std::is_same_v<decltype(ChartSeriesOption::type), ChartView::ChartType>);
static_assert(std::is_same_v<decltype(ChartPointRef::seriesId), quint64>);
static_assert(std::is_abstract_v<ChartDatasetContract> && std::is_abstract_v<ChartInteractionContract>);
static_assert(
    std::is_same_v<decltype(&ChartDatasetContract::snapshot), ChartSnapshotPtr (ChartDatasetContract::*)() const>);
static_assert(std::is_same_v<decltype(&ChartDatasetContract::publish),
    ChartPublicationResult (ChartDatasetContract::*)(const ChartMutation&)>);
static_assert(std::is_same_v<decltype(&ChartInteractionContract::dispatchAction),
    ChartActionResult (ChartInteractionContract::*)(const ChartAction&)>);
static_assert(std::is_same_v<decltype(&ChartInteractionContract::interactionState),
    ChartInteractionState (ChartInteractionContract::*)() const>);
static_assert(std::is_same_v<decltype(&ChartInteractionContract::hitTest),
    std::optional<ChartEvent> (ChartInteractionContract::*)(const QPointF&) const>);
static_assert(std::is_same_v<decltype(&ChartSeriesContract::accept),
    ChartSeriesAcceptance (ChartSeriesContract::*)(const ChartSeriesMapping&, const ChartSnapshotPtr&)>);
static_assert(std::is_same_v<decltype(&ChartSeriesContract::acceptedSnapshot),
    ChartSnapshotPtr (ChartSeriesContract::*)(ChartSeriesId) const>);
static_assert(std::is_same_v<decltype(&ChartSeriesContract::acceptBatch),
    QVector<ChartSeriesAcceptance> (ChartSeriesContract::*)(const QVector<ChartSeriesCandidate>&)>);
static_assert(std::is_same_v<ChartSnapshotPtr, std::shared_ptr<const ChartSnapshot>>);
static_assert(!std::is_constructible_v<ChartSnapshot, ChartVersion, ChartDataset>);
static_assert(!std::is_copy_constructible_v<ChartSnapshot>);
static_assert(!std::is_base_of_v<ChartDatasetContract, ChartModel>);
static_assert(!std::is_base_of_v<ChartInteractionContract, ChartView>);

struct TestPublisher : ChartDatasetContract {
    using ChartDatasetContract::makeSnapshot;
};

const QUuid sourceA(QStringLiteral("{00000000-0000-0000-0000-000000000001}"));
const QUuid sourceB(QStringLiteral("{00000000-0000-0000-0000-000000000002}"));

ChartSeriesCandidate candidate(ChartSeriesId id, ChartVersion version, std::initializer_list<int> buckets)
{
    ChartDataset data;
    data.dimensions = {{QStringLiteral("x"), ChartDimensionType::Integer, {}, {}},
        {QStringLiteral("y"), ChartDimensionType::Number, {}, {}}};
    {
        auto& rows = std::get<ChartTable>(data.topology).rows;
        for (int x : buckets)
            rows.append({QString::number(x), {}, {x, x * 2}, true});
    }
    ChartSeriesMapping mapping;
    mapping.seriesId = id;
    mapping.ordering = ChartOrdering::NondecreasingX;
    mapping.encode.x = {0};
    mapping.encode.y = {1};
    return {mapping, TestPublisher::makeSnapshot(version, std::move(data))};
}
// These fixtures use a single integer X column addressed by index.
QVector<int> mappedBuckets(const ChartSeriesCandidate& series)
{
    const int column = std::get<int>(series.mapping.encode.x.first());
    QVector<int> result;
    for (const auto& row : std::get<ChartTable>(series.snapshot->data.topology).rows)
        result.append(row.values.at(column).toInt());
    return result;
}
} // namespace

TEST(ChartProtocolTest, Contract_PresentationValuesAreDetachedAndDoNotOwnData)
{
    ChartOption original;
    EXPECT_TRUE(original.legendVisible);
    EXPECT_EQ(original.tooltip, ChartCommonOption::TooltipTrigger::Item);
    EXPECT_EQ(original.xAxis.type, ChartAxisOption::Type::Value);
    EXPECT_FALSE(original.backgroundColor.isValid());
    ASSERT_TRUE(original.series.isEmpty());
    original.series.append(ChartSeriesOption{});
    EXPECT_EQ(original.series[0].id, 0u);
    EXPECT_TRUE(original.series[0].visible);
    EXPECT_FALSE(original.series[0].lineWidth.has_value());
    original.series[0].id = 42;
    auto next = original;
    next.series[0].type = ChartView::Bar;
    next.series[0].visible = false;
    EXPECT_EQ(next.series[0].id, 42u);
    EXPECT_EQ(original.series[0].type, ChartView::Line);
    EXPECT_TRUE(original.series[0].visible);

    HeatMapOption matrix;
    EXPECT_EQ(matrix.coordinateMode, HeatMapChart::Matrix);
    EXPECT_EQ(matrix.colorScale, HeatMapChart::Thermal);
    EXPECT_TRUE(matrix.rowLabels.isEmpty());
    EXPECT_TRUE(matrix.columnLabels.isEmpty());
    EXPECT_TRUE(matrix.colorStops.isEmpty());
    EXPECT_TRUE(matrix.colorBarVisible);
    EXPECT_TRUE(matrix.gridLinesVisible);
    EXPECT_FALSE(matrix.cellValuesVisible);
}

TEST(ChartProtocolTest, Contract_ErrorAndSourceIdentityHaveExplicitSentinels)
{
    const ChartPointRef point;
    EXPECT_EQ(point.seriesId, 0u);
    EXPECT_TRUE(point.dataId.isEmpty());
    EXPECT_EQ(point.seriesIndex, -1);
    EXPECT_EQ(point.dataIndex, -1);
    const ChartOptionResult ok;
    EXPECT_TRUE(ok.success());
    EXPECT_TRUE(ok.path.isEmpty());
    EXPECT_EQ(ok.seriesId, 0u);
    const ChartOptionResult error{ChartOptionResult::BucketMismatch, QStringLiteral("/series/1/type"),
        QStringLiteral("Different X buckets"), 42};
    EXPECT_FALSE(error.success());
    EXPECT_EQ(error.seriesId, 42u);
    EXPECT_EQ(error.path, QStringLiteral("/series/1/type"));
}

TEST(ChartProtocolTest, Contract_OrderedChannelsKeepSourceOrderAndMissingValues)
{
    ChartSeriesMapping mapping;
    EXPECT_EQ(mapping.ordering, ChartOrdering::SourceOrder);
    mapping.encode.x = {QStringLiteral("time")};
    mapping.encode.y = {1, 2, 3, 4};
    EXPECT_EQ(std::get<QString>(mapping.encode.x.first()), QStringLiteral("time"));
    EXPECT_EQ(std::get<int>(mapping.encode.y.last()), 4);

    ChartDataset data;
    data.dimensions = {{QStringLiteral("time"), ChartDimensionType::Time, {}, QStringLiteral("ms")},
        {QStringLiteral("value"), ChartDimensionType::Number, {}, {}}};
    {
        auto& rows = std::get<ChartTable>(data.topology).rows;
        rows.append({QStringLiteral("a"), QStringLiteral("CPU"), {2, QVariant()}, true});
        rows.append({QStringLiteral("b"), QStringLiteral("CPU"), {1, 0}, false});
    }
    const auto held = TestPublisher::makeSnapshot({sourceA, 10}, std::move(data));
    const auto& rows = std::get<ChartTable>(held->data.topology).rows;
    ChartMutation write{held->version, ChartReplace{held->data}};
    auto& replacement = std::get<ChartReplace>(write.operation).data;
    auto& edited = std::get<ChartTable>(replacement.topology).rows[0];
    edited.valid = false;
    edited.values[1] = 7;
    EXPECT_EQ(write.baseVersion, held->version);
    EXPECT_EQ(edited.values[1].toInt(), 7);
    EXPECT_TRUE(rows.first().valid);
    EXPECT_FALSE(rows[0].values[1].isValid());
    EXPECT_EQ(rows[0].values[0].toInt(), 2);
    EXPECT_TRUE(rows[1].values[1].isValid());
    EXPECT_FALSE(rows[1].valid);
    EXPECT_NE(rows[0].id, rows[1].id);
}

TEST(ChartProtocolTest, Contract_TopologiesRetainReferencesAndVertexOrder)
{
    ChartRecord first, second;
    first.id = QStringLiteral("a");
    second.id = QStringLiteral("b");
    ChartTopology shape = ChartHierarchy{{{first, {}}, {second, first.id}}};
    EXPECT_EQ(std::get<ChartHierarchy>(shape).nodes.last().parentId, first.id);
    shape = ChartGraph{{first, second}, {{QStringLiteral("ab"), first.id, second.id, 0.0}}};
    const auto& edge = std::get<ChartGraph>(shape).edges.first();
    ASSERT_TRUE(edge.weight.has_value());
    EXPECT_EQ(*edge.weight, 0.0);
    shape = QVector<ChartPath>{{QStringLiteral("route"), {second, first}}};
    EXPECT_EQ(std::get<QVector<ChartPath>>(shape).first().vertices.first().id, second.id);
}

TEST(ChartProtocolTest, Contract_InteractionPayloadsPreserveOriginAndSourceIdentity)
{
    const ChartPointRef point{42, QStringLiteral("PCB-042"), 1, 17};
    const ChartAction action{ChartSelectionAction{{point}, ChartSelectionMode::Toggle}, QStringLiteral("table"),
        ChartEventSource::Keyboard};
    ChartInteractionState state;
    EXPECT_EQ(state.mode, ChartInteractionMode::Navigate);
    EXPECT_FALSE(state.tooltip);
    EXPECT_FALSE(state.zoom.x);
    state.selected = std::get<ChartSelectionAction>(action.payload).points;
    state.visibilityOverrides.insert(42, false);
    ChartAction restore{ChartRestoreAction{state}, action.origin, action.source};
    state.selected.clear();
    const auto& saved = std::get<ChartRestoreAction>(restore.payload).state;
    ASSERT_TRUE(saved);
    ASSERT_EQ(saved->selected.size(), 1);
    EXPECT_EQ(saved->selected.first().dataId, point.dataId);
    EXPECT_FALSE(saved->visibilityOverrides.value(saved->selected.first().seriesId, true));
    EXPECT_EQ(restore.origin, QStringLiteral("table"));
    EXPECT_EQ(restore.source, ChartEventSource::Keyboard);
    ChartActionResult unchanged;
    EXPECT_TRUE(unchanged.validation.success());
    EXPECT_FALSE(unchanged.event);
}

TEST(ChartProtocolTest, Contract_VersionsAreScopedToThePublisher)
{
    using Code = ChartPublicationResult::Code;
    const ChartVersion current{sourceA, 12};
    EXPECT_NE(current, (ChartVersion{sourceB, 12}));
    EXPECT_EQ(ChartSeriesCandidate{}.checkVersion(current), Code::MissingSnapshot);
    EXPECT_EQ(candidate(1, {sourceB, 12}, {1, 2}).checkVersion(current), Code::WrongSource);
    EXPECT_EQ(candidate(1, {sourceA, 11}, {1, 2}).checkVersion(current), Code::StaleRevision);
    EXPECT_EQ(candidate(1, current, {1, 2}).checkVersion(current), Code::Ok);
    EXPECT_EQ(candidate(1, {sourceA, 13}, {1, 2}).checkVersion(current), Code::Ok);
    EXPECT_FALSE(ChartSeriesAcceptance{}.acceptedVersion.has_value());
}

TEST(ChartProtocolTest, Contract_CandidateBatchesShareMappedBucketsAcrossAppendAndSlide)
{
    const QVector<ChartSeriesCandidate> original{candidate(1, {sourceA, 10}, {1, 2}),
        candidate(2, {sourceB, 20}, {1, 2})};
    const QVector<ChartSeriesCandidate> appended{candidate(1, {sourceA, 11}, {1, 2, 3}),
        candidate(2, {sourceB, 21}, {1, 2, 3})};
    const QVector<ChartSeriesCandidate> slid{candidate(1, {sourceA, 12}, {2, 3}), candidate(2, {sourceB, 22}, {2, 3})};
    for (const auto& series : original)
        EXPECT_EQ(mappedBuckets(series), (QVector<int>{1, 2}));
    for (const auto& series : appended)
        EXPECT_EQ(mappedBuckets(series), (QVector<int>{1, 2, 3}));
    for (const auto& series : slid)
        EXPECT_EQ(mappedBuckets(series), (QVector<int>{2, 3}));
    for (int i = 0; i < 2; ++i) {
        EXPECT_EQ(appended[i].checkVersion(original[i].snapshot->version), ChartPublicationResult::Code::Ok);
        EXPECT_EQ(slid[i].checkVersion(appended[i].snapshot->version), ChartPublicationResult::Code::Ok);
        const auto& after = std::get<ChartTable>(appended[i].snapshot->data.topology).rows;
        const auto& window = std::get<ChartTable>(slid[i].snapshot->data.topology).rows;
        EXPECT_EQ(after[1].id, window.first().id);
        EXPECT_EQ(after.last().id, window.last().id);
    }
}

TEST(ChartProtocolTest, Contract_EqualLengthAndEndpointsDoNotImplySharedBuckets)
{
    const auto a = candidate(1, {sourceA, 11}, {1, 2, 4});
    const auto b = candidate(2, {sourceB, 21}, {1, 3, 4});
    const auto left = mappedBuckets(a);
    const auto right = mappedBuckets(b);
    ASSERT_EQ(left.size(), right.size());
    EXPECT_EQ(left.first(), right.first());
    EXPECT_EQ(left.last(), right.last());
    EXPECT_NE(left, right);
}

TEST(ChartProtocolTest, Contract_LegendOverridesSurviveOptionReplayAndRestore)
{
    ChartSeriesOption series;
    series.id = 42;
    series.visible = false;
    ChartInteractionState state;
    EXPECT_FALSE(state.isSeriesVisible(series));
    state.visibilityOverrides.insert(series.id, true);
    EXPECT_TRUE(state.isSeriesVisible(series));
    EXPECT_FALSE(series.visible);
    const ChartRestoreAction saved{state};
    series.visible = true;
    state.visibilityOverrides.insert(series.id, false);
    EXPECT_FALSE(state.isSeriesVisible(series));
    EXPECT_TRUE(saved.state->isSeriesVisible(series));
    state.visibilityOverrides.clear();
    EXPECT_TRUE(state.isSeriesVisible(series));
}

TEST(ChartProtocolTest, Contract_MutationsKeepTheSourceAndBaseRevision)
{
    const ChartVersion base{sourceA, 10};
    ChartMutation mutation{base, ChartAppend{{{QStringLiteral("PCB-042"), {}, {1, 2}, true}}}};
    const auto held = mutation;
    mutation.operation = ChartRemoveBefore{1};
    EXPECT_EQ(std::get<ChartAppend>(held.operation).rows.first().id, QStringLiteral("PCB-042"));
    EXPECT_EQ(std::get<ChartRemoveBefore>(mutation.operation).firstRow, 1);
    EXPECT_EQ(mutation.baseVersion, base);
    const ChartPublicationResult stale{ChartPublicationResult::Code::StaleRevision,
        QStringLiteral("/baseVersion/revision"), {}, {sourceA, 11}};
    EXPECT_FALSE(stale.success());
    EXPECT_NE(stale.version, held.baseVersion);
}

TEST(ChartProtocolTest, Contract_BatchRejectionCanReportBothRetainedVersions)
{
    using Code = ChartPublicationResult::Code;
    const auto a = candidate(1, {sourceA, 10}, {1, 2});
    const auto b = candidate(2, {sourceB, 20}, {1, 2});
    const auto nextA = candidate(1, {sourceA, 11}, {1, 2, 3});
    const auto staleB = candidate(2, {sourceB, 19}, {1, 2, 3});
    ASSERT_EQ(nextA.checkVersion(a.snapshot->version), Code::Ok);
    ASSERT_EQ(staleB.checkVersion(b.snapshot->version), Code::StaleRevision);
    const QVector<ChartSeriesAcceptance> rejected{
        {1, nextA.snapshot->version, a.snapshot->version, Code::BatchRejected, {}, {}},
        {2, staleB.snapshot->version, b.snapshot->version, Code::StaleRevision, {}, {}}};
    EXPECT_EQ(rejected.first().acceptedVersion, a.snapshot->version);
    EXPECT_EQ(rejected.last().acceptedVersion, b.snapshot->version);
    EXPECT_NE(rejected.first().attemptedVersion, rejected.first().acceptedVersion);
    EXPECT_NE(rejected.last().attemptedVersion, rejected.last().acceptedVersion);
}
