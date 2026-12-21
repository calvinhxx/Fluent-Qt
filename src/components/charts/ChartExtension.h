#pragma once

#include "../../compatibility/LibraryExport.h"
#include <QColor>
#include <QObject>
#include <QRectF>
#include <QVector>

class QPainter;

namespace fluent::charts {
class ChartView;

/** @brief Current chart coordinates in logical pixels. zh_CN: 当前图表坐标，单位为逻辑像素。 */
struct FLUENT_QT_EXPORT ChartViewport {
    QRectF plot;
    double xMin = 0, xMax = 1, yMin = 0, yMax = 1;
    QPointF toPixel(const QPointF& value) const;
    double xAt(double pixel) const;
};

/** @brief Projected sample and its model row. zh_CN: 投影后的采样点与对应模型行号。 */
struct ChartPoint {
    QPointF position;
    int row = -1;
    QPointF value;
    bool selectable = true;
};

/**
 * @brief Native chart extension. Paint callbacks are read-only and run before selection and focus.
 * Coordinates and points are borrowed only for the callback. Omit transient guides when interactive is false.
 * A non-loading plot can receive paintOverlay even when there are no projected samples.
 * zh_CN: C++ 图表扩展。绘制回调只读，在选中态和焦点之前执行。坐标与投影点仅在回调中借用，导出时省略交互辅助线。
 * 绘图区未处于加载状态时，即使当前范围没有投影点，也可调用 paintOverlay。
 */
class FLUENT_QT_EXPORT ChartExtension : public QObject {
public:
    using QObject::QObject;
    enum Input { Ignored, Handled, BeginDrag };
    virtual Input input(QEvent*, const ChartViewport&) { return Ignored; }
    virtual bool hasGuide() const { return false; }
    virtual void resetColors() {}
    virtual QColor scatterColor(int, const QPointF&, const QColor& fallback) const { return fallback; }
    virtual void paintSeries(QPainter&, const ChartViewport&, int, const QVector<ChartPoint>&, bool /*interactive*/)
        const
    {}
    virtual void paintOverlay(QPainter&, const ChartViewport&, bool /*interactive*/) const {}

protected:
    static QColor readableColor(const ChartView& view, const QColor& color);
};
} // namespace fluent::charts
