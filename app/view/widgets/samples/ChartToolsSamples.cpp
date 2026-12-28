#include "ChartToolsSamples.h"
#include "ChartBookmarksSample.h"
#include "ChartDatasetSample.h"
#include "ChartLinksSample.h"
#include "ChartMarksSample.h"
#include "ChartOvenSample.h"
#include "SampleBuilders.h"
#include <QFile>

namespace fluent::gallery {
namespace {
using samples::makeSample;

GallerySample withExample(GallerySample sample, const QString& fileName, const QString& usage)
{
    sample.usageSnippet = usage;
    sample.sourceFiles = {{fileName, QStringLiteral("cpp"), sample.codeSnippet, usage}};
    return sample;
}

QVector<GallerySample> sessionSamples()
{
    QFile marks(QStringLiteral(":/app/samples/ChartMarksSample.h"));
    QFile links(QStringLiteral(":/app/samples/ChartLinksSample.h"));
    QFile oven(QStringLiteral(":/app/samples/ChartOvenSample.h"));
    QFile bookmarks(QStringLiteral(":/app/samples/ChartBookmarksSample.h"));
    bookmarks.open(QIODevice::ReadOnly);
    oven.open(QIODevice::ReadOnly);
    marks.open(QIODevice::ReadOnly);
    links.open(QIODevice::ReadOnly);
    return {
        withExample(
            makeSample(
                QStringLiteral("chart-tools-marks"), QStringLiteral("Compare colors, thresholds and annotations"),
                QStringLiteral(
                    "Switch ChartTools off to see the same readings without marks. Color and trend apply to Line A. "
                    "Copy the image with its marks or copy the original rows as CSV."),
                QString::fromUtf8(marks.readAll()), [](QWidget* parent) { return new ChartMarksSample(parent); }, true),
            QStringLiteral("ChartMarksSample.h"),
            QStringLiteral(R"(auto* tools = new fluent::charttools::ChartToolsSession(this);
if (tools->activate()) {
    tools->setVisualMap(chart, 40, 90, QColor("#0078d4"), QColor("#cc421a"), 0);
    tools->addThreshold(chart, 75, "Limit 75");
    tools->addAnnotation(chart, {7, 88}, "Peak 88");
    tools->addTrendLine(chart, 0);
}
// Call tools->deactivate() to restore the original chart.)")),
        withExample(
            makeSample(
                QStringLiteral("chart-tools-links"), QStringLiteral("Link cursors, zoom and table selection"),
                QStringLiteral("Select a row or a traffic point. Hold Shift and drag across either chart to zoom. "
                               "Press Esc to cancel. Turn off individual links to explore each chart separately."),
                QString::fromUtf8(links.readAll()), [](QWidget* parent) { return new ChartLinksSample(parent); }, true),
            QStringLiteral("ChartLinksSample.h"),
            QStringLiteral(R"(auto* tools = new fluent::charttools::ChartToolsSession(this);
if (tools->activate()) {
    tools->linkXAxis({traffic, latency});
    tools->linkSelection(traffic, grid, 0);
    tools->enableBrush(traffic);
    tools->enableBrush(latency);
}
// Disconnect one view with unlinkXAxis(latency) or unlinkSelection(grid).)")),
        withExample(
            makeSample(
                QStringLiteral("chart-tools-oven"), QStringLiteral("Oven readings"),
                QStringLiteral(
                    "Compare temperature and heater power by minute. Select a row or a temperature point. "
                    "Switch ChartTools off to remove the limit, peak, trend and links without losing the current zoom."),
                QString::fromUtf8(oven.readAll()), [](QWidget* parent) { return new ChartOvenSample(parent); }, true),
            QStringLiteral("ChartOvenSample.h"),
            QStringLiteral(R"(auto* tools = new fluent::charttools::ChartToolsSession(this);
if (tools->activate()) {
    tools->linkXAxis({temperature, power});
    tools->linkSelection(temperature, grid, 0);
    tools->enableBrush(temperature);
    tools->enableBrush(power);
    tools->setVisualMap(temperature, 40, 76, QColor("#0078d4"), QColor("#d34c23"));
    tools->addThreshold(temperature, 68, "Limit · 68 °C");
    tools->addAnnotation(temperature, {7, 76}, "Peak · 76 °C");
    tools->addTrendLine(power);
})")),
        withExample(
            makeSample(
                QStringLiteral("chart-tools-bookmarks"), QStringLiteral("Save an analysis view"),
                QStringLiteral("Switch between Overview and Peak. Refresh data to insert an earlier row. "
                               "Shift-drag to zoom, edit the note and save My view. Restore it by stable ID."),
                QString::fromUtf8(bookmarks.readAll()),
                [](QWidget* parent) { return new ChartBookmarksSample(parent); }, true),
            QStringLiteral("ChartBookmarksSample.h"),
            QStringLiteral(R"(auto* tools = new fluent::charttools::ChartToolsSession(this);
if (tools->activate()) {
    chart->setSeriesId(0, "sensor");
    chart->setCurrentPointById("sensor", "T7");
    tools->saveBookmark(chart, "Peak", "Check cooling at minute 7");
    // After refreshing the data, restore only if the IDs are still present.
    tools->restoreBookmark(chart, "Peak");
})"))};
}

QVector<GallerySample> datasetSamples()
{
    QFile source(QStringLiteral(":/app/samples/ChartDatasetSample.h"));
    source.open(QIODevice::ReadOnly);
    return {withExample(
        makeSample(
            QStringLiteral("chart-dataset-transforms"), QStringLiteral("Compare raw and processed readings"),
            QStringLiteral("Compare arrival order with time order, filtering, five-minute summaries and downsampling. "
                           "A gap marks a missed reading. The original table stays unchanged."),
            QString::fromUtf8(source.readAll()), [](QWidget* parent) { return new ChartDatasetSample(parent); }, true),
        QStringLiteral("ChartDatasetSample.h"), QStringLiteral(R"(using namespace fluent::charttools;
ChartEncode fields;
fields.idColumn = 2;
const auto revision = model->revision();
const auto data = ChartDataset::fromModel(table, fields);
const auto sorted = data.sortByX().downsample(16);
const auto snapshot = sorted.toChartData(fluent::charts::ChartData::SortedX);
const auto result = model->replaceIfCurrent(snapshot, revision);)"))};
}
} // namespace

QVector<GallerySample> chartToolsSamples(const QString& routeId)
{
    if (routeId == QStringLiteral("chart-tools-session"))
        return sessionSamples();
    if (routeId == QStringLiteral("chart-dataset"))
        return datasetSamples();
    return {};
}
} // namespace fluent::gallery
