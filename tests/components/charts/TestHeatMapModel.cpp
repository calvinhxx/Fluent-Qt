#include <gtest/gtest.h>
#include <QAbstractItemModelTester>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QThread>
#include <cmath>
#include <future>
#include <limits>
#include <vector>
#include <FluentQt/Charts.h>

using namespace fluent::charts;

namespace {
constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
} // namespace

TEST(HeatMapModelTest, DuplicateExtremaAndSharedSnapshotsSurviveSingleCellEdits)
{
    QVector<double> values(1000 * 1000, 0.0);
    const auto snapshot = HeatMapData::fromValues(1000, 1000, values);
    EXPECT_EQ(snapshot.rawValues(), values.constData());
    HeatMapModel model;
    ASSERT_TRUE(model.setDataSnapshot(snapshot));
    QElapsedTimer elapsed;
    elapsed.start();
    for (int col = 0; col < 64; ++col)
        ASSERT_TRUE(model.setValue(0, col, 1));
    ::testing::Test::RecordProperty("duplicate_extrema_64_edits_us", elapsed.nsecsElapsed() / 1000);
    EXPECT_EQ(model.minimumValue(), 0);
    EXPECT_EQ(model.maximumValue(), 1);
    EXPECT_EQ(snapshot.valueAt(0, 0), 0);
    EXPECT_EQ(values.constFirst(), 0);
    ASSERT_TRUE(model.setMatrix({{2, 2, 4, 4}}));
    ASSERT_TRUE(model.setValue(0, 0, kNan));
    ASSERT_TRUE(model.setValue(0, 2, 3));
    EXPECT_EQ(model.minimumValue(), 2);
    EXPECT_EQ(model.maximumValue(), 4);
    ASSERT_TRUE(model.setValue(0, 3, kNan));
    ASSERT_TRUE(model.setValue(0, 1, 5));
    EXPECT_EQ(model.minimumValue(), 3);
    EXPECT_EQ(model.maximumValue(), 5);
    ASSERT_TRUE(model.setValue(0, 2, 5));
    ASSERT_TRUE(model.setValue(0, 1, kNan));
    EXPECT_EQ(model.minimumValue(), 5);
    EXPECT_EQ(model.maximumValue(), 5);
    ASSERT_TRUE(model.setValue(0, 2, kNan));
    EXPECT_EQ(model.finiteCellCount(), 0);
    EXPECT_EQ(model.minimumValue(), 0);
    EXPECT_EQ(model.maximumValue(), 0);
    ASSERT_TRUE(model.setValue(0, 0, -7));
    EXPECT_EQ(model.minimumValue(), -7);
    EXPECT_EQ(model.maximumValue(), -7);
}

TEST(HeatMapModelTest, Contract_ValidationMatrixShapesLabelsAndStdVector)
{
    HeatMapData empty;
    EXPECT_TRUE(empty.isValid());
    EXPECT_TRUE(empty.isEmpty());
    EXPECT_EQ(empty.rowCount(), 0);
    EXPECT_EQ(empty.columnCount(), 0);
    EXPECT_EQ(empty.cellCount(), 0);
    EXPECT_EQ(empty.finiteCellCount(), 0);
    EXPECT_FALSE(empty.hasFiniteValues());
    EXPECT_EQ(empty.rawValues(), nullptr);
    EXPECT_TRUE(std::isnan(empty.valueAt(0, 0)));

    EXPECT_FALSE(HeatMapData::fromValues(-1, 2, {}).isValid());
    EXPECT_FALSE(HeatMapData::fromValues(3, 0, {}).isValid());
    EXPECT_FALSE(HeatMapData::fromValues(0, 3, {}).isValid());
    EXPECT_FALSE(HeatMapData::fromValues(2, 2, {1.0, 2.0, 3.0}).isValid());
    EXPECT_FALSE(HeatMapData::fromValues(2, 2, {1.0, kInf, 3.0, 4.0}).isValid());
    EXPECT_FALSE(HeatMapData::fromValues(2, 2, {1.0, -kInf, 3.0, 4.0}).isValid());
    EXPECT_FALSE(HeatMapData::fromValues(2, 2, {1, 2, 3, 4}, {"r0"}, {}).isValid());
    EXPECT_FALSE(HeatMapData::fromValues(2, 2, {1, 2, 3, 4}, {}, {"c0"}).isValid());
    EXPECT_FALSE(HeatMapData::fromValues(5000, 5000, {}).isValid());

    EXPECT_FALSE(HeatMapData::fromMatrix({QVector<double>{}}).isValid());
    EXPECT_FALSE(HeatMapData::fromMatrix({{1.0, 2.0}, {3.0}}).isValid());
    EXPECT_FALSE(HeatMapData::fromStdMatrix({std::vector<double>{}}).isValid());
    EXPECT_FALSE(HeatMapData::fromStdMatrix({{1.0, 2.0}, {3.0}}).isValid());
    EXPECT_TRUE(HeatMapData::fromStdMatrix({}).isValid());
    EXPECT_FALSE(HeatMapData::fromStdMatrix({}, {"extra"}, {}).isValid());

    const std::vector<std::vector<double>> stdMat = {
        {1.5, -2.0, 3.0},
        {4.5, kNan, 6.25},
    };
    const HeatMapData fromStd = HeatMapData::fromStdMatrix(stdMat, {"R0", "R1"}, {"C0", "C1", "C2"});
    ASSERT_TRUE(fromStd.isValid()) << fromStd.errorString().toStdString();
    EXPECT_EQ(fromStd.rowCount(), 2);
    EXPECT_EQ(fromStd.columnCount(), 3);
    EXPECT_EQ(fromStd.cellCount(), 6);
    EXPECT_EQ(fromStd.finiteCellCount(), 5);
    EXPECT_TRUE(fromStd.hasFiniteValues());
    EXPECT_DOUBLE_EQ(fromStd.minimumValue(), -2.0);
    EXPECT_DOUBLE_EQ(fromStd.maximumValue(), 6.25);
    EXPECT_DOUBLE_EQ(fromStd.valueAt(0, 1), -2.0);
    EXPECT_TRUE(std::isnan(fromStd.valueAt(1, 1)));
    EXPECT_EQ(fromStd.rowLabelAt(1), QStringLiteral("R1"));
    EXPECT_EQ(fromStd.columnLabelAt(2), QStringLiteral("C2"));
    ASSERT_NE(fromStd.rawValues(), nullptr);
    EXPECT_DOUBLE_EQ(fromStd.rawValues()[5], 6.25);
}

TEST(HeatMapModelTest, Contract_TableInterfaceNanGapsDynamicResizeAndSingleCellEdits)
{
    HeatMapModel model;
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::Fatal);
    QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
    QSignalSpy changes(&model, &QAbstractItemModel::dataChanged);
    QSignalSpy names(&model, &HeatMapModel::nameChanged);

    model.setName(QStringLiteral("Thermal Grid"));
    model.setName(QStringLiteral("Thermal Grid"));
    EXPECT_EQ(names.count(), 1);

    ASSERT_TRUE(model.setMatrix({{10.0, kNan}, {-5.0, 25.0}}, {"Y0", "Y1"}, {"X0", "X1"}));
    EXPECT_EQ(resets.count(), 1);
    EXPECT_EQ(model.rowCount(), 2);
    EXPECT_EQ(model.columnCount(), 2);
    EXPECT_EQ(model.data(model.index(0, 0)).toDouble(), 10.0);
    EXPECT_FALSE(model.data(model.index(0, 1)).isValid());
    EXPECT_EQ(model.headerData(0, Qt::Vertical).toString(), QStringLiteral("Y0"));
    EXPECT_EQ(model.headerData(1, Qt::Horizontal).toString(), QStringLiteral("X1"));
    EXPECT_DOUBLE_EQ(model.minimumValue(), -5.0);
    EXPECT_DOUBLE_EQ(model.maximumValue(), 25.0);

    const HeatMapData preserved = model.dataSnapshot();
    EXPECT_FALSE(model.setValue(-1, 0, 1.0));
    EXPECT_FALSE(model.setValue(0, 2, 1.0));
    EXPECT_FALSE(model.setValue(0, 0, kInf));
    EXPECT_TRUE(model.setValue(0, 1, kNan));
    EXPECT_EQ(changes.count(), 0);

    EXPECT_TRUE(model.setValue(0, 1, 42.0));
    EXPECT_EQ(changes.count(), 1);
    EXPECT_DOUBLE_EQ(model.maximumValue(), 42.0);
    EXPECT_EQ(model.finiteCellCount(), 4);
    EXPECT_TRUE(std::isnan(preserved.valueAt(0, 1)));
    EXPECT_DOUBLE_EQ(preserved.maximumValue(), 25.0);

    EXPECT_TRUE(model.setValue(1, 0, kNan));
    EXPECT_DOUBLE_EQ(model.minimumValue(), 10.0);
    EXPECT_EQ(model.finiteCellCount(), 3);

    ASSERT_TRUE(model.setValues(1, 2, {kNan, kNan}));
    EXPECT_FALSE(model.hasFiniteValues());
    EXPECT_DOUBLE_EQ(model.minimumValue(), 0.0);
    EXPECT_DOUBLE_EQ(model.maximumValue(), 0.0);

    ASSERT_TRUE(model.setValues(64, 48, QVector<double>(64 * 48, 3.0)));
    EXPECT_EQ(model.rowCount(), 64);
    EXPECT_EQ(model.columnCount(), 48);

    model.clear();
    EXPECT_EQ(model.rowCount(), 0);
    EXPECT_EQ(model.columnCount(), 0);
}

TEST(HeatMapModelTest, Contract_OffThreadMillionCellSnapshotAndThreadGuards)
{
    auto future = std::async(std::launch::async, [] {
        QVector<double> values(1000 * 1000);
        for (int r = 0; r < 1000; ++r) {
            for (int c = 0; c < 1000; ++c)
                values[r * 1000 + c] = std::sin(r * 0.015) * std::cos(c * 0.015);
        }
        values[250 * 1000 + 300] = 999.5;
        values[750 * 1000 + 800] = -420.25;
        values[500 * 1000 + 500] = kNan;
        return HeatMapData::fromValues(1000, 1000, values);
    });

    const HeatMapData snapshot = future.get();
    ASSERT_TRUE(snapshot.isValid()) << snapshot.errorString().toStdString();
    EXPECT_EQ(snapshot.rowCount(), 1000);
    EXPECT_EQ(snapshot.columnCount(), 1000);
    EXPECT_EQ(snapshot.finiteCellCount(), 999999);
    EXPECT_DOUBLE_EQ(snapshot.minimumValue(), -420.25);
    EXPECT_DOUBLE_EQ(snapshot.maximumValue(), 999.5);

    HeatMapModel model;
    QElapsedTimer timer;
    timer.start();
    ASSERT_TRUE(model.setDataSnapshot(snapshot));
    ::testing::Test::RecordProperty("heatmap_million_publish_us", timer.nsecsElapsed() / 1000);
    EXPECT_EQ(model.rowCount(), 1000);
    EXPECT_EQ(model.columnCount(), 1000);

    bool wrongThreadSet = true;
    std::unique_ptr<QThread> worker(QThread::create([&] {
        wrongThreadSet = model.setValues(2, 2, {1, 2, 3, 4});
        model.setName(QStringLiteral("Ignored"));
    }));
    worker->start();
    ASSERT_TRUE(worker->wait(2000));
    EXPECT_FALSE(wrongThreadSet);
    EXPECT_TRUE(model.name().isEmpty());
    EXPECT_EQ(model.rowCount(), 1000);
}
