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

namespace {
static_assert(std::is_abstract_v<ChartSceneContract> && std::is_abstract_v<ChartLayoutSnapshot>);
static_assert(std::is_same_v<ChartFrame, std::shared_ptr<const ChartRenderSnapshot>>);
static_assert(
    std::is_same_v<decltype(&ChartRendererContract::render), ChartRenderResult (ChartRendererContract::*)(ChartFrame)>);
static_assert(!std::is_base_of_v<ChartSceneContract, ChartView>);
static_assert(std::is_base_of_v<ChartOptionInterface<ChartSceneOption>, ChartSceneContract>);

TEST(ChartProtocolTest, Contract_SceneCatalogKeepsKindsIndependentOfWidgetSupport)
{
    const ChartSeriesSpec kinds[] = {ChartLine{}, ChartBar{}, ChartPie{}, ChartScatter{}, ChartEffectScatter{},
        ChartGauge{}, ChartRadar{}, HeatMapOption{}, ChartCandlestick{}, ChartBoxplot{}, ChartFunnel{}, ChartTreemap{},
        ChartSunburst{}, ChartNetwork{}, ChartSankey{}, ChartTree{}, ChartParallel{}, ChartLines{}, ChartMap{},
        ChartThemeRiver{}, ChartPictorialBar{}, ChartCustom{}};
    static_assert(std::size(kinds) == std::variant_size_v<ChartSeriesSpec>);
    for (std::size_t i = 0; i < std::size(kinds); ++i)
        EXPECT_EQ(kinds[i].index(), i);
    static_assert(std::variant_size_v<ChartCoordinateSystem> == 7);
    static_assert(std::variant_size_v<ChartComponentSpec> == 13);
    const ChartSceneSeries initial;
    EXPECT_NE(std::get_if<ChartLine>(&initial.spec), nullptr);
    EXPECT_FALSE(ChartSceneOption{}.animation.enabled);
    EXPECT_EQ(ChartSceneOption{}.sampling, ChartSampling::Extrema);
}

TEST(ChartProtocolTest, Contract_PatchRejectsStaleAndDistinguishesOmittedFromEmpty)
{
    ChartSceneOption base;
    ChartSceneSeries gauge;
    gauge.mapping.seriesId = 5;
    gauge.sourceId = sourceA;
    gauge.mapping.encode.value = {QStringLiteral("load")};
    gauge.spec = ChartGauge{{0, 100}, {75, 90}, true};
    base.series.append(gauge);
    ChartComponent title;
    title.id = QStringLiteral("usage");
    base.components.append(title);
    ChartOptionPatch patch;
    patch.baseRevision = 3;
    patch.components.emplace();
    EXPECT_FALSE(patch.appliedTo(base, 4));
    const auto next = patch.appliedTo(base, 3);
    ASSERT_TRUE(next);
    EXPECT_TRUE(next->components.isEmpty());
    ASSERT_EQ(next->series.size(), 1);
    EXPECT_EQ(std::get<ChartGauge>(next->series.first().spec).thresholds.last(), 90);
    EXPECT_EQ(base.components.size(), 1);
}

TEST(ChartProtocolTest, Contract_StatePriorityAndMultiRegionEvents)
{
    EXPECT_EQ(chartElementState(true, true, true, true), ChartElementState::Disabled);
    EXPECT_EQ(chartElementState(false, true, true, true), ChartElementState::Selected);
    EXPECT_EQ(chartElementState(false, false, true, true), ChartElementState::Emphasis);
    EXPECT_EQ(chartElementState(false, false, false, true), ChartElementState::Blur);
    EXPECT_EQ(chartElementState(false, false, false, false), ChartElementState::Normal);
    ChartBrushAction brush;
    brush.coordinateId = QStringLiteral("grid");
    brush.regions = {QPolygonF(QRectF(0, 0, 1, 1)), QPolygonF(QRectF(3, 3, 1, 1))};
    ChartEvent event;
    EXPECT_EQ(event.componentIndex, -1);
    EXPECT_FALSE(event.screenPosition);
    event.action = brush;
    brush.regions.clear();
    EXPECT_EQ(std::get<ChartBrushAction>(*event.action).regions.size(), 2);
}

TEST(ChartProtocolTest, Contract_RestoreKeepsIndependentCoordinateWindows)
{
    ChartInteractionState state;
    state.zoom.coordinates.insert(QStringLiteral("top"), ChartZoomRange{ChartAxisRange{1, 2}, std::nullopt});
    state.zoom.coordinates.insert(QStringLiteral("bottom"), ChartZoomRange{ChartAxisRange{3, 4}, std::nullopt});
    const ChartRestoreAction restore = {state};
    state.zoom.coordinates.clear();
    const auto& windows = restore.state->zoom.coordinates;
    ASSERT_EQ(windows.size(), 2);
    EXPECT_EQ(windows.value(QStringLiteral("top")).x.value().minimum, 1);
    EXPECT_EQ(windows.value(QStringLiteral("bottom")).x.value().minimum, 3);
}

TEST(ChartProtocolTest, Contract_ScenePinsSourceBeforeFirstAcceptance)
{
    const auto foreign = candidate(1, {sourceB, 1}, {1, 2});
    ChartSceneSeries series;
    series.mapping = foreign.mapping;
    series.sourceId = sourceA;
    const ChartVersion initial = {series.sourceId, 0};
    EXPECT_EQ(foreign.checkVersion(initial), ChartPublicationResult::Code::WrongSource);
    EXPECT_EQ(candidate(1, {sourceA, 1}, {1, 2}).checkVersion(initial), ChartPublicationResult::Code::Ok);
}

TEST(ChartProtocolTest, Contract_FrameKeepsIndependentAcceptedRevisions)
{
    ChartRenderSnapshot frame;
    frame.optionRevision = 9;
    frame.accepted.insert(1, candidate(1, {sourceA, 4}, {1, 2}).snapshot);
    frame.accepted.insert(2, candidate(2, {sourceB, 7}, {1, 2}).snapshot);
    const ChartFrame held = std::make_shared<const ChartRenderSnapshot>(frame);
    frame.accepted.clear();
    EXPECT_EQ(held->optionRevision, 9u);
    EXPECT_EQ(held->accepted.value(1)->version.revision, 4u);
    EXPECT_EQ(held->accepted.value(2)->version.revision, 7u);
}

TEST(ChartProtocolTest, Contract_DestroyedSourceRetiresOnlyItsBindingsAndDependentGraphics)
{
    ChartSceneOption scene;
    ChartSceneSeries a;
    a.mapping.seriesId = 1;
    a.sourceId = sourceA;
    auto b = a;
    b.mapping.seriesId = 2;
    b.sourceId = sourceB;
    scene.series = {a, b};
    ChartGraphic child;
    child.parentId = QStringLiteral("group");
    ChartGraphic group;
    group.kind = ChartGraphic::Kind::Group;
    scene.components = {{QStringLiteral("child"), child, {}, 0}, {child.parentId, group, {}, 1},
        {QStringLiteral("legend"), ChartLegend{}, {}, 0}};
    const auto previous = scene;
    QObject context;
    {
        QObject model;
        QObject::connect(&model, &QObject::destroyed, &context, [&scene, id = a.sourceId] {
            EXPECT_TRUE(scene.removeSource(id));
        });
    }
    ASSERT_EQ(scene.series.size(), 1);
    EXPECT_EQ(scene.series.first().sourceId, sourceB);
    ASSERT_EQ(scene.components.size(), 1);
    EXPECT_EQ(scene.components.first().id, QStringLiteral("legend"));
    EXPECT_FALSE(scene.removeSource(sourceA));
    EXPECT_EQ(previous.series.size(), 2);
}

TEST(ChartProtocolTest, Contract_RemappingChecksAllRetainedSnapshotsBeforeCommit)
{
    const auto first = candidate(1, {sourceA, 4}, {1, 2});
    const auto second = candidate(2, {sourceB, 5}, {1, 2});
    ChartSceneOption scene;
    for (const auto& input : {first, second}) {
        ChartSceneSeries binding;
        binding.mapping = input.mapping;
        binding.sourceId = input.snapshot->version.sourceId;
        scene.series.append(binding);
    }
    const QHash<ChartSeriesId, ChartSnapshotPtr> accepted = {{1, first.snapshot}, {2, second.snapshot}};
    auto edits = scene.series;
    edits[0].mapping.encode.y = {QStringLiteral("y")};
    edits[1].mapping.encode.y = {QStringLiteral("pressure")};
    ChartOptionPatch patch;
    patch.series = edits;
    const auto proposed = patch.appliedTo(scene, 0);
    ASSERT_TRUE(proposed);
    const auto rejected = proposed->retainedBatch(accepted);
    const auto* error = std::get_if<ChartOptionResult>(&rejected);
    ASSERT_NE(error, nullptr);
    EXPECT_EQ(error->code, ChartOptionResult::UnknownData);
    EXPECT_EQ(error->seriesId, 2u);
    EXPECT_EQ(std::get<int>(scene.series.first().mapping.encode.y.first()), 1);
    edits[1].mapping.encode.y = {2};
    patch.series = edits;
    auto next = patch.appliedTo(scene, 0).value();
    const auto invalid = next.retainedBatch(accepted);
    EXPECT_NE(std::get_if<ChartOptionResult>(&invalid), nullptr);
    next.series[1].mapping.encode.y = {1};
    const auto ready = next.retainedBatch(accepted);
    const auto* batch = std::get_if<QVector<ChartSeriesCandidate>>(&ready);
    ASSERT_NE(batch, nullptr);
    ASSERT_EQ(batch->size(), 2);
    EXPECT_EQ(batch->first().snapshot, first.snapshot);
    EXPECT_EQ(batch->last().snapshot, second.snapshot);
}

TEST(ChartProtocolTest, Contract_ZoomRequiresAnUnambiguousGrid)
{
    ChartSceneOption scene;
    ChartDataZoom action;
    action.x = ChartAxisRange{1, 2};
    EXPECT_FALSE(scene.resolvedZoom(action));
    scene.coordinates = {{QStringLiteral("top"), ChartGrid{}, {}}, {QStringLiteral("radar"), ChartRadarAxes{}, {}}};
    const auto single = scene.resolvedZoom(action);
    ASSERT_TRUE(single);
    EXPECT_FALSE(single->x);
    EXPECT_TRUE(single->coordinates.contains(QStringLiteral("top")));
    scene.coordinates.append(ChartCoordinate{QStringLiteral("bottom"), ChartGrid{}, {}});
    EXPECT_FALSE(scene.resolvedZoom(action));
    EXPECT_TRUE(scene.resolvedZoom(*single));
    action.coordinates = single->coordinates;
    EXPECT_FALSE(scene.resolvedZoom(action));
    action.x.reset();
    action.coordinates.insert(QStringLiteral("missing"), {});
    EXPECT_FALSE(scene.resolvedZoom(action));
    action.coordinates.remove(QStringLiteral("missing"));
    action.coordinates[QStringLiteral("top")].x = ChartAxisRange{2, 1};
    EXPECT_FALSE(scene.resolvedZoom(action));
}

TEST(ChartProtocolTest, Contract_SourceMayAliasTheFirstBinding)
{
    ChartSceneOption scene;
    for (const auto& source : {sourceA, sourceB, sourceA, sourceB}) {
        ChartSceneSeries item;
        item.mapping.seriesId = scene.series.size() + 1;
        item.sourceId = source;
        scene.series.append(item);
    }
    ASSERT_TRUE(scene.removeSource(scene.series.front().sourceId));
    ASSERT_EQ(scene.series.size(), 2);
    EXPECT_EQ(scene.series.first().mapping.seriesId, 2u);
    EXPECT_EQ(scene.series.last().mapping.seriesId, 4u);
}

TEST(ChartProtocolTest, Contract_RemovalTraversesReverseOrderedGraphicGroups)
{
    ChartSceneOption scene;
    ChartSceneSeries series;
    series.mapping.seriesId = 1;
    series.sourceId = sourceA;
    scene.series.append(series);
    for (int i = 4096; i >= 0; --i) {
        ChartGraphic group;
        group.kind = ChartGraphic::Kind::Group;
        if (i > 0)
            group.parentId = QString::number(i - 1);
        scene.components.append(ChartComponent{QString::number(i), group, {}, i == 0 ? 1u : 0u});
    }
    ASSERT_TRUE(scene.removeSource(sourceA));
    EXPECT_TRUE(scene.components.isEmpty());
}

TEST(ChartProtocolTest, Contract_LogZoomChecksEachTargetAndAxis)
{
    ChartSceneOption scene;
    ChartGrid grid;
    grid.x.axis.type = ChartAxisOption::Type::Log;
    scene.coordinates.append(ChartCoordinate{QStringLiteral("xLog"), grid, {}});
    ChartDataZoom action;
    action.x = ChartAxisRange{-1, 1};
    EXPECT_FALSE(scene.resolvedZoom(action));
    action.x = ChartAxisRange{0, 1};
    EXPECT_FALSE(scene.resolvedZoom(action));
    action.x = ChartAxisRange{0.01, 1};
    action.y = ChartAxisRange{-1, 1};
    ASSERT_TRUE(scene.resolvedZoom(action));
    std::swap(grid.x, grid.y);
    scene.coordinates.append(ChartCoordinate{QStringLiteral("yLog"), grid, {}});
    ChartDataZoom named;
    named.coordinates.insert(QStringLiteral("xLog"), {action.x, action.y});
    named.coordinates.insert(QStringLiteral("yLog"), {action.y, action.x});
    EXPECT_TRUE(scene.resolvedZoom(named));
    named.coordinates[QStringLiteral("yLog")].y = ChartAxisRange{0, 5};
    EXPECT_FALSE(scene.resolvedZoom(named));
    named.coordinates[QStringLiteral("yLog")].y.reset();
    EXPECT_TRUE(scene.resolvedZoom(named));
}

TEST(ChartProtocolTest, Contract_LinkedZoomValidatesTheWholeGroupBeforeReturning)
{
    ChartSceneOption scene;
    const auto a = QStringLiteral("linear");
    const auto b = QStringLiteral("log");
    ChartGrid logGrid;
    logGrid.x.axis.type = ChartAxisOption::Type::Log;
    scene.coordinates = {{a, ChartGrid{}, {}}, {b, logGrid, {}}};
    ChartZoomControl zoom;
    zoom.linkGroup = QStringLiteral("pair");
    scene.components = {{QStringLiteral("first"), zoom, a, 0}, {QStringLiteral("second"), zoom, b, 0}};
    ChartDataZoom action;
    action.coordinates[a].x = ChartAxisRange{-1, 1};
    EXPECT_FALSE(scene.resolvedZoom(action));
    EXPECT_EQ(action.coordinates.size(), 1);
    action.coordinates[a].x = ChartAxisRange{1, 2};
    const auto linked = scene.resolvedZoom(action);
    ASSERT_TRUE(linked);
    ASSERT_EQ(linked->coordinates.size(), 2);
    ASSERT_TRUE(linked->coordinates.value(b).x);
    EXPECT_EQ(linked->coordinates.value(b).x->minimum, 1);
    EXPECT_EQ(linked->coordinates.value(b).x->maximum, 2);
    EXPECT_TRUE(scene.resolvedZoom(*linked));
    action.coordinates[b].x = ChartAxisRange{3, 4};
    EXPECT_FALSE(scene.resolvedZoom(action));
    action.coordinates[b].x = ChartAxisRange{1, 2};
    action.coordinates[b].y = ChartAxisRange{0, 1};
    EXPECT_FALSE(scene.resolvedZoom(action));
    action.coordinates.remove(a);
    action.coordinates[b] = {};
    const auto reset = scene.resolvedZoom(action);
    ASSERT_TRUE(reset);
    ASSERT_TRUE(reset->coordinates.contains(a));
    EXPECT_FALSE(reset->coordinates.value(a).x);
    EXPECT_FALSE(reset->coordinates.value(a).y);
}

TEST(ChartProtocolTest, Contract_ZoomVisitsOverlappingGroupsOnceAndIgnoresUnlinkedControls)
{
    ChartSceneOption scene;
    const auto a = QStringLiteral("a");
    const auto b = QStringLiteral("b");
    const auto c = QStringLiteral("c");
    const auto d = QStringLiteral("d");
    scene.coordinates = {{a, ChartGrid{}, {}}, {b, ChartGrid{}, {}}, {c, ChartGrid{}, {}}, {d, ChartGrid{}, {}}};
    const auto link = [&](const QString& id, const QString& group) {
        ChartZoomControl zoom;
        zoom.linkGroup = group;
        scene.components.append(ChartComponent{QString::number(scene.components.size()), zoom, id, 0});
    };
    link(b, QStringLiteral("bc"));
    link(c, QStringLiteral("bc"));
    link(a, QStringLiteral("ab"));
    link(b, QStringLiteral("ab"));
    link(c, {});
    link(d, {});
    ChartDataZoom action;
    action.coordinates[a].y = ChartAxisRange{-2, 3};
    const auto chain = scene.resolvedZoom(action);
    ASSERT_TRUE(chain);
    ASSERT_EQ(chain->coordinates.size(), 3);
    ASSERT_TRUE(chain->coordinates.value(c).y);
    EXPECT_EQ(chain->coordinates.value(c).y->minimum, -2);
    EXPECT_FALSE(chain->coordinates.contains(d));
    link(c, QStringLiteral("ca"));
    link(a, QStringLiteral("ca"));
    EXPECT_TRUE(scene.resolvedZoom(action));
    link(QStringLiteral("missing"), QStringLiteral("bc"));
    EXPECT_FALSE(scene.resolvedZoom(action));
}

TEST(ChartProtocolTest, Contract_ElementIndexIsDetachedAndReusedAcrossPoints)
{
    ChartRenderSnapshot frame;
    ChartSceneSeries item;
    item.mapping.seriesId = 1;
    frame.option.series.append(item);
    for (int i = 0; i < 100000; ++i)
        frame.interaction.selected.append(ChartPointRef{1, {}, 0, i});
    frame.interaction.highlighted = {{1, QStringLiteral("target"), 0, 0}};
    const ChartElementIndex index(frame);
    frame.interaction = {};
    for (int i = 0; i < 2000; ++i)
        EXPECT_EQ(index.elementState({1, {}, 0, i * 50}), ChartElementState::Selected);
    EXPECT_EQ(index.elementState({1, QStringLiteral("target"), 0, 100}), ChartElementState::Emphasis);
    EXPECT_EQ(index.elementState({1, QStringLiteral("other"), 0, 0}), ChartElementState::Blur);
    EXPECT_EQ(index.elementState({2, {}, 1, 0}), ChartElementState::Disabled);
    EXPECT_EQ(ChartElementIndex(frame).elementState({1, {}, 0, 0}), ChartElementState::Normal);
}

TEST(ChartProtocolTest, Contract_FrameDerivesDisabledAndBlurWithoutLosingSelection)
{
    ChartRenderSnapshot frame;
    ChartSceneSeries series;
    series.mapping.seriesId = 1;
    frame.option.series.append(series);
    const ChartPointRef point = {1, QStringLiteral("record"), 0, 4};
    frame.interaction.highlighted = {{2, QStringLiteral("record"), 1, 4}};
    EXPECT_EQ(ChartElementIndex(frame).elementState(point), ChartElementState::Normal);
    frame.interaction.highlighted = {{1, QStringLiteral("other"), 0, 4}};
    EXPECT_EQ(ChartElementIndex(frame).elementState(point), ChartElementState::Blur);
    frame.interaction.selected = {{1, point.dataId, 0, 10}};
    EXPECT_EQ(ChartElementIndex(frame).elementState(point), ChartElementState::Selected);
    frame.option.series[0].enabled = false;
    EXPECT_EQ(ChartElementIndex(frame).elementState(point), ChartElementState::Disabled);
    frame.option.series[0].enabled = true;
    EXPECT_EQ(ChartElementIndex(frame).elementState(point), ChartElementState::Selected);
    frame.interaction.selected.clear();
    frame.interaction.highlighted = {{1, {}, 0, 4}};
    EXPECT_EQ(ChartElementIndex(frame).elementState({1, {}, 0, 4}), ChartElementState::Emphasis);
}
} // namespace
