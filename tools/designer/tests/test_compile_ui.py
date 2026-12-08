from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from compile_ui import portable_string_lists, portable_uic_source


class FormCompilerTest(unittest.TestCase):
    def test_string_lists_preserve_translations_literals_and_unrelated_shifts(self):
        legacy = ('labels = (QStringList()\n    << tr("数量")\n    << "QStringList()")\n'
                  'empty = QStringList()\nshift = 2 << 3\n').encode("utf-8")
        result = portable_string_lists(legacy)
        self.assertEqual(result, ('labels = ([tr("数量"), "QStringList()"])\n'
                                  'empty = []\nshift = 2 << 3\n').encode("utf-8"))
        self.assertEqual(portable_string_lists(result), result)

    def test_designer_heat_map_enums_use_the_imported_widget_and_preserve_text(self):
        source = (b"from fluentqt_designer import FluentHeatMapChart as Chart\n"
                  b"label = 'fluent.charts.HeatMapChart.ColorScale.Viridis'\n"
                  b"heat.setColorScale(fluent.charts.HeatMapChart.ColorScale.Viridis)\n"
                  b"heat.setCoordinateMode(fluent.charts.HeatMapChart.CoordinateMode.Cartesian)\n")
        result = portable_uic_source(source)
        self.assertIn(b"setColorScale(Chart.ColorScale.Viridis)", result)
        self.assertIn(b"setCoordinateMode(Chart.CoordinateMode.Cartesian)", result)
        self.assertIn(b"label = 'fluent.charts.HeatMapChart.ColorScale.Viridis'", result)
        self.assertEqual(portable_uic_source(result), result)

    def test_designer_setting_card_enums_use_the_imported_widget_and_preserve_text(self):
        source = (b"from fluentqt_designer import FluentSettingCard as SettingCardWidget\n"
                  b"label = 'fluent.layout.SettingCard.LayoutMode.Stacked'\n"
                  b"card.setLayoutMode(fluent.layout.SettingCard.LayoutMode.Stacked)\n"
                  b"card.setAppearance(fluent.layout.Card.Appearance.Canvas)\n")
        result = portable_uic_source(source)
        self.assertIn(b"setLayoutMode(SettingCardWidget.LayoutMode.Stacked)", result)
        self.assertIn(b"setAppearance(SettingCardWidget.Appearance.Canvas)", result)
        self.assertIn(b"label = 'fluent.layout.SettingCard.LayoutMode.Stacked'", result)
        self.assertEqual(portable_uic_source(result), result)
