"""Optional chart tools, with independent sessions for each live preview."""

from textwrap import dedent

from .native_samples import register_source_samples
from .native_samples_charts import _script
from .native_source_files import complete_sample_source_files


def marks_source_files(result):
    return complete_sample_source_files(result, "chart_marks.py")


def links_source_files(result):
    return complete_sample_source_files(result, "chart_links.py")


def bookmarks_source_files(result):
    return complete_sample_source_files(result, "chart_bookmarks.py")


def oven_source_files(result):
    return complete_sample_source_files(result, "chart_oven.py")


def dataset_source_files(result):
    return complete_sample_source_files(result, "chart_dataset.py")


def display_source(route_id, sample_id):
    return dedent(_USAGE[sample_id]).strip() + "\n"


_USAGE = {
    "chart-tools-marks": """
        from PySide6.QtCore import QPointF
        from PySide6.QtGui import QColor
        from fluentqt.charttools import ChartToolsSession

        tools = ChartToolsSession(panel)
        if tools.activate():
            low, high = QColor("#0078d4"), QColor("#cc421a")
            tools.setVisualMap(chart, 40, 90, low, high, 0)
            tools.addThreshold(chart, 75, "Limit 75")
            tools.addAnnotation(chart, QPointF(7, 88), "Peak 88")
            tools.addTrendLine(chart, 0)
        # Call tools.deactivate() to restore the original chart.
    """,
    "chart-tools-links": """
        from fluentqt.charttools import ChartToolsSession

        tools = ChartToolsSession(panel)
        if tools.activate():
            tools.linkXAxis([traffic, latency])
            tools.linkSelection(traffic, grid, 0)
            tools.enableBrush(traffic)
            tools.enableBrush(latency)
        # Use tools.unlinkSelection(grid) to disconnect just the table.
    """,
    "chart-tools-bookmarks": """
        from fluentqt.charttools import ChartToolsSession

        tools = ChartToolsSession(panel)
        if tools.activate():
            chart.setSeriesId(0, "sensor")
            chart.setCurrentPointById("sensor", "T7")
            tools.saveBookmark(chart, "Peak", "Check cooling at minute 7")
            # After refreshing the data, restore only if the IDs are still present.
            tools.restoreBookmark(chart, "Peak")
    """,
    "chart-tools-oven": """
        from PySide6.QtCore import QPointF
        from PySide6.QtGui import QColor
        from fluentqt.charttools import ChartToolsSession

        tools = ChartToolsSession(panel)
        if tools.activate():
            tools.linkXAxis([temperature, power])
            tools.linkSelection(temperature, grid, 0)
            tools.enableBrush(temperature)
            tools.enableBrush(power)
            cold, hot = QColor("#0078d4"), QColor("#d34c23")
            tools.setVisualMap(temperature, 40, 76, cold, hot)
            tools.addThreshold(temperature, 68, "Limit · 68 °C")
            tools.addAnnotation(temperature, QPointF(7, 76), "Peak · 76 °C")
            tools.addTrendLine(power)
    """,
    "chart-dataset-transforms": """
        import fluentqt
        from fluentqt.charttools import ChartDataset, ChartEncode

        fields = ChartEncode()
        fields.idColumn = 2
        revision = model.revision()
        data = ChartDataset.fromModel(table, fields).sortByX().downsample(16)
        snapshot = data.toChartData(fluentqt.ChartData.Order.SortedX)
        result = model.replaceIfCurrent(snapshot, revision)
    """,
}


def _panel(source, spacing=12):
    return _script(f"""
        panel = QWidget()
        body = QVBoxLayout(panel)
        body.setContentsMargins(0, 0, 0, 0)
        body.setSpacing({spacing})
        bar = fluentqt.FlexLayout()
        bar.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
        bar.setAlignItems(fluentqt.FlexLayout.AlignItems.Center)
        bar.setColumnGap(16)
        bar.setRowGap(8)
        body.addLayout(bar)
    """) + "\n" + dedent(source).strip() + "\n"


_MARKS = _panel("""
    from PySide6.QtGui import QColor
    from fluentqt.charttools import ChartToolsSession

    enabled = fluentqt.ToggleSwitch(panel)
    enabled.setObjectName("chartToolsEnabled")
    enabled.setAccessibleName("ChartTools for scatter points")
    enabled.setOnContent("ChartTools on")
    enabled.setOffContent("ChartTools off")
    bar.addWidget(enabled)
    color = fluentqt.CheckBox("Color by Y", panel)
    limit = fluentqt.CheckBox("Threshold", panel)
    peak = fluentqt.CheckBox("Peak", panel)
    trend = fluentqt.CheckBox("Trend", panel)
    choices = [color, limit, peak, trend]
    for choice in choices:
        choice.setChecked(True)
        bar.addWidget(choice)

    chart = fluentqt.ScatterChart(panel)
    chart.setObjectName("chartToolsScatter")
    chart.setTitle("Cycle time (ms)")
    chart.setFixedHeight(330)
    chart.setYRange(20, 110)

    def add(name, values):
        model = fluentqt.ChartModel(chart)
        model.setName(name)
        model.setPoints([QPointF(i, value) for i, value in enumerate(values)])
        chart.addSeries(model)

    add("Line A", [46, 52, 49, 60, 56, 67, 70, 88, 68, 72, 65, 78, 73])
    add("Line B", [35, 38, 40, 36, 43, 39, 44, 46, 41, 48, 45, 52, 49])
    body.addWidget(chart)
    tools = ChartToolsSession(panel)

    def refresh():
        if not tools.isActive():
            return
        tools.clearMarks(chart)
        description = ["Line A."]
        if color.isChecked():
            low, high = QColor("#0078d4"), QColor("#cc421a")
            tools.setVisualMap(chart, 40, 90, low, high, 0)
        if limit.isChecked():
            tools.addThreshold(chart, 75, "Limit 75")
            description.append("Limit 75 ms.")
        if peak.isChecked():
            tools.addAnnotation(chart, QPointF(7, 88), "Peak 88")
            description.append("Peak 88 ms at 7.")
        if trend.isChecked():
            tools.addTrendLine(chart, 0)
        chart.setAccessibleDescription(" ".join(description))

    def toggle(on):
        if on and not tools.activate():
            enabled.setIsOn(False)
            return
        if not on:
            tools.deactivate()
            chart.setAccessibleDescription("")
        for choice in choices:
            choice.setEnabled(on)
        refresh()

    for choice in choices:
        choice.toggled.connect(refresh)
    enabled.toggled.connect(toggle)
    enabled.setIsOn(True)

    actions = QHBoxLayout()
    image = fluentqt.Button("Copy image", panel)
    data = fluentqt.Button("Copy CSV", panel)
    actions.addWidget(image)
    actions.addWidget(data)
    actions.addStretch()
    body.addLayout(actions)

    def feedback(message, ok):
        fluentqt.Toast.showOrUpdateToast(
            panel, "gallery.action-feedback", message,
            fluentqt.Toast.Success if ok else fluentqt.Toast.Warning,
            2200 if ok else 4500, fluentqt.Toast.Top, QMargins(16, 50, 16, 16),
        )

    image.clicked.connect(lambda: chart.copyImage(2))
    data.clicked.connect(lambda: chart.copyData())
    chart.imageCopied.connect(lambda ok: feedback(
        "Image copied" if ok else "Could not copy image. Try again.", ok
    ))
    chart.dataCopied.connect(lambda ok: feedback(
        "Data copied" if ok else "Could not copy data. Try again.", ok
    ))
""")


_LINKS = _panel("""
    from PySide6.QtGui import QStandardItem, QStandardItemModel
    from PySide6.QtWidgets import QAbstractItemView, QHeaderView
    from fluentqt.charttools import ChartDataset, ChartEncode, ChartToolsSession

    enabled = fluentqt.ToggleSwitch(panel)
    enabled.setObjectName("chartToolsLinked")
    enabled.setAccessibleName("ChartTools for traffic and latency")
    enabled.setOnContent("ChartTools on")
    enabled.setOffContent("ChartTools off")
    bar.addWidget(enabled)
    axis = fluentqt.CheckBox("Link X axes", panel)
    table = fluentqt.CheckBox("Link table", panel)
    brush = fluentqt.CheckBox("Brush zoom", panel)
    choices = [axis, table, brush]
    for choice in choices:
        choice.setChecked(True)
        bar.addWidget(choice)

    rows = QStandardItemModel(panel)
    rows.setHorizontalHeaderLabels(["Minute", "Requests", "Latency (ms)"])
    requests = [32, 39, 35, 54, 48, 62, 79, 93, 66, 58, 55, 45, 38]
    delays = [18, 24, 19, 26, 39, 35, 48, 68, 74, 43, 39, 29, 22]
    for i in reversed(range(len(requests))):
        values = (i, requests[i], delays[i])
        rows.appendRow([QStandardItem(str(value)) for value in values])

    traffic = fluentqt.AreaChart(panel)
    latency = fluentqt.LineChart(panel)
    traffic.setObjectName("toolsTraffic")
    latency.setObjectName("toolsLatency")

    def bind(view, column, title):
        fields = ChartEncode()
        fields.yColumn = column
        fields.idColumn = 0
        model = fluentqt.ChartModel(view)
        data = ChartDataset.fromModel(rows, fields).sortByX()
        data.publish(model, model.revision(), fluentqt.ChartData.Order.SortedX)
        view.setModel(model)
        view.setTitle(title)
        view.setLegendVisible(False)
        view.setFixedHeight(220)
        body.addWidget(view)

    bind(traffic, 1, "Requests per minute")
    bind(latency, 2, "Latency (ms)")
    grid = fluentqt.DataGrid(panel)
    grid.setObjectName("toolsReadings")
    grid.setAccessibleName("Server readings, newest first")
    grid.setModel(rows)
    grid.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
    grid.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
    grid.horizontalHeader().setSectionResizeMode(QHeaderView.ResizeMode.Stretch)
    grid.setFixedHeight(146)
    body.addWidget(grid)
    zoom = fluentqt.Button("Zoom to peak", panel)
    zoom.setObjectName("toolsZoom")
    reset = fluentqt.Button("Reset range", panel)
    reset.setObjectName("toolsReset")
    bar.addWidget(zoom)
    bar.addWidget(reset)
    tools = ChartToolsSession(panel)

    def sync_axis(on):
        if on:
            tools.linkXAxis([traffic, latency])
        else:
            tools.unlinkXAxis(latency)

    def sync_table(on):
        if on:
            tools.linkSelection(traffic, grid, 0)
        else:
            tools.unlinkSelection(grid)

    def sync_brush(on):
        tools.enableBrush(traffic, on)
        tools.enableBrush(latency, on)
        zoom.setEnabled(on)

    def reset_range():
        traffic.resetXRange()
        latency.resetXRange()

    def toggle(on):
        if on and not tools.activate():
            enabled.setIsOn(False)
            return
        for choice in choices:
            choice.setEnabled(on)
        if on:
            sync_axis(axis.isChecked())
            sync_table(table.isChecked())
            sync_brush(brush.isChecked())
        else:
            tools.deactivate()
            zoom.setEnabled(False)

    axis.toggled.connect(sync_axis)
    table.toggled.connect(sync_table)
    brush.toggled.connect(sync_brush)
    zoom.clicked.connect(lambda: tools.brushX(traffic, 4, 10))
    reset.clicked.connect(reset_range)
    enabled.toggled.connect(toggle)
    enabled.setIsOn(True)
""", spacing=10)


_OVEN = _panel("""
    from PySide6.QtGui import QColor, QStandardItem, QStandardItemModel
    from PySide6.QtWidgets import QAbstractItemView, QHeaderView
    from fluentqt.charttools import ChartDataset, ChartEncode, ChartToolsSession

    rows = QStandardItemModel(panel)
    rows.setHorizontalHeaderLabels(["Minute", "Temp (°C)", "Power (%)"])
    degrees = [42, 49, 48, 56, 64, 61, 72, 76, 65, 57, 54, 48, 44]
    watts = [36, 45, 48, 59, 65, 70, 85, 71, 58, 52, 46, 42, 38]
    for i, reading in enumerate(degrees):
        values = (i, reading, watts[i])
        rows.appendRow([QStandardItem(str(value)) for value in values])

    temperature = fluentqt.ScatterChart(panel)
    temperature.setObjectName("temperaturePlot")
    power = fluentqt.LineChart(panel)
    power.setObjectName("powerPlot")

    def bind(view, column, title):
        fields = ChartEncode()
        fields.yColumn = column
        fields.idColumn = 0
        model = fluentqt.ChartModel(view)
        data = ChartDataset.fromModel(rows, fields).sortByX()
        data.publish(model, model.revision(), fluentqt.ChartData.Order.SortedX)
        view.setModel(model)
        view.setTitle(title)
        view.setLegendVisible(False)
        view.setYRange(20, 100)
        view.setFixedHeight(210)
        body.addWidget(view)

    bind(temperature, 1, "Temperature (°C)")
    bind(power, 2, "Heater power (%)")
    grid = fluentqt.DataGrid(panel)
    grid.setAccessibleName("Oven readings by minute")
    grid.setObjectName("ovenReadings")
    grid.setModel(rows)
    grid.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
    grid.setSelectionBehavior(QAbstractItemView.SelectionBehavior.SelectRows)
    grid.horizontalHeader().setSectionResizeMode(QHeaderView.ResizeMode.Stretch)
    grid.setFixedHeight(146)
    body.addWidget(grid)

    enabled = fluentqt.ToggleSwitch(panel)
    enabled.setObjectName("chartToolsOven")
    enabled.setAccessibleName("ChartTools for oven readings")
    enabled.setOnContent("ChartTools on")
    enabled.setOffContent("ChartTools off")
    peak = fluentqt.Button("Zoom to peak", panel)
    peak.setObjectName("zoomToPeak")
    reset = fluentqt.Button("Reset range", panel)
    reset.setObjectName("resetLinkedRange")
    bar.addWidget(enabled)
    bar.addWidget(peak)
    bar.addWidget(reset)
    tools = ChartToolsSession(panel)

    def reset_range():
        temperature.resetXRange()
        power.resetXRange()

    def toggle(on):
        peak.setEnabled(on)
        if not on:
            tools.deactivate()
            temperature.setAccessibleDescription("")
            return
        if not tools.activate():
            enabled.setIsOn(False)
            return
        temperature.setAccessibleDescription("Limit 68 °C. Peak 76 °C at minute 7.")
        tools.linkXAxis([temperature, power])
        tools.linkSelection(temperature, grid, 0)
        tools.enableBrush(temperature)
        tools.enableBrush(power)
        cold, hot = QColor("#0078d4"), QColor("#d34c23")
        tools.setVisualMap(temperature, 40, 76, cold, hot)
        tools.addThreshold(temperature, 68, "Limit · 68 °C")
        tools.addAnnotation(temperature, QPointF(7, 76), "Peak · 76 °C")
        tools.addTrendLine(power)

    peak.clicked.connect(lambda: tools.brushX(temperature, 4, 10))
    reset.clicked.connect(reset_range)
    enabled.toggled.connect(toggle)
    enabled.setIsOn(True)
""", spacing=10)


_DATASET = _panel("""
    import math
    from PySide6.QtCore import QDateTime
    from PySide6.QtGui import QStandardItemModel
    from fluentqt.charttools import ChartDataset, ChartEncode

    transform = fluentqt.ToggleSwitch(panel)
    transform.setObjectName("toolsTransform")
    transform.setAccessibleName("Process incoming readings")
    transform.setOnContent("Processed")
    transform.setOffContent("Raw data")
    operation = fluentqt.ComboBox(panel)
    operation.setObjectName("toolsOperation")
    operation.setAccessibleName("Data transformation")
    operation.addItems([
        "Downsample to 16", "Sort by time", "Filter 40–60", "Mean per 5 min",
        "Sum per 5 min", "Min per 5 min", "Max per 5 min", "Count per 5 min",
    ])
    operation.setCurrentIndex(0)
    bar.addWidget(transform)
    bar.addWidget(operation)

    table = QStandardItemModel(60, 3)
    for row in range(60):
        minute = row + {2: 1, 3: -1}.get(row % 6, 0)
        value = 48 + 14 * math.sin(minute * .33) + 4 * math.cos(minute * 1.4)
        if minute == 26:
            value = math.nan
        if minute == 42:
            value = 92
        stamp = QDateTime.fromMSecsSinceEpoch(1704067200000 + minute * 60000)
        table.setData(table.index(row, 0), stamp)
        table.setData(table.index(row, 1), value)
        table.setData(table.index(row, 2), str(minute))
    fields = ChartEncode()
    fields.idColumn = 2
    source = ChartDataset.fromModel(table, fields)
    ordered = source.sortByX()
    model = fluentqt.ChartModel(panel)
    chart = fluentqt.LineChart(panel)
    chart.setObjectName("toolsSeries")
    chart.setModel(model)
    chart.setFixedHeight(292)
    options = chart.option()
    options.xAxisFormat = fluentqt.ChartView.XAxisFormat.UtcMilliseconds
    options.title = "Sensor readings (UTC)"
    options.legendVisible = False
    chart.setOption(options)
    body.addWidget(chart)
    summary = fluentqt.Label(panel)
    summary.setWordWrap(True)
    summary.setObjectName("toolsSummary")
    body.addWidget(summary)

    def update_series():
        revision = model.revision()
        active = transform.isOn()
        operation.setEnabled(active)
        output = ordered if active else source
        choice = operation.currentIndex()
        if active and choice == 0:
            output = ordered.downsample(16)
        elif active and choice == 2:
            output = ordered.filterY(40, 60)
        elif active and choice >= 3:
            kind = ChartDataset.Reduction
            reductions = [kind.Mean, kind.Sum, kind.Minimum, kind.Maximum, kind.Count]
            output = ordered.aggregateX(300000, reductions[choice - 3])
        order = fluentqt.ChartData.Order
        snapshot = output.toChartData(order.SortedX if active else order.InputOrder)
        result = model.replaceIfCurrent(snapshot, revision)
        title = operation.currentText() if active else "Arrival order"
        status = f"{source.size()} input rows · {output.size()} plotted rows · {title}"
        if not result.success:
            status = result.message
        summary.setText(status)
        chart.setAccessibleDescription(status)

    operation.currentIndexChanged.connect(update_series)
    transform.toggled.connect(update_series)
    transform.setIsOn(True)
""")


_BOOKMARKS = _panel("""
    from fluentqt.charttools import ChartToolsSession

    bar.setColumnGap(8)

    def action(text, name):
        button = fluentqt.Button(text, panel)
        button.setObjectName(name)
        bar.addWidget(button)
        return button

    full = action("Overview", "bookmarkOverview")
    peak = action("Peak", "bookmarkPeak")
    refresh = action("Refresh data", "bookmarkRefresh")
    save = action("Save my view", "bookmarkSave")
    mine = action("My view", "bookmarkMine")
    mine.setEnabled(False)
    chart = fluentqt.LineChart(panel)
    chart.setObjectName("bookmarkChart")
    chart.setTitle("Chamber temperature (°C)")
    chart.setYRange(20, 100)
    chart.setFixedHeight(242)
    body.addWidget(chart)
    note = fluentqt.LineEdit(panel)
    note.setObjectName("bookmarkNote")
    note.setAccessibleName("Bookmark note")
    note.setPlaceholderText("Add a note before saving")
    body.addWidget(note)
    status = fluentqt.Label(panel)
    status.setObjectName("bookmarkStatus")
    status.setWordWrap(True)
    body.addWidget(status)

    sensor = fluentqt.ChartModel(chart)
    reference = fluentqt.ChartModel(chart)
    sensor.setName("Sensor")
    reference.setName("Reference")
    order = fluentqt.ChartData.Order.SortedX
    reference.setSamples([QPointF(0, 42), QPointF(4, 52), QPointF(7, 56), QPointF(10, 48)],
                         order, ["R0", "R4", "R7", "R10"])

    def publish(extra):
        values = [42, 47, 43, 56, 49, 59, 66, 86, 69, 54, 48]
        points, ids = [], []
        for i in range(-1 if extra else 0, len(values)):
            points.append(QPointF(i, 38 if i < 0 else values[i]))
            ids.append(f"T{i}")
        sensor.setSamples(points, order, ids)

    publish(False)
    chart.setModel(sensor)
    chart.setSeriesId(0, "sensor")

    def show_reference(show):
        if show and chart.seriesIndex("reference") < 0:
            chart.addSeries(reference)
            chart.setSeriesId(1, "reference")
        elif not show:
            chart.removeSeries(reference)

    tools = ChartToolsSession(panel)
    if not tools.activate():
        panel.setEnabled(False)
    tools.enableBrush(chart)
    show_reference(True)
    tools.saveBookmark(chart, "Overview", "Compare both series")
    show_reference(False)
    chart.setXRange(5, 9)
    chart.setCurrentPointById("sensor", "T7")
    tools.addThreshold(chart, 75, "Limit 75")
    tools.addAnnotation(chart, QPointF(7, 86), "Peak 86")
    tools.saveBookmark(chart, "Peak", "Check cooling at minute 7")

    def describe():
        status.setText("No point selected" if chart.currentRow() < 0
                       else f"{chart.currentDataId()} · row {chart.currentRow() + 1}")

    def restore(name):
        show_reference("reference" in tools.bookmarkSeriesIds(chart, name))
        if not tools.restoreBookmark(chart, name):
            status.setText("This reading is no longer available.")
            return
        note.setText(tools.bookmarkNote(chart, name))
        describe()

    def save_view():
        ok = tools.saveBookmark(chart, "My view", note.text())
        mine.setEnabled(mine.isEnabled() or ok)
        fluentqt.Toast.showOrUpdateToast(panel, "gallery.action-feedback",
            "View saved" if ok else "Select a sensor point with an ID",
            fluentqt.Toast.Success if ok else fluentqt.Toast.Warning,
            2200 if ok else 4500, fluentqt.Toast.Top, QMargins(16, 50, 16, 16))

    def refresh_data():
        publish(sensor.rowCount() == 11)
        describe()

    chart.currentPointChanged.connect(describe)
    full.clicked.connect(lambda: restore("Overview"))
    peak.clicked.connect(lambda: restore("Peak"))
    mine.clicked.connect(lambda: restore("My view"))
    refresh.clicked.connect(refresh_data)
    save.clicked.connect(save_view)
    restore("Peak")
""", spacing=10)


register_source_samples(
    "chart-tools-session",
    ("ChartToolsSession", "ScatterChart", "LineChart", "AreaChart", "ChartModel",
     "DataGrid", "CheckBox", "ToggleSwitch", "Button"),
    {
        "chart-tools-marks": ("panel", _MARKS),
        "chart-tools-links": ("panel", _LINKS),
        "chart-tools-oven": ("panel", _OVEN),
        "chart-tools-bookmarks": ("panel", _BOOKMARKS),
    },
)
register_source_samples(
    "chart-dataset",
    ("ChartDataset", "LineChart", "ChartModel", "ComboBox", "ToggleSwitch", "Label"),
    {"chart-dataset-transforms": ("panel", _DATASET)},
)
