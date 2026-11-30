"""Native chart samples with caller-owned, shareable models."""

from textwrap import dedent
from .native_samples import register_source_samples


def _script(body: str) -> str:
    return (
        "import fluentqt\n"
        "from PySide6.QtCore import QMargins, QPointF, Qt\n"
        "from PySide6.QtWidgets import QHBoxLayout, QVBoxLayout, QWidget\n\n"
        + dedent(body).strip() + "\n"
    )


register_source_samples(
    "chart-view",
    ("ChartModel", "ChartView", "AreaChart", "Sparkline", "ComboBox", "Button", "DataGrid", "Card", "Label"),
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
                model.setName("Sample activity")
                model.setPoints([QPointF(x, y) for x, y in enumerate([18, 32, 24, 48, 36, 54, 42])],
                                ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"])
                chart = fluentqt.ChartView(panel)
                chart.setObjectName("chartPresentation")
                chart.setModel(model)
                chart.setMinimumHeight(420)
                chart.setChartType(fluentqt.ChartView.ChartType.Bar)
                presentation = fluentqt.ComboBox(panel)
                presentation.setObjectName("chartType")
                presentation.setAccessibleName("Chart presentation")
                presentation.addItems(["Line", "Area", "Bar", "Horizontal bar"])
                presentation.addItems(["Pie", "Donut", "Scatter", "Sparkline"])
                presentation.setCurrentIndex(2)
                presentation.currentIndexChanged.connect(
                    lambda index: chart.setChartType(fluentqt.ChartView.ChartType(index))
                )
                layout.addWidget(presentation)
                layout.addWidget(chart)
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

register_source_samples('scatter-chart', ('ScatterChart', "ChartModel"), {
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
