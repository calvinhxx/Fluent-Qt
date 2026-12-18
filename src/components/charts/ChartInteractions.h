#pragma once

#include "ChartTypes.h"
#include <QHash>
#include <QPointF>
#include <QRectF>
#include <QPolygonF>
#include <QVariant>
#include <variant>

namespace fluent::charts {

enum class ChartInteractionMode { Navigate, Brush, DataZoom, Select };
enum class ChartEventSource { Programmatic, Mouse, Touch, Keyboard };
enum class ChartEventType {
    Click,
    DoubleClick,
    Hover,
    Leave,
    Highlight,
    Selection,
    Tooltip,
    Legend,
    DataZoom,
    Brush,
    Restore
};
enum class ChartSelectionMode { Replace, Select, Unselect, Toggle };
enum class ChartLegendMode { Show, Hide, Toggle };

struct ChartAxisRange {
    double minimum = 0;
    double maximum = 1;
};

struct ChartZoomRange {
    std::optional<ChartAxisRange> x = std::nullopt;
    std::optional<ChartAxisRange> y = std::nullopt;
};

struct ChartDataZoom {
    std::optional<ChartAxisRange> x = std::nullopt;
    std::optional<ChartAxisRange> y = std::nullopt;
    QHash<QString, ChartZoomRange> coordinates;
};

struct ChartTooltipState {
    ChartPointRef point;
    std::optional<QPointF> localPosition;
};

struct ChartInteractionState {
    ChartInteractionMode mode = ChartInteractionMode::Navigate;
    QVector<ChartPointRef> selected;
    QVector<ChartPointRef> highlighted;
    QHash<ChartSeriesId, bool> visibilityOverrides;
    std::optional<ChartTooltipState> tooltip;
    ChartDataZoom zoom;
    QVector<ChartPointRef> brushed;

    /** @brief Legend overrides take precedence over the configured visibility.
     * zh_CN: 图例交互覆盖值优先于序列的配置可见性。
     */
    [[nodiscard]] bool isSeriesVisible(const ChartSeriesOption& series) const
    {
        return visibilityOverrides.value(series.id, series.visible);
    }
};

struct ChartHighlightAction {
    ChartPointRef point;
    bool highlighted = true;
};

struct ChartSelectionAction {
    QVector<ChartPointRef> points;
    ChartSelectionMode mode = ChartSelectionMode::Replace;
};

struct ChartLegendAction {
    ChartSeriesId seriesId = 0;
    ChartLegendMode mode = ChartLegendMode::Toggle;
};

struct ChartTooltipAction {
    std::optional<ChartTooltipState> tooltip;
};

struct ChartBrushAction {
    QRectF dataRect;
    QVector<QPolygonF> regions;
    QString coordinateId;
};

struct ChartRestoreAction {
    std::optional<ChartInteractionState> state;
};

using ChartActionPayload = std::variant<ChartHighlightAction,
    ChartSelectionAction,
    ChartLegendAction,
    ChartTooltipAction,
    ChartDataZoom,
    ChartBrushAction,
    ChartRestoreAction>;

struct ChartAction {
    ChartActionPayload payload;
    QString origin;
    ChartEventSource source = ChartEventSource::Programmatic;
};

/**
 * @brief Source records and coordinates for a hit or interaction change.
 * zh_CN: 命中或交互变化对应的源记录与坐标。
 */
struct ChartEvent {
    ChartEventType type = ChartEventType::Click;
    ChartEventSource source = ChartEventSource::Programmatic;
    QString origin;
    ChartPointRef point;
    QString dataName;
    QVariant value;
    std::optional<QPointF> localPosition;
    std::optional<QPointF> dataPosition;
    QVector<ChartPointRef> affected;
    std::optional<ChartActionPayload> action;
    QString componentType;
    int componentIndex = -1;
    std::optional<QPointF> screenPosition = std::nullopt;
    int dimensionIndex = -1;
};

struct ChartActionResult {
    ChartOptionResult validation;
    std::optional<ChartEvent> event;
};

/**
 * @brief Interaction protocol only; no widget or renderer is attached.
 * zh_CN: 仅定义交互协议，未接入控件或渲染器。
 */
class ChartInteractionContract {
public:
    virtual ~ChartInteractionContract() = default;
    /** @brief Returns the current interaction state by value.
     * zh_CN: 按值返回当前交互状态。
     */
    [[nodiscard]] virtual ChartInteractionState interactionState() const = 0;
    /** @brief Returns an event only for a successful state change.
     * zh_CN: 仅在成功改变状态时返回事件。
     */
    [[nodiscard]] virtual ChartActionResult dispatchAction(const ChartAction& action) = 0;
    /** @brief Looks up a source record at a widget-local position without changing state.
     * zh_CN: 按控件局部坐标查询源记录，不修改状态。
     */
    [[nodiscard]] virtual std::optional<ChartEvent> hitTest(const QPointF& localPosition) const = 0;
};

} // namespace fluent::charts
