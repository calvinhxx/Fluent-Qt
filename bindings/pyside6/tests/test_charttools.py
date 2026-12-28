"""Check the real optional extension with application-owned Qt models."""
from concurrent.futures import ThreadPoolExecutor
import math
import unittest

import shiboken6

from PySide6.QtCore import QDateTime, QEvent, QPointF, Qt
from PySide6.QtGui import QStandardItemModel
from PySide6.QtWidgets import QApplication, QWidget

from fluentqt import ChartData, ChartModel, ChartValidationResult, DataGrid, LineChart, ScatterChart
from fluentqt.charttools import ChartDataset, ChartEncode, ChartToolsSession


class ChartToolsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def test_mapping_keeps_ids_and_rejects_old_publication(self):
        model = QStandardItemModel(4, 3)
        for i, values in enumerate([("B", 2, 20), ("A", 1, 30), ("C", 2, 10), ("D", 3, 50)]):
            for j, value in enumerate(values):
                model.setData(model.index(i, j), value)
        fields = ChartEncode()
        fields.xColumn, fields.yColumn, fields.idColumn = 1, 2, 0
        source = ChartDataset.fromModel(model, fields)
        self.assertTrue(source.isValid(), source.errorString())
        data = source.filterY(10, 45).sortByX()
        model.clear()
        dest = ChartModel()
        self.assertTrue(data.publish(dest, 0, ChartData.Order.SortedX).success)
        self.assertEqual(dest.dataId(0), "A")
        self.assertEqual(source.publish(dest, 0).error, ChartValidationResult.Error.RevisionConflict)
        binned = source.aggregateX(1, ChartDataset.Reduction.Mean)
        self.assertTrue(binned.publish(dest, 1).success)
        self.assertEqual(dest.pointAt(1), QPointF(2, 15))
        self.assertEqual(source.downsample(3).size(), 3)
        self.assertFalse(data.filterY(10, 3).publish(dest, 2).success)
        self.assertEqual(dest.revision(), 2)

    def test_detached_timestamp_data_can_be_indexed_in_worker(self):
        source = QStandardItemModel(5, 2)
        epoch = 1700000000000
        for row in range(5):
            source.setData(source.index(row, 0), QDateTime.fromMSecsSinceEpoch(epoch + row))
            source.setData(source.index(row, 1), float("nan") if row == 2 else row)
        dataset = ChartDataset.fromModel(source, ChartEncode())
        self.assertTrue(dataset.isValid(), dataset.errorString())
        model = ChartModel()
        revision = model.revision()
        with ThreadPoolExecutor(max_workers=1) as executor:
            data = executor.submit(dataset.toChartData, ChartData.Order.SortedX).result(timeout=10)
        self.assertTrue(model.replaceIfCurrent(data, revision).success)
        self.assertTrue(math.isnan(model.pointAt(2).y()))
        self.assertEqual(model.pointAt(2).x(), epoch + 2)
        self.assertFalse(dataset.downsample(3).toChartData().isValid())

    def test_bookmarks_resolve_ids_after_refresh_and_expire_on_stop(self):
        tools = ChartToolsSession()
        chart = LineChart()
        data = ChartModel(chart)
        data.setSamples([QPointF(0, 2), QPointF(1, 5)], ChartData.Order.SortedX, ["a", "b"])
        chart.setModel(data)
        chart.setSeriesId(0, "temp")
        self.assertFalse(tools.saveBookmark(chart, "full"))
        self.assertTrue(tools.activate())
        self.assertTrue(tools.saveBookmark(chart, "full"))
        chart.setXRange(0.5, 1.5)
        self.assertTrue(chart.setCurrentPointById("temp", "b"))
        self.assertTrue(tools.saveBookmark(chart, "peak", "Check fan"))
        self.assertTrue(tools.restoreBookmark(chart, "full"))
        self.assertTrue(chart.isAutoRange())
        self.assertEqual(chart.currentRow(), -1)
        data.setSamples([QPointF(1, 7)], ChartData.Order.SortedX, ["b"])
        self.assertTrue(tools.restoreBookmark(chart, "peak"))
        self.assertEqual((chart.currentRow(), chart.minimumX()), (0, 0.5))
        self.assertEqual(tools.bookmarkNames(chart), ["full", "peak"])
        self.assertEqual(tools.bookmarkNote(chart, "peak"), "Check fan")
        self.assertEqual(tools.bookmarkSeriesIds(chart, "peak"), ["temp"])
        self.assertTrue(tools.removeBookmark(chart, "peak"))
        self.assertTrue(tools.deactivate())
        self.assertTrue(tools.activate())
        self.assertEqual(tools.bookmarkNames(chart), [])

    def test_visible_chart_deleted_before_dashboard(self):
        host = QWidget()
        self.addCleanup(host.close)
        session = ChartToolsSession(host)
        self.assertTrue(session.activate())
        chart = ScatterChart(host)
        data = ChartModel(chart)
        data.setPoints([QPointF(0, 2), QPointF(1, 5)])
        chart.setModel(data)
        self.assertTrue(session.enableBrush(chart))
        host.show()
        self.app.processEvents()
        self.assertTrue(chart.isVisible())
        chart.deleteLater()
        self.app.sendPostedEvents(None, QEvent.Type.DeferredDelete)
        self.assertFalse(shiboken6.isValid(chart))
        self.assertTrue(session.isActive())
        self.assertTrue(session.deactivate())

    def test_brush_link_and_disconnect(self):
        data = ChartModel()
        data.setPoints([QPointF(i, i * 2) for i in range(10)])
        chart = ScatterChart()
        line = LineChart()
        grid = DataGrid()
        for view in (chart, line, grid):
            view.setModel(data)
        tools = ChartToolsSession()
        self.assertFalse(tools.linkXAxis([chart, line]))
        self.assertTrue(tools.activate())
        self.assertTrue(tools.linkXAxis([chart, line]))
        self.assertTrue(tools.linkSelection(chart, grid))
        chart.setCurrentPoint(0, 4)
        self.assertEqual(grid.currentIndex().row(), 4)
        grid.setCurrentIndex(data.index(3, 0))
        self.assertEqual(chart.currentRow(), 3)
        self.assertTrue(tools.enableBrush(line))
        events = []
        tools.rangeBrushed.connect(lambda view, low, high: events.append((view, low, high)))
        self.assertTrue(tools.brushX(line, 1, 7))
        self.assertEqual(events, [(line, 1, 7)])
        self.assertEqual(chart.minimumX(), 1)
        self.assertTrue(tools.setVisualMap(chart, 1, 8, Qt.GlobalColor.blue, Qt.GlobalColor.red))
        tools.clearVisualMap(chart)
        plain = chart.exportImage()
        self.assertTrue(tools.setVisualMap(chart, 1, 8, Qt.GlobalColor.blue, Qt.GlobalColor.red, 0))
        self.assertNotEqual(plain, chart.exportImage())
        tools.clearVisualMap(chart, 0)
        self.assertEqual(plain, chart.exportImage())
        self.assertTrue(tools.addThreshold(chart, 7, "Limit"))
        self.assertTrue(tools.addTrendLine(line))
        self.assertTrue(tools.addAnnotation(line, QPointF(2, 4), "A"))
        tools.clearMarks(line)
        self.assertTrue(tools.unlinkXAxis(line))
        self.assertTrue(tools.unlinkSelection(grid))
        self.assertFalse(tools.unlinkSelection(grid))
        self.assertTrue(tools.deactivate())
        line.resetXRange()
        self.assertEqual(chart.maximumX(), 7)
        self.assertIs(grid.model(), data)
        self.assertEqual(chart.currentRow(), 3)


if __name__ == "__main__":
    unittest.main()
