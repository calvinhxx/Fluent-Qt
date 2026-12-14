"""Source-driven ports of the canonical Timeline and Stepper samples."""

from textwrap import dedent
from .native_samples import register_source_samples


def timeline_source(alignment):
    return dedent('''\
        import fluentqt
        from PySide6.QtCore import Qt
        from PySide6.QtGui import QStandardItemModel
        from PySide6.QtWidgets import QWidget, QVBoxLayout

        root = QWidget()
        layout = QVBoxLayout(root)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(12)
        layout.setAlignment(Qt.AlignmentFlag.AlignTop)
        timeline = fluentqt.Timeline(root)
        timeline.setProperty("fluentPreserveParentSurface", True)
        timeline.viewport().setProperty("fluentPreserveParentSurface", True)
        timeline.setObjectName("timelineExample")
        timeline.setAccessibleName("Timeline example")
        timeline.setMinimumWidth(240)
        timeline.setMinimumHeight(320)
        roles = fluentqt.Timeline.DataRole
        states = fluentqt.Timeline.Status
        model = QStandardItemModel(3, 1, root)
        detail = "Optional supporting content supplied by the application."
        for i in range(3):
            index = model.index(i, 0)
            model.setData(index, f"Node {i + 1}")
            model.setData(index, detail, roles.DescriptionRole)
            model.setData(index, f"Time label {i + 1}", roles.TimestampRole)
        model.setData(model.index(1, 0), states.Active, roles.StatusRole)
        timeline.setModel(model)
        change = fluentqt.Button("Change node state", root)
        change.setObjectName("timelineChangeState")
        def change_state():
            index = model.index(1, 0)
            active = index.data(roles.StatusRole) == states.Active
            state = states.Success if active else states.Active
            model.setData(index, state, roles.StatusRole)
        change.clicked.connect(change_state)
        layout.addWidget(timeline)
        layout.addWidget(change)
    ''') + f"timeline.setNodeAlignment(fluentqt.Timeline.NodeAlignment.{alignment})\n"


def stepper_source(orientation):
    return dedent('''\
        import fluentqt
        from PySide6.QtCore import Qt
        from PySide6.QtWidgets import QWidget, QVBoxLayout

        root = QWidget()
        layout = QVBoxLayout(root)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(12)
        layout.setAlignment(Qt.AlignmentFlag.AlignTop)
        stepper = fluentqt.Stepper(root)
        stepper.setObjectName("stepperExample")
        stepper.setAccessibleName("Stepper example")
        states = fluentqt.Stepper.State
        for i, (title, detail) in enumerate((
            ("Account", "Basic info"),
            ("Workspace", "Select tier"),
            ("Billing", "Payment method"),
            ("Review", "Confirm setup"),
        )):
            item = fluentqt.StepperItem(title, detail)
            if i == 0:
                item.state = states.Completed
            if i == 3:
                item.enabled = False
            stepper.addItem(item)
        stepper.setCurrentIndex(1)
        stepper.setMinimumWidth(240)
        stepper.stepRequested.connect(stepper.setCurrentIndex)
        status = fluentqt.Label("Current step: 2", root)
        status.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
        def update_status(index):
            status.setText(f"Current step: {index + 1}")
        stepper.currentIndexChanged.connect(update_status)
        toggle = fluentqt.Button("Toggle step 2 error", root)
        toggle.setObjectName("stepperToggleError")
        def toggle_error():
            error = stepper.itemAt(1).state == states.Error
            stepper.setItemState(1, states.Pending if error else states.Error)
        toggle.clicked.connect(toggle_error)
        layout.addWidget(stepper)
        layout.addWidget(status)
        layout.addWidget(toggle)
    ''') + (
        f"stepper.setOrientation(Qt.Orientation.{orientation})\n"
        f"stepper.setMinimumHeight({120 if orientation == 'Horizontal' else 280})\n"
    )


register_source_samples("timeline", ("Timeline", "TimeScrubber", "FlexLayout", "FlexItemOptions"), {
    "timeline-replay": ("root", dedent("""\
        from bisect import bisect_right
        import fluentqt
        from PySide6.QtCore import Qt
        from PySide6.QtGui import QAction, QKeySequence, QStandardItemModel, QStandardItem
        from PySide6.QtWidgets import QWidget

        root = QWidget(globals().get("gallery_parent"))
        layout = fluentqt.FlexLayout(root)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
        layout.setJustifyContent(fluentqt.FlexLayout.JustifyContent.Center)
        layout.setAlignItems(fluentqt.FlexLayout.AlignItems.Center)
        layout.setColumnGap(32)
        layout.setRowGap(8)
        timeline, replay = fluentqt.Timeline(root), fluentqt.TimeScrubber(root)
        timeline.setBackgroundVisible(False)
        timeline.setBorderVisible(False)
        timeline.setProperty("fluentPreserveParentSurface", True)
        timeline.viewport().setProperty("fluentPreserveParentSurface", True)
        timeline.setAccessibleName("Sensor events")
        timeline.setMinimumHeight(190)
        replay.setObjectName("timelineReplay")
        replay.setDuration(30000)
        replay.setFrameStep(100)
        for widget, grow, basis, limit in ((timeline, 1, 224, 248), (replay, 3, 304, 448)):
            widget.setMaximumWidth(limit)
            options = fluentqt.FlexItemOptions()
            options.flexGrow, options.flexBasis = grow, basis
            layout.addWidget(widget, options)
        model, times = QStandardItemModel(timeline), []
        events = [("capture-1/fan", "Fan slowdown", 8500),
                  ("capture-1/hot", "Temperature warning", 18000),
                  ("capture-1/ok", "Cooling restored", 26000)]
        role, node_state = fluentqt.Timeline.DataRole.StatusRole, fluentqt.Timeline.Status
        for key, label, time_ms in events:
            times.append(time_ms)
            item = QStandardItem(label)
            item.setData(key, Qt.ItemDataRole.UserRole)
            item.setData(node_state.Neutral, role)
            item.setData(f"{time_ms / 1000:g} s", fluentqt.Timeline.DataRole.TimestampRole)
            model.appendRow(item)
            replay.setEventTime(key, time_ms)
        timeline.setModel(model)
        def locate(index):
            event_id = index.data(Qt.ItemDataRole.UserRole) if index.isValid() else None
            if event_id and not replay.seekToEvent(event_id):
                replay.setSelection(0, replay.duration())
                replay.seekToEvent(event_id)

        def playback_handler():
            active = -1
            def update_event(ms):
                nonlocal active
                row = bisect_right(times, ms) - 1
                if row == active:
                    return
                if active >= 0:
                    model.setData(model.index(active, 0), node_state.Neutral, role)
                active = row
                if row >= 0:
                    model.setData(model.index(row, 0), node_state.Active, role)
                timeline.setCurrentIndex(model.index(row, 0))
            return update_event

        def move_focus(step):
            row = max(0, min(timeline.currentIndex().row() + step, model.rowCount() - 1))
            timeline.setCurrentIndex(model.index(row, 0))

        def bind(keys, callback):
            action = QAction(timeline)
            action.setShortcuts([QKeySequence(key) for key in keys])
            action.setShortcutContext(Qt.WidgetShortcut)
            action.triggered.connect(callback)
            timeline.addAction(action)
        timeline.clicked.connect(locate)
        bind([Qt.Key_Up], lambda: move_focus(-1))
        bind([Qt.Key_Down], lambda: move_focus(1))
        seek_keys = [Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space]
        bind(seek_keys, lambda: locate(timeline.currentIndex()))
        replay.positionChanged.connect(playback_handler())
        replay.seekToEvent("capture-1/hot")
    """)),
    "timeline-basic": ("root", timeline_source("Leading")),
    "timeline-alternate": ("root", timeline_source("Alternate")),
})
register_source_samples("stepper", ("Stepper", "StepperItem"), {
    "stepper-horizontal": ("root", stepper_source("Horizontal")),
    "stepper-vertical": ("root", stepper_source("Vertical")),
})
