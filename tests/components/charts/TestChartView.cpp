#include <QClipboard>
#include <QThread>
#include <gtest/gtest.h>
#include <utility>
#include <QAccessible>
#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>
#include <FluentQt/BasicInput.h>
#include <FluentQt/Charts.h>
#include <FluentQt/DialogsFlyouts.h>
#include <FluentQt/TextFields.h>
#include "QtTestEnvironment.h"

using namespace fluent::charts;

namespace {
class CountingModel : public ChartModel {
public:
    mutable int queries = 0, reads = 0, first = -1, last = -1;
    QPointF pointAt(int row) const override
    {
        ++reads;
        return ChartModel::pointAt(row);
    }
    QVector<int> sampledRows(int begin, int end, int budget) const override
    {
        ++queries;
        first = begin;
        last = end;
        return ChartModel::sampledRows(begin, end, budget);
    }
};
QVector<QPointF> wave(int count)
{
    QVector<QPointF> points;
    points.reserve(count);
    for (int i = 0; i < count; ++i)
        points.append({double(i), 50 + 20 * std::sin(i * 0.02)});
    return points;
}
void movePointer(QWidget& target, const QPoint& position)
{
    QMouseEvent event(QEvent::MouseMove, position, target.mapToGlobal(position), Qt::NoButton, Qt::NoButton,
        Qt::NoModifier);
    QApplication::sendEvent(&target, &event);
}
} // namespace

TEST(ChartViewTest, Contract_OptionCommitsOnceAndKeepsLiveSeriesSelectionAndViewport)
{
    ChartModel first, second;
    ASSERT_TRUE(first.setPoints({{0, 1}, {1000, 2}, {2000, 3}}));
    ASSERT_TRUE(second.setPoints({{0, 5}, {1000, 6}, {2000, 7}}));
    ChartView chart;
    ASSERT_TRUE(chart.addSeries(&first));
    ASSERT_TRUE(chart.addSeries(&second));
    chart.setXRange(0, 2000);
    chart.setCurrentPoint(1, 1);
    chart.exportImage();
    const auto builds = chart.projectionBuildCount();
    QSignalSpy changes(&chart, &ChartView::optionChanged);
    QSignalSpy ranges(&chart, &ChartView::yRangeChanged);
    QSignalSpy bindings(&chart, &ChartView::modelChanged);
    QSignalSpy cursor(&chart, &ChartView::currentPointChanged);
    auto next = chart.option();
    next.type = ChartView::Bar;
    next.xAxisFormat = ChartView::UtcMilliseconds;
    next.title = QStringLiteral("Latency");
    next.valueSuffix = QStringLiteral(" ms");
    next.legendVisible = false;
    next.autoYRange = false;
    next.minimumY = 0;
    next.maximumY = 10;
    EXPECT_TRUE(chart.title().isEmpty());
    int typeSignals = 0;
    QObject::connect(&chart, &ChartView::chartTypeChanged, &chart, [&](ChartView::ChartType) {
        ++typeSignals;
        EXPECT_EQ(chart.title(), next.title);
        EXPECT_FALSE(chart.isLegendVisible());
        EXPECT_EQ(chart.maximumY(), 10);
        EXPECT_TRUE(chart.currentPointText().contains("1970-01-01T00:00:01.000Z"));
    });
    ASSERT_TRUE(chart.setOption(next));
    EXPECT_TRUE(chart.setOption(next));
    EXPECT_EQ(changes.count(), 1);
    EXPECT_EQ(typeSignals, 1);
    EXPECT_EQ(ranges.count(), 1);
    EXPECT_EQ(bindings.count(), 0);
    EXPECT_EQ(cursor.count(), 0);
    EXPECT_EQ(chart.seriesModel(1), &second);
    EXPECT_EQ(chart.currentSeries(), 1);
    EXPECT_EQ(chart.currentRow(), 1);
    EXPECT_FALSE(chart.isAutoRange());
    EXPECT_EQ(chart.maximumX(), 2000);
    EXPECT_TRUE(chart.currentPointText().endsWith("6 ms"));
    EXPECT_TRUE(chart.exportCsv().contains(",1000,6,"));
    EXPECT_FALSE(chart.exportImage().isNull());
    EXPECT_EQ(chart.projectionBuildCount(), builds + 1);
    ASSERT_TRUE(second.appendPoints({{3000, 8}}));
    EXPECT_EQ(chart.exportCsv().count('\n'), 8);
    chart.resetYRange();
    EXPECT_TRUE(chart.option().autoYRange);
    chart.setSubtitle("Live");
    EXPECT_EQ(chart.option().subtitle, "Live");
}

TEST(ChartViewTest, Contract_UtcAxisHandlesSingleSampleLabelsAndOutOfCalendarValues)
{
    constexpr double epoch = 1704067200123.0;
    ChartModel model;
    ASSERT_TRUE(model.setPoints({{epoch, 5}}));
    ChartView chart;
    chart.resize(340, 280);
    chart.setModel(&model);
    chart.setCurrentPoint(0, 0);
    auto option = chart.option();
    option.xAxisFormat = ChartView::UtcMilliseconds;
    ASSERT_TRUE(chart.setOption(option));
    EXPECT_EQ(chart.maximumX() - chart.minimumX(), 1000);
    EXPECT_TRUE(chart.currentPointText().contains("2024-01-01T00:00:00.123Z"));
    EXPECT_FALSE(chart.exportImage().isNull());
    ASSERT_TRUE(model.setPoints({{0, 5}, {1000, 3}}, {"Zero", "One"}));
    chart.setCurrentPoint(0, 1);
    EXPECT_TRUE(chart.currentPointText().contains("One: 3"));
    ASSERT_TRUE(model.setPoints({{1e30, 5}}));
    chart.setCurrentPoint(0, 0);
    EXPECT_TRUE(chart.currentPointText().contains(chart.locale().toString(1e30, 'g', 5)));
    EXPECT_FALSE(chart.exportImage().isNull());
}

TEST(ChartViewTest, Contract_FractionalUtcWindowKeepsDistinctAxisTicks)
{
    constexpr double epoch = 1704067200123.0;
    ChartModel model;
    ASSERT_TRUE(model.setPoints({{epoch, 0}, {epoch + 2, 2}}));
    LineChart chart;
    chart.resize(720, 300);
    chart.setModel(&model);
    auto option = chart.option();
    option.xAxisFormat = ChartView::UtcMilliseconds;
    ASSERT_TRUE(chart.applyOption(option).success);
    chart.setXRange(epoch + .125, epoch + .375);
    const auto first = chart.exportImage();
    const auto top = qRound(chart.plotRect().bottom()) + 10;
    const QRect ticks(0, top, chart.width(), 20);
    ASSERT_TRUE(first.rect().contains(ticks));
    chart.setXRange(epoch + .625, epoch + .875);
    const auto second = chart.exportImage();
    EXPECT_NE(first.copy(ticks), second.copy(ticks));
}

TEST(ChartViewTest, Contract_EndpointMarkersStayWholeWithReadoutDisabled)
{
    ChartModel model;
    ASSERT_TRUE(model.setPoints({{0, 5}, {1000, 5}}));
    ChartView chart;
    chart.resize(420, 280);
    chart.setModel(&model);
    chart.setYRange(0, 10);
    auto next = chart.option();
    next.readoutEnabled = false;
    next.xAxisFormat = ChartView::UtcMilliseconds;
    ASSERT_TRUE(chart.setOption(next));
    const auto base = chart.grab().toImage();
    const auto plot = chart.plotRect();
    for (int row : {0, 1}) {
        chart.setCurrentPoint(0, row);
        const auto selected = chart.grab().toImage();
        const QPointF outside(row == 0 ? plot.left() - 2 : plot.right() + 2, plot.center().y());
        const auto pixel = (outside * selected.devicePixelRatio()).toPoint();
        ASSERT_TRUE(selected.rect().contains(pixel));
        EXPECT_NE(selected.pixelColor(pixel), base.pixelColor(pixel));
    }
}

TEST(ChartViewTest, Contract_OptionRejectsInvalidFieldsAndSkipsStaleNotifications)
{
    ChartView chart;
    QSignalSpy changes(&chart, &ChartView::optionChanged);
    QSignalSpy titles(&chart, &ChartView::titleChanged);
    auto next = chart.option();
    next.title = "Discarded";
    next.type = ChartView::Bar;
    next.autoYRange = false;
    next.minimumY = std::numeric_limits<double>::quiet_NaN();
    EXPECT_FALSE(chart.setOption(next));
    EXPECT_TRUE(chart.optionError(next).contains("minimumY"));
    next.minimumY = next.maximumY;
    EXPECT_FALSE(chart.setOption(next));
    next.autoYRange = true;
    next.seriesColors = {QColor()};
    EXPECT_FALSE(chart.setOption(next));
    EXPECT_EQ(chart.chartType(), ChartView::Line);
    EXPECT_TRUE(chart.title().isEmpty());
    EXPECT_EQ(changes.count(), 0);
    next.seriesColors.clear();
    QObject::connect(&chart, &ChartView::chartTypeChanged, &chart, [&] { chart.setTitle("Final"); });
    ASSERT_TRUE(chart.setOption(next));
    ASSERT_EQ(titles.count(), 1);
    EXPECT_EQ(titles.first().first().toString(), "Final");
    EXPECT_EQ(changes.count(), 1);

    QPointer<ChartView> temporary = new ChartView;
    QObject::connect(temporary.data(), &ChartView::chartTypeChanged, [&] { delete temporary.data(); });
    EXPECT_TRUE(temporary->setOption(next));
    EXPECT_TRUE(temporary.isNull());
}

TEST(ChartViewTest, Contract_StyleAndReadoutOptionsReuseProjectionAndPreserveAccessibleValues)
{
    CountingModel model;
    ASSERT_TRUE(model.setPoints({{0, 1}, {1000, 3}, {2000, 2}}, {"First", "Peak", "Last"}));
    AreaChart chart;
    chart.setModel(&model);
    chart.resize(560, 360);
    chart.show();
    chart.grab();
    chart.setCurrentPoint(0, 1);
    auto* readout = chart.findChild<fluent::dialogs_flyouts::Popup*>();
    ASSERT_NE(readout, nullptr);
    ASSERT_TRUE(readout->isOpen());
    const auto image = chart.exportImage();
    const auto builds = chart.projectionBuildCount();
    const auto queries = model.queries;
    auto option = chart.option();
    option.seriesColors = {QColor("#b32522")};
    option.readoutEnabled = false;
    option.valueSuffix = " ms";
    ASSERT_TRUE(chart.setOption(option));
    EXPECT_FALSE(readout->isOpen());
    EXPECT_NE(chart.exportImage(), image);
    option.gridLinesVisible = false;
    ASSERT_TRUE(chart.setOption(option));
    EXPECT_EQ(chart.projectionBuildCount(), builds);
    EXPECT_EQ(model.queries, queries);
    EXPECT_EQ(chart.currentRow(), 1);
    auto* accessible = QAccessible::queryAccessibleInterface(&chart);
    ASSERT_NE(accessible, nullptr);
    EXPECT_TRUE(accessible->text(QAccessible::Value).contains("Peak: 3 ms"));
    QTest::keyClick(&chart, Qt::Key_Right);
    EXPECT_EQ(chart.currentRow(), 2);
    EXPECT_FALSE(readout->isOpen());
    option.readoutEnabled = true;
    ASSERT_TRUE(chart.setOption(option));
    QTest::keyClick(&chart, Qt::Key_Left);
    EXPECT_TRUE(readout->isOpen());
}

TEST(ChartViewTest, Contract_StableIdsFollowResetSlidingAndSeriesRemoval)
{
    ChartModel primary, boards;
    boards.setMaximumPoints(3);
    ASSERT_TRUE(boards.setSamples({{4, 5}, {3, 2}, {1, 7}}, ChartData::InputOrder, {"A", "B", "C"}));
    ChartView view;
    ASSERT_TRUE(view.addSeries(&primary));
    ASSERT_TRUE(view.addSeries(&boards));
    ASSERT_TRUE(view.setSeriesId(0, "reference"));
    ASSERT_FALSE(view.setSeriesId(1, "reference"));
    ASSERT_TRUE(view.setSeriesId(1, "boards"));
    EXPECT_EQ(view.seriesIndex("boards"), 1);
    EXPECT_EQ(view.seriesIndex(""), -1);
    QSignalSpy ids(&view, &ChartView::currentPointIdChanged);
    ASSERT_TRUE(view.setCurrentPointById("boards", "B"));
    EXPECT_FALSE(view.setCurrentPointById("boards", "missing"));
    EXPECT_FALSE(view.setCurrentPointById("other", "B"));
    ASSERT_EQ(view.currentRow(), 1);
    ASSERT_TRUE(boards.appendSamples({{2, 15}}, {"D"}));
    EXPECT_EQ(view.currentRow(), 0);
    ASSERT_TRUE(boards.setSamples({{2, 3}, {3, 6}, {7, 12}}, ChartData::InputOrder, {"C", "D", "B"}));
    EXPECT_EQ(view.currentRow(), 2);
    EXPECT_EQ(view.currentDataId(), "B");
    EXPECT_EQ(view.currentPointText(), "7: 12");
    EXPECT_TRUE(view.removeSeries(&primary));
    EXPECT_EQ(view.currentSeries(), 0);
    EXPECT_EQ(view.currentRow(), 2);
    EXPECT_EQ(view.currentSeriesId(), "boards");
    EXPECT_EQ(ids.count(), 1);
    EXPECT_TRUE(view.setSeriesId(0, "measurements"));
    EXPECT_EQ(view.currentSeriesId(), "measurements");
    EXPECT_EQ(ids.count(), 2);
    ASSERT_TRUE(boards.setSamples({{2, 5}}, ChartData::InputOrder, {"C"}));
    EXPECT_EQ(view.currentRow(), -1);
    EXPECT_TRUE(view.currentDataId().isEmpty());
    EXPECT_TRUE(view.currentSeriesId().isEmpty());
    EXPECT_EQ(ids.count(), 3);
    boards.setPoints({{0, 2}}, {"C"});
    view.setCurrentPoint(0, 0);
    boards.setPoints({{0, 3}}, {"C"});
    EXPECT_EQ(view.currentRow(), -1);
}

TEST(ChartViewTest, Contract_InputOrderKeepsNonContiguousHitsAndCsvInAcquisitionOrder)
{
    ChartModel model;
    ASSERT_TRUE(model.setSamples({{9, 7}, {3, 4}, {7, 3}, {2, 6}, {3, 8}}, ChartData::InputOrder,
        {"A", "B", "C", "D", "E"}, {"nine", "first", "seven", "second", "third"}));
    ChartView chart;
    chart.resize(660, 360);
    chart.setChartType(ChartView::Scatter);
    chart.setModel(&model);
    chart.setSeriesId(0, "inspection");
    chart.setXRange(1, 4);
    chart.setYRange(0, 10);
    chart.show();
    chart.grab();
    EXPECT_EQ(chart.renderedPointCount(), 3);
    const auto csv = chart.exportCsv(true);
    EXPECT_EQ(csv.count('\n'), 4);
    EXPECT_FALSE(csv.contains("nine"));
    EXPECT_FALSE(csv.contains("seven"));
    EXPECT_LT(csv.indexOf("first"), csv.indexOf("second"));
    EXPECT_LT(csv.indexOf("second"), csv.indexOf("third"));
    const auto plot = chart.plotRect();
    const QPointF point(plot.left() + plot.width() * 2 / 3, plot.top() + plot.height() * .2);
    QTest::mouseClick(&chart, Qt::LeftButton, Qt::NoModifier, point.toPoint());
    EXPECT_EQ(chart.currentDataId(), "E");
    QTest::keyClick(&chart, Qt::Key_Left);
    EXPECT_EQ(chart.currentDataId(), "D");
    for (auto type :
        {ChartView::Line, ChartView::Area, ChartView::Bar, ChartView::HorizontalBar, ChartView::Sparkline}) {
        chart.setChartType(type);
        EXPECT_FALSE(chart.exportImage().isNull());
        EXPECT_GT(chart.renderedPointCount(), 0);
        EXPECT_EQ(chart.exportCsv(true), csv);
        EXPECT_EQ(chart.currentDataId(), "D");
    }
    chart.setChartType(ChartView::Pie);
    EXPECT_EQ(chart.exportCsv(true), chart.exportCsv());
    EXPECT_EQ(chart.exportCsv().count('\n'), 6);
}

TEST(ChartViewTest, Contract_DenseInputOrderBoundsProjectionAndFindsSparseZoomMatches)
{
    QVector<QPointF> points;
    for (int i = 0; i < 50000; ++i)
        points.append({double(i % 71), double(i % 19)});
    points[14079] = {500, 1};
    points[34003] = {-500, 2};
    points[40600] = {500, 3};
    ChartModel model;
    ASSERT_TRUE(model.setSamples(points, ChartData::InputOrder));
    EXPECT_EQ(model.minimumX(), -500);
    EXPECT_EQ(model.maximumX(), 500);
    ScatterChart chart;
    chart.resize(580, 340);
    chart.setMaximumPointCount(512);
    chart.setModel(&model);
    chart.exportImage();
    EXPECT_GT(chart.renderedPointCount(), 0);
    EXPECT_LE(chart.renderedPointCount(), 512);
    chart.setXRange(499, 501);
    chart.exportImage();
    EXPECT_EQ(chart.renderedPointCount(), 2);
    EXPECT_EQ(chart.exportCsv(true).count('\n'), 3);
    chart.setXRange(10, 60);
    chart.exportImage();
    EXPECT_GT(chart.renderedPointCount(), 0);
    EXPECT_LE(chart.renderedPointCount(), 512);
}

TEST(ChartViewTest, Contract_DenseInputOrderZoomSpendsBudgetInsideTheWindow)
{
    class WindowModel : public ChartModel {
    public:
        mutable int inside = 0;
        mutable bool peak = false;
        QPointF pointAt(int row) const override
        {
            const auto p = ChartModel::pointAt(row);
            if (p.x() >= 500 && p.x() <= 510) {
                ++inside;
                if (p.y() == 1000)
                    peak = true;
            }
            return p;
        }
    } data;
    QVector<QPointF> points;
    for (int i = 0; i < 50000; ++i)
        points.append({double(i), std::sin(i * 0.03)});
    for (int i = 0; i < 5000; ++i)
        points.append({500 + i / 500., i == 1901 ? 1000.0 : std::sin(i * 0.04)});
    ASSERT_TRUE(data.setSamples(points, ChartData::InputOrder));
    for (auto type : {ChartView::Line, ChartView::Area, ChartView::Sparkline}) {
        ChartView view;
        view.setChartType(type);
        view.resize(760, 400);
        view.setMaximumPointCount(512);
        view.setModel(&data);
        view.setXRange(500, 510);
        data.inside = 0;
        data.peak = false;
        ASSERT_FALSE(view.exportImage().isNull());
        EXPECT_GT(data.inside, 125);
        EXPECT_TRUE(data.peak);
        EXPECT_LE(view.renderedPointCount(), 512);
    }
}

TEST(ChartViewTest, Contract_StructuredValidationIsAtomicAndLocatesNestedErrors)
{
    LineChart line;
    auto option = line.option();
    option.title = "Pending";
    option.type = ChartView::Bar;
    auto error = line.applyOption(option);
    EXPECT_FALSE(error.success);
    EXPECT_EQ(error.error, ChartValidationResult::FixedType);
    EXPECT_EQ(error.path, "/type");
    EXPECT_FALSE(error.message.isEmpty());
    option.type = ChartView::Line;
    option.seriesColors = {QColor(Qt::blue), QColor()};
    EXPECT_EQ(line.validateOption(option).path, "/seriesColors/1");
    EXPECT_FALSE(line.setOption(option));
    EXPECT_TRUE(line.title().isEmpty());
    option.seriesColors.clear();
    EXPECT_TRUE(line.validateOption(option).success);
    EXPECT_TRUE(line.title().isEmpty());
    EXPECT_TRUE(line.applyOption(option).success);
    EXPECT_EQ(line.title(), "Pending");
    HeatMapChart heat;
    auto matrix = heat.option();
    matrix.title = "Invalid";
    matrix.customStops = {{0.6, Qt::blue}, {0.2, Qt::red}};
    EXPECT_EQ(heat.validateOption(matrix).path, "/customStops/1");
    EXPECT_EQ(heat.applyOption(matrix).error, ChartValidationResult::InvalidStops);
    EXPECT_TRUE(heat.title().isEmpty());
}

TEST(ChartViewTest, RollingResetPreservesTheOtherSeriesSelection)
{
    fluent::charts::ChartModel first;
    fluent::charts::ChartModel second;
    ASSERT_TRUE(first.setPoints({{0, 1}, {1, 2}}));
    second.setMaximumPoints(2);
    ASSERT_TRUE(second.setPoints({{0, 5}, {1, 6}}));
    fluent::charts::ChartView view;
    ASSERT_TRUE(view.addSeries(&first));
    ASSERT_TRUE(view.addSeries(&second));
    view.setCurrentPoint(0, 1);
    QSignalSpy changes(&view, &fluent::charts::ChartView::currentPointChanged);
    ASSERT_TRUE(second.appendPoints({{2, 7}, {3, 8}}));
    EXPECT_EQ(view.currentSeries(), 0);
    EXPECT_EQ(view.currentRow(), 1);
    EXPECT_EQ(changes.count(), 0);
    view.setCurrentPoint(1, 0);
    ASSERT_TRUE(second.appendPoints({{4, 9}, {5, 10}}));
    EXPECT_EQ(view.currentSeries(), -1);
    EXPECT_EQ(view.currentRow(), -1);
}

TEST(ChartViewTest, Contract_AreaHoverLayerRefreshesAfterDataAndRangeChanges)
{
    ChartModel model;
    model.setPoints(wave(1000));
    AreaChart chart;
    chart.resize(480, 320);
    chart.setModel(&model);
    chart.show();
    QApplication::processEvents();
    const auto first = chart.grab().toImage();
    const auto generation = chart.projectionBuildCount();
    movePointer(chart, QPoint(1, 1));
    chart.grab();
    EXPECT_EQ(chart.projectionBuildCount(), generation);
    chart.setYRange(0, 200);
    model.setPoints(wave(2000));
    chart.exportImage(); // Force the new projection before warming hover again.
    movePointer(chart, QPoint(1, 1));
    const auto cached = chart.grab().toImage();
    ASSERT_NE(cached, first);
    chart.hide();
    chart.show();
    const auto direct = chart.grab().toImage();
    ASSERT_EQ(cached.size(), direct.size());
    // Compare the plot interior; alpha blending through a pixmap may round one channel.
    for (int y = cached.height() / 3; y < cached.height() * 2 / 3; y += 4) {
        for (int x = cached.width() / 4; x < cached.width() * 3 / 4; x += 4) {
            const QColor a = cached.pixelColor(x, y), b = direct.pixelColor(x, y);
            ASSERT_LE(qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue()), 6);
        }
    }
}

TEST(ChartViewTest, Contract_ExportKeepsRawRowsQuotesAndVisibleRange)
{
    ChartModel model;
    model.setName("Primary, \"quoted\"");
    model.setPoints({{0, 10}, {1, std::numeric_limits<double>::quiet_NaN()}, {2, 30}, {3, 40}},
        {"first", "gap\nlabel", "last", "outside"});
    ChartView chart;
    chart.setModel(&model);
    chart.setValueSuffix(" ms");
    chart.setXRange(1, 2);
    const auto all = chart.exportCsv();
    EXPECT_TRUE(all.contains("0,\"Primary, \"\"quoted\"\"\",0,10,\"first\",\" ms\"\r\n"));
    const auto visible = chart.exportCsv(true);
    EXPECT_FALSE(visible.contains("outside"));
    EXPECT_FALSE(visible.contains("first"));
    EXPECT_TRUE(visible.contains(",1,,\"gap\nlabel\",\" ms\"\r\n"));
    EXPECT_TRUE(visible.contains(",2,30,\"last\",\" ms\"\r\n"));
    chart.setChartType(ChartView::Pie);
    EXPECT_EQ(chart.exportCsv(true), all);
    EXPECT_EQ(model.rowCount(), 4);
}

TEST(ChartViewTest, CsvStopsIfReadingAPointReleasesAnotherSeries)
{
    class ReentrantModel : public ChartModel {
    public:
        mutable std::unique_ptr<ChartModel> other;
        QPointF pointAt(int row) const override
        {
            other.reset();
            return ChartModel::pointAt(row);
        }
    };
    for (const int count : {1, 65536}) {
        ReentrantModel first;
        ChartView chart;
        ASSERT_TRUE(first.setPoints(wave(count)));
        chart.setModel(&first);
        QSignalSpy copied(&chart, &ChartView::dataCopied);
        auto releaseOnRead = [&] {
            auto second = std::make_unique<ChartModel>();
            ASSERT_TRUE(second->setPoints({{0, 1}}));
            ASSERT_TRUE(chart.addSeries(second.get()));
            first.other = std::move(second);
        };
        releaseOnRead();
        EXPECT_TRUE(chart.exportCsv().isEmpty());
        ASSERT_FALSE(first.other);
        releaseOnRead();
        chart.copyData();
        ASSERT_EQ(copied.count(), 1);
        EXPECT_FALSE(copied.takeFirst().first().toBool());
    }
}

TEST(ChartViewTest, CsvStopsWhenReadingAnotherSeriesShrinksTheNextRange)
{
    class ReentrantModel : public ChartModel {
    public:
        mutable ChartModel* next = nullptr;
        QPointF pointAt(int row) const override
        {
            if (auto* model = std::exchange(next, nullptr))
                model->setPoints({{0, 5}});
            return ChartModel::pointAt(row);
        }
    };
    ReentrantModel first;
    ChartModel second;
    ChartView chart;
    ASSERT_TRUE(first.setPoints({{0, 1}}));
    ASSERT_TRUE(second.setPoints(wave(65536)));
    ASSERT_TRUE(chart.addSeries(&first));
    ASSERT_TRUE(chart.addSeries(&second));
    QSignalSpy copied(&chart, &ChartView::dataCopied);
    first.next = &second;
    chart.copyData();
    ASSERT_EQ(copied.count(), 1);
    EXPECT_FALSE(copied.first().first().toBool());
}

TEST(ChartViewTest, LargeBuiltInClipboardSnapshotSurvivesSlidingWindowAndDestruction)
{
    ChartView chart;
    QSignalSpy copied(&chart, &ChartView::dataCopied);
    QByteArray expected;
    {
        ChartModel model;
        model.setMaximumPoints(65536);
        ASSERT_TRUE(model.setPoints(wave(65536)));
        ASSERT_TRUE(model.appendPoints({{65536, 1}}, {"last, label"}));
        chart.setModel(&model);
        expected = chart.exportCsv();
        ASSERT_TRUE(expected.contains("last, label"));
        chart.copyData();
        ASSERT_TRUE(model.appendPoints({{65537, 2}}, {"replacement"}));
        model.clear();
    }
    if (copied.isEmpty())
        ASSERT_TRUE(copied.wait(10000));
    ASSERT_EQ(copied.count(), 1);
    EXPECT_TRUE(copied.first().first().toBool());
    EXPECT_EQ(QApplication::clipboard()->text().toUtf8(), expected);
}

TEST(ChartViewTest, LargeClipboardCopyUsesOriginalVirtualPointsAndSurvivesModelRelease)
{
    class CustomSeries : public ChartModel {
    public:
        QPointF pointAt(int row) const override
        {
            EXPECT_EQ(QThread::currentThread(), thread());
            return {double(row), -3.5};
        }
    };
    ChartView chart;
    QSignalSpy copies(&chart, &ChartView::dataCopied);
    QByteArray expected;
    {
        CustomSeries model;
        model.setName("a, b");
        auto points = wave(65538);
        QStringList labels;
        labels.reserve(points.size());
        for (int i = 0; i < points.size(); ++i) {
            points[i].setX(i);
            labels.append(i == 3 ? QStringLiteral("one, two") : QString());
        }
        ASSERT_TRUE(model.setPoints(points, labels));
        chart.setModel(&model);
        chart.setValueSuffix(" V");
        chart.setXRange(1, 65536);
        expected = chart.exportCsv(true);
        ASSERT_TRUE(expected.contains(",3,-3.5,\"one, two\",\" V\""));
        ASSERT_EQ(expected.count('\n'), 65537);
        chart.copyData(true);
        chart.setValueSuffix(" A");
        ASSERT_TRUE(model.setPoints({{0, 3}}));
    }
    if (copies.isEmpty())
        ASSERT_TRUE(copies.wait(10000));
    ASSERT_EQ(copies.count(), 1);
    EXPECT_TRUE(copies.takeFirst().first().toBool());
    EXPECT_EQ(QApplication::clipboard()->text().toUtf8(), expected);
}

TEST(ChartViewTest, Contract_ImageExportOmitsInteractionAndPreservesGeometry)
{
    ChartModel model;
    model.setPoints(wave(100));
    ChartView chart;
    chart.resize(600, 360);
    chart.setModel(&model);
    const QImage plain = chart.exportImage(2);
    EXPECT_EQ(plain.size(), QSize(1200, 720));
    chart.setCurrentPoint(0, 25);
    EXPECT_EQ(chart.exportImage(2), plain);
    EXPECT_EQ(chart.currentRow(), 25);
    EXPECT_EQ(chart.size(), QSize(600, 360));
    const auto png = chart.exportPng(2);
    EXPECT_EQ(QImage::fromData(png, "PNG").size(), plain.size());
    EXPECT_TRUE(chart.exportImage(-1).isNull());
    EXPECT_TRUE(chart.exportImage(1000).isNull());
    model.setPoints({{0, 2}, {1, 3}});
    EXPECT_NE(chart.exportImage(2), plain);
}

TEST(ChartViewTest, Contract_AllDedicatedChartsExportImagesAndOriginalData)
{
    ChartModel model;
    model.setName("Primary");
    model.setPoints({{0, 10}, {1, 20}, {2, 30}}, {"First", "Second", "Third"});
    std::vector<std::unique_ptr<ChartView>> charts;
    charts.emplace_back(new LineChart);
    charts.emplace_back(new AreaChart);
    charts.emplace_back(new BarChart);
    charts.emplace_back(new HorizontalBarChart);
    charts.emplace_back(new PieChart);
    charts.emplace_back(new DonutChart);
    charts.emplace_back(new ScatterChart);
    charts.emplace_back(new Sparkline);
    for (const auto& chart : charts) {
        SCOPED_TRACE(chart->metaObject()->className());
        chart->resize(360, 240);
        chart->setModel(&model);
        chart->setXRange(0.5, 1.5);
        const QByteArray all = chart->exportCsv();
        EXPECT_TRUE(all.startsWith("series,name,x,y,label,unit\r\n"));
        EXPECT_EQ(all.count('\n'), 4);
        EXPECT_TRUE(all.contains("0,\"Primary\",0,10,\"First\",\"\"\r\n"));
        const bool radial = chart->chartType() == ChartView::Pie || chart->chartType() == ChartView::Donut;
        const QByteArray visible = chart->exportCsv(true);
        EXPECT_EQ(visible.count('\n'), radial ? 4 : 2);
        EXPECT_TRUE(visible.contains("\"Second\""));
        EXPECT_EQ(chart->exportImage(1.5).size(), QSize(540, 360));
        EXPECT_EQ(QImage::fromData(chart->exportPng(), "PNG").size(), QSize(360, 240));
        EXPECT_EQ(chart->model(), &model);
        EXPECT_EQ(model.rowCount(), 3);
    }
}

TEST(ChartViewTest, Contract_RangedExportPlacesEachCategoryAtItsDataPoint)
{
    ChartModel model;
    model.setPoints({{1, 10}, {2, 20}, {3, 30}, {4, 40}}, {"A", "B", "C", "D"});
    ChartView chart;
    chart.setProperty("fluentThemeOverride", int(fluent::FluentElement::Light));
    chart.onThemeUpdated();
    chart.resize(800, 400);
    chart.setModel(&model);
    chart.setXRange(1, 4);
    const QImage image = chart.exportImage();
    const QRectF plot = chart.plotRect();
    QVector<QPair<int, int>> spans;
    for (int x = int(plot.left()) - 16; x <= int(plot.right()) + 16; ++x) {
        bool ink = false;
        for (int y = int(plot.bottom()) + 10; y < int(plot.bottom()) + 30; ++y)
            ink |= qGray(image.pixel(x, y)) < 150;
        if (!ink)
            continue;
        // Antialiasing can leave a few light columns between strokes of the same glyph.
        if (spans.isEmpty() || x - spans.last().second > 4)
            spans.append(qMakePair(x, x));
        else
            spans.last().second = x;
    }
    ASSERT_EQ(spans.size(), 4);
    for (int i = 0; i < spans.size(); ++i)
        EXPECT_NEAR((spans.at(i).first + spans.at(i).second) / 2.0, plot.left() + i * plot.width() / 3, 2.0);
}

TEST(ChartViewTest, Contract_BorrowedModelsShareDataAndSurviveDestruction)
{
    QWidget owner;
    auto* model = new ChartModel(&owner);
    model->setPoints(wave(100));
    ChartView first, second;
    first.setModel(model);
    second.setModel(model);
    EXPECT_EQ(model->parent(), &owner);
    QSignalSpy changed(&first, &ChartView::modelChanged);
    first.setModel(model);
    first.addSeries(model);
    EXPECT_EQ(first.seriesCount(), 1);
    EXPECT_EQ(changed.count(), 0);
    first.setCurrentPoint(0, 50);
    delete model;
    EXPECT_EQ(first.model(), nullptr);
    EXPECT_EQ(second.model(), nullptr);
    EXPECT_EQ(first.currentRow(), -1);
    first.resize(640, 320);
    EXPECT_FALSE(first.grab().isNull());
}

TEST(ChartViewTest, Contract_ChildModelsCanOutliveViewPrivateState)
{
    // Gallery samples parent their models to the chart or its composition host.
    for (int i = 0; i < 12; ++i) {
        auto* view = new ChartView;
        QPointer<ChartModel> model = new ChartModel(view);
        model->setPoints(wave(100));
        view->setModel(model);
        view->setCurrentPoint(0, 5);
        view->resize(400, 220);
        view->grab();
        delete view;
        EXPECT_TRUE(model.isNull());
    }
}

TEST(ChartViewTest, Contract_MillionPointPaintAndHoverNeverRescanHistory)
{
    CountingModel model;
    model.setPoints(wave(1000000));
    ChartView view;
    view.resize(1000, 400);
    view.setModel(&model);
    view.show();
    QElapsedTimer timer;
    timer.start();
    view.grab();
    ::testing::Test::RecordProperty("million_first_projection_us", timer.nsecsElapsed() / 1000);
    EXPECT_EQ(model.queries, 1);
    EXPECT_LE(model.reads, view.maximumPointCount());
    EXPECT_LE(view.renderedPointCount(), view.maximumPointCount());
    const int reads = model.reads;
    for (int i = 0; i < 10; ++i) {
        view.grab();
        QTest::mouseMove(&view, QPoint(300 + i, 130));
    }
    EXPECT_EQ(model.queries, 1);
    EXPECT_EQ(model.reads, reads);
    view.setXRange(450000, 450100);
    view.grab();
    EXPECT_EQ(model.queries, 2);
    EXPECT_GE(model.first, 449999);
    EXPECT_LE(model.last, 450102);
    EXPECT_LE(view.renderedPointCount(), 104);
}

TEST(ChartViewTest, Contract_StreamCoalescesAndHiddenViewsDoNoProjectionWork)
{
    CountingModel model;
    model.setPoints(wave(1000));
    ChartView view;
    view.resize(800, 320);
    view.setModel(&model);
    view.show();
    view.grab();
    const auto builds = view.projectionBuildCount();
    for (int i = 0; i < 100; ++i)
        model.appendPoints({{1000.0 + i, 50.0}});
    view.grab();
    EXPECT_EQ(view.projectionBuildCount(), builds);
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            view.grab();
            return view.projectionBuildCount() > builds;
        },
        1000));
    EXPECT_EQ(view.projectionBuildCount(), builds + 1);
    view.hide();
    const int queries = model.queries;
    model.appendPoints({{1100, 55}});
    QTest::qWait(45);
    EXPECT_EQ(model.queries, queries);
    view.show();
    view.grab();
    EXPECT_EQ(model.queries, queries + 1);
}

TEST(ChartViewTest, Contract_BoundsQueriesDoNotChangeTheCachedFrame)
{
    ChartModel model;
    model.setPoints({{0, 10}, {1, 20}, {2, 15}});
    LineChart view;
    view.setModel(&model);
    view.resize(640, 320);
    view.show();
    view.grab();
    const auto builds = view.projectionBuildCount();
    model.appendPoints({{3, 500}});
    const auto cached = view.grab().toImage();
    EXPECT_GE(view.maximumY(), 500);
    EXPECT_LE(view.minimumY(), 10);
    EXPECT_EQ(view.projectionBuildCount(), builds);
    EXPECT_TRUE(view.grab().toImage() == cached);
}

TEST(ChartViewTest, Contract_SharedCursorNeverMislabelsDifferentSampleTimes)
{
    const auto render = [](bool aligned, const QString& comparisonName) {
        CountingModel primary, comparison;
        primary.setName("Current");
        primary.setPoints({{0, 3}, {1, 5}, {2, 4}});
        comparison.setName(comparisonName);
        comparison.setPoints(
            aligned ? QVector<QPointF>{{0, 3}, {1, 4}, {2, 2}} : QVector<QPointF>{{.5, 3}, {1.5, 4}, {2.5, 2}});
        LineChart view;
        view.resize(640, 320);
        view.setLegendVisible(false);
        view.setModel(&primary);
        view.addSeries(&comparison);
        view.setXRange(0, 3);
        view.setYRange(0, 10);
        view.show();
        view.grab();
        view.setCurrentPoint(0, 1);
        const int reads = primary.reads + comparison.reads;
        const auto image = view.grab().toImage();
        EXPECT_EQ(primary.reads + comparison.reads, reads);
        return image;
    };
    // With the legend hidden, only a valid comparison readout exposes its name.
    EXPECT_TRUE(render(false, "Alpha") == render(false, "Bravo"));
    EXPECT_FALSE(render(true, "Alpha") == render(true, "Bravo"));
}

TEST(ChartViewTest, Contract_TypesThemesRangesAndBudgets)
{
    const auto oldTheme = fluent::FluentElement::currentTheme();
    ChartModel model;
    model.setPoints(wave(10000));
    model.setName("Sample values");
    ChartView view;
    view.setModel(&model);
    view.setTitle("Illustrative measurements");
    for (auto theme :
        {fluent::FluentElement::Light, fluent::FluentElement::Dark, fluent::FluentElement::HighContrast}) {
        fluent::FluentElement::setTheme(theme);
        for (int type = ChartView::Line; type <= ChartView::Sparkline; ++type) {
            view.setChartType(static_cast<ChartView::ChartType>(type));
            for (QSize size : {QSize(760, 360), QSize(260, 220)}) {
                view.resize(size);
                const auto image = view.grab().toImage();
                EXPECT_FALSE(image.isNull());
                EXPECT_GT(view.renderedPointCount(), 0);
                EXPECT_LE(view.renderedPointCount(), view.maximumPointCount());
                EXPECT_TRUE(view.rect().contains(view.plotRect().toRect()));
            }
        }
    }
    fluent::FluentElement::setTheme(oldTheme);
    QSignalSpy ranges(&view, &ChartView::xRangeChanged);
    view.setXRange(10, 20);
    view.setXRange(10, 20);
    view.setXRange(20, 10);
    EXPECT_EQ(ranges.count(), 1);
    EXPECT_FALSE(view.isAutoRange());
    view.resetXRange();
    view.resetXRange();
    EXPECT_EQ(ranges.count(), 2);
}

TEST(ChartViewTest, Contract_ReadoutsDismissWithoutClearingSelectionAcrossTypes)
{
    for (int type = ChartView::Line; type <= ChartView::Sparkline; ++type) {
        SCOPED_TRACE(type);
        CountingModel model;
        model.setName(QStringLiteral("Measurements"));
        model.setPoints({{0, 2}, {1, 5}, {2, 9}});
        ChartView view;
        view.setChartType(static_cast<ChartView::ChartType>(type));
        view.resize(640, 400);
        view.setLegendVisible(false);
        view.setModel(&model);
        view.setXRange(0, 2);
        view.setYRange(0, 10);
        view.show();
        view.grab();
        const auto builds = view.projectionBuildCount();
        const auto plot = view.plotRect();
        QPointF point = plot.center();
        int expectedRow = 1;
        if (type == ChartView::Bar)
            point.setY(plot.bottom() - plot.height() * .25);
        else if (type == ChartView::HorizontalBar)
            point.setX(plot.left() + plot.width() * .25);
        else if (type == ChartView::Pie || type == ChartView::Donut) {
            const double angle = 67.5 * std::acos(-1.0) / 180;
            const double radius = std::min(plot.width(), plot.height()) * .4;
            point += QPointF(radius * std::cos(angle), -radius * std::sin(angle));
            expectedRow = 0;
        }
        QSignalSpy selected(&view, &ChartView::currentPointChanged);
        QSignalSpy activated(&view, &ChartView::rangeActivated);
        movePointer(view, point.toPoint());
        auto* readout = view.findChild<fluent::dialogs_flyouts::Popup*>();
        if (type == ChartView::Sparkline) {
            EXPECT_EQ(readout, nullptr);
            continue;
        }
        ASSERT_NE(readout, nullptr);
        EXPECT_TRUE(readout->isOpen());
        EXPECT_TRUE(readout->testAttribute(Qt::WA_TransparentForMouseEvents));
        EXPECT_FALSE(readout->isModal());
        EXPECT_FALSE(readout->isDim());
        EXPECT_EQ(readout->focusPolicy(), Qt::NoFocus);
        EXPECT_EQ(view.currentRow(), -1);

        movePointer(view, QPoint(8, 8));
        EXPECT_FALSE(readout->isVisible());
        EXPECT_EQ(selected.count(), 0);
        QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, point.toPoint());
        EXPECT_TRUE(readout->isOpen());
        EXPECT_EQ(view.currentRow(), expectedRow);
        EXPECT_EQ(selected.count(), 1);
        EXPECT_EQ(activated.count(), 1);

        movePointer(view, QPoint(8, 8));
        EXPECT_FALSE(readout->isOpen());
        const auto selectionOnly = view.grab().toImage();
        movePointer(view, point.toPoint());
        EXPECT_TRUE(readout->isOpen());
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(&view, &leave);
        EXPECT_FALSE(readout->isVisible());
        EXPECT_TRUE(view.grab().toImage() == selectionOnly);
        EXPECT_EQ(view.currentRow(), expectedRow);
        EXPECT_EQ(selected.count(), 1);
        EXPECT_EQ(activated.count(), 1);
        EXPECT_EQ(view.findChildren<fluent::dialogs_flyouts::Popup*>().size(), 1);
        EXPECT_EQ(view.projectionBuildCount(), builds);
    }
}

TEST(ChartViewTest, Contract_ReadoutKeyboardFocusAndLifetime)
{
    QWidget window;
    window.resize(640, 440);
    ChartModel model;
    model.setName(QStringLiteral("<b>Raw name</b>"));
    model.setPoints({{0, 2}, {1, 5}, {2, 9}}, {"First", "Middle", "Last"});
    auto* view = new LineChart(&window);
    view->setGeometry(0, 0, 640, 360);
    view->setModel(&model);
    view->setXRange(0, 2);
    view->setYRange(0, 10);
    fluent::basicinput::Button focusSink(QStringLiteral("Focus sink"), &window);
    focusSink.setGeometry(20, 390, 120, 32);
    window.show();
    if (!tests::support::isHeadlessPlatform()) {
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
        if (!QGuiApplication::platformName().startsWith(QStringLiteral("wayland")))
            window.activateWindow();
    }
    view->setFocus();
    ASSERT_TRUE(QTest::qWaitFor([&] { return view->hasFocus(); }, 1000));
    view->grab();
    movePointer(*view, view->plotRect().center().toPoint());
    QPointer<fluent::dialogs_flyouts::Popup> readout = window.findChild<fluent::dialogs_flyouts::Popup*>();
    ASSERT_TRUE(readout);
    ASSERT_TRUE(readout->isOpen());
    EXPECT_TRUE(view->hasFocus());
    QSignalSpy selected(view, &ChartView::currentPointChanged);
    QTest::keyClick(view, Qt::Key_End);
    EXPECT_EQ(view->currentRow(), 2);
    bool showsLast = false, showsRawName = false;
    for (auto* label : readout->findChildren<fluent::textfields::Label*>()) {
        showsLast |= label->text() == QStringLiteral("Last");
        showsRawName |= label->text() == model.name() && label->textFormat() == Qt::PlainText;
    }
    EXPECT_TRUE(showsLast); // Keyboard selection replaces a stationary pointer's hover.
    EXPECT_TRUE(showsRawName);
    EXPECT_TRUE(view->hasFocus());
    EXPECT_EQ(selected.count(), 1);

    focusSink.setFocus();
    ASSERT_TRUE(QTest::qWaitFor([&] { return focusSink.hasFocus(); }, 1000));
    EXPECT_FALSE(readout->isVisible());
    EXPECT_EQ(view->currentRow(), 2);
    EXPECT_TRUE(view->currentPointText().contains(QStringLiteral("Last")));
    view->setFocus();
    QTest::keyClick(view, Qt::Key_End); // Same row reopens without another selection signal.
    EXPECT_TRUE(readout->isOpen());
    EXPECT_EQ(selected.count(), 1);

    view->setEnabled(false);
    EXPECT_FALSE(readout->isVisible());
    view->setEnabled(true);
    EXPECT_FALSE(readout->isVisible());
    view->setCurrentPoint(0, 2);
    EXPECT_TRUE(readout->isOpen());
    view->hide();
    EXPECT_FALSE(readout->isVisible());
    view->show();
    view->grab();
    EXPECT_FALSE(readout->isVisible());
    view->setCurrentPoint(0, 2);
    EXPECT_TRUE(readout->isOpen());
    QEvent deactivate(QEvent::WindowDeactivate);
    QApplication::sendEvent(&window, &deactivate);
    EXPECT_FALSE(readout->isVisible());
    view->setCurrentPoint(0, 2);
    EXPECT_TRUE(readout->isOpen());
    EXPECT_EQ(selected.count(), 1);
    delete view; // Popup is hosted by the window, but its lifetime belongs to the chart.
    EXPECT_TRUE(readout.isNull());
}

TEST(ChartViewTest, Contract_ReadoutDetailsStayCompleteAtNarrowWidths)
{
    struct Example {
        int width;
        QString name, heading, suffix;
        bool stacked;
    };
    const QVector<Example> examples = {
        {640, "Sample activity", "Tue", "", false},
        {640, "North America production response time for returning customers",
            "Tuesday, September 17, 2026, 10:00–11:00", " ms", false},
        {260, QString::fromUtf8("华东地区生产环境平均请求响应时间"), QString::fromUtf8("2026 年 9 月 17 日上午 10 点"),
            " milliseconds", true},
        {260, "ProductionResponseTimeForReturningCustomers", "Tue", " ms", false},
    };
    for (const auto& example : examples) {
        SCOPED_TRACE(example.name.toStdString());
        ChartModel model;
        model.setName(example.name);
        model.setPoints({{0, 2}, {1, 32}, {2, 9}}, {"Mon", example.heading, "Wed"});
        LineChart view;
        view.resize(example.width, 560);
        view.setLegendVisible(false);
        view.setValueSuffix(example.suffix);
        view.setModel(&model);
        view.show();
        view.grab();
        view.setCurrentPoint(0, 1);
        auto* readout = view.findChild<fluent::dialogs_flyouts::Popup*>();
        ASSERT_NE(readout, nullptr);
        ASSERT_TRUE(readout->isOpen());
        const QString value = view.locale().toString(32.0, 'g', 5) + example.suffix;
        fluent::textfields::Label *nameLabel = nullptr, *valueLabel = nullptr;
        int detailLabels = 0;
        for (auto* label : readout->findChildren<fluent::textfields::Label*>()) {
            if (!label->isVisible() || label->text().isEmpty())
                continue;
            ++detailLabels;
            // Verify what QLabel actually paints, not just Label's retained full text.
            EXPECT_EQ(static_cast<QLabel*>(label)->text(), label->text());
            EXPECT_FALSE(label->isTextElided());
            EXPECT_TRUE(readout->contentsRect().contains(label->geometry()));
            EXPECT_GE(label->height(), label->heightForWidth(label->width()));
            if (label->text() == example.name)
                nameLabel = label;
            if (label->text() == value)
                valueLabel = label;
        }
        EXPECT_EQ(detailLabels, 3);
        ASSERT_NE(nameLabel, nullptr);
        ASSERT_NE(valueLabel, nullptr);
        EXPECT_FALSE(nameLabel->geometry().intersects(valueLabel->geometry()));
        EXPECT_TRUE(view.rect().contains(readout->geometry()));
        if (example.stacked)
            EXPECT_GT(valueLabel->y(), nameLabel->geometry().bottom());
        else
            EXPECT_EQ(valueLabel->y(), nameLabel->y());
        if (nameLabel->fontMetrics().horizontalAdvance(example.name) > nameLabel->width())
            EXPECT_GT(nameLabel->height(), nameLabel->fontMetrics().height());
    }
}

TEST(ChartViewTest, Contract_WrappedComparisonsFitAndReportOverflow)
{
    std::vector<std::unique_ptr<ChartModel>> models;
    LineChart view;
    view.resize(300, 320);
    view.setLegendVisible(false);
    for (int i = 0; i < 12; ++i) {
        auto model = std::make_unique<ChartModel>();
        model->setName(QStringLiteral("Regional production response time comparison %1").arg(i));
        model->setPoints({{0, 2}, {1, 32}, {2, 9}});
        view.addSeries(model.get());
        models.push_back(std::move(model));
    }
    view.show();
    view.grab();
    view.setCurrentPoint(0, 1);
    auto* readout = view.findChild<fluent::dialogs_flyouts::Popup*>();
    ASSERT_NE(readout, nullptr);
    EXPECT_TRUE(view.rect().contains(readout->geometry()));
    int names = 0;
    QString overflow;
    for (auto* label : readout->findChildren<fluent::textfields::Label*>()) {
        if (!label->isVisible())
            continue;
        EXPECT_TRUE(readout->contentsRect().contains(label->geometry()));
        EXPECT_FALSE(label->isTextElided());
        if (label->text().startsWith(QStringLiteral("Regional production")))
            ++names;
        if (label->text().endsWith(QStringLiteral(" more series")))
            overflow = label->text();
    }
    EXPECT_GT(names, 0);
    EXPECT_LT(names, int(models.size()));
    EXPECT_EQ(overflow, QStringLiteral("%1 more series").arg(int(models.size()) - names));
}

TEST(ChartViewTest, Contract_FocusRingFollowsKeyboardRatherThanMouse)
{
    QWidget window;
    window.resize(640, 420);
    ChartModel model;
    model.setPoints({{0, 2}, {1, 5}, {2, 9}});
    LineChart view(&window);
    view.setGeometry(0, 0, 640, 360);
    view.setModel(&model);
    view.setXRange(0, 2);
    view.setYRange(0, 10);
    fluent::basicinput::Button focusSink(QStringLiteral("Focus sink"), &window);
    focusSink.setGeometry(20, 380, 120, 32);
    QWidget::setTabOrder(&focusSink, &view);
    window.show();
    if (!tests::support::isHeadlessPlatform()) {
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
        if (!QGuiApplication::platformName().startsWith(QStringLiteral("wayland")))
            window.activateWindow();
    }
    focusSink.setFocus(Qt::OtherFocusReason);
    ASSERT_TRUE(QTest::qWaitFor([&] { return focusSink.hasFocus(); }, 1000));

    // Compare the empty top edge: selection/readouts cannot change this region.
    const auto topEdge = [&] {
        const auto image = view.grab().toImage();
        const qreal dpr = image.devicePixelRatio();
        return image.copy(qRound(view.width() * .25 * dpr), 0, qRound(view.width() * .5 * dpr), qRound(8 * dpr));
    };
    const auto unfocused = topEdge();
    const auto point = view.plotRect().center().toPoint();
    QSignalSpy activated(&view, &ChartView::rangeActivated);
    QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, point);
    ASSERT_TRUE(QTest::qWaitFor([&] { return view.hasFocus(); }, 1000));
    EXPECT_TRUE(topEdge() == unfocused);
    EXPECT_EQ(view.currentRow(), 1);
    EXPECT_EQ(activated.count(), 1);

    QTest::keyClick(&view, Qt::Key_Right);
    EXPECT_EQ(view.currentRow(), 2);
    EXPECT_FALSE(topEdge() == unfocused);

    // A click must clear the ring even when the chart already owns focus.
    QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, point);
    EXPECT_TRUE(view.hasFocus());
    EXPECT_TRUE(topEdge() == unfocused);
    EXPECT_EQ(view.currentRow(), 1);
    EXPECT_EQ(activated.count(), 2);

    focusSink.setFocus(Qt::OtherFocusReason);
    QTest::keyClick(&focusSink, Qt::Key_Tab);
    ASSERT_TRUE(QTest::qWaitFor([&] { return view.hasFocus(); }, 1000));
    EXPECT_FALSE(topEdge() == unfocused);
    QTest::keyClick(&view, Qt::Key_Tab, Qt::ShiftModifier);
    ASSERT_TRUE(QTest::qWaitFor([&] { return focusSink.hasFocus(); }, 1000));
    EXPECT_TRUE(topEdge() == unfocused);
}

TEST(ChartViewTest, Contract_EscapeResetsZoomThenReachesParentDialog)
{
    // Exercise Qt's native child-to-dialog key propagation as well as Fluent below.
    QDialog dialog;
    LineChart view(&dialog);
    dialog.resize(640, 420);
    view.setGeometry(dialog.rect());
    QSignalSpy rejected(&dialog, &QDialog::rejected);
    dialog.show();
    view.setFocus();
    QApplication::processEvents();

    QTest::keyClick(&view, Qt::Key_Escape);
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(rejected.count(), 1);

    dialog.show();
    view.setFocus();
    view.setXRange(10, 20);
    QSignalSpy ranges(&view, &ChartView::xRangeChanged);
    QApplication::processEvents();
    QTest::keyClick(&view, Qt::Key_Escape);
    EXPECT_TRUE(view.isAutoRange());
    EXPECT_EQ(ranges.count(), 1);
    EXPECT_TRUE(dialog.isVisible());
    EXPECT_EQ(rejected.count(), 1);

    QTest::keyClick(&view, Qt::Key_Escape);
    EXPECT_FALSE(dialog.isVisible());
    EXPECT_EQ(rejected.count(), 2);
    EXPECT_EQ(ranges.count(), 1);
}

TEST(ChartViewTest, Contract_RadialEscapeDoesNotConsumeAnIgnoredXRange)
{
    for (auto type : {ChartView::Pie, ChartView::Donut}) {
        SCOPED_TRACE(type);
        QDialog dialog;
        ChartView view(&dialog);
        view.setChartType(type);
        view.setXRange(10, 20);
        dialog.resize(640, 420);
        view.setGeometry(dialog.rect());
        QSignalSpy ranges(&view, &ChartView::xRangeChanged);
        dialog.show();
        view.setFocus();
        QApplication::processEvents();
        QTest::keyClick(&view, Qt::Key_Escape);
        EXPECT_FALSE(dialog.isVisible());
        EXPECT_FALSE(view.isAutoRange());
        EXPECT_EQ(ranges.count(), 0);
    }
}

TEST(ChartViewTest, Contract_EscapeRespectsFluentDialogClosePolicy)
{
    using fluent::dialogs_flyouts::Dialog;
    QWidget window;
    window.resize(800, 600);
    Dialog dialog(&window);
    dialog.setAnimationEnabled(false);
    dialog.setClosePolicy(Dialog::NoAutoClose);
    dialog.resize(640, 420);
    LineChart view(&dialog);
    view.setGeometry(24, 24, 592, 372);
    window.show();
    dialog.open();
    view.setFocus();
    QApplication::processEvents();
    QSignalSpy closed(&dialog, &Dialog::closed);

    QTest::keyClick(&view, Qt::Key_Escape);
    EXPECT_TRUE(dialog.isOpen());
    EXPECT_EQ(closed.count(), 0);

    dialog.setClosePolicy(Dialog::CloseOnEscape);
    view.setXRange(10, 20);
    QTest::keyClick(&view, Qt::Key_Escape);
    EXPECT_TRUE(view.isAutoRange());
    EXPECT_TRUE(dialog.isOpen());
    EXPECT_EQ(closed.count(), 0);

    QTest::keyClick(&view, Qt::Key_Escape);
    EXPECT_FALSE(dialog.isOpen());
    EXPECT_EQ(closed.count(), 1);
}

TEST(ChartViewTest, Contract_AccessibilityAndKeyboardExposeRawData)
{
    ChartModel model;
    model.setName("Requests");
    model.setPoints({{0, 2}, {1, 5}, {2, 9}});
    ChartView view;
    view.setModel(&model);
    view.setAccessibleName("Usage history");
    auto* accessible = QAccessible::queryAccessibleInterface(&view);
    ASSERT_NE(accessible, nullptr);
    EXPECT_EQ(accessible->role(), QAccessible::Chart);
    EXPECT_EQ(accessible->text(QAccessible::Name), "Usage history");
    EXPECT_TRUE(accessible->text(QAccessible::Description).contains("3"));
    QSignalSpy changes(&view, &ChartView::currentPointChanged);
    QTest::keyClick(&view, Qt::Key_Right);
    EXPECT_EQ(view.currentRow(), 0);
    QTest::keyClick(&view, Qt::Key_Right);
    EXPECT_EQ(view.currentRow(), 1);
    EXPECT_TRUE(accessible->text(QAccessible::Value).contains("5"));
    view.setCurrentPoint(0, 1);
    EXPECT_EQ(changes.count(), 2);
    QSignalSpy activated(&view, &ChartView::rangeActivated);
    QTest::keyClick(&view, Qt::Key_Return);
    ASSERT_EQ(activated.count(), 1);
    EXPECT_EQ(activated.first()[1].toInt(), 1);
    EXPECT_EQ(activated.first()[2].toInt(), 2);
    QTest::keyClick(&view, Qt::Key_End);
    EXPECT_EQ(view.currentRow(), 2);
    QPointer<ChartView> dying = new ChartView;
    dying->setModel(&model);
    QObject::connect(dying, &ChartView::currentPointChanged, dying, [dying] { delete dying; });
    dying->setCurrentPoint(0, 0);
    EXPECT_TRUE(dying.isNull());
}

TEST(ChartViewTest, Contract_DataInkAndLegendKeepContrastOnNeutralSurfaces)
{
    const auto oldTheme = fluent::FluentElement::currentTheme();
    const auto luminance = [](const QColor& c) {
        const auto linear = [](double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) + 0.0722 * linear(c.blueF());
    };
    for (auto theme :
        {fluent::FluentElement::Light, fluent::FluentElement::Dark, fluent::FluentElement::HighContrast}) {
        fluent::FluentElement::setTheme(theme);
        ChartModel model;
        QVector<QPointF> points;
        for (int i = 0; i < 12; ++i)
            points.append({double(i), 1});
        model.setPoints(points);
        ChartView view;
        view.setModel(&model);
        view.setChartType(ChartView::Donut);
        view.resize(960, 400);
        const auto background = view.themeColorsRef().bgLayerAlt;
        auto palette = view.palette();
        palette.setColor(QPalette::Window, background);
        view.setPalette(palette);
        view.setAutoFillBackground(true);
        const auto image = view.grab().toImage();
        const double dpr = image.devicePixelRatio();
        const auto pixel = [&](QPointF p) { return image.pixelColor(qRound(p.x() * dpr), qRound(p.y() * dpr)); };
        const auto plot = view.plotRect();
        const double radius = std::min(plot.width(), plot.height()) * 0.43;
        const auto legendRect = view.legendRect();
        const double cell = std::min(36.0, (legendRect.height() - 28) / 12);
        for (int i = 0; i < 12; ++i) {
            const QColor legend = pixel({legendRect.left() + 4, legendRect.top() + 28 + i * cell + 9});
            const double fg = luminance(legend) + 0.05, bg = luminance(background) + 0.05;
            EXPECT_GE(std::max(fg, bg) / std::min(fg, bg), 3.0) << "theme=" << int(theme) << " slice=" << i;
            const double angle = (90 - (i + 0.5) * 30) * 3.141592653589793 / 180;
            const auto ink = pixel(plot.center() + QPointF(std::cos(angle) * radius, -std::sin(angle) * radius));
            EXPECT_EQ(legend.rgb(), ink.rgb());
        }
    }
    fluent::FluentElement::setTheme(oldTheme);
}

TEST(ChartViewTest, Contract_DenseExtremaRasterizationAtTwoX)
{
    ChartModel model;
    model.setPoints(wave(1000000));
    ChartView view;
    view.setModel(&model);
    view.resize(1000, 400);
    // A 2x backing store catches pathological Qt path stroking/filling that
    // a source-read budget alone cannot detect. Keep a generous stall limit.
    QImage image(2000, 800, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(2);
    for (auto type : {ChartView::Line, ChartView::Area}) {
        view.setChartType(type);
        image.fill(Qt::white);
        QElapsedTimer timer;
        timer.start();
        {
            QPainter painter(&image);
            view.render(&painter);
        }
        const auto elapsed = timer.elapsed();
        ::testing::Test::RecordProperty(type == ChartView::Line ? "dense_line_2x_ms" : "dense_area_2x_ms", elapsed);
        EXPECT_LT(elapsed, 1000) << "Dense projection must not stall for a second";
        EXPECT_GT(view.renderedPointCount(), 0);
        EXPECT_LE(view.renderedPointCount(), view.maximumPointCount());
    }
}

TEST(ChartViewTest, Contract_MissingValuesKeepIsolatedSamplesVisible)
{
    ChartModel model;
    model.setPoints({{0, 3}, {1, std::numeric_limits<double>::quiet_NaN()}, {2, 4}});
    ChartView view;
    view.setModel(&model);
    view.setChartType(ChartView::Sparkline);
    view.resize(240, 120);
    auto palette = view.palette();
    palette.setColor(QPalette::Window, Qt::white);
    view.setPalette(palette);
    view.setAutoFillBackground(true);
    const auto image = view.grab().toImage();
    const double scale = image.devicePixelRatio();
    EXPECT_EQ(view.renderedPointCount(), 2);
    EXPECT_NE(image.pixelColor(qRound(5 * scale), qRound(115 * scale)), QColor(Qt::white));
    EXPECT_NE(image.pixelColor(qRound(235 * scale), qRound(5 * scale)), QColor(Qt::white));
    EXPECT_EQ(image.pixelColor(qRound(120 * scale), qRound(60 * scale)), QColor(Qt::white));
}

TEST(ChartViewTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP();
    ChartView view;
    ChartModel model;
    model.setName("Sample signal");
    model.setPoints(wave(1000000));
    view.setModel(&model);
    view.setTitle("One million points · sample data");
    view.resize(1000, 440);
    view.show();
    if (tests::support::shouldCaptureVisualSnapshot()) {
        EXPECT_TRUE(tests::support::captureVisualSnapshot(&view));
        return;
    }
    qApp->exec();
}

TEST(ChartViewTest, Contract_DedicatedComponentsKeepTypeAndBorrowOneSharedModel)
{
    ChartModel model;
    model.setPoints(wave(1000000));
    std::vector<std::unique_ptr<ChartView>> views;
    views.emplace_back(new LineChart);
    views.emplace_back(new AreaChart);
    views.emplace_back(new BarChart);
    views.emplace_back(new HorizontalBarChart);
    views.emplace_back(new PieChart);
    views.emplace_back(new DonutChart);
    views.emplace_back(new ScatterChart);
    views.emplace_back(new Sparkline);
    for (int i = 0; i < int(views.size()); ++i) {
        auto& view = *views[i];
        view.setModel(&model);
        EXPECT_EQ(view.chartType(), ChartView::ChartType(i));
        auto option = view.option();
        option.type = ChartView::ChartType((i + 1) % 8);
        option.title = "New title";
        EXPECT_FALSE(view.setOption(option));
        EXPECT_TRUE(view.title().isEmpty());
        option.type = view.chartType();
        EXPECT_TRUE(view.setOption(option));
        EXPECT_EQ(view.title(), option.title);
        view.setChartType(ChartView::ChartType((i + 1) % 8));
        EXPECT_EQ(view.chartType(), ChartView::ChartType(i));
        view.resize(676, 420);
        view.grab();
        EXPECT_GT(view.renderedPointCount(), 0);
        EXPECT_LE(view.renderedPointCount(), view.maximumPointCount());
        auto* accessible = QAccessible::queryAccessibleInterface(&view);
        ASSERT_NE(accessible, nullptr);
        EXPECT_EQ(accessible->role(), QAccessible::Chart);
    }
    EXPECT_EQ(model.parent(), nullptr);
}

TEST(ChartViewTest, Contract_PercentageTracksAndResponsiveRadialLegend)
{
    ChartModel model;
    model.setPoints({{0, 48.2}, {1, 26.8}, {2, 16.4}, {3, 8.6}}, {"Direct", "Search", "Referral", "Campaign"});
    HorizontalBarChart bar;
    bar.setModel(&model);
    bar.setYRange(0, 100);
    bar.setValueSuffix("%");
    bar.resize(676, 420);
    const auto image = bar.grab().toImage();
    const auto plot = bar.plotRect();
    const auto pixel = [&](double fraction) {
        const QPointF p(plot.left() + plot.width() * fraction, plot.top() + plot.height() / 8);
        return image.pixelColor(qRound(p.x() * image.devicePixelRatio()), qRound(p.y() * image.devicePixelRatio()));
    };
    EXPECT_EQ(pixel(.1), pixel(.45));
    EXPECT_NE(pixel(.45), pixel(.6));
    QSignalSpy range(&bar, &ChartView::yRangeChanged);
    bar.setYRange(0, 100);
    bar.setYRange(100, 0);
    EXPECT_EQ(range.count(), 0);
    EXPECT_EQ(bar.minimumY(), 0);
    EXPECT_EQ(bar.maximumY(), 100);
    DonutChart donut;
    donut.setModel(&model);
    donut.setTitle("Traffic sources");
    donut.setSubtitle("Share of sessions");
    donut.resize(676, 420);
    donut.grab();
    EXPECT_GT(donut.legendRect().left(), donut.plotRect().right());
    donut.resize(360, 620);
    donut.grab();
    EXPECT_GT(donut.legendRect().top(), donut.plotRect().bottom());
    EXPECT_TRUE(QRectF(donut.rect()).contains(donut.legendRect()));
    QSignalSpy loading(&donut, &ChartView::loadingChanged);
    donut.setLoading(true);
    donut.setLoading(true);
    donut.grab();
    EXPECT_EQ(loading.count(), 1);
    EXPECT_EQ(donut.renderedPointCount(), 0);
    donut.setLoading(false);
    donut.grab();
    EXPECT_EQ(donut.renderedPointCount(), 4);
}

TEST(ChartViewTest, Contract_CopyDataRejectsWrongThreadWithoutTouchingClipboard)
{
    ChartView chart;
    QSignalSpy copied(&chart, &ChartView::dataCopied);
    QSignalSpy clipboardChanges(QApplication::clipboard(), &QClipboard::dataChanged);
    std::unique_ptr<QThread> worker(QThread::create([&] { chart.copyData(); }));
    worker->start();
    ASSERT_TRUE(worker->wait(2000));
    QApplication::processEvents();
    ASSERT_EQ(copied.count(), 1);
    EXPECT_FALSE(copied.first().first().toBool());
    EXPECT_EQ(clipboardChanges.count(), 0);
}

TEST(ChartViewTest, Contract_SetValueSuffixUpdatesActiveReadout)
{
    QWidget window;
    window.resize(640, 400);
    ChartModel model;
    model.setName(QStringLiteral("Latency"));
    model.setPoints({{0, 12}, {1, 24}, {2, 36}}, {"P0", "P1", "P2"});
    auto* view = new LineChart(&window);
    view->setGeometry(0, 0, 640, 400);
    view->setModel(&model);
    view->setXRange(0, 2);
    view->setYRange(0, 40);
    view->setValueSuffix(QStringLiteral(" ms"));
    window.show();
    if (!tests::support::isHeadlessPlatform())
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    view->grab();

    movePointer(*view, view->plotRect().center().toPoint());
    QPointer<fluent::dialogs_flyouts::Popup> readout = window.findChild<fluent::dialogs_flyouts::Popup*>();
    ASSERT_TRUE(readout);
    ASSERT_TRUE(readout->isOpen());

    const auto hasLabelText = [&](const QString& needle) {
        for (auto* label : readout->findChildren<fluent::textfields::Label*>()) {
            if (label->text().contains(needle))
                return true;
        }
        return false;
    };
    EXPECT_TRUE(hasLabelText(QStringLiteral(" ms")));

    view->setValueSuffix(QStringLiteral(" req/s"));
    QApplication::processEvents();
    ASSERT_TRUE(readout);
    EXPECT_TRUE(readout->isOpen());
    EXPECT_TRUE(hasLabelText(QStringLiteral("req/s")));
    EXPECT_FALSE(hasLabelText(QStringLiteral(" ms")));
}

TEST(ChartViewTest, Contract_SlidingWindowUpdatesRangeAndTracksCurrentRow)
{
    LineChart chart;
    chart.resize(640, 360);
    ChartModel model;
    model.setMaximumPoints(4);
    model.setPoints({{0.0, 10.0}, {1.0, 20.0}, {2.0, 30.0}, {3.0, 40.0}}, {"A", "B", "C", "D"});
    chart.setModel(&model);
    chart.grab();
    EXPECT_DOUBLE_EQ(chart.minimumX(), 0.0);
    EXPECT_DOUBLE_EQ(chart.maximumX(), 3.0);

    // Select row 2 ("C"), push one new point -> row 0 ("A") slides off, row 2 shifts to row 1.
    chart.setCurrentPoint(0, 2);
    ASSERT_EQ(chart.currentRow(), 2);
    QSignalSpy selected(&chart, &ChartView::currentPointChanged);
    ASSERT_TRUE(model.appendPoints({{4.0, 50.0}}, {"E"}));
    EXPECT_EQ(chart.currentSeries(), 0);
    EXPECT_EQ(chart.currentRow(), 1);
    EXPECT_EQ(selected.count(), 1);
    EXPECT_TRUE(chart.currentPointText().contains(QStringLiteral("C")));
    chart.grab();
    EXPECT_DOUBLE_EQ(chart.minimumX(), 1.0);
    EXPECT_DOUBLE_EQ(chart.maximumX(), 4.0);
    EXPECT_DOUBLE_EQ(chart.maximumY(), 50.0);

    // Push two more points -> row 1 ("C") itself slides off, clearing selection cleanly.
    ASSERT_TRUE(model.appendPoints({{5.0, 60.0}, {6.0, 70.0}}, {"F", "G"}));
    EXPECT_EQ(chart.currentSeries(), -1);
    EXPECT_EQ(chart.currentRow(), -1);
    chart.grab();
    EXPECT_DOUBLE_EQ(chart.minimumX(), 3.0);
    EXPECT_DOUBLE_EQ(chart.maximumX(), 6.0);
}
