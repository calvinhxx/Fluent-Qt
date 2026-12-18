#pragma once

#include "ChartDatas.h"
#include "ChartInteractions.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <QSet>
#include <QDate>
#include <QLineF>
#include <QEasingCurve>
#include <QMargins>
#include <QSizeF>

namespace fluent::charts {

// The active alternative is the series kind, not a claim of widget support.
// zh_CN: 当前分支即系列类型，不代表现有控件支持绘制。
struct ChartLine {
    bool smooth = false;
    bool area = false;
    bool sparkline = false;
};
struct ChartBar {
    QString stack;
    bool horizontal = false;
};
struct ChartPie {
    double innerRadius = 0;
    double outerRadius = 1;
    double selectedOffset = 10;
    bool labels = true;
};
struct ChartScatter {
    double diameter = 6;
};
struct ChartEffectScatter : ChartScatter {
    int rippleCount = 3;
};
struct ChartGauge {
    ChartAxisRange range = {0, 100};
    QVector<double> thresholds;
    bool pointer = true;
};
struct ChartRadar {
    bool filled = false;
};
struct ChartCandlestick {
    QColor rising;
    QColor falling;
};
struct ChartBoxplot {
    double boxWidth = 12;
};
struct ChartFunnel {
    enum class Sort { Source, Ascending, Descending };
    Sort sort = Sort::Descending;
};
struct ChartTreemap {
    double gap = 1;
};
struct ChartSunburst {
    double innerRadius = 0;
};
struct ChartNetwork {
    enum class Layout { Fixed, Circular, Force };
    Layout layout = Layout::Fixed;
};
struct ChartSankey {
    double nodeWidth = 20;
    double gap = 8;
};
struct ChartTree {
    Qt::Orientation orientation = Qt::Horizontal;
};
struct ChartParallel {
    double opacity = 0.5;
};
struct ChartLines {
    bool curved = false;
};
struct ChartMap {
    QString regionKey;
};
struct ChartThemeRiver {
    bool smooth = true;
};
struct ChartPictorialBar {
    QString symbol;
    bool repeat = false;
};
struct ChartCustom {
    QString rendererId;
};

using ChartSeriesSpec = std::variant<ChartLine,
    ChartBar,
    ChartPie,
    ChartScatter,
    ChartEffectScatter,
    ChartGauge,
    ChartRadar,
    HeatMapOption,
    ChartCandlestick,
    ChartBoxplot,
    ChartFunnel,
    ChartTreemap,
    ChartSunburst,
    ChartNetwork,
    ChartSankey,
    ChartTree,
    ChartParallel,
    ChartLines,
    ChartMap,
    ChartThemeRiver,
    ChartPictorialBar,
    ChartCustom>;

struct ChartScale {
    ChartAxisOption axis;
    std::optional<ChartAxisRange> range = std::nullopt;
    QStringList categories;
    bool ticks = true;
    bool labels = true;
};
struct ChartGrid {
    ChartScale x;
    ChartScale y;
};
struct ChartPolar {
    ChartScale radius;
    ChartScale angle;
};
struct ChartRadarAxes {
    QVector<ChartScale> indicators;
};
struct ChartGeo {
    QString mapId;
    QPointF center;
    double zoom = 1;
};
struct ChartSingleAxis {
    ChartScale axis;
    Qt::Orientation orientation = Qt::Horizontal;
};
struct ChartParallelAxes {
    QVector<ChartScale> axes;
};
struct ChartCalendar {
    QDate first;
    QDate last;
};
using ChartCoordinateSystem =
    std::variant<ChartGrid, ChartPolar, ChartRadarAxes, ChartGeo, ChartSingleAxis, ChartParallelAxes, ChartCalendar>;
struct ChartCoordinate {
    QString id;
    ChartCoordinateSystem system;
    QMarginsF margins;
};

/** @brief Immutable layout in widget-local logical pixels. No result for ambiguous inverses.
 * zh_CN: 不可变布局采用控件局部逻辑像素；逆变换不唯一时不返回结果。
 */
class ChartLayoutSnapshot {
public:
    virtual ~ChartLayoutSnapshot() = default;
    [[nodiscard]] virtual std::optional<QRectF> bounds(const QString& coordinateId) const = 0;
    [[nodiscard]] virtual std::optional<ChartAxisRange> visibleRange(const QString& coordinateId, int axis) const = 0;
    [[nodiscard]] virtual std::optional<QPointF>
    toLocal(const QString& coordinateId, const QVariantList& values, int axis = -1) const = 0;
    [[nodiscard]] virtual std::optional<QVariantList>
    fromLocal(const QString& coordinateId, const QPointF& position, int axis = -1) const = 0;
};

struct ChartTitle {
    QString text;
    QString subtitle;
    Qt::Alignment alignment = Qt::AlignTop | Qt::AlignLeft;
    QColor color;
    int pixelSize = 0;
};
struct ChartLegend {
    Qt::Orientation orientation = Qt::Horizontal;
    bool scrollable = false;
    bool multiple = true;
};
struct ChartTooltip {
    ChartCommonOption::TooltipTrigger trigger = ChartCommonOption::TooltipTrigger::Item;
    QString format;
    std::optional<QPointF> position = std::nullopt;
};
struct ChartAxisPointer {
    enum class Shape { Line, Cross, Shadow };
    Shape shape = Shape::Line;
    QString linkGroup;
};
struct ChartZoomControl {
    bool slider = false;
    bool inside = true;
    QString linkGroup;
};
struct ChartVisualPiece {
    ChartAxisRange range;
    QColor color;
    double size = 6;
};
struct ChartVisualMap {
    ChartDimensionRef dimension = 0;
    ChartAxisRange range;
    QGradientStops gradient;
    QVector<ChartVisualPiece> pieces;
    std::optional<ChartAxisRange> sizes = std::nullopt;
};
struct ChartBrush {
    bool lasso = false;
    bool multiple = false;
};
struct ChartToolbox {
    bool exportImage = true;
    bool restore = true;
    bool dataView = false;
    bool zoom = false;
};
struct ChartTimeline {
    QStringList frameIds;
    std::chrono::milliseconds interval = std::chrono::seconds(1);
    bool autoPlay = false;
};
struct ChartGraphic {
    enum class Kind { Text, Rectangle, Ellipse, Image, Group };
    Kind kind = Kind::Text;
    QString parentId;
    QRectF bounds;
    QString content;
    QColor color;
};
struct ChartMarkPoint {
    QPointF position;
    QString label;
};
struct ChartMarkLine {
    QLineF line;
    QString label;
};
struct ChartMarkArea {
    QRectF area;
    QString label;
};
using ChartComponentSpec = std::variant<ChartTitle,
    ChartLegend,
    ChartTooltip,
    ChartAxisPointer,
    ChartZoomControl,
    ChartVisualMap,
    ChartBrush,
    ChartToolbox,
    ChartTimeline,
    ChartGraphic,
    ChartMarkPoint,
    ChartMarkLine,
    ChartMarkArea>;
struct ChartComponent {
    QString id;
    ChartComponentSpec spec;
    QString coordinateId;
    ChartSeriesId seriesId = 0;
};

struct ChartSceneSeries {
    ChartSeriesMapping mapping;
    QUuid sourceId;
    QString name;
    ChartSeriesSpec spec;
    QString coordinateId;
    bool visible = true;
    bool enabled = true;
    QColor color;
    std::optional<double> lineWidth = std::nullopt;
};
struct ChartAnimationOption {
    bool enabled = false;
    int durationMs = 300;
    QEasingCurve::Type easing = QEasingCurve::Linear;
};
enum class ChartSampling { Extrema, MinMax, Lttb, None };

/** @brief Backend-independent presentation; mappings refer to borrowed bindings.
 * zh_CN: 与后端无关的显示配置；映射引用借用的数据绑定。
 */
struct ChartSceneOption {
    QVector<ChartSceneSeries> series;
    QVector<ChartCoordinate> coordinates;
    QVector<ChartComponent> components;
    ChartAnimationOption animation;
    ChartSampling sampling = ChartSampling::Extrema;

    /** @brief Remove the source and dependent graphics from a detached candidate.
     * zh_CN: 从候选配置移除数据源及其关联图形。
     */
    [[nodiscard]] bool removeSource(QUuid source)
    {
        if (source.isNull())
            return false;
        QSet<ChartSeriesId> removed;
        series.erase(
            std::remove_if(series.begin(), series.end(),
                [&](const ChartSceneSeries& item) {
                    if (item.sourceId != source)
                        return false;
                    removed.insert(item.mapping.seriesId);
                    return true;
                }),
            series.end());
        if (removed.isEmpty())
            return false;
        QHash<QString, QStringList> children;
        QStringList pending;
        for (const auto& item : std::as_const(components)) {
            if (removed.contains(item.seriesId))
                pending.append(item.id);
            const auto* graphic = std::get_if<ChartGraphic>(&item.spec);
            if (graphic && !graphic->parentId.isEmpty())
                children[graphic->parentId].append(item.id);
        }
        QSet<QString> discarded;
        while (!pending.isEmpty()) {
            const auto id = pending.takeLast();
            if (discarded.contains(id))
                continue;
            discarded.insert(id);
            pending.append(children.take(id));
        }
        components.erase(
            std::remove_if(components.begin(), components.end(),
                [&](const ChartComponent& item) { return discarded.contains(item.id); }),
            components.end());
        return true;
    }

    /** @brief Prepare one group for the same atomic acceptance checks as a publication.
     * zh_CN: 为沿用发布时的原子验收规则准备一批候选快照。
     */
    [[nodiscard]] std::variant<QVector<ChartSeriesCandidate>, ChartOptionResult> retainedBatch(
        const QHash<ChartSeriesId, ChartSnapshotPtr>& accepted) const
    {
        QVector<ChartSeriesCandidate> batch;
        for (int i = 0; i < series.size(); ++i) {
            const auto& item = series.at(i);
            const auto id = item.mapping.seriesId;
            const auto it = accepted.constFind(id);
            if (it == accepted.cend())
                continue;
            const ChartSeriesCandidate candidate{item.mapping, it.value()};
            const auto prefix = QStringLiteral("/series/%1/").arg(i);
            if (candidate.checkVersion({item.sourceId, 0}) != ChartPublicationResult::Code::Ok)
                return ChartOptionResult{ChartOptionResult::UnknownData, prefix + QStringLiteral("sourceId"),
                    QStringLiteral("Missing snapshot or wrong source"), id};
            const auto& dimensions = candidate.snapshot->data.dimensions;
            const auto& encode = item.mapping.encode;
            for (const auto* channel : {&encode.x, &encode.y, &encode.value, &encode.tooltip, &encode.label,
                     &encode.color, &encode.size, &encode.radius, &encode.angle, &encode.radar, &encode.geo,
                     &encode.parallel, &encode.calendar, &encode.singleAxis}) {
                for (const auto& ref : *channel) {
                    const auto* index = std::get_if<int>(&ref);
                    const bool found = index
                        ? *index >= 0 && *index < dimensions.size()
                        : std::any_of(
                              dimensions.cbegin(), dimensions.cend(),
                              [&](const ChartDimension& d) { return d.name == std::get<QString>(ref); });
                    if (!found)
                        return ChartOptionResult{ChartOptionResult::UnknownData, prefix + QStringLiteral("encode"),
                            QStringLiteral("Unknown retained dimension"), id};
                }
            }
            batch.append(candidate);
        }
        return batch;
    }

    /** @brief Normalize an action, not a saved state. Nullopt denotes InvalidAction.
     * zh_CN: 规范化缩放动作而非已保存状态，空结果表示动作无效。
     */
    [[nodiscard]] std::optional<ChartDataZoom> resolvedZoom(const ChartDataZoom& action) const
    {
        if (!action.coordinates.isEmpty() && (action.x || action.y))
            return std::nullopt;
        QHash<QString, const ChartGrid*> grids;
        for (const auto& coordinate : coordinates) {
            if (const auto* grid = std::get_if<ChartGrid>(&coordinate.system))
                grids.insert(coordinate.id, grid);
        }
        ChartDataZoom result = action;
        if (action.coordinates.isEmpty()) {
            if (grids.size() != 1)
                return std::nullopt;
            result = {};
            result.coordinates.insert(grids.cbegin().key(), {action.x, action.y});
        }

        QHash<QString, QStringList> groups;
        QHash<QString, QStringList> members;
        for (const auto& component : components) {
            const auto* zoom = std::get_if<ChartZoomControl>(&component.spec);
            if (!zoom || zoom->linkGroup.isEmpty())
                continue;
            groups[component.coordinateId].append(zoom->linkGroup);
            members[zoom->linkGroup].append(component.coordinateId);
        }
        const auto sameAxis = [](const std::optional<ChartAxisRange>& a, const std::optional<ChartAxisRange>& b) {
            return a.has_value() == b.has_value() && (!a || (a->minimum == b->minimum && a->maximum == b->maximum));
        };
        // Consume each group once, even when a grid links several groups in a cycle.
        // zh_CN: 即使多个联动组通过网格构成环，每组也只展开一次。
        auto pending = result.coordinates.keys();
        while (!pending.isEmpty()) {
            const auto id = pending.takeLast();
            const auto window = result.coordinates.value(id);
            for (const auto& group : groups.value(id)) {
                for (const auto& peer : members.take(group)) {
                    const auto existing = result.coordinates.constFind(peer);
                    if (existing == result.coordinates.cend()) {
                        result.coordinates.insert(peer, window);
                        pending.append(peer);
                    } else if (!sameAxis(existing->x, window.x) || !sameAxis(existing->y, window.y)) {
                        return std::nullopt;
                    }
                }
            }
        }
        const auto valid = [](const std::optional<ChartAxisRange>& range, const ChartScale& scale) {
            return !range
                || (std::isfinite(range->minimum) && std::isfinite(range->maximum) && range->minimum < range->maximum
                    && (scale.axis.type != ChartAxisOption::Type::Log || range->minimum > 0));
        };
        for (auto it = result.coordinates.cbegin(); it != result.coordinates.cend(); ++it) {
            const auto* grid = grids.value(it.key(), nullptr);
            if (!grid || !valid(it->x, grid->x) || !valid(it->y, grid->y))
                return std::nullopt;
        }
        return result;
    }
};

/** @brief Replace only present sections, including explicitly empty lists.
 * zh_CN: 只替换指定的配置分区，显式空列表表示清空。
 */
struct ChartOptionPatch {
    ChartRevision baseRevision = 0;
    std::optional<QVector<ChartSceneSeries>> series = std::nullopt;
    std::optional<QVector<ChartCoordinate>> coordinates = std::nullopt;
    std::optional<QVector<ChartComponent>> components = std::nullopt;
    std::optional<ChartAnimationOption> animation = std::nullopt;
    std::optional<ChartSampling> sampling = std::nullopt;

    [[nodiscard]] std::optional<ChartSceneOption> appliedTo(ChartSceneOption base, ChartRevision current) const
    {
        if (current != baseRevision)
            return std::nullopt;
        if (series)
            base.series = *series;
        if (coordinates)
            base.coordinates = *coordinates;
        if (components)
            base.components = *components;
        if (animation)
            base.animation = *animation;
        if (sampling)
            base.sampling = *sampling;
        return base;
    }
};

enum class ChartElementState { Normal, Blur, Emphasis, Selected, Disabled };

/** @brief Resolve simultaneous states without changing the selection.
 * zh_CN: 按优先级解析并存状态，不改变选择。
 */
[[nodiscard]] constexpr ChartElementState
chartElementState(bool disabled, bool selected, bool emphasized, bool blurred) noexcept
{
    if (disabled)
        return ChartElementState::Disabled;
    if (selected)
        return ChartElementState::Selected;
    if (emphasized)
        return ChartElementState::Emphasis;
    if (blurred)
        return ChartElementState::Blur;
    return ChartElementState::Normal;
}

/** @brief One accepted frame, with one immutable publication per binding.
 * zh_CN: 单帧已接受状态，每个绑定独立持有不可变发布快照。
 */
struct ChartRenderSnapshot {
    quint64 frameId = 0;
    ChartRevision optionRevision = 0;
    ChartSceneOption option;
    QHash<ChartSeriesId, ChartSnapshotPtr> accepted;
    ChartInteractionState interaction;
    QSizeF logicalSize;
    double devicePixelRatio = 1;
    std::shared_ptr<const ChartLayoutSnapshot> layout;
    int maximumPointCount = 0;
    int maximumFrameRate = 0;
};

using ChartFrame = std::shared_ptr<const ChartRenderSnapshot>;

/** @brief Build once per frame for repeated element state queries.
 * zh_CN: 每帧构建一次，供重复查询元素状态使用。
 */
class ChartElementIndex {
    struct Points {
        QSet<QString> ids;
        QSet<int> rows;

        void add(const ChartPointRef& point)
        {
            if (!point.dataId.isEmpty())
                ids.insert(point.dataId);
            else if (point.dataIndex >= 0)
                rows.insert(point.dataIndex);
        }
        [[nodiscard]] bool contains(const ChartPointRef& point) const
        {
            return point.dataId.isEmpty() ? rows.contains(point.dataIndex) : ids.contains(point.dataId);
        }
    };
    struct Series {
        Points selected;
        Points highlighted;
    };
    QHash<ChartSeriesId, Series> enabled;

public:
    explicit ChartElementIndex(const ChartRenderSnapshot& frame)
    {
        for (const auto& item : frame.option.series)
            if (item.enabled)
                enabled.insert(item.mapping.seriesId, Series{});
        const auto collect = [&](const QVector<ChartPointRef>& points, Points Series::* field) {
            for (const auto& point : points) {
                auto it = enabled.find(point.seriesId);
                if (it != enabled.end())
                    (it.value().*field).add(point);
            }
        };
        collect(frame.interaction.selected, &Series::selected);
        collect(frame.interaction.highlighted, &Series::highlighted);
    }

    /** @brief Stable IDs survive reordering. Only index-only records compare by row.
     * zh_CN: 重排后仍使用稳定标识，仅无标识记录按行匹配。
     */
    [[nodiscard]] ChartElementState elementState(const ChartPointRef& point) const
    {
        const auto it = enabled.constFind(point.seriesId);
        if (it == enabled.cend())
            return ChartElementState::Disabled;
        const auto& highlights = it->highlighted;
        return chartElementState(false, it->selected.contains(point), highlights.contains(point),
            !highlights.ids.isEmpty() || !highlights.rows.isEmpty());
    }
};

struct ChartRenderStatistics {
    quint64 frameId = 0;
    qint64 sourcePoints = 0;
    qint64 visiblePoints = 0;
    qint64 drawnPoints = 0;
    qint64 elapsedNanoseconds = 0;
};
struct ChartRenderError {
    enum class Code { Unsupported, Layout, Resources, Drawing };
    Code code = Code::Unsupported;
    quint64 frameId = 0;
    QString message;
    ChartSeriesId seriesId = 0;
};
using ChartRenderResult = std::variant<ChartRenderStatistics, ChartRenderError>;

/** @brief Render-thread boundary. Rebuild released resources from the next frame.
 * zh_CN: 渲染线程边界；释放的资源由下一帧重建。
 */
class ChartRendererContract {
public:
    virtual ~ChartRendererContract() = default;
    [[nodiscard]] virtual ChartRenderResult render(ChartFrame frame) = 0;
    virtual void releaseResources() = 0;
};

/** @brief GUI-thread notifications, not QObject signals on existing widgets.
 * zh_CN: GUI 线程通知，不是现有控件的 QObject 信号。
 */
class ChartSceneObserver {
public:
    virtual ~ChartSceneObserver() = default;
    virtual void modelUpdateRejected(const ChartVersion&, const ChartPublicationResult&) {}
    virtual void seriesModelUpdateRejected(const ChartSeriesAcceptance&) {}
    virtual void optionChanged(ChartRevision) {}
    virtual void interactionModeChanged(ChartInteractionMode) {}
    virtual void elementStateChanged(const ChartPointRef&, ChartElementState) {}
    virtual void legendSelectionChanged(const QHash<ChartSeriesId, bool>&) {}
    virtual void dataZoomChanged(const ChartDataZoom&) {}
    virtual void selectionChanged(const QVector<ChartPointRef>&) {}
    virtual void brushChanged(const QVector<ChartPointRef>&) {}
    virtual void tooltipChanged(const std::optional<ChartTooltipState>&) {}
    virtual void chartEvent(const ChartEvent&) {}
    virtual void renderStatisticsChanged(const ChartRenderStatistics&) {}
    virtual void renderError(const ChartRenderError&) {}
};

/** @brief GUI-thread scene control. Rejection leaves the last accepted frame intact.
 * zh_CN: GUI 线程场景控制；拒绝更新时保留上次接受的帧。
 */
class ChartSceneContract
    : public ChartOptionInterface<ChartSceneOption>,
      public ChartInteractionContract,
      public ChartSeriesContract {
public:
    [[nodiscard]] virtual ChartRevision optionRevision() const = 0;
    [[nodiscard]] virtual ChartOptionResult updateOption(const ChartOptionPatch& patch) = 0;
    [[nodiscard]] virtual ChartOptionResult restore() = 0;
    /** @brief GUI-thread input from the application lifetime bridge; never dereference a dying model.
     * zh_CN: 应用生命周期桥接的 GUI 线程入口，不访问正在销毁的模型。
     */
    virtual void retireSource(QUuid sourceId) = 0;
    virtual void setInteractionMode(ChartInteractionMode mode) = 0;
    virtual void setObserver(std::weak_ptr<ChartSceneObserver> observer) = 0;
    [[nodiscard]] virtual ChartFrame frame() const = 0;
};

} // namespace fluent::charts
