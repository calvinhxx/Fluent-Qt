#include <gtest/gtest.h>
#include <QAccessible>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QElapsedTimer>
#include <QImage>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QThread>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWheelEvent>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>
#include <FluentQt/BasicInput.h>
#include <FluentQt/Charts.h>
#include <FluentQt/DialogsFlyouts.h>
#include <FluentQt/TextFields.h>
#include "QtTestEnvironment.h"

using namespace fluent;
using namespace fluent::charts;

namespace {
constexpr double kNan = std::numeric_limits<double>::quiet_NaN();

HeatMapData makeWaveData(int rows, int cols, bool withLabels = false, bool withHole = false)
{
    QVector<double> values(qint64(rows) * cols);
    for (int r = 0; r < rows; ++r) {
        const double nr = rows > 1 ? double(r) / double(rows - 1) : 0.5;
        for (int c = 0; c < cols; ++c) {
            const double nc = cols > 1 ? double(c) / double(cols - 1) : 0.5;
            const double dx = nc - 0.34;
            const double dy = nr - 0.62;
            const double dx2 = nc - 0.76;
            const double dy2 = nr - 0.28;
            double v = 42.0 * std::exp(-(dx * dx + dy * dy) * 14.0) + 28.0 * std::exp(-(dx2 * dx2 + dy2 * dy2) * 20.0)
                + 6.0 * std::sin(nc * 9.0) * std::cos(nr * 7.0) + 18.0;
            values[r * cols + c] = v;
        }
    }
    if (withHole && rows >= 6 && cols >= 6) {
        for (int r = rows / 3; r < rows / 3 + std::max(1, rows / 10); ++r) {
            for (int c = cols / 2; c < cols / 2 + std::max(1, cols / 10); ++c)
                values[r * cols + c] = kNan;
        }
    }
    QStringList rLabels;
    QStringList cLabels;
    if (withLabels) {
        for (int r = 0; r < rows; ++r)
            rLabels.append(QStringLiteral("Ch %1").arg(r + 1));
        for (int c = 0; c < cols; ++c)
            cLabels.append(QStringLiteral("T%1").arg(c + 1));
    }
    return HeatMapData::fromValues(rows, cols, values, rLabels, cLabels);
}

HeatMapData makeDiscreteCartesianRefData()
{
    // Reproduces an 8x6 discrete Cartesian matrix cleanly spanning 0..100.
    const std::vector<std::vector<double>> matrix = {
        {12, 18, 26, 39, 54, 48, 31, 16},
        {20, 35, 52, 74, 83, 66, 44, 24},
        {32, 58, 86, 98, 92, 77, 51, 29},
        {28, 49, 76, 88, 79, 64, 42, 22},
        {19, 34, 48, 57, 51, 38, 25, 14},
        {10, 15, 22, 27, 24, 19, 13, 8},
    };
    return HeatMapData::fromStdMatrix(matrix);
}

void moveMouse(QWidget& target, const QPoint& pos)
{
    QMouseEvent event(QEvent::MouseMove, pos, target.mapToGlobal(pos), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&target, &event);
}

void sendKey(QWidget& target, Qt::Key key, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QKeyEvent event(QEvent::KeyPress, key, mods);
    QApplication::sendEvent(&target, &event);
}

class ThemeRestorer {
public:
    ThemeRestorer() : previous(FluentElement::currentTheme()) {}
    ~ThemeRestorer() { FluentElement::setTheme(previous); }
    FluentElement::Theme previous;
};
} // namespace

TEST(HeatMapChartTest, Contract_BorrowedModelLifecycleAndIdempotentProperties)
{
    auto model = std::make_unique<HeatMapModel>();
    model->setStdMatrix({{1.0, 2.0}, {3.0, 4.0}});

    auto chart = std::make_unique<HeatMapChart>();
    QSignalSpy modelChangedSpy(chart.get(), &HeatMapChart::modelChanged);
    chart->setModel(model.get());
    EXPECT_EQ(modelChangedSpy.count(), 1);
    EXPECT_EQ(chart->model(), model.get());

    // Borrowing does not change ownership when view is deleted.
    chart.reset();
    EXPECT_EQ(model->rowCount(), 2);

    HeatMapChart observer;
    QSignalSpy destroyedSpy(&observer, &HeatMapChart::modelChanged);
    observer.setModel(model.get());
    observer.setModel(model.get());
    EXPECT_EQ(destroyedSpy.count(), 1);
    model.reset();
    EXPECT_EQ(observer.model(), nullptr);
    EXPECT_EQ(destroyedSpy.count(), 2);

    // Off-thread setModel is ignored.
    HeatMapModel mainThreadModel;
    bool attachedOffThread = false;
    std::unique_ptr<QThread> worker(QThread::create([&] {
        observer.setModel(&mainThreadModel);
        attachedOffThread = (observer.model() == &mainThreadModel);
    }));
    worker->start();
    ASSERT_TRUE(worker->wait(2000));
    EXPECT_FALSE(attachedOffThread);
    EXPECT_EQ(observer.model(), nullptr);

    // Idempotent setters must not emit duplicate signals.
    QSignalSpy titleSpy(&observer, &HeatMapChart::titleChanged);
    observer.setTitle(QStringLiteral("Heat Map"));
    observer.setTitle(QStringLiteral("Heat Map"));
    EXPECT_EQ(titleSpy.count(), 1);

    QSignalSpy modeSpy(&observer, &HeatMapChart::coordinateModeChanged);
    observer.setCoordinateMode(HeatMapChart::Cartesian);
    observer.setCoordinateMode(HeatMapChart::Cartesian);
    EXPECT_EQ(modeSpy.count(), 1);

    QSignalSpy barSpy(&observer, &HeatMapChart::colorBarVisibleChanged);
    observer.setColorBarVisible(false);
    observer.setColorBarVisible(false);
    EXPECT_EQ(barSpy.count(), 1);
}

TEST(HeatMapChartTest, Contract_CoordinateModesHitTestingAndZoomRegion)
{
    HeatMapModel model;
    ASSERT_TRUE(model.setMatrix({
        {1.0, 2.0, 3.0},
        {4.0, 5.0, 6.0},
    }));

    HeatMapChart chart;
    chart.resize(640, 420);
    chart.setModel(&model);
    chart.setCellPadding(QSizeF(4.0, 4.0));
    chart.grab();

    // Matrix mode places row 0 at the top and row 1 at the bottom.
    const QRectF r0Top = chart.cellRect(0, 0);
    const QRectF r1Bottom = chart.cellRect(1, 0);
    EXPECT_LT(r0Top.center().y(), r1Bottom.center().y());

    int hitR = -1;
    int hitC = -1;
    ASSERT_TRUE(chart.cellAt(r1Bottom.center(), hitR, hitC));
    EXPECT_EQ(hitR, 1);
    EXPECT_EQ(hitC, 0);

    // Cartesian mode places row 0 at the bottom and row 1 at the top.
    chart.setCoordinateMode(HeatMapChart::Cartesian);
    chart.grab();
    const QRectF c0Bottom = chart.cellRect(0, 2);
    const QRectF c1Top = chart.cellRect(1, 2);
    EXPECT_GT(c0Bottom.center().y(), c1Top.center().y());
    ASSERT_TRUE(chart.cellAt(c0Bottom.center(), hitR, hitC));
    EXPECT_EQ(hitR, 0);
    EXPECT_EQ(hitC, 2);

    // Sub-region zoom maps and resets automatically when model resets.
    QSignalSpy zoomSpy(&chart, &HeatMapChart::visibleRegionChanged);
    chart.setVisibleRegion(1, 1, 1, 2);
    EXPECT_TRUE(chart.isZoomed());
    EXPECT_EQ(chart.firstVisibleRow(), 1);
    EXPECT_EQ(chart.visibleRowCount(), 1);
    EXPECT_EQ(chart.firstVisibleColumn(), 1);
    EXPECT_EQ(chart.visibleColumnCount(), 2);
    EXPECT_TRUE(chart.cellRect(0, 0).isEmpty());
    ASSERT_TRUE(chart.cellAt(chart.cellRect(1, 2).center(), hitR, hitC));
    EXPECT_EQ(hitR, 1);
    EXPECT_EQ(hitC, 2);
    EXPECT_EQ(zoomSpy.count(), 1);

    model.setMatrix({{9.0, 8.0}, {7.0, 6.0}, {5.0, 4.0}});
    EXPECT_FALSE(chart.isZoomed());
    EXPECT_EQ(chart.visibleRowCount(), 3);
    EXPECT_EQ(chart.visibleColumnCount(), 2);
    EXPECT_EQ(zoomSpy.count(), 2);
    model.setMatrix({{1.0, 2.0}, {3.0, 4.0}, {5.0, 6.0}});
    EXPECT_EQ(zoomSpy.count(), 2);
    auto replacement = std::make_unique<HeatMapModel>();
    replacement->setDataSnapshot(model.dataSnapshot());
    chart.setVisibleRegion(0, 1, 0, 1);
    chart.setModel(replacement.get());
    EXPECT_FALSE(chart.isZoomed());
    EXPECT_EQ(zoomSpy.count(), 4);
    chart.setVisibleRegion(0, 1, 0, 1);
    replacement.reset();
    EXPECT_FALSE(chart.isZoomed());
    EXPECT_EQ(zoomSpy.count(), 6);
}

TEST(HeatMapChartTest, Contract_OptionKeepsViewportAndRebuildsOnlyForMappingChanges)
{
    HeatMapModel model;
    model.setDataSnapshot(makeWaveData(24, 16));
    HeatMapChart chart;
    chart.setModel(&model);
    chart.setVisibleRegion(3, 8, 2, 10);
    chart.setCurrentCell(5, 4);
    chart.exportImage();
    const auto builds = chart.rasterBuildCount();
    QSignalSpy changes(&chart, &HeatMapChart::optionChanged);
    QSignalSpy ranges(&chart, &HeatMapChart::valueRangeChanged);
    auto next = chart.option();
    next.title = "Temperature";
    next.valueSuffix = " C";
    next.colorBarVisible = false;
    next.gridLinesVisible = false;
    next.cellValuesVisible = true;
    next.readoutEnabled = false;
    ASSERT_TRUE(chart.setOption(next));
    ASSERT_TRUE(chart.setOption(next));
    chart.exportImage();
    EXPECT_EQ(changes.count(), 1);
    EXPECT_EQ(chart.rasterBuildCount(), builds);
    next.coordinateMode = HeatMapChart::Cartesian;
    next.colorScale = HeatMapChart::Custom;
    next.customStops = {{0, Qt::red}, {1, Qt::blue}};
    next.autoValueRange = false;
    next.minimumValue = 0;
    next.maximumValue = 80;
    next.xAxisTitle = "Channels";
    QObject::connect(&chart, &HeatMapChart::xAxisTitleChanged, &chart, [&] {
        EXPECT_EQ(chart.colorScale(), HeatMapChart::Custom);
        EXPECT_EQ(chart.maximumValue(), 80);
    });
    ASSERT_TRUE(chart.setOption(next));
    chart.exportImage();
    EXPECT_EQ(chart.rasterBuildCount(), builds + 1);
    EXPECT_EQ(chart.colorForValue(80), QColor(Qt::blue));
    EXPECT_EQ(chart.model(), &model);
    EXPECT_EQ(chart.firstVisibleRow(), 3);
    EXPECT_EQ(chart.firstVisibleColumn(), 2);
    EXPECT_EQ(chart.currentRow(), 5);
    EXPECT_EQ(chart.currentColumn(), 4);
    next.title = "Invalid";
    next.maximumValue = kNan;
    EXPECT_FALSE(chart.setOption(next));
    next.maximumValue = 80;
    next.customStops = {{0.8, Qt::blue}, {0.2, Qt::red}};
    EXPECT_FALSE(chart.optionError(next).isEmpty());
    EXPECT_FALSE(chart.setOption(next));
    EXPECT_EQ(chart.title(), "Temperature");
    EXPECT_EQ(changes.count(), 2);
    EXPECT_EQ(ranges.count(), 1);
    chart.setColorStops(next.customStops);
    EXPECT_DOUBLE_EQ(chart.option().customStops.first().first, 0.2);
    chart.resetValueRange();
    EXPECT_TRUE(chart.option().autoValueRange);
}

TEST(HeatMapChartTest, Contract_CachedRasterInvariantAcrossViewportAndOverlays)
{
    ThemeRestorer restorer;
    HeatMapModel model;
    model.setDataSnapshot(makeWaveData(24, 18));

    HeatMapChart chart;
    chart.resize(700, 460);
    chart.setModel(&model);
    chart.grab();

    const quint64 initialBuilds = chart.rasterBuildCount();
    EXPECT_EQ(initialBuilds, 1u);

    // Pure layout/overlay updates must not trigger LUT raster rebuilds.
    chart.resize(520, 360);
    chart.grab();
    chart.setColorBarVisible(false);
    chart.grab();
    chart.setGridLinesVisible(false);
    chart.grab();
    chart.setCellPadding(QSizeF(3.0, 3.0));
    chart.grab();
    chart.setCellValuesVisible(true);
    chart.grab();
    chart.setTitle(QStringLiteral("Plate Temp"));
    chart.setSubtitle(QStringLiteral("Run 4"));
    chart.setXAxisTitle(QStringLiteral("X"));
    chart.setYAxisTitle(QStringLiteral("Y"));
    chart.setColorBarTitle(QStringLiteral("Scale"));
    chart.setValueSuffix(QStringLiteral(" C"));
    chart.setXBounds(0.0, 8.0);
    chart.setYBounds(0.0, 6.0);
    chart.setMinimumCellSize(QSize(16, 16));
    chart.grab();
    chart.setVisibleRegion(4, 10, 3, 10);
    chart.grab();
    chart.setCurrentCell(6, 5);
    chart.grab();
    moveMouse(chart, chart.cellRect(7, 6).center().toPoint());
    chart.grab();
    chart.exportImage(1.0);
    EXPECT_EQ(chart.rasterBuildCount(), initialBuilds);

    // Value-mapping, scale, mode, theme, and data mutations DO rebuild raster.
    chart.setColorScale(HeatMapChart::Viridis);
    chart.grab();
    EXPECT_EQ(chart.rasterBuildCount(), initialBuilds + 1);

    chart.setColorStops({{0.0, QColor("#102030")}, {1.0, QColor("#F0A040")}});
    chart.grab();
    EXPECT_EQ(chart.rasterBuildCount(), initialBuilds + 2);

    chart.setValueRange(10.0, 60.0);
    chart.grab();
    EXPECT_EQ(chart.rasterBuildCount(), initialBuilds + 3);

    chart.setCoordinateMode(HeatMapChart::Cartesian);
    chart.grab();
    EXPECT_EQ(chart.rasterBuildCount(), initialBuilds + 4);

    FluentElement::setTheme(FluentElement::Dark);
    chart.onThemeUpdated();
    chart.grab();
    EXPECT_EQ(chart.rasterBuildCount(), initialBuilds + 5);

    model.setValue(0, 0, 99.0);
    chart.exportImage(1.0);
    EXPECT_EQ(chart.rasterBuildCount(), initialBuilds + 6);
}

TEST(HeatMapChartTest, SnapshotColorsReadoutAndCsvAgreeAcrossFiniteRanges)
{
    HeatMapModel model;
    HeatMapChart chart;
    chart.resize(640, 360);
    chart.setLocale(QLocale::c());
    chart.setModel(&model);
    chart.setGridLinesVisible(false);
    chart.setColorStops({{0.0, Qt::black}, {1.0, Qt::white}});
    const auto checkPixels = [&](double lo, double middle, double hi) {
        ASSERT_TRUE(model.setMatrix({{lo, middle, hi}}));
        chart.setValueRange(lo, hi);
        const QImage image = chart.exportImage();
        for (int c = 0; c < 3; ++c) {
            const auto value = model.data(model.index(0, c)).toDouble();
            EXPECT_EQ(image.pixelColor(chart.cellRect(0, c).center().toPoint()).rgb(),
                chart.colorForValue(value).rgb());
        }
        EXPECT_NEAR(chart.colorForValue(middle).red(), 128, 1);
        chart.setCurrentCell(0, 1);
        EXPECT_TRUE(chart.currentCellText().contains(chart.locale().toString(middle, 'g', 5)));
        EXPECT_TRUE(chart.exportCsv().contains(QByteArray::number(middle, 'g', 17)));
    };
    checkPixels(0.0, 5e-309, 1e-308);
    checkPixels(-std::numeric_limits<double>::max(), 0.0, std::numeric_limits<double>::max());
    chart.setValueRange(-1, 1);
    EXPECT_EQ(chart.colorForValue(std::numeric_limits<double>::max()).rgb(), QColor(Qt::white).rgb());
    EXPECT_EQ(chart.colorForValue(-std::numeric_limits<double>::max()).rgb(), QColor(Qt::black).rgb());
    const auto clipped = chart.exportImage();
    EXPECT_EQ(clipped.pixelColor(chart.cellRect(0, 0).center().toPoint()).rgb(), QColor(Qt::black).rgb());
    EXPECT_EQ(clipped.pixelColor(chart.cellRect(0, 2).center().toPoint()).rgb(), QColor(Qt::white).rgb());
}

TEST(HeatMapChartTest, HiddenResizeUpdatesExportAndCellGeometryWithoutRebuildingRaster)
{
    HeatMapModel model;
    ASSERT_TRUE(model.setMatrix({{5, 7}, {10, 6}}));
    HeatMapChart chart;
    chart.setModel(&model);
    chart.resize(420, 300);
    ASSERT_FALSE(chart.exportImage().isNull());
    const auto firstPlot = chart.plotRect();
    const auto firstBar = chart.colorBarRect();
    const auto builds = chart.rasterBuildCount();

    chart.resize(720, 460);
    HeatMapChart reference;
    reference.setModel(&model);
    reference.resize(chart.size());
    EXPECT_EQ(chart.exportImage(2), reference.exportImage(2));
    EXPECT_EQ(chart.plotRect(), reference.plotRect());
    EXPECT_EQ(chart.colorBarRect(), reference.colorBarRect());
    EXPECT_GT(chart.plotRect().width(), firstPlot.width());

    chart.resize(420, 300);
    EXPECT_EQ(chart.colorBarRect(), firstBar);
    EXPECT_EQ(chart.plotRect(), firstPlot);
    chart.resize(720, 460);
    int row = -1, column = -1;
    ASSERT_TRUE(chart.cellAt(reference.cellRect(1, 1).center(), row, column));
    EXPECT_EQ(row, 1);
    EXPECT_EQ(column, 1);
    EXPECT_EQ(chart.cellRect(1, 1), reference.cellRect(1, 1));
    EXPECT_EQ(chart.rasterBuildCount(), builds);
}

TEST(HeatMapChartTest, DenseMatrixSpacesAxisTicksInLogicalPixels)
{
    HeatMapModel model;
    ASSERT_TRUE(model.setValues(1000, 1000, QVector<double>(1000000, 1.0)));
    HeatMapChart chart;
    chart.setModel(&model);
    chart.resize(480, 310);
    const auto image = chart.exportImage();
    ASSERT_FALSE(image.isNull());
    const auto plot = chart.plotRect();
    // Count the tick strokes between the plot and its labels, independent of glyph rasterization.
    const auto ticks = [&](QPoint start, QPoint direction, int length) {
        const QRgb background = image.pixel(start - direction * 4);
        int count = 0;
        bool previous = false;
        for (int i = 0; i < length; ++i) {
            const bool stroke = image.pixel(start + direction * i) != background;
            if (stroke && !previous)
                ++count;
            previous = stroke;
        }
        return count;
    };
    const int xTicks = ticks(plot.bottomLeft().toPoint() + QPoint(0, 2), QPoint(1, 0), int(plot.width()));
    const int yTicks = ticks(plot.topLeft().toPoint() - QPoint(2, 0), QPoint(0, 1), int(plot.height()));
    EXPECT_GE(xTicks, 2);
    EXPECT_LE(xTicks, std::ceil(plot.width() / 40));
    EXPECT_GE(yTicks, 2);
    EXPECT_LE(yTicks, std::ceil(plot.height() / 22));
}

TEST(HeatMapChartTest, DenseMatrixPressKeepsSubpixelCoordinates)
{
    HeatMapModel model;
    ASSERT_TRUE(model.setValues(1000, 1000, QVector<double>(1000000, 1.0)));
    HeatMapChart chart;
    chart.setModel(&model);
    chart.resize(480, 310);
    QSignalSpy activated(&chart, &HeatMapChart::cellActivated);
    const auto cell = chart.cellRect(1, 1);
    ASSERT_LT(cell.width(), 1.0);
    ASSERT_LT(cell.height(), 1.0);
    const auto center = cell.center();
    QMouseEvent press(QEvent::MouseButtonPress, center, center, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&chart, &press);
    ASSERT_EQ(activated.count(), 1);
    EXPECT_EQ(chart.currentRow(), 1);
    EXPECT_EQ(chart.currentColumn(), 1);
}

TEST(HeatMapChartTest, PendingCellEditsCoalesceAcrossRepaintsAndExportUsesLatestData)
{
    HeatMapModel model;
    ASSERT_TRUE(model.setMatrix({{0.0, 1.0}, {2.0, 3.0}}));
    HeatMapChart chart;
    chart.resize(460, 320);
    chart.setModel(&model);
    chart.setValueRange(0, 10);
    chart.setMaximumFrameRate(1);
    chart.show();
    chart.grab();
    const auto before = chart.rasterBuildCount();
    for (int value = 1; value <= 8; ++value) {
        ASSERT_TRUE(model.setValue(0, 0, value));
        chart.grab();
    }
    EXPECT_EQ(chart.rasterBuildCount(), before);
    chart.setMaximumFrameRate(60);
    ASSERT_TRUE(QTest::qWaitFor([&] {
        chart.grab();
        return chart.rasterBuildCount() == before + 1;
    }));
    ASSERT_TRUE(model.setValue(0, 0, 10));
    const auto image = chart.exportImage();
    EXPECT_EQ(image.pixelColor(chart.cellRect(0, 0).center().toPoint()).rgb(), chart.colorForValue(10).rgb());
    EXPECT_EQ(chart.rasterBuildCount(), before + 2);
    chart.exportImage();
    EXPECT_EQ(chart.rasterBuildCount(), before + 2);

    ASSERT_TRUE(model.setValue(0, 0, 6));
    chart.hide();
    chart.show();
    chart.grab();
    EXPECT_EQ(chart.rasterBuildCount(), before + 3);
}

TEST(HeatMapChartTest, SelectionRemainsLiveBetweenFramesAndPausesDuringLoading)
{
    HeatMapModel model;
    ASSERT_TRUE(model.setMatrix({{0, 1}, {2, 3}}));
    HeatMapChart chart;
    chart.resize(640, 480);
    chart.setModel(&model);
    chart.setCellPadding(QSizeF(8, 8));
    chart.setMaximumFrameRate(1);
    chart.show();
    QApplication::processEvents();
    ASSERT_FALSE(chart.exportImage().isNull());
    const auto first = chart.cellRect(0, 0);
    const auto second = chart.cellRect(0, 1);
    const QPointF gap((first.right() + second.left()) / 2, first.center().y());
    int row = -1, column = -1;
    EXPECT_FALSE(chart.cellAt(gap, row, column));
    QSignalSpy activated(&chart, &HeatMapChart::cellActivated);
    QTest::mouseClick(&chart, Qt::LeftButton, Qt::NoModifier, gap.toPoint());
    EXPECT_EQ(activated.count(), 0);
    const auto builds = chart.rasterBuildCount();
    ASSERT_TRUE(model.setValue(0, 1, 7));
    QTest::mouseClick(&chart, Qt::LeftButton, Qt::NoModifier, second.center().toPoint());
    ASSERT_EQ(activated.count(), 1);
    EXPECT_EQ(chart.currentColumn(), 1);
    EXPECT_TRUE(chart.currentCellText().contains(QStringLiteral("7")));
    EXPECT_EQ(chart.rasterBuildCount(), builds);

    chart.setLoading(true);
    sendKey(chart, Qt::Key_Return);
    sendKey(chart, Qt::Key_Space);
    sendKey(chart, Qt::Key_Down);
    auto* iface = QAccessible::queryAccessibleInterface(&chart);
    ASSERT_NE(iface, nullptr);
    auto* actions = iface->actionInterface();
    ASSERT_NE(actions, nullptr);
    EXPECT_TRUE(iface->state().busy);
    EXPECT_FALSE(actions->actionNames().contains(QAccessibleActionInterface::nextPageAction()));
    actions->doAction(QAccessibleActionInterface::nextPageAction());
    EXPECT_TRUE(iface->text(QAccessible::Value).isEmpty());
    EXPECT_EQ(chart.currentRow(), 0);
    EXPECT_EQ(chart.currentColumn(), 1);
    EXPECT_EQ(activated.count(), 1);
    chart.setLoading(false);
    EXPECT_FALSE(iface->state().busy);
    sendKey(chart, Qt::Key_Return);
    EXPECT_EQ(activated.count(), 2);
}

TEST(HeatMapChartTest, CellLabelsHaveContrastOnOpaqueAndTranslucentTiles)
{
    ThemeRestorer restorer;
    HeatMapModel model;
    ASSERT_TRUE(model.setMatrix({{5.0}}));
    HeatMapChart chart;
    chart.resize(380, 280);
    chart.setModel(&model);
    chart.setCellValuesVisible(true);
    auto check = [&](QColor fill, bool darkText) {
        chart.setColorStops({{0.0, fill}, {1.0, fill}});
        const auto image = chart.exportImage();
        const QRect center = chart.cellRect(0, 0).adjusted(10, 5, -10, -5).toAlignedRect();
        const auto background = image.pixelColor(center.topLeft()).red();
        bool foundText = false;
        for (int y = center.top(); y <= center.bottom() && !foundText; ++y) {
            for (int x = center.left(); x <= center.right(); ++x) {
                const int red = image.pixelColor(x, y).red();
                if (darkText ? red < background - 55 : red > background + 55) {
                    foundText = true;
                    break;
                }
            }
        }
        EXPECT_TRUE(foundText);
    };
    FluentElement::setTheme(FluentElement::Light);
    chart.onThemeUpdated();
    check(QColor("#65a7ce"), true);
    check(QColor(0, 0, 0, 24), true);
    FluentElement::setTheme(FluentElement::Dark);
    chart.onThemeUpdated();
    check(QColor(255, 255, 255, 24), false);
}

TEST(HeatMapChartTest, Contract_MillionCellsRenderAndTiming)
{
    QElapsedTimer buildTimer;
    buildTimer.start();
    const HeatMapData snapshot = makeWaveData(1000, 1000, false, true);
    const qint64 buildMs = buildTimer.elapsed();
    ASSERT_TRUE(snapshot.isValid());

    HeatMapModel model;
    ASSERT_TRUE(model.setDataSnapshot(snapshot));

    HeatMapChart chart;
    chart.resize(760, 520);
    chart.setCoordinateMode(HeatMapChart::Cartesian);
    chart.setTitle(QStringLiteral("1000x1000 Field"));
    chart.setModel(&model);

    QElapsedTimer paintTimer;
    paintTimer.start();
    const QImage firstFrame = chart.grab().toImage();
    const qint64 firstPaintMs = paintTimer.elapsed();
    ASSERT_FALSE(firstFrame.isNull());
    EXPECT_EQ(chart.rasterBuildCount(), 1u);

    QElapsedTimer hoverTimer;
    hoverTimer.start();
    moveMouse(chart, chart.plotRect().center().toPoint());
    chart.setVisibleRegion(400, 80, 400, 80);
    const QImage zoomedFrame = chart.grab().toImage();
    const qint64 cachedPassMs = hoverTimer.elapsed();
    ASSERT_FALSE(zoomedFrame.isNull());
    EXPECT_EQ(chart.rasterBuildCount(), 1u);

    ::testing::Test::RecordProperty("heatmap_1m_build_ms_debug", static_cast<int>(buildMs));
    ::testing::Test::RecordProperty("heatmap_1m_first_paint_ms_debug", static_cast<int>(firstPaintMs));
    ::testing::Test::RecordProperty("heatmap_1m_cached_zoom_paint_ms_debug", static_cast<int>(cachedPassMs));

    // Verify grid lines were automatically suppressed at sub-pixel cell size so colors stay varied.
    chart.resetVisibleRegion();
    const QImage exported = chart.exportImage(1.0);
    ASSERT_FALSE(exported.isNull());
    const QRectF pr = chart.plotRect();
    const QColor cA = exported.pixelColor(int(pr.left() + pr.width() * 0.25), int(pr.top() + pr.height() * 0.25));
    const QColor cB = exported.pixelColor(int(pr.left() + pr.width() * 0.50), int(pr.top() + pr.height() * 0.50));
    const QColor cC = exported.pixelColor(int(pr.left() + pr.width() * 0.78), int(pr.top() + pr.height() * 0.75));
    EXPECT_TRUE(cA != cB || cB != cC);
}

TEST(HeatMapChartTest, Contract_ColorBarMinimumCellSizePaddingAndCustomStops)
{
    HeatMapModel model;
    ASSERT_TRUE(model.setMatrix({{0.0, 50.0, 100.0}, {25.0, 75.0, 10.0}}));

    HeatMapChart chart;
    chart.resize(640, 400);
    chart.setModel(&model);
    chart.grab();
    const qreal widthWithBar = chart.plotRect().width();
    EXPECT_FALSE(chart.colorBarRect().isEmpty());

    chart.setColorBarVisible(false);
    chart.grab();
    EXPECT_TRUE(chart.colorBarRect().isEmpty());
    EXPECT_GT(chart.plotRect().width(), widthWithBar + 30.0);

    // minimumCellSize expands hints and stays capped at 16384 for large matrices.
    chart.setMinimumCellSize(QSize(120, 90));
    EXPECT_GT(chart.minimumSizeHint().width(), 260);
    EXPECT_GT(chart.sizeHint().height(), 220);
    EXPECT_LE(chart.sizeHint().width(), 16384);
    HeatMapModel huge;
    huge.setDataSnapshot(makeWaveData(1000, 1000));
    chart.setModel(&huge);
    EXPECT_EQ(chart.minimumSizeHint().width(), 16384);
    EXPECT_EQ(chart.minimumSizeHint().height(), 16384);

    // Coarse cell padding leaves bgLayerAlt gaps inside the plot surface.
    chart.setModel(&model);
    chart.setCellPadding(QSizeF(8.0, 8.0));
    chart.setGridLinesVisible(false);
    const QImage coarse = chart.exportImage(1.0);
    const QRectF c00 = chart.cellRect(0, 0);
    const QRectF c01 = chart.cellRect(0, 1);
    ASSERT_GT(c01.left() - c00.right(), 4.0);
    const QPoint gapPt(qRound((c00.right() + c01.left()) * 0.5), qRound(c00.center().y()));
    EXPECT_EQ(coarse.pixelColor(gapPt), chart.themeColorsRef().bgLayerAlt);

    // Invalid custom stops (< 2 finite) are ignored; valid stops sort and clamp.
    const auto prevScale = chart.colorScale();
    chart.setColorStops({{0.5, QColor("#FF0000")}});
    EXPECT_EQ(chart.colorScale(), prevScale);
    chart.setColorStops({{2.0, QColor("#FFFFFF")}, {-1.0, QColor("#000000")}});
    EXPECT_EQ(chart.colorScale(), HeatMapChart::Custom);
    EXPECT_EQ(chart.colorStops().first().first, 0.0);
    EXPECT_EQ(chart.colorStops().last().first, 1.0);
    EXPECT_TRUE(std::isnan(kNan));
    EXPECT_FALSE(chart.colorForValue(kNan).isValid());
}

TEST(HeatMapChartTest, Contract_EdgeStatesAndAllThemes)
{
    ThemeRestorer restorer;
    HeatMapChart chart;
    chart.resize(480, 320);

    HeatMapModel constantModel;
    constantModel.setMatrix({{7.5, 7.5}, {7.5, 7.5}});
    HeatMapModel allNanModel;
    allNanModel.setMatrix({{kNan, kNan}, {kNan, kNan}});

    for (auto theme : {FluentElement::Light, FluentElement::Dark, FluentElement::HighContrast}) {
        FluentElement::setTheme(theme);
        chart.onThemeUpdated();
        chart.setModel(nullptr);
        EXPECT_FALSE(chart.grab().toImage().isNull());

        chart.setModel(&constantModel);
        chart.setLoading(true);
        EXPECT_FALSE(chart.grab().toImage().isNull());

        chart.setLoading(false);
        EXPECT_LT(chart.minimumValue(), chart.maximumValue());
        EXPECT_FALSE(chart.grab().toImage().isNull());

        chart.setModel(&allNanModel);
        EXPECT_FALSE(chart.grab().toImage().isNull());
    }
}

TEST(HeatMapChartTest, Contract_HoverReadoutPopupAndSuffixRefresh)
{
    QWidget window;
    window.resize(640, 420);
    HeatMapModel model;
    model.setName(QStringLiteral("Sensor Temp"));
    model.setMatrix({{21.5, 34.0}, {42.25, kNan}});

    auto* chart = new HeatMapChart(&window);
    chart->setGeometry(0, 0, 640, 420);
    chart->setValueSuffix(QStringLiteral(" degC"));
    chart->setModel(&model);
    window.show();
    if (!tests::support::isHeadlessPlatform())
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    chart->grab();

    moveMouse(*chart, chart->cellRect(1, 0).center().toPoint());
    QPointer<dialogs_flyouts::Popup> popup = window.findChild<dialogs_flyouts::Popup*>();
    ASSERT_TRUE(popup);
    ASSERT_TRUE(popup->isOpen());

    const auto hasText = [&](const QString& needle) {
        for (auto* label : popup->findChildren<textfields::Label*>()) {
            if (label->text().contains(needle))
                return true;
        }
        return false;
    };
    EXPECT_TRUE(hasText(QStringLiteral(" degC")));
    EXPECT_TRUE(hasText(QStringLiteral("42.25")));

    chart->setValueSuffix(QStringLiteral(" degK"));
    QApplication::processEvents();
    ASSERT_TRUE(popup->isOpen());
    EXPECT_TRUE(hasText(QStringLiteral(" degK")));
    EXPECT_FALSE(hasText(QStringLiteral(" degC")));

    auto option = chart->option();
    option.readoutEnabled = false;
    ASSERT_TRUE(chart->setOption(option));
    EXPECT_FALSE(popup->isOpen());
    chart->setCurrentCell(0, 1);
    EXPECT_FALSE(popup->isOpen());
    EXPECT_EQ(chart->currentColumn(), 1);
    option.readoutEnabled = true;
    ASSERT_TRUE(chart->setOption(option));
    chart->setCurrentCell(0, 0);
    EXPECT_TRUE(popup->isOpen());
    chart->setEnabled(false);
    QApplication::processEvents();
    EXPECT_FALSE(popup->isOpen());
}

TEST(HeatMapChartTest, Contract_KeyboardNavigationAccessibilityAndEscapePolicy)
{
    QDialog dialog;
    dialog.resize(640, 420);
    auto* chart = new HeatMapChart(&dialog);
    chart->setGeometry(0, 0, 640, 420);
    chart->setTitle(QStringLiteral("Accessible Heat Map"));

    HeatMapModel model;
    model.setMatrix({
        {1, 2, 3},
        {4, 5, 6},
        {7, 8, 9},
    });
    chart->setModel(&model);
    dialog.show();
    if (!tests::support::isHeadlessPlatform())
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&dialog));
    chart->setFocus(Qt::TabFocusReason);

    QAccessibleInterface* iface = QAccessible::queryAccessibleInterface(chart);
    ASSERT_NE(iface, nullptr);
    EXPECT_EQ(iface->role(), QAccessible::Chart);
    EXPECT_EQ(iface->text(QAccessible::Name), QStringLiteral("Accessible Heat Map"));

    // Matrix mode: Up moves toward row 0, Down moves toward row 2.
    chart->setCurrentCell(1, 1);
    sendKey(*chart, Qt::Key_Up);
    EXPECT_EQ(chart->currentRow(), 0);
    sendKey(*chart, Qt::Key_Down);
    EXPECT_EQ(chart->currentRow(), 1);
    sendKey(*chart, Qt::Key_Right);
    EXPECT_EQ(chart->currentColumn(), 2);

    // Cartesian mode: Up moves toward higher row (row 2), Down moves toward row 0.
    chart->setCoordinateMode(HeatMapChart::Cartesian);
    chart->setCurrentCell(1, 1);
    sendKey(*chart, Qt::Key_Up);
    EXPECT_EQ(chart->currentRow(), 2);
    sendKey(*chart, Qt::Key_Down);
    EXPECT_EQ(chart->currentRow(), 1);

    QSignalSpy activatedSpy(chart, &HeatMapChart::cellActivated);
    sendKey(*chart, Qt::Key_Return);
    ASSERT_EQ(activatedSpy.count(), 1);
    EXPECT_EQ(activatedSpy.first().at(0).toInt(), 1);
    EXPECT_EQ(activatedSpy.first().at(1).toInt(), 1);

    // Escape resets zoom first without closing dialog; second Escape propagates.
    chart->setVisibleRegion(0, 2, 0, 2);
    ASSERT_TRUE(chart->isZoomed());
    QTest::keyClick(chart, Qt::Key_Escape);
    EXPECT_FALSE(chart->isZoomed());
    EXPECT_TRUE(dialog.isVisible());

    QTest::keyClick(chart, Qt::Key_Escape);
    EXPECT_FALSE(dialog.isVisible());
}

TEST(HeatMapChartTest, Contract_ExportPngCsvAndThreadClipboardSafety)
{
    HeatMapModel model;
    model.setName(QStringLiteral("Plate, \"A\""));
    model.setMatrix({{1.0, kNan, 3.0}, {4.5, 5.5, 6.5}}, {"r0", "r1"}, {"c0", "c,1", "c2"});

    HeatMapChart chart;
    chart.resize(400, 300);
    chart.setModel(&model);
    chart.setCurrentCell(0, 0);
    chart.setVisibleRegion(1, 1, 1, 2);

    const QByteArray fullCsv = chart.exportCsv(false);
    EXPECT_TRUE(fullCsv.startsWith("\"Plate, \"\"A\"\"\",\"c0\",\"c,1\",\"c2\"\r\n"));
    EXPECT_TRUE(fullCsv.contains("\"r0\",1,,3\r\n"));
    EXPECT_TRUE(fullCsv.contains("\"r1\",4.5,5.5,6.5\r\n"));

    const QByteArray regionCsv = chart.exportCsv(true);
    EXPECT_FALSE(regionCsv.contains("\"r0\""));
    EXPECT_FALSE(regionCsv.contains("\"c0\""));
    EXPECT_TRUE(regionCsv.contains("\"r1\",5.5,6.5\r\n"));

    const QImage scaled = chart.exportImage(2.0);
    EXPECT_EQ(scaled.size(), QSize(800, 600));
    EXPECT_TRUE(chart.exportImage(0.0).isNull());
    EXPECT_TRUE(chart.exportImage(50.0).isNull());

    const QByteArray png = chart.exportPng(1.0);
    ASSERT_GT(png.size(), 8);
    EXPECT_EQ(png.left(4), QByteArray("\x89PNG", 4));

    QSignalSpy copiedSpy(&chart, &HeatMapChart::dataCopied);
    QSignalSpy clipSpy(QApplication::clipboard(), &QClipboard::dataChanged);
    std::unique_ptr<QThread> worker(QThread::create([&] { chart.copyData(); }));
    worker->start();
    ASSERT_TRUE(worker->wait(2000));
    QApplication::processEvents();
    ASSERT_EQ(copiedSpy.count(), 1);
    EXPECT_FALSE(copiedSpy.first().first().toBool());
    EXPECT_EQ(clipSpy.count(), 0);
}

TEST(HeatMapChartTest, LargeClipboardCopiesCaptureTheRequestedSnapshot)
{
    HeatMapModel model;
    HeatMapChart chart;
    chart.setModel(&model);
    QVector<double> values(256 * 256, 1.25);
    values[0] = -9007199254740991.0;
    values[1] = kNan;
    ASSERT_TRUE(model.setValues(256, 256, values));
    const auto expected = chart.exportCsv();
    EXPECT_TRUE(expected.contains("\"0\",-9007199254740991,,1.25"));
    QSignalSpy copies(&chart, &HeatMapChart::dataCopied);
    chart.copyData();
    ASSERT_TRUE(model.setValue(0, 0, 7));
    if (copies.isEmpty())
        ASSERT_TRUE(copies.wait(5000));
    ASSERT_EQ(copies.count(), 1);
    ASSERT_TRUE(copies.first().first().toBool());
    EXPECT_EQ(QApplication::clipboard()->text().toUtf8(), expected);
}

TEST(HeatMapChartTest, NewerClipboardCopySupersedesPendingLargeSnapshot)
{
    HeatMapModel model;
    HeatMapChart chart;
    chart.setModel(&model);
    ASSERT_TRUE(model.setValues(256, 256, QVector<double>(256 * 256, 1.25)));
    QSignalSpy copies(&chart, &HeatMapChart::dataCopied);
    chart.copyData();
    ASSERT_TRUE(model.setMatrix({{42}}));
    chart.copyData();
    if (copies.count() < 2)
        ASSERT_TRUE(copies.wait(5000));
    ASSERT_EQ(copies.count(), 2);
    EXPECT_TRUE(copies.first().first().toBool());
    EXPECT_FALSE(copies.last().first().toBool());
    EXPECT_EQ(QApplication::clipboard()->text().toUtf8(), chart.exportCsv());
}

TEST(HeatMapChartTest, Contract_RollingWaterfallCoalescingAndScanlineParity)
{
    ThemeRestorer restorer;
    for (auto mode : {HeatMapChart::Matrix, HeatMapChart::Cartesian}) {
        // 1. Fixed valueRange hits fast LUT raster scanline scroll across multiple coalesced pushes.
        HeatMapModel streamModel;
        streamModel.setMaximumRows(6);
        streamModel.setMatrix(
            {
                {0.0, 10.0, 20.0, 30.0},
                {15.0, 25.0, 35.0, 45.0},
                {30.0, 40.0, 50.0, 60.0},
                {45.0, 55.0, 65.0, 75.0},
                {60.0, 70.0, 80.0, 90.0},
                {10.0, 20.0, 30.0, 100.0},
            },
            {"r0", "r1", "r2", "r3", "r4", "r5"}, {"c0", "c1", "c2", "c3"});

        QWidget window;
        window.resize(640, 420);
        auto* liveChart = new HeatMapChart(&window);
        liveChart->setGeometry(0, 0, 640, 420);
        liveChart->setCoordinateMode(mode);
        liveChart->setColorScale(HeatMapChart::Thermal);
        liveChart->setValueRange(0.0, 100.0);
        liveChart->setGridLinesVisible(false);
        liveChart->setModel(&streamModel);
        const QImage initialImg = liveChart->exportImage(1.0);
        ASSERT_FALSE(initialImg.isNull());

        // Push single rolling rows and multiple coalesced rows back-to-back while shown.
        window.show();
        if (!tests::support::isHeadlessPlatform())
            ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
        liveChart->grab();

        // Select row 2 and verify rolling shifts it down, then clears when scrolled off.
        liveChart->setCurrentCell(2, 1);
        ASSERT_EQ(liveChart->currentRow(), 2);
        ASSERT_TRUE(streamModel.appendRow({12.0, 34.0, 56.0, 78.0}, QStringLiteral("r6")));
        EXPECT_EQ(liveChart->currentRow(), 1);
        ASSERT_TRUE(streamModel.appendRows({{22.0, 44.0, 66.0, 88.0}, {5.0, kNan, 95.0, 100.0}},
            {QStringLiteral("r7"), QStringLiteral("r8")}));
        EXPECT_EQ(liveChart->currentRow(), -1);

        const QImage rolledImg = liveChart->exportImage(1.0);

        HeatMapModel refModel;
        ASSERT_TRUE(refModel.setDataSnapshot(streamModel.dataSnapshot()));
        HeatMapChart refChart;
        refChart.resize(640, 420);
        refChart.setCoordinateMode(mode);
        refChart.setColorScale(HeatMapChart::Thermal);
        refChart.setValueRange(0.0, 100.0);
        refChart.setGridLinesVisible(false);
        refChart.setModel(&refModel);
        const QImage refImg = refChart.exportImage(1.0);
        EXPECT_EQ(rolledImg, refImg);
        EXPECT_EQ(liveChart->exportCsv(), refChart.exportCsv());

        // 2. Auto valueRange where global maximum row (r5 = 100) scrolls off cleanly + growing matrix safety.
        HeatMapModel autoModel;
        autoModel.setMaximumRows(4);
        ASSERT_TRUE(autoModel.appendRow({10.0, 100.0, 20.0}, QStringLiteral("peak")));
        HeatMapChart autoChart;
        autoChart.resize(480, 320);
        autoChart.setCoordinateMode(mode);
        autoChart.setGridLinesVisible(false);
        autoChart.setModel(&autoModel);
        autoChart.show();
        autoChart.grab();

        // Grow without waiting for coalesce timer, then push past maximumRows to evict peak row.
        ASSERT_TRUE(autoModel.appendRows({{1.0, 2.0, 3.0}, {4.0, 5.0, 6.0}, {7.0, 8.0, 9.0}}));
        EXPECT_FALSE(autoChart.grab().toImage().isNull()); // dimensionMismatch rebuilds safely before constScanLine.
        ASSERT_TRUE(autoModel.appendRow({10.0, 11.0, 12.0}));

        HeatMapModel autoRefModel;
        ASSERT_TRUE(autoRefModel.setDataSnapshot(autoModel.dataSnapshot()));
        HeatMapChart autoRefChart;
        autoRefChart.resize(480, 320);
        autoRefChart.setCoordinateMode(mode);
        autoRefChart.setGridLinesVisible(false);
        autoRefChart.setModel(&autoRefModel);
        EXPECT_DOUBLE_EQ(autoChart.maximumValue(), 12.0);
        EXPECT_EQ(autoChart.exportImage(1.0), autoRefChart.exportImage(1.0));
    }
}

TEST(HeatMapChartTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP();

    if (tests::support::shouldCaptureVisualSnapshot()) {
        ThemeRestorer restorer;

        // Variant 1: Discrete Cartesian 8x6 grid with no color bar (Discussion #167 reference style).
        {
            HeatMapModel model;
            model.setName(QStringLiteral("Field intensity"));
            model.setDataSnapshot(makeDiscreteCartesianRefData());

            HeatMapChart chart;
            chart.setCoordinateMode(HeatMapChart::Cartesian);
            chart.setColorScale(HeatMapChart::Viridis);
            chart.setColorBarVisible(false);
            chart.setGridLinesVisible(true);
            chart.setXBounds(0.0, 8.0);
            chart.setYBounds(0.0, 6.0);
            chart.setTitle(QStringLiteral("Discrete Cartesian Heat Map (8 x 6)"));
            chart.setSubtitle(QStringLiteral("Bottom-left origin · crisp cell grid · color bar hidden"));
            chart.setXAxisTitle(QStringLiteral("X Axis"));
            chart.setYAxisTitle(QStringLiteral("Y Axis"));
            chart.setModel(&model);

            tests::support::VisualSnapshotOptions opts;
            opts.windowSize = QSize(760, 500);
            opts.variant = QStringLiteral("cartesian_ref_light");
            opts.theme = tests::support::VisualSnapshotTheme::Light;
            EXPECT_TRUE(tests::support::captureVisualSnapshot(&chart, opts));
        }

        // Variant 2: Thermal sensor plate in Light theme with ColorBar + NaN cutout.
        {
            HeatMapModel model;
            model.setName(QStringLiteral("Sensor temperature"));
            model.setDataSnapshot(makeWaveData(18, 24, false, true));

            HeatMapChart chart;
            chart.setCoordinateMode(HeatMapChart::Cartesian);
            chart.setColorScale(HeatMapChart::Thermal);
            chart.setColorBarVisible(true);
            chart.setColorBarTitle(QStringLiteral("Temp"));
            chart.setValueSuffix(QStringLiteral(" °C"));
            chart.setXBounds(0.0, 8.0);
            chart.setYBounds(0.0, 6.0);
            chart.setTitle(QStringLiteral("Thermal Distribution Plate (24 x 18)"));
            chart.setSubtitle(QStringLiteral("Cartesian axes · Thermal ramp · NaN sensor cutout"));
            chart.setXAxisTitle(QStringLiteral("Position X (mm)"));
            chart.setYAxisTitle(QStringLiteral("Position Y (mm)"));
            chart.setModel(&model);

            tests::support::VisualSnapshotOptions opts;
            opts.windowSize = QSize(820, 520);
            opts.variant = QStringLiteral("thermal_light");
            opts.theme = tests::support::VisualSnapshotTheme::Light;
            EXPECT_TRUE(tests::support::captureVisualSnapshot(&chart, opts));
        }

        // Variant 3: Dark theme Matrix mode with cell padding and adaptive-contrast values.
        {
            HeatMapModel model;
            model.setName(QStringLiteral("Deviation"));
            const std::vector<std::vector<double>> matrix = {
                {-10.5, -6.2, -1.8, 2.4, 7.1, 11.4, 8.2, 3.0},
                {-8.1, -3.5, 0.4, 5.8, 10.2, 9.6, 4.1, -1.2},
                {-4.0, 1.2, 6.5, 11.9, 8.4, 3.3, -2.5, -6.8},
                {0.8, 4.7, 9.1, 6.2, 1.5, -4.4, -8.9, -11.2},
                {3.6, 7.8, 4.9, -0.6, -5.7, -9.8, -6.3, -2.1},
                {6.0, 2.5, -2.2, -7.4, -11.0, -5.2, -1.0, 4.8},
            };
            const QStringList days = {QStringLiteral("Mon"), QStringLiteral("Tue"), QStringLiteral("Wed"),
                QStringLiteral("Thu"), QStringLiteral("Fri"), QStringLiteral("Sat")};
            const QStringList channels = {QStringLiteral("Ch1"), QStringLiteral("Ch2"), QStringLiteral("Ch3"),
                QStringLiteral("Ch4"), QStringLiteral("Ch5"), QStringLiteral("Ch6"), QStringLiteral("Ch7"),
                QStringLiteral("Ch8")};
            model.setStdMatrix(matrix, days, channels);

            HeatMapChart chart;
            chart.setCoordinateMode(HeatMapChart::Matrix);
            chart.setColorScale(HeatMapChart::CoolWarm);
            chart.setValueRange(-12.0, 12.0);
            chart.setCellPadding(QSizeF(5.0, 5.0));
            chart.setCellValuesVisible(true);
            chart.setColorBarVisible(true);
            chart.setColorBarTitle(QStringLiteral("Delta"));
            chart.setTitle(QStringLiteral("Channel Deviation Matrix (Dark Mode)"));
            chart.setSubtitle(QStringLiteral("Matrix coordinates · 5px cell padding · auto text contrast"));
            chart.setModel(&model);
            chart.setCurrentCell(2, 3);

            tests::support::VisualSnapshotOptions opts;
            opts.windowSize = QSize(820, 520);
            opts.variant = QStringLiteral("matrix_dark");
            opts.theme = tests::support::VisualSnapshotTheme::Dark;
            EXPECT_TRUE(tests::support::captureVisualSnapshot(&chart, opts));
        }

        // Variant 4: Dark theme 1000x1000 full view vs zoomed 36x28 sub-region side by side.
        {
            HeatMapModel denseModel;
            denseModel.setName(QStringLiteral("Interference"));
            denseModel.setDataSnapshot(makeWaveData(1000, 1000, false, false));

            QWidget container;
            auto* rowLayout = new QHBoxLayout(&container);
            rowLayout->setContentsMargins(12, 12, 12, 12);
            rowLayout->setSpacing(12);

            auto* fullChart = new HeatMapChart(&container);
            fullChart->setCoordinateMode(HeatMapChart::Cartesian);
            fullChart->setColorScale(HeatMapChart::Thermal);
            fullChart->setTitle(QStringLiteral("Full Matrix (1000 x 1000)"));
            fullChart->setSubtitle(QStringLiteral("1,000,000 cells · LUT raster · auto-suppressed grid"));
            fullChart->setColorBarVisible(false);
            fullChart->setModel(&denseModel);

            auto* zoomChart = new HeatMapChart(&container);
            zoomChart->setCoordinateMode(HeatMapChart::Cartesian);
            zoomChart->setColorScale(HeatMapChart::Thermal);
            zoomChart->setTitle(QStringLiteral("Zoomed Sub-Region (32 x 24)"));
            zoomChart->setSubtitle(QStringLiteral("Same 1M model · setVisibleRegion · restored grid"));
            zoomChart->setColorBarVisible(true);
            zoomChart->setModel(&denseModel);
            zoomChart->setVisibleRegion(510, 24, 410, 32);

            rowLayout->addWidget(fullChart, 1);
            rowLayout->addWidget(zoomChart, 1);

            tests::support::VisualSnapshotOptions opts;
            opts.windowSize = QSize(1160, 520);
            opts.variant = QStringLiteral("dense_1m_dark");
            opts.theme = tests::support::VisualSnapshotTheme::Dark;
            EXPECT_TRUE(tests::support::captureVisualSnapshot(&container, opts));
        }

        // Variant 5: Light theme Accent ramp with selected cell highlight.
        {
            HeatMapModel model;
            model.setName(QStringLiteral("Load"));
            model.setDataSnapshot(makeWaveData(10, 14, true, false));

            HeatMapChart chart;
            chart.setCoordinateMode(HeatMapChart::Matrix);
            chart.setColorScale(HeatMapChart::Accent);
            chart.setGridLinesVisible(true);
            chart.setColorBarVisible(true);
            chart.setValueSuffix(QStringLiteral("%"));
            chart.setTitle(QStringLiteral("Cluster Core Utilization (Accent)"));
            chart.setSubtitle(QStringLiteral("Theme-adaptive Fluent accent scale · active cursor highlight"));
            chart.setModel(&model);
            chart.setCurrentCell(4, 6);

            tests::support::VisualSnapshotOptions opts;
            opts.windowSize = QSize(820, 520);
            opts.variant = QStringLiteral("accent_light");
            opts.theme = tests::support::VisualSnapshotTheme::Light;
            EXPECT_TRUE(tests::support::captureVisualSnapshot(&chart, opts));
        }
        return;
    }

    // Interactive FluentQt preview window when launched directly.
    ThemeRestorer restorer;
    QWidget preview;
    auto* window = &preview;
    window->setWindowTitle(QStringLiteral("HeatMapChart Preview"));
    window->resize(1040, 680);

    auto* rootLayout = new QVBoxLayout(window);
    rootLayout->setContentsMargins(16, 16, 16, 16);
    rootLayout->setSpacing(12);

    auto* controlsLayout = new QHBoxLayout;
    controlsLayout->setSpacing(12);

    auto* sizeCombo = new basicinput::ComboBox(window);
    sizeCombo->addItems({QStringLiteral("8 x 6"), QStringLiteral("24 x 18"), QStringLiteral("128 x 128"),
        QStringLiteral("1000 x 1000")});

    auto* scaleCombo = new basicinput::ComboBox(window);
    scaleCombo->addItems(
        {QStringLiteral("Thermal"), QStringLiteral("Viridis"), QStringLiteral("Accent"), QStringLiteral("CoolWarm")});

    auto* cartesianToggle = new basicinput::ToggleSwitch(window);
    cartesianToggle->setOnContent(QStringLiteral("Cartesian"));
    cartesianToggle->setOffContent(QStringLiteral("Matrix"));
    cartesianToggle->setIsOn(true);

    auto* colorBarToggle = new basicinput::ToggleSwitch(window);
    colorBarToggle->setOnContent(QStringLiteral("Bar On"));
    colorBarToggle->setOffContent(QStringLiteral("Bar Off"));
    colorBarToggle->setIsOn(true);

    auto* gridToggle = new basicinput::ToggleSwitch(window);
    gridToggle->setOnContent(QStringLiteral("Grid On"));
    gridToggle->setOffContent(QStringLiteral("Grid Off"));
    gridToggle->setIsOn(true);

    auto* themeToggle = new basicinput::ToggleSwitch(window);
    themeToggle->setOnContent(QStringLiteral("Dark"));
    themeToggle->setOffContent(QStringLiteral("Light"));

    auto* paddingSlider = new basicinput::Slider(Qt::Horizontal, window);
    paddingSlider->setRange(0, 8);
    paddingSlider->setValue(0);
    paddingSlider->setFixedWidth(120);

    controlsLayout->addWidget(sizeCombo);
    controlsLayout->addWidget(scaleCombo);
    controlsLayout->addWidget(cartesianToggle);
    controlsLayout->addWidget(colorBarToggle);
    controlsLayout->addWidget(gridToggle);
    controlsLayout->addWidget(paddingSlider);
    controlsLayout->addStretch();
    controlsLayout->addWidget(themeToggle);
    rootLayout->addLayout(controlsLayout);

    auto* model = new HeatMapModel(window);
    model->setName(QStringLiteral("Intensity"));
    model->setDataSnapshot(makeDiscreteCartesianRefData());

    auto* chart = new HeatMapChart(window);
    chart->setCoordinateMode(HeatMapChart::Cartesian);
    chart->setTitle(QStringLiteral("Interactive HeatMapChart Preview"));
    chart->setSubtitle(QStringLiteral("Ctrl+Wheel to zoom · Escape to reset"));
    chart->setModel(model);
    rootLayout->addWidget(chart, 1);

    QObject::connect(sizeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), window, [model, chart](int index) {
        if (index == 0) {
            model->setDataSnapshot(makeDiscreteCartesianRefData());
            chart->setXBounds(0.0, 8.0);
            chart->setYBounds(0.0, 6.0);
        } else if (index == 1) {
            model->setDataSnapshot(makeWaveData(18, 24, false, true));
            chart->resetXBounds();
            chart->resetYBounds();
        } else if (index == 2) {
            model->setDataSnapshot(makeWaveData(128, 128, false, false));
            chart->resetXBounds();
            chart->resetYBounds();
        } else {
            model->setDataSnapshot(makeWaveData(1000, 1000, false, false));
            chart->resetXBounds();
            chart->resetYBounds();
        }
    });
    QObject::connect(scaleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), chart, [chart](int index) {
        chart->setColorScale(static_cast<HeatMapChart::ColorScale>(index));
    });
    QObject::connect(cartesianToggle, &basicinput::ToggleSwitch::toggled, chart, [chart](bool on) {
        chart->setCoordinateMode(on ? HeatMapChart::Cartesian : HeatMapChart::Matrix);
    });
    QObject::connect(colorBarToggle, &basicinput::ToggleSwitch::toggled, chart, &HeatMapChart::setColorBarVisible);
    QObject::connect(gridToggle, &basicinput::ToggleSwitch::toggled, chart, &HeatMapChart::setGridLinesVisible);
    QObject::connect(paddingSlider, &QSlider::valueChanged, chart, [chart](int v) {
        chart->setCellPadding(QSizeF(double(v), double(v)));
    });
    QObject::connect(themeToggle, &basicinput::ToggleSwitch::toggled, window, [](bool dark) {
        FluentElement::setTheme(dark ? FluentElement::Dark : FluentElement::Light);
    });

    window->show();
    qApp->exec();
}
