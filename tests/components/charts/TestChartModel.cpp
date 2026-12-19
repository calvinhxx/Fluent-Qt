#include <gtest/gtest.h>
#include <QAbstractItemModelTester>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <future>
#include <cmath>
#include <limits>
#include "components/charts/ChartModel.h"

using namespace fluent::charts;

TEST(ChartModelTest, Contract_IdentifiedSamplesPreserveOrderAndValidateBeforeEviction)
{
    ChartModel model;
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::Warning);
    model.setMaximumPoints(3);
    const QVector<QPointF> points{{8, 2}, {2, 5}, {4, 3}};
    EXPECT_FALSE(model.setPoints(points));
    EXPECT_FALSE(model.setSamples(points, ChartData::SortedX, {"a", "b", "c"}));
    EXPECT_FALSE(model.setSamples(points, ChartData::InputOrder, {"a", "a", "c"}));
    EXPECT_FALSE(model.setSamples(points, ChartData::InputOrder, {"a", "", "c"}));
    EXPECT_FALSE(model.setSamples(points, ChartData::InputOrder, {"a", "b"}));
    EXPECT_EQ(model.revision(), 0u);
    ASSERT_TRUE(model.setSamples(points, ChartData::InputOrder, {"a", "b", "c"}, {"same", "same", "same"}));
    const auto held = model.dataSnapshot();
    EXPECT_EQ(held.order(), ChartData::InputOrder);
    EXPECT_EQ(held.pointAt(0), points[0]);
    EXPECT_EQ(held.minimumX(), 2);
    EXPECT_EQ(held.maximumX(), 8);
    EXPECT_EQ(held.lowerBound(4), -1);
    EXPECT_EQ(held.upperBound(4), -1);
    EXPECT_EQ(held.rowForId("b"), 1);
    EXPECT_EQ(held.rowForId("same"), -1);
    QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
    EXPECT_FALSE(model.appendPoints({{3, 2}}));
    EXPECT_FALSE(model.appendSamples({{1, 6}}, {"c"}));
    EXPECT_FALSE(model.appendSamples({{1, 6}, {7, 3}}, {"d", "d"}));
    EXPECT_FALSE(model.appendSamples({{std::numeric_limits<double>::infinity(), 6}}, {"d"}));
    EXPECT_EQ(model.revision(), held.revision());
    EXPECT_EQ(removed.count(), 0);
    ASSERT_TRUE(model.appendSamples({{1, 6}}, {"d"}));
    EXPECT_EQ(model.minimumX(), 1);
    EXPECT_EQ(model.maximumX(), 4);
    EXPECT_EQ(model.rowForId("a"), -1);
    EXPECT_EQ(model.rowForId("b"), 0);
    EXPECT_EQ(model.dataId(2), "d");
    EXPECT_EQ(held.dataId(0), "a");
    EXPECT_EQ(held.rowForId("b"), 1);
    EXPECT_EQ(held.maximumX(), 8);
    ASSERT_TRUE(model.appendSamples({{4, 1}, {8, 2}, {-2, 4}, {1, 1}}, {"e", "f", "g", "h"}));
    EXPECT_EQ(model.order(), ChartData::InputOrder);
    EXPECT_EQ(model.dataId(0), "f");
    EXPECT_EQ(model.rowForId("e"), -1);
    EXPECT_EQ(model.minimumX(), -2);
    EXPECT_EQ(model.maximumX(), 8);
    model.setMaximumPoints(2);
    EXPECT_EQ(model.dataId(0), "g");
    EXPECT_EQ(model.rowForId("h"), 1);
    EXPECT_EQ(model.maximumX(), 1);
    model.clear();
    EXPECT_EQ(model.order(), ChartData::InputOrder);
    EXPECT_TRUE(model.appendPoints({{4, 3}, {1, 5}}));
    EXPECT_TRUE(model.setPoints({{2, 0}, {3, 4}}));
    EXPECT_EQ(model.order(), ChartData::SortedX);
    EXPECT_FALSE(model.appendPoints({{1, 5}}));
}

TEST(ChartModelTest, Contract_IdIndexSurvivesCompactionAndCapacityLimitedSnapshotPublication)
{
    ChartModel model;
    model.setMaximumPoints(64);
    QVector<QPointF> points;
    QStringList ids;
    for (int i = 0; i < 100; ++i) {
        points.append({double(i), 1});
        ids.append(QString::number(i));
    }
    ASSERT_TRUE(model.setSamples(points, ChartData::SortedX, ids, ids));
    EXPECT_EQ(model.rowForId("36"), 0);
    EXPECT_EQ(model.labelAt(0), "36");
    for (int i = 100; i < 4300; ++i)
        ASSERT_TRUE(model.appendSamples({{double(i), 5}}, {QString::number(i)}));
    EXPECT_EQ(model.rowForId("4235"), -1);
    for (int row = 0; row < 64; ++row) {
        EXPECT_EQ(model.rowForId(QString::number(row + 4236)), row);
        EXPECT_EQ(model.dataId(row), QString::number(row + 4236));
        EXPECT_EQ(model.pointAt(row).x(), row + 4236);
    }
}

TEST(ChartModelTest, Contract_RevisionIsModelLocalAndRejectsStaleOrReentrantWrites)
{
    ChartModel model;
    model.setMaximumPoints(2);
    QSignalSpy revisions(&model, &ChartModel::revisionChanged);
    QObject::connect(&model, &ChartModel::revisionChanged, &model, [&](quint64 current) {
        EXPECT_EQ(current, model.dataSnapshot().revision());
        EXPECT_EQ(model.replaceIfCurrent(ChartData(), current).error, ChartValidationResult::Busy);
        EXPECT_FALSE(model.appendPoints({{100, 1}}));
    });
    const auto initial = ChartData::fromPoints({{0, 4}, {1, 8}});
    ASSERT_TRUE(model.replaceIfCurrent(initial, 0).success);
    const auto held = model.dataSnapshot();
    EXPECT_EQ(initial.revision(), 0u);
    EXPECT_EQ(held.revision(), 1u);
    EXPECT_TRUE(model.setDataSnapshot(held));
    EXPECT_TRUE(model.appendPoints({}));
    EXPECT_EQ(revisions.count(), 1);
    ASSERT_TRUE(model.appendPoints({{2, 10}}));
    EXPECT_EQ(revisions.count(), 2);
    EXPECT_EQ(model.revision(), 2u);
    EXPECT_EQ(held.maximumX(), 1);
    const auto conflict = model.replaceIfCurrent(initial, held.revision());
    EXPECT_FALSE(conflict.success);
    EXPECT_EQ(conflict.error, ChartValidationResult::RevisionConflict);
    EXPECT_EQ(conflict.path, "/revision");
    EXPECT_EQ(model.maximumX(), 2);
    const auto bad = ChartData::fromPoints({{3, 1}, {1, 4}});
    EXPECT_EQ(model.replaceIfCurrent(bad, 2).error, ChartValidationResult::InvalidData);
    EXPECT_EQ(model.revision(), 2u);
    auto worker = std::async(std::launch::async, [&] { return model.replaceIfCurrent(held, 2); });
    EXPECT_EQ(worker.get().error, ChartValidationResult::WrongThread);
    ChartModel other;
    ASSERT_TRUE(other.setDataSnapshot(model.dataSnapshot()));
    EXPECT_EQ(other.revision(), 1u);
    EXPECT_EQ(model.revision(), 2u);
    model.setMaximumPoints(1);
    EXPECT_EQ(model.revision(), 3u);
    model.setMaximumPoints(4);
    EXPECT_EQ(model.revision(), 3u);
    model.clear();
    model.clear();
    EXPECT_EQ(revisions.count(), 4);
}

TEST(ChartModelTest, Contract_TableSignalsValidationAndCallerSnapshots)
{
    ChartModel model;
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::Fatal);
    QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
    QSignalSpy inserts(&model, &QAbstractItemModel::rowsInserted);
    EXPECT_TRUE(model.setPoints({{0, 2}, {1, 4}}, {"A", "B"}));
    EXPECT_EQ(resets.count(), 1);
    EXPECT_EQ(model.data(model.index(1, 1)).toDouble(), 4);
    EXPECT_EQ(model.headerData(0, Qt::Vertical).toString(), "A");
    const auto snapshot = model.dataSnapshot();
    EXPECT_FALSE(model.setPoints({{2, 4}, {1, 3}}));
    EXPECT_FALSE(model.appendPoints({{0, 9}}));
    EXPECT_FALSE(model.setPoints({{0, 1}}, {"A", "B"}));
    EXPECT_EQ(model.rowCount(), 2);
    EXPECT_EQ(resets.count(), 1);
    EXPECT_TRUE(model.appendPoints({{2, -8}, {3, 12}}, {"C", "D"}));
    EXPECT_EQ(inserts.count(), 1);
    EXPECT_EQ(inserts.first()[1].toInt(), 2);
    EXPECT_EQ(inserts.first()[2].toInt(), 3);
    EXPECT_EQ(snapshot.size(), 2);
    EXPECT_EQ(snapshot.maximumY(), 4);
    EXPECT_EQ(model.minimumY(), -8);
    EXPECT_EQ(model.maximumY(), 12);
    QSignalSpy names(&model, &ChartModel::nameChanged);
    model.setName("Requests");
    model.setName("Requests");
    EXPECT_EQ(names.count(), 1);
    EXPECT_EQ(model.headerData(1, Qt::Horizontal).toString(), "Requests");
}

TEST(ChartModelTest, Contract_MillionPointsKeepPeaksAndBoundEveryProjection)
{
    auto future = std::async(std::launch::async, [] {
        QVector<QPointF> points;
        points.reserve(1000000);
        for (int i = 0; i < 1000000; ++i)
            points.append({double(i), std::sin(i * 0.01)});
        points[500123].setY(10000);
        points[700012].setY(-9000);
        return ChartData::fromPoints(points);
    });
    const auto snapshot = future.get();
    ASSERT_TRUE(snapshot.isValid());
    ChartModel model;
    ASSERT_TRUE(model.setDataSnapshot(snapshot));
    QElapsedTimer timer;
    timer.start();
    for (int budget : {16, 32, 100, 1000, 4096}) {
        const auto rows = model.sampledRows(0, model.rowCount(), budget);
        EXPECT_LE(rows.size(), budget);
        EXPECT_TRUE(rows.contains(500123));
        EXPECT_TRUE(rows.contains(700012));
        EXPECT_EQ(rows.first(), 0);
        EXPECT_EQ(rows.last(), 999999);
    }
    const auto rows = model.sampledRows(model.lowerBound(500000), model.upperBound(501000), 200);
    EXPECT_TRUE(rows.contains(500123));
    EXPECT_FALSE(rows.contains(700012));
    for (int row : rows)
        EXPECT_TRUE(row >= 500000 && row <= 501000);
    ::testing::Test::RecordProperty("million_point_queries_us", timer.nsecsElapsed() / 1000);
}

TEST(ChartModelTest, Contract_AppendUpdatesIndexAcrossBlockAndTreeBoundaries)
{
    ChartModel model;
    QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
    QSignalSpy inserts(&model, &QAbstractItemModel::rowsInserted);
    for (int batch = 0; batch < 160; ++batch) {
        QVector<QPointF> points;
        for (int j = 0; j < 73; ++j) {
            const int row = batch * 73 + j;
            points.append({double(row), double(row % 2 ? -row : row)});
        }
        ASSERT_TRUE(model.appendPoints(points));
        const auto all = model.dataSnapshot();
        const auto sampled = all.sampledRows(0, all.size(), 64);
        EXPECT_TRUE(sampled.contains(all.size() - 1));
        EXPECT_DOUBLE_EQ(all.maximumY(), all.size() % 2 ? all.size() - 1 : all.size() - 2);
        EXPECT_DOUBLE_EQ(all.minimumY(), all.size() % 2 ? -(all.size() - 2) : -(all.size() - 1));
    }
    EXPECT_EQ(resets.count(), 0);
    EXPECT_EQ(inserts.count(), 160);
}

TEST(ChartModelTest, Contract_GapsExtremeValuesAndAggregates)
{
    QVector<QPointF> points;
    for (int i = 0; i < 10000; ++i)
        points.append({double(i), i % 31 ? double(i % 7) : std::numeric_limits<double>::quiet_NaN()});
    const auto data = ChartData::fromPoints(points);
    for (int budget : {16, 24, 32, 128, 1024}) {
        const auto rows = data.sampledRows(0, data.size(), budget);
        EXPECT_LE(rows.size(), budget);
        EXPECT_TRUE(rows.contains(-1));
    }
    const auto huge = ChartData::fromPoints({{0, 1e308}, {1, 1e308}, {2, -1e308}});
    EXPECT_NEAR(huge.mean(0, 3) / 1e308, 1.0 / 3, 1e-12);
    EXPECT_DOUBLE_EQ(huge.positiveFraction(0, 1), 0.5);
    EXPECT_DOUBLE_EQ(huge.positiveFraction(2, 3), 0);
    EXPECT_TRUE(std::isnan(data.mean(0, 0)));
    EXPECT_FALSE(ChartData::fromPoints({{std::numeric_limits<double>::infinity(), 2}}).isValid());
    EXPECT_FALSE(ChartData::fromPoints({{0, std::numeric_limits<double>::infinity()}}).isValid());
}

TEST(ChartModelTest, Contract_ReentrantMutationsCannotNestQtModelTransactions)
{
    ChartModel model;
    bool nested = true;
    QObject::connect(&model, &QAbstractItemModel::rowsAboutToBeInserted, &model, [&] {
        nested = model.appendPoints({{1, 3}});
    });
    ASSERT_TRUE(model.appendPoints({{0, 2}}));
    EXPECT_FALSE(nested);
    EXPECT_EQ(model.rowCount(), 1);
    QObject::connect(&model, &QAbstractItemModel::modelAboutToBeReset, &model, [&] {
        nested = model.setPoints({{1, 7}});
    });
    ASSERT_TRUE(model.setPoints({{2, 4}}));
    EXPECT_FALSE(nested);
    EXPECT_EQ(model.pointAt(0), QPointF(2, 4));
    QSignalSpy headers(&model, &QAbstractItemModel::headerDataChanged);
    model.setName("Values");
    model.setName("Values");
    EXPECT_EQ(headers.count(), 1);
    EXPECT_EQ(model.headerData(1, Qt::Horizontal).toString(), "Values");
}

TEST(ChartModelTest, Contract_SlidingWindowEvictionSnapshotsAndCompaction)
{
    ChartModel model;
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::Fatal);
    QSignalSpy maxSpy(&model, &ChartModel::maximumPointsChanged);
    QSignalSpy removes(&model, &QAbstractItemModel::rowsRemoved);
    QSignalSpy inserts(&model, &QAbstractItemModel::rowsInserted);
    QSignalSpy resets(&model, &QAbstractItemModel::modelReset);

    model.setMaximumPoints(-5);
    model.setMaximumPoints(0);
    EXPECT_EQ(model.maximumPoints(), 0);
    EXPECT_EQ(maxSpy.count(), 0);

    model.setMaximumPoints(4);
    EXPECT_EQ(model.maximumPoints(), 4);
    EXPECT_EQ(maxSpy.count(), 1);
    model.setMaximumPoints(4);
    EXPECT_EQ(maxSpy.count(), 1);

    // Non-empty single batch >= maximumPoints on empty model uses rowsInserted for initial tail.
    QVector<QPointF> batch6;
    QStringList labels6;
    for (int i = 0; i < 6; ++i) {
        batch6.append({double(i), double((i + 1) * 10)});
        labels6.append(QStringLiteral("L%1").arg(i));
    }
    ASSERT_TRUE(model.appendPoints(batch6, labels6));
    EXPECT_EQ(resets.count(), 0);
    EXPECT_EQ(inserts.count(), 1);
    EXPECT_EQ(model.rowCount(), 4);
    EXPECT_DOUBLE_EQ(model.minimumX(), 2.0);
    EXPECT_DOUBLE_EQ(model.maximumX(), 5.0);
    EXPECT_EQ(model.labelAt(0), QStringLiteral("L2"));
    EXPECT_EQ(model.labelAt(3), QStringLiteral("L5"));

    // Lowering maximumPoints on populated model trims leading rows immediately.
    model.setMaximumPoints(3);
    EXPECT_EQ(model.rowCount(), 3);
    EXPECT_EQ(removes.count(), 1);
    EXPECT_DOUBLE_EQ(model.minimumX(), 3.0);
    EXPECT_EQ(model.labelAt(0), QStringLiteral("L3"));

    // Rolling append emits rowsRemoved then rowsInserted cleanly.
    ASSERT_TRUE(model.appendPoints({{6.0, 99.0}, {7.0, -4.0}}));
    EXPECT_EQ(model.rowCount(), 3);
    EXPECT_EQ(removes.count(), 2);
    EXPECT_EQ(inserts.count(), 2);
    EXPECT_EQ(resets.count(), 0);
    EXPECT_DOUBLE_EQ(model.minimumX(), 5.0);
    EXPECT_DOUBLE_EQ(model.maximumX(), 7.0);
    EXPECT_EQ(model.labelAt(0), QStringLiteral("L5"));
    EXPECT_TRUE(model.labelAt(1).isEmpty());
    EXPECT_TRUE(model.labelAt(2).isEmpty());

    // Appending mixed labels after empty padding aligns tail labels cleanly.
    ASSERT_TRUE(model.appendPoints({{8.0, 5.0}}, {QStringLiteral("L8")}));
    EXPECT_EQ(model.rowCount(), 3);
    EXPECT_TRUE(model.labelAt(0).isEmpty());
    EXPECT_TRUE(model.labelAt(1).isEmpty());
    EXPECT_EQ(model.labelAt(2), QStringLiteral("L8"));

    // Non-monotonic X is rejected without altering existing model state or emitting signals.
    const int remBefore = removes.count();
    const int insBefore = inserts.count();
    EXPECT_FALSE(model.appendPoints({{7.5, 1.0}}));
    EXPECT_EQ(removes.count(), remBefore);
    EXPECT_EQ(inserts.count(), insBefore);
    EXPECT_DOUBLE_EQ(model.maximumX(), 8.0);

    // Single batch >= maximumPoints on non-empty model resets to tail.
    ASSERT_TRUE(model.appendPoints({{9.0, 1.0}, {10.0, 2.0}, {11.0, 3.0}}));
    EXPECT_EQ(resets.count(), 1);
    EXPECT_EQ(model.rowCount(), 3);
    EXPECT_DOUBLE_EQ(model.minimumX(), 9.0);
    EXPECT_DOUBLE_EQ(model.maximumX(), 11.0);

    // setDataSnapshot / setPoints respects maximumPoints without mutating caller's snapshot.
    const ChartData fullSnap = ChartData::fromPoints({{0.0, 10.0}, {1.0, 20.0}, {2.0, 30.0}, {3.0, 40.0}, {4.0, 50.0}},
        {"A", "B", "C", "D", "E"});
    ASSERT_TRUE(model.setDataSnapshot(fullSnap));
    EXPECT_EQ(fullSnap.size(), 5);
    EXPECT_EQ(fullSnap.labelAt(0), QStringLiteral("A"));
    EXPECT_EQ(model.rowCount(), 3);
    EXPECT_DOUBLE_EQ(model.minimumX(), 2.0);
    EXPECT_EQ(model.labelAt(0), QStringLiteral("C"));

    // Re-entrant mutation inside rowsAboutToBeRemoved is blocked.
    bool nestedDuringRemove = true;
    auto conn = QObject::connect(&model, &QAbstractItemModel::rowsAboutToBeRemoved, &model, [&] {
        nestedDuringRemove = model.appendPoints({{99.0, 1.0}});
    });
    ASSERT_TRUE(model.appendPoints({{5.0, 60.0}}));
    EXPECT_FALSE(nestedDuringRemove);
    QObject::disconnect(conn);

    // Cross head compaction threshold (4096) and verify exact numerical parity against fresh ChartData.
    ChartModel streaming;
    streaming.setMaximumPoints(5000);
    QVector<QPointF> allPoints;
    allPoints.reserve(10500);
    for (int i = 0; i < 10500; ++i)
        allPoints.append({double(i), (i == 9200 ? 1234.5 : (i == 8100 ? -432.25 : std::sin(i * 0.05)))});
    ASSERT_TRUE(streaming.appendPoints(allPoints.mid(0, 4900)));
    for (int offset = 4900; offset < 10500; offset += 250)
        ASSERT_TRUE(streaming.appendPoints(allPoints.mid(offset, 250)));

    ASSERT_EQ(streaming.rowCount(), 5000);
    const QVector<QPointF> expectedTail = allPoints.mid(allPoints.size() - 5000);
    const ChartData reference = ChartData::fromPoints(expectedTail);
    EXPECT_DOUBLE_EQ(streaming.minimumX(), reference.minimumX());
    EXPECT_DOUBLE_EQ(streaming.maximumX(), reference.maximumX());
    EXPECT_DOUBLE_EQ(streaming.minimumY(), reference.minimumY());
    EXPECT_DOUBLE_EQ(streaming.maximumY(), reference.maximumY());
    EXPECT_EQ(streaming.lowerBound(8100.0), reference.lowerBound(8100.0));
    EXPECT_EQ(streaming.upperBound(9200.0), reference.upperBound(9200.0));
    EXPECT_NEAR(streaming.mean(0, streaming.rowCount()), reference.mean(0, reference.size()), 1e-10);
    EXPECT_NEAR(streaming.positiveFraction(500, 2500), reference.positiveFraction(500, 2500), 1e-10);
    const auto smallSample = streaming.sampledRows(100, 140, 64);
    EXPECT_EQ(smallSample, reference.sampledRows(100, 140, 64));
    const auto largeSample = streaming.sampledRows(0, streaming.rowCount(), 200);
    EXPECT_LE(largeSample.size(), 200);
    EXPECT_EQ(largeSample.first(), 0);
    EXPECT_EQ(largeSample.last(), 4999);
    EXPECT_TRUE(largeSample.contains(8100 - 5500));
    EXPECT_TRUE(largeSample.contains(9200 - 5500));
}
