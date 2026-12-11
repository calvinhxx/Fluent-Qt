"""Exercise actual form loading for every widget supplied by the installed bindings."""
import json
import os
from pathlib import Path
import sys
import unittest
from xml.etree import ElementTree as ET

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from PySide6.QtCore import QBuffer, QCoreApplication, QEvent, QIODevice, Qt
from PySide6.QtGui import QStandardItemModel
from PySide6.QtUiTools import QUiLoader
from PySide6.QtWidgets import QApplication, QDialogButtonBox, QWidget
import shiboken6
from fluentqt import initialize_resources
from fluentqt_designer_catalog import DIRECTORY, WIDGETS, widget_xml
from fluentqt_designer import available_widgets
from fluentqt_designer_forms import make_form_host, show_form_host


class DesignerForms(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])
        initialize_resources()
        cls.loader = QUiLoader(cls.app)
        cls.widgets = {entry["name"]: widget for entry, widget in available_widgets()}
        for widget in cls.widgets.values():
            cls.loader.registerCustomWidget(widget)

    def dispose(self, widget):
        widget.deleteLater()
        QCoreApplication.sendPostedEvents(None, QEvent.Type.DeferredDelete)
        self.assertFalse(shiboken6.isValid(widget))
        self.assertTrue(shiboken6.isValid(self.loader))
        self.assertIs(QApplication.instance(), self.app)

    def test_flex_form_reorders_children_without_duplicates(self):
        from fluentqt_designer import FluentFlexLayout
        host = FluentFlexLayout()
        first, second = QWidget(host), QWidget(host)
        host.addFormWidget(first)
        host.addFormWidget(second)
        for index, order in ((1, [second, first]), (0, [first, second])):
            host.insertFormWidget(index, first)
            self.assertEqual([host.layout().itemAt(i).widget() for i in range(host.layout().count())], order)

    def test_form_properties_round_trip_enum_values(self):
        flex = self.widgets["FluentFlexLayout"]()
        for key, value in (("direction", "RowReverse"), ("wrap", "Wrap"),
                           ("justifyContent", "SpaceBetween"), ("alignItems", "Center")):
            with self.subTest(key=key):
                self.assertTrue(flex.setProperty(key, value))
                self.assertEqual(flex.property(key), value)
        checkbox = self.widgets["FluentCheckBox"]()
        checkbox.setTristate(True)
        for value, state in enumerate((Qt.CheckState.Unchecked, Qt.CheckState.PartiallyChecked, Qt.CheckState.Checked)):
            self.assertTrue(checkbox.setProperty("formCheckState", value))
            self.assertEqual(checkbox.checkState(), state)
            self.assertEqual(checkbox.property("formCheckState"), value)

    def test_thought_chain_form_steps_round_trip_and_reject_unknown_status(self):
        chain = self.widgets["FluentThoughtChain"]()
        statuses = ("Pending", "Running", "Completed", "Warning", "Error", "Skipped")
        items = [dict(id=str(i), title=name, status=name, durationMs=i, badgeText="Test")
                 for i, name in enumerate(statuses)]
        data = json.dumps(items)
        self.assertTrue(chain.setProperty("formSteps", data))
        for status in ("Unknown", "name"):
            invalid = items + [dict(items[0], status=status)]
            self.assertTrue(chain.setProperty("formSteps", json.dumps(invalid)))
            self.assertEqual(chain.property("formSteps"), data)
            self.assertEqual([(s.id, s.title, s.status, s.durationMs, s.badgeText) for s in chain.steps()],
                             [(str(i), name, getattr(chain.StepStatus, name), i, "Test")
                              for i, name in enumerate(statuses)])
        self.assertTrue(chain.setProperty("formSteps", "[]"))
        self.assertEqual(chain.stepCount(), 0)
        self.dispose(chain)

    def test_prompt_mode_options_survive_form_edits(self):
        composer = self.widgets["FluentPromptComposer"]()
        modes = ['本地', 'Review "A" & B', 'Two\nlines']
        self.assertTrue(composer.setProperty("formModeOptions", json.dumps(modes + modes[:1])))
        self.assertEqual(composer.modeOptions(), modes)
        for invalid in ('{', '["other", null]'):
            self.assertTrue(composer.setProperty("formModeOptions", invalid))
            self.assertEqual(json.loads(composer.property("formModeOptions")), modes)
        composer.setModeOptions(["Updated"])
        self.assertEqual(json.loads(composer.property("formModeOptions")), ["Updated"])
        self.assertTrue(composer.setProperty("formModeOptions", "[]"))
        self.assertEqual(composer.modeOptions(), [])
        self.dispose(composer)

    def test_catalog_forms(self):
        for entry in WIDGETS:
            name = entry["name"]
            with self.subTest(name=name):
                if name not in self.widgets:
                    self.assertIn("extension", entry)
                    continue
                widget_type = self.widgets[name]
                root = ET.fromstring('<ui version="4.0"><class>Form</class><widget class="QWidget" name="Form"/></ui>')
                root.find("widget").append(ET.fromstring(widget_xml(entry)).find("widget"))
                stream = QBuffer()
                stream.setData(ET.tostring(root, encoding="utf-8"))
                self.assertTrue(stream.open(QIODevice.OpenModeFlag.ReadOnly))
                form = self.loader.load(stream)
                control = form.findChild(widget_type)
                self.assertIsNotNone(control)
                self.assertEqual(control.metaObject().className(), name)
                if "property" in entry:
                    self.assertEqual(control.property(entry["property"]), entry["value"])
                self.assertTrue((DIRECTORY / "icons" / (name + ".png")).is_file())
                self.dispose(form)

    def test_grid_sample_model_is_reused_and_leaves_application_data_alone(self):
        grid = self.widgets["FluentDataGrid"]()
        data = json.dumps({"headers": ["端口", "说明"], "rows": [["A", "a & b"], ["B"]]})
        grid.setProperty("formTable", data)
        sample = grid.model()
        self.assertEqual(sample.index(0, 1).data(), "a & b")
        external = QStandardItemModel(1, 1)
        grid.setModel(external)
        grid.setProperty("formTable", '{"rows":[1]}')
        self.assertIs(grid.model(), external)
        self.assertEqual(grid.property("formTable"), data)
        grid.setProperty("formTable", "")
        self.assertIs(grid.model(), sample)
        self.assertEqual(sample.rowCount(), 0)
        self.assertEqual(external.rowCount(), 1)
        self.dispose(grid)

    def test_heatmap_sample_model_is_reused_and_leaves_application_data_alone(self):
        import math
        from fluentqt.charts import HeatMapChart, HeatMapModel

        heatmap = self.widgets["FluentHeatMapChart"]()
        data = json.dumps([[12, None], [20, 42]])
        self.assertTrue(heatmap.setProperty("formMatrix", data))
        sample = heatmap.model()
        self.assertIsNotNone(sample)
        self.assertEqual((sample.rowCount(), sample.columnCount()), (2, 2))
        self.assertTrue(math.isnan(sample.valueAt(0, 1)))
        self.assertEqual(sample.valueAt(1, 1), 42.0)

        external = HeatMapModel()
        external.setMatrix([[99.0]])
        heatmap.setModel(external)
        for bad in ('[[1],[2,3]]', '[[true]]', '{invalid'):
            self.assertTrue(heatmap.setProperty("formMatrix", bad))
            self.assertIs(heatmap.model(), external)
            self.assertEqual(heatmap.property("formMatrix"), data)

        self.assertTrue(heatmap.setProperty("formMatrix", ""))
        self.assertIs(heatmap.model(), sample)
        self.assertEqual(sample.rowCount(), 0)
        self.assertEqual(external.rowCount(), 1)

        self.assertTrue(heatmap.setProperty("coordinateMode", "Cartesian"))
        self.assertEqual(heatmap.coordinateMode(), HeatMapChart.CoordinateMode.Cartesian)
        self.assertTrue(heatmap.setProperty("colorScale", "Viridis"))
        self.assertEqual(heatmap.colorScale(), HeatMapChart.ColorScale.Viridis)
        self.dispose(heatmap)

    def test_accordion_keeps_designer_pages_when_removed(self):
        from PySide6.QtWidgets import QLabel
        host = self.widgets["FluentAccordion"]()
        page = QLabel("Release notes")
        explicit = self.widgets["FluentExpander"]()
        host.addFormSection(explicit)
        host.insertFormSection(0, page)
        self.assertIs(host.formSectionPage(0), page)
        self.assertEqual(host.itemAt(0).headerText(), "Release notes")
        host.removeFormSection(0)
        self.assertIs(host.formSectionPage(0), explicit)
        self.assertTrue(shiboken6.isValid(page))
        self.assertEqual(host.count(), 1)
        self.dispose(host)
        self.dispose(page)

    def test_setting_card_and_group_keep_designer_widgets_when_removed(self):
        from fluentqt.layout import SettingCard

        card = self.widgets["FluentSettingCard"]()
        toggle = self.widgets["FluentToggleSwitch"]()
        card.setFormPage(toggle)
        self.assertIs(card.actionWidget(), toggle)
        self.assertTrue(card.setProperty("formAppearance", "Canvas"))
        self.assertEqual(card.appearance(), SettingCard.Appearance.Canvas)
        self.assertEqual(card.property("formAppearance"), "Canvas")
        self.assertTrue(card.setProperty("formLayoutMode", "Stacked"))
        self.assertEqual(card.property("formLayoutMode"), "Stacked")
        self.assertEqual(card.layoutMode(), SettingCard.LayoutMode.Stacked)
        self.assertTrue(card.isStacked())
        self.assertIs(card.takeActionWidget(), toggle)
        self.assertTrue(shiboken6.isValid(toggle))
        card.setFormPage(toggle)

        group = self.widgets["FluentSettingGroup"]()
        expander = self.widgets["FluentExpander"]()
        group.addFormCard(expander)
        group.insertFormCard(0, card)
        self.assertEqual(group.count(), 2)
        self.assertIs(group.formCardAt(0), card)
        self.assertIs(group.formCardAt(1), expander)
        group.removeFormCard(0)
        self.assertEqual(group.count(), 1)
        self.assertIs(group.formCardAt(0), expander)
        self.assertTrue(shiboken6.isValid(card))
        self.dispose(group)
        self.dispose(card)

    def test_overlay_anchors(self):
        for entry, widget_type in available_widgets():
            if "surface" not in entry:
                continue
            kind = entry["surface"]
            with self.subTest(kind=kind):
                owner = QWidget()
                owner.resize(580, 360)
                anchor = widget_type(owner)
                owner.show()
                self.app.processEvents()
                if entry["adapter"] == "Commands":
                    anchor.setActionTexts(["First", "Second"])
                else:
                    anchor.setSurfaceText("Edited in Designer")
                if entry["adapter"] == "TimedMessage":
                    anchor.setDuration(0)
                surface = anchor.surface()
                anchor.click()
                self.app.processEvents()
                self.assertTrue(surface.isVisible())
                self.assertIs(anchor.surface(), surface)
                if entry["adapter"] == "Commands":
                    def actions():
                        if kind == "CommandPalette":
                            return surface.commands()
                        if kind == "CommandBarFlyout":
                            return surface.primaryActions()
                        return surface.actions()
                    received = []
                    anchor.actionTriggered.connect(received.append)
                    actions()[0].trigger()
                    self.assertEqual(received, ["First"])
                    anchor.setActionTexts(["Replacement"])
                    self.assertEqual([action.text() for action in actions()], ["Replacement"])
                if kind == "Toast":
                    self.assertEqual(surface.message(), "Edited in Designer")
                    self.assertEqual(surface.duration(), 0)
                if kind == "ToolTip":
                    anchor.setSurfaceText("Updated tip")
                    self.assertEqual(surface.text(), "Updated tip")
                self.dispose(anchor)
                QCoreApplication.sendPostedEvents(None, QEvent.Type.DeferredDelete)
                self.assertFalse(shiboken6.isValid(surface))
                self.dispose(owner)

    def test_duration_changed(self):
        from fluentqt_designer import FluentSplashScreenButton, FluentToastButton

        for widget_type in (FluentSplashScreenButton, FluentToastButton):
            with self.subTest(widget=widget_type.__name__):
                anchor = widget_type()
                meta = anchor.metaObject()
                prop = meta.property(meta.indexOfProperty("duration"))
                self.assertEqual(bytes(prop.notifySignal().methodSignature()), b"durationChanged(int)")
                values = []
                anchor.durationChanged.connect(values.append)
                anchor.setProperty("duration", 700)
                anchor.surface()
                anchor.setDuration(700)
                anchor.setDuration(-1)
                anchor.setProperty("duration", 0)
                self.assertEqual(anchor.property("duration"), 0)
                self.assertEqual(values, [700, 0])
                self.dispose(anchor)

    def test_form_templates(self):
        from importlib.util import find_spec
        from fluentqt.dialogs_flyouts import ContentDialog, Dialog
        from fluentqt.windowing import Window
        hosts = {"Window": Window, "Dialog": Dialog, "ContentDialog": ContentDialog}
        if find_spec("fluentqt.spatial") is not None:
            from fluentqt.spatial import SpatialView
            hosts["SpatialItem"] = SpatialView
        for kind, host_type in hosts.items():
            with self.subTest(kind=kind):
                body = self.loader.load(str(DIRECTORY / "templates" / (kind + ".ui")))
                with self.assertRaises(ValueError):
                    make_form_host(body, body)
                host = make_form_host(body)
                self.assertIsInstance(host, host_type)
                show_form_host(host)
                self.app.processEvents()
                self.assertTrue(host.isVisible())
                if kind != "SpatialItem":
                    self.assertTrue(body.isVisibleTo(host))
                    self.assertTrue(host.isAncestorOf(body))
                if kind == "SpatialItem":
                    item, = host.items()
                    self.assertIs(item.widget(), body)
                    self.assertAlmostEqual(item.scale(), 0.9)
                    self.assertEqual(item.rotation().y(), 12)
                elif kind == "ContentDialog":
                    self.assertTrue(host.isOpen())
                    self.assertEqual(host.primaryButtonText(), "Apply")
                elif kind == "Dialog":
                    self.assertTrue(host.isOpen())
                    host.setAnimationEnabled(False)
                    box = body.findChild(QDialogButtonBox, "buttonBox")
                    box.button(QDialogButtonBox.StandardButton.Ok).click()
                    self.assertFalse(host.isOpen())
                host.close()
                self.dispose(host)

    def test_sample_connection(self):
        form = self.loader.load(str(DIRECTORY / "preview.ui"))
        name = form.findChild(QWidget, "projectName")
        self.assertTrue(name.text())
        choose = form.findChild(QWidget, "chooseName")
        choices = choose.surface().actions()
        choices[0].trigger()
        self.assertEqual(name.text(), choices[0].text())
        self.assertTrue(form.findChild(QWidget, "reopen").isChecked())
        form.findChild(QWidget, "clearName").click()
        self.assertEqual(name.text(), "")
        self.dispose(form)


if __name__ == "__main__":
    unittest.main()
