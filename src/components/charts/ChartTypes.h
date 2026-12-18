#pragma once

#include "ChartView.h"
#include "HeatMapChart.h"
#include <QColor>
#include <QStringList>
#include <QVector>
#include <optional>

namespace fluent::charts {

using ChartSeriesId = quint64;

/**
 * @brief Validation outcome. Zero denotes no binding; paths use zero-based input indices.
 * zh_CN: 校验结果。零表示不涉及绑定；路径使用从零开始的输入下标。
 */
struct ChartOptionResult {
    enum Code {
        Ok = 0,
        MissingSeries = 1,
        DuplicateSeries = 2,
        UnknownSeries = 3,
        InvalidType = 4,
        FixedType = 5,
        IncompatibleTypes = 6,
        BucketMismatch = 7,
        InvalidAxis = 8,
        InvalidColorScale = 9,
        LabelCountMismatch = 10,
        InvalidStyle = 11,
        InvalidCoordinateMode = 12,
        InvalidAction = 13,
        UnknownData = 14,
        StaleOption = 15,
        InvalidComponent = 16
    };
    Code code = Ok;
    QString path;
    QString message;
    ChartSeriesId seriesId = 0;
    [[nodiscard]] bool success() const noexcept { return code == Ok; }
};

/**
 * @brief Shared presentation defaults. Invalid colors inherit Fluent theme tokens.
 * zh_CN: 通用显示配置。无效颜色表示继承 Fluent 主题令牌。
 */
struct ChartCommonOption {
    enum class TooltipTrigger { None, Item, Axis };
    QString title;
    QString subtitle;
    QString valueSuffix;
    QColor backgroundColor;
    QColor textColor;
    bool legendVisible = true;
    TooltipTrigger tooltip = TooltipTrigger::Item;
};

struct ChartAxisOption {
    enum class Type { Value, Category, Time, Log };
    Type type = Type::Value;
    QString title;
    bool visible = true;
};

/**
 * @brief One borrowed binding, not a data copy. An ID of zero is unassigned.
 * zh_CN: 描述一个借用的序列绑定，不复制数据。零表示尚未分配标识。
 */
struct ChartSeriesOption {
    ChartSeriesId id = 0;
    ChartView::ChartType type = ChartView::Line;
    bool visible = true;
    QColor color;
    std::optional<double> lineWidth;
};

/**
 * @brief Complete chart presentation, excluding data, viewport and selection.
 * zh_CN: 完整图表显示配置，不包含数据、视口和选择。
 */
struct ChartOption : ChartCommonOption {
    ChartAxisOption xAxis;
    ChartAxisOption yAxis;
    QVector<ChartSeriesOption> series;
    QString centerText;
    QString centerCaption;
};

/**
 * @brief Matrix presentation. Empty label lists inherit model labels.
 * zh_CN: 矩阵显示配置。空标签列表表示使用模型标签。
 */
struct HeatMapOption : ChartCommonOption {
    QStringList rowLabels;
    QStringList columnLabels;
    QString xAxisTitle;
    QString yAxisTitle;
    QString colorBarTitle;
    HeatMapChart::CoordinateMode coordinateMode = HeatMapChart::Matrix;
    HeatMapChart::ColorScale colorScale = HeatMapChart::Thermal;
    QGradientStops colorStops;
    bool colorBarVisible = true;
    bool gridLinesVisible = true;
    bool cellValuesVisible = false;
};

/**
 * @brief Source identity at event time. An empty dataId denotes index-only input.
 * zh_CN: 事件发生时的源记录身份。空 dataId 表示仅有下标。
 */
struct ChartPointRef {
    ChartSeriesId seriesId = 0;
    QString dataId;
    int seriesIndex = -1;
    int dataIndex = -1;
};

/**
 * @brief Presentation contract only. Existing widgets do not implement this interface yet.
 * zh_CN: 仅定义显示配置契约，现有控件尚未实现该接口。
 */
template <typename Option> class ChartOptionInterface {
public:
    virtual ~ChartOptionInterface() = default;
    /** @brief Returns a detached snapshot.
     * zh_CN: 返回独立的配置快照。
     */
    [[nodiscard]] virtual Option option() const = 0;
    /** @brief Replaces the full presentation atomically or reports the first error.
     * zh_CN: 原子替换完整显示配置，失败时返回首个错误。
     */
    [[nodiscard]] virtual ChartOptionResult setOption(const Option& next) = 0;
};

using ChartViewContract = ChartOptionInterface<ChartOption>;
using HeatMapChartContract = ChartOptionInterface<HeatMapOption>;

} // namespace fluent::charts
