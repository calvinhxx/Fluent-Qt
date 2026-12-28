#include <gtest/gtest.h>
#include <FluentQt/ChartTools.h>
#include <FluentQt/Charts.h>
#include <FluentQt/DialogsFlyouts.h>
#include <FluentQt/Collections.h>
#include <QApplication>
#include <QMouseEvent>
#include <QPointer>
#include <QSignalSpy>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTest>
#include <QDateTime>
#include <cmath>
#include <future>
#include <limits>

namespace {
using namespace fluent::charts;
using namespace fluent::charttools;
using fluent::collections::DataGrid;

class CountingTable : public QStandardItemModel {
public:
    mutable int reads = 0;
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (index.column() == 0 && role == Qt::DisplayRole)
            ++reads;
        return QStandardItemModel::data(index, role);
    }
};

void fill(QStandardItemModel& table)
{
    const QVector<QPointF> samples{{2, 6}, {-1, 5}, {1, 8}, {0, 1}, {1, 3}, {3, 12}};
    table.setColumnCount(4);
    table.setRowCount(samples.size());
    for (int i = 0; i < samples.size(); ++i) {
        table.setData(table.index(i, 0), QString::number(i));
        table.setData(table.index(i, 1), samples.at(i).x());
        table.setData(table.index(i, 2), samples.at(i).y());
        table.setData(table.index(i, 3), QStringLiteral("label %1").arg(i));
    }
}

TEST(ChartToolsTest, Contract_BookmarksRestoreMarksAndResolveIdsAfterRefresh)
{
    ChartModel model;
    ASSERT_TRUE(model.setSamples({{1, 2}, {2, 7}, {3, 4}}, ChartData::SortedX, {"a", "b", "c"}));
    ScatterChart chart;
    chart.setModel(&model);
    chart.setYRange(0, 10);
    chart.resize(500, 280);
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    EXPECT_FALSE(tools.saveBookmark(&chart, "anonymous"));
    ASSERT_TRUE(chart.setSeriesId(0, "probe"));
    ASSERT_TRUE(tools.saveBookmark(&chart, "all"));
    chart.setXRange(1.5, 2.5);
    ASSERT_TRUE(chart.setCurrentPointById("probe", "b"));
    ASSERT_TRUE(tools.addThreshold(&chart, 6, "Limit"));
    ASSERT_TRUE(tools.addAnnotation(&chart, {2, 7}, "Peak"));
    ASSERT_TRUE(tools.setVisualMap(&chart, 0, 10, Qt::green, Qt::red, 0));
    ASSERT_TRUE(tools.saveBookmark(&chart, "peak", "Fan"));
    EXPECT_EQ(tools.bookmarkSeriesIds(&chart, "peak"), QStringList{"probe"});
    EXPECT_EQ(tools.bookmarkNote(&chart, "peak"), "Fan");
    const auto marked = chart.exportImage();
    ASSERT_FALSE(marked.isNull());
    tools.clearMarks(&chart);
    EXPECT_NE(chart.exportImage(), marked);
    ASSERT_TRUE(tools.restoreBookmark(&chart, "peak"));
    EXPECT_EQ(chart.exportImage(), marked);
    ASSERT_TRUE(tools.restoreBookmark(&chart, "all"));
    EXPECT_TRUE(chart.isAutoRange());
    EXPECT_EQ(chart.currentRow(), -1);

    ASSERT_TRUE(model.setSamples({{2, 9}, {3, 4}}, ChartData::SortedX, {"b", "c"}));
    ASSERT_TRUE(tools.restoreBookmark(&chart, "peak"));
    EXPECT_EQ(chart.currentRow(), 0);
    EXPECT_EQ(chart.currentDataId(), "b");
    EXPECT_EQ(chart.minimumX(), 1.5);
    EXPECT_EQ(model.pointAt(0).y(), 9);
    ASSERT_TRUE(tools.restoreBookmark(&chart, "all"));
    ASSERT_TRUE(model.setSamples({{3, 4}}, ChartData::SortedX, {"c"}));
    ASSERT_TRUE(chart.setCurrentPointById("probe", "c"));
    EXPECT_FALSE(tools.restoreBookmark(&chart, "peak"));
    EXPECT_TRUE(chart.isAutoRange());
    EXPECT_EQ(chart.currentDataId(), "c");
    EXPECT_TRUE(tools.removeBookmark(&chart, "peak"));
    EXPECT_EQ(tools.bookmarkNames(&chart), QStringList{"all"});
    ASSERT_TRUE(tools.deactivate());
    ASSERT_TRUE(tools.activate());
    EXPECT_TRUE(tools.bookmarkNames(&chart).isEmpty());
}

TEST(ChartToolsTest, Contract_BookmarksRequireMatchingSeriesAndStopOnDeactivation)
{
    LineChart chart;
    ChartModel data;
    ChartModel reference;
    data.setPoints({{0, 1}, {1, 2}});
    reference.setPoints({{0, 2}, {1, 3}});
    chart.setModel(&data);
    chart.addSeries(&reference);
    ASSERT_TRUE(chart.setSeriesId(0, "data"));
    ASSERT_TRUE(chart.setSeriesId(1, "base"));
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    ASSERT_TRUE(tools.saveBookmark(&chart, "both"));
    chart.removeSeries(&reference);
    chart.setXRange(0, 1);
    EXPECT_FALSE(tools.restoreBookmark(&chart, "both"));
    EXPECT_FALSE(chart.isAutoRange());
    chart.addSeries(&reference);
    ASSERT_TRUE(chart.setSeriesId(1, "base"));
    QObject::connect(&chart, &ChartView::xRangeChanged, &tools, [&] { tools.deactivate(); });
    EXPECT_FALSE(tools.restoreBookmark(&chart, "both"));
    EXPECT_FALSE(tools.isActive());
}

TEST(ChartToolsTest, Contract_BookmarksReportObserverOverridesAfterRangeOrSelectionSignals)
{
    ChartModel model;
    ASSERT_TRUE(model.setSamples({{0, 3}, {1, 4}}, ChartData::SortedX, {"a", "b"}));
    LineChart chart;
    chart.setModel(&model);
    ASSERT_TRUE(chart.setSeriesId(0, "sensor"));
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    ASSERT_TRUE(tools.saveBookmark(&chart, "auto"));
    chart.setXRange(0, 1);
    ASSERT_TRUE(tools.saveBookmark(&chart, "zoom"));
    chart.setXRange(2, 3);
    auto clamp = QObject::connect(&chart, &ChartView::xRangeChanged, &tools, [&] { chart.setXRange(10, 11); });
    EXPECT_FALSE(tools.restoreBookmark(&chart, "zoom"));
    EXPECT_EQ(chart.minimumX(), 10);
    EXPECT_FALSE(tools.restoreBookmark(&chart, "auto"));
    EXPECT_FALSE(chart.isAutoRange());
    QObject::disconnect(clamp);
    auto rename = QObject::connect(&chart, &ChartView::xRangeChanged, &tools, [&] { chart.setSeriesId(0, "another"); });
    EXPECT_FALSE(tools.restoreBookmark(&chart, "zoom"));
    EXPECT_EQ(chart.seriesId(0), "another");
    QObject::disconnect(rename);
    ASSERT_TRUE(chart.setSeriesId(0, "sensor"));
    ASSERT_TRUE(chart.setCurrentPointById("sensor", "b"));
    QObject::connect(&chart, &ChartView::currentPointChanged, &tools, [&] { chart.resetXRange(); });
    EXPECT_FALSE(tools.restoreBookmark(&chart, "zoom"));
    EXPECT_TRUE(chart.isAutoRange());
}

TEST(ChartToolsTest, Contract_SnapshotMappingTransformsAndConflicts)
{
    ChartDataset data;
    {
        QStandardItemModel source;
        fill(source);
        data = ChartDataset::fromModel(&source, {1, 2, 0, 3});
        source.setData(source.index(1, 0), "0");
        EXPECT_FALSE(ChartDataset::fromModel(&source, {1, 2, 0, 3}).isValid());
        EXPECT_FALSE(ChartDataset::fromModel(&source, {1, 7}).isValid());
        source.setData(source.index(1, 2), "missing");
        EXPECT_FALSE(ChartDataset::fromModel(&source, {1, 2}).isValid());
    }
    ASSERT_TRUE(data.isValid());
    ChartModel target;
    const auto sorted = data.filterY(3, 8).sortByX();
    ASSERT_TRUE(sorted.publish(&target, 0, ChartData::SortedX).success);
    EXPECT_EQ(data.size(), 6);
    EXPECT_EQ(target.rowCount(), 4);
    EXPECT_EQ(target.dataId(1), "2");
    EXPECT_EQ(target.dataId(2), "4");
    EXPECT_EQ(target.labelAt(2), "label 4");
    EXPECT_EQ(data.publish(&target, 0).error, ChartValidationResult::RevisionConflict);
    EXPECT_EQ(data.publish(&target, 1, ChartData::SortedX).error, ChartValidationResult::InvalidData);
    EXPECT_FALSE(data.filterY(4, 3).sortByX().publish(&target, 1).success);
    EXPECT_EQ(target.revision(), 1u);
    auto buckets = data.aggregateX(2, ChartDataset::Mean);
    ASSERT_TRUE(buckets.publish(&target, 1, ChartData::SortedX).success);
    EXPECT_EQ(target.rowCount(), 3);
    EXPECT_EQ(target.pointAt(0), QPointF(-2, 5));
    EXPECT_EQ(target.pointAt(1), QPointF(0, 4));
    EXPECT_EQ(target.pointAt(2), QPointF(2, 9));
    EXPECT_TRUE(target.dataId(0).isEmpty());
    EXPECT_TRUE(target.labelAt(1).isEmpty());
    for (auto op : {ChartDataset::Minimum, ChartDataset::Maximum, ChartDataset::Sum, ChartDataset::Count}) {
        ASSERT_TRUE(data.aggregateX(2, op).publish(&target, target.revision()).success);
        const double expected = op == ChartDataset::Minimum ? 1
            : op == ChartDataset::Maximum                   ? 8
            : op == ChartDataset::Sum
            ? 12
            : 3;
        EXPECT_EQ(target.pointAt(1).y(), expected);
    }
    EXPECT_FALSE(data.aggregateX(0, ChartDataset::Mean).isValid());
}

TEST(ChartToolsTest, Contract_TriangleSamplingPreservesPeakEndpointsAndIdentity)
{
    QStandardItemModel table(1000, 3);
    for (int i = 0; i < 1000; ++i) {
        table.setData(table.index(i, 0), i);
        table.setData(table.index(i, 1), i == 421 ? 95 : 5);
        table.setData(table.index(i, 2), QString::number(i));
    }
    const auto data = ChartDataset::fromModel(&table, {0, 1, 2});
    ChartModel target;
    ASSERT_TRUE(data.downsample(30).publish(&target, 0, ChartData::SortedX).success);
    EXPECT_EQ(target.rowCount(), 30);
    EXPECT_EQ(target.dataId(0), "0");
    EXPECT_EQ(target.dataId(29), "999");
    EXPECT_GE(target.rowForId("421"), 0);
    EXPECT_FALSE(data.downsample(2).isValid());
    EXPECT_EQ(data.downsample(1001).size(), 1000);
}

TEST(ChartToolsTest, Contract_WorkerBuildsTimestampSnapshotAcrossGaps)
{
    constexpr qint64 epoch = 1700000000000;
    const double gap = std::numeric_limits<double>::quiet_NaN();
    QStandardItemModel rows(101, 4);
    for (int i = 0; i < 101; ++i) {
        rows.setData(rows.index(i, 0), QDateTime::fromMSecsSinceEpoch(epoch + i));
        rows.setData(rows.index(i, 1), i == 50 ? gap : (i == 25 || i == 75 ? 99. : 1.));
        rows.setData(rows.index(i, 2), QString::number(i));
        rows.setData(rows.index(i, 3), QStringLiteral("T%1").arg(i));
    }
    const auto source = ChartDataset::fromModel(&rows, {0, 1, 2, 3});
    ASSERT_TRUE(source.isValid());
    const auto small = source.downsample(4);
    EXPECT_FALSE(small.isValid());
    EXPECT_EQ(small.toChartData().errorString(), small.errorString());
    EXPECT_FALSE(ChartData::invalid({}).isValid());
    rows.setData(rows.index(0, 0), QDateTime());
    EXPECT_FALSE(ChartDataset::fromModel(&rows, {0, 1}).isValid());
    rows.clear();
    ChartModel model;
    const auto revision = model.revision();
    const auto snapshot = std::async(std::launch::async, [source] {
        return source.filterY(0, 100).sortByX().downsample(7).toChartData(ChartData::SortedX);
    }).get();
    ASSERT_TRUE(model.replaceIfCurrent(snapshot, revision).success);
    ASSERT_EQ(model.rowCount(), 7);
    const int expected[] = {0, 25, 49, 50, 51, 75, 100};
    for (int i = 0; i < 7; ++i) {
        EXPECT_EQ(model.pointAt(i).x(), double(epoch + expected[i]));
        EXPECT_EQ(model.dataId(i), QString::number(expected[i]));
        EXPECT_EQ(model.labelAt(i), QStringLiteral("T%1").arg(expected[i]));
    }
    EXPECT_TRUE(std::isnan(model.pointAt(3).y()));
    EXPECT_EQ(model.replaceIfCurrent(snapshot, revision).error, ChartValidationResult::RevisionConflict);
}

TEST(ChartToolsTest, Contract_FiniteStatisticsPreserveGapsAndTimeTranslation)
{
    QStandardItemModel rows(73, 3);
    for (int i = 0; i < rows.rowCount(); ++i) {
        rows.setData(rows.index(i, 0), i);
        rows.setData(rows.index(i, 1), (i * i) % 17);
        rows.setData(rows.index(i, 2), QString::number(i));
    }
    const auto local = ChartDataset::fromModel(&rows, {0, 1, 2}).downsample(19).toChartData();
    for (int i = 0; i < rows.rowCount(); ++i)
        rows.setData(rows.index(i, 0), 1700000000000. + i);
    const auto utc = ChartDataset::fromModel(&rows, {0, 1, 2}).downsample(19).toChartData();
    ASSERT_EQ(utc.size(), 19);
    for (int i = 0; i < utc.size(); ++i)
        EXPECT_EQ(utc.dataId(i), local.dataId(i));
    rows.setRowCount(6);
    const double max = std::numeric_limits<double>::max(), gap = std::numeric_limits<double>::quiet_NaN();
    const double values[] = {max, -max, gap, gap, gap, 4.};
    for (int i = 0; i < rows.rowCount(); ++i)
        rows.setData(rows.index(i, 1), values[i]);
    auto data = ChartDataset::fromModel(&rows, {0, 1});
    const auto average = data.aggregateX(2, ChartDataset::Mean).toChartData();
    ASSERT_EQ(average.size(), 3);
    EXPECT_EQ(average.pointAt(0).y(), 0);
    EXPECT_TRUE(std::isnan(average.pointAt(1).y()));
    EXPECT_EQ(average.pointAt(2).y(), 4);
    EXPECT_EQ(data.aggregateX(2, ChartDataset::Count).toChartData().pointAt(2).y(), 1);
    rows.setData(rows.index(0, 1), std::numeric_limits<double>::infinity());
    EXPECT_FALSE(ChartDataset::fromModel(&rows, {0, 1}).isValid());
}

TEST(ChartToolsTest, Contract_LinkByIdAndThroughSortedProxyWithoutOwningEither)
{
    QStandardItemModel rows;
    fill(rows);
    ChartModel data;
    const auto series = ChartDataset::fromModel(&rows, {1, 2, 0, 3}).sortByX();
    ASSERT_TRUE(series.publish(&data, 0, ChartData::SortedX).success);
    ScatterChart chart;
    chart.setModel(&data);
    DataGrid grid;
    grid.setModel(&rows);
    ChartToolsSession tools;
    EXPECT_FALSE(tools.linkSelection(&chart, &grid, 0));
    ASSERT_TRUE(tools.activate());
    EXPECT_FALSE(tools.linkSelection(&chart, &grid));
    ASSERT_TRUE(tools.linkSelection(&chart, &grid, 0));
    EXPECT_FALSE(tools.linkSelection(&chart, &grid, 0));
    grid.setCurrentIndex(rows.index(0, 2));
    EXPECT_EQ(chart.currentRow(), 4);
    EXPECT_EQ(chart.currentDataId(), "0");
    chart.setCurrentPoint(0, 0);
    EXPECT_EQ(grid.currentIndex().row(), 1);
    EXPECT_EQ(grid.currentIndex().column(), 2);
    QSortFilterProxyModel proxy;
    proxy.setSourceModel(&data);
    proxy.sort(1, Qt::DescendingOrder);
    DataGrid other;
    other.setModel(&proxy);
    ASSERT_TRUE(tools.linkSelection(&chart, &other));
    other.setCurrentIndex(proxy.index(0, 0));
    QApplication::processEvents();
    EXPECT_EQ(chart.currentDataId(), "5");
    EXPECT_EQ(grid.currentIndex().row(), 5);
    ASSERT_TRUE(tools.deactivate());
    grid.setCurrentIndex(rows.index(1, 0));
    EXPECT_EQ(chart.currentDataId(), "5");
    EXPECT_EQ(chart.model(), &data);
    EXPECT_EQ(grid.model(), &rows);
    EXPECT_EQ(other.model(), &proxy);
}

TEST(ChartToolsTest, Contract_EvictionDoesNotSelectANeighbourInTheLinkedGrid)
{
    ChartModel data;
    data.setMaximumPoints(3);
    ASSERT_TRUE(data.setSamples({{0, 1}, {1, 2}, {2, 3}}, ChartData::SortedX, {"A", "B", "C"}));
    DataGrid grid;
    grid.setModel(&data);
    LineChart chart;
    chart.setModel(&data);
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    ASSERT_TRUE(tools.linkSelection(&chart, &grid));
    grid.setCurrentIndex(data.index(0, 0));
    ASSERT_EQ(chart.currentDataId(), "A");
    QSignalSpy ids(&chart, &ChartView::currentPointIdChanged);
    ASSERT_TRUE(data.appendSamples({{3, 4}}, {"D"}));
    QApplication::processEvents();
    EXPECT_EQ(chart.currentRow(), -1);
    EXPECT_FALSE(grid.currentIndex().isValid());
    ASSERT_EQ(ids.size(), 1);
    EXPECT_TRUE(ids.first().at(1).toString().isEmpty());

    grid.setCurrentIndex(data.index(1, 0));
    ASSERT_EQ(chart.currentDataId(), "C");
    data.setMaximumPoints(2);
    EXPECT_EQ(chart.currentDataId(), "C");
    EXPECT_EQ(grid.currentIndex().row(), 0);
    data.setMaximumPoints(1);
    QApplication::processEvents();
    EXPECT_EQ(chart.currentRow(), -1);
    EXPECT_FALSE(grid.currentIndex().isValid());
}

TEST(ChartToolsTest, Contract_SelectionIndexInvalidatesOnEditsAndProxyChanges)
{
    CountingTable table;
    table.setColumnCount(1);
    table.setRowCount(1024);
    for (int i = 0; i < 1024; ++i)
        table.setData(table.index(i, 0), QString::number(i));
    ChartModel data;
    ASSERT_TRUE(data.setSamples({{0, 8}, {1, 6}, {2, 7}}, ChartData::SortedX, {"8", "6", "7"}));
    ScatterChart chart;
    chart.setModel(&data);
    DataGrid grid;
    grid.setModel(&table);
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    ASSERT_TRUE(tools.linkSelection(&chart, &grid, 0));
    chart.setCurrentPoint(0, 0);
    EXPECT_EQ(grid.currentIndex().row(), 8);
    table.reads = 0;
    for (int i = 1; i <= 30; ++i)
        chart.setCurrentPoint(0, i % 3);
    EXPECT_LT(table.reads, 1024);
    table.setData(table.index(8, 0), "old");
    EXPECT_FALSE(grid.currentIndex().isValid());
    table.setData(table.index(12, 0), "8");
    EXPECT_EQ(grid.currentIndex().row(), 12);
    table.removeRow(2);
    EXPECT_EQ(grid.currentIndex().row(), 11);
    ASSERT_TRUE(tools.unlinkSelection(&grid));
    EXPECT_FALSE(tools.unlinkSelection(&grid));
    chart.setCurrentPoint(0, 1);
    EXPECT_EQ(grid.currentIndex().row(), 11);
    QSortFilterProxyModel proxy;
    proxy.setSourceModel(&data);
    proxy.setFilterKeyColumn(1);
    grid.setModel(&proxy);
    ASSERT_TRUE(tools.linkSelection(&chart, &grid));
    proxy.sort(1);
    EXPECT_EQ(grid.currentIndex().row(), 0);
    proxy.setFilterFixedString("7");
    QApplication::processEvents();
    EXPECT_FALSE(grid.currentIndex().isValid());
    EXPECT_EQ(chart.currentDataId(), "6");
    proxy.setFilterFixedString("");
    QApplication::processEvents();
    EXPECT_EQ(grid.currentIndex().row(), 0);
    EXPECT_EQ(chart.currentDataId(), "6");
}

TEST(ChartToolsTest, Contract_MissingSelectionIndexesOnlyNewRowsAndTracksEditsImmediately)
{
    CountingTable table;
    table.setColumnCount(2);
    DataGrid grid;
    grid.setModel(&table);
    ChartModel model;
    ASSERT_TRUE(model.setSamples({{0, 1}, {1, 2}}, ChartData::SortedX, {"wanted", "12"}));
    ScatterChart chart;
    chart.setModel(&model);
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    ASSERT_TRUE(tools.linkSelection(&chart, &grid, 0));
    chart.setCurrentPoint(0, 0);
    constexpr int count = 400;
    table.reads = 0;
    for (int row = 0; row < count; ++row)
        table.appendRow(new QStandardItem(QString::number(row)));
    EXPECT_LE(table.reads, 2 * count);
    EXPECT_FALSE(grid.currentIndex().isValid());
    table.appendRow(new QStandardItem("wanted"));
    EXPECT_EQ(grid.currentIndex().row(), count);
    chart.setCurrentPoint(0, 1);
    EXPECT_EQ(grid.currentIndex().row(), 12);
    chart.setCurrentPoint(0, 0);
    EXPECT_EQ(grid.currentIndex().row(), count);
    table.setData(table.index(count, 0), "other");
    EXPECT_FALSE(grid.currentIndex().isValid());
    table.reads = 0;
    for (int row = 0; row < count; ++row)
        table.setData(table.index(row, 0), QString::number(row + 1000));
    EXPECT_LE(table.reads, 2 * count);
    table.setData(table.index(15, 0), "wanted");
    EXPECT_EQ(grid.currentIndex().row(), 15);
    table.insertRow(0, new QStandardItem("12"));
    EXPECT_EQ(grid.currentIndex().row(), 16);
    chart.setCurrentPoint(0, 1);
    EXPECT_EQ(grid.currentIndex().row(), 0);
    table.removeRow(0);
    chart.setCurrentPoint(0, 0);
    EXPECT_EQ(grid.currentIndex().row(), 15);
    ASSERT_TRUE(tools.unlinkSelection(&grid));
    table.reads = 0;
    table.appendRow(new QStandardItem("end"));
    EXPECT_EQ(table.reads, 0);
}

TEST(ChartToolsTest, Contract_ReleaseOneChartAndKeepOtherLinksAndTools)
{
    LineChart a, b, c;
    ChartToolsSession tools, other;
    ASSERT_TRUE(tools.activate());
    ASSERT_TRUE(other.activate());
    ASSERT_TRUE(tools.linkXAxis({&a, &b, &c}));
    ASSERT_TRUE(tools.enableBrush(&b));
    a.setXRange(2, 8);
    EXPECT_TRUE(tools.unlinkXAxis(&b));
    EXPECT_FALSE(tools.unlinkXAxis(&b));
    a.setXRange(3, 5);
    EXPECT_EQ(c.minimumX(), 3);
    EXPECT_EQ(b.minimumX(), 2);
    EXPECT_TRUE(tools.brushX(&b, 1, 2));
    EXPECT_FALSE(other.enableBrush(&b));
    EXPECT_TRUE(tools.enableBrush(&b, false));
    EXPECT_TRUE(other.enableBrush(&b));
    EXPECT_TRUE(tools.unlinkXAxis(&a));
    EXPECT_TRUE(other.linkXAxis({&a, &c}));
    auto* transient = new LineChart;
    EXPECT_FALSE(tools.linkXAxis({transient, &b}));
    ASSERT_TRUE(other.enableBrush(&b, false));
    ASSERT_TRUE(tools.linkXAxis({transient, &b}));
    delete transient;
    EXPECT_TRUE(other.enableBrush(&b));
}

TEST(ChartToolsTest, Contract_XLinksBrushAndDetachOnStop)
{
    ChartModel data;
    data.setPoints({{0, 1}, {4, 5}, {8, 9}});
    LineChart a;
    ScatterChart b;
    PieChart pie;
    a.setModel(&data);
    b.setModel(&data);
    a.resize(600, 360);
    a.show();
    a.grab();
    ChartToolsSession session;
    QSignalSpy changes(&session, &ChartToolsSession::activeChanged);
    ASSERT_TRUE(session.activate());
    ASSERT_TRUE(session.activate());
    EXPECT_EQ(changes.count(), 1);
    EXPECT_FALSE(session.linkXAxis({&a, &pie}));
    EXPECT_FALSE(session.linkXAxis({&a, &a}));
    EXPECT_FALSE(session.enableBrush(&pie));
    EXPECT_FALSE(session.brushX(&a, 1, 4));
    ASSERT_TRUE(session.enableBrush(&a));
    ASSERT_TRUE(session.linkXAxis({&a, &b}));
    QSignalSpy changed(&b, &ChartView::xRangeChanged);
    QSignalSpy brushed(&session, &ChartToolsSession::rangeBrushed);
    ASSERT_TRUE(session.brushX(&a, 1, 7));
    EXPECT_EQ(changed.count(), 1);
    EXPECT_EQ(b.minimumX(), 1);
    b.resetXRange();
    EXPECT_TRUE(a.isAutoRange());
    a.grab();
    const auto plot = a.plotRect();
    const auto start = QPointF(plot.left() + plot.width() * .25, plot.center().y()).toPoint();
    const auto finish = QPointF(plot.left() + plot.width() * .75, plot.center().y()).toPoint();
    QTest::mousePress(&a, Qt::LeftButton, Qt::ShiftModifier, start);
    QTest::keyClick(&a, Qt::Key_Escape);
    QTest::mouseRelease(&a, Qt::LeftButton, Qt::ShiftModifier, finish);
    EXPECT_TRUE(a.isAutoRange());
    QTest::mousePress(&a, Qt::LeftButton, Qt::ShiftModifier, finish);
    QTest::mouseRelease(&a, Qt::LeftButton, Qt::ShiftModifier, start);
    EXPECT_NEAR(b.minimumX(), 2, .05);
    EXPECT_NEAR(b.maximumX(), 6, .05);
    EXPECT_EQ(brushed.count(), 2);
    EXPECT_EQ(a.currentRow(), -1);
    ASSERT_TRUE(session.deactivate());
    EXPECT_EQ(changes.count(), 2);
    b.resetXRange();
    EXPECT_FALSE(a.isAutoRange());
    ASSERT_TRUE(session.activate());
    EXPECT_TRUE(session.linkXAxis({&b, &a}));
    EXPECT_TRUE(a.isAutoRange());
    EXPECT_FALSE(session.brushX(&a, 1, 2));
}

TEST(ChartToolsTest, Contract_BrushHidesTheReadoutWithoutLosingTheCursor)
{
    ChartModel model;
    ASSERT_TRUE(model.setSamples({{0, 1}, {2, 4}, {4, 7}}, ChartData::SortedX, {"a", "b", "c"}));
    ScatterChart chart;
    chart.resize(540, 340);
    chart.setModel(&model);
    ChartToolsSession session;
    ASSERT_TRUE(session.activate());
    ASSERT_TRUE(session.enableBrush(&chart));
    chart.show();
    chart.grab();
    chart.setCurrentPoint(0, 1);
    auto* popup = chart.findChild<fluent::dialogs_flyouts::Popup*>();
    ASSERT_TRUE(popup && popup->isOpen());
    const auto center = chart.plotRect().center().toPoint();
    QTest::mousePress(&chart, Qt::LeftButton, Qt::ShiftModifier, center);
    EXPECT_FALSE(popup->isOpen());
    EXPECT_EQ(chart.currentDataId(), "b");
    QTest::keyClick(&chart, Qt::Key_Escape);
    QTest::mouseRelease(&chart, Qt::LeftButton, Qt::ShiftModifier, center);
    EXPECT_TRUE(chart.isAutoRange());
    chart.setCurrentPoint(0, 2);
    EXPECT_TRUE(popup->isOpen());
}

TEST(ChartToolsTest, Contract_OverlayPaintUsesCachedProjectionAndRestoresPixels)
{
    ScatterChart chart;
    ChartModel data;
    data.setPoints({{0, 12}, {1, 10}, {2, 16}, {3, 13}});
    chart.setModel(&data);
    chart.setYRange(0, 20);
    chart.resize(540, 340);
    chart.show();
    QApplication::processEvents();
    const auto base = chart.grab().toImage();
    const auto count = chart.projectionBuildCount();
    {
        ChartToolsSession session;
        ASSERT_TRUE(session.activate());
        EXPECT_FALSE(session.setVisualMap(&chart, 0, 0, Qt::red, Qt::blue));
        EXPECT_FALSE(session.addThreshold(&chart, std::numeric_limits<double>::infinity(), "bad"));
        ASSERT_TRUE(session.setVisualMap(&chart, 0, 15, Qt::red, Qt::blue));
        const auto mapped = chart.grab().toImage();
        EXPECT_NE(mapped, base);
        EXPECT_TRUE(session.addThreshold(&chart, 10, "Limit"));
        EXPECT_TRUE(session.addTrendLine(&chart));
        EXPECT_TRUE(session.addAnnotation(&chart, {2, 16}, "Peak"));
        EXPECT_NE(mapped, chart.grab().toImage());
        EXPECT_EQ(count, chart.projectionBuildCount());
        session.clearMarks(&chart);
        EXPECT_EQ(chart.grab().toImage(), base);
        ASSERT_TRUE(session.addThreshold(&chart, 11, "Other"));
    }
    EXPECT_EQ(chart.grab().toImage(), base);
}

TEST(ChartToolsTest, Contract_VisibleChartCanLeaveALiveDashboard)
{
    QWidget panel;
    panel.resize(640, 400);
    ChartToolsSession tools(&panel);
    ASSERT_TRUE(tools.activate());
    panel.show();
    for (const bool child : {false, true}) {
        auto* chart = new ScatterChart(child ? &panel : nullptr);
        chart->resize(520, 320);
        auto* model = new ChartModel(chart);
        model->setPoints({{0, 2}, {1, 5}, {2, 3}});
        chart->setModel(model);
        ASSERT_TRUE(tools.enableBrush(chart));
        chart->show();
        QApplication::processEvents();
        ASSERT_TRUE(chart->isVisible());
        QTest::mouseMove(chart, chart->plotRect().center().toPoint());
        QPointer<ChartView> guard(chart);
        chart->deleteLater();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        EXPECT_FALSE(guard);
        EXPECT_TRUE(tools.isActive());
    }
    EXPECT_TRUE(tools.deactivate());
}

TEST(ChartToolsTest, Contract_BrushUsesChangedBoundsBeforeFirstRepaint)
{
    LineChart chart;
    ChartModel data;
    data.setPoints({{0, 0}, {5, 5}, {10, 10}});
    chart.setModel(&data);
    chart.resize(600, 360);
    chart.show();
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    ASSERT_TRUE(tools.enableBrush(&chart));
    chart.grab();
    const auto plot = chart.plotRect();
    chart.setXRange(2, 6);
    const auto first = QPointF(plot.left() + plot.width() / 4, plot.center().y()).toPoint();
    const auto last = QPointF(plot.left() + plot.width() * 3 / 4, plot.center().y()).toPoint();
    QTest::mousePress(&chart, Qt::LeftButton, Qt::ShiftModifier, first);
    QTest::mouseRelease(&chart, Qt::LeftButton, Qt::ShiftModifier, last);
    EXPECT_NEAR(chart.minimumX(), 3, 0.01);
    EXPECT_NEAR(chart.maximumX(), 5, 0.01);
    QTest::mousePress(&chart, Qt::LeftButton, Qt::ShiftModifier, first);
    chart.setXRange(0, 4);
    QTest::mouseRelease(&chart, Qt::LeftButton, Qt::ShiftModifier, last);
    EXPECT_EQ(chart.minimumX(), 0);
    EXPECT_EQ(chart.maximumX(), 4);
}

TEST(ChartToolsTest, Contract_EmptyIntervalPaintsReferenceMarksAndOnlyLiveBrush)
{
    ChartModel data;
    ASSERT_TRUE(data.setSamples({{0, 12}, {1, 17}, {10, 22}, {11, 11}}, ChartData::InputOrder));
    ScatterChart chart;
    chart.setModel(&data);
    chart.setLegendVisible(false);
    chart.setXRange(3, 8);
    chart.setYRange(0, 30);
    chart.resize(640, 360);
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    ASSERT_TRUE(tools.enableBrush(&chart));
    chart.show();
    const auto blank = chart.exportImage();
    ASSERT_FALSE(blank.isNull());
    ASSERT_EQ(chart.renderedPointCount(), 0);
    ASSERT_TRUE(tools.addThreshold(&chart, 15, "Limit"));
    const auto threshold = chart.exportImage();
    EXPECT_NE(threshold, blank);
    ASSERT_TRUE(tools.addAnnotation(&chart, {5, 22}, "Gap note"));
    const auto marked = chart.exportImage();
    EXPECT_NE(marked, threshold);
    const auto plot = chart.plotRect();
    const auto start = QPointF(plot.left() + .2 * plot.width(), plot.center().y()).toPoint();
    const auto end = QPointF(plot.left() + .8 * plot.width(), plot.center().y()).toPoint();
    const auto before = chart.grab().toImage();
    QSignalSpy brushed(&tools, &ChartToolsSession::rangeBrushed);
    QTest::mousePress(&chart, Qt::LeftButton, Qt::ShiftModifier, start);
    QMouseEvent move(QEvent::MouseMove, end, chart.mapToGlobal(end), Qt::NoButton, Qt::LeftButton, Qt::ShiftModifier);
    QApplication::sendEvent(&chart, &move);
    EXPECT_NE(chart.grab().toImage(), before);
    EXPECT_EQ(chart.exportImage(), marked);
    QTest::mouseRelease(&chart, Qt::LeftButton, Qt::ShiftModifier, end);
    EXPECT_EQ(brushed.count(), 1);
    EXPECT_NEAR(chart.minimumX(), 4, .02);
    EXPECT_NEAR(chart.maximumX(), 7, .02);
    chart.setLoading(true);
    const auto loading = chart.exportImage();
    tools.clearMarks(&chart);
    EXPECT_EQ(loading, chart.exportImage());
    QTest::mousePress(&chart, Qt::LeftButton, Qt::ShiftModifier, start);
    QTest::mouseRelease(&chart, Qt::LeftButton, Qt::ShiftModifier, end);
    EXPECT_EQ(brushed.count(), 1);
}

TEST(ChartToolsTest, Contract_AnnotationRingSurvivesBothPlotEdges)
{
    ChartModel data;
    ASSERT_TRUE(data.setPoints({{0, 2}, {10, 8}}));
    ScatterChart chart;
    chart.setModel(&data);
    chart.resize(640, 360);
    chart.setXRange(0, 10);
    chart.setYRange(0, 10);
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    const auto plain = chart.exportImage();
    const auto plot = chart.plotRect();
    ASSERT_TRUE(tools.addAnnotation(&chart, {0, 5}, "Start"));
    ASSERT_TRUE(tools.addAnnotation(&chart, {10, 5}, "End"));
    const auto marked = chart.exportImage();
    for (qreal x : {plot.left() - 6, plot.right() + 6}) {
        const QRect edge(qRound(x) - 2, qRound(plot.center().y()) - 3, 4, 6);
        ASSERT_TRUE(plain.rect().contains(edge));
        EXPECT_NE(plain.copy(edge), marked.copy(edge));
    }
}

TEST(ChartToolsTest, Contract_ChangingDefaultVisualMapKeepsSeriesOverrides)
{
    ChartModel low, high;
    ASSERT_TRUE(low.setPoints({{1, 3}, {2, 3}, {3, 3}}));
    ASSERT_TRUE(high.setPoints({{1, 7}, {2, 7}, {3, 7}}));
    ScatterChart chart;
    chart.addSeries(&low);
    chart.addSeries(&high);
    chart.resize(640, 360);
    chart.setYRange(0, 10);
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    ASSERT_TRUE(tools.setVisualMap(&chart, 0, 10, Qt::red, Qt::red));
    const auto uniform = chart.exportImage();
    ASSERT_TRUE(tools.setVisualMap(&chart, 0, 10, Qt::green, Qt::green, 0));
    const auto mixed = chart.exportImage();
    ASSERT_NE(mixed, uniform);
    tools.clearVisualMap(&chart);
    ASSERT_TRUE(tools.setVisualMap(&chart, 0, 10, Qt::green, Qt::green, 0));
    ASSERT_TRUE(tools.setVisualMap(&chart, 0, 10, Qt::red, Qt::red, -1));
    EXPECT_EQ(chart.exportImage(), mixed);
    tools.clearVisualMap(&chart, 0);
    EXPECT_EQ(chart.exportImage(), uniform);
}

TEST(ChartToolsTest, Contract_ExportIncludesStaticMarksButOmitsGuidesAndSelection)
{
    ScatterChart chart;
    ChartModel data;
    data.setPoints({{0, 0}, {5, 5}, {10, 10}});
    chart.setModel(&data);
    chart.setYRange(0, 10);
    chart.resize(600, 360);
    chart.show();
    const auto plain = chart.exportImage();
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    ASSERT_TRUE(tools.setVisualMap(&chart, 0, 10, Qt::green, Qt::red));
    const auto colored = chart.exportImage();
    EXPECT_NE(plain, colored);
    ASSERT_TRUE(tools.addThreshold(&chart, 3, "Limit"));
    const auto threshold = chart.exportImage();
    EXPECT_NE(threshold, colored);
    ASSERT_TRUE(tools.addAnnotation(&chart, {6, 7}, "Alert"));
    const auto annotated = chart.exportImage();
    EXPECT_NE(annotated, threshold);
    ASSERT_TRUE(tools.addTrendLine(&chart));
    const auto trend = chart.exportImage();
    EXPECT_NE(trend, annotated);
    chart.setCurrentPoint(0, 1);
    EXPECT_EQ(chart.exportImage(), trend);
    EXPECT_EQ(QImage::fromData(chart.exportPng()).convertToFormat(trend.format()), trend);
    EXPECT_TRUE(tools.deactivate());
    EXPECT_EQ(chart.exportImage(), plain);
}

TEST(ChartToolsTest, Contract_ScatterOverridesAreScopedAndSelectionStaysAboveColor)
{
    ScatterChart chart;
    ChartModel a, b;
    a.setPoints({{0, 0}, {5, 5}, {10, 10}});
    b.setPoints({{7, 3}});
    ASSERT_TRUE(chart.addSeries(&a));
    ASSERT_TRUE(chart.addSeries(&b));
    chart.setYRange(0, 10);
    chart.resize(600, 360);
    chart.show();
    chart.setCurrentPoint(0, 1);
    ChartToolsSession tools;
    ASSERT_TRUE(tools.activate());
    const auto plain = chart.exportImage();
    const auto middle = chart.plotRect().center();
    const auto sampleCenter = [&]() {
        const auto image = chart.grab().toImage();
        return image.pixelColor((middle * image.devicePixelRatio()).toPoint());
    };
    const auto selected = sampleCenter();
    EXPECT_FALSE(tools.setVisualMap(&chart, 0, 10, Qt::red, Qt::blue, 2));
    ASSERT_TRUE(tools.setVisualMap(&chart, 0, 10, Qt::red, Qt::blue, 1));
    const auto scoped = chart.exportImage();
    EXPECT_NE(scoped, plain);
    EXPECT_EQ(scoped.pixelColor(middle.toPoint()), plain.pixelColor(middle.toPoint()));
    ASSERT_TRUE(tools.setVisualMap(&chart, 0, 10, Qt::green, Qt::red, 0));
    EXPECT_NE(scoped, chart.exportImage());
    EXPECT_EQ(selected, sampleCenter());
    tools.clearVisualMap(&chart, 0);
    EXPECT_EQ(scoped, chart.exportImage());
    tools.clearVisualMap(&chart);
    EXPECT_EQ(plain, chart.exportImage());
    const auto saved = fluent::FluentElement::currentTheme();
    fluent::FluentElement::setTheme(fluent::FluentElement::Dark);
    EXPECT_TRUE(tools.setVisualMap(&chart, 0, 10, Qt::black, Qt::black));
    const auto dark = chart.exportImage();
    EXPECT_NE(dark.pixelColor(chart.plotRect().center().toPoint()), QColor(Qt::black));
    fluent::FluentElement::setTheme(fluent::FluentElement::HighContrast);
    const auto high = chart.exportImage();
    tools.clearVisualMap(&chart);
    EXPECT_EQ(high, chart.exportImage());
    fluent::FluentElement::setTheme(saved);
}

TEST(ChartToolsTest, Contract_DroppedSeriesReleasesTheExtensionSlot)
{
    ChartModel a, b;
    ScatterChart chart;
    chart.setModel(&a);
    ChartToolsSession first, second;
    ASSERT_TRUE(first.activate());
    ASSERT_TRUE(second.activate());
    ASSERT_TRUE(first.setVisualMap(&chart, 0, 10, Qt::blue, Qt::red, 0));
    ASSERT_TRUE(first.addTrendLine(&chart));
    EXPECT_FALSE(second.enableBrush(&chart));
    chart.setModel(&b);
    EXPECT_TRUE(second.enableBrush(&chart));
    EXPECT_TRUE(first.deactivate());
    EXPECT_TRUE(second.brushX(&chart, 1, 3));
}

TEST(ChartToolsTest, Contract_TeardownDuringLinkedSignalStopsCallbacks)
{
    LineChart a, b, c;
    ChartToolsSession session;
    ASSERT_TRUE(session.activate());
    ASSERT_TRUE(session.linkXAxis({&a, &b, &c}));
    QObject::connect(&b, &ChartView::xRangeChanged, &session, [&] { session.deactivate(); });
    a.setXRange(2, 3);
    EXPECT_FALSE(session.isActive());
    EXPECT_TRUE(c.isAutoRange());
    QPointer<ChartToolsSession> owned = new ChartToolsSession;
    ASSERT_TRUE(owned->activate());
    auto* shortLived = new ScatterChart;
    EXPECT_TRUE(owned->enableBrush(shortLived));
    delete shortLived;
    EXPECT_TRUE(owned->deactivate());
    delete owned.data();
    EXPECT_FALSE(owned);
}
} // namespace
