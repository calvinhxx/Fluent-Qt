"""Inspect the exported forms inside the actual Designer form editor."""
import json
import os
from pathlib import Path
import traceback
from xml.etree import ElementTree as ET

from PySide6.QtCore import QDateTime, Qt, QTimer
from PySide6.QtDesigner import QDesignerFormWindowInterface
from PySide6.QtWidgets import QApplication, QWidget

from fluentqt_designer_catalog import WIDGETS

DIRECTORY = Path(os.environ["STUDIO_EXPORT_DIR"])
templates = json.loads((DIRECTORY / "templates.json").read_text(encoding="utf-8"))
classes = {w.get("surface", w["name"].removeprefix("Fluent")): w["name"] for w in WIDGETS}


def verify(form, root):
    page = form.mainContainer()
    saved = ET.fromstring(form.contents())
    serialized = {w.get("name"): w.get("class") for w in saved.iter("widget")}

    def inspect(node, widget):
        kind = node["type"]
        if kind in ("Grid", "VBox", "HBox", "AnchorBox"):
            expected = {"Grid": "QGridLayout", "AnchorBox": "QGridLayout",
                        "VBox": "QVBoxLayout", "HBox": "QHBoxLayout"}[kind]
            assert widget.layout().inherits(expected), (node["id"], expected)
        elif node["id"] != root["id"]:
            assert serialized.get(node["id"]) == classes[kind], (node["id"], serialized.get(node["id"]))
            assert widget.inherits(classes[kind]), (node["id"], widget.metaObject().className())
        if kind == "FlexLayout":
            assert widget.metaObject().className() == "FluentFlexLayout"
            assert widget.layout().count() == len(node["children"])
            for key in ("direction", "wrap", "justifyContent", "alignItems", "rowGap", "columnGap", "padding"):
                assert widget.property(key) == node["props"][key], (key, widget.property(key))
        for index, child in enumerate(node.get("children", [])):
            control = widget.findChild(QWidget, child["id"])
            assert control is not None, child["id"]
            if kind == "FlexLayout":
                assert widget.layout().itemAt(index).widget() == control
            if kind == "Accordion":
                section = widget.itemAt(index)
                if child["type"] == "Expander":
                    assert section == control
                else:
                    assert section.headerText() == child["props"]["text"] and section.isAncestorOf(control)
                assert section.objectName() in serialized
            if kind == "Field":
                assert widget.editor() == control, child["id"]
            if kind == "Expander":
                assert widget.contentWidget().isAncestorOf(control), child["id"]
            if kind == "Grid":
                assert widget.layout().getItemPosition(widget.layout().indexOf(control))[:2] == divmod(index, node["props"]["columns"])
            if child.get("props", {}).get("anchorPosition") == "Center":
                center = control.mapTo(widget, control.rect().center())
                assert (center - widget.rect().center()).manhattanLength() <= 4, (child["id"], center, widget.rect())
            inspect(child, control)
        props = node.get("props", {})
        if kind == "DiffView":
            assert widget.isUnified() == (props.get("viewMode") == "Unified")
            for key in ("originalText", "modifiedText"):
                if key in props:
                    assert getattr(widget, key)() == props[key], (node["id"], key)
        if kind == "DateTimeRangePicker":
            for prop, form_prop in (("startDateTime", "formStartDateTime"), ("endDateTime", "formEndDateTime")):
                expected = QDateTime.fromString(props.get(prop, ""), Qt.DateFormat.ISODate)
                if expected.isValid() and expected.timeSpec() != Qt.TimeSpec.LocalTime:
                    iso = expected.toString(Qt.DateFormat.ISODate)
                    assert getattr(widget, prop)().toString(Qt.DateFormat.ISODate) == iso
                    stored = saved.find(f'.//widget[@name="{node["id"]}"]/property[@name="{form_prop}"]/string')
                    assert stored is not None and stored.text == iso
        if kind == "DataGrid":
            data = props.get("modelData") or [[item] for item in props.get("items", ["Row 1", "Row 2"])]
            headers = props.get("headers", [])
            model = widget.model()
            assert model is not None and model.rowCount() == len(data), node["id"]
            assert model.columnCount() == max([len(headers), *(len(row) for row in data)]), node["id"]
            assert [model.headerData(i, Qt.Orientation.Horizontal) for i in range(len(headers))] == headers
            for i, row in enumerate(data):
                assert [model.index(i, j).data() for j in range(len(row))] == row, node["id"]
            assert saved.find(f'.//widget[@name="{node["id"]}"]/property[@name="formTable"]') is not None
        if kind in ("LineChart", "BarChart", "ListView"):
            assert widget.model() and widget.model().rowCount() == len(props.get("values", props.get("items"))), node["id"]
        if kind == "PromptComposer":
            stored = saved.find(f'.//widget[@name="{node["id"]}"]/property[@name="formAttachments"]/string')
            assert stored is not None, node["id"]
            records = json.loads(stored.text or "[]")
            assert [(a.id, a.label, a.badgeText, a.detail) for a in widget.attachments()] == [
                (r["id"], r["label"], r["badgeText"], r["detail"]) for r in records
            ], node["id"]
        if kind == "ThoughtChain":
            assert widget.stepCount() == len(props["items"]), node["id"]
            assert [s.title for s in widget.steps()] == [line.split("|")[0].strip() for line in props["items"]]
        if kind == "MarkdownView":
            assert widget.markdown() == props["markdown"], node["id"]
        if kind == "HeatMapChart":
            rows = [line for line in props.get("matrixRows", []) if str(line).strip()]
            model = widget.model()
            assert model is not None and model.rowCount() > 0 and model.columnCount() > 0, node["id"]
            if rows:
                assert model.rowCount() == len(rows), node["id"]
            assert saved.find(f'.//widget[@name="{node["id"]}"]/property[@name="formMatrix"]') is not None
            if "coordinateMode" in props:
                assert widget.coordinateMode() == getattr(type(widget.coordinateMode()), props["coordinateMode"]), node["id"]
            if "colorScale" in props:
                assert widget.colorScale() == getattr(type(widget.colorScale()), props["colorScale"]), node["id"]
        if kind in ("Breadcrumb", "Stepper"):
            assert widget.itemCount() == len(props["items"]), node["id"]
        if kind == "ComboBox":
            assert [widget.itemText(i) for i in range(widget.count())] == props["items"], node["id"]
            assert widget.currentIndex() == props["currentIndex"], node["id"]
        if kind == "Button" and "fluentStyle" in props:
            style = widget.fluentStyle()
            assert style == getattr(type(style), props["fluentStyle"]), (node["id"], style)
        if kind == "CheckBox":
            expected = props.get("checkState", "Checked" if props.get("checked") else "Unchecked")
            assert widget.checkState() == getattr(Qt.CheckState, expected), node["id"]
        if kind == "Expander":
            assert widget.isExpanded() == props["expanded"], node["id"]
        if kind in ("Slider", "RatingControl", "ProgressRing", "ProgressBar", "InfoBadge"):
            assert widget.value() == props["value"], node["id"]
    inspect(root, page.findChild(QWidget, root["id"]) if root["type"] == "FlexLayout" else page)


def inspect_forms():
    try:
        forms = {}
        for w in QApplication.allWidgets():
            f = QDesignerFormWindowInterface.findFormWindow(w)
            if f and f.mainContainer() and Path(f.fileName()).stem in templates:
                forms[Path(f.fileName()).stem] = f
        if forms.keys() != templates.keys():
            QTimer.singleShot(250, inspect_forms)
            return
        for name, form in sorted(forms.items()):
            form.core().formWindowManager().setActiveFormWindow(form)
            QApplication.processEvents()
            verify(form, templates[name])
            if name in ("zoned-range", "flex-wrap", "batch-checks", "diff-line-endings", "heat-map", "markdown-steps", "prompt-input"):
                (Path(os.environ["STUDIO_SAVED_FORMS"]) / (name + ".ui")).write_text(form.contents(), encoding="utf-8")
            captures = os.environ.get("STUDIO_DESIGNER_CAPTURES")
            if captures:
                target = Path(captures)
                target.mkdir(parents=True, exist_ok=True)
                assert form.mainContainer().grab().save(str(target / (name + ".png")))
            print("Designer verified", name, flush=True)
        (DIRECTORY / "designer-verified.json").write_text(json.dumps(sorted(forms)), encoding="utf-8")
        QApplication.exit(0)
    except BaseException:
        traceback.print_exc()
        QApplication.exit(1)


QTimer.singleShot(500, inspect_forms)
