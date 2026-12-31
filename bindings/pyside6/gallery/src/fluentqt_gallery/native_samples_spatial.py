"""Spatial combinations aligned with the canonical C++ Gallery cards.

The complete Python example constructs the live preview. Tracked views follow
the Gallery's single Settings mode; failed attachment keeps the same cards in 2D.
"""

from textwrap import dedent

from .native_samples import native_samples, _result, _format_display_source, _strip_gallery_parent
from .spatial_support import SpatialPreviewBinding

_IMPORTS = """import fluentqt
from fluentqt.spatial import SpatialSession, SpatialView
from PySide6.QtCore import QDate, QEvent, QPointF, Qt, QTimer, QStringListModel
from PySide6.QtGui import QVector3D, QStandardItem, QStandardItemModel
from PySide6.QtWidgets import (
    QAbstractItemView, QGridLayout, QHBoxLayout, QVBoxLayout, QWidget,
)

class SpatialPreviewPanel(QWidget):
    def stop_spatial(self):
        session = self.findChild(SpatialSession)
        if session is not None:
            session.deactivate()

    def event(self, event):
        # Stop before deleteLater dismantles this panel's widgets.
        # Also call stop_spatial before disposing an enclosing window.
        if event.type() == QEvent.DeferredDelete:
            self.stop_spatial()
        return super().event(event)

"""


def _source(body):
    return dedent(body).strip() + "\n"


def _panel(height=340, view_type="SpatialView", camera=1400, attach=True):
    creation = ("view = session.createView(panel) if spatial_attached else None\n"
                "spatial_attached = spatial_attached and view is not None\n"
                "if view is None:\n"
                "    view = SpatialView(panel)" if view_type == "SpatialView" else
                f"view = {view_type}(panel)\n"
                "spatial_attached = spatial_attached and session.attachView(view)")
    creation = "\n".join("        " + line for line in creation.splitlines())
    return _source(f"""
        panel = SpatialPreviewPanel(globals().get("gallery_parent"))
        column = QVBoxLayout(panel)
        column.setContentsMargins(0, 0, 0, 0)
        column.setSpacing(12)
        session = SpatialSession(panel, panel)
        spatial_attached = session.activate()
{creation}
        if not spatial_attached:
            view.setRenderMode(SpatialView.RenderMode.Raster)
            view.setSpatialEnabled(False)
        view.setObjectName("spatialPreviewView")
        view.setFixedHeight({height})
        view.setCameraDistance({camera})
        view.setMaximumTilt(QPointF(4, 6))
        {"column.addWidget(view)" if attach else ""}
    """)


def _card(width, height, spacing=12):
    return _source(f"""
        card = fluentqt.Card()
        card.setFixedSize({width}, {height})
        content = QVBoxLayout(card)
        content.setContentsMargins(20, 16, 20, 16)
        content.setSpacing({spacing})
    """)


_POSE = _source("""
    item = view.addOwnedWidget(card)
    item.setSurfaceIntensity(0.75)
    item.setHoverLift(4.5)
    item.setRotation(QVector3D(5, -12, 0))
""")
_USAGE = _source("""
    from fluentqt.spatial import SpatialSession, SpatialView
    from PySide6.QtCore import QPointF
    from PySide6.QtGui import QVector3D

    # card and column are built in Full example.
    session = SpatialSession(panel, panel)
    spatial_attached = session.activate()
    view = session.createView(panel) if spatial_attached else None
    if view is None:
        spatial_attached = False
        view = SpatialView(panel)
        view.setRenderMode(SpatialView.RenderMode.Raster)
        view.setSpatialEnabled(False)
    column.addWidget(view)
    view.setCameraDistance(1400)
    view.setMaximumTilt(QPointF(4, 6))
    item = view.addOwnedWidget(card)
    item.setRotation(QVector3D(5, -12, 0))
    item.setSurfaceIntensity(0.75)
    item.setHoverLift(4.5)
    # The existing controls keep their models and signals.
""")

_SCRIPTS = {}
_USAGE_BY_ID = {}

_SCRIPTS["spatial-view-inputs"] = _panel() + _card(320, 260) + _source("""
    title = fluentqt.Label("Level preview", card)
    title.setFluentTypography(fluentqt.FontRole.Subtitle)
    title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
    content.addWidget(title)
    value = fluentqt.Label("Level: 40%", card)
    value.setObjectName("spatialLevelText")
    value.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
    content.addWidget(value)
    level = fluentqt.Slider(card)
    level.setObjectName("spatialLevelSlider")
    level.setAccessibleName("Preview level")
    level.setRange(0, 100)
    level.setValue(40)
    content.addWidget(level)
    meter = fluentqt.ProgressBar(card)
    meter.setObjectName("spatialLevelMeter")
    meter.setAccessibleName("Preview output")
    meter.setValue(40)
    content.addWidget(meter)
    mute = fluentqt.CheckBox("Mute preview", card)
    mute.setObjectName("spatialMuteCheckBox")
    content.addWidget(mute)

    def change_level(number):
        value.setText(f"Level: {number}%")
        meter.setValue(0 if mute.isChecked() else number)

    level.valueChanged.connect(change_level)
    mute.toggled.connect(lambda muted: meter.setValue(0 if muted else level.value()))
""") + _POSE

_SCRIPTS["spatial-view-list"] = _panel() + _card(340, 290) + _source("""
    heading = QHBoxLayout()
    title = fluentqt.Label("Demo tasks", card)
    title.setFluentTypography(fluentqt.FontRole.Subtitle)
    title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
    heading.addWidget(title, 1)
    count = fluentqt.InfoBadge(card)
    count.setObjectName("spatialTaskCount")
    count.setAccessibleName("Remaining demo tasks")
    count.setValue(3)
    heading.addWidget(count)
    content.addLayout(heading)
    model = QStringListModel(["Review colors", "Check spacing", "Try dark mode"], card)
    tasks = fluentqt.ListView(card)
    tasks.setObjectName("spatialTaskList")
    tasks.setAccessibleName("Demo tasks")
    tasks.setModel(model)
    tasks.setEditTriggers(QAbstractItemView.NoEditTriggers)
    tasks.setSelectedIndex(0)
    tasks.setPlaceholderText("All demo tasks done")
    content.addWidget(tasks, 1)
    done = fluentqt.Button("Mark selected done", card)
    done.setObjectName("spatialTaskDone")
    done.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
    content.addWidget(done)

    def mark_done():
        row = tasks.selectedIndex()
        if row < 0:
            return
        model.removeRow(row)
        count.setValue(model.rowCount())
        tasks.setSelectedIndex(min(row, model.rowCount() - 1))
        done.setEnabled(model.rowCount() > 0)

    done.clicked.connect(mark_done)
""") + _POSE

_SCRIPTS["spatial-view-calendar"] = _panel(380) + _card(360, 410, 8) + _source("""
    view.setZoom(0.82)
    content.setContentsMargins(16, 12, 16, 12)
    calendar = fluentqt.CalendarView(card)
    calendar.setObjectName("spatialCalendar")
    calendar.setAccessibleName("Demo appointment date")
    calendar.setVisibleMonth(QDate(2026, 9, 1))
    calendar.setSelectedDate(QDate(2026, 9, 15))
    calendar.setFrameVisible(False)
    content.addWidget(calendar, 1)
    selected = fluentqt.Label("Selected: 2026-09-15", card)
    selected.setObjectName("spatialSelectedDate")
    selected.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    content.addWidget(selected)
    calendar.selectedDateChanged.connect(
        lambda date: selected.setText("Selected: " + date.toString(Qt.ISODate))
    )
""") + _POSE

_SCRIPTS["spatial-view-navigation"] = _panel() + _card(340, 260) + _source("""
    title = fluentqt.Label("Studio", card)
    title.setObjectName("spatialProfileTitle")
    title.setWordWrap(True)
    title.setFluentTypography(fluentqt.FontRole.Subtitle)
    title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
    content.addWidget(title)
    tabs = fluentqt.SelectorBar(card)
    tabs.setObjectName("spatialProfileTabs")
    tabs.addItem("Overview")
    tabs.addItem("Details")
    content.addWidget(tabs)
    pages = fluentqt.StackContentHost(card)
    pages.setObjectName("spatialProfilePages")
    pages.setTransitionAnimationEnabled(False)
    overview = fluentqt.Label("Your workspace preview", pages)
    overview.setWordWrap(True)
    details = fluentqt.Label("Card + SelectorBar + StackContentHost", pages)
    details.setWordWrap(True)
    pages.addOwnedPage(overview)
    pages.addOwnedPage(details)
    pages.setCurrentIndex(0, 0, False)
    content.addWidget(pages, 1)
    tabs.setSelectedIndex(0)
    tabs.selectedIndexChanged.connect(lambda index: pages.setCurrentIndex(index, 0, False))
    # Native text editing stays outside the projected card.
    name_label = fluentqt.Label("Workspace name", panel)
    column.addWidget(name_label)
    name = fluentqt.LineEdit(panel)
    name.setObjectName("spatialProfileName")
    name.setAccessibleName("Workspace name")
    name.setText("Studio")
    name.setMaxLength(24)
    column.addWidget(name)
    name.textChanged.connect(lambda text: title.setText(text or "Workspace"))
""") + _POSE
_USAGE_BY_ID["spatial-view-navigation"] = _USAGE + "# name stays outside view; textChanged updates title inside card.\n"

_SCRIPTS["spatial-view-rating"] = _panel(380) + _card(340, 300) + _source("""
    title = fluentqt.Label("Review a preset", card)
    title.setFluentTypography(fluentqt.FontRole.Subtitle)
    title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
    content.addWidget(title)
    balanced = fluentqt.RadioButton("Balanced", card)
    balanced.setObjectName("spatialBalancedPreset")
    vivid = fluentqt.RadioButton("Vivid", card)
    vivid.setObjectName("spatialVividPreset")
    balanced.setChecked(True)
    content.addWidget(balanced)
    content.addWidget(vivid)
    rating = fluentqt.RatingControl(card)
    rating.setObjectName("spatialPresetRating")
    rating.setAccessibleName("Preset rating")
    rating.setValue(3)
    rating.setCaption("3 / 5")
    content.addWidget(rating)
    result = fluentqt.Label("Balanced selected", card)
    result.setObjectName("spatialPresetResult")
    result.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    content.addWidget(result)
    balanced.toggled.connect(lambda checked: result.setText("Balanced selected") if checked else None)
    vivid.toggled.connect(lambda checked: result.setText("Vivid selected") if checked else None)
    rating.valueChanged.connect(
        lambda value: rating.setCaption("Not rated" if value < 0 else f"{value:g} / 5")
    )
""") + _POSE

_SCRIPTS["spatial-view-donut"] = _panel(380) + _card(340, 300) + _source("""
    chart = fluentqt.DonutChart(card)
    chart.setObjectName("spatialAllocationChart")
    chart.setAccessibleName("Illustrative storage allocation")
    chart.setTitle("Storage allocation")
    chart.setLegendVisible(False)
    chart.setCenterText("65%")
    chart.setCenterCaption("used")
    model = fluentqt.ChartModel(card)
    model.setPoints([QPointF(0, 65), QPointF(1, 35)], ["Used", "Free"])
    chart.setModel(model)
    content.addWidget(chart, 1)
    allocation = fluentqt.Slider(card)
    allocation.setObjectName("spatialAllocationSlider")
    allocation.setAccessibleName("Used storage percentage")
    allocation.setRange(5, 95)
    allocation.setValue(65)
    content.addWidget(allocation)

    def change_allocation(value):
        model.setPoints([QPointF(0, value), QPointF(1, 100 - value)], ["Used", "Free"])
        chart.setCenterText(f"{value}%")

    allocation.valueChanged.connect(change_allocation)
""") + _POSE

_SCRIPTS["spatial-view-hybrid"] = _panel(276) + _card(360, 176) + _source("""
    heading = QHBoxLayout()
    title = fluentqt.Label("Export preview", card)
    title.setFluentTypography(fluentqt.FontRole.Subtitle)
    title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
    heading.addWidget(title)
    heading.addStretch()
    format_label = fluentqt.Label("PNG", card)
    format_label.setObjectName("spatialExportFormat")
    format_label.setTextColorRole(fluentqt.Label.TextColorRole.Accent)
    heading.addWidget(format_label)
    content.addLayout(heading)
    file = QHBoxLayout()
    file.setSpacing(16)
    icon = fluentqt.FontIcon(fluentqt.Typography.Icons.Document, card)
    icon.setIconSize(48)
    file.addWidget(icon)
    details = QVBoxLayout()
    details.setSpacing(4)
    details.setAlignment(Qt.AlignVCenter)
    filename = fluentqt.Label("gallery-preview.png", card)
    filename.setObjectName("spatialExportFilename")
    filename.setFluentTypography(fluentqt.FontRole.BodyStrong)
    details.addWidget(filename)
    note = fluentqt.Label("Image with transparency", card)
    note.setObjectName("spatialExportNote")
    note.setWordWrap(True)
    note.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    details.addWidget(note)
    file.addLayout(details, 1)
    content.addLayout(file, 1)
    # The dropdown remains outside the projected card.
    formats = fluentqt.ComboBox(panel)
    formats.setObjectName("spatialExportChoice")
    formats.setAccessibleName("Export format")
    formats.setFixedWidth(120)
    formats.addItems(["PNG", "JPEG", "SVG"])

    def change_format(index):
        name = formats.itemText(index)
        format_label.setText(name)
        filename.setText("gallery-preview." + name.lower())
        note.setText(["Image with transparency", "Compact photo", "Scalable vector"][index])

    formats.currentIndexChanged.connect(change_format)
    toolbar = QHBoxLayout()
    toolbar.addStretch()
    toolbar.addWidget(formats)
    column.insertLayout(0, toolbar)
""") + _POSE
_USAGE_BY_ID["spatial-view-hybrid"] = _USAGE + "# formats stays outside view; its signal updates card.\n"

_SCRIPTS["spatial-view-cards"] = _panel() + _source("""
    view.setZoom(0.78)
    settings = fluentqt.Card()
    settings.setFixedSize(270, 180)
    controls = QVBoxLayout(settings)
    controls.setContentsMargins(20, 16, 20, 16)
    heading = fluentqt.Label("Notifications", settings)
    heading.setFluentTypography(fluentqt.FontRole.Subtitle)
    controls.addWidget(heading)
    alerts = fluentqt.ToggleSwitch(settings)
    alerts.setObjectName("spatialAlertsToggle")
    alerts.setAccessibleName("Desktop alerts")
    alerts.setOnContent("Desktop alerts on")
    alerts.setOffContent("Desktop alerts off")
    alerts.setIsOn(True)
    controls.addWidget(alerts)
    note = fluentqt.Label("Try the switch in either mode.", settings)
    note.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    note.setWordWrap(True)
    controls.addWidget(note)
    back = view.addOwnedWidget(settings)
    back.setSurfaceIntensity(0.75)
    back.setHoverLift(4.5)
    back.setPosition(QVector3D(-110, -64, -80))
    back.setRotation(QVector3D(6, 12, 0))
    summary = fluentqt.Card()
    summary.setFixedSize(270, 180)
    summary_layout = QVBoxLayout(summary)
    summary_layout.setContentsMargins(20, 16, 20, 16)
    chart = fluentqt.Sparkline(summary)
    chart.setObjectName("spatialDemoChart")
    chart.setAccessibleName("Illustrative activity trend")
    chart.setMinimumHeight(72)
    model = fluentqt.ChartModel(summary)
    model.setPoints([QPointF(x, y) for x, y in enumerate([12, 24, 18, 38, 32, 54])])
    chart.setModel(model)
    caption = fluentqt.Label("Activity trend · demo data", summary)
    summary_layout.addWidget(caption)
    summary_layout.addWidget(chart)
    front = view.addOwnedWidget(summary)
    front.setSurfaceIntensity(0.75)
    front.setHoverLift(4.5)
    front.setPosition(QVector3D(110, 64, 100))
    front.setRotation(QVector3D(-6, -14, 0))
""")
_USAGE_BY_ID["spatial-view-cards"] = _source("""
    from PySide6.QtGui import QVector3D

    # view, settings and summary are built in Full example.
    back = view.addOwnedWidget(settings)
    front = view.addOwnedWidget(summary)
    back.setPosition(QVector3D(-110, -64, -80))
    front.setPosition(QVector3D(110, 64, 100))
    back.setRotation(QVector3D(6, 12, 0))
    front.setRotation(QVector3D(-6, -14, 0))
    back.setSurfaceIntensity(0.75)
    front.setSurfaceIntensity(0.75)
""")

_SLIDER = _source("""
    def add_slider(parent, layout, name, label, unit, minimum, maximum, initial):
        in_grid = isinstance(layout, QGridLayout)
        group = QWidget(parent) if in_grid else parent
        column = QVBoxLayout(group) if in_grid else QVBoxLayout()
        column.setContentsMargins(0, 0, 0, 0)
        column.setSpacing(4)
        text = fluentqt.Label(f"{label}: {initial}{unit}", group)
        slider = fluentqt.Slider(group)
        slider.setObjectName(name)
        slider.setAccessibleName(label)
        slider.setRange(minimum, maximum)
        slider.setValue(initial)
        slider.valueChanged.connect(lambda value: text.setText(f"{label}: {value}{unit}"))
        column.addWidget(text)
        column.addWidget(slider)
        if isinstance(layout, QGridLayout):
            layout.addWidget(group, 0, layout.count())
        else:
            layout.addLayout(column)
        return slider
""")

_SCENE_VIEW = _source("""
    class SceneView(SpatialView):
        def arrange(self):
            if self.itemCount() == 2:
                spread = 24 if self.width() < 650 else 100
                self.items()[0].setPosition(QVector3D(-spread, -44, -160))
                self.items()[-1].setPosition(QVector3D(spread, 44, 160))

        def resizeEvent(self, event):
            super().resizeEvent(event)
            self.arrange()
""")
_SCRIPTS["spatial-view-scene"] = _SCENE_VIEW + _panel(400, "SceneView", 1200) + _SLIDER + _source("""
    column.setSpacing(16)
    view.setZoom(0.9)
    view.setMaximumTilt(QPointF(6, 12))

    def make_layer(title, caption):
        card = fluentqt.Card()
        card.setFixedSize(220, 150)
        content = QVBoxLayout(card)
        content.setContentsMargins(16, 12, 16, 12)
        content.setSpacing(6)
        heading = fluentqt.Label(title, card)
        heading.setFluentTypography(fluentqt.FontRole.Subtitle)
        content.addWidget(heading)
        chart = fluentqt.Sparkline(card)
        chart.setAccessibleName(title + " sample chart")
        model = fluentqt.ChartModel(card)
        model.setPoints([QPointF(x, y) for x, y in enumerate([12, 24, 18, 38, 32, 54])])
        chart.setModel(model)
        content.addWidget(chart, 1)
        note = fluentqt.Label(caption, card)
        note.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
        content.addWidget(note)
        card._model = model
        return card

    back = view.addOwnedWidget(make_layer("Back layer", "Z -160 · sample data"))
    front = view.addOwnedWidget(make_layer("Front layer", "Z +160 · sample data"))
    back.setRotation(QVector3D(6, 16, 0))
    front.setRotation(QVector3D(-6, -16, 0))
    back.setSurfaceIntensity(0.75)
    front.setSurfaceIntensity(0.75)
    view.arrange()
    toolbar = QHBoxLayout()
    follow = fluentqt.ToggleSwitch(panel)
    follow.setObjectName("spatialViewFollow")
    follow.setAccessibleName("Follow pointer")
    follow.setOnContent("Follow pointer")
    follow.setOffContent("Follow pointer")
    follow.setIsOn(True)
    toolbar.addWidget(follow)
    toolbar.addStretch()
    column.removeWidget(view)
    column.addLayout(toolbar)
    column.addWidget(view)
    controls = QWidget(panel)
    controls.setObjectName("spatialViewControls")
    sliders = QGridLayout(controls)
    sliders.setContentsMargins(0, 0, 0, 0)
    sliders.setHorizontalSpacing(24)
    sliders.setVerticalSpacing(12)
    sliders.setColumnStretch(0, 1)
    sliders.setColumnStretch(1, 1)
    distance = add_slider(controls, sliders, "spatialViewDistance", "Camera distance", " px", 650, 2400, 1200)
    zoom = add_slider(controls, sliders, "spatialViewZoom", "Scene zoom", "%", 50, 110, 90)
    distance.valueChanged.connect(view.setCameraDistance)
    zoom.valueChanged.connect(lambda value: view.setZoom(value / 100.0))
    column.addWidget(controls)
    follow.toggled.connect(view.setPointerTrackingEnabled)
    view.pointerTrackingEnabledChanged.connect(follow.setIsOn)

    def update_availability():
        controls.setEnabled(view.isSpatialEnabled())
        follow.setEnabled(view.isSpatialEnabled())

    view.spatialEnabledChanged.connect(update_availability)
    update_availability()
""")
_USAGE_BY_ID["spatial-view-scene"] = _source("""
    from PySide6.QtCore import QPointF

    # view contains two cards; the controls are built in Full example.
    view.setCameraDistance(1200)
    view.setZoom(0.9)
    view.setMaximumTilt(QPointF(6, 12))
    distance.valueChanged.connect(view.setCameraDistance)
    zoom.valueChanged.connect(lambda value: view.setZoom(value / 100.0))
    follow.toggled.connect(view.setPointerTrackingEnabled)
""")

_WORKBENCH = _source("""
    class WorkbenchView(SpatialView):
        def __init__(self, parent=None):
            super().__init__(parent)
            self.arrange_timer = QTimer(self)
            self.arrange_timer.setSingleShot(True)
            self.arrange_timer.timeout.connect(self.arrange)

        def arrange(self):
            if self.itemCount() != 2:
                return
            stacked = self.width() < 720
            self.setFixedHeight(520 if not self.isSpatialEnabled() else (560 if stacked else 360))
            item = self.items()[0]
            item.setPosition(QVector3D(0 if stacked else -164, -140 if stacked else 0, item.position().z()))
            self.items()[-1].setPosition(QVector3D(0 if stacked else 164, 110 if stacked else 0, -50))

        def resizeEvent(self, event):
            super().resizeEvent(event)
            self.arrange_timer.start(0)
""")
_SCRIPTS["spatial-item-pose"] = _WORKBENCH + _panel(360, "WorkbenchView") + _card(280, 180, 8) + _SLIDER + _source("""
    view.setZoom(0.92)
    card.setObjectName("spatialDemoCard")
    title = fluentqt.Label("Activity", card)
    title.setFluentTypography(fluentqt.FontRole.Subtitle)
    title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
    content.addWidget(title)
    chart = fluentqt.Sparkline(card)
    chart.setAccessibleName("Activity trend, demo data")
    model = fluentqt.ChartModel(card)
    model.setPoints([QPointF(x, y) for x, y in enumerate([12, 24, 18, 38, 32, 54])])
    chart.setModel(model)
    content.addWidget(chart, 1)
    caption = fluentqt.Label("Last 6 days · demo data", card)
    caption.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    content.addWidget(caption)
    item = view.addOwnedWidget(card)
    item.setSurfaceIntensity(0.75)
    item.setHoverLift(5)
    item.setRotation(QVector3D(0, -18, 0))
    settings = fluentqt.Card()
    settings.setObjectName("spatialParameterCard")
    settings.setFixedSize(280, 260)
    controls = QVBoxLayout(settings)
    controls.setContentsMargins(20, 16, 20, 16)
    controls.setSpacing(8)
    heading = fluentqt.Label("Card", settings)
    heading.setFluentTypography(fluentqt.FontRole.Subtitle)
    controls.addWidget(heading)
    finish = add_slider(settings, controls, "spatialItemSurfaceIntensity", "Surface", "%", 0, 100, 75)
    angle = add_slider(settings, controls, "spatialItemRotation", "Rotation", "°", -35, 35, -18)
    depth = add_slider(settings, controls, "spatialItemDepth", "Depth", " px", -120, 120, 0)
    finish.valueChanged.connect(lambda value: item.setSurfaceIntensity(value / 100.0))
    angle.valueChanged.connect(lambda value: item.setRotation(QVector3D(0, value, 0)))

    def change_depth(value):
        position = item.position()
        position.setZ(value)
        item.setPosition(position)

    depth.valueChanged.connect(change_depth)
    control_item = view.addOwnedWidget(settings)
    control_item.setSurfaceIntensity(0.75)
    control_item.setRotation(QVector3D(0, -6, 0))
    view.spatialEnabledChanged.connect(view.arrange)
    view.arrange()
""")
_USAGE_BY_ID["spatial-item-pose"] = _source("""
    from PySide6.QtGui import QVector3D

    # view, cards and sliders are built in Full example.
    item = view.addOwnedWidget(card)
    item.setRotation(QVector3D(0, -18, 0))
    item.setSurfaceIntensity(0.75)
    item.setHoverLift(5)
    control_item = view.addOwnedWidget(settings)
    control_item.setRotation(QVector3D(0, -6, 0))
    control_item.setSurfaceIntensity(0.75)
    finish.valueChanged.connect(lambda value: item.setSurfaceIntensity(value / 100.0))
    angle.valueChanged.connect(lambda value: item.setRotation(QVector3D(0, value, 0)))

    def change_depth(value):
        position = item.position()
        position.setZ(value)
        item.setPosition(position)

    depth.valueChanged.connect(change_depth)
""")

# Reuse the Gallery's existing tree styling, just as the C++ sample does.
from .native_samples_collections import (
    _MODEL_IMPORTS, _TREE_MODEL_HELPER, _TREE_DELEGATE_HELPER,
)
_SCRIPTS["spatial-view-tree"] = _MODEL_IMPORTS + "\n" + str(_TREE_MODEL_HELPER) + str(_TREE_DELEGATE_HELPER) + _panel(356) + _card(360, 264, 8) + _source("""
    title = fluentqt.Label("Project files", card)
    title.setFluentTypography(fluentqt.FontRole.Subtitle)
    title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
    content.addWidget(title)
    tree = fluentqt.TreeView(card)
    tree.setObjectName("spatialFileTree")
    tree.setAccessibleName("Project files")
    tree.setHeaderHidden(True)
    tree.setBorderVisible(False)
    tree.setBackgroundVisible(False)
    row_delegate = TreeRowDelegate(tree, 32)
    tree.setItemDelegate(row_delegate)
    model = QStandardItemModel(card)
    sources = make_tree_item("Sources", fluentqt.Typography.Icons.Folder, QColor())
    sources.appendRow(make_tree_item("main.cpp", fluentqt.Typography.Icons.Document, QColor()))
    sources.appendRow(make_tree_item("window.cpp", fluentqt.Typography.Icons.Document, QColor()))
    assets = make_tree_item("Assets", fluentqt.Typography.Icons.Folder, QColor())
    assets.appendRow(make_tree_item("logo.svg", fluentqt.Typography.Icons.Document, QColor()))
    model.appendRow(sources)
    model.appendRow(assets)
    tree.setModel(model)
    tree.expandAll()
    tree.setCurrentIndex(model.index(0, 0, model.index(0, 0)))
    content.addWidget(tree, 1)
    selected = fluentqt.Label("main.cpp", card)
    selected.setObjectName("spatialSelectedFile")
    selected.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    content.addWidget(selected)
    tree.clicked.connect(lambda index: selected.setText(index.data()))
""") + _POSE

_SCRIPTS["spatial-view-annotations"] = _panel(380) + _source("""
    board = fluentqt.Card()
    board.setObjectName("spatialAnnotationBoard")
    board.setFixedSize(250, 152)
    board_layout = QVBoxLayout(board)
    board_layout.setContentsMargins(20, 16, 20, 16)
    board_layout.setSpacing(6)
    board_title = fluentqt.Label("Compute Module X4", board)
    board_title.setFluentTypography(fluentqt.FontRole.Subtitle)
    board_hint = fluentqt.Label("Select any floating 3D hotspot pin to inspect telemetry.", board)
    board_hint.setWordWrap(True)
    board_hint.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    board_layout.addWidget(board_title)
    board_layout.addWidget(board_hint)
    board_item = view.addOwnedWidget(board)
    board_item.setPosition(QVector3D(-25, 0, -40))
    board_item.setRotation(QVector3D(6, -10, 0))
    board_item.setSurfaceIntensity(0.75)
    board_item.setHoverLift(3.0)

    pin_power = fluentqt.Button("1 · Power")
    pin_power.setObjectName("spatialPinPower")
    pin_power.setFixedSize(104, 34)
    pin_thermal = fluentqt.Button("2 · Thermal")
    pin_thermal.setObjectName("spatialPinThermal")
    pin_thermal.setFixedSize(112, 34)
    pin_io = fluentqt.Button("3 · I/O")
    pin_io.setObjectName("spatialPinIo")
    pin_io.setFixedSize(92, 34)
    for pin, pos, rot in (
        (pin_power, QVector3D(-135, -72, 70), QVector3D(-4, 8, 0)),
        (pin_thermal, QVector3D(0, -14, 96), QVector3D(0, 0, 0)),
        (pin_io, QVector3D(130, 68, 110), QVector3D(4, -10, 0)),
    ):
        item = view.addOwnedWidget(pin)
        item.setPosition(pos)
        item.setRotation(rot)
        item.setSurfaceIntensity(0.8)
        item.setHoverLift(6.0)

    callout = fluentqt.Card(panel)
    callout.setObjectName("spatialAnnotationCallout")
    callout_layout = QVBoxLayout(callout)
    callout_layout.setContentsMargins(16, 14, 16, 14)
    callout_layout.setSpacing(6)
    header = QHBoxLayout()
    annotation_title = fluentqt.Label(callout)
    annotation_title.setObjectName("spatialAnnotationTitle")
    annotation_title.setFluentTypography(fluentqt.FontRole.BodyStrong)
    annotation_badge = fluentqt.InfoBadge(callout)
    annotation_badge.setObjectName("spatialAnnotationBadge")
    annotation_badge.setValue(1)
    header.addWidget(annotation_title)
    header.addStretch()
    header.addWidget(annotation_badge)
    annotation_detail = fluentqt.Label(callout)
    annotation_detail.setObjectName("spatialAnnotationDetail")
    annotation_detail.setWordWrap(True)
    annotation_detail.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    callout_layout.addLayout(header)
    callout_layout.addWidget(annotation_detail)
    column.addWidget(callout)

    hotspots = [
        ("1 · Power Rail", "Dual 48V regulated rail at 98.4% efficiency with hardware brownout guard.", 1),
        ("2 · Thermal Stack", "Vapor chamber core holding 54 C across sustained multi-core bursts.", 2),
        ("3 · High-Speed I/O", "PCIe Gen5 x16 lane array running link-trained at 64 GT/s per pair.", 3),
    ]
    pins = [pin_power, pin_thermal, pin_io]

    def select_pin(index):
        name, detail_text, badge_val = hotspots[index]
        annotation_title.setText(name)
        annotation_detail.setText(detail_text)
        annotation_badge.setValue(badge_val)
        for i, btn in enumerate(pins):
            btn.setFluentStyle(fluentqt.Button.Accent if i == index else fluentqt.Button.Standard)

    pin_power.clicked.connect(lambda: select_pin(0))
    pin_thermal.clicked.connect(lambda: select_pin(1))
    pin_io.clicked.connect(lambda: select_pin(2))
    select_pin(0)
""")
_USAGE_BY_ID["spatial-view-annotations"] = _source("""
    from PySide6.QtGui import QVector3D

    # view, board, pins and callout labels are built in Full example.
    board_item = view.addOwnedWidget(board)
    board_item.setPosition(QVector3D(-25, 0, -40))
    board_item.setRotation(QVector3D(6, -10, 0))
    power_item = view.addOwnedWidget(pin_power)
    power_item.setPosition(QVector3D(-135, -72, 70))
    power_item.setHoverLift(6.0)
    # Clicking any projected hotspot pin updates the callout card below.
""")

_SCRIPTS["spatial-view-telemetry"] = _panel(340, camera=1000) + _source("""
    from PySide6.QtCore import QObject
    from PySide6.QtGui import QMatrix4x4
    from PySide6.QtWidgets import QSizePolicy

    class TelemetryFit(QObject):
        def eventFilter(self, watched, event):
            if event.type() == QEvent.Resize:
                watched.setZoom(min(1., watched.width() / 460))
            return False

    view.setPointerTrackingEnabled(False)
    fit = TelemetryFit(view)
    view.installEventFilter(fit)
    board = fluentqt.Card()
    # The physical sensor coordinates stay fixed when the surrounding controls mirror.
    board.setLayoutDirection(Qt.LeftToRight)
    board.setFixedSize(420, 230)
    grid = QGridLayout(board)
    grid.setContentsMargins(4, 4, 4, 4)
    grid.setSpacing(8)
    item = view.addOwnedWidget(board)
    sensor = fluentqt.ComboBox(panel)
    sensor.setObjectName("spatialTelemetrySensor")
    sensor.setAccessibleName("Sensor and temperature")
    temperatures = [48, 82, 51, 39, 45, 52, 89, 40, 50, 85, 47, 43]
    tiles = []
    for i, temperature in enumerate(temperatures):
        text = f"T{i + 1:02d} · {temperature} °C"
        sensor.addItem(text)
        tile = fluentqt.Button("", board)
        tile.setAccessibleName(text)
        tile.setSizePolicy(QSizePolicy.Policy.Expanding, QSizePolicy.Policy.Expanding)
        tiles.append(tile)
        point = QPointF((i % 4 + 0.5) / 4, (i // 4 + 0.5) / 3)
        item.addAnnotation(point, text, 1 if temperature >= 80 else 0)
        tile.clicked.connect(lambda checked=False, index=i: item.setCurrentAnnotation(index))

    orientation = QHBoxLayout()
    angle = fluentqt.Label("", panel)
    yaw = fluentqt.Slider(panel)
    yaw.setObjectName("spatialTelemetryYaw")
    yaw.setAccessibleName("Board rotation in degrees")
    yaw.setRange(-55, 55)
    orientation.addWidget(angle)
    orientation.addWidget(yaw, 1)
    column.addLayout(orientation)
    actions = QHBoxLayout()
    ray = fluentqt.Button("Ray to next sensor", panel)
    ray.setObjectName("spatialTelemetryRay")
    actions.addWidget(sensor, 1)
    actions.addWidget(ray)
    column.addLayout(actions)
    review = QHBoxLayout()
    reviewed = fluentqt.CheckBox("Reviewed", panel)
    reviewed.setObjectName("spatialAlertReviewed")
    next_alert = fluentqt.Button("", panel)
    next_alert.setObjectName("spatialNextAlert")
    review.addWidget(reviewed)
    review.addStretch()
    review.addWidget(next_alert)
    column.addLayout(review)

    def open_alert(index):
        return temperatures[index] >= 80 and not sensor.itemData(index)

    def refresh_review():
        index = sensor.currentIndex()
        reviewed.setEnabled(index >= 0 and temperatures[index] >= 80)
        reviewed.setChecked(bool(sensor.itemData(index)))
        count = sum(1 for i in range(sensor.count()) if open_alert(i))
        next_alert.setText(f"Next alert ({count})")
        next_alert.setEnabled(count > 0)

    def mark_reviewed(checked):
        sensor.setItemData(sensor.currentIndex(), checked)
        refresh_review()

    def next_open_alert():
        for step in range(1, sensor.count() + 1):
            i = (sensor.currentIndex() + step) % sensor.count()
            if open_alert(i):
                sensor.setCurrentIndex(i)
                break

    reviewed.clicked.connect(mark_reviewed)
    next_alert.clicked.connect(next_open_alert)

    def rotate(degrees):
        angle.setText(f"Yaw {degrees}°")
        item.setRotation(QVector3D(10, degrees, 0))

    def select_sensor(index):
        sensor.setCurrentIndex(index)
        for i, tile in enumerate(tiles):
            tile.setFluentStyle(fluentqt.Button.Accent if i == index else fluentqt.Button.Standard)

    def set_mode(projected):
        ray.setEnabled(projected)
        yaw.setEnabled(projected)
        angle.setEnabled(projected)
        columns = 4 if projected else 2
        width, height = (420, 230) if projected else (248, 268)
        item.widget().setFixedSize(width, height)
        for i, tile in enumerate(tiles):
            grid.removeWidget(tile)
            tile.setText("" if projected else sensor.itemText(i))
            grid.addWidget(tile, i // columns, i % columns)

    def aim_at_next():
        i = (item.currentAnnotation() + 1) % item.annotationCount()
        rotation = QMatrix4x4()
        rotation.rotate(item.rotation().y(), 0, 1, 0)
        rotation.rotate(item.rotation().x(), 1, 0, 0)
        target = QVector3D(((i % 4 + 0.5) / 4 - 0.5) * board.width(),
                           ((i // 4 + 0.5) / 3 - 0.5) * board.height(), 0)
        origin = QVector3D(0, 0, view.cameraDistance())
        view.activateRay(origin, rotation.map(target) - origin)

    def select_hit(point):
        row = int(point.y() * 3 / board.height())
        col = int(point.x() * 4 / board.width())
        item.setCurrentAnnotation(4 * row + col)

    yaw.valueChanged.connect(rotate)
    yaw.setValue(55)
    sensor.currentIndexChanged.connect(lambda index: item.setCurrentAnnotation(index))
    item.currentAnnotationChanged.connect(select_sensor)
    item.currentAnnotationChanged.connect(refresh_review)
    item.setCurrentAnnotation(6)
    view.spatialEnabledChanged.connect(set_mode)
    set_mode(view.isSpatialEnabled())
    ray.clicked.connect(aim_at_next)
    item.rayActivated.connect(select_hit)
""")
_USAGE_BY_ID["spatial-view-telemetry"] = _source("""
    from PySide6.QtCore import QPointF

    # Full example connects rayActivated to the sensor selection.
    item = view.addOwnedWidget(board)
    item.addAnnotation(QPointF(0.625, 0.5), "T07 · 89 °C", 1)
    item.setCurrentAnnotation(0)
    # The application converts controller input to view-space logical pixels.
    view.activateRay(origin, direction)
""")

_INSTRUMENT = _source("""
    from PySide6.QtCore import QRectF, QSignalBlocker
    from PySide6.QtGui import QPainter, QPen

    view.setPointerTrackingEnabled(False)

    class SpatialInstrument(fluentqt.Card):
        def __init__(self):
            super().__init__()
            self.setLayoutDirection(Qt.LeftToRight)
            view.installEventFilter(self)
            view.spatialEnabledChanged.connect(self.fit)
            self.fit()

        def fit(self):
            if view.isSpatialEnabled():
                view.setZoom(min(1., view.width() / 464))
            width = 420 if view.isSpatialEnabled() else max(220, min(420, view.width() - 52))
            self.setFixedSize(width, 212)

        def eventFilter(self, watched, event):
            if watched is view and event.type() == QEvent.Resize:
                self.fit()
            return super().eventFilter(watched, event)

    def add_flex(layout, widget, weight, width):
        options = fluentqt.FlexItemOptions()
        options.flexGrow, options.flexBasis = weight, width
        layout.addWidget(widget, options)
""")

_SCRIPTS["spatial-view-compare"] = _panel(268, camera=1200) + _INSTRUMENT + _source("""
    class SensorPairBoard(SpatialInstrument):
        def __init__(self):
            self.tiles = []
            self.first, self.second, self.pick_first = 6, 7, True
            super().__init__()

        def anchor(self, index):
            rect = self.tiles[index].geometry()
            return QPointF(rect.center().x(), rect.top() - 14)

        def paintEvent(self, event):
            super().paintEvent(event)
            colors = fluentqt.widget_theme_tokens(self).colors
            painter = QPainter(self)
            try:
                painter.setRenderHint(QPainter.Antialiasing)
                painter.setPen(QPen(colors["accentDefault"], 2))
                painter.drawLine(self.anchor(self.first), self.anchor(self.second))
                painter.setPen(Qt.NoPen)
                painter.setBrush(colors["strokeStrong"])
                for i in range(len(self.tiles)):
                    if i not in (self.first, self.second):
                        painter.drawEllipse(self.anchor(i), 3, 3)
                for label, index in (("A", self.first), ("B", self.second)):
                    center = self.anchor(index)
                    painter.setPen(Qt.NoPen)
                    painter.setBrush(colors["accentDefault"])
                    painter.drawEllipse(center, 11, 11)
                    painter.setPen(colors["textOnAccent"])
                    painter.drawText(QRectF(center.x() - 11, center.y() - 11, 22, 22), Qt.AlignCenter, label)
            finally:
                painter.end()

    board = SensorPairBoard()
    grid = QGridLayout(board)
    grid.setContentsMargins(6, 31, 6, 8)
    grid.setHorizontalSpacing(4)
    grid.setVerticalSpacing(32)
    first = fluentqt.ComboBox(panel)
    second = fluentqt.ComboBox(panel)
    first.setObjectName("spatialCompareA")
    second.setObjectName("spatialCompareB")
    first.setAccessibleName("First sensor A")
    second.setAccessibleName("Second sensor B")
    difference = fluentqt.Label("", panel)
    difference.setObjectName("spatialDifference")
    difference.setAlignment(Qt.AlignCenter)
    readings = [48, 82, 51, 39, 45, 52, 89, 40, 50, 85, 47, 43]

    def pick_tile(index):
        (first if board.pick_first else second).setCurrentIndex(index)
        board.pick_first = not board.pick_first

    for i, value in enumerate(readings):
        name = f"T{i + 1:02d}"
        reading = f"{name} · {value} °C"
        first.addItem("A · " + reading)
        second.addItem("B · " + reading)
        tile = fluentqt.Button(name, board)
        tile.setAccessibleName(reading)
        tile.setFixedSize(48, 32)
        board.tiles.append(tile)
        grid.addWidget(tile, i // 4, i % 4, Qt.AlignCenter)
        tile.clicked.connect(lambda checked=False, index=i: pick_tile(index))
    item = view.addOwnedWidget(board)
    choices = fluentqt.FlexLayout()
    choices.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
    choices.setRowGap(6)
    choices.setColumnGap(8)
    add_flex(choices, first, 1, 160)
    add_flex(choices, second, 1, 160)
    column.addLayout(choices)
    column.addWidget(difference)

    def choose(changing_first, index):
        if not 0 <= index < len(readings):
            return
        if changing_first:
            if board.second == index:
                board.second = board.first
            board.first = index
        else:
            if board.first == index:
                board.first = board.second
            board.second = index
        with QSignalBlocker(first), QSignalBlocker(second):
            first.setCurrentIndex(board.first)
            second.setCurrentIndex(board.second)
        delta = abs(readings[board.first] - readings[board.second])
        difference.setText(f"Temperature difference · {delta} °C")
        for i, tile in enumerate(board.tiles):
            selected = i in (board.first, board.second)
            tile.setFluentStyle(fluentqt.Button.Accent if selected else fluentqt.Button.Subtle)
        board.update()

    first.currentIndexChanged.connect(lambda i: choose(True, i))
    second.currentIndexChanged.connect(lambda i: choose(False, i))
    choose(True, board.first)
    rotation = QHBoxLayout()
    yaw = fluentqt.Slider(panel)
    yaw.setObjectName("spatialCompareYaw")
    yaw.setAccessibleName("Sensor board rotation in degrees")
    yaw.setRange(-50, 50)
    rotation.addWidget(fluentqt.Label("Yaw", panel))
    rotation.addWidget(yaw, 1)
    column.addLayout(rotation)
    yaw.valueChanged.connect(lambda degrees: item.setRotation(QVector3D(6, degrees, 0)))
    yaw.setValue(-22)
    view.spatialEnabledChanged.connect(yaw.setEnabled)
    yaw.setEnabled(view.isSpatialEnabled())
""")

_USAGE_BY_ID["spatial-view-compare"] = _source("""
    # Keep the sensor controls and connection together on one sheet.
    item = view.addOwnedWidget(board)
    yaw.valueChanged.connect(lambda degrees: item.setRotation(QVector3D(6, degrees, 0)))
""")

_SCRIPTS["spatial-view-patrol"] = _panel(268, camera=1200, attach=False) + _INSTRUMENT + _source("""
    from PySide6.QtGui import QAction, QKeySequence, QPolygonF

    class PatrolMap(SpatialInstrument):
        time_ms = 0

        def seek(self, ms):
            self.time_ms = ms
            self.update()

        def paintEvent(self, event):
            super().paintEvent(event)
            colors = fluentqt.widget_theme_tokens(self).colors
            area = QRectF(self.rect()).adjusted(30, 28, -30, -36)
            route = [QPointF(area.left() + x * area.width(), area.top() + y * area.height())
                     for x, y in ((0, 1), (0, 0), (.33, 0), (.33, 1), (.67, 1), (.67, 0), (1, 0))]

            def position(ms):
                leg = min(ms // 5000, 5)
                return route[leg] + (route[leg + 1] - route[leg]) * (ms / 5000 - leg)

            painter = QPainter(self)
            try:
                painter.setRenderHint(QPainter.Antialiasing)
                painter.setPen(QPen(colors["strokeStrong"], 2, Qt.DashLine))
                painter.drawPolyline(QPolygonF(route))
                painter.setPen(QPen(colors["accentDefault"], 4, Qt.SolidLine, Qt.RoundCap))
                tail = max(0, self.time_ms - 10000)
                while tail < self.time_ms:
                    end = min(self.time_ms, (tail // 5000 + 1) * 5000)
                    painter.drawLine(position(tail), position(end))
                    tail = end
                for index in (0, 2, 4, 6):
                    center = route[index]
                    painter.setPen(Qt.NoPen)
                    painter.setBrush(colors["systemCritical" if index == 4 else "textSecondary"])
                    painter.drawEllipse(center, 5, 5)
                    painter.setPen(colors["textPrimary"])
                    y = center.y() + (-24 if index % 4 else 7)
                    painter.drawText(QRectF(center.x() - 26, y, 52, 20), Qt.AlignCenter, "ABCD"[index // 2])
                painter.setPen(QPen(colors["bgLayer"], 2))
                painter.setBrush(colors["accentDefault"])
                painter.drawEllipse(position(self.time_ms), 8, 8)
            finally:
                painter.end()

    column.setSpacing(8)
    board = PatrolMap()
    board.setAccessibleName("Patrol route from A to D")
    item = view.addOwnedWidget(board)
    item.setRotation(QVector3D(18, -12, 0))
    overview = fluentqt.FlexLayout()
    overview.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
    overview.setAlignItems(fluentqt.FlexLayout.AlignItems.Center)
    overview.setColumnGap(12)
    events = fluentqt.Timeline(panel)
    events.setSelectionMode(fluentqt.SelectionMode.Single)
    events.setObjectName("patrolEvents")
    events.setAccessibleName("Patrol checkpoints")
    events.setBorderVisible(False)
    events.setBackgroundVisible(False)
    events.setMinimumHeight(244)
    add_flex(overview, view, 2, 380)
    add_flex(overview, events, 1, 180)
    column.addLayout(overview)
    reading = fluentqt.Label("", panel)
    reading.setObjectName("patrolReading")
    reading.setAlignment(Qt.AlignCenter)
    column.addWidget(reading)
    chart = fluentqt.Sparkline(panel)
    chart.setObjectName("patrolTrend")
    chart.setAccessibleName("Temperature by second")
    chart.setValueSuffix(" °C")
    chart.setFixedHeight(68)
    column.addWidget(chart)
    model = fluentqt.ChartModel(chart)
    samples = [38, 40, 42, 39, 38, 40, 45, 42, 47, 50, 55, 51, 49, 47, 52, 58, 60, 64, 75, 82,
               89, 83, 77, 71, 65, 61, 58, 52, 47, 44, 40]
    points = []
    for i, value in enumerate(samples):
        points.append(QPointF(i, value))
    model.setPoints(points)
    chart.setModel(model)
    replay = fluentqt.TimeScrubber(panel)
    replay.setObjectName("patrolReplay")
    replay.setDuration(30000)
    replay.setFrameStep(1000)
    column.addWidget(replay)
    stops = QStandardItemModel(events)
    names = ["A · Depart", "B · Inspect", "C · Heat alert", "D · Recovered"]
    for i, name in enumerate(names):
        entry = QStandardItem(name)
        entry.setEditable(False)
        entry.setData(str(i), Qt.UserRole)
        entry.setData(f"{i * 10} s", fluentqt.Timeline.DataRole.TimestampRole)
        stops.appendRow(entry)
        replay.setEventTime(str(i), i * 10000)
    events.setModel(stops)

    def locate(index):
        if index.isValid():
            key = index.data(Qt.UserRole)
            if not replay.seekToEvent(key):
                replay.setSelection(0, replay.duration())
                replay.seekToEvent(key)

    def select_sample(series, row, end):
        replay.setPlaying(False)
        target = row * 1000
        if not replay.selectionStart() <= target <= replay.selectionEnd():
            replay.setSelection(0, replay.duration())
        replay.setPosition(target)

    def sync_time(ms):
        board.seek(ms)
        second = ms // 1000
        if second == sync_time.previous:
            return
        row = second // 10
        role, status = fluentqt.Timeline.DataRole.StatusRole, fluentqt.Timeline.Status
        if row != sync_time.previous // 10:
            if sync_time.previous >= 0:
                stops.setData(stops.index(sync_time.previous // 10, 0), status.Neutral, role)
            index = stops.index(row, 0)
            stops.setData(index, status.Warning if row == 2 else status.Active, role)
            events.setCurrentIndex(index)
        sync_time.previous = second
        reading.setText(f"{names[row]}   ·   {samples[second]} °C")
        chart.setCurrentPoint(0, second)

    sync_time.previous = -1
    events.clicked.connect(locate)
    jump = QAction(events)
    jump.setShortcuts([QKeySequence(key) for key in (Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space)])
    jump.setShortcutContext(Qt.WidgetShortcut)
    events.addAction(jump)
    jump.triggered.connect(lambda: locate(events.currentIndex()))
    chart.rangeActivated.connect(select_sample)
    replay.positionChanged.connect(sync_time)
    replay.seekToEvent("2")
""")

_USAGE_BY_ID["spatial-view-patrol"] = _source("""
    # Drive the projected route and its temperature chart from one clock.
    def sync_time(ms):
        board.seek(ms)
        chart.setCurrentPoint(0, ms // 1000)

    replay.positionChanged.connect(sync_time)
""")

_SCRIPTS["spatial-item-pivot-door"] = _panel(360, camera=1300) + _source("""
    from math import atan2, degrees, hypot
    from PySide6.QtCore import QLineF
    from PySide6.QtGui import QMatrix4x4

    view.setZoom(0.92)
    view.setPointerTrackingEnabled(False)
    frame = fluentqt.Card()
    frame.setObjectName("spatialCabinetFrame")
    frame.setFixedSize(220, 260)
    frame_layout = QVBoxLayout(frame)
    frame_layout.setContentsMargins(18, 16, 18, 16)
    frame_layout.setSpacing(6)
    frame_title = fluentqt.Label("Cabinet Frame", frame)
    frame_title.setFluentTypography(fluentqt.FontRole.Subtitle)
    frame_layout.addWidget(frame_title)
    frame_layout.addWidget(fluentqt.Label("Bay A1 · 48V Rail OK", frame))
    frame_layout.addWidget(fluentqt.Label("Bay A2 · 24 C Nominal", frame))
    frame_layout.addStretch(1)
    frame_item = view.addOwnedWidget(frame)
    frame_item.setPosition(QVector3D(0, 0, -24))
    frame_item.setSurfaceIntensity(0.55)

    door = fluentqt.Card()
    door.setObjectName("spatialCabinetDoor")
    door.setFixedSize(220, 260)
    door_layout = QVBoxLayout(door)
    door_layout.setContentsMargins(18, 16, 18, 16)
    door_layout.setSpacing(6)
    door_title = fluentqt.Label("Access Door", door)
    door_title.setFluentTypography(fluentqt.FontRole.Subtitle)
    hinge_badge = fluentqt.Label("Left hinge", door)
    hinge_badge.setObjectName("spatialDoorHingeBadge")
    hinge_badge.setFluentTypography(fluentqt.FontRole.BodyStrong)
    angle_badge = fluentqt.Label("Yaw -32 deg · Pitch 0 deg", door)
    angle_badge.setObjectName("spatialDoorAngleLabel")
    angle_badge.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    door_layout.addWidget(door_title)
    door_layout.addWidget(hinge_badge)
    door_layout.addWidget(angle_badge)
    door_layout.addStretch(1)
    door_item = view.addOwnedWidget(door)
    door_item.setPivot(QPointF(0.0, 0.5))
    door_item.setPosition(QVector3D(-110, 0, 0))
    door_item.setRotation(QVector3D(0, -32, 0))
    door_item.setSurfaceIntensity(0.75)

    controls = fluentqt.Card(panel)
    controls.setObjectName("spatialDoorControlsCard")
    controls_layout = QVBoxLayout(controls)
    controls_layout.setContentsMargins(16, 14, 16, 14)
    controls_layout.setSpacing(10)
    hinge_row = QHBoxLayout()
    hinge_row.setSpacing(6)
    hinge_left = fluentqt.Button("Left", controls)
    hinge_left.setObjectName("spatialHingeLeft")
    hinge_right = fluentqt.Button("Right", controls)
    hinge_right.setObjectName("spatialHingeRight")
    hinge_top = fluentqt.Button("Top", controls)
    hinge_top.setObjectName("spatialHingeTop")
    hinge_bottom = fluentqt.Button("Bottom", controls)
    hinge_bottom.setObjectName("spatialHingeBottom")
    reset_door = fluentqt.Button("Close & align", controls)
    reset_door.setObjectName("spatialDoorReset")
    for btn in (hinge_left, hinge_right, hinge_top, hinge_bottom):
        hinge_row.addWidget(btn)
    hinge_row.addStretch(1)
    hinge_row.addWidget(reset_door)
    controls_layout.addLayout(hinge_row)

    sliders_row = QHBoxLayout()
    sliders_row.setSpacing(16)

    def make_angle_slider(name, label, minimum, maximum, initial):
        group = QVBoxLayout()
        group.setSpacing(4)
        text = fluentqt.Label(f"{label}: {initial} deg", controls)
        text.setObjectName(name + "Label")
        slider = fluentqt.Slider(controls)
        slider.setObjectName(name)
        slider.setAccessibleName(label)
        slider.setRange(minimum, maximum)
        slider.setValue(initial)
        slider.valueChanged.connect(lambda v: text.setText(f"{label}: {v} deg"))
        group.addWidget(text)
        group.addWidget(slider)
        sliders_row.addLayout(group, 1)
        return slider

    yaw_slider = make_angle_slider("spatialDoorYaw", "Yaw (Y)", -65, 65, -32)
    pitch_slider = make_angle_slider("spatialDoorPitch", "Pitch (X)", -55, 55, 0)
    controls_layout.addLayout(sliders_row)

    readout = fluentqt.Label(controls)
    readout.setObjectName("spatialPivotReadout")
    readout.setFluentTypography(fluentqt.FontRole.Caption)
    readout.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    readout.setWordWrap(True)
    controls_layout.addWidget(readout)
    column.addWidget(controls)

    hinge_buttons = (hinge_left, hinge_right, hinge_top, hinge_bottom)
    hinge_specs = (
        (QPointF(0.0, 0.5), "Left hinge"),
        (QPointF(1.0, 0.5), "Right hinge"),
        (QPointF(0.5, 0.0), "Top hinge"),
        (QPointF(0.5, 1.0), "Bottom hinge"),
    )

    def update_readout(drift_px):
        piv = door_item.pivot()
        pos = door_item.position()
        angle_badge.setText(f"Yaw {yaw_slider.value()} deg · Pitch {pitch_slider.value()} deg")
        readout.setText(
            f"Pivot ({piv.x():.2f}, {piv.y():.2f}) · "
            f"Pos ({pos.x():.1f}, {pos.y():.1f}, {pos.z():.1f}) · "
            f"Corner drift {drift_px:.2f} px"
        )

    def door_rotation():
        angles = door_item.rotation()
        matrix = QMatrix4x4()
        matrix.rotate(angles.z(), 0, 0, 1)
        matrix.rotate(angles.y(), 0, 1, 0)
        matrix.rotate(angles.x(), 1, 0, 0)
        return matrix

    def select_hinge(index):
        before = door_item.projectedPolygon()
        next_pivot, label = hinge_specs[index]
        old_pivot = door_item.pivot()
        if old_pivot != next_pivot:
            size = door_item.widget().size()
            delta = QVector3D(
                (next_pivot.x() - old_pivot.x()) * size.width(),
                (next_pivot.y() - old_pivot.y()) * size.height(),
                0.0,
            )
            linear = door_rotation()
            linear.scale(door_item.scale())
            door_item.setPosition(door_item.position() + linear.map(delta))
            door_item.setPivot(next_pivot)
        after = door_item.projectedPolygon()
        drift = (
            max(QLineF(before[i], after[i]).length() for i in range(4))
            if len(before) >= 4 and len(after) >= 4
            else 0.0
        )
        hinge_badge.setText(label)
        for i, btn in enumerate(hinge_buttons):
            btn.setFluentStyle(fluentqt.Button.Accent if i == index else fluentqt.Button.Standard)
        update_readout(drift)

    for i, btn in enumerate(hinge_buttons):
        btn.clicked.connect(lambda _checked=False, idx=i: select_hinge(idx))

    def connect_angle(slider, axis):
        previous = slider.value()

        def rotate(value):
            nonlocal previous
            vertical = door_item.pivot().y() == 0.5
            hinge_axis = QVector3D(0, 1, 0) if vertical else QVector3D(1, 0, 0)
            swing = 0 if axis == hinge_axis else (yaw_slider if vertical else pitch_slider).value()
            pose = door_rotation()
            # Apply tilt before swing so both slider positions can be retraced.
            pose.rotate(-swing, hinge_axis)
            pose.rotate(value - previous, axis)
            pose.rotate(swing, hinge_axis)
            previous = value
            a, b, c = (pose.row(i) for i in range(3))
            horizontal = hypot(a.x(), b.x())
            pole = horizontal < 1e-6
            x = atan2(-b.z(), b.y()) if pole else atan2(c.y(), c.z())
            y = atan2(-c.x(), horizontal)
            z = 0.0 if pole else atan2(b.x(), a.x())
            door_item.setRotation(QVector3D(degrees(x), degrees(y), degrees(z)))
            update_readout(0.0)

        slider.valueChanged.connect(rotate)

    connect_angle(yaw_slider, QVector3D(0, 1, 0))
    connect_angle(pitch_slider, QVector3D(1, 0, 0))

    def close_and_align():
        yaw_slider.setValue(0)
        pitch_slider.setValue(0)
        piv = door_item.pivot()
        size = door_item.widget().size()
        door_item.setRotation(QVector3D(0.0, 0.0, 0.0))
        door_item.setPosition(
            QVector3D((piv.x() - 0.5) * size.width(), (piv.y() - 0.5) * size.height(), 0.0)
        )
        update_readout(0.0)

    reset_door.clicked.connect(close_and_align)
    select_hinge(0)
""")
_USAGE_BY_ID["spatial-item-pivot-door"] = _source("""
    from PySide6.QtGui import QMatrix4x4, QVector3D

    def switch_hinge(item, next_pivot):
        old_pivot = item.pivot()
        size = item.widget().size()
        delta = QVector3D(
            (next_pivot.x() - old_pivot.x()) * size.width(),
            (next_pivot.y() - old_pivot.y()) * size.height(),
            0.0,
        )
        linear = QMatrix4x4()
        linear.rotate(item.rotation().z(), 0, 0, 1)
        linear.rotate(item.rotation().y(), 0, 1, 0)
        linear.rotate(item.rotation().x(), 1, 0, 0)
        linear.scale(item.scale())
        item.setPosition(item.position() + linear.map(delta))
        item.setPivot(next_pivot)
""")


def full_example_source(sample_id):
    """Standalone source for the Python page and the native teaching catalog."""
    return _format_display_source(_strip_gallery_parent(_IMPORTS + _SCRIPTS[sample_id]))


def _register(sample_id, body):
    route_id = "spatial-item" if sample_id.startswith("spatial-item") else "spatial-view"

    @native_samples(route_id, sample_id)
    def build(_sample_id, parent):
        source = _IMPORTS + body
        namespace = {"gallery_parent": parent, "__name__": __name__ + "." + sample_id}
        exec(compile(source, f"<{sample_id}>", "exec"), namespace)
        panel = namespace["panel"]
        panel._fluentqt_gallery_source_namespace = namespace
        panel._spatial_session = namespace["session"]
        panel._spatial_binding = (SpatialPreviewBinding(namespace["view"], namespace["session"])
                                  if namespace["spatial_attached"] else None)
        return _result(
            panel, source, "SpatialView", "SpatialItem", source_driven=True,
            display_source=_USAGE_BY_ID.get(sample_id, _USAGE),
        )


for _id, _body in _SCRIPTS.items():
    _register(_id, _body)
