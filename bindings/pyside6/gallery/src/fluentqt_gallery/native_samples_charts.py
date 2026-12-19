"""Native chart samples with caller-owned, shareable models."""

from textwrap import dedent
from .native_samples import register_source_samples
from .native_source_files import complete_sample_source_files


_REFERENCE_MATRIX = (
    (12, 18, 26, 39, 54, 48, 31, 16),
    (20, 35, 52, 74, 83, 66, 44, 24),
    (32, 58, 86, 98, 92, 77, 51, 29),
    (28, 49, 76, 88, 79, 64, 42, 22),
    (19, 34, 48, 57, 51, 38, 25, 14),
    (10, 15, 22, 27, 24, 19, 13, 8),
)


def _script(body: str) -> str:
    return (
        "import fluentqt\n"
        "from PySide6.QtCore import QMargins, QPointF, Qt\n"
        "from PySide6.QtWidgets import QHBoxLayout, QVBoxLayout, QWidget\n\n"
        + dedent(body).strip() + "\n"
    )


def _matrix_script(body: str) -> str:
    rows = "\n".join(f"    {row!r}," for row in _REFERENCE_MATRIX)
    return _script(f"reference_matrix = (\n{rows}\n)\n\n" + dedent(body).strip())


def heat_map_workbench_source_files(result):
    return complete_sample_source_files(result, "heat_map_workbench.py")


def heat_map_inspector_source_files(result):
    return complete_sample_source_files(result, "heat_map_inspector.py")


def heat_map_workbench_usage():
    return _matrix_script("""
        # The 8 x 6 preset uses the reference sensor matrix.
        chart = fluentqt.HeatMapChart()
        model = fluentqt.HeatMapModel(chart)
        model.setMatrix(reference_matrix)
        chart.setModel(model)
        chart.setCoordinateMode(fluentqt.HeatMapChart.CoordinateMode.Cartesian)
        chart.setXBounds(0, model.columnCount())
        chart.setYBounds(0, model.rowCount())
        chart.setColorBarVisible(True)
    """)


register_source_samples(
    "chart-view",
    ("ChartModel", "ChartView", "AreaChart", "Sparkline", "ComboBox", "Button", "CheckBox", "DataGrid", "Card", "Label"),
    {
        "chart-view-export": (
            "panel",
            _script('''
                panel = QWidget()
                layout = QVBoxLayout(panel)
                chart = fluentqt.ChartView(panel)
                chart.setMinimumHeight(320)
                chart.setTitle("Response time")
                model = fluentqt.ChartModel(panel)
                model.setName("Primary")
                model.setPoints([QPointF(0, 18), QPointF(1, 32),
                                 QPointF(2, 24), QPointF(3, 48)])
                chart.setModel(model)
                copy = fluentqt.Button("Copy image", panel)
                data = fluentqt.Button("Copy data", panel)
                chart.setObjectName("chartExportPreview")
                copy.setObjectName("chartCopyImageButton")
                data.setObjectName("chartCopyDataButton")
                def feedback(message, ok):
                    fluentqt.Toast.showOrUpdateToast(
                        panel, "gallery.action-feedback", message,
                        fluentqt.Toast.Success if ok else fluentqt.Toast.Warning,
                        2200 if ok else 4500, fluentqt.Toast.Top,
                        QMargins(16, 50, 16, 16),
                    )
                copy.clicked.connect(lambda: chart.copyImage(2))
                data.clicked.connect(lambda: chart.copyData())
                chart.imageCopied.connect(lambda ok: feedback(
                    "Image copied" if ok else "Could not copy image. Try again.", ok
                ))
                chart.dataCopied.connect(lambda ok: feedback(
                    "Data copied" if ok else "Could not copy data. Try again.", ok
                ))
                layout.addWidget(chart)
                actions = QHBoxLayout()
                actions.addWidget(copy)
                actions.addWidget(data)
                actions.addStretch()
                layout.addLayout(actions)
            '''),
        ),
        "chart-view-basic": (
            "chart",
            _script("""
                chart = fluentqt.ChartView()
                chart.setMinimumHeight(420)
                chart.setTitle("Sample response times")
                primary = fluentqt.ChartModel(chart)
                primary.setName("Primary")
                primary.setPoints([QPointF(x, y) for x, y in enumerate([18, 32, 24, 48, 36, 54, 42])])
                secondary = fluentqt.ChartModel(chart)
                secondary.setName("Secondary")
                secondary.setPoints([QPointF(x, y) for x, y in enumerate([12, 20, 18, 32, 28, 38, 30])])
                chart.setModel(primary)
                chart.addSeries(secondary)
            """),
        ),
        "chart-view-types": (
            "panel",
            _script("""
                panel = QWidget()
                layout = QVBoxLayout(panel)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(12)
                model = fluentqt.ChartModel(panel)
                model.setName("Latency (UTC)")
                model.setMaximumPoints(60)
                start = 1704067200000.0
                model.setPoints([QPointF(start + i * 1000, y)
                                 for i, y in enumerate([18, 32, 24, 48, 36, 54, 42])])
                chart = fluentqt.ChartView(panel)
                chart.setObjectName("chartPresentation")
                chart.setModel(model)
                chart.setMinimumHeight(420)
                presentation = fluentqt.ComboBox(panel)
                presentation.setObjectName("chartType")
                presentation.setAccessibleName("Chart presentation")
                presentation.addItems(["Line", "Area", "Bar", "Horizontal bar"])
                presentation.addItems(["Pie", "Donut", "Scatter", "Sparkline"])
                presentation.setCurrentIndex(2)
                readout = fluentqt.CheckBox("Show readout", panel)
                readout.setObjectName("chartReadoutToggle")
                readout.setChecked(True)

                def apply_options():
                    option = chart.option()
                    option.type = fluentqt.ChartView.ChartType(presentation.currentIndex())
                    option.xAxisFormat = fluentqt.ChartView.XAxisFormat.UtcMilliseconds
                    option.valueSuffix = " ms"
                    option.readoutEnabled = readout.isChecked()
                    chart.setOption(option)

                apply_options()
                presentation.currentIndexChanged.connect(apply_options)
                readout.toggled.connect(apply_options)
                append = fluentqt.Button("Append sample batch", panel)
                append.setObjectName("chartAppendBatch")

                def append_batch():
                    x = model.maximumX()
                    model.appendPoints([QPointF(x + 1000, 30), QPointF(x + 2000, 58), QPointF(x + 3000, 40)])

                append.clicked.connect(append_batch)
                actions = QHBoxLayout()
                actions.addWidget(append)
                actions.addWidget(readout)
                actions.addStretch()
                layout.addWidget(presentation)
                layout.addWidget(chart)
                layout.addLayout(actions)
            """),
        ),
        "chart-view-shared-model": (
            "panel",
            _script("""
                panel = QWidget()
                layout = QVBoxLayout(panel)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(12)
                model = fluentqt.ChartModel(panel)
                model.setName("Sample signal")
                model.setPoints([QPointF(x, y) for x, y in enumerate([18, 32, 24, 48, 36, 54, 42])])
                detail = fluentqt.ChartView(panel)
                detail.setChartType(fluentqt.ChartView.ChartType.Area)
                detail.setModel(model)
                detail.setMinimumHeight(420)
                trend = fluentqt.Sparkline(panel)
                trend.setModel(model)
                trend.setFixedSize(220, 52)
                append = fluentqt.Button("Append sample batch", panel)

                def append_batch():
                    x = model.maximumX()
                    model.appendPoints([QPointF(x + 1, 30), QPointF(x + 2, 58), QPointF(x + 3, 40)])

                append.clicked.connect(append_batch)
                layout.addWidget(detail)
                layout.addWidget(trend)
                layout.addWidget(append, 0, Qt.AlignLeft)
            """),
        ),
        "chart-view-linked-analysis": (
            "panel",
            _script("""
                from PySide6.QtGui import QStandardItem, QStandardItemModel
                from PySide6.QtWidgets import QAbstractItemView, QBoxLayout, QHeaderView

                class _LinkedAnalyticsCard(fluentqt.Card):
                    def __init__(self, parent=None):
                        super().__init__(parent)
                        self._charts_row = None

                    def resizeEvent(self, event):
                        super().resizeEvent(event)
                        if self._charts_row is not None:
                            self._charts_row.setDirection(
                                QBoxLayout.Direction.TopToBottom
                                if self.width() < 760
                                else QBoxLayout.Direction.LeftToRight
                            )

                dataset = [
                    ("Auth Gateway", "Americas", 24.0, 420.0),
                    ("Billing API", "Americas", 38.0, 310.0),
                    ("Search Edge", "Europe", 19.0, 560.0),
                    ("Sync Worker", "Europe", 44.0, 240.0),
                    ("Media CDN", "APAC", 29.0, 490.0),
                    ("Realtime Bus", "APAC", 15.0, 630.0),
                ]
                panel = _LinkedAnalyticsCard()
                panel.setObjectName("linkedAnalyticsWorkbench")
                panel.setBorderVisible(False)
                panel.setMaximumWidth(1080)
                body = QVBoxLayout(panel)
                body.setContentsMargins(16, 16, 16, 16)
                body.setSpacing(14)

                toolbar = QHBoxLayout()
                toolbar.setSpacing(10)
                region_filter = fluentqt.ComboBox(panel)
                region_filter.setObjectName("linkedFilterCombo")
                region_filter.setAccessibleName("Region filter")
                region_filter.setFixedWidth(180)
                region_filter.addItems(["All regions", "Americas", "Europe", "APAC"])
                toolbar.addWidget(region_filter)

                reset_btn = fluentqt.Button("Reset filter", panel)
                reset_btn.setObjectName("linkedResetFilterButton")
                reset_btn.setFluentStyle(fluentqt.Button.Subtle)
                reset_btn.setEnabled(False)
                toolbar.addWidget(reset_btn)

                summary = fluentqt.Label(panel)
                summary.setObjectName("linkedSummaryLabel")
                summary.setFluentTypography(fluentqt.FontRole.Caption)
                summary.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                summary.setWordWrap(True)
                toolbar.addWidget(summary, 1)
                body.addLayout(toolbar)

                charts_row = QBoxLayout(QBoxLayout.Direction.LeftToRight)
                charts_row.setSpacing(16)
                panel._charts_row = charts_row
                latency_model = fluentqt.ChartModel(panel)
                latency_model.setName("P95 Latency")
                latency_chart = fluentqt.ChartView(panel)
                latency_chart.setObjectName("linkedLatencyChart")
                latency_chart.setChartType(fluentqt.ChartView.ChartType.Line)
                latency_chart.setTitle("P95 Latency")
                latency_chart.setSubtitle("Milliseconds by service")
                latency_chart.setValueSuffix(" ms")
                latency_chart.setFixedHeight(260)
                latency_chart.setModel(latency_model)
                charts_row.addWidget(latency_chart, 1)

                throughput_model = fluentqt.ChartModel(panel)
                throughput_model.setName("Throughput")
                throughput_chart = fluentqt.ChartView(panel)
                throughput_chart.setObjectName("linkedThroughputChart")
                throughput_chart.setChartType(fluentqt.ChartView.ChartType.Bar)
                throughput_chart.setTitle("Throughput")
                throughput_chart.setSubtitle("Requests per second")
                throughput_chart.setValueSuffix(" req/s")
                throughput_chart.setFixedHeight(260)
                throughput_chart.setModel(throughput_model)
                charts_row.addWidget(throughput_chart, 1)
                body.addLayout(charts_row)

                grid_model = QStandardItemModel(panel)
                grid = fluentqt.DataGrid(panel)
                grid.setObjectName("linkedMetricsGrid")
                grid.setAccessibleName("Service telemetry metrics")
                grid.setModel(grid_model)
                grid.setBorderVisible(False)
                grid.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
                grid.setSelectionMode(fluentqt.SelectionMode.Single)
                grid.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
                grid.setMinimumHeight(200)
                body.addWidget(grid, 1)

                visible_rows = []
                state = {"syncing": False}

                def update_summary(row):
                    reset_btn.setEnabled(region_filter.currentIndex() != 0 or row >= 0)
                    if 0 <= row < len(visible_rows):
                        service, region, lat, rps = visible_rows[row]
                        summary.setText(f"{service} ({region}) · {round(lat)} ms · {round(rps)} req/s")
                    else:
                        summary.setText(f"Showing {len(visible_rows)} services · click a grid row or chart point")

                def sync_row(row):
                    if state["syncing"]:
                        return
                    state["syncing"] = True
                    clamped = row if 0 <= row < len(visible_rows) else -1
                    if clamped >= 0:
                        grid.setCurrentIndex(grid_model.index(clamped, 0))
                        grid.selectRow(clamped)
                    else:
                        grid.clearSelection()
                    latency_chart.setCurrentPoint(0, clamped)
                    throughput_chart.setCurrentPoint(0, clamped)
                    state["syncing"] = False
                    update_summary(clamped)

                def apply_filter(index):
                    state["syncing"] = True
                    region = region_filter.itemText(index)
                    visible_rows.clear()
                    labels = []
                    latency_points = []
                    throughput_points = []
                    grid_model.clear()
                    grid_model.setHorizontalHeaderLabels(["Service", "Region", "P95 Latency", "Throughput"])
                    for row in dataset:
                        if index > 0 and row[1] != region:
                            continue
                        x = len(visible_rows)
                        visible_rows.append(row)
                        labels.append(row[0])
                        latency_points.append(QPointF(x, row[2]))
                        throughput_points.append(QPointF(x, row[3]))
                        grid_model.appendRow([
                            QStandardItem(row[0]),
                            QStandardItem(row[1]),
                            QStandardItem(f"{round(row[2])} ms"),
                            QStandardItem(f"{round(row[3])} req/s"),
                        ])
                    latency_model.setPoints(latency_points, labels)
                    throughput_model.setPoints(throughput_points, labels)
                    grid.horizontalHeader().setSectionResizeMode(0, QHeaderView.ResizeMode.Stretch)
                    grid.clearSelection()
                    latency_chart.setCurrentPoint(0, -1)
                    throughput_chart.setCurrentPoint(0, -1)
                    state["syncing"] = False
                    update_summary(-1)

                region_filter.currentIndexChanged.connect(apply_filter)
                reset_btn.clicked.connect(lambda: region_filter.setCurrentIndex(0) if region_filter.currentIndex() != 0 else sync_row(-1))
                grid.selectionModel().currentRowChanged.connect(lambda cur, _prev: sync_row(cur.row() if cur.isValid() else -1))
                grid.clicked.connect(lambda idx: sync_row(idx.row() if idx.isValid() else -1))
                latency_chart.currentPointChanged.connect(lambda _s, r: sync_row(r))
                throughput_chart.currentPointChanged.connect(lambda _s, r: sync_row(r))
                latency_chart.rangeActivated.connect(lambda _s, first, _last: sync_row(first))
                throughput_chart.rangeActivated.connect(lambda _s, first, _last: sync_row(first))
                apply_filter(0)
            """),
        ),
    },
)

register_source_samples('line-chart', ('LineChart', "ChartModel"), {
    'line-chart-basic': ("chart", _script("""
        chart = fluentqt.LineChart()
        chart.setObjectName("chartPresentation")
        chart.setMinimumHeight(420)
        chart.setTitle('Response time')
        chart.setSubtitle('Milliseconds · last 7 days')
        model = fluentqt.ChartModel(chart)
        model.setName("Primary")
        values = [27, 32, 28, 34, 30, 36, 34, 32, 41, 39, 37, 42, 46, 43, 40,
         46, 42, 47, 52, 48, 54, 59, 56, 61, 57, 60, 58, 64, 59, 66,
         62]
        labels = ['Mon', 'Mon, 04:48', 'Mon, 09:36', 'Mon, 14:24',
         'Mon, 19:12', 'Tue', 'Tue, 04:48', 'Tue, 09:36',
         'Tue, 14:24', 'Tue, 19:12', 'Wed', 'Wed, 04:48',
         'Wed, 09:36', 'Wed, 14:24', 'Wed, 19:12', 'Thu',
         'Thu, 04:48', 'Thu, 09:36', 'Thu, 14:24', 'Thu, 19:12',
         'Fri', 'Fri, 04:48', 'Fri, 09:36', 'Fri, 14:24',
         'Fri, 19:12', 'Sat', 'Sat, 04:48', 'Sat, 09:36',
         'Sat, 14:24', 'Sat, 19:12', 'Sun']
        model.setPoints([QPointF(i, y) for i, y in enumerate(values)], labels)
        chart.setModel(model)
        secondary = fluentqt.ChartModel(chart)
        secondary.setName("Secondary")
        secondary_values = [14, 18, 16, 20, 17, 22, 20, 18, 25, 23, 22, 26, 29, 27, 25,
         28, 26, 31, 34, 30, 35, 41, 38, 42, 39, 43, 40, 44, 41, 46,
         43]
        secondary.setPoints([QPointF(i, y) for i, y in enumerate(secondary_values)], labels)
        chart.addSeries(secondary)
        chart.setValueSuffix(" ms")
        chart.setYRange(0, 80)
    """)),
})

register_source_samples('area-chart', ('AreaChart', "ChartModel"), {
    'area-chart-basic': ("chart", _script("""
        chart = fluentqt.AreaChart()
        chart.setObjectName("chartPresentation")
        chart.setMinimumHeight(420)
        chart.setTitle('Active sessions')
        chart.setSubtitle('Sessions · last 7 days')
        model = fluentqt.ChartModel(chart)
        model.setName("Primary")
        values = [27, 32, 28, 34, 30, 36, 34, 32, 41, 39, 37, 42, 46, 43, 40,
         46, 42, 47, 52, 48, 54, 59, 56, 61, 57, 60, 58, 64, 59, 66,
         62]
        labels = ['Mon', 'Mon, 04:48', 'Mon, 09:36', 'Mon, 14:24',
         'Mon, 19:12', 'Tue', 'Tue, 04:48', 'Tue, 09:36',
         'Tue, 14:24', 'Tue, 19:12', 'Wed', 'Wed, 04:48',
         'Wed, 09:36', 'Wed, 14:24', 'Wed, 19:12', 'Thu',
         'Thu, 04:48', 'Thu, 09:36', 'Thu, 14:24', 'Thu, 19:12',
         'Fri', 'Fri, 04:48', 'Fri, 09:36', 'Fri, 14:24',
         'Fri, 19:12', 'Sat', 'Sat, 04:48', 'Sat, 09:36',
         'Sat, 14:24', 'Sat, 19:12', 'Sun']
        model.setPoints([QPointF(i, y) for i, y in enumerate(values)], labels)
        chart.setModel(model)
        secondary = fluentqt.ChartModel(chart)
        secondary.setName("Secondary")
        secondary_values = [14, 18, 16, 20, 17, 22, 20, 18, 25, 23, 22, 26, 29, 27, 25,
         28, 26, 31, 34, 30, 35, 41, 38, 42, 39, 43, 40, 44, 41, 46,
         43]
        secondary.setPoints([QPointF(i, y) for i, y in enumerate(secondary_values)], labels)
        chart.addSeries(secondary)
    """)),
})

register_source_samples('bar-chart', ('BarChart', "ChartModel"), {
    'bar-chart-basic': ("chart", _script("""
        chart = fluentqt.BarChart()
        chart.setObjectName("chartPresentation")
        chart.setMinimumHeight(420)
        chart.setTitle('Weekly activity')
        chart.setSubtitle('Events · last 7 days')
        model = fluentqt.ChartModel(chart)
        model.setName("Primary")
        values = [32, 44, 38, 58, 46, 66, 54]
        labels = ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun']
        model.setPoints([QPointF(i, y) for i, y in enumerate(values)], labels)
        chart.setModel(model)
        secondary = fluentqt.ChartModel(chart)
        secondary.setName("Secondary")
        secondary.setPoints([QPointF(i, y) for i, y in enumerate([22, 32, 28, 42, 34, 48, 40])])
        chart.addSeries(secondary)
    """)),
})

register_source_samples('horizontal-bar-chart', ('HorizontalBarChart', "ChartModel"), {
    'horizontal-bar-chart-basic': ("chart", _script("""
        chart = fluentqt.HorizontalBarChart()
        chart.setObjectName("chartPresentation")
        chart.setMinimumHeight(420)
        chart.setTitle('Traffic sources')
        chart.setSubtitle('Share of sessions')
        model = fluentqt.ChartModel(chart)
        model.setName("Primary")
        values = [48.2, 26.8, 16.4, 8.6]
        labels = ['Direct', 'Search', 'Referral', 'Campaign']
        model.setPoints([QPointF(i, y) for i, y in enumerate(values)], labels)
        chart.setModel(model)
        chart.setYRange(0, 100)
        chart.setValueSuffix("%")
    """)),
})

register_source_samples('pie-chart', ('PieChart', "ChartModel"), {
    'pie-chart-basic': ("chart", _script("""
        chart = fluentqt.PieChart()
        chart.setObjectName("chartPresentation")
        chart.setMinimumHeight(420)
        chart.setTitle('Traffic sources')
        chart.setSubtitle('Share of sessions')
        model = fluentqt.ChartModel(chart)
        model.setName("Primary")
        values = [48.2, 26.8, 16.4, 8.6]
        labels = ['Direct', 'Search', 'Referral', 'Campaign']
        model.setPoints([QPointF(i, y) for i, y in enumerate(values)], labels)
        chart.setModel(model)
    """)),
})

register_source_samples('donut-chart', ('DonutChart', "ChartModel"), {
    'donut-chart-basic': ("chart", _script("""
        chart = fluentqt.DonutChart()
        chart.setObjectName("chartPresentation")
        chart.setMinimumHeight(420)
        chart.setTitle('Traffic sources')
        chart.setSubtitle('Share of sessions')
        model = fluentqt.ChartModel(chart)
        model.setName("Primary")
        values = [48.2, 26.8, 16.4, 8.6]
        labels = ['Direct', 'Search', 'Referral', 'Campaign']
        model.setPoints([QPointF(i, y) for i, y in enumerate(values)], labels)
        chart.setModel(model)
        chart.setCenterText("28,640")
        chart.setCenterCaption("sessions")
    """)),
})

register_source_samples('scatter-chart', ('ScatterChart', 'ChartModel', 'ChartData', 'Button', 'Label'), {
    'scatter-chart-basic': ("chart", _script("""
        chart = fluentqt.ScatterChart()
        chart.setObjectName("chartPresentation")
        chart.setMinimumHeight(420)
        chart.setXRange(0, 600)
        chart.setYRange(0, 80)
        chart.setTitle('Request distribution')
        chart.setSubtitle('Response time (ms) by payload (KB)')
        model = fluentqt.ChartModel(chart)
        model.setName("Primary")
        values = [22, 31, 26, 42, 37, 50, 45, 58, 52, 62, 56, 68, 60, 70, 64]
        model.setPoints([QPointF(i * 40, y) for i, y in enumerate(values)])
        chart.setModel(model)
        secondary = fluentqt.ChartModel(chart)
        secondary.setName("Secondary")
        secondary_values = [18, 26, 21, 33, 29, 40, 35, 45, 39, 49, 43, 53, 48, 58, 51]
        secondary.setPoints([QPointF(i * 40 + 12, y) for i, y in enumerate(secondary_values)])
        chart.addSeries(secondary)
    """)),
    'scatter-chart-identity': ("panel", _script("""
        panel = QWidget()
        body = QVBoxLayout(panel)
        body.setContentsMargins(0, 0, 0, 0)
        body.setSpacing(12)
        chart = fluentqt.ScatterChart(panel)
        model = fluentqt.ChartModel(chart)
        model.setName("Deviation")
        ids = ["PCB-041", "PCB-042", "PCB-043", "PCB-044", "PCB-045", "PCB-046"]
        readings = [(8, 12), (3, 24), (6, 19), (1, 9), (7, 28), (4, 16)]
        points = [QPointF(x, y) for x, y in readings]
        order = fluentqt.ChartData.Order.InputOrder
        model.setSamples(points, order, ids, ids)
        chart.setObjectName("inspectionChart")
        chart.setMinimumHeight(300)
        chart.setModel(model)
        chart.setSeriesId(0, "inspection")
        chart.setXRange(0, 9)
        options = chart.option()
        options.title = "Board inspection"
        options.subtitle = "Position (mm) and deviation (µm)"
        options.legendVisible = False
        options.autoYRange = False
        options.maximumY = 32
        options.valueSuffix = " µm"
        chart.setOption(options)
        chart.setCurrentPointById("inspection", "PCB-042")
        body.addWidget(chart)
        status = fluentqt.Label(panel)
        status.setObjectName("inspectionStatus")
        status.setWordWrap(True)
        status.setMinimumHeight(2 * status.fontMetrics().lineSpacing() + 4)
        body.addWidget(status)
        actions = QHBoxLayout()
        refresh = fluentqt.Button("Reorder rows", panel)
        refresh.setObjectName("reorderSamples")
        late = fluentqt.Button("Try stale update", panel)
        late.setObjectName("applyStaleSamples")
        late.setEnabled(False)
        actions.addWidget(refresh)
        actions.addWidget(late)
        actions.addStretch()
        body.addLayout(actions)

        def show_selection(rejected=False):
            record = chart.currentDataId()
            row = chart.currentRow() + 1
            selection = f"{record} · Row {row} · Revision {model.revision()}"
            status.setText(selection + "\\nStale update rejected" if rejected else selection)

        def reorder():
            previous = model.dataSnapshot()
            panel.previous = previous
            values, keys = [], []
            for i in range(previous.size()):
                row = (i + 1) % previous.size()
                values.append(previous.pointAt(row))
                keys.append(previous.dataId(row))
            data = fluentqt.ChartData.fromSamples(values, order, keys, keys)
            result = model.replaceIfCurrent(data, previous.revision())
            if result.success:
                late.setEnabled(True)
                show_selection()
            else:
                status.setText(result.message)

        def try_stale():
            previous = panel.previous
            result = model.replaceIfCurrent(previous, previous.revision())
            show_selection(result.error == fluentqt.ChartValidationResult.Error.RevisionConflict)

        chart.currentPointChanged.connect(lambda *_: show_selection())
        refresh.clicked.connect(reorder)
        late.clicked.connect(try_stale)
        show_selection()
    """)),
})

register_source_samples('sparkline', ('Sparkline', "ChartModel"), {
    'sparkline-basic': ("chart", _script("""
        chart = fluentqt.Sparkline()
        chart.setObjectName("chartPresentation")
        chart.setFixedSize(220, 56)
        chart.setAccessibleName("Recent trend")
        model = fluentqt.ChartModel(chart)
        model.setName("Primary")
        values = [20, 26, 22, 32, 28, 36, 33, 42, 38, 47, 42, 50]
        model.setPoints([QPointF(i, y) for i, y in enumerate(values)])
        chart.setModel(model)
    """)),
})

register_source_samples(
    "heat-map-chart",
    ("HeatMapChart", "HeatMapModel", "HeatMapData", "ComboBox", "Slider", "ToggleSwitch", "Button", "Label", "FlexLayout"),
    {
        "heat-map-chart-basic": ("chart", _script("""
            chart = fluentqt.HeatMapChart()
            chart.setObjectName("chartPresentation")
            chart.setMinimumHeight(420)
            chart.setCoordinateMode(fluentqt.HeatMapChart.CoordinateMode.Cartesian)
            chart.setColorScale(fluentqt.HeatMapChart.ColorScale.Thermal)
            chart.setXBounds(0.0, 8.0)
            chart.setYBounds(0.0, 6.0)
            chart.setValueSuffix(" C")
            chart.setColorBarTitle("Temp")
            chart.setXAxisTitle("Position X (mm)")
            chart.setYAxisTitle("Position Y (mm)")
            chart.setTitle("Thermal distribution plate")
            chart.setSubtitle("8 x 6 discrete sensor readings")

            model = fluentqt.HeatMapModel(chart)
            model.setName("Sensor plate")
            model.setMatrix([
                [22.0, 24.5, 27.0, 31.5, 36.0, 33.5, 28.0, 23.0],
                [25.0, 31.0, 38.0, 46.5, 50.0, 44.0, 34.5, 26.5],
                [29.5, 39.5, 51.0, 58.5, 56.0, 48.5, 37.5, 28.5],
                [28.0, 36.5, 47.0, 53.5, 49.0, 42.0, 33.5, 25.5],
                [24.5, 30.5, 35.5, 39.0, 36.5, 31.5, 26.5, 22.5],
                [21.0, 23.0, 25.5, 27.5, 26.0, 24.0, 22.0, 20.5],
            ])
            chart.setModel(model)
        """)),
        "heat-map-chart-cartesian-grid": ("chart", _matrix_script("""
            chart = fluentqt.HeatMapChart()
            chart.setObjectName("heatMapCartesianPreview")
            chart.setMinimumHeight(380)
            chart.setCoordinateMode(fluentqt.HeatMapChart.CoordinateMode.Cartesian)
            chart.setColorScale(fluentqt.HeatMapChart.ColorScale.Viridis)
            chart.setColorBarVisible(False)
            chart.setGridLinesVisible(True)
            chart.setXBounds(0.0, 8.0)
            chart.setYBounds(0.0, 6.0)
            chart.setXAxisTitle("X Axis")
            chart.setYAxisTitle("Y Axis")
            chart.setTitle("Discrete Cartesian grid (8 x 6)")

            model = fluentqt.HeatMapModel(chart)
            model.setName("Intensity")
            model.setMatrix(reference_matrix)
            chart.setModel(model)
        """)),
        "heat-map-chart-matrix-padded": ("chart", _script("""
            from PySide6.QtCore import QSizeF

            chart = fluentqt.HeatMapChart()
            chart.setObjectName("heatMapMatrixPreview")
            chart.setMinimumHeight(400)
            option = chart.option()
            option.coordinateMode = fluentqt.HeatMapChart.CoordinateMode.Matrix
            option.colorScale = fluentqt.HeatMapChart.ColorScale.CoolWarm
            option.autoValueRange = False
            option.minimumValue = -12
            option.maximumValue = 12
            option.cellValuesVisible = True
            option.colorBarTitle = "Delta"
            option.title = "Channel deviation matrix"
            chart.setOption(option)
            chart.setCellPadding(QSizeF(5.0, 5.0))

            gap = float("nan")
            model = fluentqt.HeatMapModel(chart)
            model.setName("Deviation")
            model.setMatrix(
                [
                    [-10.5, -6.2, -1.8, 2.4, 7.1, 11.4, 8.2, 3.0],
                    [-8.1, -3.5, 0.4, 5.8, 10.2, 9.6, 4.1, -1.2],
                    [-4.0, 1.2, gap, 11.9, 8.4, 3.3, -2.5, -6.8],
                    [0.8, 4.7, 9.1, 6.2, 1.5, -4.4, -8.9, -11.2],
                    [3.6, 7.8, 4.9, -0.6, gap, -9.8, -6.3, -2.1],
                    [6.0, 2.5, -2.2, -7.4, -11.0, -5.2, -1.0, 4.8],
                ],
                ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat"],
                ["Ch1", "Ch2", "Ch3", "Ch4", "Ch5", "Ch6", "Ch7", "Ch8"],
            )
            chart.setModel(model)
        """)),
        "heat-map-chart-interactive": ("panel", _matrix_script("""
            import math
            from PySide6.QtCore import QElapsedTimer, QSizeF

            def wave_data(rows, cols, with_hole=False):
                x = [c / (cols - 1) for c in range(cols)]
                columns = [(math.exp(-14 * (v - 0.34) ** 2),
                            math.exp(-20 * (v - 0.76) ** 2), math.sin(9 * v)) for v in x]
                values = []
                for r in range(rows):
                    y = r / (rows - 1)
                    first = 42 * math.exp(-14 * (y - 0.62) ** 2)
                    second = 28 * math.exp(-20 * (y - 0.28) ** 2)
                    wave = 6 * math.cos(7 * y)
                    values.extend(18 + first * a + second * b + wave * c for a, b, c in columns)
                if with_hole:
                    for r in range(rows // 3, rows // 3 + max(1, rows // 10)):
                        start = r * cols + cols // 2
                        width = max(1, cols // 10)
                        values[start:start + width] = [math.nan] * width
                return fluentqt.HeatMapData.fromValues(rows, cols, values)

            panel = QWidget()
            layout = QVBoxLayout(panel)
            layout.setContentsMargins(0, 0, 0, 0)
            layout.setSpacing(10)

            model = fluentqt.HeatMapModel(panel)
            model.setName("Scalar field")
            model.setDataSnapshot(wave_data(18, 24, with_hole=True))

            chart = fluentqt.HeatMapChart(panel)
            chart.setObjectName("heatMapInteractivePreview")
            chart.setMinimumHeight(440)
            chart.setCoordinateMode(fluentqt.HeatMapChart.CoordinateMode.Cartesian)
            chart.setTitle("Interactive heat map")
            chart.setSubtitle("Ctrl+Wheel to zoom · Escape to reset")
            chart.setModel(model)

            def control_row(column_gap):
                row = fluentqt.FlexLayout()
                row.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
                row.setAlignItems(fluentqt.FlexLayout.AlignItems.Center)
                row.setColumnGap(column_gap)
                row.setRowGap(8)
                return row

            top_bar = control_row(10)
            size_combo = fluentqt.ComboBox(panel)
            size_combo.setObjectName("heatMapSizeCombo")
            size_combo.setAccessibleName("Matrix size")
            size_combo.addItems(["8 x 6", "24 x 18", "128 x 128", "1000 x 1000"])
            size_combo.setCurrentIndex(1)
            scale_combo = fluentqt.ComboBox(panel)
            scale_combo.setObjectName("heatMapScaleCombo")
            scale_combo.setAccessibleName("Color scale")
            scale_combo.addItems(["Thermal", "Viridis", "Accent", "CoolWarm"])
            padding_group = QWidget(panel)
            padding_layout = QHBoxLayout(padding_group)
            padding_layout.setContentsMargins(0, 0, 0, 0)
            padding_layout.setSpacing(6)
            padding_label = fluentqt.Label("Padding", padding_group)
            padding_slider = fluentqt.Slider(Qt.Horizontal, padding_group)
            padding_slider.setObjectName("heatMapPaddingSlider")
            padding_slider.setAccessibleName("Cell padding")
            padding_layout.addWidget(padding_label)
            padding_layout.addWidget(padding_slider)
            padding_slider.setRange(0, 8)
            padding_slider.setValue(0)
            padding_slider.setFixedWidth(96)
            top_bar.addWidget(size_combo)
            top_bar.addWidget(scale_combo)
            top_bar.addWidget(padding_group)

            cartesian_switch = fluentqt.ToggleSwitch(panel)
            cartesian_switch.setObjectName("heatMapCartesianSwitch")
            cartesian_switch.setOnContent("Cartesian")
            cartesian_switch.setOffContent("Matrix")
            cartesian_switch.setIsOn(True)
            color_bar_switch = fluentqt.ToggleSwitch(panel)
            color_bar_switch.setObjectName("heatMapColorBarSwitch")
            color_bar_switch.setOnContent("Color bar")
            color_bar_switch.setOffContent("No bar")
            color_bar_switch.setIsOn(True)
            grid_switch = fluentqt.ToggleSwitch(panel)
            grid_switch.setObjectName("heatMapGridSwitch")
            grid_switch.setOnContent("Grid")
            grid_switch.setOffContent("No grid")
            grid_switch.setIsOn(True)
            values_switch = fluentqt.ToggleSwitch(panel)
            values_switch.setObjectName("heatMapValuesSwitch")
            values_switch.setOnContent("Values")
            values_switch.setOffContent("No values")
            toggle_bar = control_row(14)
            for switch in (cartesian_switch, color_bar_switch, grid_switch, values_switch):
                toggle_bar.addWidget(switch)

            reset_zoom = fluentqt.Button("Reset zoom", panel)
            reset_zoom.setObjectName("heatMapResetZoomButton")
            copy_image = fluentqt.Button("Copy image", panel)
            copy_image.setObjectName("heatMapCopyImageButton")
            copy_csv = fluentqt.Button("Copy CSV", panel)
            copy_csv.setObjectName("heatMapCopyCsvButton")
            status = fluentqt.Label("24 x 18 (432 cells)", panel)
            status.setObjectName("heatMapStatusLabel")
            status.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
            actions = control_row(8)
            for item in (reset_zoom, copy_image, copy_csv, status):
                actions.addWidget(item)

            def update_size(index):
                timer = QElapsedTimer()
                timer.start()
                rows, cols = [(6, 8), (18, 24), (128, 128), (1000, 1000)][index]
                if index == 0:
                    model.setMatrix(reference_matrix)
                    chart.setXBounds(0.0, float(cols))
                    chart.setYBounds(0.0, float(rows))
                else:
                    model.setDataSnapshot(wave_data(rows, cols, with_hole=index == 1))
                    chart.resetXBounds()
                    chart.resetYBounds()
                status.setText(f"{model.columnCount()} x {model.rowCount()} "
                               f"({model.dataSnapshot().cellCount()} cells · {timer.elapsed()} ms)")

            def notify(message, ok):
                fluentqt.Toast.showOrUpdateToast(
                    panel,
                    "gallery.action-feedback",
                    message,
                    fluentqt.Toast.Success if ok else fluentqt.Toast.Warning,
                    2200 if ok else 4500,
                    fluentqt.Toast.Top,
                    QMargins(16, 50, 16, 16),
                )

            size_combo.currentIndexChanged.connect(update_size)
            scale_combo.currentIndexChanged.connect(
                lambda index: chart.setColorScale(fluentqt.HeatMapChart.ColorScale(index))
            )
            padding_slider.valueChanged.connect(lambda px: chart.setCellPadding(QSizeF(px, px)))
            cartesian_switch.toggled.connect(
                lambda on: chart.setCoordinateMode(
                    fluentqt.HeatMapChart.CoordinateMode.Cartesian
                    if on
                    else fluentqt.HeatMapChart.CoordinateMode.Matrix
                )
            )
            color_bar_switch.toggled.connect(chart.setColorBarVisible)
            grid_switch.toggled.connect(chart.setGridLinesVisible)
            values_switch.toggled.connect(chart.setCellValuesVisible)
            reset_zoom.clicked.connect(chart.resetVisibleRegion)
            copy_image.clicked.connect(lambda: chart.copyImage(2.0))
            copy_csv.clicked.connect(lambda: chart.copyData())
            chart.imageCopied.connect(
                lambda ok: notify("Image copied" if ok else "Could not copy image. Try again.", ok)
            )
            chart.dataCopied.connect(
                lambda ok: notify("CSV copied" if ok else "Could not copy CSV. Try again.", ok)
            )

            layout.addLayout(top_bar)
            layout.addLayout(toggle_bar)
            layout.addWidget(chart)
            layout.addLayout(actions)
        """)),
    },
)


register_source_samples(
    "heat-map-chart",
    ("HeatMapChart", "HeatMapModel", "RangeSlider", "ChartModel", "LineChart",
     "ComboBox", "Button", "Slider", "Label", "FlexLayout"),
    {
        "heat-map-chart-inspector": ("panel", _script("""
            import math
            from PySide6.QtCore import QLineF, QPoint, QSignalBlocker
            from PySide6.QtGui import QAction, QColor, QKeySequence, QMouseEvent, QPainter, QPen, QPixmap, QPolygonF
            from PySide6.QtWidgets import QStackedLayout

            tiles = 40
            detail_size = 17

            def ring(painter, point, radius):
                painter.setBrush(Qt.BrushStyle.NoBrush)
                for color, width in ((Qt.GlobalColor.black, 3), (Qt.GlobalColor.white, 1)):
                    painter.setPen(QPen(color, width))
                    painter.drawEllipse(point, radius, radius)

            class SensorMap(fluentqt.HeatMapChart):
                def __init__(self, parent):
                    super().__init__(parent)
                    self.matches = []
                    self.profile_key = None

                def markers(self):
                    for row, col in self.matches:
                        bounds = self.cellRect(row, col)
                        if not bounds.isEmpty():
                            yield bounds, min(bounds.width(), bounds.height()) < 14

                def paintEvent(self, event):
                    super().paintEvent(event)
                    painter = QPainter(self)
                    try:
                        painter.setClipRect(self.plotRect())
                        painter.setRenderHint(QPainter.RenderHint.Antialiasing)
                        for bounds, compact in self.markers():
                            if compact:
                                ring(painter, bounds.center(), 4)
                            else:
                                for color, width in ((Qt.GlobalColor.black, 3), (Qt.GlobalColor.white, 1)):
                                    painter.setPen(QPen(color, width))
                                    painter.drawRect(bounds.adjusted(2, 2, -2, -2))
                    finally:
                        painter.end()

                def redirect_to_ring(self, event, handler):
                    # Use the chart's own hover, selection and activation for subpixel cells.
                    pos = event.position().toPoint()
                    if not self.plotRect().contains(pos):
                        return handler(event)
                    center, nearest = QPointF(), 6
                    for bounds, compact in self.markers():
                        if not compact:
                            continue
                        distance = QLineF(pos, bounds.center()).length()
                        if distance <= nearest:
                            center, nearest = bounds.center(), distance
                    if center.isNull():
                        return handler(event)
                    snapped = QMouseEvent(event.type(), center, self.mapTo(self.window(), center),
                                          self.mapToGlobal(center), event.button(), event.buttons(),
                                          event.modifiers(), event.pointingDevice())
                    handler(snapped)
                    event.setAccepted(snapped.isAccepted())

                def mouseMoveEvent(self, event):
                    self.redirect_to_ring(event, super().mouseMoveEvent)

                def mousePressEvent(self, event):
                    if event.button() == Qt.MouseButton.LeftButton:
                        self.redirect_to_ring(event, super().mousePressEvent)
                    else:
                        super().mousePressEvent(event)

            class Terrain(QWidget):
                def __init__(self, parent):
                    super().__init__(parent)
                    self.means = []
                    self.tilt = 45
                    self.surface = QPixmap()
                    self.surface_key = None
                    self.setAccessibleName("Block averages and 10 C contours")

                def set_means(self, values):
                    self.means = values
                    self.surface_key = None

                def paintEvent(self, event):
                    if not self.means:
                        return
                    depth = self.tilt / 90
                    def project(x, y, value):
                        u = x + depth * 0.45 * (1 - y - x)
                        v = y * (1 - depth) + depth * (0.32 * x + 0.68 * (1 - value / 100))
                        return QPointF(10 + (self.width() - 20) * u, 10 + (self.height() - 20) * v)

                    # Redraw only markers when the filter or selection changes.
                    dpr = self.devicePixelRatioF()
                    key = (self.size(), dpr, self.tilt, fluentqt.widget_theme_tokens(chart)["theme"])
                    if key != self.surface_key:
                        self.surface = QPixmap(self.size() * dpr)
                        self.surface.setDevicePixelRatio(dpr)
                        self.surface.fill(Qt.GlobalColor.transparent)
                        base = QPainter(self.surface)
                        try:
                            self.paint_surface(base, project)
                        finally:
                            base.end()
                        self.surface_key = key

                    size = chart.model().rowCount()
                    def mark(row, col, radius):
                        x, y = (col + 0.5) / size, (row + 0.5) / size
                        mean = self.means[int(y * tiles) * tiles + int(x * tiles)]
                        if math.isfinite(mean):
                            ring(painter, project(x, y, mean), radius)

                    painter = QPainter(self)
                    try:
                        painter.drawPixmap(0, 0, self.surface)
                        painter.setRenderHint(QPainter.RenderHint.Antialiasing)
                        for row, col in chart.matches:
                            mark(row, col, 3)
                        if chart.currentRow() >= 0:
                            mark(chart.currentRow(), chart.currentColumn(), 8)
                    finally:
                        painter.end()

                def paint_surface(self, painter, project):
                    contours = []
                    def point(row, col, value):
                        return project(col / tiles, row / tiles, value)

                    def edge(start, end, neighbor, shade):
                        if not math.isfinite(neighbor):
                            return
                        if value > neighbor and self.tilt > 0:
                            offset = point(row, col, neighbor) - a
                            painter.setPen(Qt.PenStyle.NoPen)
                            painter.setBrush(color.darker(shade))
                            painter.drawPolygon(QPolygonF([start, end, end + offset, start + offset]))
                        if int(value / 10) != int(neighbor / 10):
                            contours.append(QLineF(start, end))

                    for index, value in enumerate(self.means):
                        if not math.isfinite(value):
                            continue
                        row, col = divmod(index, tiles)
                        color = chart.colorForValue(value)
                        a = point(row, col, value)
                        b = point(row, col + 1, value)
                        c = point(row + 1, col + 1, value)
                        d = point(row + 1, col, value)
                        painter.setBrush(color)
                        painter.setPen(QPen(color, 1))
                        painter.drawPolygon(QPolygonF([a, b, c, d]))
                        edge(b, c, self.means[index + 1] if col + 1 < tiles else 0, 135)
                        edge(d, c, self.means[index + tiles] if row + 1 < tiles else 0, 165)
                    painter.setPen(QPen(QColor(255, 255, 255, 165), 1))
                    painter.drawLines(contours)

            panel = QWidget()
            layout = QVBoxLayout(panel)
            layout.setContentsMargins(0, 0, 0, 0)
            layout.setSpacing(10)

            def toolbar(*widgets):
                bar = fluentqt.FlexLayout()
                bar.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
                bar.setAlignItems(fluentqt.FlexLayout.AlignItems.Center)
                bar.setColumnGap(10)
                bar.setRowGap(8)
                for widget in widgets:
                    bar.addWidget(widget)
                layout.addLayout(bar)

            def combo(object_name, name, items):
                control = fluentqt.ComboBox(panel)
                control.setObjectName(object_name)
                control.setAccessibleName(name)
                control.addItems(items)
                return control

            sizes = combo("heatInspectorSize", "Matrix size", ["120 x 120", "1000 x 1000"])
            brush = fluentqt.RangeSlider(Qt.Orientation.Horizontal, panel)
            brush.setObjectName("heatInspectorRange")
            brush.setAccessibleName("Temperature interval in degrees Celsius")
            brush.setRange(70, 100)
            brush.setValues(80, 90)
            brush.setMinimumWidth(160)
            summary = fluentqt.Label(panel)
            summary.setObjectName("heatInspectorSummary")
            toolbar(sizes, brush, summary)
            hits = combo("heatInspectorHits", "Matching cells", [])
            hits.setMinimumWidth(180)
            view = combo("heatInspectorView", "Surface", ["Heat map", "10 C contours", "Mean relief"])
            reset = fluentqt.Button("Full matrix", panel)
            reset.setObjectName("heatInspectorReset")
            tilt = fluentqt.Slider(Qt.Orientation.Horizontal, panel)
            tilt.setObjectName("heatInspectorTilt")
            tilt.setAccessibleName("Relief tilt")
            tilt.setRange(10, 65)
            tilt.setValue(45)
            tilt.setTracking(False)
            tilt.setMinimumWidth(110)
            tilt.hide()
            toolbar(hits, reset, view, tilt)

            chart = SensorMap(panel)
            model = fluentqt.HeatMapModel(chart)
            chart.setObjectName("heatInspectorChart")
            chart.setAccessibleName("Sensor temperature")
            chart.setColorScale(fluentqt.HeatMapChart.ColorScale.Viridis)
            chart.setValueRange(0, 100)
            chart.setValueSuffix(" C")
            chart.setGridLinesVisible(False)
            chart.setMinimumHeight(310)
            chart.setModel(model)
            terrain = Terrain(panel)
            terrain.setObjectName("heatInspectorTerrain")
            views = QStackedLayout()
            views.addWidget(chart)
            views.addWidget(terrain)
            layout.addLayout(views)
            axis = combo("heatInspectorAxis", "Profile direction", ["Row profile", "Column profile"])
            reading = fluentqt.Label(panel)
            reading.setObjectName("heatInspectorReading")
            toolbar(axis, reading)
            line = fluentqt.LineChart(panel)
            line.setObjectName("heatInspectorProfile")
            line.setAccessibleName("Temperature profile")
            line.setValueSuffix(" C")
            line.setYRange(0, 100)
            line.setLegendVisible(False)
            line.setMinimumHeight(210)
            series = fluentqt.ChartModel(panel)
            line.setModel(series)
            layout.addWidget(line)

            presets = {}
            panel.destroyed.connect(presets.clear)

            def make_preset(size):
                candidates = []
                # Equal blocks, with one entire block missing.
                means = [0.] * (tiles * tiles)
                span = size // tiles
                area = span**2
                columns = [(math.exp(-12 * (c / size - 0.32)**2),
                            math.sin(8 * c / size), math.cos(8 * c / size))
                           for c in range(size)]
                values = []
                for row in range(size):
                    y = row / size
                    peak = 34 * math.exp(-12 * (y - 0.55)**2)
                    a, b = 6 * math.cos(4 * y), 6 * math.sin(4 * y)
                    cells = [26 + peak * base + a * sine + b * cosine
                             for base, sine, cosine in columns]
                    if row // span == 17:
                        cells[23 * span:24 * span] = [math.nan] * span
                    if row % (size // 10) == size // 20:
                        for col in range(size // 20, size, size // 10):
                            cells[col] = 80 + (row * 10 // size + 3 * (col * 10 // size)) % 11
                    if row == 1:
                        cells[1] = 97
                    values.extend(cells)
                    candidates.extend(QPoint(c, row) for c, value in enumerate(cells) if value >= 70)
                    start = row // span * tiles
                    for col in range(0, size, span):
                        means[start + col // span] += sum(cells[col:col + span]) / area
                return fluentqt.HeatMapData.fromValues(size, size, values), means, candidates

            def load(index):
                if index not in (0, 1):
                    return
                size = 1000 if index == 1 else 120
                if size not in presets:
                    presets[size] = make_preset(size)
                snapshot, means, _ = presets[size]
                if not model.setDataSnapshot(snapshot):
                    return
                chart.profile_key = None
                terrain.set_means(means)
                filter_cells()
                chart.setCurrentCell(size // 20, size // 20)

            def filter_cells():
                low, high = brush.lowerValue(), brush.upperValue()
                _, _, candidates = presets[model.rowCount()]
                with QSignalBlocker(hits):
                    hits.clear()
                    chart.matches.clear()
                    for cell in candidates:
                        r, c = cell.y(), cell.x()
                        value = model.valueAt(r, c)
                        if low <= value <= high:
                            chart.matches.append((r, c))
                            hits.addItem(f"R{r} · C{c} · {value:g} C")
                    hits.setCurrentIndex(-1)
                    hits.setPlaceholderText("Locate a cell" if chart.matches else "No matches")
                    hits.setEnabled(bool(chart.matches))
                summary.setText(f"{low}–{high} C · {len(chart.matches)} matches")
                chart.update()
                terrain.update()

            def align_profile(r, c):
                point = c if axis.currentIndex() == 0 else r
                if line.currentRow() != point:
                    line.setCurrentPoint(0, point)

            def profile():
                r, c = chart.currentRow(), chart.currentColumn()
                if r < 0 or c < 0:
                    return
                if hits.currentIndex() >= 0 and chart.matches[hits.currentIndex()] != (r, c):
                    hits.setCurrentIndex(-1)
                row = axis.currentIndex() == 0
                key = (row, r if row else c)
                if chart.profile_key != key:
                    count = model.columnCount() if row else model.rowCount()
                    series.setPoints([QPointF(i, model.valueAt(r, i) if row else model.valueAt(i, c))
                                      for i in range(count)])
                    chart.profile_key = key
                align_profile(r, c)
                value = model.valueAt(r, c)
                text = f"{value:.1f} C" if math.isfinite(value) else "Missing"
                reading.setText(f"Row {r} · Column {c} · {text}")
                terrain.update()

            def locate(index):
                if 0 <= index < len(chart.matches):
                    r, c = chart.matches[index]
                    view.setCurrentIndex(0)
                    last = model.rowCount() - detail_size
                    chart.setVisibleRegion(min(max(r - detail_size // 2, 0), last), detail_size,
                                           min(max(c - detail_size // 2, 0), last), detail_size)
                    chart.setCurrentCell(r, c)
                    align_profile(r, c)

            def sync_escape():
                escape.setEnabled(view.currentIndex() == 0 and chart.isZoomed())

            def region_changed():
                sync_escape()
                if chart.visibleRowCount() != detail_size or chart.visibleColumnCount() != detail_size:
                    hits.setCurrentIndex(-1)

            def change_view():
                index = view.currentIndex()
                tilt.setVisible(index == 2)
                if index != 0:
                    hits.setCurrentIndex(-1)
                terrain.tilt = tilt.value() if index == 2 else 0
                views.setCurrentIndex(0 if index == 0 else 1)
                sync_escape()
                terrain.update()

            def full_matrix():
                chart.resetVisibleRegion()
                hits.setCurrentIndex(-1)
                view.setCurrentIndex(0)

            escape = QAction(hits)
            escape.setShortcut(QKeySequence(Qt.Key.Key_Escape))
            escape.setShortcutContext(Qt.ShortcutContext.WidgetShortcut)
            escape.setEnabled(False)
            hits.addAction(escape)
            escape.triggered.connect(full_matrix)
            sizes.currentIndexChanged.connect(load)
            view.currentIndexChanged.connect(change_view)
            tilt.valueChanged.connect(change_view)
            reset.clicked.connect(full_matrix)
            brush.valuesChanged.connect(filter_cells)
            hits.currentIndexChanged.connect(locate)
            chart.visibleRegionChanged.connect(region_changed)
            chart.currentCellChanged.connect(profile)
            chart.cellActivated.connect(align_profile)
            axis.currentIndexChanged.connect(profile)
            load(0)
        """)),
    },
)
