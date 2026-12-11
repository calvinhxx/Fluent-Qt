"""Run generated Python pages, then load the original .ui files in Qt Designer."""
import argparse
import json
import math
import os
from pathlib import Path
import runpy
import signal
import site
import subprocess
import sys
import tempfile

from PySide6.QtCore import QDate, QTime, Qt
from PySide6.QtGui import QColor
from PySide6.QtWidgets import QApplication, QCheckBox, QWidget
import fluentqt
from fluentqt import initialize_resources
from fluentqt.charts import HeatMapChart
from fluentqt.collections import DataGrid
from fluentqt.layout import Accordion
from fluentqt.date_time import DatePicker, DateTimeRangePicker, TimePicker
from fluentqt.textfields import DiffView, Label, MarkdownView, PromptComposer
from fluentqt.status_info import ThoughtChain
from fluentqt.foundation import accent_color, set_accent_color

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("directory", type=Path)
parser.add_argument("--designer-tools", type=Path, required=True)
args = parser.parse_args()
directory = args.directory.resolve()
names = sorted(json.loads((directory / "templates.json").read_text(encoding="utf-8")))
app = QApplication([])
initialize_resources()
sys.path.insert(0, str(args.designer_tools.resolve()))
from compile_ui import compile_form


def load_form(path, raw_uic=False):
    namespace = {}
    code = (subprocess.check_output([Path(sys.executable).with_name("pyside6-uic"), str(path)])
            if raw_uic else compile_form(path))
    exec(compile(code, str(path), "exec"), namespace)
    form = QWidget()
    namespace["Ui_StudioPage"]().setupUi(form)
    return form


def verify_prompt_input(widget):
    custom, empty, defaults = widget.findChildren(PromptComposer)
    assert [(a.id, a.label, a.badgeText, a.detail) for a in custom.attachments()] == [
        ("att_1", "plan.md", "MD", "Draft <&>"), ("att_3", "settings.py", "Code", ""),
    ]
    assert custom.modeOptions() == ["Local", "Review"]
    assert custom.submitBehavior() == PromptComposer.SubmitBehavior.CtrlEnterSubmits
    assert empty.attachmentCount() == 0 and empty.modeOptions() == []
    assert [a.label for a in defaults.attachments()] == ["PromptComposer.cpp", "ThemeColors.h"]
    assert defaults.modeOptions() == ["Gemini 2.5 Pro", "Claude 3.7", "Local Qwen"]


def verify_markdown_steps(widget):
    assert widget.findChild(MarkdownView).markdown() == "## Release notes\n\nReady."
    progress, empty = widget.findChildren(ThoughtChain)
    assert (progress.title(), progress.isCompact(), empty.title(), empty.stepCount()) == ("Progress", True, "Empty", 0)
    assert [(s.id, s.title, s.status, s.durationMs, s.badgeText) for s in progress.steps()] == [
        ("step_1", "Read", ThoughtChain.StepStatus.Completed, 120, "Input"),
        ("step_2", "Check", ThoughtChain.StepStatus.Running, 250, "Test"),
    ]


def verify_zoned_range(widget):
    picker = widget.findChild(DateTimeRangePicker)
    assert picker.startDateTime().toString(Qt.DateFormat.ISODate) == "2031-03-14T22:10:00+05:30"
    assert picker.endDateTime().toString(Qt.DateFormat.ISODate) == "2031-03-15T10:20:00Z"


def verify_heat_map(widget):
    chart = widget.findChild(HeatMapChart)
    assert chart is not None
    assert chart.coordinateMode() == HeatMapChart.CoordinateMode.Cartesian
    assert chart.colorScale() == HeatMapChart.ColorScale.Viridis
    assert chart.isCellValuesVisible() and not chart.isColorBarVisible()
    model = chart.model()
    assert model is not None and (model.rowCount(), model.columnCount()) == (2, 3)
    assert math.isnan(model.valueAt(1, 1)) and model.valueAt(0, 2) == 24.0


def verify_checkboxes(widget):
    boxes = widget.findChildren(QCheckBox)
    assert [box.checkState() for box in boxes] == [
        Qt.CheckState.Checked, Qt.CheckState.Checked, Qt.CheckState.PartiallyChecked,
    ]
    assert boxes[-1].isTristate()


def verify_diff_text(widget):
    view = widget.findChild(DiffView)
    assert view.isUnified()
    assert view.originalText() == "\ralpha\r\nbeta\rgamma\n"
    assert view.modifiedText() == "alpha\r\n雪<&>\r\rgamma\r"


def flex_geometry(widget, width):
    widget.resize(width, 170)
    layout = widget.layout()
    layout.setGeometry(widget.rect())
    return [layout.itemAt(i).geometry().getRect() for i in range(layout.count())]


def verify_flex_export(form, page):
    container = form.findChild(QWidget, "root")
    assert container and container.metaObject().className() == "FluentFlexLayout"
    for width in (550, 210):
        first, second = flex_geometry(page, width)
        assert flex_geometry(container, width) == [first, second], (width, first, second)
        if width == 550:
            assert first[0] > second[0] and first[1] == second[1]
        else:
            assert first[1] + first[3] + 13 <= second[1]


host = QWidget()
host.show()
host_accent = QColor("#AA3366")
set_accent_color(host_accent)
for name in names:
    form = load_form(directory / (name + ".ui"))
    page = runpy.run_path(str(directory / (name + ".py")))["create_studio_page"](host)
    page.show()
    app.processEvents()
    assert page.isVisible() and accent_color() == host_accent, name
    if name == "device-monitor":
        for widget in (form, page):
            model = widget.findChild(DataGrid).model()
            assert model is not None and (model.rowCount(), model.columnCount()) == (4, 4), name
            assert model.index(0, 0).data() == "plc-edge-01", name
    if name == "accordion-pickers":
        for widget in (form, page):
            sections = widget.findChild(Accordion)
            assert sections.count() == 2
            assert [sections.itemAt(i).headerText() for i in range(2)] == ["Release Notes", "Details"]
            assert sections.itemAt(0).findChild(Label).text() == "Release Notes"
            empty_date, chosen_date = widget.findChildren(DatePicker)
            empty_time, chosen_time = widget.findChildren(TimePicker)
            assert not empty_date.selectedDate().isValid() and chosen_date.selectedDate() == QDate(2031, 3, 14)
            assert not empty_time.selectedTime().isValid() and chosen_time.selectedTime() == QTime(16, 12)
    if name == "batch-checks":
        for widget in (form, page):
            verify_checkboxes(widget)
    if name == "flex-wrap":
        verify_flex_export(form, page)
    if name == "prompt-input":
        for widget in (form, page):
            verify_prompt_input(widget)
    if name == "markdown-steps":
        for widget in (form, page):
            verify_markdown_steps(widget)
    if name == "diff-line-endings":
        for widget in (form, page):
            verify_diff_text(widget)
    if name == "zoned-range":
        for widget in (form, page):
            verify_zoned_range(widget)
    if name == "heat-map":
        for widget in (form, page):
            verify_heat_map(widget)
    if name == "heat-map-export-edges":
        for widget in (form, page):
            model = widget.findChild(HeatMapChart).model()
            assert [model.valueAt(0, col) for col in range(5)] == [1e20, -1e20, 5e-309, 2147483648, -2147483649]
    page.close()
    print("Python verified", name, flush=True)

inspector = Path(__file__).resolve().parent
tool = Path(sys.executable).with_name("pyside6-designer")
with tempfile.TemporaryDirectory(prefix="studio-designer-") as settings:
    saved = Path(settings)
    env = dict(os.environ, STUDIO_EXPORT_DIR=str(directory), XDG_CONFIG_HOME=settings,
               STUDIO_SAVED_FORMS=str(saved),
               PYTHONPATH=os.pathsep.join(map(str, [args.designer_tools.resolve(), inspector, Path(fluentqt.__file__).resolve().parents[1], *site.getsitepackages()])),
               PYSIDE_DESIGNER_PLUGINS=os.pathsep.join(map(str, [args.designer_tools.resolve(), inspector])))
    receipt = directory / "designer-verified.json"
    receipt.unlink(missing_ok=True)
    proc = subprocess.Popen([tool, "-style", "fusion", *(directory / (name + ".ui") for name in names)],
                            env=env, start_new_session=True)
    try:
        if proc.wait(timeout=60) != 0 or json.loads(receipt.read_text(encoding="utf-8")) != names:
            raise RuntimeError("Qt Designer did not verify all generated forms")
        if "batch-checks" in names:
            verify_checkboxes(load_form(saved / "batch-checks.ui"))
            print("Designer round-trip verified batch-checks", flush=True)
        if "zoned-range" in names:
            verify_zoned_range(load_form(saved / "zoned-range.ui"))
            print("Designer round-trip verified zoned-range", flush=True)
        if "prompt-input" in names:
            verify_prompt_input(load_form(saved / "prompt-input.ui", raw_uic=True))
            print("Designer round-trip verified prompt-input", flush=True)
        if "markdown-steps" in names:
            verify_markdown_steps(load_form(saved / "markdown-steps.ui", raw_uic=True))
            print("Designer round-trip verified markdown-steps", flush=True)
        if "diff-line-endings" in names:
            verify_diff_text(load_form(saved / "diff-line-endings.ui"))
            print("Designer round-trip verified diff-line-endings", flush=True)
        if "flex-wrap" in names:
            reference = runpy.run_path(str(directory / "flex-wrap.py"))["create_studio_page"]()
            verify_flex_export(load_form(saved / "flex-wrap.ui"), reference)
            print("Designer round-trip verified flex-wrap", flush=True)
        if "heat-map" in names:
            verify_heat_map(load_form(saved / "heat-map.ui"))
            verify_heat_map(load_form(saved / "heat-map.ui", raw_uic=True))
            print("Designer round-trip verified heat-map", flush=True)
    finally:
        if proc.poll() is None:
            if os.name == "nt":
                subprocess.run(["taskkill", "/pid", str(proc.pid), "/t", "/f"], check=False)
            else:
                os.killpg(proc.pid, signal.SIGTERM)
            proc.wait()
