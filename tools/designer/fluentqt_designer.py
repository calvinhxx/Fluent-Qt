"""Form classes shared by generated Python, QUiLoader and Qt Designer."""
from importlib import import_module

from fluentqt_designer_catalog import FLEX_PROPERTIES, FORM_ENUM_PROPERTIES, PAGE_METHODS, WIDGETS, form_data_property

_ENTRIES = {entry["name"]: entry for entry in WIDGETS}


def __getattr__(name):
    entry = _ENTRIES.get(name)
    if entry is None:
        raise AttributeError(name)
    attributes = {"__module__": __name__}
    if name == "FluentFlexLayout":
        from fluentqt_designer_forms import FlexForm, flex_property
        base = FlexForm
        attributes.update({key: flex_property(key, kind) for key, kind in FLEX_PROPERTIES.items()})
    elif "adapter" in entry:
        from fluentqt_designer_surfaces import CommandsButton, MessageButton, TimedMessageButton
        base = {"Commands": CommandsButton, "Message": MessageButton, "TimedMessage": TimedMessageButton}[entry["adapter"]]
        attributes["_entry"] = entry
    else:
        base = getattr(import_module(entry["python"]), entry["cpp"].split("::")[-1])
    if entry.get("textConstructor"):
        def __init__(self, parent=None):
            base.__init__(self, "", parent)
        attributes["__init__"] = __init__
    if name == "FluentCheckBox":
        from PySide6.QtCore import Property, Qt

        states = (Qt.CheckState.Unchecked, Qt.CheckState.PartiallyChecked, Qt.CheckState.Checked)

        def set_form_check_state(self, state):
            if 0 <= state < len(states):
                self.setCheckState(states[state])

        attributes["formCheckState"] = Property(int, lambda self: states.index(self.checkState()), set_form_check_state)
    if name == "FluentDiffView":
        from PySide6.QtCore import Property

        def text_parts(getter, setter):
            return Property("QStringList", lambda self: getter(self).split("\r"),
                            lambda self, parts: setter(self, "\r".join(parts)))

        attributes["formOriginalTextParts"] = text_parts(base.originalText, base.setOriginalText)
        attributes["formModifiedTextParts"] = text_parts(base.modifiedText, base.setModifiedText)
        attributes["formUnified"] = Property(
            bool, lambda self: self.isUnified(),
            lambda self, value: self.setViewMode(base.ViewMode.Unified if value else base.ViewMode.SideBySide))
    if name == "FluentDateTimeRangePicker":
        from PySide6.QtCore import Property, QDateTime, Qt

        def iso_property(getter, setter):
            def write(self, text):
                value = QDateTime.fromString(text, Qt.DateFormat.ISODate)
                if not text or value.isValid():
                    setter(self, value)
            return Property(str, lambda self: getter(self).toString(Qt.DateFormat.ISODate), write)

        attributes["formStartDateTime"] = iso_property(base.startDateTime, base.setStartDateTime)
        attributes["formEndDateTime"] = iso_property(base.endDateTime, base.setEndDateTime)
    if name == "FluentAccordion":
        from PySide6.QtCore import Slot
        from PySide6.QtWidgets import QWidget
        from fluentqt.layout import Expander

        class WrappedPage(Expander):
            pass

        def insertFormSection(self, index, page):
            section = page
            if not isinstance(page, Expander):
                section = WrappedPage(self)
                section.setHeaderText(str(page.property("text") or page.objectName()))
                section.setOwnedContentWidget(page)
            self.insertOwnedItem(index, section)

        @Slot(QWidget)
        def addFormSection(self, page):
            self.insertFormSection(self.count(), page)

        def formSectionPage(self, index):
            section = self.itemAt(index)
            return section.contentWidget() if isinstance(section, WrappedPage) else section

        def removeFormSection(self, index):
            section = self.takeItem(index)
            if isinstance(section, WrappedPage):
                section.takeContentWidget()
                section.deleteLater()

        attributes.update(insertFormSection=insertFormSection, addFormSection=addFormSection,
                          formSectionPage=formSectionPage, removeFormSection=removeFormSection)
    if name == "FluentSettingGroup":
        from PySide6.QtCore import Slot
        from PySide6.QtWidgets import QWidget

        def insertFormCard(self, index, page):
            self.insertOwnedCard(index, page)

        @Slot(QWidget)
        def addFormCard(self, page):
            self.addOwnedCard(page)

        def formCardAt(self, index):
            return self.cardAt(index)

        def removeFormCard(self, index):
            self.takeCard(index)

        attributes.update(insertFormCard=insertFormCard, addFormCard=addFormCard,
                          formCardAt=formCardAt, removeFormCard=removeFormCard)
    if name in PAGE_METHODS:
        from PySide6.QtCore import Slot
        from PySide6.QtWidgets import QWidget

        @Slot(QWidget)
        def setFormPage(self, page):
            getattr(self, PAGE_METHODS[name].replace("set", "setOwned", 1))(page)
        attributes["setFormPage"] = setFormPage
    if name in FORM_ENUM_PROPERTIES:
        from PySide6.QtCore import Property
        from fluentqt._qt_widgets import enum_name

        def enum_property(key):
            return Property(str, lambda self: enum_name(getattr(self, key)()),
                            lambda self, text: self.setProperty(key, text))

        for key in FORM_ENUM_PROPERTIES[name]:
            attributes["form" + key[0].upper() + key[1:]] = enum_property(key)
    data_property = form_data_property(entry)
    if data_property == "formTable":
        import json
        from PySide6.QtCore import Property
        from PySide6.QtGui import QStandardItem, QStandardItemModel

        def set_table(self, data):
            try:
                table = json.loads(data) if data else {"headers": [], "rows": []}
            except ValueError:
                return
            if not isinstance(table, dict) or not isinstance(table.get("rows"), list):
                return
            headers, rows = table.get("headers"), table["rows"]
            if not all(isinstance(row, list) and all(isinstance(cell, str) for cell in row)
                       for row in (headers, *rows)):
                return
            if not hasattr(self, "_form_model"):
                self._form_model = QStandardItemModel(self)
            self._form_model.clear()
            self._form_model.setHorizontalHeaderLabels(headers)
            for row in rows:
                self._form_model.appendRow([QStandardItem(cell) for cell in row])
            self.setModel(self._form_model)
            self._form_table = data

        attributes[data_property] = Property(str, lambda self: getattr(self, "_form_table", ""), set_table)
    elif data_property == "formAttachments":
        import json
        from PySide6.QtCore import Property
        from fluentqt.textfields import PromptAttachment

        def set_mode_options(self, data):
            try:
                modes = json.loads(data) if data else []
            except ValueError:
                return
            if isinstance(modes, list) and all(isinstance(mode, str) for mode in modes):
                self.setModeOptions(modes)

        attributes["formModeOptions"] = Property(
            str, lambda self: json.dumps(self.modeOptions(), ensure_ascii=False, separators=(",", ":")), set_mode_options)

        def set_attachments(self, data):
            try:
                items = json.loads(data) if data else []
                if not isinstance(items, list):
                    return
                attachments = []
                for item in items:
                    fields = [item[key] for key in ("label", "badgeText", "detail", "id")]
                    if not all(isinstance(value, str) for value in fields):
                        return
                    attachments.append(PromptAttachment(*fields))
            except (KeyError, TypeError, ValueError):
                return
            self.setAttachments(attachments)
            self._form_attachments = data

        attributes[data_property] = Property(str, lambda self: getattr(self, "_form_attachments", ""), set_attachments)
    elif data_property == "formSteps":
        import json
        from PySide6.QtCore import Property
        from fluentqt.status_info import ThoughtChain, ThoughtStep

        def set_steps(self, data):
            try:
                items = json.loads(data) if data else []
                if not isinstance(items, list):
                    return
                steps = []
                for item in items:
                    if not all(isinstance(item[key], str) for key in ("id", "title", "badgeText", "status")):
                        return
                    duration = item["durationMs"]
                    if type(duration) is not int or not -1 <= duration <= 2147483647:
                        return
                    status = getattr(ThoughtChain.StepStatus, item["status"], None)
                    if not isinstance(status, ThoughtChain.StepStatus):
                        return
                    step = ThoughtStep(item["title"], status)
                    step.id = item["id"]
                    step.durationMs = duration
                    step.badgeText = item["badgeText"]
                    steps.append(step)
            except (KeyError, ValueError, TypeError):
                return
            self.setSteps(steps)
            self._form_steps = data

        attributes[data_property] = Property(str, lambda self: getattr(self, "_form_steps", ""), set_steps)
    elif data_property == "formMatrix":
        import json
        import math
        from PySide6.QtCore import Property
        from fluentqt.charts import HeatMapData, HeatMapModel

        def set_matrix(self, data):
            model = getattr(self, "_form_model", None)
            if not data:
                if model is None:
                    model = HeatMapModel(self)
                    self._form_model = model
                model.clear()
                self.setModel(model)
                self._form_matrix = ""
                return
            try:
                matrix = json.loads(data)
            except ValueError:
                return
            if not isinstance(matrix, list):
                return
            cols = 0
            flat = []
            for row in matrix:
                if not isinstance(row, list) or not row:
                    return
                if not cols:
                    cols = len(row)
                elif len(row) != cols:
                    return
                for cell in row:
                    if cell is None:
                        flat.append(float("nan"))
                    elif type(cell) in (int, float):
                        try:
                            number = float(cell)
                        except OverflowError:
                            return
                        if not math.isfinite(number):
                            return
                        flat.append(number)
                    else:
                        return
            snapshot = HeatMapData.fromValues(len(matrix), cols, flat)
            if not snapshot.isValid():
                return
            if model is None:
                model = HeatMapModel(self)
                self._form_model = model
            if not model.setDataSnapshot(snapshot):
                return
            self.setModel(model)
            self._form_matrix = data

        attributes[data_property] = Property(str, lambda self: getattr(self, "_form_matrix", ""), set_matrix)
    elif data_property:
        from PySide6.QtCore import QPointF, Property, QStringListModel

        def get_data(self):
            return getattr(self, "_form_data", [])
        def set_data(self, values):
            self._form_data = list(values)
            if data_property == "formSeries":
                from fluentqt.charts import ChartData, ChartModel
                if not hasattr(self, "_form_model"):
                    self._form_model = ChartModel(self)
                self._form_model.setName(values[0] if values else "")
                points = [QPointF(i, float(v)) for i, v in enumerate(values[1:], 1)]
                self._form_model.setDataSnapshot(ChartData.fromPoints(points))
                self.setModel(self._form_model)
            elif name == "FluentListView":
                if not hasattr(self, "_form_model"):
                    self._form_model = QStringListModel(self)
                self._form_model.setStringList(values)
                self.setModel(self._form_model)
            elif name == "FluentBreadcrumb":
                self.setItems(values)
            else:
                self.clearItems()
                for text in values:
                    self.addItem(text)
        attributes[data_property] = Property("QStringList", get_data, set_data)
    widget = type(name, (base,), attributes)
    globals()[name] = widget
    return widget


def available_widgets():
    """Skip only optional bindings absent from this installation."""
    for entry in WIDGETS:
        try:
            widget = globals().get(entry["name"]) or __getattr__(entry["name"])
        except ModuleNotFoundError as exc:
            if entry.get("extension") and exc.name == entry["python"]:
                continue
            raise
        yield entry, widget
