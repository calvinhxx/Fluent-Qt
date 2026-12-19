#include "ChartsSamples.h"
#include "ChartIdentitySample.h"
#include "HeatMapInspectorSample.h"
#include "HeatMapWorkbenchSample.h"
#include "LinkedAnalyticsWorkbenchSample.h"
#include "SampleBuilders.h"
#include <FluentQt/FluentQt.h>
#include <QFile>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <cmath>
#include <limits>
#include <vector>

namespace fluent::gallery {
namespace {
using namespace charts;
using basicinput::Button;
using status_info::Toast;
using samples::makeSample;
QVector<GallerySample> lineChartSamples()
{
    return {makeSample(
        QStringLiteral("line-chart-basic"), QStringLiteral("Response time"),
        QStringLiteral("Illustrative data. The model is independent of this chart component."),
        QStringLiteral(
            "auto* chart = new "
            "LineChart(this);\nchart->setObjectName(\"chartPresentation\");\nchart->"
            "setMinimumHeight(420);\nchart->setTitle(\"Response "
            "time\");\nchart->setSubtitle(\"Milliseconds · last 7 days\");\nauto* model = new "
            "ChartModel(chart);\nmodel->setName(\"Primary\");\nconst QStringList labels = "
            "{\"Mon\",        \"Mon, 04:48\", \"Mon, 09:36\", \"Mon, 14:24\", \"Mon, 19:12\", "
            "\"Tue\",\n     \"Tue, 04:48\", \"Tue, 09:36\", \"Tue, 14:24\", \"Tue, 19:12\", "
            "\"Wed\",        \"Wed, 04:48\",\n     \"Wed, 09:36\", \"Wed, 14:24\", \"Wed, 19:12\", "
            "\"Thu\",        \"Thu, 04:48\", \"Thu, 09:36\",\n     \"Thu, 14:24\", \"Thu, 19:12\", "
            "\"Fri\",        \"Fri, 04:48\", \"Fri, 09:36\", \"Fri, 14:24\",\n     \"Fri, 19:12\", "
            "\"Sat\",        \"Sat, 04:48\", \"Sat, 09:36\", \"Sat, 14:24\", \"Sat, 19:12\",\n     "
            "\"Sun\"};\nmodel->setPoints(\n    {{0, 27},  {1, 32},  {2, 28},  {3, 34},  {4, 30},  "
            "{5, 36},  {6, 34},  {7, 32},\n     {8, 41},  {9, 39},  {10, 37}, {11, 42}, {12, 46}, "
            "{13, 43}, {14, 40}, {15, 46},\n     {16, 42}, {17, 47}, {18, 52}, {19, 48}, {20, 54}, "
            "{21, 59}, {22, 56}, {23, 61},\n     {24, 57}, {25, 60}, {26, 58}, {27, 64}, {28, 59}, "
            "{29, 66}, {30, 62}},\n    labels);\nchart->setModel(model);\nauto* secondary = new "
            "ChartModel(chart);\nsecondary->setName(\"Secondary\");\nsecondary->setPoints(\n    "
            "{{0, 14},  {1, 18},  {2, 16},  {3, 20},  {4, 17},  {5, 22},  {6, 20},  {7, 18},\n     "
            "{8, 25},  {9, 23},  {10, 22}, {11, 26}, {12, 29}, {13, 27}, {14, 25}, {15, 28},\n     "
            "{16, 26}, {17, 31}, {18, 34}, {19, 30}, {20, 35}, {21, 41}, {22, 38}, {23, 42},\n     "
            "{24, 39}, {25, 43}, {26, 40}, {27, 44}, {28, 41}, {29, 46}, {30, 43}}, "
            "labels);\nchart->addSeries(secondary);\nchart->setValueSuffix(\" "
            "ms\");\nchart->setYRange(0, 80);\n"),
        [](QWidget* parent) {
            auto* chart = new LineChart(parent);
            chart->setObjectName("chartPresentation");
            chart->setMinimumHeight(420);
            chart->setTitle("Response time");
            chart->setSubtitle("Milliseconds · last 7 days");
            auto* model = new ChartModel(chart);
            model->setName("Primary");
            const QStringList labels = {"Mon", "Mon, 04:48", "Mon, 09:36", "Mon, 14:24", "Mon, 19:12", "Tue",
                "Tue, 04:48", "Tue, 09:36", "Tue, 14:24", "Tue, 19:12", "Wed", "Wed, 04:48", "Wed, 09:36", "Wed, 14:24",
                "Wed, 19:12", "Thu", "Thu, 04:48", "Thu, 09:36", "Thu, 14:24", "Thu, 19:12", "Fri", "Fri, 04:48",
                "Fri, 09:36", "Fri, 14:24", "Fri, 19:12", "Sat", "Sat, 04:48", "Sat, 09:36", "Sat, 14:24", "Sat, 19:12",
                "Sun"};
            model->setPoints(
                {{0, 27}, {1, 32}, {2, 28}, {3, 34}, {4, 30}, {5, 36}, {6, 34}, {7, 32}, {8, 41}, {9, 39}, {10, 37},
                    {11, 42}, {12, 46}, {13, 43}, {14, 40}, {15, 46}, {16, 42}, {17, 47}, {18, 52}, {19, 48}, {20, 54},
                    {21, 59}, {22, 56}, {23, 61}, {24, 57}, {25, 60}, {26, 58}, {27, 64}, {28, 59}, {29, 66}, {30, 62}},
                labels);
            chart->setModel(model);
            auto* secondary = new ChartModel(chart);
            secondary->setName("Secondary");
            secondary->setPoints(
                {{0, 14}, {1, 18}, {2, 16}, {3, 20}, {4, 17}, {5, 22}, {6, 20}, {7, 18}, {8, 25}, {9, 23}, {10, 22},
                    {11, 26}, {12, 29}, {13, 27}, {14, 25}, {15, 28}, {16, 26}, {17, 31}, {18, 34}, {19, 30}, {20, 35},
                    {21, 41}, {22, 38}, {23, 42}, {24, 39}, {25, 43}, {26, 40}, {27, 44}, {28, 41}, {29, 46}, {30, 43}},
                labels);
            chart->addSeries(secondary);
            chart->setValueSuffix(" ms");
            chart->setYRange(0, 80);
            return chart;
        },
        true)};
}

QVector<GallerySample> areaChartSamples()
{
    return {makeSample(
        QStringLiteral("area-chart-basic"), QStringLiteral("Active sessions"),
        QStringLiteral("Illustrative data. The model is independent of this chart component."),
        QStringLiteral(
            "auto* chart = new "
            "AreaChart(this);\nchart->setObjectName(\"chartPresentation\");\nchart->"
            "setMinimumHeight(420);\nchart->setTitle(\"Active "
            "sessions\");\nchart->setSubtitle(\"Sessions · last 7 days\");\nauto* model = new "
            "ChartModel(chart);\nmodel->setName(\"Primary\");\nconst QStringList labels = "
            "{\"Mon\",        \"Mon, 04:48\", \"Mon, 09:36\", \"Mon, 14:24\", \"Mon, 19:12\", "
            "\"Tue\",\n     \"Tue, 04:48\", \"Tue, 09:36\", \"Tue, 14:24\", \"Tue, 19:12\", "
            "\"Wed\",        \"Wed, 04:48\",\n     \"Wed, 09:36\", \"Wed, 14:24\", \"Wed, 19:12\", "
            "\"Thu\",        \"Thu, 04:48\", \"Thu, 09:36\",\n     \"Thu, 14:24\", \"Thu, 19:12\", "
            "\"Fri\",        \"Fri, 04:48\", \"Fri, 09:36\", \"Fri, 14:24\",\n     \"Fri, 19:12\", "
            "\"Sat\",        \"Sat, 04:48\", \"Sat, 09:36\", \"Sat, 14:24\", \"Sat, 19:12\",\n     "
            "\"Sun\"};\nmodel->setPoints(\n    {{0, 27},  {1, 32},  {2, 28},  {3, 34},  {4, 30},  "
            "{5, 36},  {6, 34},  {7, 32},\n     {8, 41},  {9, 39},  {10, 37}, {11, 42}, {12, 46}, "
            "{13, 43}, {14, 40}, {15, 46},\n     {16, 42}, {17, 47}, {18, 52}, {19, 48}, {20, 54}, "
            "{21, 59}, {22, 56}, {23, 61},\n     {24, 57}, {25, 60}, {26, 58}, {27, 64}, {28, 59}, "
            "{29, 66}, {30, 62}},\n    labels);\nchart->setModel(model);\nauto* secondary = new "
            "ChartModel(chart);\nsecondary->setName(\"Secondary\");\nsecondary->setPoints(\n    "
            "{{0, 14},  {1, 18},  {2, 16},  {3, 20},  {4, 17},  {5, 22},  {6, 20},  {7, 18},\n     "
            "{8, 25},  {9, 23},  {10, 22}, {11, 26}, {12, 29}, {13, 27}, {14, 25}, {15, 28},\n     "
            "{16, 26}, {17, 31}, {18, 34}, {19, 30}, {20, 35}, {21, 41}, {22, 38}, {23, 42},\n     "
            "{24, 39}, {25, 43}, {26, 40}, {27, 44}, {28, 41}, {29, 46}, {30, 43}}, "
            "labels);\nchart->addSeries(secondary);\n"),
        [](QWidget* parent) {
            auto* chart = new AreaChart(parent);
            chart->setObjectName("chartPresentation");
            chart->setMinimumHeight(420);
            chart->setTitle("Active sessions");
            chart->setSubtitle("Sessions · last 7 days");
            auto* model = new ChartModel(chart);
            model->setName("Primary");
            const QStringList labels = {"Mon", "Mon, 04:48", "Mon, 09:36", "Mon, 14:24", "Mon, 19:12", "Tue",
                "Tue, 04:48", "Tue, 09:36", "Tue, 14:24", "Tue, 19:12", "Wed", "Wed, 04:48", "Wed, 09:36", "Wed, 14:24",
                "Wed, 19:12", "Thu", "Thu, 04:48", "Thu, 09:36", "Thu, 14:24", "Thu, 19:12", "Fri", "Fri, 04:48",
                "Fri, 09:36", "Fri, 14:24", "Fri, 19:12", "Sat", "Sat, 04:48", "Sat, 09:36", "Sat, 14:24", "Sat, 19:12",
                "Sun"};
            model->setPoints(
                {{0, 27}, {1, 32}, {2, 28}, {3, 34}, {4, 30}, {5, 36}, {6, 34}, {7, 32}, {8, 41}, {9, 39}, {10, 37},
                    {11, 42}, {12, 46}, {13, 43}, {14, 40}, {15, 46}, {16, 42}, {17, 47}, {18, 52}, {19, 48}, {20, 54},
                    {21, 59}, {22, 56}, {23, 61}, {24, 57}, {25, 60}, {26, 58}, {27, 64}, {28, 59}, {29, 66}, {30, 62}},
                labels);
            chart->setModel(model);
            auto* secondary = new ChartModel(chart);
            secondary->setName("Secondary");
            secondary->setPoints(
                {{0, 14}, {1, 18}, {2, 16}, {3, 20}, {4, 17}, {5, 22}, {6, 20}, {7, 18}, {8, 25}, {9, 23}, {10, 22},
                    {11, 26}, {12, 29}, {13, 27}, {14, 25}, {15, 28}, {16, 26}, {17, 31}, {18, 34}, {19, 30}, {20, 35},
                    {21, 41}, {22, 38}, {23, 42}, {24, 39}, {25, 43}, {26, 40}, {27, 44}, {28, 41}, {29, 46}, {30, 43}},
                labels);
            chart->addSeries(secondary);
            return chart;
        },
        true)};
}

QVector<GallerySample> barChartSamples()
{
    return {makeSample(
        QStringLiteral("bar-chart-basic"), QStringLiteral("Weekly activity"),
        QStringLiteral("Illustrative data. The model is independent of this chart component."),
        QStringLiteral(
            "auto* chart = new "
            "BarChart(this);\nchart->setObjectName(\"chartPresentation\");\nchart->"
            "setMinimumHeight(420);\nchart->setTitle(\"Weekly "
            "activity\");\nchart->setSubtitle(\"Events · last 7 days\");\nauto* model = new "
            "ChartModel(chart);\nmodel->setName(\"Primary\");\nmodel->setPoints({{0, 32}, {1, 44}, "
            "{2, 38}, {3, 58}, {4, 46}, {5, 66}, {6, 54}}, {\"Mon\", \"Tue\", \"Wed\", \"Thu\", "
            "\"Fri\", \"Sat\", \"Sun\"});\nchart->setModel(model);\nauto* secondary = new "
            "ChartModel(chart);\nsecondary->setName(\"Secondary\");\nsecondary->setPoints({{0, "
            "22}, {1, 32}, {2, 28}, {3, 42}, {4, 34}, {5, 48}, {6, "
            "40}});\nchart->addSeries(secondary);\n"),
        [](QWidget* parent) {
            auto* chart = new BarChart(parent);
            chart->setObjectName("chartPresentation");
            chart->setMinimumHeight(420);
            chart->setTitle("Weekly activity");
            chart->setSubtitle("Events · last 7 days");
            auto* model = new ChartModel(chart);
            model->setName("Primary");
            model->setPoints({{0, 32}, {1, 44}, {2, 38}, {3, 58}, {4, 46}, {5, 66}, {6, 54}},
                {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"});
            chart->setModel(model);
            auto* secondary = new ChartModel(chart);
            secondary->setName("Secondary");
            secondary->setPoints({{0, 22}, {1, 32}, {2, 28}, {3, 42}, {4, 34}, {5, 48}, {6, 40}});
            chart->addSeries(secondary);
            return chart;
        },
        true)};
}

QVector<GallerySample> horizontalBarChartSamples()
{
    return {makeSample(
        QStringLiteral("horizontal-bar-chart-basic"), QStringLiteral("Traffic sources"),
        QStringLiteral("Illustrative data. The model is independent of this chart component."),
        QStringLiteral(
            "auto* chart = new "
            "HorizontalBarChart(this);\nchart->setObjectName(\"chartPresentation\");\nchart->"
            "setMinimumHeight(420);\nchart->setTitle(\"Traffic "
            "sources\");\nchart->setSubtitle(\"Share of sessions\");\nauto* model = new "
            "ChartModel(chart);\nmodel->setName(\"Primary\");\nmodel->setPoints({{0, 48.2}, {1, "
            "26.8}, {2, 16.4}, {3, 8.6}}, {\"Direct\", \"Search\", \"Referral\", "
            "\"Campaign\"});\nchart->setModel(model);\nchart->setYRange(0, "
            "100);\nchart->setValueSuffix(\"%\");\n"),
        [](QWidget* parent) {
            auto* chart = new HorizontalBarChart(parent);
            chart->setObjectName("chartPresentation");
            chart->setMinimumHeight(420);
            chart->setTitle("Traffic sources");
            chart->setSubtitle("Share of sessions");
            auto* model = new ChartModel(chart);
            model->setName("Primary");
            model->setPoints({{0, 48.2}, {1, 26.8}, {2, 16.4}, {3, 8.6}}, {"Direct", "Search", "Referral", "Campaign"});
            chart->setModel(model);
            chart->setYRange(0, 100);
            chart->setValueSuffix("%");
            return chart;
        },
        true)};
}

QVector<GallerySample> pieChartSamples()
{
    return {makeSample(
        QStringLiteral("pie-chart-basic"), QStringLiteral("Traffic sources"),
        QStringLiteral("Illustrative data. The model is independent of this chart component."),
        QStringLiteral(
            "auto* chart = new "
            "PieChart(this);\nchart->setObjectName(\"chartPresentation\");\nchart->"
            "setMinimumHeight(420);\nchart->setTitle(\"Traffic "
            "sources\");\nchart->setSubtitle(\"Share of sessions\");\nauto* model = new "
            "ChartModel(chart);\nmodel->setName(\"Primary\");\nmodel->setPoints({{0, "
            "48.2}, {1, 26.8}, {2, 16.4}, {3, 8.6}}, {\"Direct\", \"Search\", "
            "\"Referral\", \"Campaign\"});\nchart->setModel(model);\n"),
        [](QWidget* parent) {
            auto* chart = new PieChart(parent);
            chart->setObjectName("chartPresentation");
            chart->setMinimumHeight(420);
            chart->setTitle("Traffic sources");
            chart->setSubtitle("Share of sessions");
            auto* model = new ChartModel(chart);
            model->setName("Primary");
            model->setPoints({{0, 48.2}, {1, 26.8}, {2, 16.4}, {3, 8.6}}, {"Direct", "Search", "Referral", "Campaign"});
            chart->setModel(model);
            return chart;
        },
        true)};
}

QVector<GallerySample> donutChartSamples()
{
    return {makeSample(
        QStringLiteral("donut-chart-basic"), QStringLiteral("Traffic sources"),
        QStringLiteral("Illustrative data. The model is independent of this chart component."),
        QStringLiteral(
            "auto* chart = new "
            "DonutChart(this);\nchart->setObjectName(\"chartPresentation\");\nchart->"
            "setMinimumHeight(420);\nchart->setTitle(\"Traffic "
            "sources\");\nchart->setSubtitle(\"Share of sessions\");\nauto* model = new "
            "ChartModel(chart);\nmodel->setName(\"Primary\");\nmodel->setPoints({{0, 48.2}, {1, "
            "26.8}, {2, 16.4}, {3, 8.6}}, {\"Direct\", \"Search\", \"Referral\", "
            "\"Campaign\"});\nchart->setModel(model);\nchart->setCenterText(\"28,640\");\nchart->"
            "setCenterCaption(\"sessions\");\n"),
        [](QWidget* parent) {
            auto* chart = new DonutChart(parent);
            chart->setObjectName("chartPresentation");
            chart->setMinimumHeight(420);
            chart->setTitle("Traffic sources");
            chart->setSubtitle("Share of sessions");
            auto* model = new ChartModel(chart);
            model->setName("Primary");
            model->setPoints({{0, 48.2}, {1, 26.8}, {2, 16.4}, {3, 8.6}}, {"Direct", "Search", "Referral", "Campaign"});
            chart->setModel(model);
            chart->setCenterText("28,640");
            chart->setCenterCaption("sessions");
            return chart;
        },
        true)};
}

QVector<GallerySample> scatterChartSamples()
{
    QFile identitySource(QStringLiteral(":/app/samples/ChartIdentitySample.h"));
    identitySource.open(QIODevice::ReadOnly);
    return {
        makeSample(
            QStringLiteral("scatter-chart-basic"), QStringLiteral("Request distribution"),
            QStringLiteral("Illustrative data. The model is independent of this chart component."),
            QStringLiteral(
                "auto* chart = new "
                "ScatterChart(this);\nchart->setObjectName(\"chartPresentation\");\nchart->"
                "setMinimumHeight(420);\nchart->setXRange(0, 600);\nchart->setYRange(0, "
                "80);\nchart->setTitle(\"Request distribution\");\nchart->setSubtitle(\"Response time "
                "(ms) by payload (KB)\");\nauto* model = new "
                "ChartModel(chart);\nmodel->setName(\"Primary\");\nmodel->setPoints({{0, 22}, {40, "
                "31}, {80, 26}, {120, 42}, {160, 37}, {200, 50}, {240, 45}, {280, 58}, {320, 52}, "
                "{360, 62}, {400, 56}, {440, 68}, {480, 60}, {520, 70}, {560, "
                "64}});\nchart->setModel(model);\nauto* secondary = new "
                "ChartModel(chart);\nsecondary->setName(\"Secondary\");\nsecondary->setPoints({{12, "
                "18}, {52, 26}, {92, 21}, {132, 33}, {172, 29}, {212, 40}, {252, 35}, {292, 45}, {332, "
                "39}, {372, 49}, {412, 43}, {452, 53}, {492, 48}, {532, 58}, {572, "
                "51}});\nchart->addSeries(secondary);\n"),
            [](QWidget* parent) {
                auto* chart = new ScatterChart(parent);
                chart->setObjectName("chartPresentation");
                chart->setMinimumHeight(420);
                chart->setXRange(0, 600);
                chart->setYRange(0, 80);
                chart->setTitle("Request distribution");
                chart->setSubtitle("Response time (ms) by payload (KB)");
                auto* model = new ChartModel(chart);
                model->setName("Primary");
                model->setPoints({{0, 22}, {40, 31}, {80, 26}, {120, 42}, {160, 37}, {200, 50}, {240, 45}, {280, 58},
                    {320, 52}, {360, 62}, {400, 56}, {440, 68}, {480, 60}, {520, 70}, {560, 64}});
                chart->setModel(model);
                auto* secondary = new ChartModel(chart);
                secondary->setName("Secondary");
                secondary->setPoints({{12, 18}, {52, 26}, {92, 21}, {132, 33}, {172, 29}, {212, 40}, {252, 35},
                    {292, 45}, {332, 39}, {372, 49}, {412, 43}, {452, 53}, {492, 48}, {532, 58}, {572, 51}});
                chart->addSeries(secondary);
                return chart;
            },
            true),
        makeSample(
            QStringLiteral("scatter-chart-identity"), QStringLiteral("Track a board across updates"),
            QStringLiteral(
                "Pick a point and reorder the rows. The board keeps its ID. Try an older update to check that the latest revision stays visible."),
            QString::fromUtf8(identitySource.readAll()),
            [](QWidget* parent) { return new ChartIdentitySample(parent); }, true)};
}

QVector<GallerySample> sparklineSamples()
{
    return {makeSample(
        QStringLiteral("sparkline-basic"), QStringLiteral("Recent trend"),
        QStringLiteral("Illustrative data. The model is independent of this chart component."),
        QStringLiteral(
            "auto* chart = new "
            "Sparkline(this);\nchart->setObjectName(\"chartPresentation\");\nchart->setFixedSize("
            "220, 56);\nchart->setAccessibleName(\"Recent trend\");\nauto* model = new "
            "ChartModel(chart);\nmodel->setName(\"Primary\");\nmodel->setPoints({{0, 20}, {1, 26}, "
            "{2, 22}, {3, 32}, {4, 28}, {5, 36}, {6, 33}, {7, 42}, {8, 38}, {9, 47}, {10, 42}, "
            "{11, 50}});\nchart->setModel(model);\n"),
        [](QWidget* parent) {
            auto* chart = new Sparkline(parent);
            chart->setObjectName("chartPresentation");
            chart->setFixedSize(220, 56);
            chart->setAccessibleName("Recent trend");
            auto* model = new ChartModel(chart);
            model->setName("Primary");
            model->setPoints({{0, 20}, {1, 26}, {2, 22}, {3, 32}, {4, 28}, {5, 36}, {6, 33}, {7, 42}, {8, 38}, {9, 47},
                {10, 42}, {11, 50}});
            chart->setModel(model);
            return chart;
        },
        false)};
}

QVector<GallerySample> heatMapChartSamples()
{
    QFile source(QStringLiteral(":/app/samples/HeatMapWorkbenchSample.h"));
    source.open(QIODevice::ReadOnly | QIODevice::Text);
    return {
        makeSample(
            QStringLiteral("heat-map-chart-basic"), QStringLiteral("Discrete thermal grid"),
            QStringLiteral("Illustrative 2D matrix displayed in Cartesian coordinates with a color bar."),
            QStringLiteral(R"cpp(auto* chart = new HeatMapChart(this);
chart->setObjectName("chartPresentation");
chart->setMinimumHeight(420);
chart->setCoordinateMode(HeatMapChart::Cartesian);
chart->setColorScale(HeatMapChart::Thermal);
chart->setXBounds(0.0, 8.0);
chart->setYBounds(0.0, 6.0);
chart->setValueSuffix(" C");
chart->setColorBarTitle("Temp");
chart->setXAxisTitle("Position X (mm)");
chart->setYAxisTitle("Position Y (mm)");
chart->setTitle("Thermal distribution plate");
chart->setSubtitle("8 x 6 discrete sensor readings");

auto* model = new HeatMapModel(chart);
model->setName("Sensor plate");
model->setStdMatrix({
    {22.0, 24.5, 27.0, 31.5, 36.0, 33.5, 28.0, 23.0},
    {25.0, 31.0, 38.0, 46.5, 50.0, 44.0, 34.5, 26.5},
    {29.5, 39.5, 51.0, 58.5, 56.0, 48.5, 37.5, 28.5},
    {28.0, 36.5, 47.0, 53.5, 49.0, 42.0, 33.5, 25.5},
    {24.5, 30.5, 35.5, 39.0, 36.5, 31.5, 26.5, 22.5},
    {21.0, 23.0, 25.5, 27.5, 26.0, 24.0, 22.0, 20.5},
});
chart->setModel(model);)cpp"),
            [](QWidget* parent) {
                auto* chart = new HeatMapChart(parent);
                chart->setObjectName(QStringLiteral("chartPresentation"));
                chart->setMinimumHeight(420);
                chart->setCoordinateMode(HeatMapChart::Cartesian);
                chart->setColorScale(HeatMapChart::Thermal);
                chart->setXBounds(0.0, 8.0);
                chart->setYBounds(0.0, 6.0);
                chart->setValueSuffix(QStringLiteral(" C"));
                chart->setColorBarTitle(QStringLiteral("Temp"));
                chart->setXAxisTitle(QStringLiteral("Position X (mm)"));
                chart->setYAxisTitle(QStringLiteral("Position Y (mm)"));
                chart->setTitle(QStringLiteral("Thermal distribution plate"));
                chart->setSubtitle(QStringLiteral("8 x 6 discrete sensor readings"));

                auto* model = new HeatMapModel(chart);
                model->setName(QStringLiteral("Sensor plate"));
                model->setStdMatrix({
                    {22.0, 24.5, 27.0, 31.5, 36.0, 33.5, 28.0, 23.0},
                    {25.0, 31.0, 38.0, 46.5, 50.0, 44.0, 34.5, 26.5},
                    {29.5, 39.5, 51.0, 58.5, 56.0, 48.5, 37.5, 28.5},
                    {28.0, 36.5, 47.0, 53.5, 49.0, 42.0, 33.5, 25.5},
                    {24.5, 30.5, 35.5, 39.0, 36.5, 31.5, 26.5, 22.5},
                    {21.0, 23.0, 25.5, 27.5, 26.0, 24.0, 22.0, 20.5},
                });
                chart->setModel(model);
                return chart;
            },
            true),
        makeSample(
            QStringLiteral("heat-map-chart-cartesian-grid"), QStringLiteral("Cartesian grid without color bar"),
            QStringLiteral("Hide the color scale when the full plot width should showcase discrete coordinate bounds."),
            QStringLiteral(R"cpp(auto* chart = new HeatMapChart(this);
chart->setObjectName("heatMapCartesianPreview");
chart->setMinimumHeight(380);
chart->setCoordinateMode(HeatMapChart::Cartesian);
chart->setColorScale(HeatMapChart::Viridis);
chart->setColorBarVisible(false);
chart->setGridLinesVisible(true);
chart->setXBounds(0.0, 8.0);
chart->setYBounds(0.0, 6.0);
chart->setXAxisTitle("X Axis");
chart->setYAxisTitle("Y Axis");
chart->setTitle("Discrete Cartesian grid (8 x 6)");

auto* model = new HeatMapModel(chart);
model->setName("Intensity");
model->setStdMatrix({
    {12, 18, 26, 39, 54, 48, 31, 16},
    {20, 35, 52, 74, 83, 66, 44, 24},
    {32, 58, 86, 98, 92, 77, 51, 29},
    {28, 49, 76, 88, 79, 64, 42, 22},
    {19, 34, 48, 57, 51, 38, 25, 14},
    {10, 15, 22, 27, 24, 19, 13, 8},
});
chart->setModel(model);)cpp"),
            [](QWidget* parent) {
                auto* chart = new HeatMapChart(parent);
                chart->setObjectName(QStringLiteral("heatMapCartesianPreview"));
                chart->setMinimumHeight(380);
                chart->setCoordinateMode(HeatMapChart::Cartesian);
                chart->setColorScale(HeatMapChart::Viridis);
                chart->setColorBarVisible(false);
                chart->setGridLinesVisible(true);
                chart->setXBounds(0.0, 8.0);
                chart->setYBounds(0.0, 6.0);
                chart->setXAxisTitle(QStringLiteral("X Axis"));
                chart->setYAxisTitle(QStringLiteral("Y Axis"));
                chart->setTitle(QStringLiteral("Discrete Cartesian grid (8 x 6)"));

                auto* model = new HeatMapModel(chart);
                model->setName(QStringLiteral("Intensity"));
                model->setDataSnapshot(HeatMapWorkbenchSample::referenceData());
                chart->setModel(model);
                return chart;
            },
            true),
        makeSample(
            QStringLiteral("heat-map-chart-matrix-padded"),
            QStringLiteral("Labeled matrix with cell padding and values"),
            QStringLiteral(
                "Matrix mode anchors row 0 at the top, supports NaN cutouts, cell padding, and inline numbers."),
            QStringLiteral(R"cpp(auto* chart = new HeatMapChart(this);
chart->setObjectName("heatMapMatrixPreview");
chart->setMinimumHeight(400);
auto option = chart->option();
option.coordinateMode = HeatMapChart::Matrix;
option.colorScale = HeatMapChart::CoolWarm;
option.autoValueRange = false;
option.minimumValue = -12;
option.maximumValue = 12;
option.cellValuesVisible = true;
option.colorBarTitle = "Delta";
option.title = "Channel deviation matrix";
chart->setOption(option);
chart->setCellPadding(QSizeF(5.0, 5.0));

const double gap = std::numeric_limits<double>::quiet_NaN();
auto* model = new HeatMapModel(chart);
model->setName("Deviation");
model->setStdMatrix(
    {
        {-10.5, -6.2, -1.8, 2.4, 7.1, 11.4, 8.2, 3.0},
        {-8.1, -3.5, 0.4, 5.8, 10.2, 9.6, 4.1, -1.2},
        {-4.0, 1.2, gap, 11.9, 8.4, 3.3, -2.5, -6.8},
        {0.8, 4.7, 9.1, 6.2, 1.5, -4.4, -8.9, -11.2},
        {3.6, 7.8, 4.9, -0.6, gap, -9.8, -6.3, -2.1},
        {6.0, 2.5, -2.2, -7.4, -11.0, -5.2, -1.0, 4.8},
    },
    {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat"},
    {"Ch1", "Ch2", "Ch3", "Ch4", "Ch5", "Ch6", "Ch7", "Ch8"});
chart->setModel(model);)cpp"),
            [](QWidget* parent) {
                auto* chart = new HeatMapChart(parent);
                chart->setObjectName(QStringLiteral("heatMapMatrixPreview"));
                chart->setMinimumHeight(400);
                auto option = chart->option();
                option.coordinateMode = HeatMapChart::Matrix;
                option.colorScale = HeatMapChart::CoolWarm;
                option.autoValueRange = false;
                option.minimumValue = -12;
                option.maximumValue = 12;
                option.cellValuesVisible = true;
                option.colorBarTitle = "Delta";
                option.title = "Channel deviation matrix";
                chart->setOption(option);
                chart->setCellPadding(QSizeF(5.0, 5.0));

                const double gap = std::numeric_limits<double>::quiet_NaN();
                auto* model = new HeatMapModel(chart);
                model->setName(QStringLiteral("Deviation"));
                model->setStdMatrix(
                    {
                        {-10.5, -6.2, -1.8, 2.4, 7.1, 11.4, 8.2, 3.0},
                        {-8.1, -3.5, 0.4, 5.8, 10.2, 9.6, 4.1, -1.2},
                        {-4.0, 1.2, gap, 11.9, 8.4, 3.3, -2.5, -6.8},
                        {0.8, 4.7, 9.1, 6.2, 1.5, -4.4, -8.9, -11.2},
                        {3.6, 7.8, 4.9, -0.6, gap, -9.8, -6.3, -2.1},
                        {6.0, 2.5, -2.2, -7.4, -11.0, -5.2, -1.0, 4.8},
                    },
                    {QStringLiteral("Mon"), QStringLiteral("Tue"), QStringLiteral("Wed"), QStringLiteral("Thu"),
                        QStringLiteral("Fri"), QStringLiteral("Sat")},
                    {QStringLiteral("Ch1"), QStringLiteral("Ch2"), QStringLiteral("Ch3"), QStringLiteral("Ch4"),
                        QStringLiteral("Ch5"), QStringLiteral("Ch6"), QStringLiteral("Ch7"), QStringLiteral("Ch8")});
                chart->setModel(model);
                return chart;
            },
            true),
        makeSample(
            QStringLiteral("heat-map-chart-interactive"),
            QStringLiteral("Dynamic sizing, scales, and million-cell workbench"),
            QStringLiteral("Resize up to 1,000 x 1,000 cells on demand, toggle coordinate mode or color bar, "
                           "Ctrl+Wheel zoom, and copy image or CSV."),
            QString::fromUtf8(source.readAll()), [](QWidget* parent) { return new HeatMapWorkbenchSample(parent); },
            true),
        [] {
            QFile file(QStringLiteral(":/app/samples/HeatMapInspectorSample.h"));
            file.open(QIODevice::ReadOnly | QIODevice::Text);
            auto inspector = makeSample(
                QStringLiteral("heat-map-chart-inspector"), QStringLiteral("Find hot cells and inspect profiles"),
                QStringLiteral(
                    "Filter original readings from 70 to 100 C. Choose a match to zoom to 17 x 17 cells. "
                    "Contours and relief show block means on a 40 x 40 grid. Profiles use the full matrix."),
                QString::fromUtf8(file.readAll()), [](QWidget* parent) { return new HeatMapInspectorSample(parent); },
                true);
            inspector.usageSnippet = QStringLiteral(
                "// Keep the row profile until a new row or matrix is selected.\n"
                "connect(chart, &HeatMapChart::currentCellChanged, this,\n"
                "    [model, series, line, last = -1](int row, int column) mutable {\n"
                "        if (row < 0) { last = -1; return; }\n"
                "        if (row != last) {\n"
                "            QVector<QPointF> points(model->columnCount());\n"
                "            for (int i = 0; i < points.size(); ++i)\n"
                "                points[i] = QPointF(i, model->valueAt(row, i));\n"
                "            series->setPoints(points);\n"
                "            last = row;\n"
                "        }\n"
                "        line->setCurrentPoint(0, column);\n"
                "    });\n"
                "connect(chart, &HeatMapChart::cellActivated, this, [line](int, int column) {\n"
                "        if (line->currentRow() != column) line->setCurrentPoint(0, column);\n"
                "    });");
            inspector.sourceFiles = {{QStringLiteral("HeatMapInspectorSample.h"), QStringLiteral("cpp"),
                inspector.codeSnippet, inspector.usageSnippet}};
            return inspector;
        }(),
    };
}
QVector<GallerySample> chartViewSamples()
{
    return {
        makeSample(
            QStringLiteral("chart-view-export"), QStringLiteral("Copy the chart or its data"),
            QStringLiteral("Images omit the cursor and focus ring. CSV contains original model rows, including gaps."),
            QStringLiteral(R"(auto* panel = new QWidget(this);
auto* layout = new QVBoxLayout(panel);
auto* chart = new ChartView(panel);
chart->setObjectName("chartExportPreview");
chart->setMinimumHeight(320);
chart->setTitle("Response time");
auto* model = new ChartModel(panel);
model->setName("Primary");
model->setPoints({{0, 18}, {1, 32}, {2, 24}, {3, 48}});
chart->setModel(model);
auto* copy = new Button("Copy image", panel);
copy->setObjectName("chartCopyImageButton");
auto* data = new Button("Copy data", panel);
data->setObjectName("chartCopyDataButton");
const auto feedback = [panel](const QString& message, bool ok) {
    Toast::showOrUpdateToast(panel, "gallery.action-feedback", message,
        ok ? Toast::Success : Toast::Warning, ok ? 2200 : 4500,
        Toast::Top, QMargins(16, 50, 16, 16));
};
QObject::connect(copy, &Button::clicked, chart, [chart] { chart->copyImage(2); });
QObject::connect(data, &Button::clicked, chart, [chart] { chart->copyData(); });
QObject::connect(chart, &ChartView::imageCopied, panel, [feedback](bool ok) {
    feedback(ok ? "Image copied" : "Could not copy image. Try again.", ok);
});
QObject::connect(chart, &ChartView::dataCopied, panel, [feedback](bool ok) {
    feedback(ok ? "Data copied" : "Could not copy data. Try again.", ok);
});
layout->addWidget(chart);
auto* actions = new QHBoxLayout;
actions->addWidget(copy);
actions->addWidget(data);
actions->addStretch();
layout->addLayout(actions);)"),
            [](QWidget* parent) {
                auto* panel = new QWidget(parent);
                auto* layout = new QVBoxLayout(panel);
                auto* chart = new ChartView(panel);
                chart->setObjectName("chartExportPreview");
                chart->setMinimumHeight(320);
                chart->setTitle("Response time");
                auto* model = new ChartModel(panel);
                model->setName("Primary");
                model->setPoints({{0, 18}, {1, 32}, {2, 24}, {3, 48}});
                chart->setModel(model);
                auto* copy = new Button("Copy image", panel);
                copy->setObjectName("chartCopyImageButton");
                auto* data = new Button("Copy data", panel);
                data->setObjectName("chartCopyDataButton");
                const auto feedback = [panel](const QString& message, bool ok) {
                    Toast::showOrUpdateToast(panel, "gallery.action-feedback", message,
                        ok ? Toast::Success : Toast::Warning, ok ? 2200 : 4500, Toast::Top, QMargins(16, 50, 16, 16));
                };
                QObject::connect(copy, &Button::clicked, chart, [chart] { chart->copyImage(2); });
                QObject::connect(data, &Button::clicked, chart, [chart] { chart->copyData(); });
                QObject::connect(chart, &ChartView::imageCopied, panel, [feedback](bool ok) {
                    feedback(ok ? "Image copied" : "Could not copy image. Try again.", ok);
                });
                QObject::connect(chart, &ChartView::dataCopied, panel, [feedback](bool ok) {
                    feedback(ok ? "Data copied" : "Could not copy data. Try again.", ok);
                });
                layout->addWidget(chart);
                auto* actions = new QHBoxLayout;
                actions->addWidget(copy);
                actions->addWidget(data);
                actions->addStretch();
                layout->addLayout(actions);
                return panel;
            },
            true),
        makeSample(
            QStringLiteral("chart-view-basic"), QStringLiteral("Compare two series"),
            QStringLiteral("Illustrative values. Each caller-owned model is shared independently "
                           "of its chart view."),
            QStringLiteral(
                "auto* chart = new ChartView(this);\n"
                "chart->setMinimumHeight(420);\n"
                "chart->setTitle(\"Sample response times\");\n"
                "auto* primary = new ChartModel(this);\n"
                "primary->setName(\"Primary\");\n"
                "primary->setPoints({{0, 18}, {1, 32}, {2, 24}, {3, 48}, {4, 36}, {5, "
                "54}, {6, 42}});\n"
                "auto* secondary = new ChartModel(this);\n"
                "secondary->setName(\"Secondary\");\n"
                "secondary->setPoints({{0, 12}, {1, 20}, {2, 18}, {3, 32}, {4, 28}, {5, "
                "38}, {6, 30}});\n"
                "chart->setModel(primary);\n"
                "chart->addSeries(secondary);\n"),
            [](QWidget* parent) {
                auto* chart = new ChartView(parent);
                chart->setMinimumHeight(420);
                chart->setTitle(QStringLiteral("Sample response times"));
                auto* primary = new ChartModel(chart);
                primary->setName(QStringLiteral("Primary"));
                primary->setPoints({{0, 18}, {1, 32}, {2, 24}, {3, 48}, {4, 36}, {5, 54}, {6, 42}});
                auto* secondary = new ChartModel(chart);
                secondary->setName(QStringLiteral("Secondary"));
                secondary->setPoints({{0, 12}, {1, 20}, {2, 18}, {3, 32}, {4, 28}, {5, 38}, {6, 30}});
                chart->setModel(primary);
                chart->addSeries(secondary);
                return chart;
            },
            true),
        makeSample(
            QStringLiteral("chart-view-types"), QStringLiteral("Chart presentations"),
            QStringLiteral("Append samples and switch chart types without replacing the model. "
                           "Use the arrow keys to inspect each reading."),
            QStringLiteral(R"cpp(auto* panel = new QWidget(this);
auto* layout = new QVBoxLayout(panel);
layout->setContentsMargins(0, 0, 0, 0);
layout->setSpacing(12);
auto* model = new ChartModel(panel);
model->setName("Latency (UTC)");
model->setMaximumPoints(60);
const double start = 1704067200000.0;
model->setPoints({{start, 18}, {start + 1000, 32}, {start + 2000, 24}, {start + 3000, 48},
    {start + 4000, 36}, {start + 5000, 54}, {start + 6000, 42}});
auto* chart = new ChartView(panel);
chart->setObjectName("chartPresentation");
chart->setModel(model);
chart->setMinimumHeight(420);
auto* type = new ComboBox(panel);
type->setObjectName("chartType");
type->setAccessibleName("Chart presentation");
type->addItems({"Line", "Area", "Bar", "Horizontal bar", "Pie", "Donut", "Scatter", "Sparkline"});
type->setCurrentIndex(int(ChartView::Bar));
auto* readout = new CheckBox("Show readout", panel);
readout->setObjectName("chartReadoutToggle");
readout->setChecked(true);
auto apply = [chart, type, readout] {
    auto option = chart->option();
    option.type = static_cast<ChartView::ChartType>(type->currentIndex());
    option.xAxisFormat = ChartView::UtcMilliseconds;
    option.valueSuffix = " ms";
    option.readoutEnabled = readout->isChecked();
    chart->setOption(option);
};
apply();
QObject::connect(type, qOverload<int>(&ComboBox::currentIndexChanged), chart, apply);
QObject::connect(readout, &CheckBox::toggled, chart, apply);
auto* append = new Button("Append sample batch", panel);
append->setObjectName("chartAppendBatch");
QObject::connect(append, &Button::clicked, model, [model] {
    const double x = model->maximumX();
    model->appendPoints({{x + 1000, 30}, {x + 2000, 58}, {x + 3000, 40}});
});
auto* actions = new QHBoxLayout;
actions->addWidget(append);
actions->addWidget(readout);
actions->addStretch();
layout->addWidget(type);
layout->addWidget(chart);
layout->addLayout(actions);
)cpp"),
            [](QWidget* parent) {
                auto* panel = new QWidget(parent);
                auto* layout = new QVBoxLayout(panel);
                layout->setContentsMargins(0, 0, 0, 0);
                layout->setSpacing(12);
                auto* model = new ChartModel(panel);
                model->setName("Latency (UTC)");
                model->setMaximumPoints(60);
                const double start = 1704067200000.0;
                model->setPoints({{start, 18}, {start + 1000, 32}, {start + 2000, 24}, {start + 3000, 48},
                    {start + 4000, 36}, {start + 5000, 54}, {start + 6000, 42}});
                auto* chart = new ChartView(panel);
                chart->setObjectName("chartPresentation");
                chart->setModel(model);
                chart->setMinimumHeight(420);
                auto* type = new basicinput::ComboBox(panel);
                type->setObjectName("chartType");
                type->setAccessibleName("Chart presentation");
                type->addItems({"Line", "Area", "Bar", "Horizontal bar", "Pie", "Donut", "Scatter", "Sparkline"});
                type->setCurrentIndex(int(ChartView::Bar));
                auto* readout = new basicinput::CheckBox("Show readout", panel);
                readout->setObjectName("chartReadoutToggle");
                readout->setChecked(true);
                auto apply = [chart, type, readout] {
                    auto option = chart->option();
                    option.type = static_cast<ChartView::ChartType>(type->currentIndex());
                    option.xAxisFormat = ChartView::UtcMilliseconds;
                    option.valueSuffix = " ms";
                    option.readoutEnabled = readout->isChecked();
                    chart->setOption(option);
                };
                apply();
                QObject::connect(type, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), chart, apply);
                QObject::connect(readout, &basicinput::CheckBox::toggled, chart, apply);
                auto* append = new basicinput::Button("Append sample batch", panel);
                append->setObjectName("chartAppendBatch");
                QObject::connect(append, &basicinput::Button::clicked, model, [model] {
                    const double x = model->maximumX();
                    model->appendPoints({{x + 1000, 30}, {x + 2000, 58}, {x + 3000, 40}});
                });
                auto* actions = new QHBoxLayout;
                actions->addWidget(append);
                actions->addWidget(readout);
                actions->addStretch();
                layout->addWidget(type);
                layout->addWidget(chart);
                layout->addLayout(actions);
                return panel;
            },
            true),
        makeSample(
            QStringLiteral("chart-view-shared-model"), QStringLiteral("One model, two views"),
            QStringLiteral("Append a batch once. Both the detailed chart and the compact trend "
                           "update from the same model."),
            QStringLiteral(
                "auto* panel = new QWidget(this);\n"
                "auto* layout = new QVBoxLayout(panel);\n"
                "layout->setContentsMargins(0, 0, 0, 0);\n"
                "auto* model = new ChartModel(panel);\n"
                "model->setName(\"Sample signal\");\n"
                "model->setPoints({{0, 18}, {1, 32}, {2, 24}, {3, 48}, {4, 36}, {5, "
                "54}, {6, 42}});\n"
                "auto* detail = new ChartView(panel);\n"
                "detail->setChartType(ChartView::Area);\n"
                "detail->setModel(model);\n"
                "detail->setMinimumHeight(420);\n"
                "auto* trend = new Sparkline(panel);\n"
                "trend->setModel(model);\n"
                "trend->setFixedSize(220, 52);\n"
                "auto* append = new Button(\"Append sample batch\", panel);\n"
                "QObject::connect(append, &Button::clicked, model, [model] {\n"
                "    const double x = model->maximumX();\n"
                "    model->appendPoints({{x + 1, 30}, {x + 2, 58}, {x + 3, 40}});\n"
                "});\n"
                "layout->addWidget(detail);\n"
                "layout->addWidget(trend);\n"
                "layout->addWidget(append, 0, Qt::AlignLeft);\n"),
            [](QWidget* parent) {
                auto* panel = new QWidget(parent);
                auto* layout = new QVBoxLayout(panel);
                layout->setContentsMargins(0, 0, 0, 0);
                layout->setSpacing(12);
                auto* model = new ChartModel(panel);
                model->setName(QStringLiteral("Sample signal"));
                model->setPoints({{0, 18}, {1, 32}, {2, 24}, {3, 48}, {4, 36}, {5, 54}, {6, 42}});
                auto* detail = new ChartView(panel);
                detail->setChartType(ChartView::Area);
                detail->setModel(model);
                detail->setMinimumHeight(420);
                auto* trend = new Sparkline(panel);
                trend->setModel(model);
                trend->setFixedSize(220, 52);
                auto* append = new basicinput::Button(QStringLiteral("Append sample batch"), panel);
                QObject::connect(append, &basicinput::Button::clicked, model, [model] {
                    const double x = model->maximumX();
                    model->appendPoints({{x + 1, 30}, {x + 2, 58}, {x + 3, 40}});
                });
                layout->addWidget(detail);
                layout->addWidget(trend);
                layout->addWidget(append, 0, Qt::AlignLeft);
                return panel;
            },
            true),
        [] {
            QFile linkedSource(QStringLiteral(":/app/samples/LinkedAnalyticsWorkbenchSample.h"));
            linkedSource.open(QIODevice::ReadOnly);
            auto linked = makeSample(
                QStringLiteral("chart-view-linked-analysis"), QStringLiteral("Linked telemetry analysis workbench"),
                QStringLiteral(
                    "Filter regions and click any grid row or chart point to synchronize latency, throughput, and details."),
                QString::fromUtf8(linkedSource.readAll()),
                [](QWidget* parent) { return new LinkedAnalyticsWorkbenchSample(parent); }, true);
            linked.usageSnippet = QStringLiteral(
                "// Filter rows and keep ChartModel series and DataGrid selection synchronized.\n"
                "connect(grid->selectionModel(), &QItemSelectionModel::currentRowChanged, this,\n"
                "    [this](const QModelIndex& current, const QModelIndex&) {\n"
                "        const int row = current.isValid() ? current.row() : -1;\n"
                "        latencyChart->setCurrentPoint(0, row);\n"
                "        throughputChart->setCurrentPoint(0, row);\n"
                "    });\n"
                "connect(latencyChart, &fluent::charts::ChartView::currentPointChanged, this,\n"
                "    [this](int, int row) { syncSelectedRow(row); });");
            linked.sourceFiles = {{QStringLiteral("LinkedAnalyticsWorkbenchSample.h"), QStringLiteral("cpp"),
                linked.codeSnippet, linked.usageSnippet}};
            return linked;
        }()};
}
} // namespace
QVector<GallerySample> chartsSamples(const QString& routeId)
{
    if (routeId == QStringLiteral("chart-view"))
        return chartViewSamples();
    if (routeId == QStringLiteral("line-chart"))
        return lineChartSamples();
    if (routeId == QStringLiteral("area-chart"))
        return areaChartSamples();
    if (routeId == QStringLiteral("bar-chart"))
        return barChartSamples();
    if (routeId == QStringLiteral("horizontal-bar-chart"))
        return horizontalBarChartSamples();
    if (routeId == QStringLiteral("pie-chart"))
        return pieChartSamples();
    if (routeId == QStringLiteral("donut-chart"))
        return donutChartSamples();
    if (routeId == QStringLiteral("scatter-chart"))
        return scatterChartSamples();
    if (routeId == QStringLiteral("sparkline"))
        return sparklineSamples();
    if (routeId == QStringLiteral("heat-map-chart"))
        return heatMapChartSamples();
    return {};
}
} // namespace fluent::gallery
