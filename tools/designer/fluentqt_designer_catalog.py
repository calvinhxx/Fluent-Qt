"""Shared Designer metadata. Importing this module does not load Qt."""
import json
from pathlib import Path
from xml.etree import ElementTree as ET

DIRECTORY = Path(__file__).resolve().parent
WIDGETS = json.loads((DIRECTORY / "widgets.json").read_text(encoding="utf-8"))


PAGE_METHODS = {"FluentField": "setEditor", "FluentSettingCard": "setActionWidget",
                "FluentExpander": "setContentWidget", "FluentScrollView": "setContentWidget"}

FLEX_PROPERTIES = {"direction": str, "wrap": str, "justifyContent": str, "alignItems": str,
                   "rowGap": int, "columnGap": int}

FORM_ENUM_PROPERTIES = {
    "FluentPromptComposer": ("submitBehavior",),
    "FluentHeatMapChart": ("coordinateMode", "colorScale"),
    "FluentSettingCard": ("appearance", "layoutMode"),
}

PROPERTY_TOOLTIPS = {
    "FluentTextEdit": {
        "autoResizeEnabled": (
            "By default, the editor adjusts its height to fit the text. "
            "Uncheck to let the parent layout set its height.\n"
            "默认按文本内容调整高度。要让编辑框随父布局拉伸，请取消勾选。"
        ),
    },
}


def form_data_property(entry):
    if entry["name"] == "FluentPromptComposer":
        return "formAttachments"
    if entry["name"] == "FluentThoughtChain":
        return "formSteps"
    if entry["name"] == "FluentHeatMapChart":
        return "formMatrix"
    if entry["name"] == "FluentDataGrid":
        return "formTable"
    if entry["group"] == "Charts":
        return "formSeries"
    if entry["name"] in {"FluentStepper", "FluentBreadcrumb", "FluentPivot", "FluentSelectorBar", "FluentListView"}:
        return "formItems"
    return None


def widget_xml(entry):
    name = entry["name"].removeprefix("Fluent")
    root = ET.Element("ui", language="c++")
    widget = ET.SubElement(root, "widget", {"class": entry["name"], "name": name[:1].lower() + name[1:]})
    rect = ET.SubElement(ET.SubElement(widget, "property", name="geometry"), "rect")
    for key, value in zip(("x", "y", "width", "height"), (0, 0, *entry["size"])):
        ET.SubElement(rect, key).text = str(value)
    if "property" in entry:
        prop = ET.SubElement(widget, "property", name=entry["property"])
        ET.SubElement(prop, "string").text = entry["value"]
    tooltips = PROPERTY_TOOLTIPS.get(entry["name"], {})
    add_page = {"FluentAccordion": "addFormSection", "FluentFlexLayout": "addFormWidget",
                "FluentSettingGroup": "addFormCard"}.get(entry["name"])
    if entry["name"] in PAGE_METHODS:
        add_page = "setFormPage"
    if add_page or tooltips:
        custom = ET.SubElement(ET.SubElement(root, "customwidgets"), "customwidget")
        ET.SubElement(custom, "class").text = entry["name"]
        if add_page:
            ET.SubElement(custom, "addpagemethod").text = add_page
        if tooltips:
            specs = ET.SubElement(custom, "propertyspecifications")
            for prop_name, text in tooltips.items():
                ET.SubElement(specs, "tooltip", name=prop_name).text = text
    return ET.tostring(root, encoding="us-ascii").decode("ascii")
