#include <FluentQt/ChartTools.h>
#include <FluentQt/Charts.h>

bool verifyChartToolsModule()
{
    fluent::charts::ChartModel series;
    if (!series.setPoints({{0, 10}, {1, 20}, {2, 15}}))
        return false;
    // Exercise a value type returned by ChartTools and consumed by the core library.
    const auto dataset = fluent::charttools::ChartDataset::fromModel(&series, {});
    if (!dataset.isValid() || dataset.toChartData().size() != series.rowCount())
        return false;
    fluent::charts::LineChart line;
    fluent::charts::ScatterChart scatter;
    line.setModel(&series);
    scatter.setModel(&series);
    fluent::charttools::ChartToolsSession tools;
    if (!tools.activate() || !tools.linkXAxis({&line, &scatter}) || !tools.enableBrush(&line))
        return false;
    if (!tools.brushX(&line, 0, 1) || scatter.maximumX() != 1 || !tools.deactivate())
        return false;
    line.resetXRange();
    return !scatter.isAutoRange() && scatter.model() == &series;
}
