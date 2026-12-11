"""Generate the C++ form adapters and plugin registration for one SDK configuration."""
import argparse
from pathlib import Path
from xml.etree import ElementTree as ET

from fluentqt_designer_catalog import DIRECTORY, FLEX_PROPERTIES, FORM_ENUM_PROPERTIES, PAGE_METHODS, WIDGETS, form_data_property, widget_xml


def write(path, content):
    if not path.exists() or path.read_text(encoding="utf-8") != content:
        path.write_text(content, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("extensions", nargs="*")
    args = parser.parse_args()
    widgets = [w for w in WIDGETS if not w.get("extension") or w["extension"] in args.extensions]
    args.output.mkdir(parents=True, exist_ok=True)
    header = ["#pragma once", ""]
    header += ["#include " + path for path in sorted({w["header"] for w in widgets})]
    header.append('#include "DesignerSurfaces.h"')
    header.append('#include "DesignerFormData.h"')
    header.append('#include "DesignerForms.h"')
    entries = []
    root = ET.Element("RCC")
    resources = ET.SubElement(root, "qresource", prefix="/fluentqt/designer/icons")
    for widget in widgets:
        name, base = widget["name"], widget["cpp"]
        params = "QString(), parent" if widget.get("textConstructor") else "parent"
        if name == "FluentFlexLayout":
            base = "fluentqt_designer::FlexForm"
        if "adapter" in widget:
            base = "fluentqt_designer::" + widget["adapter"] + "Button"
            params = "fluentqt_designer::Surface::" + widget["surface"] + ", parent"
        header.extend(["", f"class {name} : public {base} {{", "    Q_OBJECT", "public:",
                       f"    explicit {name}(QWidget* parent = nullptr) : {base}({params}) {{}}"])
        if name == "FluentFlexLayout":
            for key, kind in FLEX_PROPERTIES.items():
                typ = "QString" if kind is str else "int"
                conversion = "toString" if kind is str else "toInt"
                setter = "set" + key[0].upper() + key[1:]
                header.extend([f"    Q_PROPERTY({typ} {key} READ {key} WRITE {setter})",
                               f'    {typ} {key}() const {{ return flexLayout()->property("{key}").{conversion}(); }}',
                               f'    void {setter}({typ} value) {{ flexLayout()->setProperty("{key}", value); }}'])
        if name == "FluentAccordion":
            header.append("    Q_INVOKABLE void addFormSection(QWidget* page) { fluentqt_designer::insertFormSection(this, count(), page); }")
        if name == "FluentSettingGroup":
            header.append("    Q_INVOKABLE void addFormCard(QWidget* page) { addCard(page, fluent::WidgetOwnership::Owned); }")
        if name == "FluentCheckBox":
            header.extend([
                "    Q_PROPERTY(int formCheckState READ formCheckState WRITE setFormCheckState)",
                "    int formCheckState() const { return int(checkState()); }",
                "    void setFormCheckState(int state) {",
                "        if (state >= Qt::Unchecked && state <= Qt::Checked) setCheckState(Qt::CheckState(state));",
                "    }",
            ])
        if name == "FluentPromptComposer":
            header.extend([
                "    Q_PROPERTY(QString formModeOptions READ formModeOptions WRITE setFormModeOptions)",
                "    QString formModeOptions() const { return QString::fromUtf8(QJsonDocument("
                "QJsonArray::fromStringList(modeOptions())).toJson(QJsonDocument::Compact)); }",
                "    void setFormModeOptions(const QString& data) { fluentqt_designer::setFormModeOptions(this, data); }",
            ])
        if name == "FluentDiffView":
            header.extend([
                "    Q_PROPERTY(bool formUnified READ isUnified WRITE setFormUnified)",
                "    void setFormUnified(bool value) { setViewMode(value ? ViewMode::Unified : ViewMode::SideBySide); }",
            ])
            for side in ("Original", "Modified"):
                prop = f"form{side}TextParts"
                header.extend([
                    f"    Q_PROPERTY(QStringList {prop} READ {prop} WRITE setForm{side}TextParts)",
                    f"    QStringList {prop}() const {{ return {side.lower()}Text().split(QLatin1Char('\\r')); }}",
                    f"    void setForm{side}TextParts(const QStringList& parts) {{ set{side}Text(parts.join(QLatin1Char('\\r'))); }}",
                ])
        if name == "FluentDateTimeRangePicker":
            for endpoint in ("Start", "End"):
                prop = f"{endpoint.lower()}DateTime"
                header.extend([
                    f"    Q_PROPERTY(QString form{endpoint}DateTime READ form{endpoint}DateTime WRITE setForm{endpoint}DateTime)",
                    f"    QString form{endpoint}DateTime() const {{ return {prop}().toString(Qt::ISODate); }}",
                    f"    void setForm{endpoint}DateTime(const QString& text) {{",
                    "        const auto value = QDateTime::fromString(text, Qt::ISODate);",
                    f"        if (text.isEmpty() || value.isValid()) set{endpoint}DateTime(value);",
                    "    }",
                ])
        if name in PAGE_METHODS:
            header.append(f"    Q_INVOKABLE void setFormPage(QWidget* page) {{ {PAGE_METHODS[name]}(page, fluent::WidgetOwnership::Owned); }}")
        for key in FORM_ENUM_PROPERTIES.get(name, ()):
            suffix = key[0].upper() + key[1:]
            header.extend([
                f"    Q_PROPERTY(QString form{suffix} READ form{suffix} WRITE setForm{suffix})",
                f'    QString form{suffix}() const {{ return property("{key}").toString(); }}',
                f'    void setForm{suffix}(const QString& value) {{ setProperty("{key}", value); }}',
            ])
        prop = form_data_property(widget)
        if prop in {"formTable", "formMatrix", "formSteps", "formAttachments"}:
            method = "set" + prop[0].upper() + prop[1:]
            header.extend([f"    Q_PROPERTY(QString {prop} READ {prop} WRITE {method})",
                           f"    QString {prop}() const {{ return m_formData; }}",
                           f"    void {method}(const QString& data) {{",
                           f"        if (fluentqt_designer::{method}(this, data)) m_formData = data;",
                           "    }", "private:", "    QString m_formData;"])
        elif prop:
            method = "set" + prop[0].upper() + prop[1:]
            apply = "setNavigationItems" if name in ("FluentStepper", "FluentSelectorBar", "FluentPivot") else method
            header.extend([f"    Q_PROPERTY(QStringList {prop} READ {prop} WRITE {method})",
                           f"    QStringList {prop}() const {{ return m_formData; }}",
                           f"    void {method}(const QStringList& values) {{",
                           f"        m_formData = values; fluentqt_designer::{apply}(this, values);",
                           "    }", "private:", "    QStringList m_formData;"])
        header.append("};")
        container = "true" if widget.get("container") else "false"
        entries.append(f'entry<{name}>(this, "FluentQt / {widget["group"]}", '
                       f'R"xml({widget_xml(widget)})xml", {container}),')
        icon = f"{name}.png"
        ET.SubElement(resources, "file", alias=icon).text = (DIRECTORY / "icons" / icon).as_posix()
    write(args.output / "fluentqt_designer.h", "\n".join(header) + "\n")
    write(args.output / "widget_entries.inc", "\n".join(entries) + "\n")
    write(args.output / "widget_icons.qrc", ET.tostring(root, encoding="unicode") + "\n")


if __name__ == "__main__":
    main()
