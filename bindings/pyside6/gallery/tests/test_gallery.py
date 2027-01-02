"""Exact native-parity tests for the standalone Python Gallery package."""

from __future__ import annotations

import ast
import io
from collections.abc import Callable
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory
import traceback
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import uuid

import fluentqt
from fluentqt.particles import ParticleBackdrop
from fluentqt._qt_compat import delete_qobject
from _test_font_environment import initialize_headless_test_fixed_font
import fluentqt_gallery.application_controller as application_controller_module
import fluentqt_gallery.settings as gallery_settings_module
import fluentqt_gallery.single_instance as single_instance_module
import fluentqt_gallery.window as gallery_window_module
import shiboken6

fluentqt.prepare_high_dpi_application()

from PySide6.QtCore import (
    QAbstractAnimation,
    QCoreApplication,
    QDate,
    QElapsedTimer,
    QEvent,
    QEventLoop,
    QMargins,
    QPoint,
    QPointF,
    QPropertyAnimation,
    QRect,
    QRectF,
    QSettings,
    QSize,
    Qt,
    QTimer,
    QUrl,
)
from PySide6.QtGui import (
    QAction,
    QColor,
    QCloseEvent,
    QFont,
    QFontDatabase,
    QHelpEvent,
    QIcon,
    QImage,
    QKeySequence,
    QMouseEvent,
    QPalette,
    QPainter,
    QPixmap,
)
from PySide6.QtTest import QSignalSpy, QTest
from PySide6.QtSvg import QSvgRenderer
from PySide6.QtWidgets import (
    QAbstractItemView,
    QApplication,
    QFrame,
    QGraphicsOpacityEffect,
    QHBoxLayout,
    QLabel,
    QMenu,
    QSizePolicy,
    QTextBrowser,
    QVBoxLayout,
    QWidget,
    QWidgetItem,
)

from fluentqt_gallery.app import (
    _prepare_qml_bridge_application,
    _normalize_snapshot_capture,
    _pending_gallery_network_requests,
    _reset_current_page_scroll,
    _snapshot_canvas_color,
    normalize_route,
    parse_args,
    runtime_catalog_errors,
    save_snapshot,
)
from fluentqt_gallery.application_controller import (
    CloseBehaviorPromptContent,
    GalleryApplicationController,
    keep_running_choice,
)
from fluentqt_gallery.catalog import CHART_TOOLS_AVAILABLE
from fluentqt_gallery.spatial_support import SPATIAL_AVAILABLE
from fluentqt_gallery.qmlbridge_support import QML_BRIDGE_AVAILABLE

from fluentqt_gallery.catalog import (
    CATEGORIES,
    CATEGORY_BY_ID,
    CONTRACT,
    ENTRIES,
    ENTRY_BY_ROUTE_ID,
    ROUTES,
    ROUTE_BY_ID,
    SAMPLE_BY_KEY,
    SUPPORT_TYPES,
    catalog_coverage_errors,
    entries_for_category,
)
from fluentqt_gallery.foundation_pages import (
    GalleryIconBrowser,
    TypographyRampCard,
    _catalog_glyphs_for_size,
    _icon_font,
    _load_icon_catalog,
    _theme_snapshot,
    _theme_tokens,
)
from fluentqt_gallery.identity import (
    APPLICATION_ID,
    APPLICATION_NAME,
    ORGANIZATION_NAME,
)
from fluentqt_gallery.interface_zoom import (
    DEFAULT_PERCENT,
    LEVELS,
    apply_interface_zoom,
    nearest_level,
    supports_interface_zoom,
    supports_live_interface_zoom,
    applied_zoom_percent,
    zoomed_in,
    zoomed_out,
)
from fluentqt_gallery.metrics import (
    TITLE_BAR_HEIGHT,
    drawer_title_bar_avoidance_margins,
)
from fluentqt_gallery.native_samples import (
    _CPP_ALIGNMENT_MIN_CALL_LENGTH,
    _CPP_DISPLAY_MEMBER_ALIASES,
    _DISPLAY_HARD_LINE_LENGTH,
    _DISPLAY_PREFERRED_LINE_LENGTH,
    _cpp_wrapped_call_names,
    _snake_case,
    ported_sample_keys,
)
from fluentqt_gallery.samples import build_sample
from fluentqt_gallery.visual import (
    GalleryCodeBlock,
    GalleryEntryCard,
    GalleryEntryGrid,
    GalleryHomeHero,
    GalleryPageSkeleton,
    GallerySplashScreen,
    _acrylic_noise_tile,
    _direct_icon_font,
    _direct_icon_glyph,
    _draw_pixmap_in_logical_rect,
    _gallery_artwork_pixmap,
    _gallery_artwork_renderer,
    _hero_link_pixmap,
    _image_alpha_bounds,
    _macos_dock_icon_pixmap,
    _qt_seeded_bytes,
    _single_shot,
    _tint_github_mark,
    app_icon,
    app_icon_pixmap,
    css_color,
    control_image_path,
    gallery_font_icon_pixmap,
    gallery_colors,
)
from fluentqt_gallery.update_checker import (
    UpdateResult,
    UpdateStatus,
    compare_versions,
)
from fluentqt_gallery.window import (
    GalleryWindow,
    _build_sample_card,
    _refresh_fluent_subtree,
    build_component_page,
    build_settings_page,
    gallery_window_editing_command_router,
)
from fluentqt_gallery.window_placement import (
    constrain_geometry,
    effective_minimum_size,
    recommended_initial_size,
    restored_geometry,
)
from fluentqt_gallery.settings import CloseBehavior, persistence_available
from fluentqt_gallery.single_instance import (
    GallerySingleInstance,
    StartResult,
    _scoped_instance_name,
)


MANIFEST_PATH = Path(__file__).resolve().parents[2] / "api-manifest.json"
SOURCE_PACKAGE_DIR = Path(__file__).resolve().parents[1] / "src/fluentqt_gallery"
RUNTIME_PACKAGE_DIR = Path(application_controller_module.__file__).resolve().parent
EXPECTED_SUPPORT_TYPES = frozenset(
    {
        "AnchorLayout",
        "AnchorSpec",
        "BindingHandle",
        "AnnotatedScrollBarLabel",
        "AddressBar",
        "BreadcrumbItem",
        "ChartData",
        "ChartModel",
        "ChartOption",
        "ChartValidationResult",
        "CornerRadius",
        "DataGridEditModel",
        "DiagnosticSession",
        "EditingCommandRouter",
        "FluentMenuItem",
        "FluentWidget",
        "FlexItemOptions",
        "FormController",
        "HeatMapData",
        "HeatMapModel",
        "HeatMapOption",
        "Icons",
        "IconSize",
        "MotionPolicy",
        "PivotItem",
        "PromptAttachment",
        "PropertyDefinition",
        "ScrollViewZoomAwareWidget",
        "SelectorBarItem",
        "SplitViewPaneOptions",
        "Spacing",
        "StackContentHost",
        "StateGroup",
        "StepperItem",
        "TabViewItem",
        "ThemeTokens",
        "ThoughtStep",
        "TimeScrubber",
        "Typography",
    }
)
SEMANTIC_ICON_CATALOG_PATTERN = re.compile(
    r"(?P<quote>['\"])(?:{0})(?P=quote)".format(
        "|".join(
            re.escape(value)
            for name, value in vars(fluentqt.Icons).items()
            if not name.startswith("_") and isinstance(value, str)
        )
    )
)
DISPLAY_PREVIEW_LAYOUT_METHODS = frozenset(
    {
        "addLayout",
        "addSpacing",
        "addStretch",
        "addWidget",
        "setAlignment",
        "setContentsMargins",
        "setSpacing",
        "setStretch",
    }
)
DISPLAY_PREVIEW_LAYOUT_TYPES = frozenset(
    {
        "QFormLayout",
        "QGridLayout",
        "QHBoxLayout",
        "QStackedLayout",
        "QVBoxLayout",
    }
)
CPP_PYTHON_MEMBER_EQUIVALENTS = frozenset(
    {
        "arg",
        "at",
        "backgroundVisible",
        "canExecute",
        "checkState",
        "contentHost",
        "count",
        "currentIndex",
        "dragExclusionRects",
        "height",
        "isAlwaysExpanded",
        "isChecked",
        "isEmpty",
        "isHidden",
        "isReadOnly",
        "isVisible",
        "itemAt",
        "itemCount",
        "labelPosition",
        "layout",
        "minimumWidth",
        "name",
        "pageCount",
        "progressText",
        "property",
        "scrollableHeight",
        "scrollableWidth",
        "size",
        "sizeHint",
        "tabAt",
        "tabCount",
        "text",
        "titleBar",
        "titleBarHeight",
        "toInt",
        "toMap",  # QVariantMap values arrive as native Python dictionaries.
        "toReal",  # QVariant qreal maps to a Python float.
        "toString",
        "toStringList",  # QVariant QStringList values are native Python lists.
        "value",
        "valueToKey",
        "width",
        "window",
    }
)


def _python_language_member_equivalents(module: ast.AST) -> set[str]:
    """Recognize real Python operations corresponding to Qt value methods.

    QString uses Python string operations, and QMap insertion uses dictionary
    assignment. Require the operation in the AST instead of exempting these
    C++ methods from parity checks or matching words in comments and strings.
    """
    equivalents = set()
    dictionaries = {
        ast.unparse(target)
        for node in ast.walk(module)
        if isinstance(node, ast.Assign) and isinstance(node.value, ast.Dict)
        for target in node.targets
    }
    lists = {
        ast.unparse(target)
        for node in ast.walk(module)
        if isinstance(node, ast.Assign) and isinstance(node.value, ast.List)
        for target in node.targets
    }
    for node in ast.walk(module):
        if (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)
                and node.func.attr == "pop" and not node.keywords):
            if not node.args and ast.unparse(node.func.value) not in dictionaries:
                equivalents.add("takeLast")
            elif (len(node.args) == 1 and isinstance(node.args[0], ast.Constant)
                    and node.args[0].value == 0 and ast.unparse(node.func.value) in lists):
                equivalents.add("removeFirst")
        if (isinstance(node, ast.Compare) and len(node.ops) == 1 and isinstance(node.ops[0], ast.Eq)
                and all(isinstance(value, ast.Call) and isinstance(value.func, ast.Attribute)
                        and value.func.attr == "casefold" and not value.args and not value.keywords
                        for value in (node.left, node.comparators[0]))):
            equivalents.add("compare")
        if (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)
                and node.func.attr == "items" and not node.args):
            equivalents.update({"cbegin", "cend", "key"})
        if isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute):
            if (node.func.attr == "encode" and node.args
                    and isinstance(node.args[0], ast.Constant) and node.args[0].value == "utf-8"):
                equivalents.add("toUtf8")
            if (node.func.attr == "read_text" and any(
                    kw.arg == "encoding" and isinstance(kw.value, ast.Constant) and kw.value.value == "utf-8"
                    for kw in node.keywords)):
                equivalents.add("readAll")
        if (isinstance(node, ast.Assign) and isinstance(node.value, ast.Constant)
                and node.value.value == ""):
            equivalents.add("clear")
        if isinstance(node, ast.Subscript):
            # A bounded slice starting at a marker in the same string is QString::mid.
            if (isinstance(node.slice, ast.Slice) and node.slice.step is None
                    and node.slice.upper is not None and isinstance(node.slice.lower, ast.Call)
                    and isinstance(node.slice.lower.func, ast.Attribute)
                    and node.slice.lower.func.attr == "index"
                    and ast.unparse(node.slice.lower.func.value) == ast.unparse(node.value)):
                equivalents.add("mid")
            # The inspector returns a dict of plain lists of rectangle dicts.
            if (isinstance(node.value, ast.Call) and isinstance(node.value.func, ast.Attribute)
                    and node.value.func.attr == "inspect_hit_regions" and node.value.args
                    and isinstance(node.slice, ast.Constant)):
                equivalents.add("toArray")
            if (isinstance(node.slice, ast.Slice) and node.slice.lower is None
                    and node.slice.upper is not None and node.slice.step is None):
                # A QStringList prefix uses mid(0, count), a QString prefix uses left(count).
                if (isinstance(node.value, ast.Call) and isinstance(node.value.func, ast.Attribute)
                        and node.value.func.attr == "segments" and not node.value.args and not node.value.keywords):
                    equivalents.add("mid")
                else:
                    equivalents.add("left")
            if (isinstance(node.value, ast.Call) and isinstance(node.value.func, ast.Attribute)
                    and node.value.func.attr == "split" and node.value.args):
                equivalents.add("section")
            if (isinstance(node.ctx, ast.Store)
                    and ast.unparse(node.value) in dictionaries
                    and not isinstance(node.slice, ast.Slice)):
                equivalents.add("insert")
            if isinstance(node.slice, ast.Constant) and node.slice.value == 0:
                equivalents.add("first")
            if (isinstance(node.slice, ast.UnaryOp) and isinstance(node.slice.op, ast.USub)
                    and isinstance(node.slice.operand, ast.Constant) and node.slice.operand.value == 1):
                equivalents.add("last")
        if (isinstance(node, ast.Call) and isinstance(node.func, ast.Name)
                and node.func.id == "QRect" and len(node.args) == 4
                and all(isinstance(arg, ast.Subscript) and isinstance(arg.slice, ast.Constant)
                        and arg.slice.value == key for arg, key in zip(node.args, ("x", "y", "width", "height")))):
            equivalents.add("toObject")
        if (
            isinstance(node, ast.Call)
            and isinstance(node.func, ast.Attribute)
            and node.func.attr in {"lower", "strip"}
            and not node.args
            and not node.keywords
        ):
            equivalents.add({"lower": "toLower", "strip": "trimmed"}[node.func.attr])
        elif (isinstance(node, ast.Call) and isinstance(node.func, ast.Name)
              and node.func.id == "float" and len(node.args) == 1):
            equivalents.add("toDouble")
        elif (isinstance(node, ast.Call) and isinstance(node.func, ast.Name)
              and node.func.id == "int" and len(node.args) == 1):
            equivalents.add("toLongLong")
        elif (isinstance(node, ast.Call) and isinstance(node.func, ast.Name)
              and node.func.id == "bool" and len(node.args) == 1):
            equivalents.add("toBool")
        elif (isinstance(node, ast.Call) and isinstance(node.func, ast.Name)
              and node.func.id == "QRectF" and len(node.args) == 1):
            equivalents.add("toRectF")
        elif (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)
              and node.func.attr == "endswith" and node.args):
            equivalents.add("endsWith")
        elif (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)
              and node.func.attr == "replace" and len(node.args) == 2
              and isinstance(node.args[1], ast.Constant) and node.args[1].value == ""):
            equivalents.add("remove")
        elif (isinstance(node, ast.BinOp) and isinstance(node.op, ast.Mult)
              and any(isinstance(value, ast.Constant) and isinstance(value.value, str)
                      for value in (node.left, node.right))):
            equivalents.add("repeated")
        elif isinstance(node, ast.Compare) and any(
            isinstance(operator, (ast.In, ast.NotIn)) for operator in node.ops
        ):
            equivalents.add("contains")
    return equivalents


FORBIDDEN_DISPLAY_HELPERS = frozenset(
    {
        "AnnotatedColorSectionsContent",
        "GALLERY_ACCENT_PALETTE",
        "PagerPicture",
        "add_labeled_widget",
        "color_section_labels",
        "gallery_glyph_pixmap",
        "gallery_initials_avatar",
        "make_body_label",
        "make_gradient_pane",
        "make_title_bar_content",
        "make_title_label",
        "make_window_content",
        "set_action_glyph",
    }
)
SELF_CONTAINED_DISPLAY_HELPERS = {
    ("list-view", "list-view-basic"): frozenset(
        {"make_initials_avatar"}
    ),
    ("list-view", "list-view-multi-select"): frozenset(
        {"make_glyph_pixmap"}
    ),
}

# PySide 6.2 can release the Python QApplication wrapper during long-running
# test methods unless the module keeps an explicit strong reference.
_TEST_APPLICATION: QApplication | None = None


def _contract_sample_keys() -> frozenset[tuple[str, str]]:
    return frozenset(
        (component["id"], sample["id"])
        for component in CONTRACT["components"]
        if (SPATIAL_AVAILABLE or component["category_id"] != "spatial")
        and (CHART_TOOLS_AVAILABLE or component["category_id"] != "chart-tools")
        and (QML_BRIDGE_AVAILABLE or component["category_id"] != "qml-bridge")
        for sample in component["samples"]
    )


def _take_top_level_widgets(
    namespace: dict[str, object],
) -> tuple[QWidget, ...]:
    top_level_widgets = {
        id(value): value
        for value in namespace.values()
        if (
            isinstance(value, QWidget)
            and shiboken6.isValid(value)
            and value.parent() is None
        )
    }
    for name, value in tuple(namespace.items()):
        if id(value) in top_level_widgets:
            namespace.pop(name, None)
    return tuple(top_level_widgets.values())


def _detach_sample_namespace(widget: QWidget) -> dict[str, object]:
    namespace = getattr(widget, "_fluentqt_gallery_source_namespace", None)
    if hasattr(widget, "_fluentqt_gallery_source_namespace"):
        del widget._fluentqt_gallery_source_namespace
    if not isinstance(namespace, dict):
        return {}
    for name, value in tuple(namespace.items()):
        if value is widget:
            namespace.pop(name, None)
    return namespace


def _qwait(delay_ms: int) -> None:
    loop = QEventLoop()
    QTimer.singleShot(max(0, int(delay_ms)), loop.quit)
    loop.exec()


def _wait_until(
    predicate: Callable[[], bool],
    timeout_ms: int = 2000,
) -> bool:
    timer = QElapsedTimer()
    timer.start()
    while timer.elapsed() < timeout_ms:
        if predicate():
            return True
        _qwait(min(20, timeout_ms - timer.elapsed()))
    return predicate()


class PythonGalleryTest(unittest.TestCase):
    def test_navigation_sample_mode_changes_keep_inline_background(self):
        self.addCleanup(fluentqt.set_motion_mode, fluentqt.current_motion_mode())
        fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
        for theme in (fluentqt.Theme.Light, fluentqt.Theme.Dark):
            for width in (740, 500):
                result = build_sample("navigation-view", "navigation-view-display-modes")
                root = result.widget
                root.setProperty("fluentThemeOverride", int(theme))
                _refresh_fluent_subtree(root)
                root.resize(width, 580)
                root.show()
                QApplication.processEvents()
                try:
                    nav = root.findChild(fluentqt.NavigationView)
                    self.assertIsNotNone(nav)
                    animation = next(a for a in nav.findChildren(QPropertyAnimation)
                                     if bytes(a.propertyName()) == b"layoutTransitionProgress")
                    buttons = {b.text(): b for b in root.findChildren(fluentqt.Button)}
                    for mode in ("Minimal", "Compact", "Left", "Compact", "Minimal", "Top", "Minimal"):
                        nav.setAnimationEnabled(False)
                        QApplication.processEvents()
                        nav.setAnimationEnabled(True)
                        buttons[mode].click()
                        animation.pause()
                        for progress in (0.1, 0.49, 0.5, 0.9, 1.0):
                            with self.subTest(theme=theme, width=width, mode=mode, progress=progress):
                                self.assertTrue(nav.setProperty("layoutTransitionProgress", progress))
                                for pane in (nav.headerChromeWidget(), nav.mainChromeWidget(), nav.footerChromeWidget()):
                                    self.assertFalse(pane.property("fluentNavPaneFloating"))
                finally:
                    root.close()
                    root.deleteLater()
                    QApplication.processEvents()

    def test_address_bar_sample_confirms_only_existing_folders(self):
        result = build_sample("breadcrumb", "breadcrumb-address-bar")
        field = result.widget
        self.addCleanup(field.deleteLater)
        bar = field.editor()
        self.assertIsInstance(bar, fluentqt.AddressBar)
        self.assertEqual(bar.address(), "Workspace/Documents/Reports")
        bar.segmentActivated.emit(1)
        self.assertEqual(bar.address(), "Workspace/Documents")
        bar.childActivated.emit(1, "Letters")
        self.assertEqual(bar.address(), "Workspace/Documents/Letters")
        bar.addressSubmitted.emit("Unknown")
        self.assertEqual(field.validationState(), fluentqt.Field.ValidationState.Error)
        self.assertEqual(bar.address(), "Workspace/Documents/Letters")
        bar.addressSubmitted.emit("Workspace/Pictures")
        self.assertEqual(field.validationState(), fluentqt.Field.ValidationState.None_)
        self.assertEqual(bar.childItems(1), ["Travel"])

    def test_navigation_sample_icons_follow_pane_width(self):
        self.addCleanup(fluentqt.set_motion_mode, fluentqt.current_motion_mode())
        fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
        root = build_sample("navigation-view", "navigation-view-display-modes").widget
        self.addCleanup(root.deleteLater)
        self.addCleanup(root.close)
        root.resize(740, 580)
        root.show()
        QApplication.processEvents()
        nav = root.findChild(fluentqt.NavigationView)
        animation = next(a for a in nav.findChildren(QPropertyAnimation)
                         if bytes(a.propertyName()) == b"layoutTransitionProgress")
        pane = nav.mainChromeWidget()
        home = pane.layout().itemAt(0).widget()
        buttons = {button.text(): button for button in root.findChildren(fluentqt.Button)}
        for mode in ("Compact", "Left"):
            nav.setAnimationEnabled(False)
            nav.setAnimationEnabled(True)
            buttons[mode].click()
            self.assertEqual(animation.state(), QPropertyAnimation.State.Running)
            animation.pause()
            for progress in (0.0, 0.25, 0.5, 0.75, 1.0):
                with self.subTest(mode=mode, progress=progress):
                    self.assertTrue(nav.setProperty("layoutTransitionProgress", progress))
                    pane.layout().activate()
                    # Exclude the selection gutter, label and rounded corners.
                    slot = QRect(6, 8, 24, 24)
                    self.assertTrue(slot.isValid())
                    image = home.grab(slot).toImage()
                    background = image.pixelColor(0, 0).lightness()
                    ink = [x for y in range(image.height()) for x in range(image.width())
                           if abs(image.pixelColor(x, y).lightness() - background) > 60]
                    self.assertTrue(ink)
                    center = home.x() + slot.x() + (min(ink) + max(ink) + 1) / (2 * image.devicePixelRatio())
                    self.assertAlmostEqual(center, 26.0, delta=2.0)

    def test_navigation_nested_menu_shares_selection(self):
        result = build_sample("navigation-view", "navigation-view-nested-menu")
        self.assertIn("flyout.showAt(library)", result.source)
        root = result.widget
        self.addCleanup(root.deleteLater)
        self.addCleanup(root.close)
        root.resize(600, 280)
        root.show()
        QApplication.processEvents()
        nav = root.findChild(fluentqt.NavigationView)
        nav.setAnimationEnabled(False)
        flyout = root.findChild(fluentqt.Flyout)
        flyout.setAnimationEnabled(False)
        toggle = next(b for b in root.findChildren(fluentqt.Button) if b.text() == "Collapse pane")
        rows = nav.mainChromeWidget().findChildren(fluentqt.Button)
        library = next(b for b in rows if b.accessibleName() == "Library")
        for title in ("Home", "Library"):
            row = next(b for b in rows if b.accessibleName() == title)
            self.assertEqual(row.findChild(fluentqt.Label).textColorRole(), fluentqt.Label.TextColorRole.Primary)
        inline = {b.text(): b for b in rows if b.isVisible()}
        library.click()
        self.assertFalse(inline["Documents"].isVisible())
        library.click()
        self.assertTrue(inline["Documents"].isVisible())
        inline["Documents"].click()
        self.assertEqual(nav.contentHost().currentIndex(), 1)
        toggle.click()
        self.assertFalse(nav.isPaneOpen())
        self.assertFalse(inline["Documents"].isVisible())
        library.click()
        self.assertTrue(flyout.isOpen())
        self.assertEqual(flyout.anchor(), library)
        popup = {b.text(): b for b in flyout.findChildren(fluentqt.Button)}
        self.assertEqual(popup["Documents"].fluentStyle(), fluentqt.Button.ButtonStyle.Accent)
        popup["Downloads"].click()
        self.assertFalse(flyout.isOpen())
        self.assertEqual(nav.contentHost().currentIndex(), 2)
        toggle.click()
        self.assertTrue(inline["Downloads"].isVisible())
        self.assertEqual(inline["Downloads"].fluentStyle(), fluentqt.Button.ButtonStyle.Accent)

    def test_icon_above_button_sample_matches_its_source(self):
        result = build_sample("button", "button-icon-above")
        try:
            self.assertIn("ButtonLayout.IconAbove", result.source)
            self.assertIn("Typography.Icons.Undo", result.source)
            self.assertIn("redo.setEnabled(False)", result.source)
            undo = result.widget.findChild(fluentqt.Button, "buttonIconAboveUndo")
            redo = result.widget.findChild(fluentqt.Button, "buttonIconAboveRedo")
            self.assertIsNotNone(undo)
            self.assertIsNotNone(redo)
            for button in (undo, redo):
                self.assertEqual(button.fluentLayout(), fluentqt.Button.ButtonLayout.IconAbove)
                self.assertGreater(button.sizeHint().height(), 32)
            self.assertTrue(undo.isEnabled())
            self.assertFalse(redo.isEnabled())
        finally:
            result.widget.close()
            result.widget.deleteLater()
            QApplication.processEvents()

    def test_icon_below_button_sample_matches_its_source(self):
        result = build_sample("button", "button-icon-below")
        try:
            self.assertIn("ButtonLayout.IconBelow", result.source)
            self.assertIn("Typography.Icons.Undo", result.source)
            self.assertIn("redo.setEnabled(False)", result.source)
            undo = result.widget.findChild(fluentqt.Button, "buttonIconBelowUndo")
            redo = result.widget.findChild(fluentqt.Button, "buttonIconBelowRedo")
            self.assertIsNotNone(undo)
            self.assertIsNotNone(redo)
            for button in (undo, redo):
                self.assertEqual(button.fluentLayout(), fluentqt.Button.ButtonLayout.IconBelow)
                self.assertGreater(button.sizeHint().height(), 32)
            self.assertTrue(undo.isEnabled())
            self.assertFalse(redo.isEnabled())
        finally:
            result.widget.close()
            result.widget.deleteLater()
            QApplication.processEvents()

    def test_diagnostic_log_forwarding_drains_before_window_teardown(self):
        import logging
        import threading
        from fluentqt_gallery.diagnostics import FeedbackButton, ensure_diagnostics
        root = QWidget()
        panel = FeedbackButton(root)
        capture = ensure_diagnostics(root).capture
        errors = []
        capture.handleError = lambda record: errors.append(record.name)
        started = threading.Event()
        record = logging.LogRecord("test.diagnostics", logging.WARNING, "", 0, "synthetic", (), None)
        def forward():
            started.set()
            for _ in range(1000):
                capture.emit(record)
        worker = threading.Thread(target=forward)
        worker.start()
        self.assertTrue(started.wait(2))
        delete_qobject(root)
        worker.join(2)
        self.assertFalse(worker.is_alive())
        self.assertFalse(capture.active)
        self.assertEqual(errors, [])
        QApplication.processEvents()

    def test_diagnostics_survive_feedback_button_recreation(self):
        import tempfile
        from fluentqt_gallery.diagnostics import FeedbackButton, ensure_diagnostics
        from PySide6.QtCore import QtMsgType
        root = QWidget()
        with tempfile.TemporaryDirectory() as directory:
            recorder = ensure_diagnostics(root, directory)
            panel = FeedbackButton(root)
            self.assertIs(ensure_diagnostics(panel), recorder)
            session = recorder.session
            session.recordMessage(QtMsgType.QtWarningMsg, "test", "before-opening-feedback")
            delete_qobject(panel)
            self.assertTrue(session.isRecording())
            panel = FeedbackButton(root)
            self.assertIs(ensure_diagnostics(root).session, session)
            self.assertIn("before-opening-feedback", json.dumps(recorder.report()))
            self.assertTrue(panel.isEnabled())
            delete_qobject(root)
            saved = list(Path(directory).glob("session-*.json"))
            self.assertEqual(len(saved), 1)
            self.assertIn("environment", json.loads(saved[0].read_text()))
            self.assertIn("before-opening-feedback", saved[0].read_text())

    def test_diagnostics_copies_zip_then_waits_for_tip_action(self):
        import tempfile
        import zipfile
        from unittest.mock import patch
        from PySide6.QtCore import QMimeData, QtMsgType, QUrlQuery
        from fluentqt_gallery.diagnostics import FeedbackButton, ensure_diagnostics
        clipboard = QApplication.clipboard()
        original = clipboard.mimeData()
        saved = {fmt: original.data(fmt) for fmt in original.formats()} if original else {}
        def restore_clipboard():
            # Destroy Python-owned MIME data before interpreter shutdown (offscreen QPA retains it).
            clipboard.clear()
            if saved:
                mime = QMimeData()
                for fmt, data in saved.items():
                    mime.setData(fmt, data)
                clipboard.setMimeData(mime)
        self.addCleanup(restore_clipboard)
        root = QWidget()
        with tempfile.TemporaryDirectory() as directory:
            recorder = ensure_diagnostics(root, directory)
            button = FeedbackButton(root)
            root.resize(800, 480)
            button.move(24, 420)
            root.show()
            recorder.session.recordMessage(QtMsgType.QtWarningMsg, "test", "synthetic-warning")
            crash = Path(directory) / "sample.ips"
            crash.write_text(json.dumps({"pid": recorder.identity["pid"], "procPath": recorder.identity["executable"]}))
            with patch("fluentqt_gallery.diagnostics.crash_report_directory", return_value=directory), \
                    patch("fluentqt_gallery.diagnostics.QDesktopServices.openUrl", return_value=True) as opened:
                button.click()
                button.click()  # Repeated input shares the in-flight report.
                self.assertTrue(_wait_until(lambda: not recorder.preparing, 5000))
                self.assertEqual(opened.call_count, 0)
                toast = root.findChild(QWidget, "galleryFeedbackTip")
                self.assertEqual(toast.title(), "Diagnostic ZIP ready")
                shortcut = QKeySequence(QKeySequence.StandardKey.Paste).toString(
                    QKeySequence.SequenceFormat.NativeText
                ) or "Ctrl+V"
                self.assertEqual(toast.message(), f"Press {shortcut} on GitHub to attach it.")
                self.assertEqual(toast.artifactName(), "fluentqt-report.zip")
                self.assertEqual(toast.artifactState(), "Copied to clipboard")
                self.assertTrue(bool(toast.content.artifact_size.text()))
                self.assertTrue(toast.isLightDismissEnabled())
                self.assertIs(toast.target(), button)
                self.assertTrue(toast.isOpen())
                self.assertFalse(toast.isTailVisible())
                self.assertEqual(toast.targetCardSize(), QSize(244, 140))
                self.assertTrue(_wait_until(lambda: toast.cardSize() == QSize(244, 140)))
                self.assertEqual(toast.content.status_badge.size(), QSize(24, 24))
                self.assertEqual(toast.content.artifact_card.height(), 40)
                self.assertEqual(toast.content.title_label.font().pixelSize(), 13)
                self.assertEqual(toast.content.title_label.font().weight(), QFont.DemiBold)
                self.assertEqual(toast.content.message_label.font().pixelSize(), 12)
                self.assertEqual(toast.content.action.font().pixelSize(), 12)
                self.assertEqual(toast.content.action.font().weight(), QFont.DemiBold)
                self.assertEqual(toast.content.action.height(), 24)
                self.assertEqual(toast.content.action.fluentStyle(), fluentqt.Button.Subtle)
                self.assertEqual(toast.content.action.fluentLayout(), fluentqt.Button.IconAfter)
                self.assertEqual(toast.content.action.text(), "Open GitHub issue")
                self.assertEqual(
                    toast.content.status_badge.mapTo(toast.content, QPoint()).x(),
                    toast.content.artifact_card.mapTo(toast.content, QPoint()).x(),
                )
                self.assertEqual(
                    toast.content.artifact_card.mapTo(toast.content, QPoint()).x(),
                    toast.content.message_label.mapTo(toast.content, QPoint()).x(),
                )
                self.assertEqual(
                    toast.content.action.mapTo(toast.content, QPoint()).x() + 8,
                    toast.content.message_label.mapTo(toast.content, QPoint()).x(),
                )
                toast.findChild(fluentqt.Button, "galleryFeedbackAction").click()
                self.assertEqual(opened.call_count, 1)
                url = opened.call_args.args[0]
                query = QUrlQuery(url)
                self.assertEqual(query.queryItemValue("template"), "bug_report.yml")
                self.assertIn(recorder.session_id, query.queryItemValue("evidence"))
                self.assertNotIn("synthetic-warning", url.toString())
            urls = QApplication.clipboard().mimeData().urls()
            self.assertEqual(len(urls), 1)
            with zipfile.ZipFile(urls[0].toLocalFile()) as archive:
                self.assertIsNone(archive.testzip())
                self.assertEqual(archive.read("crash-1.ips"), crash.read_bytes())
                captured = json.loads(archive.read("report.json"))
                self.assertIn("synthetic-warning", json.dumps(captured))
                self.assertNotIn("_local_process", captured)
                self.assertEqual(captured["crash_files_included"], 1)
            self.assertTrue(recorder.session.isRecording())
            delete_qobject(root)

    def test_diagnostics_clipboard_failure_keeps_a_local_retry(self):
        import tempfile
        from pathlib import Path
        from unittest.mock import patch
        from fluentqt_gallery.diagnostics import FeedbackButton, ensure_diagnostics
        root = QWidget()
        root.resize(500, 360)
        anchor = FeedbackButton(root)
        anchor.move(24, 300)
        root.show()
        with tempfile.TemporaryDirectory() as directory:
            recorder = ensure_diagnostics(root, directory)
            recorder.feedback_anchor = anchor
            recorder.feedback_visible = True
            archive = Path(directory) / "report.zip"
            archive.write_bytes(b"synthetic ZIP")
            with patch("fluentqt_gallery.diagnostics._native._clipboardWriteSucceeded", return_value=False), \
                    patch("fluentqt_gallery.diagnostics.QApplication.clipboard") as clipboard, \
                    patch("fluentqt_gallery.diagnostics.QDesktopServices.openUrl") as opened:
                recorder._feedback_ready(True, str(archive))
                tip = root.findChild(QWidget, "galleryFeedbackTip")
                self.assertEqual(tip.title(), "Couldn’t prepare report")
                self.assertIn("clipboard", tip.message())
                self.assertEqual(tip.content.action.text(), "Try again")
                self.assertEqual(tip.artifactName(), "")
                clipboard.return_value.setMimeData.assert_called_once()
                opened.assert_not_called()
                with patch.object(recorder, "report_problem") as retry:
                    tip.content.action.click()
                    self.assertTrue(_wait_until(lambda: retry.call_count == 1))
                    retry.assert_called_once_with(anchor)
            delete_qobject(root)

    def test_diagnostics_open_failure_keeps_a_retry_action(self):
        import tempfile
        from unittest.mock import patch
        from fluentqt_gallery.diagnostics import ensure_diagnostics, issue_url
        root = QWidget()
        root.resize(500, 360)
        root.show()
        with tempfile.TemporaryDirectory() as directory:
            recorder = ensure_diagnostics(root, directory)
            from fluentqt_gallery.diagnostics import FeedbackButton
            anchor = FeedbackButton(root)
            anchor.move(24, 300)
            anchor.show()
            recorder.feedback_anchor = anchor
            recorder.feedback_visible = True
            recorder.issue_target = issue_url(recorder.report())
            recorder._show_prepared()
            with patch("fluentqt_gallery.diagnostics.QDesktopServices.openUrl", return_value=False) as opened:
                root.findChild(QWidget, "galleryFeedbackTip").findChild(fluentqt.Button, "galleryFeedbackAction").click()
                self.assertTrue(_wait_until(lambda: any(t.isOpen() and t.title() == "Couldn’t open GitHub"
                    for t in root.findChildren(QWidget, "galleryFeedbackTip"))))
                self.assertEqual(opened.call_count, 1)
                retry = next(t for t in root.findChildren(QWidget, "galleryFeedbackTip") if t.isOpen())
                self.assertEqual(retry.artifactName(), "fluentqt-report.zip")
                self.assertEqual(retry.artifactState(), "Copied to clipboard")
                self.assertEqual(retry.content.action.text(), "Open GitHub issue")
                self.assertIs(retry.target(), anchor)
            delete_qobject(root)

    def test_diagnostics_tip_tracks_anchor_and_respects_motion(self):
        from fluentqt_gallery.diagnostics import _FeedbackTip, FeedbackButton
        original = fluentqt.current_motion_mode()
        root = QWidget()
        root.resize(800, 480)
        parent = QWidget(root)
        parent.setGeometry(10, 300, 150, 150)
        anchor = FeedbackButton(parent)
        anchor.move(20, 80)
        tip = _FeedbackTip(root)
        root.show()
        try:
            fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
            tip.configure("Preparing report ZIP…", "Packaging logs for clipboard…", True, False)
            tip.show_for(anchor)
            self.assertLess(tip.popupProgress(), 1.0)
            self.assertEqual(tip._progress_animation.duration(), 220)
            self.assertLess(tip.placementMargin(), 12)
            self.assertTrue(_wait_until(lambda: tip.popupProgress() >= 1.0))
            self.assertEqual(tip.placementMargin(), 12)
            self.assertEqual(tip.cardSize(), QSize(244, 66))
            self.assertEqual(tip.preferredPlacement(), tip.PreferredPlacement.Right)
            tip.configure("Diagnostic ZIP ready", "Press ⌘V on GitHub to attach it.", False, False)
            tip.set_artifact("fluentqt-report.zip", 233675, False)
            tip.set_action("Open GitHub issue", "ic_fluent_open_16_regular", lambda: None)
            self.assertEqual(tip.targetCardSize(), QSize(244, 140))
            self.assertTrue(_wait_until(lambda: tip.cardSize() == QSize(244, 140)))
            before = tip.x()
            parent.move(30, 300)
            self.assertTrue(_wait_until(lambda: tip.x() == before + 20))
            parent.move(640, 0)
            self.assertTrue(_wait_until(lambda: tip.preferredPlacement() == tip.PreferredPlacement.Left))
            parent.move(208, 360)
            self.assertTrue(_wait_until(lambda: tip.preferredPlacement() == tip.PreferredPlacement.TopRight))
            parent.move(10, 360)
            self.assertTrue(_wait_until(lambda: tip.preferredPlacement() == tip.PreferredPlacement.RightBottom))
            parent.move(620, -68)
            self.assertTrue(_wait_until(lambda: tip.preferredPlacement() == tip.PreferredPlacement.BottomRight))
            root.resize(320, 480)
            parent.move(130, 300)
            self.assertTrue(_wait_until(lambda: tip.preferredPlacement() == tip.PreferredPlacement.Top))
            self.assertTrue(root.rect().contains(QRect(tip.contentHost().mapTo(root, QPoint()), tip.cardSize())))
            anchor.hide()
            self.assertFalse(tip.isOpen())
            _qwait(300)
            anchor.show()
            for mode in (fluentqt.MotionMode.Reduced, fluentqt.MotionMode.Disabled):
                fluentqt.set_motion_mode(mode)
                tip.show_for(anchor)
                self.assertEqual(tip.placementMargin(), 12)
                self.assertTrue(_wait_until(lambda: tip.popupProgress() >= 1.0))
                tip.close()
                _qwait(100)
            tip.show_for(anchor)
            delete_qobject(anchor)
            self.assertFalse(tip.isOpen())
        finally:
            delete_qobject(root)
            fluentqt.set_motion_mode(original)

    def test_diagnostics_hidden_spinner_stays_stopped_after_motion_changes(self):
        from fluentqt_gallery.diagnostics import _FeedbackTip, FeedbackButton
        original = fluentqt.current_motion_mode()
        root = QWidget()
        root.resize(800, 480)
        anchor = FeedbackButton(root)
        anchor.move(24, 420)
        root.show()
        tip = _FeedbackTip(root)
        try:
            fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
            tip.configure("Preparing report ZIP…", "Packaging logs for clipboard…", True, False)
            self.assertEqual(tip._spin_animation.state(), QAbstractAnimation.Stopped)
            tip.show_for(anchor)
            self.assertEqual(tip._spin_animation.state(), QAbstractAnimation.Running)
            tip.close()
            for mode in (fluentqt.MotionMode.Reduced, fluentqt.MotionMode.Full):
                fluentqt.set_motion_mode(mode)
            self.assertEqual(tip._spin_animation.state(), QAbstractAnimation.Stopped)
            self.assertTrue(_wait_until(lambda: not tip.isVisible()))
            for mode in (fluentqt.MotionMode.Disabled, fluentqt.MotionMode.Full):
                fluentqt.set_motion_mode(mode)
            self.assertEqual(tip._spin_animation.state(), QAbstractAnimation.Stopped)
            self.assertEqual(tip.content.icon.rotation(), 0.0)
            tip.show_for(anchor)
            self.assertEqual(tip._spin_animation.state(), QAbstractAnimation.Running)
            tip.configure("Diagnostic ZIP ready", "Attach it on GitHub.", False, False)
            self.assertEqual(tip._spin_animation.state(), QAbstractAnimation.Stopped)
        finally:
            delete_qobject(root)
            fluentqt.set_motion_mode(original)

    def test_diagnostics_crash_matching_excludes_unrelated_files(self):
        import tempfile
        import time
        from contextlib import nullcontext
        from unittest.mock import patch
        from fluentqt_gallery.diagnostics import existing_crash_attachments
        with tempfile.TemporaryDirectory() as directory:
            now = int(time.time() * 1000)
            identity = {"pid": 123, "executable": "/test/Python", "started_ms": now - 10000, "checkpoint_ms": now}
            root = Path(directory)
            (root / "python.ips").write_text('{}\n{"pid":123,"procPath":"/test/Python"}')
            (root / "other.ips").write_text('{"pid":124,"procPath":"/test/Python"}')
            (root / "Python.123.dmp").write_bytes(b"synthetic dump")
            (root / "Python.124.dmp").write_bytes(b"unrelated dump")
            source = root / "link-source"
            source.mkdir()
            target = source / "private.ips"
            target.write_text('{"pid":123,"procPath":"/test/Python","linked-only":true}')
            link = root / "linked.ips"
            link_metadata = nullcontext()
            try:
                link.symlink_to(target)
            except OSError as error:
                if getattr(error, "winerror", None) != 1314:
                    raise
                # Ordinary Windows users lack symlink creation rights. Keep the
                # exclusion assertion with explicit metadata; WSL uses a real link.
                link.write_bytes(target.read_bytes())
                original_is_symlink = Path.is_symlink
                link_metadata = patch.object(Path, "is_symlink", lambda path: (
                    path == link or original_is_symlink(path)
                ))
            with link_metadata:
                files = existing_crash_attachments([identity], directory)
            self.assertEqual(len(files), 2)
            self.assertIn(b"synthetic dump", [bytes(data) for data in files.values()])
            self.assertFalse(any(b"linked-only" in bytes(data) for data in files.values()))
            self.assertEqual(existing_crash_attachments([], directory), {})
            identity["started_ms"], identity["checkpoint_ms"] = now - 1000000, now - 900000
            self.assertEqual(existing_crash_attachments([identity], directory), {})

    def test_caret_completion_handles_navigation_location_modifiers(self):
        result = build_sample("text-edit", "text-edit-caret-completion")
        root = result.widget
        self.addCleanup(root.deleteLater)
        root.resize(740, 400)
        root.show()
        root.activateWindow()
        editor = root.findChild(fluentqt.TextEdit, "caretCompletionEditor")
        results = root.findChild(fluentqt.ListView, "caretCompletionResults")
        editor.setFocus()
        self.assertTrue(_wait_until(lambda: bool(root.property("completionOpen"))))
        position, text = editor.textCursor().position(), editor.toPlainText()
        for modifiers in (Qt.KeyboardModifier.NoModifier, Qt.KeyboardModifier.KeypadModifier):
            results.setCurrentIndex(results.model().index(0, 0))
            for key, row in ((Qt.Key_Down, 1), (Qt.Key_Up, 0), (Qt.Key_Up, 1)):
                QTest.keyClick(editor.focusProxy(), key, modifiers)
                self.assertEqual(results.currentIndex().row(), row)
                self.assertEqual(editor.textCursor().position(), position)
                self.assertEqual(editor.toPlainText(), text)
                self.assertIs(QApplication.focusWidget(), editor.focusProxy())
        QTest.keyClick(editor.focusProxy(), Qt.Key_Enter, Qt.KeyboardModifier.KeypadModifier)
        self.assertTrue(editor.toPlainText().endswith("@Lin Yue "))
        QTest.keySequence(editor.focusProxy(), QKeySequence(QKeySequence.Undo))
        self.assertEqual(editor.toPlainText(), text)
        self.assertIs(QApplication.focusWidget(), editor.focusProxy())
        root.close()

    def test_component_samples_share_preview_and_source_chrome(self):
        scenes = (("tag-input", "tag-input-project-members"), ("transfer", "transfer-project-members"),
                  ("text-edit", "text-edit-caret-completion"), ("line-edit", "line-edit-trailing-content"),
                  ("auto-suggest-box", "auto-suggest-box-async"), ("combobox", "combobox-editable"))
        for route, sample_id in scenes:
            with self.subTest(sample=sample_id):
                card, result = _build_sample_card(ENTRY_BY_ROUTE_ID[route], SAMPLE_BY_KEY[(route, sample_id)], None)
                self.addCleanup(card.deleteLater)
                card.resize(900, card.sizeHint().height())
                card.show()
                QApplication.processEvents()
                preview, code = card._gallery_preview_surface, card._gallery_source_expander
                self.assertEqual(preview.appearance(), fluentqt.Card.Appearance.LayerAlt)
                self.assertEqual(code.appearance(), preview.appearance())
                self.assertTrue(preview.isBorderVisible())
                self.assertTrue(code.isBorderVisible())
                self.assertFalse(code._source_selector.isBackgroundVisible())
                self.assertEqual(preview.layout().contentsMargins(), QMargins(20, 20, 20, 20))
                code.setAnimationEnabled(False)
                for expanded in (False, True):
                    code.setExpanded(expanded)
                    QApplication.processEvents()
                    self.assertEqual(code.x(), preview.x())
                    self.assertEqual(code.width(), preview.width())
                    self.assertEqual(code.x() - card.contentsRect().left(), 20)
                    self.assertEqual(code.y() - preview.geometry().bottom() - 1, 12)
                card.close()

    def test_radio_selection_keeps_centered_preview_geometry_stable(self):
        from fluentqt_gallery.native_samples import build_native_sample
        for direction in (Qt.LeftToRight, Qt.RightToLeft):
            host = QWidget()
            layout = QVBoxLayout(host)
            result = build_native_sample("radio-button", "radio-button-group", host)
            group = result.widget
            group.setLayoutDirection(direction)
            layout.addWidget(group, 0, Qt.AlignCenter)
            host.resize(560, 360)
            host.show()
            QApplication.processEvents()
            radios = group.findChildren(fluentqt.RadioButton)
            self.assertEqual(len(radios), 3)
            def geometry():
                return [QRect(radio.mapTo(host, QPoint()), radio.size()) for radio in radios]
            initial, group_size = geometry(), group.size()
            try:
                for text in ("High", "Low", "Medium", "Medium", "High"):
                    next(radio for radio in radios if radio.text() == text).click()
                    QApplication.processEvents()
                    QCoreApplication.sendPostedEvents(None, QEvent.LayoutRequest)
                    layout.activate()
                    self.assertEqual(geometry(), initial, text)
                    self.assertEqual(group.size(), group_size)
                    self.assertEqual(sum(radio.isChecked() for radio in radios), 1)
            finally:
                host.close()
                delete_qobject(host)

    def _action_toasts(self, panel):
        # Managed factories return the native base of the public Toast facade.
        return [widget for widget in panel.window().findChildren(QWidget)
                if isinstance(widget, fluentqt.Toast)
                and widget.updateKey() == "gallery.action-feedback"]

    def test_action_toasts_preserve_inline_state_and_do_not_stack(self):
        for route, sample_id in (("chart-view", "chart-view-export"),
                                 ("property-panel", "property-panel-chart-workbench")):
            with self.subTest(sample=sample_id):
                result = build_sample(route, sample_id)
                panel = result.widget
                panel.resize(1000, 650)
                panel.show()
                QApplication.processEvents()
                chart = panel.findChild(fluentqt.ChartView)
                summary = panel.findChild(fluentqt.Label, "chartWorkbenchStatus")
                before = summary.text() if summary else None
                rows = panel.layout().count()
                chart.imageCopied.emit(True)
                toast = next(iter(self._action_toasts(panel)), None)
                self.assertIsNotNone(toast)
                self.assertEqual(toast.message(), "Image copied")
                self.assertEqual(toast.severity(), fluentqt.Toast.Success)
                self.assertEqual(toast.duration(), 2200)
                chart.dataCopied.emit(False)
                self.assertIs(next(iter(self._action_toasts(panel)), None), toast)
                self.assertEqual(len(self._action_toasts(panel)), 1)
                self.assertEqual(toast.severity(), fluentqt.Toast.Warning)
                self.assertEqual(toast.duration(), 4500)
                self.assertEqual(panel.layout().count(), rows)
                if summary:
                    self.assertEqual(summary.text(), before)
                self.assertIn("showOrUpdateToast", result.preview_source or result.source)
                delete_qobject(panel)

    def test_flip_view_long_album_syncs_position_and_slider(self):
        root = build_sample("flip-view", "flip-view-long-album").widget
        self.addCleanup(delete_qobject, root)
        album = root.findChild(fluentqt.FlipView)
        slider = root.findChild(fluentqt.Slider)
        self.assertEqual(album.pageCount(), 30)
        self.assertTrue(album.isDragToFlipEnabled())
        self.assertTrue(album.showPageIndicator())
        slider.setValue(30)
        self.assertEqual(album.currentIndex(), 29)
        album.setCurrentIndex(0)
        self.assertEqual(slider.value(), 1)

    def test_order_drafts_validate_hidden_rows_and_commit_only_on_apply(self):
        result = build_sample("data-grid", "data-grid-batch-edit")
        panel = result.widget
        self.addCleanup(delete_qobject, panel)
        grid = panel.findChild(fluentqt.DataGrid, "batchGrid")
        scope = panel.findChild(fluentqt.ComboBox, "batchScope")
        apply = panel.findChild(fluentqt.Button, "batchApply")
        paste = panel.findChild(fluentqt.Button, "batchPaste")
        drafts = panel.findChild(fluentqt.DataGridEditModel)
        source = drafts.sourceModel()
        paste.click()
        self.assertEqual(drafts.pendingCount(), 3)
        scope.setCurrentIndex(1)
        self.assertEqual(grid.model().rowCount(), 2)
        self.assertFalse(apply.isEnabled())
        panel.findChild(fluentqt.Button, "batchDiscard").click()
        self.assertEqual(source.index(1, 3).data(), "10")
        self.assertEqual(drafts.pendingCount(), 0)
        paste.click()
        scope.setCurrentIndex(1)
        panel.findChild(fluentqt.Button, "batchFindError").click()
        self.assertEqual(grid.currentIndex(), grid.model().index(1, 3))
        self.assertTrue(grid.model().setData(grid.currentIndex(), "11"))
        self.assertEqual(source.index(1, 3).data(), "10")
        self.assertTrue(apply.isEnabled())
        apply.click()
        self.assertEqual(source.index(1, 3).data(), "11")
        self.assertEqual(drafts.pendingCount(), 0)

    def test_order_drafts_group_real_pastes_and_resolve_external_updates(self):
        panel = build_sample("data-grid", "data-grid-batch-edit").widget
        self.addCleanup(delete_qobject, panel)
        grid = panel.findChild(fluentqt.DataGrid, "batchGrid")
        drafts = panel.findChild(fluentqt.DataGridEditModel)
        orders = drafts.sourceModel()
        summary = panel.findChild(fluentqt.Label, "batchReview")

        def button(name):
            return panel.findChild(fluentqt.Button, "batch" + name)

        keyboard = drafts.index(0, 3)
        self.assertTrue(drafts.setData(keyboard, "10"))
        self.assertEqual(grid.pasteText("14\n11\n21\n7\n5", grid.model().index(0, 3)), 4)
        self.assertIn("4 accepted, 1 skipped, 0 rejected", summary.text())
        button("Undo").click()
        self.assertEqual(drafts.pendingCount(), 1)
        self.assertEqual(keyboard.data(), "10")
        button("Redo").click()
        self.assertEqual(drafts.pendingCount(), 4)
        self.assertTrue(button("Apply").isEnabled())
        button("Stock").click()
        self.assertFalse(button("Apply").isEnabled())
        self.assertFalse(button("Undo").isEnabled())
        self.assertIn("enter 1–9", summary.text())
        button("Apply").click()
        self.assertEqual(orders.index(0, 3).data(), "8")
        button("Stock").click()
        button("Remote").click()
        self.assertFalse(button("Apply").isEnabled())
        self.assertTrue(drafts.hasConflict(keyboard))
        self.assertIn("latest 9", summary.text())
        self.assertTrue(grid.model().index(0, 3).data(Qt.ItemDataRole.FontRole).underline())
        button("Latest").click()
        self.assertEqual(drafts.pendingCount(), 3)
        self.assertEqual(keyboard.data(), "9")
        self.assertTrue(drafts.setData(keyboard, "14"))
        button("Remote").click()
        button("Keep").click()
        self.assertFalse(drafts.hasConflict(keyboard))
        self.assertEqual(drafts.originalValue(keyboard), "8")
        self.assertEqual(keyboard.data(), "14")
        self.assertTrue(button("Apply").isEnabled())
        button("Apply").click()
        self.assertEqual(orders.index(0, 3).data(), "14")
        self.assertFalse(button("Undo").isEnabled())
        self.assertFalse(button("Redo").isEnabled())

    def test_order_drafts_never_rebase_old_values_through_undo(self):
        panel = build_sample("data-grid", "data-grid-batch-edit").widget
        self.addCleanup(delete_qobject, panel)
        drafts = panel.findChild(fluentqt.DataGridEditModel)
        undo = panel.findChild(fluentqt.Button, "batchUndo")
        keyboard = drafts.index(0, 3)
        dock = drafts.index(1, 3)
        self.assertTrue(drafts.setData(keyboard, "42"))
        self.assertTrue(drafts.setData(dock, "11"))
        self.assertTrue(drafts.sourceModel().setData(drafts.mapToSource(dock), "9"))
        self.assertTrue(drafts.hasConflict(dock))
        self.assertFalse(panel.findChild(fluentqt.Button, "batchKeep").isHidden())
        self.assertTrue(drafts.setData(keyboard, "13"))
        self.assertTrue(drafts.setData(dock, "9"))
        self.assertFalse(undo.isEnabled())
        undo.click()
        self.assertEqual(drafts.pendingCount(), 1)
        self.assertEqual(keyboard.data(), "13")
        self.assertEqual(dock.data(), "9")

    def test_order_drafts_stop_undo_if_source_refreshes_during_restore(self):
        for restored in (0, 1):
            with self.subTest(restored=restored):
                panel = build_sample("data-grid", "data-grid-batch-edit").widget
                self.addCleanup(delete_qobject, panel)
                drafts = panel.findChild(fluentqt.DataGridEditModel)
                self.assertTrue(drafts.setData(drafts.index(0, 3), "14"))
                self.assertTrue(drafts.setData(drafts.index(1, 3), "11"))
                self.assertTrue(drafts.setData(drafts.index(0, 3), "16"))

                def refresh(model=drafts, row=restored):
                    if model.pendingCount() == row:
                        orders = model.sourceModel()
                        orders.setData(orders.index(row, 3), "9")

                drafts.pendingChangesChanged.connect(refresh)
                undo = panel.findChild(fluentqt.Button, "batchUndo")
                undo.click()
                self.assertEqual(drafts.pendingCount(), restored)
                self.assertEqual(drafts.index(restored, 3).data(), "9")
                self.assertFalse(undo.isEnabled())
                self.assertFalse(panel.findChild(fluentqt.Button, "batchRedo").isEnabled())
                self.assertEqual(panel.findChild(fluentqt.Button, "batchApply").isEnabled(), bool(restored))
                self.assertIn("Undo/redo stopped", panel.findChild(fluentqt.Label, "batchReview").text())

    def test_order_drafts_keep_pending_values_if_stock_changes_during_apply(self):
        panel = build_sample("data-grid", "data-grid-batch-edit").widget
        self.addCleanup(delete_qobject, panel)
        grid = panel.findChild(fluentqt.DataGrid, "batchGrid")
        drafts = panel.findChild(fluentqt.DataGridEditModel)
        orders = drafts.sourceModel()
        self.assertEqual(grid.pasteText("14\n11", grid.model().index(0, 3)), 2)

        def refresh(cell, *_):
            if cell.row() == 0 and cell.column() == 3:
                orders.setData(orders.index(1, 2), "10")

        orders.dataChanged.connect(refresh)
        apply = panel.findChild(fluentqt.Button, "batchApply")
        apply.click()
        self.assertEqual(orders.index(0, 3).data(), "14")
        self.assertEqual(orders.index(1, 3).data(), "10")
        self.assertEqual(drafts.pendingCount(), 1)
        self.assertIn("1 written, 1 pending", panel.findChild(fluentqt.Label, "batchReview").text())
        self.assertFalse(apply.isEnabled())

    def test_order_drafts_close_without_applying_or_refreshing_the_panel(self):
        panel = build_sample("data-grid", "data-grid-batch-edit").widget
        drafts = panel.findChild(fluentqt.DataGridEditModel)
        writes = QSignalSpy(drafts.sourceModel().dataChanged)
        panel.show()
        panel.findChild(fluentqt.Button, "batchPaste").click()
        self.assertEqual(drafts.pendingCount(), 3)
        changes = QSignalSpy(drafts.pendingChangesChanged)
        delete_qobject(panel)
        self.assertEqual(writes.count(), 0)
        self.assertEqual(changes.count(), 0)

    def test_project_views_switch_columns_and_filters_by_name(self):
        panel = build_sample("data-grid-tool-bar", "data-grid-tool-bar-basic").widget
        self.addCleanup(delete_qobject, panel)
        bar = panel.findChild(fluentqt.DataGridToolBar)
        views = panel.findChild(fluentqt.ComboBox, "dataGridViews")
        grid = panel.findChild(fluentqt.DataGrid, "workspaceDataGrid")
        panel.resize(758, 614)
        panel.show()
        QApplication.processEvents()
        views.setCurrentIndex(views.findText("In review"))
        self.assertEqual(grid.model().rowCount(), 3)
        self.assertEqual(grid.horizontalScrollBar().maximum(), 0)
        grid.setColumnWidth(1, 148)
        bar.setSearchText("Aurora")
        grid.setColumnVisible(3, False)
        panel.findChild(fluentqt.LineEdit, "dataGridViewName").setText("待复核")
        panel.findChild(fluentqt.Button, "dataGridSaveView").click()
        views.setCurrentIndex(views.findText("All projects"))
        self.assertEqual(grid.model().rowCount(), 8)
        self.assertTrue(grid.isColumnVisible(3))
        views.setCurrentIndex(views.findText("待复核"))
        self.assertFalse(grid.isColumnVisible(3))
        self.assertEqual(grid.columnWidth(1), 148)
        self.assertEqual(grid.model().rowCount(), 1)
        self.assertEqual(bar.searchText(), "Aurora")
        panel.findChild(fluentqt.Button, "dataGridDeleteView").click()
        self.assertNotIn("待复核", bar.viewNames())

    def test_project_selection_survives_filtering_and_scopes_batch_edits(self):
        from PySide6.QtCore import QItemSelectionModel

        panel = build_sample("data-grid-tool-bar", "data-grid-tool-bar-basic").widget
        self.addCleanup(delete_qobject, panel)
        bar = panel.findChild(fluentqt.DataGridToolBar)
        grid = panel.findChild(fluentqt.DataGrid, "workspaceDataGrid")
        views = panel.findChild(fluentqt.ComboBox, "dataGridViews")
        summary = panel.findChild(fluentqt.Label, "dataGridSummary")
        include = panel.findChild(fluentqt.CheckBox, "dataGridIncludeHidden")
        priority = panel.findChild(fluentqt.Button, "dataGridPrioritize")
        clear = panel.findChild(fluentqt.Button, "dataGridClearSelection")
        proxy = grid.model()
        source = proxy.sourceModel()
        selection = grid.selectionModel()
        flags = QItemSelectionModel.SelectionFlag
        for row in (0, 3):
            selection.select(proxy.index(row, 0), flags.Select | flags.Rows)
        self.assertEqual(len(selection.selectedRows()), 3)
        views.setCurrentIndex(views.findText("In review"))
        self.assertEqual({i.data() for i in selection.selectedRows()}, {"Aurora", "Delta"})
        self.assertIn("3 selected · 1 hidden", summary.text())
        self.assertFalse(include.isChecked())
        priority.click()
        self.assertEqual(source.index(3, 3).data(), 1)
        self.assertEqual(source.index(2, 3).data(), 3)
        include.click()
        priority.click()
        self.assertEqual(source.index(2, 3).data(), 1)
        self.assertEqual(source.index(1, 3).data(), 2)
        self.assertFalse(include.isChecked())
        bar.setSearchText("no matches")
        self.assertIn("3 selected · 3 hidden", summary.text())
        self.assertFalse(priority.isEnabled())
        source.setData(source.index(2, 0), "Canvas renamed")
        grid.sortByColumn(0, Qt.SortOrder.DescendingOrder)
        views.setCurrentIndex(views.findText("All projects"))
        self.assertEqual({i.data() for i in selection.selectedRows()}, {"Aurora", "Canvas renamed", "Delta"})
        self.assertFalse(include.isEnabled())
        bar.setSearchText("Aurora")
        source.removeRow(2)
        self.assertIn("2 selected · 1 hidden", summary.text())
        clear.click()
        bar.setSearchText("")
        self.assertFalse(selection.hasSelection())
        self.assertFalse(clear.isEnabled())

    def test_pointer_region_overlay_restores_label_hit_targets(self):
        panel = build_sample("checkbox", "checkbox-hit-regions").widget
        self.addCleanup(delete_qobject, panel)
        check = panel.findChild(fluentqt.CheckBox, "regionTarget")
        radio = panel.findChild(fluentqt.RadioButton)
        toggle = panel.findChild(fluentqt.CheckBox, "regionToggle")
        cover = panel.findChild(fluentqt.CheckBox, "regionCover")
        panel.resize(460, panel.sizeHint().height())
        panel.show()
        QApplication.processEvents()
        self.assertTrue(toggle.isChecked())
        for button in (check, radio):
            regions = fluentqt.inspect_hit_regions(button)
            self.assertTrue(regions["inactive"])
            self.assertFalse(regions["unreachable_label"])
        cover.click()
        for direction in (Qt.LayoutDirection.LeftToRight, Qt.LayoutDirection.RightToLeft):
            panel.setLayoutDirection(direction)
            QApplication.processEvents()
            for button in (check, radio):
                blocker = button.findChild(QWidget, "regionObstruction")
                self.assertTrue(blocker.isVisible())
                regions = fluentqt.inspect_hit_regions(button)
                label = regions["label"][0]
                last = label["x"] if button.isRightToLeft() else label["x"] + label["width"] - 1
                self.assertEqual(button.childAt(last, button.height() // 2), blocker)
                self.assertTrue(regions["unreachable_label"])
        QTest.keyClick(toggle, Qt.Key.Key_Space)
        self.assertFalse(cover.isEnabled())
        self.assertFalse(cover.isChecked())
        for button in (check, radio):
            blocker = button.findChild(QWidget, "regionObstruction")
            self.assertTrue(blocker.isHidden())
            self.assertFalse(fluentqt.inspect_hit_regions(button)["unreachable_label"])
            end = blocker.geometry().center()
            self.assertEqual(panel.childAt(button.mapTo(panel, end)), button)
            QTest.mouseClick(button, Qt.MouseButton.LeftButton, Qt.KeyboardModifier.NoModifier, end)
            self.assertTrue(button.isChecked())

    def test_preview_links_encode_only_the_selected_preset(self):
        import base64

        panel = build_sample("hyperlink-button", "hyperlink-button-preview-links").widget
        self.addCleanup(delete_qobject, panel)
        preview = panel.findChild(fluentqt.Button, "previewPreset")
        playground = panel.findChild(fluentqt.HyperlinkButton, "previewPlaygroundLink")
        studio = panel.findChild(fluentqt.HyperlinkButton, "previewStudioLink")
        audit = panel.findChild(fluentqt.HyperlinkButton, "previewAuditLink")
        original = playground.url()
        activated = QSignalSpy(playground.clicked)
        audit_activated = QSignalSpy(audit.clicked)
        for review in (True, False):
            url = playground.url().toString()
            prefix, token = url.split("#preview=v1.")
            self.assertEqual(prefix, "https://calvinhxx.github.io/Fluent-Qt/api/button/?playground=1")
            self.assertEqual(studio.url().toString(),
                             "https://calvinhxx.github.io/Fluent-Qt/studio/?template=device-monitor&intro=0")
            self.assertEqual(audit.url().toString(),
                             "https://calvinhxx.github.io/Fluent-Qt/studio/?template=device-monitor&intro=0&audit=1")
            self.assertRegex(token, r"^[A-Za-z0-9_-]+$")
            state = json.loads(base64.urlsafe_b64decode(token + "=" * (-len(token) % 4)))
            self.assertEqual(state, {
                "route": "button", "sample": "button-styles", "state": "styles", "target": 1,
                "theme": "dark" if review else "light", "language": "cpp" if review else "python",
                "width": 900, "height": 650,
                "values": {"text": "Review" if review else "Continue", "fluentStyle": "Accent" if review else "Standard"},
            })
            self.assertEqual(preview.text(), state["values"]["text"])
            self.assertEqual(preview.fluentStyle(), getattr(fluentqt.Button.ButtonStyle, state["values"]["fluentStyle"]))
            preview.click()
        self.assertEqual(original, playground.url())
        self.assertEqual(activated.count(), 0)
        self.assertEqual(audit_activated.count(), 0)

    def test_file_queue_partially_accepts_batches_and_retries_waiting_rows(self):
        from PySide6.QtCore import QMimeData
        from PySide6.QtGui import QDragEnterEvent, QDropEvent

        panel = build_sample("file-drop-zone", "file-drop-zone-workspace").widget
        self.addCleanup(delete_qobject, panel)
        drop = panel.findChild(fluentqt.FileDropZone)
        files = panel.findChild(fluentqt.FileListView, "selectedFiles")
        summary = panel.findChild(fluentqt.Label, "fileQueueSummary")
        retry = panel.findChild(fluentqt.Button, "fileQueueRetry")
        remove = panel.findChild(fluentqt.Button, "fileQueueRemove")
        model = files.model()
        roles = fluentqt.FileListView.DataRole
        states = fluentqt.FileListView.Status
        self.assertFalse(drop.errorMessage())
        panel.findChild(fluentqt.Button, "fileQueueDemo").click()
        self.assertEqual(model.rowCount(), 8)
        self.assertIn("5 accepted · 0 slots left · 3 rejected (1 waiting)", summary.text())
        self.assertEqual(model.index(4, 0).data(roles.StatusRole), states.Rejected)
        self.assertIn("Possible duplicate", model.index(5, 0).data(roles.MetadataRole))
        self.assertTrue(model.index(7, 0).data(roles.RetryableRole))
        self.assertFalse(retry.isEnabled())
        files.removeRequested.emit(model.index(0, 0))
        self.assertTrue(retry.isEnabled())
        retry.click()
        self.assertFalse(retry.isEnabled())
        self.assertEqual(model.index(6, 0).data(roles.StatusRole), states.Ready)
        self.assertFalse(model.index(6, 0).data(roles.RetryableRole))
        self.assertIn("2 rejected", summary.text())
        self.assertTrue(drop.errorMessage())
        remove.click()
        self.assertEqual(model.rowCount(), 5)
        self.assertEqual(model.index(0, 0).data(roles.StatusRole), states.Uploading)
        self.assertFalse(drop.errorMessage())
        self.assertFalse(remove.isEnabled())
        files.removeRequested.emit(model.index(0, 0))
        panel.show()
        QApplication.processEvents()
        with TemporaryDirectory() as folder:
            paths = [Path(folder) / name for name in ("invalid.txt", "valid.PNG")]
            for path in paths:
                path.write_bytes(b"abc")
            mime = QMimeData()
            mime.setUrls([QUrl.fromLocalFile(str(path)) for path in paths])
            for event_type in (QDragEnterEvent, QDropEvent):
                event = event_type(QPoint(40, 40), Qt.CopyAction, mime, Qt.LeftButton, Qt.NoModifier)
                QApplication.sendEvent(drop, event)
                self.assertTrue(event.isAccepted())
        self.assertTrue(drop.errorMessage())
        self.assertEqual(model.index(4, 0).data(roles.StatusRole), states.Rejected)
        self.assertEqual(model.index(5, 0).data(roles.StatusRole), states.Ready)

    def test_file_list_bulk_retry_preserves_in_flight_progress(self):
        panel = build_sample("file-list-view", "file-list-view-basic").widget
        self.addCleanup(delete_qobject, panel)
        files = panel.findChild(fluentqt.FileListView, "fileList")
        retry = panel.findChild(fluentqt.Button, "retryFailedTransfers")
        advance = panel.findChild(fluentqt.Button, "advanceTransfer")
        summary = panel.findChild(fluentqt.Label, "transferSummary")
        model = files.model()
        roles = fluentqt.FileListView.DataRole
        files.retryRequested.emit(model.index(2, 0))
        advance.click()
        retry.click()
        self.assertFalse(retry.isEnabled())
        self.assertEqual(model.index(0, 0).data(roles.StatusRole), fluentqt.FileListView.Status.Ready)
        self.assertAlmostEqual(model.index(1, 0).data(roles.ProgressRole), 0.81)
        self.assertAlmostEqual(model.index(2, 0).data(roles.ProgressRole), 0.19)
        self.assertIn("3 uploading · 0 failed", summary.text())
        for _ in range(6):
            advance.click()
        self.assertIn("4 ready", summary.text())
        self.assertFalse(advance.isEnabled())

    def test_palette_steps_return_and_choose_export_options(self):
        panel = build_sample("command-palette", "command-palette-steps").widget
        self.addCleanup(delete_qobject, panel)
        palette = panel.findChild(fluentqt.CommandPalette, "commandStepsPalette")
        palette.setAnimationEnabled(False)
        label = panel.findChild(fluentqt.Label, "commandStepsResult")
        panel.resize(720, 500)
        panel.show()
        self.assertTrue(QTest.qWaitForWindowExposed(panel))
        panel.findChild(fluentqt.Button, "commandStepsOpen").click()
        self.assertTrue(palette.triggerCurrent())
        palette.setQuery("json")
        self.assertTrue(palette.triggerCurrent())
        self.assertEqual(len(palette.currentPath()), 2)
        self.assertEqual(label.text(), "Choose a format and scope.")
        self.assertTrue(palette.goBack())
        self.assertEqual(palette.query(), "json")
        self.assertTrue(palette.triggerCurrent())
        palette.setQuery("All rows")
        self.assertTrue(palette.triggerCurrent())
        self.assertEqual(label.text(), "JSON / All rows")
        self.assertFalse(palette.isOpen())

    def test_save_view_toast_preserves_project_counts(self):
        panel = build_sample("data-grid-tool-bar", "data-grid-tool-bar-basic").widget
        summary = panel.findChild(fluentqt.Label, "dataGridSummary")
        before = summary.text()
        panel.findChild(fluentqt.Button, "dataGridSaveView").click()
        toast = next(iter(self._action_toasts(panel)), None)
        self.assertIsNotNone(toast)
        self.assertEqual(toast.message(), "View saved for this demo")
        self.assertEqual(summary.text(), before)
        panel.findChild(fluentqt.Button, "dataGridRestoreView").click()
        self.assertEqual(toast.message(), "View restored")
        self.assertIn("projects", summary.text())
        self.assertEqual(len(self._action_toasts(panel)), 1)
        delete_qobject(panel)

    def test_command_results_use_toasts_and_keep_teaching_sources_aligned(self):
        cases = (
            ("menu", "menu-command-shortcuts", "New"),
            ("menu", "menu-cascading-selection", "Name"),
            ("menu-bar", "menu-bar-hosted-surface", "New"),
            ("menu-bar", "menu-bar-access-keys", "Run"),
            ("command-bar", "command-bar-responsive-overflow", "Add"),
            ("command-bar-flyout", "command-bar-flyout-show-modes", "Share"),
            ("command-bar-flyout", "command-bar-flyout-always-expanded", "Copy link"),
        )
        for route, sample_id, command in cases:
            with self.subTest(sample=sample_id):
                result = build_sample(route, sample_id)
                panel = result.widget
                panel.resize(800, 500)
                panel.show()
                QApplication.processEvents()
                action = next(a for a in panel.findChildren(QAction) if a.text() == command)
                action.trigger()
                toast = next(iter(self._action_toasts(panel)), None)
                self.assertIsNotNone(toast)
                self.assertEqual(toast.message(), command + " selected")
                self.assertEqual(toast.severity(), fluentqt.Toast.Informational)
                self.assertIn("showOrUpdateToast", result.source)
                delete_qobject(panel)

    def test_property_title_preview_updates_clears_and_resets(self):
        result = build_sample("property-panel", "property-panel-basic")
        document = result.widget
        properties = document.findChild(fluentqt.PropertyPanel, "documentProperties")
        title = document.findChild(fluentqt.Label, "propertyDocumentTitle")
        self.assertIsNotNone(properties)
        self.assertIsNotNone(title)
        editor = properties.editor("title")
        document.resize(640, document.sizeHint().height())
        document.show()
        QApplication.processEvents()
        self.assertLess(document.sizeHint().height(), 160)
        editor.setFocus()
        editor.selectAll()
        QTest.keyClicks(editor, "Planning brief <draft>")
        self.assertEqual(title.text(), "Planning brief <draft>")
        self.assertEqual(title.textFormat(), Qt.PlainText)
        editor.selectAll()
        QTest.keyClick(editor, Qt.Key_Backspace)
        self.assertEqual(title.text(), "Untitled document")
        self.assertEqual(properties.value("title"), "")
        self.assertTrue(properties.resetProperty("title"))
        self.assertEqual(title.text(), "Quarterly report")
        QTest.keyClicks(editor, " - project planning and review notes for the next quarter")
        document.resize(320, document.sizeHint().height())
        QApplication.processEvents()
        self.assertLessEqual(document.width(), 320)
        self.assertTrue(title.isTextElided())
        self.assertTrue(document.rect().contains(QRect(editor.mapTo(document, QPoint()), editor.size())))
        document.close()
        delete_qobject(document)

    def test_replay_and_local_citation_examples(self):
        replay_result = build_sample("timeline", "timeline-replay")
        replay = replay_result.widget.findChild(fluentqt.TimeScrubber)
        log = replay_result.widget.findChild(fluentqt.Timeline)
        self.assertEqual(replay.position(), 18000)
        self.assertEqual(log.currentIndex().row(), 1)
        log.clicked.emit(log.model().index(2, 0))
        self.assertEqual(replay.position(), 26000)
        replay.setPosition(9000)
        self.assertEqual(log.currentIndex().row(), 0)
        panel = replay_result.widget
        panel.resize(520, 420)
        panel.show()
        panel.activateWindow()
        log.setFocus()
        _qwait(60)
        self.assertTrue(log.hasFocus())
        replay.setSelection(8000, 20000)
        QTest.keyClick(log, Qt.Key_Down)
        self.assertEqual(replay.position(), 9000)
        QTest.keyClick(log, Qt.Key_Return)
        self.assertEqual(replay.position(), 18000)
        self.assertEqual((replay.selectionStart(), replay.selectionEnd()), (8000, 20000))
        QTest.keyClick(log, Qt.Key_Down)
        QTest.keyClick(log, Qt.Key_Space)
        self.assertEqual(replay.position(), 26000)
        self.assertEqual(replay.selectionEnd(), replay.duration())
        # The copied example must also connect the position handler.
        snippet = {"fluentqt": fluentqt}
        exec(compile(replay_result.source, "timeline-replay", "exec"), snippet)
        self.assertEqual(snippet["timeline"].currentIndex().row(), 1)
        snippet["replay"].setPosition(9000)
        self.assertEqual(snippet["timeline"].currentIndex().row(), 0)
        snippet["timeline"].close()
        snippet["replay"].close()
        cited = build_sample("markdown-view", "markdown-view-citations")
        report = cited.widget.findChild(fluentqt.MarkdownView)
        diff = cited.widget.findChild(fluentqt.DiffView)
        report.citationActivated.emit("cfg.temp")
        self.assertEqual(diff.currentHunkIndex(), 1)
        report.citationActivated.emit("cfg.fan")
        self.assertEqual(diff.currentHunkIndex(), 0)
        replay_result.widget.close()
        cited.widget.close()

    def test_heat_map_workbench_sizes_preserve_scalar_field_and_missing_cells(self):
        result = build_sample("heat-map-chart", "heat-map-chart-interactive")
        panel = result.widget
        chart = panel.findChild(fluentqt.HeatMapChart, "heatMapInteractivePreview")
        sizes = panel.findChild(fluentqt.ComboBox, "heatMapSizeCombo")
        self.assertIsNotNone(chart)
        self.assertIsNotNone(sizes)
        model = chart.model()
        self.assertEqual(panel.layout().count(), 4)
        self.assertTrue(math.isnan(model.valueAt(6, 12)))
        first = 18 + 42 * math.exp(-14 * (0.34 ** 2 + 0.62 ** 2)) + 28 * math.exp(-20 * (0.76 ** 2 + 0.28 ** 2))
        for index, rows, columns in [(0, 6, 8), (1, 18, 24), (2, 128, 128), (3, 1000, 1000)]:
            sizes.setCurrentIndex(index)
            self.assertEqual((model.rowCount(), model.columnCount()), (rows, columns))
            self.assertLess(model.minimumValue(), model.maximumValue())
            self.assertAlmostEqual(model.valueAt(0, 0), 12.0 if index == 0 else first)
            if index == 1:
                self.assertTrue(math.isnan(model.valueAt(6, 12)))
            else:
                self.assertEqual(model.finiteCellCount(), rows * columns)
        from fluentqt_gallery.native_source_files import source_files_for_sample
        example, = source_files_for_sample("heat-map-chart-interactive", result)
        self.assertEqual(example["name"], "heat_map_workbench.py")
        namespace = {"__name__": "copied_heat_map"}
        exec(compile(example["code"], example["name"], "exec"), namespace)
        copied = namespace["panel"]
        self.assertEqual(copied.layout().count(), 4)
        copied_sizes = copied.findChild(fluentqt.ComboBox, "heatMapSizeCombo")
        copied_sizes.setCurrentIndex(2)
        copied_model = copied.findChild(fluentqt.HeatMapChart, "heatMapInteractivePreview").model()
        self.assertEqual(copied_model.rowCount(), 128)
        self.assertAlmostEqual(copied_model.valueAt(0, 0), first)
        copied.close()
        panel.close()

    def test_heat_map_inspector_filters_source_cells_and_links_both_profiles(self):
        from fluentqt_gallery.native_source_files import source_files_for_sample
        result = build_sample("heat-map-chart", "heat-map-chart-inspector")
        panel = result.widget
        chart = panel.findChild(fluentqt.HeatMapChart, "heatInspectorChart")
        line = panel.findChild(fluentqt.LineChart, "heatInspectorProfile")
        hits = panel.findChild(fluentqt.ComboBox, "heatInspectorHits")
        sizes = panel.findChild(fluentqt.ComboBox, "heatInspectorSize")
        view = panel.findChild(fluentqt.ComboBox, "heatInspectorView")
        axis = panel.findChild(fluentqt.ComboBox, "heatInspectorAxis")
        brush = panel.findChild(fluentqt.RangeSlider, "heatInspectorRange")
        terrain = panel.findChild(QWidget, "heatInspectorTerrain")
        self.assertEqual(hits.count(), 100)
        sizes.setCurrentIndex(1)
        self.assertEqual(hits.count(), 100)
        view.setCurrentIndex(1)
        contours = terrain.grab().toImage()
        self.assertFalse(contours.isNull())
        view.setCurrentIndex(2)
        self.assertNotEqual(terrain.grab().toImage(), contours)
        hits.setCurrentIndex(1)
        self.assertEqual(view.currentIndex(), 0)
        self.assertEqual((chart.currentRow(), chart.currentColumn()), (50, 150))
        self.assertEqual(chart.visibleRowCount(), 17)
        self.assertEqual(line.model().rowCount(), 1000)
        self.assertEqual(line.currentRow(), 150)
        self.assertEqual(line.model().pointAt(150).y(), 83)
        csv = chart.exportCsv(True)
        self.assertTrue(csv)
        sizes.setCurrentIndex(0)
        self.assertEqual((chart.visibleRowCount(), line.model().rowCount()), (120, 120))
        sizes.setCurrentIndex(1)
        self.assertEqual((chart.visibleRowCount(), line.model().rowCount()), (1000, 1000))
        hits.setCurrentIndex(1)
        self.assertEqual(chart.exportCsv(True), csv)
        chart.resetVisibleRegion()
        self.assertFalse(chart.isZoomed())
        self.assertEqual(hits.currentIndex(), -1)
        hits.setCurrentIndex(1)
        self.assertEqual(chart.visibleRowCount(), 17)
        axis.setCurrentIndex(1)
        self.assertEqual(line.currentRow(), 50)
        self.assertEqual(line.model().pointAt(51).y(), chart.model().valueAt(51, 150))
        brush.setValues(92, 95)
        self.assertEqual(hits.count(), 0)
        self.assertFalse(hits.isEnabled())
        brush.setValues(96, 100)
        self.assertEqual(hits.count(), 1)
        hits.setCurrentIndex(0)
        self.assertEqual((chart.currentRow(), chart.currentColumn()), (1, 1))
        self.assertEqual((chart.firstVisibleRow(), chart.firstVisibleColumn()), (0, 0))
        panel.findChild(fluentqt.Button, "heatInspectorReset").click()
        self.assertFalse(chart.isZoomed())
        chart.setCurrentCell(425, 575)
        self.assertTrue(math.isnan(line.model().pointAt(425).y()))
        example, = source_files_for_sample("heat-map-chart-inspector", result)
        namespace = {"__name__": "copied_inspector"}
        exec(compile(example["code"], example["name"], "exec"), namespace)
        copied = namespace["panel"]
        self.assertEqual(copied.findChild(fluentqt.ComboBox, "heatInspectorHits").count(), 100)
        copied.close()
        panel.close()

    def test_heat_map_inspector_escape_keeps_popup_and_zoom_scopes_separate(self):
        panel = build_sample("heat-map-chart", "heat-map-chart-inspector").widget
        self.addCleanup(panel.close)
        chart = panel.findChild(fluentqt.HeatMapChart, "heatInspectorChart")
        hits = panel.findChild(fluentqt.ComboBox, "heatInspectorHits")
        panel.resize(820, 840)
        panel.show()
        panel.activateWindow()
        hits.setFocus()

        def picker_ready():
            # Widget focus can precede window activation. The Escape action needs both.
            return QApplication.activeWindow() is panel and hits.hasFocus()

        self.assertTrue(_wait_until(picker_ready))
        QTest.keyClick(QApplication.focusWidget(), Qt.Key_Down)
        self.assertEqual(chart.visibleRowCount(), 17)
        QTest.keyClick(QApplication.focusWidget(), Qt.Key_Space)
        self.assertTrue(_wait_until(lambda: QApplication.focusWidget() is not None and not hits.hasFocus()))
        QTest.keyClick(QApplication.focusWidget(), Qt.Key_Escape)
        self.assertTrue(_wait_until(picker_ready))
        self.assertEqual(chart.visibleRowCount(), 17)
        QTest.keyClick(QApplication.focusWidget(), Qt.Key_Escape)
        self.assertEqual((chart.visibleRowCount(), hits.currentIndex()), (120, -1))
        QTest.keyClick(QApplication.focusWidget(), Qt.Key_Down)
        self.assertEqual((chart.visibleRowCount(), hits.currentIndex()), (17, 0))

    def test_heat_map_inspector_reuses_profile_and_terrain_until_inputs_change(self):
        panel = build_sample("heat-map-chart", "heat-map-chart-inspector").widget
        self.addCleanup(panel.close)
        chart = panel.findChild(fluentqt.HeatMapChart, "heatInspectorChart")
        line = panel.findChild(fluentqt.LineChart, "heatInspectorProfile")
        axis = panel.findChild(fluentqt.ComboBox, "heatInspectorAxis")
        view = panel.findChild(fluentqt.ComboBox, "heatInspectorView")
        brush = panel.findChild(fluentqt.RangeSlider, "heatInspectorRange")
        terrain = panel.findChild(QWidget, "heatInspectorTerrain")
        panel.resize(860, 920)
        panel.show()
        QApplication.processEvents()
        resets = QSignalSpy(line.model().modelReset)
        chart.setCurrentCell(6, 18)
        self.assertEqual((line.currentRow(), resets.count()), (18, 0))
        line.setCurrentPoint(0, 19)
        QTest.mouseClick(chart, Qt.LeftButton, Qt.NoModifier, chart.cellRect(6, 18).center().toPoint())
        self.assertEqual((line.currentRow(), resets.count()), (18, 0))
        axis.setCurrentIndex(1)
        chart.setCurrentCell(11, 18)
        self.assertEqual((line.currentRow(), resets.count()), (11, 1))
        chart.setCurrentCell(11, 19)
        self.assertEqual(resets.count(), 2)
        self.assertEqual(line.model().pointAt(11).y(), chart.model().valueAt(11, 19))

        view.setCurrentIndex(2)
        QApplication.processEvents()
        marked = terrain.grab().toImage()
        surface = terrain.surface.cacheKey()
        brush.setValues(92, 95)
        self.assertNotEqual(terrain.grab().toImage(), marked)
        self.assertEqual(terrain.surface.cacheKey(), surface)
        panel.findChild(fluentqt.Slider, "heatInspectorTilt").setValue(60)
        terrain.grab()
        self.assertNotEqual(terrain.surface.cacheKey(), surface)
        surface = terrain.surface.cacheKey()
        panel.findChild(fluentqt.ComboBox, "heatInspectorSize").setCurrentIndex(1)
        terrain.grab()
        self.assertNotEqual(terrain.surface.cacheKey(), surface)

    def test_heat_map_inspector_marks_all_cell_shapes_and_activates_the_hovered_source(self):
        panel = build_sample("heat-map-chart", "heat-map-chart-inspector").widget
        self.addCleanup(panel.close)
        chart = panel.findChild(fluentqt.HeatMapChart, "heatInspectorChart")
        hits = panel.findChild(fluentqt.ComboBox, "heatInspectorHits")
        brush = panel.findChild(fluentqt.RangeSlider, "heatInspectorRange")
        sizes = panel.findChild(fluentqt.ComboBox, "heatInspectorSize")
        panel.setAttribute(Qt.WidgetAttribute.WA_DontShowOnScreen)
        panel.resize(2048, 850)
        panel.show()
        QApplication.processEvents()
        wide = chart.cellRect(6, 6)
        self.assertGreaterEqual(wide.width(), 14)
        self.assertLess(wide.height(), 14)

        def check_marker():
            marked = chart.grab().toImage()
            brush.setValues(92, 95)
            self.assertNotEqual(marked, chart.grab().toImage())
            brush.setValues(80, 90)

        check_marker()
        panel.resize(860, 920)
        sizes.setCurrentIndex(1)
        QApplication.processEvents()
        cell = chart.cellRect(50, 150)
        self.assertLess(cell.width(), 1)
        pos = cell.center().toPoint() + QPoint(4, 1)
        activated = QSignalSpy(chart.cellActivated)
        move = QMouseEvent(QEvent.Type.MouseMove, pos, chart.mapToGlobal(pos), Qt.MouseButton.NoButton,
                           Qt.MouseButton.NoButton, Qt.KeyboardModifier.NoModifier)
        QApplication.sendEvent(chart, move)

        def shows_match():
            return any(label.isVisible() and label.text() == "83 C" for label in panel.findChildren(fluentqt.Label))

        self.assertTrue(shows_match())
        self.assertEqual(activated.count(), 0)
        QTest.mouseClick(chart, Qt.MouseButton.LeftButton, Qt.KeyboardModifier.NoModifier, pos)
        self.assertEqual(activated.count(), 1)
        self.assertEqual(activated.at(0), [50, 150])
        self.assertEqual((chart.currentRow(), chart.currentColumn()), (50, 150))
        self.assertTrue(shows_match())
        hits.setCurrentIndex(1)
        self.assertGreaterEqual(chart.cellRect(50, 150).height(), 14)
        check_marker()

    def test_setting_card_and_setting_group_samples_drive_responsive_stacking_and_ownership(self):
        responsive = build_sample("setting-card", "setting-card-responsive")
        root = responsive.widget
        root.resize(640, 200)
        root.show()
        QApplication.processEvents()
        card = root.findChild(fluentqt.SettingCard, "settingCardResponsiveTarget")
        slider = root.findChild(fluentqt.Slider, "settingCardWidthSlider")
        mode_box = root.findChild(fluentqt.ComboBox, "settingCardModeCombo")
        width_label = root.findChild(fluentqt.Label, "settingCardWidthLabel")
        self.assertIsNotNone(card)
        self.assertIsNotNone(slider)
        self.assertIsNotNone(mode_box)
        self.assertIsNotNone(width_label)
        self.assertFalse(card.isStacked())
        root.resize(450, 200)
        QApplication.processEvents()
        self.assertEqual(slider.value(), 580)
        self.assertLessEqual(card.width(), root.width())
        self.assertTrue(card.isStacked())
        self.assertIn("Stacked", width_label.text())
        root.resize(640, 200)
        QApplication.processEvents()
        self.assertFalse(card.isStacked())
        slider.setValue(420)
        QApplication.processEvents()
        self.assertTrue(card.isStacked())
        self.assertIn("Stacked", width_label.text())
        mode_box.setCurrentIndex(1)
        QApplication.processEvents()
        self.assertFalse(card.isStacked())
        root.close()

        grouped = build_sample("setting-group", "setting-group-expander")
        stack = grouped.widget
        stack.resize(640, 400)
        stack.show()
        QApplication.processEvents()
        group = stack.findChild(fluentqt.SettingGroup, "settingGroupConnectivity")
        spacing_box = stack.findChild(fluentqt.ComboBox, "settingGroupSpacingCombo")
        add_btn = stack.findChild(fluentqt.Button, "settingGroupAddBtn")
        release_btn = stack.findChild(fluentqt.Button, "settingGroupReleaseBtn")
        self.assertEqual(group.count(), 2)
        self.assertFalse(release_btn.isEnabled())
        spacing_box.setCurrentIndex(1)
        self.assertEqual(group.cardSpacing(), 8)
        add_btn.click()
        self.assertEqual(group.count(), 3)
        self.assertTrue(release_btn.isEnabled())
        release_btn.click()
        self.assertEqual(group.count(), 2)
        self.assertFalse(release_btn.isEnabled())
        stack.close()

    def test_core_scatter_examples_are_independent_of_chart_tools(self):
        with patch.dict(sys.modules, {"fluentqt.charttools": None}):
            scatter = next(entry for entry in ENTRIES if entry.route_id == "scatter-chart")
            self.assertEqual([s.id for s in scatter.samples], ["scatter-chart-basic", "scatter-chart-identity"])
            for sample in scatter.samples:
                result = build_sample(scatter.route_id, sample.id)
                self.addCleanup(result.widget.deleteLater)
                self.assertTrue(result.source_driven)
                self.assertNotIn("fluentqt.charttools", result.preview_source)

    @unittest.skipUnless(CHART_TOOLS_AVAILABLE, "optional ChartTools binding")
    def test_plugin_sessions_compare_same_data_and_disconnect(self):
        from fluentqt.charttools import ChartToolsSession

        marks = build_sample("chart-tools-session", "chart-tools-marks").widget
        self.addCleanup(marks.deleteLater)
        chart = marks.findChild(fluentqt.ScatterChart, "chartToolsScatter")
        toggle = marks.findChild(fluentqt.ToggleSwitch, "chartToolsEnabled")
        session = marks.findChild(ChartToolsSession)
        chart.resize(640, 330)
        annotated = chart.exportImage()
        original = chart.exportCsv()
        self.assertTrue(session.isActive())
        for _ in range(2):
            toggle.setIsOn(False)
            self.assertFalse(session.isActive())
            self.assertNotEqual(chart.exportImage(), annotated)
            self.assertEqual(chart.exportCsv(), original)
            toggle.setIsOn(True)
            self.assertEqual(chart.exportImage(), annotated)

        links = build_sample("chart-tools-session", "chart-tools-links").widget
        self.addCleanup(links.deleteLater)
        switch = links.findChild(fluentqt.ToggleSwitch, "chartToolsLinked")
        traffic = links.findChild(fluentqt.AreaChart, "toolsTraffic")
        latency = links.findChild(fluentqt.LineChart, "toolsLatency")
        grid = links.findChild(fluentqt.DataGrid, "toolsReadings")
        zoom = links.findChild(fluentqt.Button, "toolsZoom")
        grid.setCurrentIndex(grid.model().index(3, 1))
        self.assertEqual(traffic.currentDataId(), "9")
        zoom.click()
        self.assertEqual(latency.minimumX(), 4)
        switch.setIsOn(False)
        self.assertTrue(session.isActive())
        self.assertFalse(zoom.isEnabled())
        traffic.resetXRange()
        self.assertEqual(latency.minimumX(), 4)
        grid.setCurrentIndex(grid.model().index(5, 1))
        self.assertEqual(traffic.currentDataId(), "9")
        switch.setIsOn(True)
        zoom.click()
        self.assertEqual(latency.maximumX(), 10)
        traffic.setCurrentPoint(0, 6)
        self.assertEqual(grid.currentIndex().row(), 6)
        links.findChild(fluentqt.Button, "toolsReset").click()
        self.assertTrue(traffic.isAutoRange() and latency.isAutoRange())

    @unittest.skipUnless(CHART_TOOLS_AVAILABLE, "optional ChartTools binding")
    def test_plugin_dataset_raw_processed_and_all_reductions(self):
        panel = build_sample("chart-dataset", "chart-dataset-transforms").widget
        self.addCleanup(panel.deleteLater)
        model = panel.findChild(fluentqt.LineChart, "toolsSeries").model()
        toggle = panel.findChild(fluentqt.ToggleSwitch, "toolsTransform")
        operation = panel.findChild(fluentqt.ComboBox, "toolsOperation")
        self.assertEqual(model.rowCount(), 16)
        self.assertIn(92, [model.pointAt(i).y() for i in range(model.rowCount())])
        toggle.setIsOn(False)
        self.assertFalse(operation.isEnabled())
        self.assertEqual(model.rowCount(), 60)
        self.assertEqual(model.dataId(2), "3")
        toggle.setIsOn(True)
        operation.setCurrentIndex(1)
        self.assertEqual(model.dataId(2), "2")
        operation.setCurrentIndex(2)
        self.assertTrue(0 < model.rowCount() < 60)
        self.assertEqual(operation.count(), 8)
        for index in range(3, 8):
            operation.setCurrentIndex(index)
            self.assertEqual(model.rowCount(), 12)
        self.assertEqual(model.pointAt(5).y(), 4)
        self.assertEqual(model.pointAt(6).y(), 5)

    def test_diff_view_review_tracks_current_change_and_note(self):
        panel = build_sample("diff-view", "diff-view-review").widget
        self.addCleanup(panel.deleteLater)
        diff = panel.findChild(fluentqt.DiffView, "reviewDiff")
        state = fluentqt.DiffView.ReviewState
        panel.findChild(fluentqt.Button, "reviewAccept").click()
        self.assertTrue(diff.jumpToNextHunk())
        self.assertEqual(panel.findChild(fluentqt.LineEdit, "reviewNote").text(), "TLS required")
        panel.findChild(fluentqt.Button, "reviewReject").click()
        self.assertEqual(diff.hunkReviewState(0), state.Accepted)
        self.assertEqual(diff.hunkReviewState(1), state.Rejected)
        panel.findChild(fluentqt.Button, "reviewMark").click()
        self.assertEqual(diff.hunkReviewState(1), state.Unreviewed)

    @unittest.skipUnless(CHART_TOOLS_AVAILABLE, "optional ChartTools binding")
    def test_chart_tools_bookmarks_track_points_and_visible_series(self):
        panel = build_sample("chart-tools-session", "chart-tools-bookmarks").widget
        self.addCleanup(panel.deleteLater)
        chart = panel.findChild(fluentqt.LineChart, "bookmarkChart")
        self.assertEqual((chart.currentDataId(), chart.currentRow()), ("T7", 7))
        panel.findChild(fluentqt.Button, "bookmarkOverview").click()
        self.assertTrue(chart.isAutoRange())
        self.assertEqual(chart.seriesCount(), 2)
        panel.findChild(fluentqt.Button, "bookmarkRefresh").click()
        panel.findChild(fluentqt.Button, "bookmarkPeak").click()
        self.assertEqual(chart.seriesCount(), 1)
        self.assertEqual(chart.minimumX(), 5)
        self.assertEqual((chart.currentDataId(), chart.currentRow()), ("T7", 8))

    @unittest.skipUnless(CHART_TOOLS_AVAILABLE, "optional ChartTools binding")
    def test_chart_tools_brush_sync_and_reset(self):
        panel = build_sample("chart-tools-session", "chart-tools-oven").widget
        self.addCleanup(panel.deleteLater)
        temperature = panel.findChild(fluentqt.ScatterChart, "temperaturePlot")
        power = panel.findChild(fluentqt.LineChart, "powerPlot")
        grid = panel.findChild(fluentqt.DataGrid, "ovenReadings")
        self.assertEqual(temperature.model().rowCount(), 13)
        self.assertEqual(power.model().pointAt(6).y(), 85)
        grid.setCurrentIndex(grid.model().index(7, 1))
        self.assertEqual(temperature.currentDataId(), "7")
        panel.findChild(fluentqt.Button, "zoomToPeak").click()
        self.assertEqual(power.minimumX(), 4)
        self.assertEqual(temperature.maximumX(), 10)
        panel.findChild(fluentqt.Button, "resetLinkedRange").click()
        self.assertTrue(temperature.isAutoRange())
        self.assertTrue(power.isAutoRange())

        toggle = panel.findChild(fluentqt.ToggleSwitch, "chartToolsOven")
        toggle.setIsOn(False)
        self.assertFalse(panel.findChild(fluentqt.Button, "zoomToPeak").isEnabled())
        grid.setCurrentIndex(grid.model().index(2, 0))
        self.assertEqual(temperature.currentDataId(), "7")
        toggle.setIsOn(True)
        grid.setCurrentIndex(grid.model().index(6, 0))
        self.assertEqual(temperature.currentDataId(), "6")

    def test_scatter_preserves_record_and_rejects_stale_revision(self):
        panel = build_sample("scatter-chart", "scatter-chart-identity").widget
        self.addCleanup(panel.deleteLater)
        chart = panel.findChild(fluentqt.ScatterChart, "inspectionChart")
        status = panel.findChild(fluentqt.Label, "inspectionStatus")
        late = panel.findChild(fluentqt.Button, "applyStaleSamples")
        self.assertFalse(late.isEnabled())
        self.assertEqual(chart.currentRow(), 1)
        panel.findChild(fluentqt.Button, "reorderSamples").click()
        self.assertEqual(chart.currentDataId(), "PCB-042")
        self.assertEqual(chart.currentRow(), 0)
        late.click()
        self.assertEqual(chart.model().revision(), 2)
        self.assertIn("Stale update rejected", status.text())

    def test_chart_presentation_updates_in_place_between_batches(self):
        panel = build_sample("chart-view", "chart-view-types").widget
        self.addCleanup(panel.deleteLater)
        chart = panel.findChild(fluentqt.ChartView, "chartPresentation")
        presentation = panel.findChild(fluentqt.ComboBox, "chartType")
        readout = panel.findChild(fluentqt.CheckBox, "chartReadoutToggle")
        append = panel.findChild(fluentqt.Button, "chartAppendBatch")
        model = chart.model()
        rows = model.rowCount()
        chart.setCurrentPoint(0, 1)
        presentation.setCurrentIndex(0)
        self.assertEqual(chart.chartType(), fluentqt.ChartView.ChartType.Line)
        append.click()
        readout.click()
        presentation.setCurrentIndex(2)
        self.assertIs(chart.model(), model)
        self.assertEqual(model.rowCount(), rows + 3)
        self.assertEqual(chart.currentRow(), 1)
        self.assertIn("00:00:01.000Z", chart.currentPointText())
        self.assertFalse(chart.option().readoutEnabled)
        self.assertEqual(chart.chartType(), fluentqt.ChartView.ChartType.Bar)

    def test_chart_workbench_edits_reset_and_raw_export(self):
        result = build_sample("property-panel", "property-panel-chart-workbench")
        panel = result.widget
        properties = panel.findChild(fluentqt.PropertyPanel, "workbenchProperties")
        chart = panel.findChild(fluentqt.ChartView, "workbenchChart")
        scope = panel.findChild(fluentqt.ComboBox, "chartExportScope")
        self.assertIsNotNone(properties)
        self.assertIsNotNone(chart)
        number = properties.editor("maximum")
        panel.resize(1000, 650)
        panel.show()
        QApplication.processEvents()
        number.setValue(120)
        self.assertEqual(chart.maximumY(), 120)
        properties.resetProperty("maximum")
        self.assertEqual(chart.maximumY(), 80)
        color = properties.findChild(fluentqt.ColorPicker, "propertyColor_accent")
        color.setColor(QColor("#c24531"))
        self.assertEqual(properties.value("accent"), QColor("#c24531"))
        self.assertEqual(fluentqt.widget_theme_overrides(chart)["light"]["accentDefault"], "#c24531")
        scope.setCurrentIndex(1)
        self.assertEqual(bytes(chart.exportCsv(True)).count(b"\n"), 5)
        self.assertEqual(bytes(chart.exportCsv()).count(b"\n"), 8)
        self.assertFalse(chart.exportImage(2).isNull())
        for width in (1000, 420, 1000):
            panel.resize(width, 1000 if width < 760 else 650)
            QApplication.processEvents()
            self.assertIs(properties.editor("maximum"), number)
            chart_rect = QRect(chart.mapTo(panel, QPoint()), chart.size())
            properties_rect = QRect(properties.mapTo(panel, QPoint()), properties.size())
            self.assertTrue(panel.rect().contains(chart_rect))
            self.assertTrue(panel.rect().contains(properties_rect))
            self.assertFalse(chart_rect.intersects(properties_rect))
        self.assertIn("exportCsv", result.source)
        panel.close()
        delete_qobject(panel)

    def test_data_grid_full_examples_run_with_the_installed_python_api(self):
        from fluentqt_gallery.native_samples import build_native_sample
        from fluentqt_gallery.native_source_files import source_files_for_sample

        for sample_id, root in (
            ("data-grid-custom-cells", "grid"),
            ("data-grid-advanced-options", "panel"),
            ("data-grid-hierarchy", "panel"),
            ("data-grid-order-totals", "panel"),
        ):
            with self.subTest(sample=sample_id):
                example = build_native_sample("data-grid", sample_id, None)
                namespace = {"__name__": "copied_example"}
                try:
                    source, = source_files_for_sample(sample_id, example)
                    exec(compile(source["code"], source["name"], "exec"), namespace)
                    widget = namespace[root]
                    if root == "grid":
                        widget.sortByColumn(3, Qt.SortOrder.DescendingOrder)
                        self.assertEqual(widget.model().index(0, 0).data(), "4")
                        widget.show()
                        self.app.processEvents()
                        rect = widget.visualRect(widget.model().index(0, 3))
                        point = QPoint(rect.left() + 20, rect.center().y())
                        for accent in ("#287655", "#A14162"):
                            fluentqt.set_widget_theme_overrides(widget, {
                                mode: {"accentDefault": accent} for mode in ("light", "dark", "contrast")
                            })
                            image = widget.viewport().grab().toImage()
                            self.assertEqual(image.pixelColor(point * image.devicePixelRatio()), QColor(accent))
                    elif sample_id == "data-grid-hierarchy":
                        grid = widget.findChild(fluentqt.DataGrid, "projectHierarchyGrid")
                        self.assertNotIn("from fluentqt_gallery", source["code"])
                        self.assertIn("grid.setModel(projects)", example.source)
                        self.assertEqual(grid.currentIndex().data(), "Tables")
                        QTest.keyClick(grid, Qt.Key_Space)
                        self.assertEqual(grid.model().rowCount(), 5)
                    elif sample_id == "data-grid-order-totals":
                        grid = widget.findChild(fluentqt.DataGrid, "orderTotalsGrid")
                        summary = widget.findChild(fluentqt.Label, "orderTotalsSummary")
                        paste_btn = widget.findChild(fluentqt.Button, "orderPasteSampleButton")
                        self.assertIn("$710.50", summary.text())
                        paste_btn.click()
                        self.assertIn("$1473.50", summary.text())
                        self.assertEqual(grid.model().index(0, 3).data(), "$534.00")
                    else:
                        switch = next(s for s in widget.findChildren(fluentqt.ToggleSwitch)
                                      if s.accessibleName() == "1,000 items")
                        switch.setIsOn(False)
                        self.assertTrue(widget.findChild(fluentqt.DataGrid).isShowingPlaceholder())
                finally:
                    if root in namespace:
                        delete_qobject(namespace[root])
                    delete_qobject(example.widget)

    def test_hierarchical_grid_keeps_edits_and_nested_expansion_by_source_row(self):
        from PySide6.QtWidgets import QLineEdit

        panel = build_sample("data-grid", "data-grid-hierarchy").widget
        self.addCleanup(delete_qobject, panel)
        panel.resize(720, panel.sizeHint().height())
        panel.show()
        self.app.processEvents()
        grid = panel.findChild(fluentqt.DataGrid, "projectHierarchyGrid")
        model = grid.model()
        self.assertIsNone(panel.findChild(fluentqt.TreeView))
        self.assertTrue(grid.isCopyMenuEnabled())
        self.assertEqual(model.rowCount(), 7)
        self.assertEqual(model.index(3, 0).data(), "Sorting")
        self.assertIn("level 3", model.index(3, 0).data(Qt.AccessibleTextRole))
        self.assertEqual(grid.editTriggers(), QAbstractItemView.NoEditTriggers)
        self.assertTrue(grid.alternatingRowColors())
        GLV = fluentqt.DataGrid.GridLinesVisibility
        self.assertEqual(grid.gridLinesVisibility(), GLV.Both)
        density = panel.findChild(fluentqt.ComboBox, "hierarchyDensity")
        lines = panel.findChild(fluentqt.ComboBox, "hierarchyGridLines")
        for i, height in enumerate((30, 36, 44)):
            density.setCurrentIndex(i)
            self.assertEqual(grid.rowHeight(0), height)
        for i, mode in enumerate((GLV.None_, GLV.Horizontal, GLV.Vertical, GLV.Both)):
            lines.setCurrentIndex(i)
            self.assertEqual(grid.gridLinesVisibility(), mode)
        panel.findChild(fluentqt.ToggleSwitch, "hierarchyAlternatingRows").setIsOn(False)
        self.assertFalse(grid.alternatingRowColors())

        panel.findChild(fluentqt.ToggleSwitch, "hierarchyEditable").setIsOn(True)
        for column in range(4):
            self.assertEqual(bool(model.index(3, column).flags() & Qt.ItemIsEditable), column in (1, 2))
        grid.setCurrentIndex(model.index(3, 1))
        QTest.keyClick(grid, Qt.Key_F2)
        self.app.processEvents()
        editor = grid.findChild(QLineEdit)
        self.assertIsNotNone(editor)
        editor.setText("Alex")
        QTest.keyClick(editor, Qt.Key_Return)
        self.app.processEvents()
        self.assertEqual(model.index(3, 1).data(), "Alex")

        def click_name(row):
            point = grid.visualRect(model.index(row, 0)).center()
            QTest.mouseClick(grid.viewport(), Qt.LeftButton, Qt.NoModifier, point)

        click_name(2)
        self.assertEqual(model.rowCount(), 5)
        self.assertIn("collapsed", model.index(2, 0).data(Qt.AccessibleTextRole))
        click_name(0)
        self.assertEqual(model.rowCount(), 2)
        click_name(1)
        self.assertEqual(model.index(2, 0).data(), "Search")
        click_name(0)
        self.assertEqual(model.rowCount(), 7)
        self.assertEqual(model.index(3, 0).data(), "Settings")
        grid.setCurrentIndex(model.index(2, 0))
        grid.setLayoutDirection(Qt.RightToLeft)
        QTest.keyClick(grid, Qt.Key_Left)
        self.assertEqual(model.rowCount(), 9)
        self.assertEqual(model.index(3, 1).data(), "Alex")
        QTest.keyClick(grid, Qt.Key_Right)
        self.assertEqual(model.rowCount(), 7)

    def test_atomic_examples_keep_table_and_basic_controls_independent(self):
        from fluentqt_gallery.native_samples import build_native_sample

        for sample_id in ("data-grid-pinned-columns", "data-grid-large-read-only",
                          "data-grid-column-selection", "data-grid-edit-validation",
                          "data-grid-checkable-rows", "data-grid-custom-cells"):
            result = build_native_sample("data-grid", sample_id, None)
            try:
                self.assertIsInstance(result.widget, fluentqt.DataGrid)
                self.assertFalse(result.widget.isScrollChainingEnabled())
                self.assertFalse(result.widget.findChildren(fluentqt.DataGridToolBar))
                self.assertNotIn("DataGridToolBar", result.source)
                if sample_id == "data-grid-pinned-columns":
                    self.assertTrue(result.widget.isColumnPinned(0))
                    self.assertEqual(result.widget.model().rowCount(), 2)
                if sample_id == "data-grid-large-read-only":
                    from PySide6.QtGui import QFontMetricsF
                    model = result.widget.model()
                    metrics = QFontMetricsF(model.index(77, 4).data(Qt.ItemDataRole.FontRole))
                    values = [model.index(row, 4).data() for row in range(77, 80)]
                    self.assertEqual(values, ["119 MB", "120 MB", "121 MB"])
                    self.assertAlmostEqual(metrics.horizontalAdvance(values[0]), metrics.horizontalAdvance(values[1]))
                    self.assertAlmostEqual(metrics.horizontalAdvance(values[1]), metrics.horizontalAdvance(values[2]))
                if sample_id == "data-grid-column-selection":
                    self.assertEqual(result.widget.model().index(0, 0).data(), "Aurora")
                    self.assertEqual(result.widget.horizontalHeader().sortIndicatorOrder(), Qt.SortOrder.AscendingOrder)
                if sample_id == "data-grid-edit-validation":
                    grid = result.widget
                    grid.show()
                    index = grid.model().index(2, 2)
                    grid.setCurrentIndex(index)
                    grid.edit(index)
                    self.app.processEvents()
                    editor = grid.findChild(fluentqt.LineEdit)
                    self.assertIsNotNone(editor)
                    self.assertTrue(editor.isClearButtonEnabled())
                    self.assertTrue(editor.isFrameVisible())
                    self.assertEqual(editor.geometry(), grid.visualRect(index).adjusted(4, 2, -4, -2))
                    editor.setText("Project scope")
                    QTest.keyClick(editor, Qt.Key.Key_Return)
                    self.app.processEvents()
                    self.assertEqual(index.data(), "Project scope")
                elif sample_id == "data-grid-checkable-rows":
                    grid = result.widget
                    self.assertTrue(grid.alternatingRowColors())
                    self.assertEqual(
                        Qt.CheckState(grid.model().index(0, 0).data(Qt.ItemDataRole.CheckStateRole)),
                        Qt.CheckState.Checked,
                    )
                    self.assertEqual(
                        Qt.CheckState(grid.model().index(2, 0).data(Qt.ItemDataRole.CheckStateRole)),
                        Qt.CheckState.PartiallyChecked,
                    )
                    self.assertEqual(
                        Qt.CheckState(grid.model().index(3, 0).data(Qt.ItemDataRole.CheckStateRole)),
                        Qt.CheckState.Unchecked,
                    )
                elif sample_id == "data-grid-custom-cells":
                    grid = result.widget
                    self.assertEqual(grid.model().rowCount(), 5)
                    grid.sortByColumn(3, Qt.SortOrder.DescendingOrder)
                    self.assertEqual(grid.model().index(0, 0).data(), "4")
            finally:
                delete_qobject(result.widget)

        advanced = build_native_sample("data-grid", "data-grid-advanced-options", None)
        try:
            grid = advanced.widget.findChild(fluentqt.DataGrid)
            self.assertIsNotNone(grid)
            self.assertFalse(grid.isScrollChainingEnabled())
            self.assertFalse(advanced.widget.findChildren(fluentqt.DataGridToolBar))
            self.assertNotIn("DataGridToolBar", advanced.source)
            self.assertEqual(grid.verticalHeader().defaultSectionSize(), 30)
            self.assertEqual(
                grid.gridLinesVisibility(),
                fluentqt.DataGrid.GridLinesVisibility.Vertical,
            )
            combos = advanced.widget.findChildren(fluentqt.ComboBox)
            self.assertEqual(len(combos), 2)
            combos[0].setCurrentIndex(2)
            combos[1].setCurrentIndex(3)
            self.assertEqual(grid.verticalHeader().defaultSectionSize(), 44)
            self.assertEqual(
                grid.gridLinesVisibility(),
                fluentqt.DataGrid.GridLinesVisibility.Both,
            )
            switches = advanced.widget.findChildren(fluentqt.ToggleSwitch)
            self.assertEqual(len(switches), 3)
            switches[0].setIsOn(False)
            switches[1].setIsOn(False)
            switches[2].setIsOn(False)
            self.assertFalse(grid.alternatingRowColors())
            self.assertEqual(
                grid.editTriggers(),
                QAbstractItemView.EditTrigger.NoEditTriggers,
            )
            self.assertTrue(grid.isShowingPlaceholder())
        finally:
            delete_qobject(advanced.widget)

        order_totals = build_native_sample("data-grid", "data-grid-order-totals", None)
        try:
            grid = order_totals.widget.findChild(fluentqt.DataGrid, "orderTotalsGrid")
            summary = order_totals.widget.findChild(fluentqt.Label, "orderTotalsSummary")
            paste_btn = order_totals.widget.findChild(fluentqt.Button, "orderPasteSampleButton")
            reset_btn = order_totals.widget.findChild(fluentqt.Button, "orderResetButton")
            self.assertIsNotNone(grid)
            self.assertTrue(grid.isClipboardPasteEnabled())
            self.assertIn("$710.50", summary.text())
            paste_btn.click()
            self.assertIn("$1473.50", summary.text())
            self.assertEqual(grid.model().index(0, 3).data(), "$534.00")
            appended = grid.pasteText("HDMI Adapter\t25.00\t3\nUSB Cable\t10.00\t2", grid.model().index(4, 0))
            self.assertEqual(appended, 6)
            self.assertEqual(grid.model().rowCount(), 6)
            reset_btn.click()
            self.assertEqual(grid.model().rowCount(), 5)
            self.assertIn("$710.50", summary.text())
            proxy = grid.model()
            model = proxy.sourceModel()
            for row in range(model.rowCount()):
                self.assertTrue(model.setData(model.index(row, 2), 0))
            changes = []
            model.dataChanged.connect(lambda first, last, *_: changes.append((first.column(), last.column())))
            price, quantity = model.index(0, 1), model.index(0, 2)
            self.assertFalse(model.setData(price, 0.004))
            self.assertFalse(model.setData(price, 1e308))
            self.assertFalse(model.setData(quantity, 1.5))
            self.assertEqual(changes, [])
            self.assertEqual(summary.text(), "5 line items · Total: $0.00")
            self.assertTrue(model.setData(price, 0.29))
            self.assertEqual(grid.pasteText("3", proxy.mapFromSource(quantity)), 1)
            self.assertEqual(model.index(0, 3).data(), "$0.87")
            self.assertEqual(summary.text(), "5 line items · Total: $0.87")
            self.assertEqual(changes, [(1, 3), (2, 3)])
            self.assertTrue(model.setData(model.index(1, 2), 1))
            self.assertTrue(model.setData(model.index(1, 1), 9e16))
            self.assertTrue(model.setData(model.index(2, 2), 1))
            before = summary.text()
            changes.clear()
            self.assertFalse(model.setData(model.index(1, 2), 2))
            self.assertFalse(model.setData(model.index(2, 1), 5e15))
            self.assertEqual(changes, [])
            self.assertEqual(summary.text(), before)
        finally:
            delete_qobject(order_totals.widget)

        result = build_native_sample("date-time-range-picker", "date-time-range-reporting-periods", None)
        try:
            panel = result.widget
            picker = panel.findChild(fluentqt.DateTimeRangePicker, "reportRangePicker")
            locale_box = panel.findChild(fluentqt.ComboBox, "reportWeekLocale")
            ref_box = panel.findChild(fluentqt.ComboBox, "reportReferenceDate")
            q2_btn = panel.findChild(fluentqt.Button, "reportQuarter2")
            self.assertIsNotNone(picker)
            self.assertEqual(picker.startDateTime().date(), QDate(2025, 10, 13))
            self.assertEqual(picker.endDateTime().date(), QDate(2025, 10, 19))
            locale_box.setCurrentIndex(1)
            self.assertEqual(picker.startDateTime().date(), QDate(2025, 10, 12))
            self.assertEqual(picker.endDateTime().date(), QDate(2025, 10, 18))
            locale_box.setCurrentIndex(0)
            ref_box.setCurrentIndex(1)
            self.assertEqual(picker.startDateTime().date(), QDate(2024, 12, 30))
            self.assertEqual(picker.endDateTime().date(), QDate(2025, 1, 5))
            q2_btn.click()
            self.assertEqual(picker.startDateTime().date(), QDate(2025, 4, 1))
            self.assertEqual(picker.endDateTime().date(), QDate(2025, 6, 30))
            summary = panel.findChild(fluentqt.Label, "reportRangeSummary")
            locale_box.setCurrentIndex(1)
            self.assertEqual(summary.text(), "Range: 2025-04-01 to 2025-06-30 (91 days) · Week starts Sunday")
            day = picker.startDateTime()
            picker.clearStart()
            self.assertTrue(summary.text().startswith("Through 2025-06-30"))
            picker.clear()
            self.assertTrue(summary.text().startswith("Any date"))
            picker.setStartDateTime(day)
            self.assertTrue(summary.text().startswith("From 2025-04-01"))
            picker.setEndDateTime(day)
            self.assertIn("(1 day)", summary.text())
            picker.setEndDateTime(day.addDays(-1))
            self.assertTrue(summary.text().startswith("End precedes start"))
        finally:
            with patch.object(sys, "excepthook") as teardown_error:
                delete_qobject(result.widget)
            teardown_error.assert_not_called()

        result = build_native_sample("tree-select", "tree-select-basic", None)
        try:
            self.assertIsInstance(result.widget, fluentqt.TreeSelect)
            self.assertEqual(result.widget.selectedKeys(), ["client"])
            result.widget.setSelectedKeys(["platform"])
            self.assertEqual(result.widget.selectedKeys(), ["platform"])
            self.assertLessEqual(len(result.source.splitlines()), 25)
        finally:
            delete_qobject(result.widget)

        result = build_native_sample("tag-input", "tag-input-basic", None)
        try:
            self.assertIsInstance(result.widget, fluentqt.TagInput)
            self.assertEqual(result.widget.selectedTexts(), ["Qt"])
            self.assertLessEqual(len(result.source.splitlines()), 10)
        finally:
            delete_qobject(result.widget)

        result = build_native_sample("list-detail-view", "list-detail-basic", None)
        try:
            panel = result.widget
            view = panel.findChild(fluentqt.ListDetailView)
            width = panel.findChild(fluentqt.ComboBox)
            editor = view.findChild(fluentqt.LineEdit)
            editor.setText("Retained draft")
            panel.resize(700, 220)
            panel.show()
            QApplication.processEvents()
            self.assertFalse(view.isCompact())
            width.setCurrentIndex(1)
            QApplication.processEvents()
            self.assertTrue(view.isCompact())
            self.assertTrue(view.listPane().isVisible())
            self.assertFalse(view.detailPane().isVisible())
            buttons = {button.text(): button for button in view.findChildren(fluentqt.Button)}
            buttons["Open meeting note"].click()
            self.assertEqual(view.currentPane(), fluentqt.ListDetailView.Detail)
            self.assertTrue(buttons["Back to notes"].isVisible())
            buttons["Back to notes"].click()
            self.assertEqual(view.currentPane(), fluentqt.ListDetailView.List)
            buttons["Open meeting note"].click()
            self.assertEqual(editor.text(), "Retained draft")
            width.setCurrentIndex(0)
            QApplication.processEvents()
            self.assertFalse(view.isCompact())
            self.assertTrue(view.listPane().isVisible())
            self.assertTrue(view.detailPane().isVisible())
            self.assertFalse(buttons["Back to notes"].isVisible())
            self.assertEqual(editor.text(), "Retained draft")
        finally:
            result.widget.close()
            delete_qobject(result.widget)

    def test_tree_select_project_teams_share_directory_and_paths(self):
        from fluentqt_gallery.native_samples import build_native_sample
        from fluentqt_gallery.native_samples_basic import team_selection_source_files
        result = build_native_sample("tree-select", "tree-select-project-teams", None)
        panel = result.widget
        owner = panel.findChild(fluentqt.TreeSelect, "projectOwningTeam")
        teams = panel.findChild(fluentqt.TreeSelect, "projectCollaboratingTeams")
        try:
            self.assertIs(owner.model(), teams.model())
            self.assertEqual(owner.selectedKeys(), ["client"])
            teams.setSelectedKeys(["product-design", "brand-design"])
            self.assertEqual(teams.selectedCount(), 2)
            self.assertNotEqual(teams.selectedItems()[0]["path"], teams.selectedItems()[1]["path"])
            panel.findChild(fluentqt.CheckBox, "teamReadOnly").setChecked(True)
            self.assertTrue(owner.isReadOnly())
            self.assertTrue(teams.isReadOnly())
            files = team_selection_source_files(result)
            self.assertEqual(len(files), 1)
            self.assertEqual(files[0]["usage_snippet"], result.source)
            self.assertLess(len(result.source.splitlines()), 25)
            namespace = {"__name__": "tree_select_source_test"}
            exec(compile(files[0]["code"], files[0]["name"], "exec"), namespace)
            copied = namespace["root"]
            try:
                copied_owner = copied.findChild(fluentqt.TreeSelect, "projectOwningTeam")
                self.assertEqual(copied_owner.selectedKeys(), ["client"])
            finally:
                with patch("sys.excepthook") as exception_hook:
                    namespace.clear()
                    delete_qobject(copied)
                    QApplication.processEvents()
                    exception_hook.assert_not_called()
        finally:
            panel.close()
            delete_qobject(panel)

    def test_tag_input_project_members_search_and_resolution(self):
        from fluentqt_gallery.native_samples import build_native_sample
        from PySide6.QtTest import QTest
        result = build_native_sample("tag-input", "tag-input-project-members", None)
        panel = result.widget
        panel.resize(440, 400)
        panel.show()
        panel.activateWindow()
        box = panel.findChild(fluentqt.TagInput, "projectMemberInput")
        try:
            box.setFocus()
            QApplication.processEvents()
            self.assertEqual(box.selectedKeys(), ["chen-design", "lin"])
            self.assertEqual(box.selectedTexts(), ["Chen Chen · Design team", "Lin Xiao"])
            box.setText("Chen Chen")
            box.requestSuggestions()
            self.assertTrue(_wait_until(lambda: box.loadState() == fluentqt.AutoSuggestBox.LoadState.Ready))
            self.assertEqual(box.suggestionCount(), 2)
            QTest.keyClick(box, Qt.Key_Down)
            self.assertEqual(box.selectedCount(), 2)
            QTest.keyClick(box, Qt.Key_Return)
            self.assertEqual(box.selectedKeys(), ["chen-design", "lin", "chen-dev"])
            self.assertEqual(box.selectedTexts(), ["Chen Chen · Design team", "Lin Xiao", "Chen Chen · Engineering team"])
            self.assertEqual(box.text(), "")
            box.tokensSubmitted.emit(["alex@example.com", "alex@example.com", "unknown@example.com"])
            self.assertEqual(box.selectedCount(), 4)
            self.assertEqual(box.text(), "unknown@example.com")
            box.removeItem("chen-dev")
            box.tokensSubmitted.emit(["chen.dev@example.com"])
            self.assertEqual(box.selectedTexts()[-1], "Chen Chen · Engineering team")
            box.cancelSuggestions()
            panel.findChild(fluentqt.CheckBox, "tagFailNext").setChecked(True)
            box.setText("wang")
            box.requestSuggestions()
            self.assertTrue(_wait_until(lambda: box.loadState() == fluentqt.AutoSuggestBox.LoadState.Failed))
            self.assertEqual(box.selectedCount(), 4)
            box.retrySuggestions()
            self.assertTrue(_wait_until(lambda: box.loadState() == fluentqt.AutoSuggestBox.LoadState.Ready))
            self.assertEqual(box.suggestionCount(), 1)
            box.setMaximumWidth(280)
            panel.resize(320, 400)
            QApplication.processEvents()
            self.assertEqual(box.selectedCount(), 4)
            self.assertLessEqual(box.width(), 280)
        finally:
            panel.close()
            delete_qobject(panel)

    def test_async_search_pages_retry_and_stale_results(self):
        from fluentqt_gallery.native_samples import build_native_sample
        result = build_native_sample("auto-suggest-box", "auto-suggest-box-async", None)
        panel = result.widget
        panel.resize(480, 420)
        panel.show()
        box = panel.findChild(fluentqt.AutoSuggestBox, "asyncProjectSearch")
        State = fluentqt.AutoSuggestBox.LoadState
        try:
            box.setFocus()
            box.setText("A")
            box.requestSuggestions()
            box.setText("Canvas")
            box.requestSuggestions()
            self.assertTrue(_wait_until(
                lambda: panel.property("staleResponsesIgnored") == 1 and box.loadState() == State.Ready
            ))
            self.assertEqual(box.suggestionCount(), 2)
            self.assertEqual(box.suggestionModel().index(0, 0).data(), "Canvas")
            box.setText("Aurora")
            box.requestSuggestions()
            self.assertTrue(_wait_until(lambda: box.suggestionCount() == 4))
            self.assertTrue(box.hasMoreSuggestions())
            box.loadMoreSuggestions()
            self.assertEqual(box.suggestionCount(), 4)
            self.assertTrue(_wait_until(lambda: box.suggestionCount() == 8))
            self.assertFalse(box.hasMoreSuggestions())
            box.cancelSuggestions()
            panel.findChild(fluentqt.CheckBox, "asyncFailNext").setChecked(True)
            box.setText("Canvas")
            box.requestSuggestions()
            self.assertTrue(_wait_until(lambda: box.loadState() == State.Failed))
            box.retrySuggestions()
            self.assertTrue(_wait_until(lambda: box.loadState() == State.Ready))
            self.assertEqual(box.suggestionCount(), 2)
            box.setText("zzz")
            box.requestSuggestions()
            self.assertTrue(_wait_until(lambda: box.loadState() == State.Ready))
            self.assertEqual(box.suggestionCount(), 0)
            box.setText("A")
            box.requestSuggestions()
            box.cancelSuggestions()
            self.assertTrue(_wait_until(lambda: panel.property("staleResponsesIgnored") == 2))
            self.assertFalse(box.isSuggestionListOpen())
            self.assertEqual(box.suggestionCount(), 0)
        finally:
            panel.close()
            delete_qobject(panel)

    def test_list_detail_file_browser_preserves_live_state(self):
        from fluentqt_gallery.native_samples import build_native_sample
        from fluentqt_gallery.native_samples_layout import file_browser_source_files
        result = build_native_sample("list-detail-view", "list-detail-file-browser", None)
        panel = result.widget
        panel.resize(840, 440)
        panel.show()
        panel.activateWindow()
        QApplication.processEvents()
        view = panel.findChild(fluentqt.ListDetailView, "fileBrowserLayout")
        files = panel.findChild(fluentqt.ListView, "fileBrowserList")
        editor = panel.findChild(fluentqt.TextEdit, "fileBrowserEditor")
        narrow = panel.findChild(fluentqt.Button, "fileBrowserNarrow")
        back = panel.findChild(fluentqt.Button, "fileBrowserBack")
        files.setCurrentIndex(files.model().index(20, 0))
        files.verticalScrollBar().setValue(300)
        offset = files.verticalScrollBar().value()
        editor.setPlainText("A draft across layouts")
        narrow.click()
        QApplication.processEvents()
        self.assertTrue(view.isCompact())
        self.assertTrue(back.isVisible())
        back.click()
        QApplication.processEvents()
        self.assertEqual(files.currentIndex().row(), 20)
        self.assertEqual(files.verticalScrollBar().value(), offset)
        from PySide6.QtTest import QTest
        files.setFocus()
        QTest.keyClick(files, Qt.Key_Return)
        QApplication.processEvents()
        self.assertEqual(view.currentPane(), fluentqt.ListDetailView.Pane.Detail)
        narrow.click()
        QApplication.processEvents()
        self.assertFalse(view.isCompact())
        self.assertEqual(editor.toPlainText(), "A draft across layouts")
        self.assertEqual(files.model().index(20, 0).data(Qt.UserRole), "A draft across layouts")
        source = file_browser_source_files(result)[0]
        self.assertIn("class FileBrowserSample", source["code"])
        self.assertIn("setCompactThreshold(640)", source["usage_snippet"])
        panel.close()
        delete_qobject(panel)

    def test_file_browser_search_create_and_save_keep_the_draft(self):
        from fluentqt_gallery.native_samples import build_native_sample
        from PySide6.QtGui import QTextCursor
        result = build_native_sample("list-detail-view", "list-detail-file-browser", None)
        panel = result.widget
        panel.resize(960, 644)
        panel.show()
        QApplication.processEvents()
        files = panel.findChild(fluentqt.ListView, "fileBrowserList")
        editor = panel.findChild(fluentqt.TextEdit, "fileBrowserEditor")
        search = panel.findChild(fluentqt.LineEdit, "fileBrowserSearch")
        save = panel.findChild(fluentqt.Button, "fileBrowserSave")
        create = panel.findChild(fluentqt.Button, "fileBrowserNew")
        self.assertEqual(files.currentIndex().data(), "layout-notes.md")
        self.assertFalse(editor.isAutoResizeEnabled())
        self.assertFalse(editor.isFrameVisible())
        editor.setPlainText("A searchable draft")
        cursor = editor.textCursor()
        cursor.setPosition(2)
        cursor.setPosition(12, QTextCursor.KeepAnchor)
        editor.setTextCursor(cursor)
        search.setText("LAYOUT")
        self.assertEqual(files.model().rowCount(), 1)
        search.setText("missing file")
        self.assertEqual(files.model().rowCount(), 0)
        self.assertEqual(editor.toPlainText(), "A searchable draft")
        search.clear()
        self.assertEqual(files.currentIndex().data(), "layout-notes.md")
        self.assertEqual(editor.textCursor().selectedText(), "searchable")
        save.click()
        self.assertFalse(save.isEnabled())
        self.assertEqual(files.currentIndex().data(Qt.UserRole + 1), "Just now")
        count = files.model().rowCount()
        create.click()
        self.assertEqual(files.model().rowCount(), count + 1)
        self.assertEqual(files.currentIndex().data(), "untitled-1.md")
        self.assertTrue(save.isEnabled())
        files.setCurrentIndex(files.model().index(2, 0))
        self.assertEqual(editor.toPlainText(), "A searchable draft")
        files.setCurrentIndex(files.model().index(0, 0))
        self.assertTrue(editor.isReadOnly())
        self.assertFalse(save.isEnabled())
        panel.close()
        delete_qobject(panel)

    def test_runtime_package_matches_gallery_sources(self):
        stale_files = [
            source.name
            for source in sorted(SOURCE_PACKAGE_DIR.glob("*.py"))
            if not (RUNTIME_PACKAGE_DIR / source.name).is_file()
            or (RUNTIME_PACKAGE_DIR / source.name).read_bytes()
            != source.read_bytes()
        ]
        self.assertEqual(
            stale_files,
            [],
            "PySide6 Gallery build package is stale; rebuild the configured "
            "PySide6 tree before running Gallery tests",
        )

    @classmethod
    def setUpClass(cls):
        global _TEST_APPLICATION
        _TEST_APPLICATION = QApplication.instance() or QApplication([])
        _prepare_qml_bridge_application()
        cls.app = _TEST_APPLICATION
        cls.app.setProperty("fluentqtGalleryAutomated", True)
        if not fluentqt.initialize_resources():
            raise RuntimeError("FluentQt resources could not be initialized")
        cls.app.setFont(fluentqt.font_for_role(fluentqt.FontRole.Body))
        initialize_headless_test_fixed_font(cls.app)

    def setUp(self):
        # These are native 2D shell checks; the Spatial suite owns GPU presentation.
        gallery_settings_module.gallery_settings().set_spatial_mode_enabled(False)

    def tearDown(self):
        QApplication.processEvents()
        QCoreApplication.sendPostedEvents(None, QEvent.DeferredDelete)
        QApplication.processEvents()

    def test_contract_exactly_matches_the_public_binding(self):
        manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
        self.assertEqual(catalog_coverage_errors(manifest["classes"]), [])
        self.assertEqual(runtime_catalog_errors(), [])
        components = [c for c in CONTRACT["components"]
                      if (SPATIAL_AVAILABLE or c["category_id"] != "spatial")
                      and (CHART_TOOLS_AVAILABLE or c["category_id"] != "chart-tools")
                      and (QML_BRIDGE_AVAILABLE or c["category_id"] != "qml-bridge")]
        categories = [c for c in CONTRACT["categories"]
                      if (SPATIAL_AVAILABLE or c["id"] != "spatial")
                      and (CHART_TOOLS_AVAILABLE or c["id"] != "chart-tools")
                      and (QML_BRIDGE_AVAILABLE or c["id"] != "qml-bridge")]
        hidden = {c["id"] for c in CONTRACT["categories"] if c not in categories}
        if not any(c["plugin"] for c in categories):
            hidden.add("plugins")
        for route in CONTRACT["routes"]:
            if route["parent_id"] in hidden:
                hidden.add(route["id"])
        routes = [r for r in CONTRACT["routes"] if r["id"] not in hidden]
        self.assertEqual([(entry.route_id, entry.name) for entry in ENTRIES],
                         [(c["id"], c["api_type"]) for c in components])
        self.assertEqual([route.id for route in ROUTES], [r["id"] for r in routes])
        self.assertEqual([category.id for category in CATEGORIES], [c["id"] for c in categories])
        self.assertEqual(len({route.id for route in ROUTES}), len(ROUTES))
        self.assertEqual(len({entry.route_id for entry in ENTRIES}), len(ENTRIES))
        self.assertEqual(
            [(entry.route_id, sample.id) for entry in ENTRIES for sample in entry.samples],
            [(c["id"], sample["id"]) for c in components for sample in c["samples"]])

    def test_support_types_are_explicit_and_embedded_in_real_samples(self):
        self.assertEqual(SUPPORT_TYPES, EXPECTED_SUPPORT_TYPES)
        routed_types = {entry.name for entry in ENTRIES}
        self.assertTrue(routed_types.isdisjoint(SUPPORT_TYPES))
        for entry in ENTRIES:
            self.assertFalse(entry.support_type)

    def test_route_normalization_uses_native_route_ids(self):
        self.assertEqual(normalize_route("Button"), "button")
        self.assertEqual(normalize_route("button"), "button")
        self.assertEqual(normalize_route("basic-input"), "basic-input")
        self.assertEqual(normalize_route("home"), "home")
        self.assertEqual(normalize_route("component/Button"), "button")
        self.assertEqual(normalize_route("category/basic-input"), "basic-input")

    def test_high_contrast_cli_theme_uses_the_effective_canvas_token(self):
        self.assertEqual(
            parse_args(["--theme", "high-contrast"]).theme,
            "high-contrast",
        )
        original_theme = fluentqt.current_theme()
        self.addCleanup(fluentqt.set_theme, original_theme)
        window = GalleryWindow(startup_visuals=False)
        original_mode = int(window._settings.theme_mode)
        try:
            window._set_theme_mode(3)
            self.assertEqual(
                _snapshot_canvas_color(window),
                QColor(_theme_tokens(window)["bgCanvas"]),
            )
            self.assertEqual(_snapshot_canvas_color(window).name(), "#000000")
        finally:
            window._set_theme_mode(original_mode)
            window.close()
            window.deleteLater()

    def test_navigation_icons_use_native_optical_alias_resolution(self):
        native_catalog_path = (
            Path(__file__).resolve().parents[4]
            / "res"
            / "icons"
            / "FluentQtIcons.json"
        )
        native_catalog = json.loads(
            native_catalog_path.read_text(encoding="utf-8")
        )
        expected = {
            0xE80F: "ic_fluent_home_16_regular",
            0xE80A: "ic_fluent_grid_16_regular",
            0xE972: "ic_fluent_chevron_down_16_regular",
            0xE713: "ic_fluent_settings_16_regular",
        }
        for semantic_codepoint, native_name in expected.items():
            with self.subTest(codepoint=hex(semantic_codepoint)):
                self.assertEqual(
                    ord(_direct_icon_glyph(chr(semantic_codepoint), 16)),
                    native_catalog[native_name],
                )

    def test_qt62_font_flags_and_context_timer_compatibility(self):
        font = _direct_icon_font(16)
        self.assertIsInstance(font.styleStrategy(), QFont.StyleStrategy)
        self.assertTrue(
            font.styleStrategy()
            & QFont.StyleStrategy.NoSubpixelAntialias
        )

        context = QWidget()
        fired = []
        timer = _single_shot(0, context, lambda: fired.append(True))
        self.assertIs(timer.parent(), context)
        _qwait(1)
        QApplication.processEvents()
        self.assertEqual(fired, [True])
        context.deleteLater()
        QApplication.processEvents()

    def test_window_placement_matches_native_logical_screen_contract(self):
        self.assertEqual(
            effective_minimum_size(QSize(1920, 1080)), QSize(460, 500)
        )
        self.assertEqual(
            effective_minimum_size(QSize(640, 360)), QSize(460, 360)
        )
        # Interface zoom keeps the native minimum: 460 x 500 at 150% is
        # 307 x 334 logical pixels.
        self.assertEqual(
            effective_minimum_size(QSize(1920, 1080), 150), QSize(307, 334)
        )
        self.assertEqual(
            effective_minimum_size(QSize(1920, 1080), 50), QSize(920, 1000)
        )
        self.assertEqual(
            effective_minimum_size(QSize(800, 600), 50), QSize(800, 600)
        )
        self.assertEqual(
            recommended_initial_size(QSize(3840, 2160)), QSize(1440, 900)
        )
        self.assertEqual(
            recommended_initial_size(QSize(1920, 1080)), QSize(1382, 842)
        )
        self.assertEqual(
            recommended_initial_size(QSize(1280, 720)), QSize(922, 600)
        )
        self.assertEqual(
            recommended_initial_size(QSize(640, 360)), QSize(640, 360)
        )
        available = QRect(0, 0, 1280, 720)
        self.assertEqual(
            constrain_geometry(
                QRect(-200, -100, 1600, 900),
                available,
                QSize(460, 500),
            ),
            available,
        )
        self.assertEqual(
            constrain_geometry(
                QRect(1800, 1000, 900, 600),
                available,
                QSize(460, 500),
            ),
            QRect(380, 120, 900, 600),
        )
        saved = QRect(100, 80, 900, 600)
        self.assertEqual(
            restored_geometry(saved, available, QSize(460, 500)), saved
        )
        self.assertEqual(
            restored_geometry(
                QRect(0, 0, 640, 480),
                QRect(0, 0, 1920, 1080),
                QSize(460, 500),
            ),
            QRect(349, 119, 1382, 842),
        )

    def test_interface_zoom_steps_through_browser_levels(self):
        self.assertEqual(
            LEVELS, (50, 67, 75, 80, 90, 100, 110, 125, 150, 175, 200)
        )
        self.assertEqual(nearest_level(DEFAULT_PERCENT), 100)
        self.assertEqual(nearest_level(112), 110)
        self.assertEqual(nearest_level(0), LEVELS[0])
        self.assertEqual(nearest_level(1000), LEVELS[-1])
        self.assertEqual(zoomed_in(100), 110)
        self.assertEqual(zoomed_in(112), 125)
        self.assertEqual(zoomed_in(LEVELS[-1]), LEVELS[-1])
        self.assertEqual(zoomed_out(100), 90)
        self.assertEqual(zoomed_out(LEVELS[0]), LEVELS[0])

    def test_interface_zoom_setting_snaps_persists_and_reloads(self):
        with TemporaryDirectory() as temporary_dir:
            path = Path(temporary_dir) / "config.ini"
            with (
                patch.object(
                    gallery_settings_module,
                    "persistence_available",
                    return_value=True,
                ),
                patch.object(
                    gallery_settings_module,
                    "config_file_path",
                    return_value=path,
                ),
            ):
                persisted = QSettings(str(path), QSettings.IniFormat)
                persisted.clear()
                persisted.setValue("settings/interfaceZoomPercent", 130)
                persisted.sync()

                first = gallery_settings_module.GallerySettings()
                emitted: list[int] = []
                first.interfaceZoomPercentChanged.connect(emitted.append)
                try:
                    self.assertEqual(first.interface_zoom_percent, 125)
                    first.set_interface_zoom_percent(125)
                    self.assertEqual(emitted, [])
                    first.set_interface_zoom_percent(112)
                    self.assertEqual(first.interface_zoom_percent, 110)
                    self.assertEqual(emitted, [110])
                    persisted.sync()
                    self.assertEqual(
                        int(persisted.value("settings/interfaceZoomPercent")),
                        110,
                    )
                finally:
                    first._system_theme_poll.stop()
                    first.deleteLater()
                    QApplication.processEvents()

                reloaded = gallery_settings_module.GallerySettings()
                try:
                    self.assertEqual(reloaded.interface_zoom_percent, 110)
                finally:
                    reloaded._system_theme_poll.stop()
                    reloaded.deleteLater()
                    QApplication.processEvents()

    def test_interface_zoom_restart_reuses_geometry_at_its_applied_scale(self):
        script = r'''
import json, sys
from pathlib import Path
from unittest.mock import patch
from PySide6.QtCore import QCoreApplication, QStandardPaths
from PySide6.QtWidgets import QApplication, QWidget
import fluentqt
from fluentqt_gallery import settings as settings_module
from fluentqt_gallery.identity import APPLICATION_NAME, ORGANIZATION_NAME
from fluentqt_gallery.interface_zoom import prepare_interface_zoom, applied_zoom_percent
from fluentqt_gallery.window_placement import GalleryWindowPlacement
QStandardPaths.setTestModeEnabled(True)
QCoreApplication.setApplicationName(APPLICATION_NAME)
QCoreApplication.setOrganizationName(ORGANIZATION_NAME)
with patch.object(settings_module, 'config_file_path', return_value=Path(sys.argv[1])):
    assert prepare_interface_zoom(settings_module.stored_interface_zoom_percent() / 100.0)
    fluentqt.prepare_high_dpi_application()
    app = QApplication([])
    settings = settings_module.GallerySettings()
    window = QWidget()
    placement = GalleryWindowPlacement(window, settings, window)
    placement.restore()
    settings.set_interface_zoom_percent(int(sys.argv[2]))
    placement.save_now()
    print(json.dumps({'applied': applied_zoom_percent(),
                      'saved_scale': settings.window_geometry_zoom_percent,
                      'width': window.width(), 'height': window.height()}))
'''
        with TemporaryDirectory() as temporary:
            path = Path(temporary) / "config.ini"
            storage = QSettings(str(path), QSettings.IniFormat)
            storage.setValue("settings/interfaceZoomPercent", 150)
            storage.setValue("window/normalGeometry", QRect(40, 40, 640, 500))
            storage.setValue("window/zoomPercent", 100)
            storage.sync()
            for applied, pending in ((150, 200), (200, 100), (100, 100)):
                result = subprocess.run(
                    [sys.executable, "-c", script, str(path), str(pending)],
                    env=dict(os.environ, QT_SCALE_FACTOR="1"),
                    capture_output=True, text=True, timeout=30, check=False,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                report = json.loads(result.stdout)
                self.assertEqual(report["applied"], applied)
                self.assertEqual(report["saved_scale"], applied)
                self.assertAlmostEqual(report["width"] * applied / 100.0, 640, delta=2)
                self.assertAlmostEqual(report["height"] * applied / 100.0, 500, delta=2)

    def test_interface_zoom_rescales_content_without_resizing_native_window(self):
        self.assertTrue(supports_live_interface_zoom(),
                        "The live zoom lane requires matching Qt private headers.")

        settings = gallery_settings_module.gallery_settings()
        saved_percent = settings.interface_zoom_percent
        settings.set_interface_zoom_percent(DEFAULT_PERCENT)

        def restore_zoom():
            apply_interface_zoom(1.0)
            settings.set_interface_zoom_percent(saved_percent)

        self.addCleanup(restore_zoom)
        window = GalleryWindow(startup_visuals=False)
        self.addCleanup(window.deleteLater)
        self.addCleanup(window.close)
        window.resize(1000, 700)
        window.show()
        self.assertTrue(QTest.qWaitForWindowExposed(window))
        self.assertEqual(window.minimumSize(), QSize(460, 500))

        zoom_in = window.findChild(QAction, "galleryZoomInAction")
        actual_size = window.findChild(QAction, "galleryActualSizeAction")
        self.assertIsNotNone(zoom_in)
        self.assertIsNotNone(actual_size)
        self.assertIn(
            QKeySequence(Qt.CTRL | Qt.Key_Equal), zoom_in.shortcuts()
        )

        dpr = window.windowHandle().devicePixelRatio()
        logical = window.size()
        device = QSize(
            round(logical.width() * dpr), round(logical.height() * dpr)
        )

        zoom_in.trigger()
        self.assertEqual(settings.interface_zoom_percent, 110)
        self.assertTrue(
            _wait_until(lambda: window.width() < logical.width())
        )
        self.assertAlmostEqual(
            window.windowHandle().devicePixelRatio(), dpr * 1.1, places=3
        )
        zoomed_dpr = window.windowHandle().devicePixelRatio()
        self.assertLessEqual(
            abs(window.width() * zoomed_dpr - device.width()), zoomed_dpr
        )
        self.assertLessEqual(
            abs(window.height() * zoomed_dpr - device.height()), zoomed_dpr
        )
        # 460 x 500 native pixels at 110%: ceil(460 / 1.1) x ceil(500 / 1.1).
        self.assertEqual(window.minimumSize(), QSize(419, 455))

        # A zoom command opens the transient zoom bubble without taking focus
        # or adding a title-bar chip.
        self.assertIsNone(window.findChild(QWidget, "GalleryTitleBar.ZoomButton"))
        bubble = window.findChild(QWidget, "galleryInterfaceZoomBubble")
        self.assertIsNotNone(bubble)
        self.assertTrue(bubble.isOpen())
        focused = QApplication.focusWidget()
        self.assertFalse(focused is bubble or (focused is not None and bubble.isAncestorOf(focused)))
        level = bubble.findChild(QWidget, "galleryZoomLevelLabel")
        zoom_in_button = bubble.findChild(QWidget, "galleryZoomInButton")
        reset = bubble.findChild(QWidget, "galleryZoomResetButton")
        self.assertEqual(level.text(), "110%")
        self.assertTrue(reset.isEnabled())
        self.assertTrue(bubble.findChild(QWidget, "galleryZoomRestartHint").isHidden())
        # The visible card sits below the title bar at the trailing edge.
        margins = bubble.contentsMargins()
        card_top_left = bubble.mapTo(window, QPoint(margins.left(), margins.top()))
        card_width = bubble.width() - margins.left() - margins.right()
        self.assertEqual(card_top_left.y(), TITLE_BAR_HEIGHT + 4)
        self.assertEqual(card_top_left.x() + card_width, window.width() - 12)

        zoom_in_button.click()
        self.assertEqual(settings.interface_zoom_percent, 125)
        self.assertEqual(level.text(), "125%")
        reset.click()
        self.assertEqual(settings.interface_zoom_percent, 100)
        self.assertTrue(_wait_until(lambda: window.size() == logical))
        self.assertAlmostEqual(
            window.windowHandle().devicePixelRatio(), dpr, places=3
        )
        self.assertEqual(window.minimumSize(), QSize(460, 500))
        self.assertEqual(level.text(), "100%")
        self.assertFalse(reset.isEnabled())

        actual_size.trigger()
        self.assertEqual(settings.interface_zoom_percent, 100)
        self.assertTrue(bubble.isOpen())
        # The bubble closes on its own once zooming stops.
        self.assertTrue(_wait_until(lambda: not bubble.isOpen(), 5000))

    def test_gallery_rejects_a_binding_without_live_zoom_before_startup(self):
        from fluentqt_gallery import app as app_module
        from fluentqt_gallery import interface_zoom as zoom_module

        error = io.StringIO()
        with patch.object(zoom_module, "supports_live_interface_zoom", return_value=False), \
                patch.object(app_module, "QApplication") as application, \
                patch("sys.stderr", error):
            self.assertEqual(app_module.main(["--verify-catalog"]), 1)
        application.assert_not_called()
        self.assertIn("matching Qt private development headers", error.getvalue())
        self.assertIn("FLUENT_QT_BUILD_PYSIDE6_GALLERY=ON", error.getvalue())

    def test_interface_zoom_bubble_never_commits_the_active_editor(self):
        from fluentqt_gallery.interface_zoom_controller import GalleryInterfaceZoomController

        class Editor(fluentqt.LineEdit):
            focus_outs = 0

            def focusOutEvent(self, event):
                self.focus_outs += 1
                super().focusOutEvent(event)

        settings = gallery_settings_module.gallery_settings()
        saved_percent = settings.interface_zoom_percent
        self.addCleanup(lambda: settings.set_interface_zoom_percent(saved_percent))
        self.addCleanup(lambda: apply_interface_zoom(1.0))
        settings.set_interface_zoom_percent(DEFAULT_PERCENT)
        window = QWidget()
        self.addCleanup(window.deleteLater)
        self.addCleanup(window.close)
        editor = Editor(window)
        layout = QVBoxLayout(window)
        layout.addWidget(editor)
        controller = GalleryInterfaceZoomController(window, settings)
        window.show()
        window.activateWindow()
        editor.setFocus()
        self.assertTrue(_wait_until(lambda: QApplication.focusWidget() is editor))
        QTest.keyClicks(editor, "unfinished value")
        finished = QSignalSpy(editor.editingFinished)
        editor.focus_outs = 0
        for command in (controller.reset_zoom, controller.zoom_in, controller.zoom_out):
            command()
            _qwait(30)
            self.assertIs(QApplication.focusWidget(), editor)
            self.assertEqual(editor.focus_outs, 0)
            self.assertEqual(finished.count(), 0)
            controller._bubble.setAnimationEnabled(False)
            controller._bubble.close()
        self.assertEqual(editor.text(), "unfinished value")
        self.assertEqual(editor.focus_outs, 0)
        self.assertEqual(finished.count(), 0)

    def test_interface_zoom_uses_legacy_accessibility_announcement(self):
        from fluentqt import _qt_widgets
        from fluentqt_gallery.interface_zoom_controller import GalleryInterfaceZoomController

        settings = gallery_settings_module.gallery_settings()
        saved_percent = settings.interface_zoom_percent
        self.addCleanup(lambda: settings.set_interface_zoom_percent(saved_percent))
        settings.set_interface_zoom_percent(DEFAULT_PERCENT)
        window = QWidget()
        self.addCleanup(window.deleteLater)
        self.addCleanup(window.close)
        controller = GalleryInterfaceZoomController(window, settings)
        window.show()
        self.assertTrue(QTest.qWaitForWindowExposed(window))

        # A zoom command must still notify assistive technology on Qt versions
        # without AnnouncementEvent. The shared adapter owns that fallback.
        with patch.object(_qt_widgets, "_QtGui", SimpleNamespace()), \
                patch.object(_qt_widgets.QAccessible, "updateAccessibility") as announce:
            controller.reset_zoom()
            announce.assert_called_once()
            event = announce.call_args.args[0]
            self.assertEqual(event.type(), _qt_widgets.QAccessible.Event.Alert)
            self.assertIs(event.object(), controller._bubble)

    def test_interface_zoom_bubble_follows_limits(self):
        self.assertTrue(supports_live_interface_zoom(),
                        "The live zoom lane requires matching Qt private headers.")

        settings = gallery_settings_module.gallery_settings()
        saved_percent = settings.interface_zoom_percent
        settings.set_interface_zoom_percent(DEFAULT_PERCENT)

        def restore_zoom():
            apply_interface_zoom(1.0)
            settings.set_interface_zoom_percent(saved_percent)

        self.addCleanup(restore_zoom)
        window = GalleryWindow(startup_visuals=False)
        self.addCleanup(window.deleteLater)
        self.addCleanup(window.close)
        window.resize(1000, 700)
        window.show()
        self.assertTrue(QTest.qWaitForWindowExposed(window))

        # Zooming past either end keeps the limit, still shows it, and
        # disables the step toward that end.
        settings.set_interface_zoom_percent(LEVELS[-1])
        window.findChild(QAction, "galleryZoomInAction").trigger()
        self.assertEqual(settings.interface_zoom_percent, LEVELS[-1])
        bubble = window.findChild(QWidget, "galleryInterfaceZoomBubble")
        level = bubble.findChild(QWidget, "galleryZoomLevelLabel")
        self.assertEqual(level.text(), "{0}%".format(LEVELS[-1]))
        self.assertFalse(bubble.findChild(QWidget, "galleryZoomInButton").isEnabled())
        self.assertTrue(bubble.findChild(QWidget, "galleryZoomResetButton").isEnabled())

        settings.set_interface_zoom_percent(LEVELS[0])
        window.findChild(QAction, "galleryZoomOutAction").trigger()
        self.assertEqual(settings.interface_zoom_percent, LEVELS[0])
        self.assertEqual(level.text(), "{0}%".format(LEVELS[0]))
        self.assertFalse(bubble.findChild(QWidget, "galleryZoomOutButton").isEnabled())
        self.assertTrue(bubble.findChild(QWidget, "galleryZoomInButton").isEnabled())
        settings.set_interface_zoom_percent(DEFAULT_PERCENT)

    def test_interface_zoom_coalesces_spatial_commands_without_scaling_panels(self):
        from fluentqt_gallery import interface_zoom_controller as zoom

        class Projection(QWidget):
            available = True

            def is_presenting(self):
                return self.available

            def set_zoom_commit_active(self, active):
                commits.append(active)

        commits = []
        window = QWidget()
        self.addCleanup(delete_qobject, window)
        window._spatial_controller = spatial = Projection(window)
        with patch.object(gallery_settings_module, "persistence_available", return_value=False), \
                patch.object(zoom, "applied_zoom_percent", return_value=100), \
                patch.object(zoom, "supports_live_interface_zoom", return_value=True), \
                patch.object(zoom, "queue_interface_zoom") as queue, \
                patch.object(zoom, "apply_interface_zoom", return_value=True) as apply:
            settings = gallery_settings_module.GallerySettings()
            self.addCleanup(delete_qobject, settings)
            settings.set_interface_zoom_percent(100)
            controller = zoom.GalleryInterfaceZoomController(window, settings)
            controller._zoom_command = True
            timer = controller._spatial_zoom_timer
            self.assertEqual(timer.timerType(), Qt.PreciseTimer)
            self.assertTrue(timer.isSingleShot())
            self.assertEqual(timer.interval(), 110)
            settings.set_interface_zoom_percent(110)
            settings.set_interface_zoom_percent(125)
            self.assertTrue(timer.isActive())
            controller._commit_zoom(110)
            controller._commit_zoom(125)
            settings.set_interface_zoom_percent(100)
            self.assertFalse(timer.isActive())
            apply.assert_not_called()
            self.assertEqual(commits, [])

            settings.set_interface_zoom_percent(90)
            settings.set_interface_zoom_percent(80)
            self.assertTrue(timer.isActive())
            self.assertEqual(commits, [])
            self.assertTrue(_wait_until(lambda: not timer.isActive()))
            apply.assert_called_once_with(.8)
            self.assertEqual(commits, [True, False])
            queue.assert_not_called()

            settings.set_interface_zoom_percent(110)
            controller._zoom_command = False
            apply.return_value = False
            settings.set_interface_zoom_percent(125)
            self.assertFalse(timer.isActive())
            apply.assert_called_with(1.25)
            self.assertEqual(commits, [True, False, True, False])
            controller._zoom_command = True
            spatial.available = False
            settings.set_interface_zoom_percent(150)
            queue.assert_called_once_with(window, 150, controller)

    def test_interface_zoom_without_private_headers_is_pending_until_restart(self):
        from fluentqt_gallery import interface_zoom_controller as controller_module
        settings = gallery_settings_module.gallery_settings()
        saved_percent = settings.interface_zoom_percent
        settings.set_interface_zoom_percent(100)
        apply_interface_zoom(1.0)
        with patch.object(controller_module, "supports_live_interface_zoom", return_value=False), \
                patch.object(controller_module, "apply_interface_zoom") as live_apply:
            window = GalleryWindow(startup_visuals=False)
            try:
                window.resize(700, 600)
                window.show()
                self.assertTrue(QTest.qWaitForWindowExposed(window))
                size, minimum = window.size(), window.minimumSize()
                dpr = window.windowHandle().devicePixelRatio()
                window.findChild(QAction, "galleryZoomInAction").trigger()
                self.assertEqual(settings.interface_zoom_percent, 110)
                self.assertEqual(applied_zoom_percent(), 100)
                self.assertEqual(window.size(), size)
                self.assertEqual(window.minimumSize(), minimum)
                self.assertEqual(window.windowHandle().devicePixelRatio(), dpr)
                bubble = window.findChild(QWidget, "galleryInterfaceZoomBubble")
                self.assertTrue(bubble.isOpen())
                level = bubble.findChild(QWidget, "galleryZoomLevelLabel")
                hint = bubble.findChild(QWidget, "galleryZoomRestartHint")
                self.assertEqual(level.text(), "110%")
                self.assertFalse(hint.isHidden())
                settings.set_window_placement(window.geometry(), window.screen().name(), False)
                self.assertEqual(settings.window_geometry_zoom_percent, 100)
                window.findChild(QAction, "galleryActualSizeAction").trigger()
                self.assertEqual(level.text(), "100%")
                self.assertTrue(hint.isHidden())
                live_apply.assert_not_called()
            finally:
                window.close()
                with patch.object(sys, "excepthook") as unhandled:
                    delete_qobject(window)
                unhandled.assert_not_called()
                settings.set_interface_zoom_percent(saved_percent)

    def test_zoomed_maximized_window_saves_scaled_restore_geometry(self):
        from fluentqt_gallery.window_placement import GalleryWindowPlacement
        self.assertTrue(supports_live_interface_zoom())
        settings = gallery_settings_module.GallerySettings()
        window = QWidget()
        placement = GalleryWindowPlacement(window, settings, window)
        try:
            apply_interface_zoom(1.0)
            window.resize(640, 600)
            window.show()
            self.assertTrue(QTest.qWaitForWindowExposed(window))
            normal_size = window.size()
            window.showMaximized()
            QApplication.processEvents()
            self.assertTrue(window.isMaximized())
            self.assertTrue(apply_interface_zoom(2.0))
            QApplication.processEvents()
            placement.save_now()
            self.assertEqual(settings.window_normal_geometry.size(), normal_size / 2)
            self.assertEqual(settings.window_geometry_zoom_percent, 200)
            self.assertTrue(settings.window_maximized)
        finally:
            window.close()
            delete_qobject(window)
            apply_interface_zoom(1.0)
            settings._system_theme_poll.stop()
            delete_qobject(settings)

    def test_zoomed_minimized_and_fullscreen_window_saves_scaled_restore_geometry(self):
        from fluentqt_gallery.window_placement import GalleryWindowPlacement
        self.assertTrue(supports_live_interface_zoom())
        for state in (Qt.WindowMinimized, Qt.WindowFullScreen):
            with self.subTest(state=state):
                settings = gallery_settings_module.GallerySettings()
                window = fluentqt.Window()
                placement = GalleryWindowPlacement(window, settings, window)
                try:
                    self.assertTrue(apply_interface_zoom(1.0))
                    window.resize(700, 600)
                    window.show()
                    self.assertTrue(QTest.qWaitForWindowExposed(window))
                    _qwait(30)
                    normal_size = window.size()
                    window.setWindowState(state)
                    self.assertTrue(_wait_until(lambda: bool(window.windowState() & state)))
                    self.assertTrue(apply_interface_zoom(2.0))
                    _qwait(30)
                    placement.save_now()
                    self.assertEqual(settings.window_normal_geometry.size(), normal_size / 2)
                    self.assertEqual(settings.window_geometry_zoom_percent, 200)
                    self.assertFalse(settings.window_maximized)
                    window.showNormal()
                    self.assertTrue(_wait_until(lambda: window.windowState() == Qt.WindowNoState))
                    _qwait(60)
                    self.assertEqual(window.size(), normal_size / 2)
                finally:
                    window.close()
                    delete_qobject(window)
                    apply_interface_zoom(1.0)
                    settings._system_theme_poll.stop()
                    delete_qobject(settings)

    def test_window_commands_are_listed_with_their_shortcuts(self):
        window = GalleryWindow(startup_visuals=False)
        self.addCleanup(window.deleteLater)
        self.addCleanup(window.close)
        window.resize(1180, 760)
        window.show()
        self.assertTrue(QTest.qWaitForWindowExposed(window))

        palette = window.findChild(QWidget, "galleryCommandPalette")
        self.assertIsNotNone(palette)
        listed = [action.objectName() for action in palette.commands()]
        for name in (
            "galleryToggleNavigationAction",
            "galleryBackAction",
            "gallerySearchAction",
            "galleryHomeAction",
            "gallerySettingsAction",
            "galleryKeyboardShortcutsAction",
        ):
            with self.subTest(command=name):
                self.assertIn(name, listed)
                action = window.findChild(QAction, name)
                self.assertIsNotNone(action)
                self.assertIn(action, window.actions())
        if supports_interface_zoom():
            for name in (
                "galleryZoomInAction",
                "galleryZoomOutAction",
                "galleryActualSizeAction",
            ):
                self.assertIn(name, listed)

        back = window.findChild(QAction, "galleryBackAction")
        self.assertFalse(back.isEnabled())
        self.assertNotIn(QKeySequence(Qt.Key_Backspace), back.shortcuts())
        self.assertTrue(
            window.findChild(QAction, "galleryToggleNavigationAction").isEnabled()
        )
        self.assertIn(
            QKeySequence(Qt.CTRL | Qt.Key_K),
            window.findChild(QAction, "gallerySearchAction").shortcuts(),
        )
        settings_command = window.findChild(QAction, "gallerySettingsAction")
        self.assertEqual(
            settings_command.menuRole(), QAction.MenuRole.PreferencesRole
        )
        self.assertEqual(
            settings_command.shortcut(), QKeySequence(Qt.CTRL | Qt.Key_Comma)
        )

        if sys.platform == "darwin":
            menu_bars = [
                widget
                for widget in QApplication.topLevelWidgets()
                if widget.objectName() == "galleryMenuBar"
                and widget is window._commands._menu_bar
            ]
            self.assertEqual(len(menu_bars), 1)
            menu_bar = menu_bars[0]
            self.assertEqual(
                [menu.text() for menu in menu_bar.actions()],
                ["View", "Go", "Help"],
            )
            help_menu = menu_bar.findChild(QMenu, "galleryMenuHelp")
            self.assertIsNotNone(help_menu)
            self.assertIn(
                window.findChild(QAction, "galleryKeyboardShortcutsAction"),
                help_menu.actions(),
            )

        window.navigate("button")
        self.assertTrue(back.isEnabled())
        back.trigger()
        self.assertFalse(back.isEnabled())

        window.findChild(QAction, "gallerySearchAction").trigger()
        self.assertIs(
            window.focusWidget(),
            window.findChild(QWidget, "GalleryTitleBar.SearchBox"),
        )

        window.findChild(QAction, "galleryKeyboardShortcutsAction").trigger()
        self.assertTrue(palette.isOpen())
        palette.close()

    def test_status_menu_opens_keyboard_shortcuts_after_restoring(self):
        window = GalleryWindow(startup_visuals=False)
        controller = GalleryApplicationController(
            window, window._settings, window, setup_status_item=False
        )
        calls: list[str] = []
        try:
            with (
                patch.object(
                    application_controller_module.QSystemTrayIcon,
                    "show",
                    lambda _icon: None,
                ),
                patch.object(
                    controller, "restore_window", lambda: calls.append("restore")
                ),
                patch.object(
                    window,
                    "show_command_palette",
                    lambda: calls.append("palette"),
                ),
            ):
                controller._setup_status_item()
                menu = controller._status_menu
                self.assertEqual(
                    [action.objectName() for action in menu.actions()
                     if not action.isSeparator()],
                    [
                        "galleryStatusOpenAction",
                        "galleryStatusSettingsAction",
                        "galleryStatusShortcutsAction",
                        "galleryStatusQuitAction",
                    ],
                )
                shortcuts = menu.findChild(QAction, "galleryStatusShortcutsAction")
                self.assertEqual(shortcuts.text(), "Keyboard Shortcuts")
                shortcuts.trigger()
                # The palette waits for the restored window's next event-loop turn.
                self.assertEqual(calls, ["restore"])
                self.assertTrue(_wait_until(lambda: calls == ["restore", "palette"]))
        finally:
            controller._status_icon.hide()
            window.close()
            window.deleteLater()

    def test_first_close_prompt_matches_native_content_dialog(self):
        content = CloseBehaviorPromptContent(CloseBehavior.Tray)
        try:
            self.assertEqual(content.size(), QSize(300, 134))
            self.assertEqual(len(content.rows), 3)
            self.assertEqual(
                [row.accessibleName() for row in content.rows],
                ["Minimize window", keep_running_choice(), "Quit the app"],
            )
            self.assertEqual(
                [row.behavior for row in content.rows],
                [
                    CloseBehavior.Minimize,
                    CloseBehavior.Tray,
                    CloseBehavior.Quit,
                ],
            )
            self.assertTrue(content.rows[1]._selected)
        finally:
            content.deleteLater()

        window = GalleryWindow(startup_visuals=False)
        controller = GalleryApplicationController(
            window,
            window._settings,
            window,
            setup_status_item=False,
        )
        window.show()
        QApplication.processEvents()
        try:
            self.assertTrue(window.isChromeInteractive())
            controller._show_close_behavior_dialog()
            dialog = controller._close_dialog
            self.assertIsNotNone(dialog)
            self.assertEqual(dialog.objectName(), "galleryCloseBehaviorDialog")
            self.assertEqual(dialog.size(), QSize(380, 288))
            self.assertEqual(dialog.title(), "Close behavior")
            self.assertEqual(dialog.primaryButtonText(), "Save")
            self.assertEqual(dialog.closeButtonText(), "Cancel")
            self.assertEqual(
                dialog.defaultButton(),
                int(fluentqt.ContentDialogButton.Primary),
            )
            self.assertFalse(window.isChromeInteractive())
            dialog.done(fluentqt.ContentDialog.ResultNone)
            self.assertTrue(
                _wait_until(window.isChromeInteractive, timeout_ms=2000)
            )
        finally:
            controller.arm_application_quit()
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_session_shutdown_bypasses_interactive_close_behavior(self):
        window = GalleryWindow(startup_visuals=False)
        controller = GalleryApplicationController(
            window,
            window._settings,
            window,
            setup_status_item=False,
        )
        event = QCloseEvent()
        try:
            with patch.object(
                application_controller_module,
                "_application_is_saving_session",
                return_value=True,
            ):
                self.assertFalse(controller.eventFilter(window, event))
            self.assertTrue(event.isAccepted())
            self.assertFalse(controller._close_request_scheduled)
        finally:
            controller.arm_application_quit()
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_wayland_inactive_window_forces_remap_and_attention(self):
        class RestoreWindow(QWidget):
            def __init__(self):
                super().__init__()
                self.native_restore_prepared = False

            def prepareForNativeRestore(self):
                self.native_restore_prepared = True

            def reapplySystemBackdrop(self):
                pass

            def requestForegroundActivation(self):
                pass

        window = RestoreWindow()
        controller = GalleryApplicationController(
            window,
            object(),
            window,
            setup_status_item=False,
        )
        scheduled: list[tuple[int, Callable[[], None]]] = []
        window.show()
        QApplication.processEvents()
        try:
            with (
                patch.object(
                    application_controller_module,
                    "_is_wayland_platform",
                    return_value=True,
                ),
                patch.object(
                    application_controller_module,
                    "_window_is_active",
                    return_value=False,
                ),
                patch.object(
                    application_controller_module.sys,
                    "platform",
                    "linux",
                ),
                patch.object(
                    application_controller_module,
                    "_single_shot",
                    side_effect=lambda delay, _context, callback: (
                        scheduled.append((delay, callback))
                    ),
                ),
                patch.object(
                    application_controller_module,
                    "_request_application_attention",
                ) as request_attention,
            ):
                controller.restore_window()
                self.assertTrue(window.native_restore_prepared)
                self.assertFalse(window.isVisible())
                self.assertEqual(
                    [delay for delay, _callback in scheduled], [100, 250]
                )
                next(
                    callback
                    for delay, callback in scheduled
                    if delay == 250
                )()
                request_attention.assert_called_once_with(window)
        finally:
            controller.arm_application_quit()
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_windows_secondary_launch_grants_foreground_permission(self):
        class LockFile:
            @staticmethod
            def getLockInfo():
                return 4242, "host", "Fluent-Qt Gallery"

        with (
            patch.object(single_instance_module.sys, "platform", "win32"),
            patch.object(
                single_instance_module, "_allow_set_foreground_window"
            ) as allow_foreground,
        ):
            single_instance_module._allow_owner_foreground_activation(
                LockFile()
            )
        allow_foreground.assert_called_once_with(4242)

    def test_windows_system_theme_falls_back_to_registry(self):
        with (
            patch.object(
                gallery_settings_module,
                "system_color_scheme",
                return_value=None,
            ),
            patch.object(
                gallery_settings_module,
                "_windows_apps_use_light_theme",
                return_value=False,
            ),
        ):
            self.assertEqual(
                gallery_settings_module._system_theme(),
                fluentqt.Theme.Dark,
            )

    def test_gallery_app_is_single_instance_and_reactivates_primary(self):
        instance_id = "com.fluentqt.gallery.test.{0}".format(uuid.uuid4().hex)
        runtime = TemporaryDirectory()
        self.addCleanup(runtime.cleanup)
        primary = GallerySingleInstance(
            instance_id, runtime_directory=runtime.name
        )
        activated: list[bool] = []
        primary.activationRequested.connect(lambda: activated.append(True))
        self.assertEqual(primary.start(), StartResult.Primary)

        probe = """
import sys
from PySide6.QtCore import QCoreApplication
from fluentqt_gallery.single_instance import GallerySingleInstance
QCoreApplication.setApplicationName(sys.argv[3])
QCoreApplication.setOrganizationName(sys.argv[4])
app = QCoreApplication([])
instance = GallerySingleInstance(sys.argv[1], runtime_directory=sys.argv[2])
result = instance.start()
print(int(result), flush=True)
print(instance.error_string, flush=True)
instance.close()
"""
        callback_errors: list[tuple[object, ...]] = []
        previous_excepthook = sys.excepthook
        sys.excepthook = lambda *error: callback_errors.append(error)
        try:
            for expected_activation_count in range(1, 4):
                worker = subprocess.Popen(
                    (
                        sys.executable,
                        "-c",
                        probe,
                        instance_id,
                        runtime.name,
                        QCoreApplication.applicationName(),
                        QCoreApplication.organizationName(),
                    ),
                    stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,
                    text=True,
                )
                try:
                    # The primary must keep pumping Qt events while the peer
                    # connects, writes and waits for its reply.
                    self.assertTrue(
                        _wait_until(lambda: worker.poll() is not None, timeout_ms=5000),
                        "The secondary Gallery process did not exit",
                    )
                    stdout, stderr = worker.communicate(timeout=1.0)
                    output = stdout.splitlines()
                    self.assertEqual(worker.returncode, 0, stderr)
                    self.assertEqual(
                        int(output[0]),
                        int(StartResult.ExistingInstanceNotified),
                    )
                    self.assertEqual(output[1:] or [""], [""])
                    # A Windows pipe can deliver readyRead after the peer exits.
                    # Wait for both callbacks, then check the exact count and ownership.
                    _wait_until(
                        lambda: len(activated) >= expected_activation_count
                        and not primary._accepted_sockets
                    )
                    self.assertEqual(
                        activated,
                        [True] * expected_activation_count,
                    )
                    self.assertEqual(primary._accepted_sockets, {})
                finally:
                    if worker.poll() is None:
                        worker.kill()
                        worker.wait(timeout=1.0)
            self.assertEqual(callback_errors, [])
        finally:
            sys.excepthook = previous_excepthook
            primary.close()

    def test_python_and_native_galleries_have_independent_runtime_identity(self):
        self.assertEqual(APPLICATION_ID, "com.fluentqt.gallery.pyside6")
        self.assertEqual(APPLICATION_NAME, "Fluent-Qt Gallery (Python)")
        self.assertEqual(ORGANIZATION_NAME, "Fluent-Qt")
        self.assertNotEqual(
            _scoped_instance_name(APPLICATION_ID),
            _scoped_instance_name("com.fluentqt.gallery"),
        )

        previous_name = QCoreApplication.applicationName()
        previous_organization = QCoreApplication.organizationName()
        try:
            QCoreApplication.setApplicationName(APPLICATION_NAME)
            QCoreApplication.setOrganizationName(ORGANIZATION_NAME)
            self.assertTrue(persistence_available())

            QCoreApplication.setApplicationName("Fluent-Qt Gallery")
            self.assertFalse(persistence_available())
        finally:
            QCoreApplication.setApplicationName(previous_name)
            QCoreApplication.setOrganizationName(previous_organization)

    def test_gallery_app_defers_heavy_ui_imports_until_primary_lock(self):
        probe = """
import json
import sys
import fluentqt_gallery.app
heavy_modules = (
    "fluentqt_gallery.catalog",
    "fluentqt_gallery.native_samples",
    "fluentqt_gallery.window",
)
print(json.dumps([name for name in heavy_modules if name in sys.modules]))
"""
        completed = subprocess.run(
            (sys.executable, "-c", probe),
            check=False,
            capture_output=True,
            text=True,
            timeout=10.0,
        )
        self.assertEqual(completed.returncode, 0, completed.stderr)
        self.assertEqual(json.loads(completed.stdout), [])

    def test_every_native_sample_has_an_exact_python_port(self):
        expected = _contract_sample_keys()
        self.assertTrue(expected)
        self.assertEqual(ported_sample_keys(), expected)

    def test_web_bridge_portable_samples_are_searchable_and_do_not_require_a_browser(self):
        from fluentqt_gallery.native_source_files import source_files_for_sample

        window = GalleryWindow()
        self.addCleanup(window.deleteLater)
        self.addCleanup(window.close)
        window.resize(1100, 780)
        window.show()
        for title, route in (("WebBridge", "web-bridge"), ("WebView", "web-view")):
            self.assertEqual(gallery_window_module._best_search_route(title).id, route)
            self.assertIsNone(window.visit_route(route))
        self.assertEqual(ROUTE_BY_ID["web-bridge"].parent_id, "plugins")
        self.assertEqual(ROUTE_BY_ID["web-view"].parent_id, "web-bridge")
        page = window._pages["web-view"][1]
        reference = page._gallery_reference_card
        self.assertEqual(reference.findChild(fluentqt.Label, "galleryComponentReferenceImport").text(),
                         "from PySide6.QtWidgets import QTextBrowser")
        self.assertIn("Gallery example only", reference.findChild(
            fluentqt.Label, "galleryComponentReferenceType").text())
        initial_theme = fluentqt.current_theme()
        self.assertEqual([r.sample_id for r in page._gallery_sample_results],
                         ["web-view-page", "web-view-preview", "web-view-controls"])
        for card in page._gallery_sample_cards:
            result = card._gallery_result
            with self.subTest(sample=result.sample_id):
                self.assertEqual(result.parity_level, "portable")
                self.assertEqual(result.covered_types, ("QTextBrowser",))
                self.assertNotIn("fluentqt.webbridge", result.preview_source)
                host, html = source_files_for_sample(result.sample_id, result)
                self.assertEqual((host["language"], html["language"]), ("python", "html"))
                # The exported host must contain only the demo on this card.
                self.assertEqual("QSvgRenderer" in host["code"], result.sample_id == "web-view-page")
                self.assertEqual("qtIncrement" in host["code"], result.sample_id == "web-view-controls")
                self.assertEqual("FontRole.BodyStrong" in host["code"], result.sample_id == "web-view-page")
                block = card._gallery_source_expander
                self.assertEqual(block.code(), result.source)
                block._source_selector.setSelectedIndex(2)
                self.assertEqual(block.code(), html["code"])
                self.assertEqual(block.language(), "html")
                block._source_selector.setSelectedIndex(1)
                self.assertEqual(block.code(), host["code"])
                self.assertEqual(block.language(), "python")
                self.assertNotIn(html["code"], host["code"])
                block._source_selector.setSelectedIndex(0)
                self.assertEqual(block.code(), result.source)
                with TemporaryDirectory() as directory:
                    source = Path(directory) / host["name"]
                    (source.parent / html["name"]).write_text(html["code"], encoding="utf-8")
                    namespace = {"__name__": "web_example", "__file__": str(source)}
                    exec(compile(host["code"], str(source), "exec"), namespace)
                    self.assertEqual(namespace["html"], html["code"])
                    if result.sample_id == "web-view-page":
                        section = namespace["section"]
                        self.assertTrue(section("fluent").startswith("<style>"))
                        self.assertNotIn("<meta", section("fluent"))
                        self.assertTrue(section("cover").startswith("<svg"))
                        self.assertEqual(section("absent"), "")
                        namespace["html"] = "<!-- article:begin --><main>incomplete"
                        self.assertEqual(section("article"), "")
                        namespace["html"] = html["code"]
                    namespace["panel"].deleteLater()
                trigger = result.widget.findChild(fluentqt.Button, "openWebView")
                if result.sample_id == "web-view-page":
                    cover = result.widget.findChild(QLabel, "webJournalCover")
                    self.assertTrue(_wait_until(cover.isVisible))
                    self.assertEqual(cover.size(), QSize(168, 96))
                    self.assertFalse(cover.pixmap().isNull())
                    self.assertEqual(trigger.text(), "Open journal")
                    maximum_width = result.widget.maximumWidth()
                    result.widget.setMaximumWidth(340)
                    self.assertTrue(_wait_until(cover.isHidden))
                    self.assertTrue(trigger.isVisible())
                    result.widget.setMaximumWidth(maximum_width)
                    self.assertTrue(_wait_until(cover.isVisible))
                trigger.click()
                dialog = result.widget.dialog
                self.assertTrue(_wait_until(dialog.isVisible))
                trigger.click()
                self.assertIs(result.widget.dialog, dialog)
                view = dialog.findChild(QTextBrowser, "webDocument")
                self.assertTrue(view.isReadOnly())
                self.assertFalse(view.viewport().autoFillBackground())
                status = dialog.findChild(fluentqt.Label, "webStatus")
                self.assertTrue(_wait_until(lambda: status.isVisible() and status.height() > 0))
                self.assertFalse(view.openLinks())
                self.assertFalse(view.openExternalLinks())
                before = view.palette().color(QPalette.Base)
                dialog.findChild(fluentqt.Button, "webTheme").click()
                self.assertNotEqual(view.palette().color(QPalette.Base), before)
                self.assertEqual(fluentqt.current_theme(), initial_theme)
                base = view.document().defaultFont().pixelSize()
                for percent in (125, 150, 200, 100):
                    dialog.findChild(fluentqt.RadioButton, f"webZoom{percent}").click()
                    self.assertEqual(view.document().defaultFont().pixelSize(), (base * percent + 50) // 100)
                if result.sample_id == "web-view-page":
                    self.assertEqual(html["name"], "index.html")
                    canonical = Path(__file__).resolve().parents[4] / "app/view/widgets/samples/webbridge/index.html"
                    self.assertEqual(html["code"], canonical.read_text(encoding="utf-8"))
                    self.assertIn("A day above the clouds", view.toPlainText())
                    self.assertIn("Packing list", view.toPlainText())
                    self.assertNotIn("querySelectorAll", view.toPlainText())
                    cursor = view.document().find(chr(0xfffc))
                    self.assertFalse(cursor.isNull())
                    image = cursor.charFormat().toImageFormat()
                    self.assertEqual(image.name(), "fieldnotes:cover")
                    cover = result.widget.reader_cover
                    self.assertFalse(cover.isNull())
                    self.assertAlmostEqual(image.height() / image.width(), cover.height() / cover.width())
                    scroll = view.verticalScrollBar()
                    self.assertTrue(_wait_until(lambda: scroll.maximum() > 0))
                    view.anchorClicked.emit(QUrl("#packing"))
                    self.assertGreater(scroll.value(), 0)
                    position = scroll.value()
                    view.anchorClicked.emit(QUrl("https://example.com/#top"))
                    self.assertEqual(scroll.value(), position)
                    view.anchorClicked.emit(QUrl("#top"))
                    self.assertLess(scroll.value(), position)
                elif result.sample_id == "web-view-preview":
                    self.assertIn("<table", view.toHtml())
                    self.assertNotIn("href=", view.toHtml())
                    self.assertIn("Display settings", view.toPlainText())
                else:
                    count = dialog.findChild(fluentqt.Label, "qtCount")
                    dialog.findChild(fluentqt.Button, "qtIncrement").click()
                    self.assertIn("Page · Checks 1", view.toPlainText())
                    view.anchorClicked.emit(QUrl("https://example.com/#increment"))
                    self.assertEqual(count.text(), "Qt · Checks 1")
                    view.anchorClicked.emit(QUrl("#increment"))
                    self.assertEqual(count.text(), "Qt · Checks 2")
                    dialog.findChild(fluentqt.Button, "webTheme").click()
                    self.assertIn("Page · Checks 2", view.toPlainText())
                    self.assertIn(view.palette().link().color().name(), view.document().defaultStyleSheet())
                    self.assertEqual(status.text(), "Qt rich text · Displayed count 2")
                dialog.findChild(fluentqt.Button, "webClose").click()
                self.assertTrue(_wait_until(lambda: result.widget.dialog is None))
                if result.sample_id == "web-view-page":
                    trigger.click()
                    self.assertTrue(_wait_until(result.widget.dialog.isVisible))
                    self.assertIs(result.widget.reader_cover, cover)
                    result.widget.dialog.accept()
                    self.assertTrue(_wait_until(lambda: result.widget.dialog is None))
        trigger.click()
        self.assertTrue(_wait_until(result.widget.dialog.isVisible))
        window.navigate("home", animated=False)
        self.assertTrue(_wait_until(lambda: result.widget.dialog is None))

    def test_unknown_route_has_no_teaching_override_but_cannot_build(self):
        from fluentqt_gallery.native_samples import _explicit_display_override

        self.assertIsNone(_explicit_display_override("missing-route", "button-styles"))
        with self.assertRaisesRegex(KeyError, "Unknown native Gallery component route"):
            build_sample("missing-route", "button-styles")

    def test_diagnostic_previews_load_only_for_missing_ports(self):
        probe = """
import sys
from fluentqt_gallery.native_samples import _explicit_display_override
assert _explicit_display_override("button", "button-interaction-state")
print("fluentqt_gallery._diagnostic_previews" in sys.modules)
"""
        completed = subprocess.run(
            (sys.executable, "-c", probe), capture_output=True, text=True, timeout=10
        )
        self.assertEqual(completed.returncode, 0, completed.stderr)
        self.assertEqual(completed.stdout.strip(), "False")

        with patch("fluentqt_gallery.native_samples.build_native_sample", return_value=None):
            result = build_sample("button", "button-styles")
        self.addCleanup(result.widget.deleteLater)
        self.assertIsInstance(result.widget, fluentqt.Button)
        self.assertEqual(result.parity_level, "component-smoke")
        self.assertEqual((result.route_id, result.sample_id), ("button", "button-styles"))

    def test_cached_sample_code_keeps_preview_instances_independent(self):
        from fluentqt_gallery import native_samples

        for route, sample in (
            ("list-view", "list-view-basic"),
            ("date-picker", "date-picker-basic"),
            ("tree-view", "tree-view-indicator-motion"),
        ):
            with self.subTest(sample=sample):
                first = build_sample(route, sample)
                self.addCleanup(delete_qobject, first.widget)
                caches = (native_samples._prepare_sample, native_samples._teaching_source)
                hits = [cache.cache_info().hits for cache in caches]
                second = build_sample(route, sample)
                self.addCleanup(delete_qobject, second.widget)
                self.assertEqual([cache.cache_info().hits for cache in caches], [n + 1 for n in hits])
                self.assertTrue(first.source_driven and second.source_driven)
                self.assertEqual(first.source, second.source)
                self.assertIsNot(first.widget, second.widget)
                self.assertIsNot(
                    first.widget._fluentqt_gallery_source_namespace,
                    second.widget._fluentqt_gallery_source_namespace,
                )
                first.widget.setEnabled(False)
                self.assertTrue(second.widget.isEnabled())

    def test_samples_fit_narrow_previews(self):
        cases = (
            ("range-slider", "range-slider-live-values", ("slider", "status")),
            ("range-slider", "range-slider-steps-minimum-range", ("slider", "status")),
            ("range-slider", "range-slider-number-boxes", ("slider", "lower_box", "upper_box")),
            ("image-viewer", "image-viewer-basic", ("viewer", "status")),
            ("image-viewer", "image-viewer-commands", ("viewer", "status", "fit", "actual", "reset", "zoom_out", "zoom_in")),
            ("image-viewer", "image-viewer-pixel-art", ("viewer", "status", "smooth", "fast")),
            ("image-viewer", "image-viewer-flip-view", ("album", "status")),
            ("markdown-view", "markdown-view-basic", ("view", "append", "finish")),
        )
        for route, sample, names in cases:
            with self.subTest(sample=sample):
                host = QWidget()
                layout = QVBoxLayout(host)
                layout.setContentsMargins(0, 0, 0, 0)
                try:
                    result = build_sample(route, sample, host)
                    root = result.widget
                    layout.addWidget(root)
                    namespace = root._fluentqt_gallery_source_namespace
                    for width in (360, 640):
                        host.setFixedWidth(width)
                        host.adjustSize()
                        host.show()
                        self.assertTrue(QTest.qWaitForWindowExposed(host))
                        QApplication.processEvents()
                        self.assertLessEqual(QWidgetItem(root).minimumSize().width(), width, sample)
                        self.assertTrue(host.rect().contains(root.geometry()), (sample, width, root.geometry()))
                        bounds = [QRect(namespace[name].mapTo(root, QPoint()), namespace[name].size())
                                  for name in names]
                        for name, rect in zip(names, bounds):
                            self.assertTrue(root.rect().contains(rect), (sample, width, name, root.rect(), rect))
                        for index, first in enumerate(bounds):
                            for second in bounds[index + 1:]:
                                self.assertFalse(first.intersects(second), (sample, width, first, second))
                finally:
                    host.close()
                    delete_qobject(host)

    def test_image_comparison_keeps_split_and_views_in_sync(self):
        from fluentqt_gallery.native_source_files import source_files_for_sample

        result = build_sample("image-viewer", "image-viewer-compare")
        panel = result.widget
        self.addCleanup(delete_qobject, panel)
        panel.resize(460, panel.sizeHint().height())
        panel.show()
        QApplication.processEvents()
        original, marked = panel.original, panel.marked
        self.assertEqual(original.geometry(), marked.geometry())
        self.assertTrue(marked.testAttribute(Qt.WA_TransparentForMouseEvents))
        self.assertEqual(marked.mask().boundingRect().left(), panel.canvas.width() // 2)
        original.setZoomFactor(1.0)
        original.setViewCenter(QPointF(620, 450))
        self.assertEqual(original.zoomFactor(), marked.zoomFactor())
        self.assertEqual(original.viewCenter(), marked.viewCenter())
        panel.horizontal.setChecked(True)
        panel.split.setValue(25)
        self.assertEqual(marked.mask().boundingRect().top(), panel.canvas.height() // 4)
        QTest.keyClick(panel.split, Qt.Key_End)
        self.assertTrue(marked.isHidden())
        QTest.keyClick(panel.split, Qt.Key_Home)
        self.assertFalse(marked.isHidden())
        self.assertEqual(marked.mask().boundingRect(), panel.canvas.rect())
        panel.resize(330, panel.height())
        QApplication.processEvents()
        panel.findChild(fluentqt.Button, "compareFit").click()
        QApplication.processEvents()
        self.assertEqual(original.geometry(), marked.geometry())
        self.assertEqual(original.viewCenter(), marked.viewCenter())
        self.assertEqual(original.zoomFactor(), marked.zoomFactor())
        full = source_files_for_sample(result.sample_id, result)[0]["code"]
        self.assertNotIn("from fluentqt_gallery", full)
        compile(full, "image_comparison.py", "exec")

    def test_image_review_aligns_alerts_with_grid_and_zoom(self):
        from fluentqt_gallery.native_source_files import source_files_for_sample

        result = build_sample("image-viewer", "image-viewer-review")
        panel = result.widget
        self.addCleanup(delete_qobject, panel)
        panel.resize(320, panel.sizeHint().height())
        panel.show()
        QApplication.processEvents()
        image = panel.findChild(fluentqt.ImageViewer, "inspectionImage")
        grid = panel.findChild(fluentqt.DataGrid, "inspectionGrid")
        reviewed = panel.findChild(fluentqt.CheckBox, "inspectionReviewed")
        fit = panel.findChild(fluentqt.Button, "inspectionFit")
        self.assertEqual(grid.currentIndex().row(), 1)
        self.assertEqual(grid.model().index(1, 0).data(), "T07")
        self.assertEqual(image.zoomFactor(), image.fitZoomFactor())
        image.setZoomFactor(.75)
        image.setViewCenter(QPointF(480, 180))
        position = image.mapFromImage(QPointF(360, 80)).toPoint()
        drag = position + QPoint(QApplication.startDragDistance() + 8, 0)
        QTest.mousePress(image, Qt.LeftButton, Qt.NoModifier, position)
        # Deliver the held button and both positions, as in the C++ drag test.
        move = QMouseEvent(QEvent.Type.MouseMove, drag, image.mapToGlobal(drag),
                           Qt.NoButton, Qt.LeftButton, Qt.NoModifier)
        QApplication.sendEvent(image, move)
        QTest.mouseRelease(image, Qt.LeftButton, Qt.NoModifier, drag)
        self.assertEqual(grid.currentIndex().row(), 1)
        moved = image.mapFromImage(QPointF(360, 80)).toPoint()
        self.assertNotEqual(moved, position)
        QTest.mouseClick(image, Qt.LeftButton, Qt.NoModifier, moved)
        self.assertEqual(grid.currentIndex().row(), 0)
        self.assertGreater(image.zoomFactor(), image.fitZoomFactor())
        reviewed.click()
        self.assertEqual(grid.model().index(0, 2).data(), "Reviewed")
        grid.selectRow(1)
        self.assertFalse(reviewed.isChecked())
        self.assertEqual(image.viewCenter(), QPointF(600, 240))
        fit.click()
        self.assertEqual(image.zoomFactor(), image.fitZoomFactor())
        panel.findChild(fluentqt.Button, "inspectionLocate").click()
        self.assertEqual(image.viewCenter(), QPointF(600, 240))
        fit.click()
        panel.resize(520, panel.height())
        QApplication.processEvents()
        QTest.mouseClick(image, Qt.LeftButton, Qt.NoModifier, image.mapFromImage(QPointF(360, 38)).toPoint())
        self.assertEqual(grid.currentIndex().row(), 0)
        self.assertTrue(reviewed.isChecked())
        full = source_files_for_sample(result.sample_id, result)[0]["code"]
        self.assertNotIn("from fluentqt_gallery", full)
        compile(full, "image_review.py", "exec")

    def test_image_viewer_status_uses_readable_fit_mode_names(self):
        for sample in ("image-viewer-basic", "image-viewer-commands", "image-viewer-pixel-art"):
            result = build_sample("image-viewer", sample)
            try:
                namespace = result.widget._fluentqt_gallery_source_namespace
                viewer, status = namespace["viewer"], namespace["status"]
                for mode, name in ((fluentqt.ImageViewer.FitMode.Manual, "Manual"),
                                   (fluentqt.ImageViewer.FitMode.Contain, "Contain"),
                                   (fluentqt.ImageViewer.FitMode.ScaleDown, "ScaleDown")):
                    with self.subTest(sample=sample, mode=name):
                        viewer.setFitMode(mode)
                        self.assertRegex(status.text(), r"^Zoom: [0-9]+% / Fit mode: " + name + r"$")
            finally:
                result.widget.close()
                delete_qobject(result.widget)

    @unittest.skipUnless(SPATIAL_AVAILABLE, "optional Spatial binding is not installed")
    def test_spatial_calendar_preview_keeps_the_selected_month_independent_of_today(self):
        result = build_sample("spatial-view", "spatial-view-calendar")
        try:
            calendar = result.widget.findChild(fluentqt.CalendarView, "spatialCalendar")
            selected = result.widget.findChild(fluentqt.Label, "spatialSelectedDate")
            self.assertIsNotNone(calendar)
            self.assertEqual(calendar.visibleMonth().toString(Qt.ISODate), "2026-09-01")
            self.assertEqual(calendar.selectedDate().toString(Qt.ISODate), "2026-09-15")
            self.assertTrue(calendar.dateCellRect(calendar.selectedDate()).isValid())
            self.assertEqual(selected.text(), "Selected: 2026-09-15")
        finally:
            result.widget.close()
            result.widget.deleteLater()

    def test_splash_preview_handles_host_teardown_after_namespace_cleanup(self):
        host = QWidget()
        result = build_sample("splash-screen", "splash-screen-startup", host)
        root = result.widget
        namespace = _detach_sample_namespace(root)
        retained = dict(namespace)
        try:
            # Sample cleanup can release globals before Qt destroys its host layout.
            namespace.clear()
            self.assertFalse(root.eventFilter(host, QEvent(QEvent.Type.ChildRemoved)))
            host.deleteLater()
            QCoreApplication.sendPostedEvents(host, QEvent.Type.DeferredDelete)
            self.assertFalse(shiboken6.isValid(root))
        finally:
            namespace.update(retained)
            if shiboken6.isValid(host):
                host.deleteLater()
                QCoreApplication.sendPostedEvents(host, QEvent.Type.DeferredDelete)

    def test_splash_preview_defaults_to_branded_and_selects_simple(self):
        host = QWidget()
        result = build_sample("splash-screen", "splash-screen-startup", host)
        root = result.widget
        try:
            splash = root.findChild(fluentqt.SplashScreen, "sampleSplash")
            presentation = root.findChild(fluentqt.ComboBox, "splashPresentation")
            target = root.findChild(QWidget, "splashDestinationIcon")
            self.assertEqual(splash.presentation(), fluentqt.SplashScreen.Presentation.Branded)
            self.assertIs(splash.transitionTarget(), target)
            self.assertEqual(splash.title(), "FluentQt")
            presentation.setCurrentIndex(1)
            self.assertEqual(splash.presentation(), fluentqt.SplashScreen.Presentation.Simple)
            presentation.setCurrentIndex(0)
            self.assertEqual(splash.presentation(), fluentqt.SplashScreen.Presentation.Branded)
        finally:
            host.deleteLater()
            QCoreApplication.sendPostedEvents(host, QEvent.Type.DeferredDelete)

    def test_startup_replacement_releases_python_owner(self):
        self.addCleanup(fluentqt.set_motion_mode, fluentqt.current_motion_mode())
        window = GalleryWindow(startup_visuals=True)
        window.show()
        fluentqt.set_motion_mode(fluentqt.MotionMode.Disabled)
        original = window._splash
        self.assertIsNotNone(original)
        replacement = fluentqt.SplashScreen(window.contentHost())
        try:
            replacement.show()
            QCoreApplication.sendPostedEvents(None, QEvent.Type.DeferredDelete)
            self.assertFalse(shiboken6.isValid(original))
            self.assertIsNone(window._splash)
            self.assertTrue(window._startup_finished)
            self.assertTrue(replacement.isVisible())
            self.assertIsNone(window._intro_tour)
        finally:
            window.close()
            window.deleteLater()
            QCoreApplication.sendPostedEvents(None, QEvent.Type.DeferredDelete)

    def test_splash_connected_transition_survives_window_close(self):
        self.addCleanup(fluentqt.set_motion_mode, fluentqt.current_motion_mode())
        fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
        for _ in range(8):
            window = fluentqt.Window()
            window.resize(640, 480)
            target = fluentqt.Label(window)
            target.setGeometry(20, 12, 24, 24)
            splash = fluentqt.SplashScreen(window.contentHost())
            splash.setIcon(app_icon())
            splash.setTransitionTarget(target)
            try:
                window.show()
                splash.show()
                splash.dismiss()
                moving = window.findChild(QWidget, "splashLogoTransition")
                self.assertIsNotNone(moving)
                later_sibling = QWidget(window)
                later_sibling.show()
                window.close()
                self.assertFalse(window.isVisible())
                if shiboken6.isValid(moving):
                    self.assertFalse(moving.isVisible())
                QCoreApplication.sendPostedEvents(None, QEvent.Type.DeferredDelete)
                self.assertFalse(shiboken6.isValid(moving))
            finally:
                window.deleteLater()
                QCoreApplication.sendPostedEvents(None, QEvent.Type.DeferredDelete)

    def test_text_edit_log_sample_appends_plain_text_and_clears(self):
        result = build_sample("text-edit", "text-edit-log-append")
        try:
            log = result.widget.findChild(fluentqt.TextEdit, "appendLog")
            append = result.widget.findChild(fluentqt.Button, "appendLogEntry")
            clear = result.widget.findChild(fluentqt.Button, "clearLog")
            self.assertIsNotNone(log)
            self.assertIsNotNone(append)
            self.assertIsNotNone(clear)
            self.assertTrue(log.isReadOnly())
            self.assertEqual(log.accessibleName(), "Activity log")
            self.assertIn("log.appendPlainText", result.source)
            initial = log.toPlainText()
            append.click()
            append.click()
            self.assertEqual(
                log.toPlainText(),
                initial + "\nINFO Received: <ready>\nINFO Received: <ready>",
            )
            clear.click()
            self.assertEqual(log.toPlainText(), "")
            append.click()
            self.assertEqual(log.toPlainText(), "INFO Received: <ready>")
        finally:
            result.widget.deleteLater()
            QApplication.processEvents()

    def test_toggle_switch_state_sample_has_an_accessible_name(self):
        result = build_sample("toggle-switch", "toggle-switch-state")
        try:
            toggle = result.widget.findChild(fluentqt.ToggleSwitch)
            self.assertIsNotNone(toggle)
            self.assertEqual(toggle.accessibleName(), "Feature toggle")
            self.assertIn(
                'toggle.setAccessibleName("Feature toggle")', result.source
            )
        finally:
            result.widget.deleteLater()
            QApplication.processEvents()

    def test_connection_form_shared_validation_and_save(self):
        result = build_sample("field", "field-connection-form")
        root = result.widget
        try:
            root.resize(560, root.sizeHint().height())
            root.show()
            QApplication.processEvents()
            form = root.findChild(fluentqt.FormController, "connectionFormController")
            self.assertIn("FormController", result.covered_types)
            self.assertIsNotNone(form)
            self.assertEqual(form.fieldKeys(), ["name", "address", "token"])
            token = root.findChild(fluentqt.LineEdit, "connectionInput_token")
            address = root.findChild(fluentqt.LineEdit, "connectionInput_address")
            self.assertIn("completeValidation", result.preview_source)
            token.setText("demo-token")
            address.setText("https://offline.example")
            form.validate()
            self.assertTrue(form.isValidating())
            address.setText("https://api.example.com/v1")
            _qwait(750)
            self.assertEqual(form.errorMessages(), [])
            self.assertTrue(form.submit())
            self.assertFalse(form.submit())
            elapsed = QElapsedTimer()
            elapsed.start()
            while form.isSubmitting() and elapsed.elapsed() < 3000:
                _qwait(20)
            self.assertFalse(form.isSubmitting())
            self.assertFalse(form.isDirty())
            self.assertTrue(form.isValid())
            root.resize(340, root.sizeHint().height())
            QApplication.processEvents()
            for field in root.findChildren(fluentqt.Field):
                self.assertLessEqual(field.geometry().right(), root.width())
        finally:
            root.deleteLater()
            QApplication.processEvents()

    def test_connection_form_exposes_concise_usage_and_complete_source(self):
        from fluentqt_gallery.native_samples_layout import connection_form_source_files

        entry = ENTRY_BY_ROUTE_ID["field"]
        sample = SAMPLE_BY_KEY[("field", "field-connection-form")]
        card, result = _build_sample_card(entry, sample, None)
        self.addCleanup(card.deleteLater)
        self.assertLessEqual(len(result.source.splitlines()), 80)
        self.assertLessEqual(max(map(len, result.source.splitlines())), 88)
        self.assertIn("Full example", result.source)
        self.assertNotIn("class ConnectionForm", result.source)
        full = connection_form_source_files(result)[0]["code"]
        self.assertIn(result.preview_source.split("class ConnectionForm", 1)[1], full)
        self.assertNotIn("from fluentqt_gallery", full)

        block = card._gallery_source_expander
        self.assertEqual(block.code(), result.source)
        block._source_selector.setSelectedIndex(1)
        self.assertEqual(block.code(), full)
        block._source_selector.setSelectedIndex(0)
        self.assertEqual(block.code(), result.source)

        namespace = {"__name__": "connection_form_source_check"}
        exec(compile(full, "connection_form.py", "exec"), namespace)
        copied = namespace["panel"]
        self.addCleanup(copied.deleteLater)
        form = copied.findChild(fluentqt.FormController, "connectionFormController")
        self.assertEqual(form.fieldKeys(), ["name", "address", "token"])
        copied.findChild(fluentqt.LineEdit, "connectionInput_token").setText("demo-token")
        self.assertTrue(form.submit())
        elapsed = QElapsedTimer()
        elapsed.start()
        while form.isSubmitting() and elapsed.elapsed() < 3000:
            _qwait(20)
        self.assertFalse(form.isSubmitting())
        self.assertTrue(form.isValid())
        self.assertFalse(form.isDirty())

    def test_command_palette_exposes_complete_workspace_source(self):
        result = build_sample("command-palette", "command-palette-shared-actions")
        try:
            self.assertLessEqual(len(result.source.splitlines()), 80)
            self.assertIn("Full example", result.source)
            for token in ("setBackdropBlurRadius", "setDimOpacity", "update_count()",
                          "fluentqt.Typography.Icons.Info", "navigate_to"):
                self.assertIn(token, result.preview_source)
            from fluentqt_gallery.native_samples_navigation import command_palette_source_files
            full = command_palette_source_files(result)[0]["code"]
            self.assertNotIn("from fluentqt_gallery", full)
            namespace = {"__name__": "workspace_source_check"}
            exec(compile(full, "workspace.py", "exec"), namespace)
            copied = namespace["root"]
            self.assertEqual(len(copied.findChild(fluentqt.CommandPalette).commands()), 8)
            copied.close()
            copied.deleteLater()
        finally:
            result.widget.deleteLater()

    def test_overlay_samples_share_backdrop_controls_and_modal_input(self):
        from PySide6.QtWidgets import QAbstractButton

        cases = (
            ("popup", "popup-modal-dim", fluentqt.Popup, "Gallery.Popup"),
            ("dialog", "dialog-backdrop-effects", fluentqt.Dialog, "Gallery.Dialog"),
            ("drawer-view", "drawer-view-backdrop-effects", fluentqt.DrawerView,
             "Gallery.Drawer"),
        )
        for route, sample, widget_type, prefix in cases:
            with self.subTest(route=route):
                host = QWidget()
                host.resize(900, 700)
                result = build_sample(route, sample, host)
                root = result.widget
                try:
                    root.setGeometry(20, 20, 700, 180)
                    host.show()
                    host.activateWindow()
                    QApplication.processEvents()
                    root.findChild(QAbstractButton, prefix + ".OpenEffects").click()
                    popup = host.findChild(widget_type, prefix + ".Effects")
                    self.assertTrue(popup.isModal())
                    popup.setAnimationEnabled(False)
                    popup.findChild(fluentqt.Slider, prefix + ".Blur").setValue(12)
                    popup.findChild(fluentqt.Slider, prefix + ".Dim").setValue(25)
                    self.assertEqual(popup.backdropBlurRadius(), 12.0)
                    self.assertAlmostEqual(popup.dimOpacity(), 0.25)
                    dim = popup.findChild(fluentqt.CheckBox, prefix + ".DimEnabled")
                    dim.setChecked(False)
                    self.assertFalse(popup.isDim())
                    self.assertTrue(popup.isModal())
                    self.assertEqual(popup.backdropBlurRadius(), 12.0)
                    counter = root.findChild(QAbstractButton, prefix + ".Background")
                    status = root.findChild(fluentqt.Label, prefix + ".Status")
                    point = counter.mapTo(host, counter.rect().center())
                    QTest.mouseClick(host.windowHandle(), Qt.MouseButton.LeftButton,
                                     Qt.KeyboardModifier.NoModifier, point)
                    self.assertEqual(status.text(), "Background clicks: 0")
                    self.assertTrue(popup.isOpen())
                    modal = popup.findChild(fluentqt.CheckBox, prefix + ".Modal")
                    modal.setChecked(False)
                    QTest.mouseClick(host.windowHandle(), Qt.MouseButton.LeftButton,
                                     Qt.KeyboardModifier.NoModifier, point)
                    self.assertEqual(status.text(), "Background clicks: 1")
                    self.assertTrue(popup.isOpen())
                    modal.setChecked(True)
                    popup.findChild(fluentqt.CheckBox, prefix + ".CloseOutside").setChecked(True)
                    closed = []
                    popup.closed.connect(lambda: closed.append(True))
                    QTest.mouseClick(host.windowHandle(), Qt.MouseButton.LeftButton,
                                     Qt.KeyboardModifier.NoModifier, point)
                    # The example deletes itself on closed; the native mouse
                    # delivery may process that deferred deletion before returning.
                    self.assertEqual(closed, [True])
                    self.assertEqual(status.text(), "Background clicks: 1")
                finally:
                    host.close()
                    host.deleteLater()

    def test_command_palette_samples_share_actions_and_editing_context(self):
        from PySide6.QtWidgets import QAbstractButton

        for sample_id in ("command-palette-shared-actions", "command-palette-editing-context"):
            with self.subTest(sample=sample_id):
                host = QWidget()
                host.resize(900, 700)
                result = build_sample("command-palette", sample_id, host)
                self.assertIn("fluentqt.CommandPalette(window)", result.source)
                self.assertNotIn("gallery_window_editing_command_router", result.source)
                root = result.widget
                try:
                    root.setGeometry(20, 20, 700, 400)
                    host.show()
                    self.assertTrue(QTest.qWaitForWindowExposed(host))
                    host.activateWindow()
                    self.assertTrue(QTest.qWaitForWindowActive(host))
                    QApplication.processEvents()
                    palette = root.findChild(fluentqt.CommandPalette)
                    self.assertIsNotNone(palette)
                    palette.setAnimationEnabled(False)
                    if sample_id.endswith("shared-actions"):
                        modal = root.findChild(fluentqt.CheckBox)
                        modal.setChecked(False)
                        self.assertFalse(palette.isModal())
                        modal.setChecked(True)
                        self.assertTrue(palette.isModal())
                        self.assertEqual(len(palette.commands()), 8)
                        self.assertEqual(palette.backdropBlurRadius(), 8.0)
                        self.assertAlmostEqual(palette.dimOpacity(), 0.12)
                        self.assertIsNone(root.findChild(fluentqt.Slider))
                        bar = root.findChild(fluentqt.CommandBar)
                        menu = root.findChild(fluentqt.FluentMenu)
                        details = bar.primaryActions()[-1]
                        self.assertIn(details, menu.actions())
                        self.assertIn(details, palette.commands())
                        root.findChild(QAbstractButton, "Gallery.CommandPalette.Open").click()
                        palette.setQuery("properties")
                        self.assertIs(palette.currentAction(), details)
                        self.assertTrue(palette.triggerCurrent())
                        self.assertTrue(details.isChecked())
                        status = root.findChild(fluentqt.Label, "Gallery.CommandPalette.Status")
                        self.assertFalse(status.isHidden())
                        notes = root.findChild(fluentqt.ListView, "Gallery.CommandPalette.Notes")
                        self.assertEqual(notes.model().rowCount(), 0)
                        palette.open()
                        palette.setQuery("new")
                        self.assertTrue(palette.triggerCurrent())
                        self.assertEqual(notes.model().rowCount(), 1)
                        self.assertEqual(status.text(), "1 note")
                        palette.open()
                        palette.setQuery("clear")
                        self.assertTrue(palette.triggerCurrent())
                        self.assertEqual(notes.model().rowCount(), 0)
                        self.assertIsNone(palette.currentAction())
                        palette.open()
                        palette.setQuery("inbox")
                        self.assertTrue(palette.triggerCurrent())
                        self.assertEqual(root.findChild(fluentqt.Label, "Gallery.CommandPalette.Location").text(), "Inbox")
                        self.assertEqual(notes.model().rowCount(), 1)
                        palette.open()
                        palette.setQuery("home")
                        self.assertTrue(palette.triggerCurrent())
                        self.assertEqual(notes.model().rowCount(), 0)
                    else:
                        root.findChild(QAbstractButton, "Gallery.CommandPalette.OpenEditing").click()
                        editor = root.findChild(fluentqt.LineEdit, "Gallery.CommandPalette.Editor")
                        search = palette.findChild(fluentqt.LineEdit, "FluentCommandPalette.Search")
                        QTest.keyClicks(search, "copy")
                        QTest.keyClick(search, Qt.Key.Key_Return)
                        self.assertFalse(palette.isOpen())
                        self.assertEqual(QApplication.clipboard().text(), "Review")
                        self.assertEqual(editor.selectedText(), "Review")
                        self.assertTrue(editor.hasFocus())
                        editor.clear()
                        open_button = root.findChild(QAbstractButton, "Gallery.CommandPalette.OpenEditing")
                        self.assertFalse(open_button.isEnabled())
                        root.findChild(QAbstractButton, "Gallery.CommandPalette.ResetEditing").click()
                        self.assertEqual(editor.text(), "Review the release notes")
                        self.assertTrue(open_button.isEnabled())
                finally:
                    host.close()
                    host.deleteLater()
                    QApplication.processEvents()

    def test_command_submenu_samples_execute_shared_choices(self):
        from PySide6.QtWidgets import QAbstractButton

        for route in ("command-bar", "command-bar-flyout"):
            with self.subTest(route=route):
                samples = ENTRY_BY_ROUTE_ID[route].samples
                self.assertEqual(
                    samples[0].id,
                    "command-bar-responsive-overflow" if route == "command-bar"
                    else "command-bar-flyout-show-modes",
                )
                self.assertEqual(samples[-1].id, route + "-submenus")
                result = build_sample(route, route + "-submenus")
                root = result.widget
                try:
                    root.resize(800, 400)
                    root.show()
                    QApplication.processEvents()
                    flyout = root.findChild(fluentqt.CommandBarFlyout)
                    if flyout is not None:
                        flyout.setAnimationEnabled(False)
                        root.findChild(
                            QAbstractButton, "Gallery.CommandSubmenus.Open"
                        ).click()
                    view = root.findChild(
                        fluentqt.FluentMenu, "Gallery.CommandSubmenus.View"
                    )
                    presenter = next(
                        button for button in root.findChildren(QAbstractButton)
                        if button.property("commandAction") is view.menuAction()
                        and button.isVisible()
                    )
                    presenter.click()
                    self.assertTrue(view.isVisible())
                    # QAction.menu is not exposed by PySide6 6.2.
                    sort = next(
                        child for child in view.findChildren(fluentqt.FluentMenu)
                        if child.menuAction() is view.actions()[0]
                    )
                    view.setActiveAction(sort.menuAction())
                    QTest.keyClick(view, Qt.Key_Right)
                    order = next(
                        child for child in sort.findChildren(fluentqt.FluentMenu)
                        if child.menuAction() is sort.actions()[0]
                    )
                    sort.setActiveAction(order.menuAction())
                    QTest.keyClick(sort, Qt.Key_Right)
                    self.assertTrue(order.isVisible())
                    descending = order.actions()[-1]
                    order.setActiveAction(descending)
                    QTest.keyClick(order, Qt.Key_Return)
                    QApplication.processEvents()
                    self.assertTrue(descending.isChecked())
                    self.assertEqual(
                        root.findChild(
                            fluentqt.Label, "Gallery.CommandSubmenus.Status"
                        ).text(),
                        "Order: Descending",
                    )
                    self.assertFalse(view.isVisible())
                    if flyout is not None:
                        self.assertFalse(flyout.isOpen())
                    else:
                        bar = root.findChild(fluentqt.CommandBar)
                        compact = root.findChild(
                            QAbstractButton, "Gallery.CommandSubmenus.Compact"
                        )
                        status = root.findChild(
                            fluentqt.Label, "Gallery.CommandSubmenus.Status"
                        )
                        button_size, status_size = compact.size(), status.size()
                        for checked, width in ((True, 80), (False, 480)):
                            compact.setChecked(checked)
                            QApplication.processEvents()
                            self.assertEqual(bar.width(), width)
                            self.assertEqual(compact.size(), button_size)
                            self.assertGreaterEqual(
                                compact.width(), compact.sizeHint().width()
                            )
                            self.assertEqual(status.size(), status_size)
                            self.assertGreaterEqual(
                                status.width(),
                                status.fontMetrics().horizontalAdvance(status.text()),
                            )
                finally:
                    root.close()
                    root.deleteLater()
                    QApplication.processEvents()

    def test_command_bar_action_icons_match_native_size_variants(self):
        result = build_sample(
            "command-bar", "command-bar-responsive-overflow"
        )
        try:
            command_bar = result.widget.findChild(
                fluentqt.CommandBar, "Gallery.CommandBar.Responsive"
            )
            self.assertIsNotNone(command_bar)
            for action in command_bar.primaryActions():
                if action.isSeparator():
                    continue
                with self.subTest(action=action.text()):
                    self.assertEqual(
                        action.icon().availableSizes(),
                        [QSize(16, 16), QSize(20, 20), QSize(24, 24)],
                    )
                    self.assertFalse(
                        action.icon().pixmap(
                            QSize(20, 20),
                            QIcon.Mode.Active,
                            QIcon.State.On,
                        ).isNull()
                    )
                    self.assertFalse(
                        action.icon().pixmap(
                            QSize(20, 20),
                            QIcon.Mode.Disabled,
                            QIcon.State.On,
                        ).isNull()
                    )
        finally:
            result.widget.deleteLater()
            QApplication.processEvents()

    def test_read_only_copy_samples_offer_headers_and_keep_the_selection(self):
        cases = (
            ("data-grid", fluentqt.DataGrid, "gridCopyWithHeaders",
             "Service\tVersion\nGateway\t2.8.1\nSearch\t4.2.0", 4),
            ("tree-view", fluentqt.TreeView, "treeCopyWithHeaders",
             "Name\tOwner\tSize\nBrief.pdf\tMaya\t84 KB\nLogo.svg\tKai\t12 KB", 6),
        )
        for route, widget_type, button_name, expected, count in cases:
            with self.subTest(route=route):
                result = build_sample(route, route + "-copy")
                panel = result.widget
                try:
                    panel.resize(560, 300)
                    panel.show()
                    QApplication.processEvents()
                    view = panel.findChild(widget_type)
                    button = panel.findChild(fluentqt.Button, button_name)
                    self.assertIsNotNone(view)
                    self.assertIsNotNone(button)
                    self.assertTrue(view.isCopyMenuEnabled())
                    self.assertEqual(view.editTriggers(), QAbstractItemView.NoEditTriggers)
                    self.assertEqual(view.selectionMode(), fluentqt.SelectionMode.Extended)
                    selected = view.selectionModel().selectedIndexes()
                    self.assertEqual(len(selected), count)
                    self.assertIn("copySelection(True)", result.source)
                    # Exercise the real clipboard only on an isolated Qt platform.
                    if QApplication.platformName() == "offscreen":
                        completed = QSignalSpy(view.copyCompleted)
                        button.click()
                        self.assertTrue(_wait_until(lambda: completed.count() == 1))
                        self.assertTrue(completed.at(0)[0])
                        self.assertEqual(QApplication.clipboard().text(), expected)
                    else:
                        view.copyCompleted.emit(True)
                    toast = next(iter(self._action_toasts(panel)), None)
                    self.assertIsNotNone(toast)
                    self.assertEqual(toast.severity(), fluentqt.Toast.Success)
                    view.copyCompleted.emit(False)
                    self.assertEqual(toast.severity(), fluentqt.Toast.Warning)
                    self.assertEqual(view.selectionModel().selectedIndexes(), selected)
                finally:
                    panel.close()
                    panel.deleteLater()
                    QApplication.processEvents()

    def test_project_tree_sorts_siblings_numerically_and_retains_selection(self):
        panel = build_sample("tree-view", "tree-view-projects").widget
        try:
            panel.resize(720, panel.sizeHint().height())
            panel.show()
            QApplication.processEvents()
            tree = panel.findChild(fluentqt.TreeView, "treeProjectTasks")
            self.assertIsNotNone(tree)
            self.assertFalse(tree.isHeaderHidden())
            self.assertTrue(tree.isSortingEnabled())
            self.assertEqual(tree.model().columnCount(), 4)
            self.assertEqual(tree.selectedItem().data(), "Tables")
            tree.sortByColumn(3, Qt.AscendingOrder)
            QApplication.processEvents()
            mobile = tree.model().index(0, 0)
            self.assertEqual(mobile.data(), "Mobile")
            self.assertTrue(tree.isExpanded(mobile))
            self.assertEqual([tree.model().index(i, 3, mobile).data() for i in range(2)], [2, 10])
            self.assertEqual(tree.selectedItem().data(), "Tables")
            panel.resize(340, panel.heightForWidth(340))
            QApplication.processEvents()
            self.assertGreater(tree.horizontalScrollBar().maximum(), 0)
            controls = panel.findChildren(fluentqt.ComboBox) + panel.findChildren(fluentqt.ToggleSwitch)
            self.assertEqual(len(controls), 4)
            bounds = [QRect(control.mapTo(panel, QPoint()), control.size()) for control in controls]
            for i, rect in enumerate(bounds):
                self.assertTrue(panel.rect().contains(rect))
                self.assertLess(rect.bottom(), tree.y())
                self.assertFalse(any(rect.intersects(other) for other in bounds[:i]))
        finally:
            panel.close()
            panel.deleteLater()
            QApplication.processEvents()

    def test_project_tree_controls_resize_and_edit_nested_rows(self):
        from PySide6.QtWidgets import QLineEdit
        from fluentqt_gallery.native_source_files import source_files_for_sample

        result = build_sample("tree-view", "tree-view-projects")
        panel = result.widget
        try:
            panel.resize(720, panel.sizeHint().height())
            panel.show()
            QApplication.processEvents()
            tree = panel.findChild(fluentqt.TreeView, "treeProjectTasks")
            density = panel.findChild(fluentqt.ComboBox, "treeDensity")
            lines = panel.findChild(fluentqt.ComboBox, "treeGridLines")
            banding = panel.findChild(fluentqt.ToggleSwitch, "treeAlternatingRows")
            editable = panel.findChild(fluentqt.ToggleSwitch, "treeEditable")
            GLV = fluentqt.TreeView.GridLinesVisibility
            ET = QAbstractItemView.EditTrigger
            self.assertEqual(tree.defaultRowHeight(), 36)
            self.assertEqual(tree.gridLinesVisibility(), GLV.Horizontal)
            self.assertTrue(tree.alternatingRowColors())
            self.assertEqual(tree.editTriggers(), ET.NoEditTriggers)
            task = tree.selectedItem()
            self.assertTrue(task.parent().isValid())
            for i, height in enumerate((30, 36, 44)):
                density.setCurrentIndex(i)
                QApplication.processEvents()
                self.assertEqual(tree.defaultRowHeight(), height)
                self.assertEqual(tree.visualRect(task).height(), height)
                self.assertEqual(tree.selectedItem(), task)
            for i, mode in enumerate((GLV.None_, GLV.Horizontal, GLV.Vertical, GLV.Both)):
                lines.setCurrentIndex(i)
                self.assertEqual(tree.gridLinesVisibility(), mode)
            banding.setIsOn(False)
            self.assertFalse(tree.alternatingRowColors())

            editable.setIsOn(True)
            self.assertEqual(tree.editTriggers(), ET.DoubleClicked | ET.EditKeyPressed)
            for column in range(4):
                cell = task.siblingAtColumn(column)
                self.assertEqual(bool(cell.flags() & Qt.ItemIsEditable), column in (1, 2))
            owner = task.siblingAtColumn(1)
            point = tree.visualRect(owner).center()
            QTest.mouseClick(tree.viewport(), Qt.LeftButton, Qt.NoModifier, point)
            QTest.mouseDClick(tree.viewport(), Qt.LeftButton, Qt.NoModifier, point)
            QApplication.processEvents()
            editor = tree.findChild(QLineEdit)
            self.assertIsNotNone(editor)
            editor.setText("Alex")
            QTest.keyClick(editor, Qt.Key_Return)
            QApplication.processEvents()
            editable.setIsOn(False)
            self.assertEqual(tree.editTriggers(), ET.NoEditTriggers)
            self.assertEqual(owner.data(), "Alex")

            source, = source_files_for_sample("tree-view-projects", result)
            self.assertIn("panel.show()", source["code"])
            for method in ("setDefaultRowHeight", "setGridLinesVisibility", "setAlternatingRowColors", "setEditTriggers"):
                self.assertIn(method, result.source)
        finally:
            panel.close()
            panel.deleteLater()
            QApplication.processEvents()

    def test_tree_column_header_sample_keeps_rows_below_toggled_header(self):
        result = build_sample("tree-view", "tree-view-column-headers")
        root = result.widget
        try:
            root.resize(500, 300)
            root.show()
            QApplication.processEvents()
            tree = root.findChild(fluentqt.TreeView, "treeColumnHeaders")
            toggle = root.findChild(fluentqt.Button)
            self.assertIsNotNone(tree)
            self.assertIsNotNone(toggle)
            self.assertFalse(tree.isHeaderHidden())
            self.assertEqual(tree.header().geometry().bottom() + 1, tree.viewport().y())
            toggle.click()
            QApplication.processEvents()
            self.assertTrue(tree.isHeaderHidden())
            heading = root.findChild(fluentqt.Label, "externalTreeHeader")
            self.assertIsNotNone(heading)
            self.assertEqual(heading.geometry().bottom() + 1, tree.viewport().mapTo(root, QPoint()).y())
            toggle.click()
            QApplication.processEvents()
            self.assertFalse(tree.isHeaderHidden())
            self.assertEqual(tree.header().geometry().bottom() + 1, tree.viewport().y())
        finally:
            root.close()
            root.deleteLater()
            QApplication.processEvents()

    def test_tree_view_delegate_uses_native_indicator_motion_contract(self):
        result = build_sample("tree-view", "tree-view-basic")
        tree = result.widget
        hierarchy_changes = QSignalSpy(tree.indicatorHierarchyTransitionChanged)
        try:
            delegate = tree.itemDelegate()
            paint_names = set(delegate.paint.__func__.__code__.co_names)
            self.assertIn("selectedIndicatorProgress", paint_names)
            self.assertIn("isIndicatorMotionActiveForIndex", paint_names)
            self.assertIn("indicatorMotionDirection", paint_names)
            self.assertIn("indicatorHierarchyTransition", paint_names)
            self.assertTrue(tree.isIndicatorMotionAnimationEnabled())

            tree.resize(520, 252)
            tree.show()
            _qwait(20)
            parent_index = tree.model().index(0, 0)
            child_index = tree.model().index(0, 0, parent_index)
            tree.setSelectedItem(child_index)
            QApplication.processEvents()
            self.assertEqual(tree.indicatorMotionCurrentIndex(), child_index)
            self.assertEqual(
                tree.indicatorHierarchyTransition(),
                fluentqt.TreeView.IndicatorHierarchyTransition.Inward,
            )
        finally:
            changes_before_teardown = hierarchy_changes.count()
            tree.close()
            delete_qobject(tree)
            self.assertEqual(hierarchy_changes.count(), changes_before_teardown,
                             "Teardown must not notify slots using the destroyed TreeView")

    def test_editing_command_sample_keeps_default_text_edit_sizing(self):
        entry = ENTRY_BY_ROUTE_ID["line-edit"]
        sample = next(s for s in entry.samples if s.id == "line-edit-editing-commands")
        card, result = _build_sample_card(entry, sample, None)
        defaults = fluentqt.TextEdit()
        try:
            editor = card.findChild(fluentqt.TextEdit)
            line = card.findChild(fluentqt.LineEdit)
            self.assertIsNotNone(editor)
            self.assertIsNotNone(line)
            self.assertEqual(editor.minVisibleLines(), defaults.minVisibleLines())
            self.assertEqual(editor.maxVisibleLines(), defaults.maxVisibleLines())
            self.assertEqual(editor.isAutoResizeEnabled(), defaults.isAutoResizeEnabled())
            labels = card.findChildren(fluentqt.Label)
            self.assertTrue(any(label.buddy() is line and "LineEdit" in label.text() for label in labels))
            self.assertTrue(any(label.buddy() is editor and "TextEdit" in label.text() for label in labels))
            self.assertNotIn("setMinVisibleLines(2)", result.source)
            self.assertNotIn("setMaxVisibleLines(2)", result.source)
        finally:
            card.close()
            card.deleteLater()
            defaults.deleteLater()
            QApplication.processEvents()

    def test_command_bar_reuses_the_gallery_window_editing_router(self):
        window = GalleryWindow(startup_visuals=False)
        window.show()
        try:
            window.navigate(
                "command-bar", record_history=False, animated=False
            )
            _qwait(20)
            routers = window.findChildren(fluentqt.EditingCommandRouter)
            self.assertEqual(len(routers), 1)
            router = routers[0]
            self.assertIs(router.scopeWindow(), window)

            editor = window.findChild(
                fluentqt.LineEdit,
                "Gallery.CommandBar.EditingTarget",
            )
            self.assertIsNotNone(editor)
            page = window._pages["command-bar"][1]
            result = next(
                item
                for item in page._gallery_sample_results
                if item.sample_id == "command-bar-editing-router"
            )
            namespace = result.widget._fluentqt_gallery_source_namespace
            self.assertIs(namespace["router"], router)
            editor = namespace["editor"]
            page.ensureWidgetVisible(editor, 40, 180)
            _qwait(20)
            QApplication.clipboard().clear()
            editor.setFocus(Qt.FocusReason.OtherFocusReason)
            editor.selectAll()
            _qwait(20)
            command = fluentqt.EditingCommandRouter.Command.Copy
            self.assertTrue(router.hasActiveTarget())
            self.assertTrue(router.canExecute(command))
            self.assertTrue(router.action(command).isEnabled())
            self.assertIn("Copy: on", namespace["status"].text())

            bar = namespace["bar"]
            copy_button = next(
                button
                for button in bar.findChildren(fluentqt.Button)
                if button.text() == "Copy" and button.isVisible()
            )
            self.assertTrue(copy_button.isEnabled())
            copy_button.setFocus(Qt.FocusReason.MouseFocusReason)
            editor.deselect()
            _qwait(20)
            self.assertTrue(router.canExecute(command))
            self.assertTrue(copy_button.isEnabled())
            QTest.mouseClick(copy_button, Qt.MouseButton.LeftButton)
            _qwait(20)
            self.assertEqual(
                QApplication.clipboard().text(),
                "Review the release notes before Friday",
            )

            editor.setText("Cut this text")
            editor.setFocus(Qt.FocusReason.OtherFocusReason)
            editor.selectAll()
            _qwait(20)
            cut_command = fluentqt.EditingCommandRouter.Command.Cut
            cut_button = next(
                button
                for button in bar.findChildren(fluentqt.Button)
                if button.text() == "Cut" and button.isVisible()
            )
            cut_button.setFocus(Qt.FocusReason.MouseFocusReason)
            editor.deselect()
            _qwait(20)
            self.assertTrue(router.canExecute(cut_command))
            self.assertTrue(cut_button.isEnabled())
            QTest.mouseClick(cut_button, Qt.MouseButton.LeftButton)
            _qwait(20)
            self.assertEqual(editor.text(), "")
            self.assertEqual(
                QApplication.clipboard().text(), "Cut this text"
            )
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_command_surfaces_and_icons_follow_the_effective_theme(self):
        cases = (
            (
                "command-bar",
                "command-bar-responsive-overflow",
                "panel",
                "bar",
                "primaryActions",
            ),
            (
                "command-bar-flyout",
                "command-bar-flyout-show-modes",
                "photo",
                "flyout",
                "primaryActions",
            ),
        )
        for route_id, sample_id, child_name, owner_name, actions_name in cases:
            with self.subTest(route=route_id, sample=sample_id):
                result = build_sample(route_id, sample_id)
                try:
                    namespace = (
                        result.widget._fluentqt_gallery_source_namespace
                    )
                    root = namespace["root"]
                    child = namespace[child_name]
                    owner = namespace[owner_name]
                    self.assertIsInstance(root, fluentqt.FluentWidget)
                    self.assertIsInstance(child, fluentqt.FluentWidget)
                    actions = getattr(owner, actions_name)()
                    action = next(
                        item for item in actions if not item.isSeparator()
                    )
                    previous_icon_key = action.icon().cacheKey()
                    target = (
                        fluentqt.Theme.Light
                        if fluentqt.theme_uses_dark_appearance(
                            root.effective_theme()
                        )
                        else fluentqt.Theme.Dark
                    )
                    root.setProperty("fluentThemeOverride", int(target))
                    _refresh_fluent_subtree(root)
                    QApplication.processEvents()
                    self.assertEqual(root.effective_theme(), target)
                    self.assertEqual(child.effective_theme(), target)
                    self.assertNotEqual(
                        action.icon().cacheKey(), previous_icon_key
                    )
                finally:
                    result.widget.close()
                    result.widget.deleteLater()
                    QApplication.processEvents()

    def test_theme_refresh_handles_item_view_update_overload(self):
        root = QWidget()
        view = fluentqt.ListView(root)
        _refresh_fluent_subtree(root)
        self.assertTrue(shiboken6.isValid(view))
        root.deleteLater()
        QCoreApplication.sendPostedEvents(None, QEvent.DeferredDelete)

    def test_sample_cards_preserve_backgroundless_collection_surfaces(self):
        parent = QWidget()
        checked_views = 0
        try:
            for route_id in ("list-view", "tree-view", "timeline"):
                entry = ENTRY_BY_ROUTE_ID[route_id]
                for sample in entry.samples:
                    with self.subTest(route=route_id, sample=sample.id):
                        card, result = _build_sample_card(
                            entry, sample, parent
                        )
                        views = []
                        if isinstance(
                            result.widget, QAbstractItemView
                        ):
                            views.append(result.widget)
                        views.extend(
                            result.widget.findChildren(QAbstractItemView)
                        )
                        backgroundless_views = [
                            view
                            for view in views
                            if callable(
                                getattr(view, "backgroundVisible", None)
                            )
                            and not view.backgroundVisible()
                        ]
                        self.assertTrue(backgroundless_views)
                        for view in backgroundless_views:
                            self.assertTrue(
                                view.property(
                                    "fluentPreserveParentSurface"
                                )
                            )
                            self.assertIsNotNone(view.viewport())
                            self.assertTrue(
                                view.viewport().property(
                                    "fluentPreserveParentSurface"
                                )
                            )
                            checked_views += 1
                        card.deleteLater()
                        QCoreApplication.sendPostedEvents(
                            None, QEvent.DeferredDelete
                        )
            self.assertGreaterEqual(checked_views, 12)
        finally:
            parent.deleteLater()
            QCoreApplication.sendPostedEvents(None, QEvent.DeferredDelete)

    def test_custom_samples_follow_the_local_preview_theme(self):
        original_theme = fluentqt.current_theme()
        fluentqt.set_theme(fluentqt.Theme.Light)
        preview = fluentqt.Card()
        preview.setProperty(
            "fluentThemeOverride", int(fluentqt.Theme.Dark)
        )
        cases = (
            (
                "tree-view",
                "tree-view-basic",
                "row_delegate",
                "_theme_snapshot(self)",
            ),
            (
                "navigation-view",
                "navigation-view-chrome-slots",
                "surface",
                "_theme_tokens(self)",
            ),
        )
        try:
            for route_id, sample_id, context_name, source_marker in cases:
                with self.subTest(route=route_id, sample=sample_id):
                    result = build_sample(route_id, sample_id, preview)
                    try:
                        namespace = (
                            result.widget._fluentqt_gallery_source_namespace
                        )
                        snapshot = _theme_snapshot(namespace[context_name])
                        self.assertEqual(
                            snapshot["theme"], int(fluentqt.Theme.Dark)
                        )
                        self.assertEqual(
                            QColor(snapshot["colors"]["textPrimary"]),
                            QColor("#ffffff"),
                        )
                        self.assertIn(source_marker, result.preview_source)
                        self.assertNotIn(
                            "_theme_tokens()", result.preview_source
                        )
                    finally:
                        result.widget.close()
                        result.widget.deleteLater()
        finally:
            preview.deleteLater()
            fluentqt.set_theme(original_theme)
            QCoreApplication.sendPostedEvents(None, QEvent.DeferredDelete)

    def test_automated_gallery_keeps_native_photo_loading_contract(self):
        previous = QApplication.instance().property(
            "fluentqtGalleryAutomated"
        )
        QApplication.instance().setProperty(
            "fluentqtGalleryAutomated", True
        )
        result = build_sample("flow-view", "flow-view-basic")
        try:
            from PySide6.QtCore import QBuffer, QIODevice
            from PySide6.QtGui import QPixmap, QPixmapCache

            model = result.widget.model()
            index = model.index(0, 0)
            role = int(Qt.ItemDataRole.UserRole) + 701
            fallback = index.data(role).toImage()
            self.assertFalse(fallback.isNull())
            QPixmapCache.clear()
            self.assertEqual(index.data(role).toImage(), fallback)
            photo = QPixmap(16, 12)
            photo.fill(QColor("red"))
            buffer = QBuffer()
            buffer.open(QIODevice.OpenModeFlag.WriteOnly)
            self.assertTrue(photo.save(buffer, "PNG"))
            model.setData(index, buffer.data(), role)
            QPixmapCache.clear()
            self.assertEqual(index.data(role).toImage().pixelColor(3, 4), QColor("red"))
            self.assertIsNotNone(
                getattr(
                    result.widget,
                    "_gallery_photo_network_manager",
                    None,
                )
            )
            self.assertGreaterEqual(
                getattr(
                    result.widget,
                    "_gallery_photo_network_pending",
                    -1,
                ),
                0,
            )
            self.assertEqual(
                len(result.widget._gallery_photo_network_replies),
                result.widget._gallery_photo_network_pending,
            )
        finally:
            QApplication.instance().setProperty(
                "fluentqtGalleryAutomated", previous
            )
            result.widget.deleteLater()
            QApplication.processEvents()

    def test_long_combo_box_sample_compares_popup_placement(self):
        entry = ENTRY_BY_ROUTE_ID["combobox"]
        sample = next(item for item in entry.samples if item.id == "combobox-many-items")
        card, result = _build_sample_card(entry, sample, None)
        try:
            box = card.findChild(fluentqt.ComboBox)
            align = card.findChild(fluentqt.CheckBox)
            self.assertTrue(align.isChecked())
            self.assertTrue(box.isPopupAlignedToSelection())
            align.click()
            self.assertFalse(box.isPopupAlignedToSelection())
            self.assertEqual(box.currentIndex(), 5)
        finally:
            card.close()
            card.deleteLater()
            QApplication.processEvents()

    def test_snapshot_network_pending_count_uses_visible_route(self):
        window = GalleryWindow(startup_visuals=False)
        window.navigate("flow-view", animated=False)
        QApplication.processEvents()
        try:
            self.assertGreaterEqual(
                _pending_gallery_network_requests(window), 0
            )
            window.navigate("button", animated=False)
            QApplication.processEvents()
            self.assertEqual(_pending_gallery_network_requests(window), 0)
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_input_examples_keep_visible_fields_when_columns_wrap(self):
        scenes = (
            ("line-edit", "line-edit-trailing-content", "galleryTrailingWidth", "galleryTrailingName"),
            ("auto-suggest-box", "auto-suggest-box-async", "asyncProjectSearch", "asyncProjectSearchSlow"),
            ("combobox", "combobox-editable", "galleryEditableComboBox", "galleryCustomComboBox"),
        )
        for route, sample_id, first_name, second_name in scenes:
            entry = ENTRY_BY_ROUTE_ID[route]
            sample = next(sample for sample in entry.samples if sample.id == sample_id)
            card, result = _build_sample_card(entry, sample, None)
            try:
                first = card.findChild(QWidget, first_name)
                second = card.findChild(QWidget, second_name)
                self.assertIsNotNone(first)
                self.assertIsNotNone(second)
                for direction in (Qt.LeftToRight, Qt.RightToLeft):
                    card.setLayoutDirection(direction)
                    for width in (900, 844, 845, 846, 420, 900):
                        with self.subTest(sample=sample_id, direction=direction, width=width):
                            card.resize(width, card.sizeHint().height())
                            card.show()
                            self.assertTrue(QTest.qWaitForWindowExposed(card))
                            self.assertTrue(_wait_until(lambda: card.width() == width))
                            QApplication.processEvents()
                            # Nested layout requests can arrive after the native resize.
                            self.assertTrue(_wait_until(lambda: (
                                first.width() == 370 and second.width() == 370
                                if width >= 846 else
                                second.mapTo(card, QPoint()).y() > first.mapTo(card, QPoint()).y() + first.height()
                            )))
                            a = first.mapTo(card, QPoint())
                            b = second.mapTo(card, QPoint())
                            self.assertEqual(first.height(), 32)
                            self.assertEqual(second.height(), 32)
                            self.assertTrue(card.rect().contains(a))
                            self.assertTrue(card.rect().contains(b))
                            if width >= 846:
                                self.assertEqual(first.width(), 370)
                                self.assertEqual(second.width(), 370)
                                self.assertEqual(a.y(), b.y())
                                self.assertEqual(a.x() < b.x(), direction == Qt.LeftToRight)
                            else:
                                self.assertGreater(b.y(), a.y() + first.height())
            finally:
                card.close()
                card.deleteLater()
                QApplication.processEvents()

    def test_native_root_group_layout_contract_is_applied(self):
        grouped_samples = {
            key: sample
            for key, sample in SAMPLE_BY_KEY.items()
            if sample.preview_orientation is not None
        }
        expected_keys = {
            (component["id"], sample["id"])
            for component in CONTRACT["components"] if component["id"] in ENTRY_BY_ROUTE_ID
            for sample in component["samples"] if (sample.get("preview_layout") or {}).get("orientation")
        }
        self.assertEqual(set(grouped_samples), expected_keys)
        self.assertTrue({
            ("setting-card", "setting-card-basic"), ("setting-card", "setting-card-clickable"),
            ("setting-card", "setting-card-responsive"), ("setting-group", "setting-group-basic"),
            ("setting-group", "setting-group-expander"),
        } <= expected_keys)
        expected_types = {
            "horizontal": QHBoxLayout,
            "vertical": QVBoxLayout,
        }
        expected_alignments = {
            "horizontal": Qt.AlignLeft | Qt.AlignVCenter,
            "vertical": Qt.AlignTop | Qt.AlignLeft,
        }
        for (route_id, sample_id), sample in grouped_samples.items():
            with self.subTest(route=route_id, sample=sample_id):
                result = build_sample(route_id, sample_id)
                try:
                    layout = result.widget.layout()
                    self.assertIsInstance(
                        layout,
                        expected_types[sample.preview_orientation],
                    )
                    margins = layout.contentsMargins()
                    self.assertEqual(
                        (
                            margins.left(),
                            margins.top(),
                            margins.right(),
                            margins.bottom(),
                        ),
                        (0, 0, 0, 0),
                    )
                    self.assertEqual(layout.spacing(), sample.preview_spacing)
                    self.assertEqual(
                        layout.alignment(),
                        expected_alignments[sample.preview_orientation],
                    )
                finally:
                    result.widget.close()
                    result.widget.deleteLater()

    def test_high_risk_samples_match_native_gallery_geometry_and_models(self):
        def dispose(result):
            if shiboken6.isValid(result.widget):
                result.widget.close()

        result = build_sample(
            "annotated-scrollbar", "annotated-scrollbar-basic"
        )
        try:
            self.assertEqual(result.widget.size(), QSize(390, 300))
            bar = result.widget.findChild(fluentqt.AnnotatedScrollBar)
            self.assertIsNotNone(bar)
            self.assertEqual(bar.size(), QSize(148, 300))
            self.assertEqual((bar.minimum(), bar.maximum()), (0, 960))
            self.assertEqual(bar.pageStep(), 120)
            self.assertEqual(bar.labelColumnWidth(), 56)
            self.assertEqual(bar.indicatorWidth(), 32)
            self.assertEqual(
                tuple((label.text, label.offset, label.detailText) for label in bar.labels()),
                tuple(
                    (
                        str(year),
                        (2023 - year) * 120,
                        "October {0}".format(year),
                    )
                    for year in range(2023, 2014, -1)
                ),
            )
            texts = {label.text() for label in result.widget.findChildren(fluentqt.Label)}
            self.assertTrue(
                {"Offset: 0", "Current label: 2023", "Detail: October 2023"}
                <= texts
            )
        finally:
            dispose(result)

        result = build_sample(
            "annotated-scrollbar", "annotated-scrollbar-scrollview"
        )
        try:
            self.assertEqual(result.widget.size(), QSize(542, 354))
            scroll = result.widget.findChild(fluentqt.ScrollView)
            bar = result.widget.findChild(fluentqt.AnnotatedScrollBar)
            self.assertEqual(scroll.size(), QSize(380, 320))
            self.assertEqual(bar.size(), QSize(150, 320))
            self.assertEqual(bar.preferredSize(), QSize(150, 320))
            self.assertEqual(bar.minimumBarSize(), QSize(120, 220))
            self.assertEqual(bar.labelColumnWidth(), 86)
            self.assertEqual(bar.minimumLabelSpacing(), 56)
            self.assertEqual(bar.indicatorWidth(), 34)
            self.assertEqual(bar.caretSize(), QSize(16, 18))
            self.assertEqual(
                tuple((label.text, label.offset) for label in bar.labels()),
                (
                    ("Azure", 0),
                    ("Crimson", 900),
                    ("Cyan", 2430),
                    ("Fuchsia", 2700),
                    ("Gold", 4770),
                ),
            )
            self.assertEqual(scroll.contentWidget().size(), QSize(380, 7560))
            texts = {label.text() for label in result.widget.findChildren(fluentqt.Label)}
            self.assertIn("Section: Azure - offset 0", texts)
        finally:
            dispose(result)

        result = build_sample(
            "annotated-scrollbar", "annotated-scrollbar-label-density"
        )
        try:
            self.assertEqual(result.widget.size(), QSize(382, 360))
            bar = result.widget.findChild(fluentqt.AnnotatedScrollBar)
            slider = result.widget.findChild(fluentqt.Slider)
            self.assertEqual(bar.size(), QSize(144, 360))
            self.assertEqual(len(bar.labels()), 12)
            self.assertEqual(
                (slider.minimum(), slider.maximum(), slider.value()),
                (180, 360, 360),
            )
            self.assertEqual((slider.singleStep(), slider.pageStep()), (20, 40))
            self.assertEqual(slider.size(), QSize(220, 36))
            texts = {label.text() for label in result.widget.findChildren(fluentqt.Label)}
            self.assertTrue(
                {"Height: 360 px", "Visible labels: 12 of 12"} <= texts
            )
            result.widget.show()
            QApplication.processEvents()
            initial_size = result.widget.size()
            initial_bar_top = bar.y()
            slider.setValue(220)
            QApplication.processEvents()
            self.assertEqual(result.widget.size(), initial_size)
            self.assertEqual(result.widget.size(), QSize(382, 360))
            self.assertEqual(bar.height(), 220)
            self.assertEqual(bar.y(), initial_bar_top)
            self.assertEqual(bar.y(), 0)
        finally:
            dispose(result)

        result = build_sample("flow-view", "flow-view-basic")
        try:
            view = result.widget
            self.assertEqual(view.size(), QSize(540, 282))
            self.assertEqual(view.defaultItemSize(), QSize(160, 118))
            self.assertEqual(view.minimumItemSize(), QSize(140, 100))
            self.assertEqual(view.maximumItemSize(), QSize(180, 128))
            self.assertEqual((view.horizontalSpacing(), view.verticalSpacing()), (10, 10))
            self.assertEqual(view.model().rowCount(), 9)
            self.assertEqual(view.selectedIndex(), 0)
            self.assertIn(
                "self._grid_view is None and hovered and not selected",
                result.preview_source,
            )
        finally:
            dispose(result)

        result = build_sample("grid-view", "grid-view-basic")
        try:
            view = result.widget
            self.assertEqual(view.size(), QSize(508, 256))
            self.assertEqual(view.cellSize(), QSize(150, 112))
            self.assertEqual(view.maxColumns(), 3)
            self.assertEqual((view.horizontalSpacing(), view.verticalSpacing()), (10, 10))
            self.assertEqual(view.model().rowCount(), 8)
            self.assertEqual(view.selectedIndex(), 0)
            self.assertEqual(
                view.itemDelegate().sizeHint(None, view.model().index(0, 0)),
                view.gridSize(),
            )
            self.assertIn(
                "scrim.setColorAt(0.0, QColor(0, 0, 0, 20))",
                result.preview_source,
            )
            self.assertIn(
                "scrim.setColorAt(1.0, QColor(0, 0, 0, 150))",
                result.preview_source,
            )
            self.assertIn('QFont("FluentQt Icons")', result.preview_source)
            self.assertIn("\ue73e", result.preview_source)
        finally:
            dispose(result)

        for sample_id in (
            "data-grid-large-read-only",
            "data-grid-column-selection",
            "data-grid-edit-validation",
            "data-grid-checkable-rows",
            "data-grid-custom-cells",
        ):
            result = build_sample("data-grid", sample_id)
            try:
                self.assertIsInstance(result.widget, fluentqt.DataGrid)
                self.assertFalse(result.widget.isScrollChainingEnabled())
                self.assertNotIn(
                    "grid.setScrollChainingEnabled(True)",
                    result.source,
                )
            finally:
                dispose(result)

        for sample_id in ("data-grid-advanced-options", "data-grid-order-totals"):
            result = build_sample("data-grid", sample_id)
            try:
                grid = result.widget.findChild(fluentqt.DataGrid)
                self.assertIsNotNone(grid)
                self.assertFalse(grid.isScrollChainingEnabled())
            finally:
                dispose(result)

        result = build_sample("scroll-view", "scroll-view-content-zoom")
        try:
            buttons = result.widget.findChildren(fluentqt.Button)
            self.assertEqual(
                tuple(button.text() for button in buttons),
                ("Zoom out", "Reset", "Zoom in"),
            )
            controls = buttons[0].parentWidget()
            self.assertIsNotNone(controls)
            self.assertIsInstance(controls.layout(), QHBoxLayout)
            self.assertTrue(
                controls.layout().alignment() & Qt.AlignLeft
            )
            self.assertEqual(controls.layout().spacing(), 8)
            self.assertTrue(
                all(button.minimumWidth() == 74 for button in buttons)
            )
            scroll_view = result.widget.findChild(fluentqt.ScrollView)
            self.assertEqual(scroll_view.size(), QSize(420, 240))
            self.assertEqual(
                scroll_view.contentWidget().size(), QSize(760, 520)
            )
        finally:
            dispose(result)

        result = build_sample(
            "flip-view", "flip-view-external-navigation"
        )
        try:
            self.assertIsInstance(result.widget.layout(), QVBoxLayout)
            margins = result.widget.layout().contentsMargins()
            self.assertEqual(
                (
                    margins.left(),
                    margins.top(),
                    margins.right(),
                    margins.bottom(),
                ),
                (0, 0, 0, 0),
            )
            self.assertEqual(result.widget.layout().spacing(), 10)
            flip_view = result.widget.findChild(fluentqt.FlipView)
            self.assertEqual(flip_view.size(), QSize(360, 168))
            buttons = result.widget.findChildren(fluentqt.Button)
            self.assertEqual(
                tuple(button.text() for button in buttons),
                ("Previous", "Next"),
            )
            controls = buttons[0].parentWidget()
            self.assertIsInstance(controls.layout(), QHBoxLayout)
            self.assertEqual(controls.layout().spacing(), 8)
            self.assertTrue(controls.layout().alignment() & Qt.AlignLeft)
            self.assertTrue(controls.layout().alignment() & Qt.AlignVCenter)
            status = next(
                label
                for label in result.widget.findChildren(fluentqt.Label)
                if label.text().startswith("Current page:")
            )
            buttons[1].click()
            self.assertEqual(flip_view.currentIndex(), 1)
            self.assertEqual(status.text(), "Current page: 2")
        finally:
            dispose(result)

        result = build_sample("flip-view", "flip-view-basic")
        try:
            self.assertTrue(result.widget.isDragToFlipEnabled())
            self.assertIn("setDragToFlipEnabled(True)", result.source)
            pages = result.widget.findChildren(QLabel)
            self.assertEqual(len(pages), 3)
            self.assertTrue(all(page.text() == "" for page in pages))
            self.assertTrue(
                all(page.alignment() == Qt.AlignCenter for page in pages)
            )
            self.assertIn(
                "Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignBottom",
                result.preview_source,
            )
            self.assertEqual(result.widget.pageCount(), 3)
            self.assertEqual(result.source.count("addOwnedPage("), 3)
        finally:
            dispose(result)

        result = build_sample("flip-view", "flip-view-vertical")
        try:
            self.assertTrue(result.widget.isDragToFlipEnabled())
            self.assertEqual(result.widget.pageCount(), 3)
            self.assertEqual(
                result.widget.orientation(), Qt.Orientation.Vertical
            )
            self.assertEqual(result.source.count("addOwnedPage("), 3)
        finally:
            dispose(result)

        result = build_sample("color-picker", "color-picker-rgba")
        try:
            swatch = next(
                widget
                for widget in result.widget.findChildren(QWidget)
                if widget.size() == QSize(64, 40)
            )
            status_row = swatch.parentWidget()
            self.assertIsInstance(status_row.layout(), QHBoxLayout)
            self.assertEqual(
                status_row.layout().alignment(),
                Qt.AlignLeft | Qt.AlignVCenter,
            )
        finally:
            dispose(result)

        result = build_sample("checkbox", "checkbox-select-all")
        try:
            child_boxes = tuple(
                box
                for box in result.widget.findChildren(fluentqt.CheckBox)
                if box.text() in {"Mail", "Calendar", "People"}
            )
            self.assertEqual(len(child_boxes), 3)
            children = child_boxes[0].parentWidget()
            self.assertIsInstance(children.layout(), QVBoxLayout)
            self.assertEqual(
                children.layout().alignment(),
                Qt.AlignTop | Qt.AlignLeft,
            )
        finally:
            dispose(result)

        result = build_sample("scrollbar", "scrollbar-basic")
        try:
            bars = result.widget.findChildren(fluentqt.ScrollBar)
            horizontal = next(
                bar for bar in bars if bar.orientation() == Qt.Horizontal
            )
            vertical = next(
                bar for bar in bars if bar.orientation() == Qt.Vertical
            )
            horizontal_column = horizontal.parentWidget()
            row = vertical.parentWidget()
            self.assertEqual(
                horizontal_column.layout().alignment(),
                Qt.AlignTop | Qt.AlignLeft,
            )
            self.assertEqual(
                row.layout().alignment(),
                Qt.AlignLeft | Qt.AlignVCenter,
            )
        finally:
            dispose(result)

        result = build_sample("font-icon", "font-icon-custom-font")
        try:
            icons = result.widget.findChildren(fluentqt.FontIcon)
            self.assertEqual(len(icons), 3)
            family = fluentqt.font_for_role(fluentqt.FontRole.Body).family()
            for icon in icons:
                self.assertEqual(icon.fontFamily(), family)
                self.assertEqual(icon.glyph(), "F")
                self.assertEqual(icon.iconSize(), 24)
            self.assertEqual(icons[1].rotation(), 90.0)
            self.assertFalse(icons[2].isEnabled())
            self.assertIn("setFontFamily(family)", result.source)
        finally:
            dispose(result)

        result = build_sample("font-icon", "font-icon-optical-sizes")
        try:
            self.assertEqual(result.widget.size(), QSize(420, 104))
            self.assertEqual(
                tuple(icon.iconSize() for icon in result.widget.findChildren(fluentqt.FontIcon)),
                (12, 16, 24, 32),
            )
            captions = tuple(
                label.text()
                for label in result.widget.findChildren(fluentqt.Label)
            )
            self.assertEqual(captions, ("12 px", "16 px", "24 px", "32 px"))
            self.assertNotIn("for ", result.source)
            self.assertNotIn("values =", result.source)
            self.assertNotIn("make_icon_cell", result.source)
            for name in ("compact", "standard", "medium", "large"):
                self.assertIn(
                    "{0} = fluentqt.FontIcon("
                    "fluentqt.Typography.Icons.Search)".format(name),
                    result.source,
                )
            self.assertIn(
                "compact.setIconSize(fluentqt.Typography.IconSize.Compact)",
                result.source,
            )
            self.assertIn(
                "standard.setIconSize(fluentqt.Typography.IconSize.Standard)",
                result.source,
            )
        finally:
            dispose(result)

        result = build_sample("button", "button-icon-layouts")
        try:
            self.assertIn(
                "leading.setIconGlyph(fluentqt.Typography.Icons.Add)",
                result.source,
            )
            self.assertIn(
                'icon_only.setIconGlyph('
                "fluentqt.Typography.Icons.More)",
                result.source,
            )
            self.assertIn(
                'trailing.setIconGlyph('
                "fluentqt.Typography.Icons.ChevronRight)",
                result.source,
            )
        finally:
            dispose(result)

        result = build_sample("shimmer", "shimmer-static-phase")
        try:
            self.assertEqual(type(result.widget).__name__, "StatusInfoSampleSurface")
            shimmer = result.widget.findChild(fluentqt.Shimmer)
            self.assertEqual(shimmer.size(), QSize(260, 72))
            self.assertFalse(shimmer.isAnimationEnabled())
            self.assertAlmostEqual(shimmer.shimmerProgress(), 0.42)
            self.assertIn(
                "Progress phase: 0.42",
                {label.text() for label in result.widget.findChildren(fluentqt.Label)},
            )
        finally:
            dispose(result)

    def test_gallery_pixmap_draw_matches_cpp_logical_dpr_contract(self):
        image = QImage(
            80,
            80,
            QImage.Format.Format_ARGB32_Premultiplied,
        )
        image.setDevicePixelRatio(2.0)
        image.fill(Qt.GlobalColor.transparent)
        source = QPixmap(10, 5)
        source.fill(QColor(220, 30, 40))

        painter = QPainter(image)
        _draw_pixmap_in_logical_rect(
            painter,
            QRectF(0.0, 0.0, 40.0, 40.0),
            source,
        )
        painter.end()

        self.assertEqual(source.devicePixelRatioF(), 1.0)
        self.assertEqual(image.pixelColor(40, 19).alpha(), 0)
        self.assertEqual(image.pixelColor(40, 20), QColor(220, 30, 40))
        self.assertEqual(image.pixelColor(40, 59), QColor(220, 30, 40))
        self.assertEqual(image.pixelColor(40, 60).alpha(), 0)

    def test_gallery_svg_artwork_uses_display_resolution_and_cached_pixels(self):
        source = control_image_path("collections", "Timeline")
        self.assertEqual(source.suffix, ".svg")
        self.assertEqual(control_image_path("foundation", "QML+").name, "QMLPlus.svg")
        self.assertEqual(control_image_path("missing", "Unknown").name, "Placeholder.svg")
        with TemporaryDirectory() as temporary:
            path = Path(temporary) / "Timeline.svg"
            path.write_bytes(source.read_bytes())
            misses = _gallery_artwork_renderer.cache_info().misses
            renderer = QSvgRenderer(str(path))
            renders = []
            for dpr, physical_size in ((1.0, 36), (1.25, 45), (2.0, 72), (3.0, 108)):
                with self.subTest(dpr=dpr):
                    pixmap = _gallery_artwork_pixmap(path, QSize(36, 36), dpr)
                    self.assertEqual(pixmap.size(), QSize(physical_size, physical_size))
                    self.assertAlmostEqual(pixmap.devicePixelRatioF(), dpr)
                    self.assertEqual(
                        _gallery_artwork_pixmap(path, QSize(36, 36), dpr).cacheKey(),
                        pixmap.cacheKey(),
                    )
                    reference = QImage(pixmap.size(), QImage.Format_ARGB32_Premultiplied)
                    reference.fill(Qt.GlobalColor.transparent)
                    painter = QPainter(reference)
                    painter.setRenderHint(QPainter.Antialiasing)
                    renderer.render(painter, QRectF(QPointF(), reference.size()))
                    painter.end()
                    actual = pixmap.toImage()
                    actual.setDevicePixelRatio(1.0)
                    self.assertEqual(actual, reference)
                    renders.append(pixmap)
            self.assertEqual(_gallery_artwork_renderer.cache_info().misses - misses, 1)
            for pixmap in renders:
                self.assertEqual(
                    _gallery_artwork_pixmap(path, QSize(36, 36), pixmap.devicePixelRatioF()).cacheKey(),
                    pixmap.cacheKey(),
                )
            larger = _gallery_artwork_pixmap(path, QSize(40, 40), 3.0)
            self.assertEqual(larger.size(), QSize(120, 120))
            self.assertNotEqual(larger.cacheKey(), renders[-1].cacheKey())

    def test_gallery_svg_artwork_paints_tiles_and_virtualized_cards_at_three_times_scale(self):
        path = control_image_path("collections", "Timeline")
        card = GalleryEntryCard("timeline", "Timeline", "", image_path=path)
        grid = GalleryEntryGrid()
        grid.resize(320, 86)
        grid.set_cards([card])
        expected = _gallery_artwork_pixmap(path, QSize(36, 36), 3.0).toImage()
        try:
            for widget, origin in ((card._icon, QPoint(6, 6)), (grid, QPoint(54, 54))):
                image = QImage(widget.size() * 3, QImage.Format_ARGB32_Premultiplied)
                image.setDevicePixelRatio(3.0)
                image.fill(Qt.GlobalColor.transparent)
                widget.render(image)
                for y in range(expected.height()):
                    for x in range(expected.width()):
                        if expected.pixelColor(x, y).alpha() == 255:
                            self.assertEqual(image.pixelColor(origin + QPoint(x, y)), expected.pixelColor(x, y))
        finally:
            delete_qobject(grid)

    def test_gallery_raster_assets_are_rendered_at_physical_dpr(self):
        for dpr, expected_app_size, expected_link_size in (
            (1.0, 18, 32),
            (1.25, 23, 40),
            (2.0, 36, 64),
            (3.0, 54, 96),
        ):
            with self.subTest(dpr=dpr):
                app_pixmap = app_icon_pixmap(18, dpr)
                self.assertEqual(
                    app_pixmap.size(),
                    QSize(expected_app_size, expected_app_size),
                )
                self.assertAlmostEqual(app_pixmap.devicePixelRatioF(), dpr)

                link_pixmap = _hero_link_pixmap(
                    "GitHub-Mark.png",
                    32,
                    QColor("#202020"),
                    dpr,
                )
                self.assertEqual(
                    max(
                        link_pixmap.width(),
                        link_pixmap.height(),
                    ),
                    expected_link_size,
                )
                self.assertGreaterEqual(
                    min(
                        link_pixmap.width(),
                        link_pixmap.height(),
                    ),
                    int(expected_link_size * 0.9),
                )
                self.assertAlmostEqual(link_pixmap.devicePixelRatioF(), dpr)

                font_pixmap = gallery_font_icon_pixmap(
                    "ic_fluent_open_16_regular",
                    16,
                    QColor("#202020"),
                    dpr,
                )
                self.assertEqual(
                    font_pixmap.size(),
                    QSize(
                        int(16 * dpr + 0.5),
                        int(16 * dpr + 0.5),
                    ),
                )
                self.assertAlmostEqual(font_pixmap.devicePixelRatioF(), dpr)

    def test_gallery_display_scale_event_refreshes_visible_raster_assets(self):
        window = GalleryWindow(startup_visuals=False)
        window.show()
        QApplication.processEvents()
        try:
            title_icon = window.findChild(
                QLabel,
                "GalleryTitleBar.AppIcon",
            )
            hero_icon = window.findChild(QLabel, "galleryHomeHeroIcon")
            self.assertIsNotNone(title_icon)
            self.assertIsNotNone(hero_icon)
            title_before = title_icon.pixmap()
            hero_before = hero_icon.pixmap()
            self.assertFalse(title_before.isNull())
            self.assertFalse(hero_before.isNull())

            screen_change = getattr(
                QEvent.Type,
                "ScreenChangeInternal",
                None,
            )
            if screen_change is None:
                self.skipTest("Qt does not expose ScreenChangeInternal")
            QApplication.sendEvent(window, QEvent(screen_change))
            _qwait(20)

            title_after = title_icon.pixmap()
            hero_after = hero_icon.pixmap()
            self.assertNotEqual(title_after.cacheKey(), title_before.cacheKey())
            self.assertNotEqual(hero_after.cacheKey(), hero_before.cacheKey())
            for label, logical_size in ((title_icon, 18), (hero_icon, 56)):
                pixmap = label.pixmap()
                dpr = max(1.0, label.devicePixelRatioF())
                self.assertAlmostEqual(pixmap.devicePixelRatioF(), dpr)
                self.assertEqual(
                    pixmap.size(),
                    QSize(
                        int(logical_size * dpr + 0.5),
                        int(logical_size * dpr + 0.5),
                    ),
                )
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_multi_select_status_wraps_complete_selection(self):
        result = build_sample(
            "multi-select-combobox",
            "multi-select-combobox-selection",
        )
        try:
            box = result.widget.findChild(fluentqt.MultiSelectComboBox)
            self.assertIsNotNone(box)
            status = next(
                label
                for label in result.widget.findChildren(fluentqt.Label)
                if label.text().startswith("Selected:")
            )

            box.selectAll()
            QApplication.processEvents()
            self.assertEqual(
                status.text(),
                "Selected: Design, Engineering, Research, Support",
            )
            self.assertTrue(status.wordWrap())
            self.assertEqual(status.width(), box.width())
            self.assertGreater(
                status.heightForWidth(status.width()),
                status.fontMetrics().height(),
            )
            self.assertIn("status.setWordWrap(True)", result.preview_source)
        finally:
            if shiboken6.isValid(result.widget):
                result.widget.close()

    def test_gallery_generated_pixels_match_cpp_argb_contract(self):
        tile = _acrylic_noise_tile()
        expected_noise = _qt_seeded_bytes(0xACE71C5E, 96 * 96)
        self.assertEqual(tile.size(), QSize(96, 96))
        for index in (0, 1, 95, 96, 4096, 9215):
            value = expected_noise[index]
            self.assertEqual(
                int(tile.pixel(index % 96, index // 96)),
                0xFF000000 | value * 0x010101,
            )

        mark = QImage(4, 1, QImage.Format_ARGB32)
        source_pixels = (
            0xFF000000,
            0xFFFFFFFF,
            0xFFFF0000,
            0x80000000,
        )
        mark_pixels = mark.bits().cast("I")
        for x, pixel in enumerate(source_pixels):
            mark_pixels[x] = pixel
        _tint_github_mark(mark, QColor(0x12, 0x34, 0x56))
        self.assertEqual(
            tuple(int(mark.pixel(x, 0)) for x in range(4)),
            (
                0xFF123456,
                0x00123456,
                0xA8123456,
                0x80123456,
            ),
        )

    def test_hero_alpha_bounds_preserve_threshold_and_pixel_extent(self):
        for image_format in (
            QImage.Format_ARGB32,
            QImage.Format_RGBA8888,
            QImage.Format_ARGB32_Premultiplied,
        ):
            with self.subTest(image_format=image_format):
                image = QImage(11, 7, image_format)
                image.fill(Qt.transparent)
                self.assertTrue(_image_alpha_bounds(image).isNull())
                image.setPixelColor(0, 0, QColor(255, 255, 255, 8))
                self.assertTrue(_image_alpha_bounds(image).isNull())
                image.setPixelColor(7, 2, QColor(20, 30, 40, 9))
                image.setPixelColor(3, 4, QColor(40, 60, 80, 255))
                image.setPixelColor(10, 6, QColor(1, 2, 3, 8))
                self.assertEqual(_image_alpha_bounds(image), QRect(3, 2, 5, 3))
                image.setPixelColor(10, 6, QColor(1, 2, 3, 9))
                self.assertEqual(_image_alpha_bounds(image), QRect(3, 2, 8, 5))
                image.fill(QColor(5, 10, 15, 255))
                self.assertEqual(_image_alpha_bounds(image), image.rect())

    def test_hero_tint_palette_cache_preserves_alpha_for_repeats_and_overflow(self):
        image = QImage(40, 40, QImage.Format_ARGB32)
        pixels = image.bits().cast("I")
        expected = []
        for index in range(1600):
            seed = index if index < 1400 else index - 1400
            source = ((seed * 17 % 256) << 24) | (seed * 41 & 0xFFFFFF)
            pixels[index] = source
            luminance = (
                ((source >> 16) & 255) * 11
                + ((source >> 8) & 255) * 16 + (source & 255) * 5
            ) // 32
            alpha = (255 - luminance) * (source >> 24) // 255
            expected.append((alpha << 24) | 0x123456)
        _tint_github_mark(image, QColor(0x12, 0x34, 0x56))
        self.assertEqual(list(image.constBits().cast("I")), expected)

    def test_particle_sample_cards_fill_width_and_controls_change_motion(self):
        entry = ENTRY_BY_ROUTE_ID["particle-backdrop"]
        for sample in entry.samples:
            self.assertTrue(sample.fill_available_width)
            card, result = _build_sample_card(entry, sample, None)
            try:
                for width in (880, 400):
                    card.resize(width, 650)
                    card.show()
                    _qwait(30)
                    preview = result.widget
                    self.assertEqual(
                        preview.width(), preview.parentWidget().width() - 40
                    )
                    self.assertLessEqual(preview.parentWidget().width(), card.width())
                if sample.id == "particle-backdrop-interaction":
                    backdrop = preview.findChild(ParticleBackdrop)
                    effect = preview.findChild(fluentqt.ComboBox, "particleEffect")
                    pause = preview.findChild(fluentqt.Button, "particlePause")
                    speed = preview.findChild(fluentqt.Slider, "particleSpeed")
                    QTest.mouseClick(pause, Qt.LeftButton)
                    self.assertFalse(backdrop.isAnimationEnabled())
                    self.assertEqual(pause.text(), "Resume motion")
                    self.assertEqual(backdrop.effect(), ParticleBackdrop.Effect.Starfield)
                    presets = (
                        ("FlowingRibbons", ParticleBackdrop.Effect.FlowingRibbons),
                        ("FloatingDots", ParticleBackdrop.Effect.FloatingDots),
                        ("Starfield", ParticleBackdrop.Effect.Starfield),
                    )
                    for index, (identifier, preset) in enumerate(presets):
                        effect.setCurrentIndex(index)
                        self.assertEqual(backdrop.effect(), preset)
                        self.assertFalse(backdrop.isAnimationEnabled())
                        self.assertIn(identifier, sample.cpp_snippet)
                    speed.setValue(150)
                    self.assertEqual(backdrop.speed(), 1.5)
                    QTest.mouseClick(pause, Qt.LeftButton)
                    self.assertTrue(backdrop.isAnimationEnabled())
            finally:
                card.close()

    def test_existing_samples_keep_preview_row_spacing(self):
        for route in ("button", "slider", "tab-view", "navigation-view"):
            entry = ENTRY_BY_ROUTE_ID[route]
            for sample in entry.samples:
                self.assertFalse(sample.fill_available_width)
                card, result = _build_sample_card(entry, sample, None)
                try:
                    row = result.widget.parentWidget().layout()
                    self.assertEqual(row.stretch(0), 0)
                    self.assertIsNotNone(row.itemAt(1).spacerItem())
                finally:
                    card.close()

    def test_sequence_samples_fill_width_and_keep_interactions_live(self):
        for route in ("timeline", "stepper"):
            entry = ENTRY_BY_ROUTE_ID[route]
            for sample in entry.samples:
                with self.subTest(route=route, sample=sample.id):
                    self.assertTrue(sample.fill_available_width)
                    card, result = _build_sample_card(entry, sample, None)
                    try:
                        root = result.widget
                        control = root.findChild(
                            fluentqt.Timeline if route == "timeline" else fluentqt.Stepper
                        )
                        is_replay = sample.id == "timeline-replay"
                        if is_replay:
                            replay = root.findChild(fluentqt.TimeScrubber, "timelineReplay")
                            self.assertIsNotNone(replay)
                            advance = next(b for b in replay.findChildren(fluentqt.Button) if b.text() == "+1")
                        widths = (880, 400, 880) if is_replay else (880, 400)
                        for width in widths:
                            card.resize(width, 650)
                            card.show()
                            _qwait(30)
                            self.assertEqual(root.width(), root.parentWidget().width() - 40)
                            if not is_replay:
                                self.assertEqual(control.width(), root.width())
                                continue

                            events = QRect(control.mapTo(root, QPoint()), control.size())
                            player = QRect(replay.mapTo(root, QPoint()), replay.size())
                            self.assertTrue(root.rect().contains(events.united(player)))
                            self.assertTrue(root.parentWidget().rect().contains(root.geometry()))
                            self.assertLessEqual(player.width(), 448)
                            if width == 880:
                                self.assertLess(events.right(), player.left())
                                self.assertAlmostEqual(events.center().y(), player.center().y(), delta=1)
                                self.assertAlmostEqual(
                                    events.united(player).center().x(), root.rect().center().x(), delta=1
                                )
                            else:
                                self.assertLess(events.bottom(), player.top())
                                self.assertAlmostEqual(events.center().x(), player.center().x(), delta=1)

                            self.assertEqual(control.model().rowCount(), 3)
                            rows = [control.visualRect(control.model().index(row, 0)) for row in range(3)]
                            for row in rows:
                                self.assertTrue(control.viewport().rect().contains(row))
                            QTest.mouseClick(control.viewport(), Qt.LeftButton, Qt.NoModifier, rows[-1].center())
                            self.assertEqual(replay.position(), 26000)
                            self.assertEqual(control.currentIndex().row(), 2)
                            self.assertTrue(advance.isVisible())
                            QTest.mouseClick(advance, Qt.LeftButton)
                            self.assertEqual(replay.position(), 26000 + replay.frameStep())
                        if is_replay:
                            replay.setPosition(9000)
                            self.assertEqual(control.currentIndex().row(), 0)
                        elif route == "timeline":
                            change = root.findChild(fluentqt.Button, "timelineChangeState")
                            QTest.mouseClick(change, Qt.LeftButton)
                            self.assertEqual(
                                control.model().index(1, 0).data(fluentqt.Timeline.DataRole.StatusRole),
                                fluentqt.Timeline.Status.Success,
                            )
                        else:
                            toggle = root.findChild(fluentqt.Button, "stepperToggleError")
                            QTest.mouseClick(toggle, Qt.LeftButton)
                            self.assertEqual(control.itemAt(1).state, fluentqt.Stepper.State.Error)
                            control.findChildren(fluentqt.Button, "stepperStep")[0].click()
                            self.assertEqual(control.currentIndex(), 0)
                            self.assertEqual(control.itemAt(1).state, fluentqt.Stepper.State.Error)
                    finally:
                        card.close()
                        card.deleteLater()

    def test_sample_card_preview_growth_settles_scroll_layout(self):
        for width in (720, 420):
            with self.subTest(width=width):
                page = build_component_page(ENTRY_BY_ROUTE_ID["button"], lambda _route: None)
                page.resize(width, 280)
                first, second = page._gallery_sample_cards[:2]
                content = page._gallery_content
                spacing = first.parentWidget().layout().spacing()
                try:
                    page.show()
                    self.assertGreaterEqual(second.y(), first.geometry().bottom() + 1 + spacing)
                    QApplication.processEvents()
                    before_height = first.height()
                    before_second_top = second.y()
                    before_content_height = content.height()

                    preview = first._gallery_preview_widget
                    preview.setMinimumHeight(preview.height() + 240)
                    first.resize(first.width() + 1, first.height())
                    # Check before posted layout requests can repair stale siblings.
                    self.assertGreater(first.height(), before_height)
                    self.assertGreater(second.y(), before_second_top)
                    self.assertGreaterEqual(second.y(), first.geometry().bottom() + 1 + spacing)
                    self.assertGreater(content.height(), before_content_height)
                    self.assertGreaterEqual(content.height(), content.layout().minimumSize().height())
                finally:
                    page.close()
                    page.deleteLater()
                    QApplication.processEvents()

    def test_narrow_prompt_composer_sample_can_stop_generation(self):
        page = build_component_page(ENTRY_BY_ROUTE_ID["prompt-composer"], lambda _route: None)
        try:
            page.resize(420, 680)
            page.show()
            QApplication.processEvents()
            composer = page.findChild(fluentqt.PromptComposer, "samplePromptComposerStreaming")
            self.assertIsNotNone(composer)
            button = composer.findChild(fluentqt.Button, "PromptComposerActionButton")
            viewport = page.viewport()
            scrollbar = page.verticalScrollBar()
            def action_visible():
                center = button.mapTo(viewport, button.rect().center())
                scrollbar.setValue(scrollbar.value() + center.y() - viewport.height() // 2)
                top_left = button.mapTo(viewport, button.rect().topLeft())
                return viewport.rect().contains(button.rect().translated(top_left))

            self.assertTrue(_wait_until(action_visible))
            self.assertEqual(page.horizontalScrollBar().value(), 0)
            target = viewport.childAt(button.mapTo(viewport, button.rect().center()))
            self.assertTrue(target == button or button.isAncestorOf(target))
            QTest.mouseClick(button, Qt.MouseButton.LeftButton)
            self.assertFalse(composer.isGenerating())
        finally:
            page.close()
            page.deleteLater()

    def test_sample_card_source_transition_settles_scroll_layout(self):
        page = build_component_page(ENTRY_BY_ROUTE_ID["button"], lambda _route: None)
        page.resize(420, 320)
        first, second = page._gallery_sample_cards[:2]
        spacing = first.parentWidget().layout().spacing()
        try:
            page.show()
            QApplication.processEvents()
            collapsed_height = first.height()
            collapsed_second_top = second.y()
            code = first._gallery_source_expander
            code.setExpandedAnimated(True, False)
            self.assertGreater(first.height(), collapsed_height)
            self.assertGreaterEqual(second.y(), first.geometry().bottom() + 1 + spacing)
            self.assertGreaterEqual(page._gallery_content.height(), page._gallery_content.layout().minimumSize().height())

            code.setExpandedAnimated(False, False)
            self.assertEqual(first.height(), collapsed_height)
            self.assertEqual(second.y(), collapsed_second_top)
            self.assertGreaterEqual(second.y(), first.geometry().bottom() + 1 + spacing)
        finally:
            page.close()
            page.deleteLater()
            QApplication.processEvents()

    def test_sample_card_and_code_block_match_native_shell_behavior(self):
        window = GalleryWindow()
        window.show()
        window.navigate("button", animated=False)
        QApplication.processEvents()
        try:
            _index, page = window._pages["button"]
            card = page._gallery_sample_cards[0]
            margins = card.layout().contentsMargins()
            self.assertEqual(
                (margins.left(), margins.top(), margins.right(), margins.bottom()),
                (20, 18, 20, 18),
            )
            self.assertEqual(card.layout().spacing(), 12)
            self.assertEqual(
                card.sizePolicy().horizontalPolicy(),
                QSizePolicy.Policy.Preferred,
            )
            self.assertGreaterEqual(card.minimumSizeHint().width(), 280)

            preview = card._gallery_preview_surface
            preview_margins = preview.layout().contentsMargins()
            self.assertEqual(
                (
                    preview_margins.left(),
                    preview_margins.top(),
                    preview_margins.right(),
                    preview_margins.bottom(),
                ),
                (20, 20, 20, 20),
            )
            self.assertEqual(preview.layout().spacing(), 16)

            card._update_anchored_layout()
            QApplication.processEvents()
            anchored_widgets = tuple(
                widget
                for widget in (
                    card._gallery_title,
                    card._gallery_description,
                    card._gallery_preview_surface,
                    card._gallery_source_expander,
                )
                if widget is not None
            )
            self.assertEqual(
                [
                    current.y() - (previous.y() + previous.height())
                    for previous, current in zip(
                        anchored_widgets, anchored_widgets[1:]
                    )
                ],
                [12] * (len(anchored_widgets) - 1),
            )

            code = card._gallery_source_expander
            self.assertTrue(code.isAnimationEnabled())
            self.assertEqual(code.headerText(), "Source code")
            self.assertIsNotNone(code.findChild(QWidget, "galleryCodeBlockHeader"))
            self.assertIsNotNone(code.findChild(QWidget, "galleryCodeBlockContent"))
            code_label = code.findChild(fluentqt.Label, "galleryCodeBlockText")
            self.assertIsNotNone(code_label)
            self.assertEqual(code_label.text(), "")
            self.assertTrue(code_label.wordWrap())
            self.assertIsInstance(code, fluentqt.CodeBlock)
            # Retain the viewport wrapper while inspecting its native child.
            code_viewport = code_label.parentWidget()
            self.assertEqual(code_viewport.objectName(), "fluentCodeViewport")
            source = card._gallery_result.source
            self.assertNotIn("for text, style in", source)
            self.assertRegex(
                source,
                r"accent = fluentqt\.Button\(['\"]Accent['\"]\)",
            )
            self.assertLessEqual(
                max(len(line) for line in source.splitlines()),
                88,
            )
            collapsed_height = card.height()
            code.setExpandedAnimated(True, False)
            QApplication.processEvents()
            card._update_anchored_layout()
            self.assertGreater(card.height(), collapsed_height)
            self.assertIn('<span style="color:', code_label.text())
            self.assertNotIn("<pre", code_label.text())
            expected_function = (
                "#DCDCAA"
                if fluentqt.theme_uses_dark_appearance(
                    fluentqt.current_theme()
                )
                else "#795E26"
            )
            self.assertIn(expected_function, code_label.text())

            theme_button = page._gallery_theme_button
            initial_theme = page._gallery_sample_theme
            self.assertEqual(
                theme_button.property("gallerySampleTheme"),
                {
                    fluentqt.Theme.Light: "Light",
                    fluentqt.Theme.Dark: "Dark",
                    fluentqt.Theme.HighContrast: "High contrast",
                }[initial_theme],
            )
            theme_button.click()
            QApplication.processEvents()
            self.assertNotEqual(page._gallery_sample_theme, initial_theme)
            self.assertEqual(
                preview.property("fluentThemeOverride"),
                int(page._gallery_sample_theme),
            )
            self.assertIn("Preview theme:", theme_button.accessibleName())
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_public_code_block_sample_wrap_control(self):
        result = build_sample("code-block", "code-block-scrolling")
        try:
            code = result.widget.findChild(fluentqt.CodeBlock, "sampleCodeBlock")
            wrap = result.widget.findChild(fluentqt.ToggleSwitch, "codeBlockWrap")
            self.assertIsNotNone(code)
            self.assertIsNotNone(wrap)
            self.assertEqual(code.maxVisibleLines(), 6)
            self.assertEqual(code.language(), "python")
            self.assertTrue(code.isWordWrapEnabled())
            source = code.code()
            wrap.setIsOn(False)
            self.assertFalse(code.isWordWrapEnabled())
            self.assertEqual(code.code(), source)
            wrap.setIsOn(True)
            self.assertTrue(code.isWordWrapEnabled())
        finally:
            result.widget.close()
            result.widget.deleteLater()
            QApplication.processEvents()

    def test_public_code_block_diff_sample(self):
        result = build_sample("code-block", "code-block-diff")
        try:
            code = result.widget
            self.assertIsInstance(code, fluentqt.CodeBlock)
            self.assertEqual(code.language(), "diff")
            self.assertIn("@@ -1,2 +1,2 @@\n [network]\n-timeout = 30\n+timeout = 60", code.code())
            self.assertIn('setLanguage("diff")', result.source)
            for line in code.code().splitlines():
                self.assertIn(line, result.source)
        finally:
            result.widget.close()
            result.widget.deleteLater()
            QApplication.processEvents()

    def test_code_block_wraps_long_python_at_narrow_width(self):
        block = GalleryCodeBlock(
            "result = fluentqt.Button.ButtonStyle.Accent "
            "+ fluentqt.Button.ButtonLayout.IconBefore"
        )
        block.resize(300, block.height())
        block.setExpandedAnimated(True, False)
        block.show()
        QApplication.processEvents()
        try:
            label = block.findChild(
                fluentqt.Label,
                "galleryCodeBlockText",
            )
            content = block.findChild(
                QWidget,
                "galleryCodeBlockContentInner",
            )
            self.assertIsNotNone(label)
            self.assertIsNotNone(content)
            self.assertTrue(label.hasHeightForWidth())
            self.assertGreater(
                label.heightForWidth(170),
                label.heightForWidth(700),
            )
            self.assertIn("&#8203;", label.text())
            self.assertNotIn("fluentqt.&#8203;", label.text())
            self.assertLessEqual(label.width(), content.width())
            self.assertLessEqual(content.width(), block.width())
        finally:
            block.close()
            block.deleteLater()
            QApplication.processEvents()

    def test_code_block_companion_tabs_preserve_host_and_copy_selected_file(self):
        host = {"name": "app.py", "language": "python", "code": "app.show()", "usage_snippet": "show()"}
        style = {"name": "page.css", "language": "css", "code": ".title { color: red; }"}
        script = {"name": "page.js", "language": "js", "code": "const count = 2;"}
        for companion, title in ((style, "CSS"), (script, "JavaScript")):
            with self.subTest(language=title):
                block = GalleryCodeBlock(host["usage_snippet"], source_files=[host, companion])
                self.addCleanup(block.deleteLater)
                self.assertIsNone(block._file_selector)
                tabs = block._source_selector
                self.assertEqual(tabs.itemCount(), 3)
                self.assertEqual(tabs.itemAt(2).text, title)
                tabs.setSelectedIndex(2)
                self.assertEqual(block._language.text(), "Python")
                self.assertEqual(block.language(), companion["language"])
                block.copy()
                self.assertEqual(QApplication.clipboard().text(), companion["code"])
                tabs.setSelectedIndex(1)
                self.assertEqual(block.code(), host["code"])
                self.assertEqual(block.language(), "python")
        for files in ([host, style, script], [host, dict(style, usage_snippet=".title")]):
            block = GalleryCodeBlock(host["usage_snippet"], source_files=files)
            self.addCleanup(block.deleteLater)
            self.assertEqual(block._source_selector.itemCount(), 2)
            self.assertEqual(block._file_selector.count(), len(files))
            block._file_selector.setCurrentIndex(1)
            self.assertEqual(block._language.text(), "CSS")
            self.assertEqual(block.code(), files[1].get("usage_snippet", style["code"]))

    def test_code_block_reuses_native_renderer_and_preserves_terminal_newline(self):
        source = 'button = fluentqt.Button("Continue")\r\n'
        block = GalleryCodeBlock(source)
        self.assertIsInstance(block, fluentqt.CodeBlock)
        try:
            block.resize(760, block.height())
            block.setExpandedAnimated(True, False)
            block.show()
            QApplication.processEvents()
            label = block.findChild(fluentqt.Label, "galleryCodeBlockText")
            self.assertIsNotNone(label)
            self.assertEqual(block.code(), source)
            self.assertEqual(block.language(), "python")
            self.assertEqual(block.maxVisibleLines(), 0)
            block.copy()
            self.assertEqual(QApplication.clipboard().text(), source)
            self.assertGreaterEqual(label.height(), label.heightForWidth(label.width()))
            copy = block.findChild(fluentqt.Button, "galleryCodeBlockCopyButton")
            self.assertEqual(copy.parentWidget().objectName(), "galleryCodeBlockHeader")
        finally:
            block.close()
            block.deleteLater()
            QApplication.processEvents()

    def test_drawer_close_policy_avoids_macos_title_bar(self):
        window = GalleryWindow(startup_visuals=False)
        window.show()
        window.navigate("drawer-view", animated=False)
        QApplication.processEvents()
        drawer = None
        try:
            _index, page = window._pages["drawer-view"]
            card = next(
                card
                for card in page._gallery_sample_cards
                if card.property("gallerySampleId")
                == "drawer-view-close-policy"
            )
            result = card._gallery_result
            drawer = result.widget._fluentqt_gallery_source_namespace[
                "drawer"
            ]
            expected_available_top = (
                TITLE_BAR_HEIGHT
                if sys.platform == "darwin"
                else 0
            )
            self.assertEqual(
                drawer.availableMargins(),
                drawer_title_bar_avoidance_margins(),
            )
            self.assertEqual(
                drawer.availableMargins().top(),
                expected_available_top,
            )
            self.assertIn(
                "drawer_title_bar_avoidance_margins()",
                result.source,
            )
            self.assertNotIn("setAvailableMargins(QMargins())", result.source)

            drawer.setAnimationEnabled(False)
            drawer.open()
            QApplication.processEvents()
            overlay_surface = window.property("fluentOverlaySurfaceRect")
            self.assertIsInstance(overlay_surface, QRect)
            self.assertEqual(
                drawer.geometry().top(),
                overlay_surface.top() + expected_available_top,
            )
            if sys.platform == "darwin":
                self.assertGreater(drawer.geometry().top(), 0)
        finally:
            if drawer is not None:
                drawer.close()
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_coach_mark_sample_reuses_overlay_until_preview_is_destroyed(self):
        for close_before_destroy in (False, True):
            with self.subTest(close_before_destroy=close_before_destroy):
                window = QWidget()
                layout = QVBoxLayout(window)
                result = build_sample(
                    "coach-mark", "coach-mark-targeted-glide", window
                )
                layout.addWidget(result.widget)
                window.resize(800, 500)
                window.show()
                QApplication.processEvents()
                try:
                    bottom = result.widget.findChild(
                        fluentqt.Button, "galleryCoachMarkBottom"
                    )
                    self.assertIsNotNone(bottom)
                    QTest.mouseClick(bottom, Qt.MouseButton.LeftButton)
                    coach = window.findChild(fluentqt.CoachMark)
                    self.assertIsNotNone(coach)
                    self.assertTrue(coach.isOpen())
                    self.assertIs(coach.parentWidget(), window)
                    dismiss = coach.findChild(
                        fluentqt.Button, "galleryCoachMarkDismiss"
                    )
                    self.assertIsNotNone(dismiss)
                    self.assertEqual(dismiss.accessibleName(), "Close")
                    got_it = coach.findChild(
                        fluentqt.Button, "galleryCoachMarkClose"
                    )
                    self.assertIsNotNone(got_it)

                    QTest.mouseClick(got_it, Qt.MouseButton.LeftButton)
                    self.assertFalse(coach.isOpen())
                    self.assertTrue(_wait_until(lambda: not coach.isVisible()))
                    self.assertTrue(shiboken6.isValid(coach))
                    QTest.mouseClick(bottom, Qt.MouseButton.LeftButton)
                    self.assertTrue(coach.isOpen())
                    self.assertEqual(window.findChildren(fluentqt.CoachMark), [coach])

                    if close_before_destroy:
                        QTest.mouseClick(got_it, Qt.MouseButton.LeftButton)
                        self.assertFalse(coach.isOpen())
                        self.assertTrue(_wait_until(lambda: not coach.isVisible()))

                    result.widget.deleteLater()
                    QCoreApplication.sendPostedEvents(None, QEvent.DeferredDelete)
                    QCoreApplication.sendPostedEvents(None, QEvent.DeferredDelete)
                    self.assertFalse(shiboken6.isValid(coach))
                    self.assertEqual(window.findChildren(fluentqt.CoachMark), [])
                finally:
                    window.close()
                    window.deleteLater()
                    QCoreApplication.sendPostedEvents(None, QEvent.DeferredDelete)

    def test_display_unparse_is_stable_across_python_versions(self):
        from fluentqt_gallery.native_samples import _stable_unparse

        expected = (
            "action = lambda: 'lambda :'\n"
            "points = [('中文', x) for x, y in pairs]\n"
            "nested = [x for (x, y), z in triples]"
        )
        node = ast.parse(expected)
        self.assertEqual(_stable_unparse(node), expected)
        legacy = (
            "action = lambda : 'lambda :'\n"
            "points = [('中文', x) for (x, y) in pairs]\n"
            "nested = [x for ((x, y), z) in triples]"
        )
        with patch.object(ast, "unparse", return_value=legacy):
            normalized = _stable_unparse(node)
        self.assertEqual(normalized, expected)
        self.assertEqual(ast.dump(ast.parse(normalized)), ast.dump(node))

    def test_python_snippets_follow_cpp_semantic_wrap_boundaries(self):
        cases = (
            (
                "compound-button",
                "compound-button-content",
                "standard = fluentqt.CompoundButton(\n"
                "    'Install update',\n"
                "    'Download and restart the app'\n"
                ")",
            ),
            (
                "scroll-view",
                "scroll-view-content-zoom",
                "scroll_view.setVerticalScrollBarVisibility(\n"
                "    fluentqt.ScrollView.ScrollBarVisibility.Auto\n"
                ")",
            ),
            (
                "tab-view",
                "tab-view-add-close",
                "tabs.addTab(\n"
                "    fluentqt.TabViewItem(\"Disabled\", "
                "fluentqt.Typography.Icons.Lock, True, False)\n"
                ")",
            ),
            (
                "toast",
                "toast-title-placement",
                "bottom_start.clicked.connect(\n"
                "    lambda: present(bottom_start, "
                "fluentqt.Toast.Placement.BottomStart)\n"
                ")",
            ),
        )
        for route_id, sample_id, expected in cases:
            with self.subTest(route=route_id, sample=sample_id):
                result = build_sample(route_id, sample_id)
                try:
                    self.assertIn(expected, result.source)
                    self.assertLessEqual(
                        max(map(len, result.source.splitlines()), default=0),
                        _DISPLAY_HARD_LINE_LENGTH,
                    )
                finally:
                    result.widget.close()
                    result.widget.deleteLater()

        command_bar = build_sample(
            "command-bar", "command-bar-responsive-overflow"
        )
        try:
            self.assertNotIn(
                "bar.addPrimaryAction(add_action)\n\n"
                "bar.addPrimaryAction(edit_action)",
                command_bar.source,
            )
        finally:
            command_bar.widget.close()
            command_bar.widget.deleteLater()
            QApplication.processEvents()

    def test_macos_dock_icon_matches_native_gallery_visual_padding(self):
        source = QPixmap(1024, 1024)
        source.fill(QColor("#0078D4"))
        padded = _macos_dock_icon_pixmap(source)
        self.assertEqual(padded.size(), QSize(1024, 1024))
        image = padded.toImage()
        self.assertEqual(image.pixelColor(60, 512).alpha(), 0)
        self.assertGreater(image.pixelColor(61, 512).alpha(), 0)
        self.assertGreater(image.pixelColor(961, 512).alpha(), 0)
        self.assertEqual(image.pixelColor(962, 512).alpha(), 0)

        icon = app_icon()
        self.assertFalse(icon.isNull())
        for size in (256, 512, 1024):
            with self.subTest(size=size):
                self.assertEqual(icon.actualSize(QSize(size, size)), QSize(size, size))

    def test_content_labels_match_native_tracked_style_sheet_contract(self):
        window = GalleryWindow(startup_visuals=False)
        window.show()
        window.navigate("button", animated=False)
        _qwait(50)
        try:
            _index, page = window._pages["button"]
            colors = gallery_colors()
            expected_primary = css_color(colors.text_primary)
            expected_secondary = css_color(colors.text_secondary)

            title = page.findChild(fluentqt.Label, "galleryContentTitle")
            section = page.findChild(
                fluentqt.Label, "galleryContentSectionHeader"
            )
            body = page.findChild(fluentqt.Label, "galleryContentBody")
            self.assertIsNotNone(title)
            self.assertIsNotNone(section)
            self.assertIsNotNone(body)
            self.assertIn(expected_primary, title.styleSheet())
            self.assertIn(expected_primary, section.styleSheet())
            self.assertIn(expected_secondary, body.styleSheet())
            self.assertEqual(
                title.textColorRole(),
                fluentqt.Label.TextColorRole.Primary,
            )
            self.assertEqual(
                section.textColorRole(),
                fluentqt.Label.TextColorRole.Primary,
            )
            self.assertEqual(
                body.textColorRole(),
                fluentqt.Label.TextColorRole.Secondary,
            )

            page.onThemeUpdated()
            self.assertIn(expected_secondary, body.styleSheet())

            window.navigate("basic-input", animated=False)
            _qwait(50)
            _index, category_page = window._pages["basic-input"]
            subtitle = category_page.findChild(
                fluentqt.Label, "galleryContentSubtitle"
            )
            self.assertIsNotNone(subtitle)
            self.assertIn(expected_secondary, subtitle.styleSheet())
            self.assertEqual(
                subtitle.textColorRole(),
                fluentqt.Label.TextColorRole.Secondary,
            )
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_home_section_headers_follow_light_dark_and_high_contrast(self):
        window = GalleryWindow(startup_visuals=False)
        original_mode = int(window._settings.theme_mode)
        window.show()
        QApplication.processEvents()
        try:
            window._set_theme_mode(1)
            QApplication.processEvents()
            headers = (
                window.findChild(
                    fluentqt.Label, "galleryHomeFeaturedHeader"
                ),
                window.findChild(
                    fluentqt.Label, "galleryHomeCategoriesHeader"
                ),
            )
            self.assertTrue(all(header is not None for header in headers))
            light_color = css_color(gallery_colors().text_primary)
            for header in headers:
                self.assertEqual(
                    header.textColorRole(),
                    fluentqt.Label.TextColorRole.Primary,
                )
                self.assertIn(light_color, header.styleSheet())

            window._set_theme_mode(2)
            QApplication.processEvents()
            dark_color = css_color(gallery_colors().text_primary)
            self.assertNotEqual(light_color, dark_color)
            for header in headers:
                self.assertIn(dark_color, header.styleSheet())
                self.assertNotIn(light_color, header.styleSheet())

            window._set_theme_mode(3)
            QApplication.processEvents()
            self.assertEqual(
                fluentqt.current_theme(),
                fluentqt.Theme.HighContrast,
            )
            self.assertEqual(
                QColor(_theme_tokens()["bgCanvas"]),
                QColor("#000000"),
            )
            self.assertEqual(
                QColor(_theme_tokens()["strokeFocusOuter"]),
                QColor("#1aebff"),
            )
        finally:
            window._set_theme_mode(original_mode)
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_cached_scroll_demo_suspends_until_its_page_returns(self):
        window = GalleryWindow(startup_visuals=False)
        window.show()
        try:
            window.navigate("scroll-view", animated=False)
            QApplication.processEvents()
            page = window._pages["scroll-view"][1]
            card = next(
                card for card in page._gallery_sample_cards
                if card.property("gallerySampleId") == "scroll-view-constant-velocity"
            )
            root = card._gallery_preview_widget
            view = root.findChild(fluentqt.ScrollView)
            timer = next(
                t for t in view.findChildren(QTimer)
                if t.property("velocity") is not None
            )
            buttons = {b.text(): b for b in root.findChildren(fluentqt.Button)}
            buttons["Down"].click()
            self.assertTrue(_wait_until(lambda: view.verticalOffset() > 0))
            window.navigate("home", animated=False)
            self.assertFalse(timer.isActive())
            offset = view.verticalOffset()
            _qwait(110)
            self.assertEqual(view.verticalOffset(), offset)
            window.navigate("scroll-view", animated=False)
            self.assertIs(window._pages["scroll-view"][1], page)
            self.assertTrue(timer.isActive())
            self.assertTrue(_wait_until(lambda: view.verticalOffset() > offset))
            buttons["Stop"].click()
            window.navigate("home", animated=False)
            window.navigate("scroll-view", animated=False)
            self.assertFalse(timer.isActive())
        finally:
            window.close()
            window.deleteLater()

    def test_cached_component_theme_sync_runs_only_when_the_page_returns(self):
        window = GalleryWindow(startup_visuals=False)
        original_mode = int(window._settings.theme_mode)
        window.show()
        try:
            window.navigate("button", animated=False)
            page = window._pages["button"][1]
            page._gallery_theme_button.click()
            override = page._gallery_sample_theme
            window.navigate("home", animated=False)
            with patch.object(
                gallery_window_module, "_sync_component_sample_theme",
                wraps=gallery_window_module._sync_component_sample_theme,
            ) as sync:
                window._set_theme_mode(1)
                window._set_theme_mode(2)
                sync.assert_not_called()
                window.navigate("button", animated=False)
                sync.assert_called_once_with(page)
                self.assertEqual(page._gallery_sample_theme, override)
                self.assertTrue(page._gallery_sample_theme_explicit)
                for card in page._gallery_sample_cards:
                    self.assertEqual(
                        card._gallery_preview_surface.property("fluentThemeOverride"),
                        int(override),
                    )
        finally:
            window._set_theme_mode(original_mode)
            window.close()
            window.deleteLater()

    def test_global_theme_switch_refreshes_scroll_view_viewport_palette(self):
        window = GalleryWindow(startup_visuals=False)
        original_mode = int(window._settings.theme_mode)
        window.show()
        window.navigate("annotated-scrollbar", animated=False)
        QApplication.processEvents()
        try:
            _index, page = window._pages["annotated-scrollbar"]
            card = next(
                card
                for card in page._gallery_sample_cards
                if card.property("gallerySampleId")
                == "annotated-scrollbar-scrollview"
            )
            scroll = card._gallery_preview_widget.findChild(
                fluentqt.ScrollView
            )
            self.assertIsNotNone(scroll)
            self.assertEqual(
                scroll.contentWidget().width(),
                scroll.viewport().width(),
            )

            target_mode = (
                1
                if fluentqt.theme_uses_dark_appearance(
                    fluentqt.current_theme()
                )
                else 2
            )
            window._set_theme_mode(target_mode)
            QApplication.processEvents()

            expected = QColor(_theme_tokens()["bgCanvas"])
            palette = scroll.viewport().palette()
            self.assertEqual(
                palette.color(QPalette.ColorRole.Window), expected
            )
            self.assertEqual(
                palette.color(QPalette.ColorRole.Base), expected
            )
        finally:
            window._set_theme_mode(original_mode)
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_component_preview_theme_follows_cpp_override_contract(self):
        original_theme = fluentqt.current_theme()
        window = GalleryWindow()
        window.show()
        window.navigate("button", animated=False)
        QApplication.processEvents()
        try:
            _index, page = window._pages["button"]
            self.assertFalse(page._gallery_sample_theme_explicit)
            target = (
                fluentqt.Theme.Light
                if fluentqt.theme_uses_dark_appearance(
                    fluentqt.current_theme()
                )
                else fluentqt.Theme.Dark
            )
            window._set_theme_mode(2 if target == fluentqt.Theme.Dark else 1)
            QApplication.processEvents()
            self.assertFalse(page._gallery_sample_theme_explicit)
            self.assertEqual(page._gallery_sample_theme, target)
            self.assertEqual(
                page._gallery_theme_button.property("gallerySampleTheme"),
                "Dark" if target == fluentqt.Theme.Dark else "Light",
            )

            page._gallery_theme_button.click()
            QApplication.processEvents()
            explicit_theme = page._gallery_sample_theme
            self.assertTrue(page._gallery_sample_theme_explicit)
            window._set_theme_mode(2 if target == fluentqt.Theme.Dark else 1)
            QApplication.processEvents()
            self.assertEqual(page._gallery_sample_theme, explicit_theme)
            for card in page._gallery_sample_cards:
                self.assertEqual(
                    card._gallery_preview_surface.property(
                        "fluentThemeOverride"
                    ),
                    int(explicit_theme),
                )
        finally:
            fluentqt.set_theme(original_theme)
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_component_preview_labels_high_contrast_before_local_toggle(self):
        window = GalleryWindow()
        original_mode = int(window._settings.theme_mode)
        window.show()
        window.navigate("button", animated=False)
        QApplication.processEvents()
        try:
            _index, page = window._pages["button"]
            window._set_theme_mode(3)
            QApplication.processEvents()

            self.assertFalse(page._gallery_sample_theme_explicit)
            self.assertEqual(
                page._gallery_sample_theme,
                fluentqt.Theme.HighContrast,
            )
            self.assertEqual(
                page._gallery_theme_button.property("gallerySampleTheme"),
                "High contrast",
            )

            page._gallery_theme_button.click()
            QApplication.processEvents()
            self.assertTrue(page._gallery_sample_theme_explicit)
            self.assertEqual(page._gallery_sample_theme, fluentqt.Theme.Light)
        finally:
            window._set_theme_mode(original_mode)
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_source_widget_roots_are_constructed_with_preview_parent(self):
        preview = QWidget()
        result = build_sample(
            "tab-view",
            "tab-view-hosted-pages",
            preview,
        )
        try:
            self.assertIs(result.widget.parentWidget(), preview)
            self.assertIn(
                "root = QWidget(globals().get('gallery_parent'))",
                result.preview_source,
            )
            self.assertNotIn("gallery_parent", result.source)
        finally:
            result.widget.close()
            result.widget.deleteLater()
            preview.close()
            preview.deleteLater()

    def test_window_samples_use_compositor_safe_activation(self):
        expected_fragments = {
            "window-content-host": (
                "window.setCustomWindowChromeEnabled(True)",
                "window.setBackdropEffect(fluentqt.BackdropEffect.Mica)",
                "content.setAutoFillBackground(False)",
            ),
            "window-custom-titlebar": (
                "window.setCustomWindowChromeEnabled(True)",
                "window.setBackdropEffect(fluentqt.BackdropEffect.Mica)",
            ),
        }
        for sample_id, fragments in expected_fragments.items():
            with self.subTest(sample=sample_id):
                result = build_sample("window", sample_id)
                try:
                    self.assertIn(
                        "window.requestForegroundActivation()",
                        result.preview_source,
                    )
                    self.assertNotIn(
                        "window.activateWindow()",
                        result.preview_source,
                    )
                    for source in (result.preview_source, result.source):
                        for fragment in fragments:
                            self.assertIn(fragment, source)
                finally:
                    result.widget.close()
                    result.widget.deleteLater()

    def test_value_member_parity_requires_python_operations(self):
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                "stack = []\nstack.pop(0)\nvalue = stack.pop()"
            )),
            {"removeFirst", "takeLast"},
        )
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                'cache = {}\ncache.pop(0)\nstack = []\nstack.pop(1)\n'
                'operation = stack.pop\nnote = "stack.pop() stack.pop(0)"'
            )),
            set(),
        )
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                'labels = fluentqt.inspect_hit_regions(check)["label"]\n'
                'rect = QRect(r["x"], r["y"], r["width"], r["height"])\n'
                'source = QRectF(index.data(Qt.UserRole))\n'
            )),
            {"toArray", "toObject", "toRectF"},
        )
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                'inspect = fluentqt.inspect_hit_regions\nrect = QRect(0, 0, 20, 20)\nsource = QRectF()\n'
            )),
            set(),
        )
        self.assertEqual(
            _python_language_member_equivalents(ast.parse("match = token.casefold() == email.casefold()")),
            {"compare"},
        )
        self.assertEqual(
            _python_language_member_equivalents(ast.parse("operation = token.casefold\nnote = 'compare()'")),
            set(),
        )
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                'self.editors = {}\nself.editors[key] = editor\n'
                'value = editor.text().strip()\n'
            )),
            {"insert", "trimmed"},
        )
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                'self.editors = {}\nvalue = self.editors[key]\n'
                'items = []\nitems[key] = editor\n'
                'operation = value.strip\nvalue = value.strip("x")\n'
                'note = "insert() trimmed() strip()"\n'
            )),
            set(),
        )
        self.assertEqual(
            _python_language_member_equivalents(
                ast.parse("accepted = suffix.lower() in extensions")
            ),
            {"toLower", "contains"},
        )
        self.assertEqual(
            _python_language_member_equivalents(
                ast.parse("rejected = suffix not in extensions")
            ),
            {"contains"},
        )
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                "operation = suffix.lower\n"
                "note = 'toLower() contains() lower() in extensions'\n"
                "for extension in extensions:\n"
                "    pass\n"
            )),
            set(),
        )
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                'self.error = ""\ndark = bool(theme.property("dark"))\n'
            )),
            {"clear", "toBool"},
        )
        self.assertEqual(_python_language_member_equivalents(ast.parse("cents = int(digits)")), {"toLongLong"})
        self.assertEqual(
            _python_language_member_equivalents(ast.parse("bar.segments()[:index + 1]")),
            {"mid"},
        )
        self.assertNotIn("mid", _python_language_member_equivalents(ast.parse(
            'text[:count]\nbar.segments()[index]\nbar.segments()[::2]\nnote = "bar.segments()[:count]"'
        )))
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                'text = path.read_text(encoding="utf-8")\ntext[text.index("<svg"):end].encode("utf-8")'
            )),
            {"readAll", "mid", "toUtf8"},
        )
        self.assertEqual(_python_language_member_equivalents(ast.parse(
            'path.read_text\ntext[other.index("<svg"):end].encode("ascii")'
        )), set())
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                'saved = text.split("Next:")[0]\n'
                'markdown = name.endswith(".md")\nbody = "notes" * 40\n'
            )),
            {"section", "first", "endsWith", "repeated"},
        )
        self.assertEqual(
            _python_language_member_equivalents(ast.parse(
                'parts = text.split("Next:")\noperation = name.endswith\n'
                'count = 3 * 40\nnote = "section endsWith repeated"\n'
            )),
            set(),
        )

    def test_preview_source_executes_and_displayed_source_stays_concise(self):
        app = QApplication.instance()
        self.assertIsNotNone(app)
        for entry in ENTRIES:
            if entry.route_id == "web-view":
                # One portable C++ header implements all three cards. Check its API against the
                # union of the three independently runnable Python exports, not unrelated code
                # in each export. The interaction test above verifies the individual cards.
                from fluentqt_gallery.native_source_files import source_files_for_sample
                web_hosts = {}
                for card in entry.samples:
                    example = build_sample(entry.route_id, card.id)
                    try:
                        web_hosts[card.id] = source_files_for_sample(card.id, example)[0]["code"]
                    finally:
                        example.widget.deleteLater()
            for sample in entry.samples:
                with self.subTest(route=entry.route_id, sample=sample.id):
                    # Bridge host code and its QML page are separate source files.
                    # Compare the host API here; the focused bridge gate also
                    # executes the complete file bundle and checks its QML bytes.
                    cpp_source = sample.cpp_snippet
                    cpp_api_source = cpp_source
                    if entry.route_id == "web-view":
                        # Compare the same portable build C++ uses in WASM. The other branch uses
                        # a desktop system web engine and is covered by the native bridge tests.
                        cpp_api_source = re.sub(
                            r"^#(ifdef|ifndef) FLUENT_QT_HAS_WEB_BRIDGE\n(.*?)(?:^#else\n(.*?))?^#endif",
                            lambda m: (m[3] or "") if m[1] == "ifdef" else m[2],
                            cpp_source, flags=re.MULTILINE | re.DOTALL,
                        )
                        self.assertIn("new QTextBrowser(", cpp_api_source)
                        self.assertNotIn("new webbridge::WebSession(", cpp_api_source)
                        # Keep raw HTML as one literal so attribute quotes stay inside the document.
                        cpp_api_source = re.sub(
                            r'R"html\((.*?)\)html"', lambda m: json.dumps(m[1]),
                            cpp_api_source, flags=re.DOTALL,
                        )
                    if entry.route_id == "code-block":
                        # Code shown inside the block is data, not an executed
                        # API call. Compare the outer CodeBlock setup only.
                        cpp_api_source = re.sub(r'"(?:\\.|[^"\\])*"', '""', cpp_api_source)
                    if sample.id == "command-palette-shared-actions":
                        # Compare the workspace below the icon painter helper.
                        # The copyable Python bundle renders icons with public FontIcon.
                        cpp_api_source = cpp_source.split("auto* layout =", 1)[1]
                    if entry.route_id == "qml-view":
                        cpp_api_source = cpp_source.split("QWidget* makePanel(", 1)[1]
                        cpp_api_source = cpp_api_source.split("\nint main(", 1)[0]
                        # source.resolved(QUrl("Missing.qml")) and Python's
                        # qml_source("Missing") both select the sibling file.
                        # The bridge source gate executes both error paths.
                        cpp_api_source = cpp_api_source.replace(
                            'source.resolved(QUrl("Missing.qml"))', 'qml_source("Missing")'
                        )
                    result = None
                    namespace: dict[str, object] = {
                        "__name__": "fluentqt_gallery_snippet"
                    }
                    try:
                        result = build_sample(entry.route_id, sample.id)
                        self.assertEqual(result.route_id, entry.route_id)
                        self.assertEqual(result.sample_id, sample.id)
                        self.assertEqual(result.parity_level, entry.parity_level)
                        self.assertIn(entry.preview_type, result.covered_types)
                        self.assertTrue(result.source.strip())
                        self.assertTrue(result.preview_source.strip())
                        self.assertLessEqual(len(result.source.splitlines()), 80)
                        displayed_tree = ast.parse(result.source)
                        cpp_has_layout = bool(
                            re.search(
                                r"\bQ(?:Form|Grid|HBox|Stacked|VBox)Layout\b",
                                cpp_source,
                            )
                        )
                        cpp_has_widget = bool(
                            re.search(r"\bQWidget\b", cpp_source)
                        )
                        leaked_preview_scaffolding: set[str] = set()
                        for call in (
                            node
                            for node in ast.walk(displayed_tree)
                            if isinstance(node, ast.Call)
                        ):
                            if isinstance(call.func, ast.Attribute):
                                call_name = call.func.attr
                            elif isinstance(call.func, ast.Name):
                                call_name = call.func.id
                            else:
                                continue
                            if (
                                call_name in DISPLAY_PREVIEW_LAYOUT_METHODS
                                and not re.search(
                                    r"(?:->|\.){0}\s*\(".format(
                                        re.escape(call_name)
                                    ),
                                    cpp_source,
                                )
                            ):
                                leaked_preview_scaffolding.add(call_name)
                            elif (
                                call_name in DISPLAY_PREVIEW_LAYOUT_TYPES
                                and not cpp_has_layout
                            ):
                                leaked_preview_scaffolding.add(call_name)
                            elif call_name == "QWidget" and not cpp_has_widget:
                                leaked_preview_scaffolding.add(call_name)
                        self.assertEqual(
                            leaked_preview_scaffolding,
                            set(),
                            "{0}/{1} exposes Gallery preview layout that the "
                            "canonical C++ teaching snippet omits".format(
                                entry.route_id,
                                sample.id,
                            ),
                        )
                        allowed_helpers = SELF_CONTAINED_DISPLAY_HELPERS.get(
                            (entry.route_id, sample.id), frozenset()
                        )
                        displayed_helpers = {
                            node.name
                            for node in displayed_tree.body
                            if isinstance(node, ast.FunctionDef)
                            and node.name in allowed_helpers
                        }
                        self.assertEqual(
                            displayed_helpers,
                            set(allowed_helpers),
                            "{0}/{1} lost its self-contained rendering helper"
                            .format(entry.route_id, sample.id),
                        )
                        top_level_loops = [
                            node
                            for node in displayed_tree.body
                            if isinstance(node, (ast.For, ast.AsyncFor))
                        ]
                        if not re.search(r"\bfor\s*\(", cpp_source):
                            self.assertEqual(
                                top_level_loops,
                                [],
                                "{0}/{1} hides fixed component construction "
                                "behind a Python loop although the canonical "
                                "C++ example is explicit".format(
                                    entry.route_id,
                                    sample.id,
                                ),
                            )
                            for loop in (
                                node
                                for node in ast.walk(displayed_tree)
                                if isinstance(node, (ast.For, ast.AsyncFor))
                            ):
                                fluent_constructors = [
                                    call
                                    for call in ast.walk(loop)
                                    if isinstance(call, ast.Call)
                                    and isinstance(call.func, ast.Attribute)
                                    and isinstance(call.func.value, ast.Name)
                                    and call.func.value.id == "fluentqt"
                                    and call.func.attr[:1].isupper()
                                ]
                                self.assertEqual(
                                    fluent_constructors,
                                    [],
                                    "{0}/{1} constructs fixed FluentQt "
                                    "controls inside a hidden loop".format(
                                        entry.route_id,
                                        sample.id,
                                    ),
                                )
                        displayed_imports = [
                            node
                            for node in displayed_tree.body
                            if isinstance(node, (ast.Import, ast.ImportFrom))
                        ]
                        if displayed_imports:
                            self.assertIs(
                                displayed_tree.body[0],
                                displayed_imports[0],
                                "{0}/{1} must start with its required "
                                "PySide6 imports".format(
                                    entry.route_id, sample.id
                                ),
                            )
                        loaded_names = {
                            node.id
                            for node in ast.walk(displayed_tree)
                            if isinstance(node, ast.Name)
                            and isinstance(node.ctx, ast.Load)
                        }
                        for imported in displayed_imports:
                            for alias in imported.names:
                                self.assertNotEqual(
                                    alias.name,
                                    "fluentqt",
                                    "{0}/{1} repeats the page-level "
                                    "import fluentqt declaration".format(
                                        entry.route_id, sample.id
                                    ),
                                )
                                if alias.name == "*":
                                    continue
                                local_name = alias.asname or (
                                    alias.name
                                    if isinstance(imported, ast.ImportFrom)
                                    else alias.name.split(".", 1)[0]
                                )
                                self.assertIn(
                                    local_name,
                                    loaded_names,
                                    "{0}/{1} keeps unused import {2}".format(
                                        entry.route_id,
                                        sample.id,
                                        local_name,
                                    ),
                                )
                        cpp_wrapped_calls = _cpp_wrapped_call_names(
                            cpp_source
                        )
                        for statement in ast.walk(displayed_tree):
                            if not isinstance(
                                statement,
                                (ast.AnnAssign, ast.Assign, ast.Expr, ast.Return),
                            ):
                                continue
                            if statement.end_lineno is None or (
                                statement.lineno == statement.end_lineno
                            ):
                                continue
                            if isinstance(statement, ast.Expr):
                                value = statement.value
                            elif isinstance(
                                statement, (ast.Assign, ast.AnnAssign)
                            ):
                                value = statement.value
                            else:
                                value = statement.value
                            if not isinstance(value, ast.Call):
                                continue
                            rendered = ast.unparse(statement)
                            if isinstance(value.func, ast.Attribute):
                                call_name = value.func.attr
                            elif isinstance(value.func, ast.Name):
                                call_name = value.func.id
                            else:
                                call_name = ""
                            rendered_length = (
                                statement.col_offset + len(rendered)
                            )
                            aligns_with_cpp = (
                                call_name in cpp_wrapped_calls
                                and rendered_length
                                >= _CPP_ALIGNMENT_MIN_CALL_LENGTH
                            )
                            self.assertTrue(
                                "\n" in rendered
                                or rendered_length
                                > _DISPLAY_PREFERRED_LINE_LENGTH
                                or aligns_with_cpp,
                                "{0}/{1} needlessly wraps a short call: {2}"
                                .format(
                                    entry.route_id,
                                    sample.id,
                                    rendered,
                                ),
                            )
                        displayed_width = max(
                            map(len, result.source.splitlines()),
                            default=0,
                        )
                        self.assertLessEqual(
                            displayed_width,
                            _DISPLAY_HARD_LINE_LENGTH,
                            "{0}/{1} displayed Python contains an "
                            "overlong line".format(
                                entry.route_id,
                                sample.id,
                            ),
                        )
                        for line in result.source.splitlines():
                            if len(line) <= _DISPLAY_PREFERRED_LINE_LENGTH:
                                continue
                            expression = line.strip().removesuffix(",")
                            try:
                                parsed_expression = ast.parse(
                                    expression,
                                    mode="eval",
                                ).body
                            except SyntaxError:
                                self.fail(
                                    "{0}/{1} exceeds the preferred line "
                                    "length at a breakable boundary: {2}"
                                    .format(
                                        entry.route_id,
                                        sample.id,
                                        line,
                                    )
                                )
                            self.assertIsInstance(
                                parsed_expression,
                                (ast.Constant, ast.JoinedStr),
                                "{0}/{1} uses the hard line ceiling for a "
                                "breakable expression: {2}".format(
                                    entry.route_id,
                                    sample.id,
                                    line,
                                ),
                            )
                        self.assertIsNone(
                            re.search(
                                r"['\"](?:\\u[eEfF][0-9A-Fa-f]{3}|"
                                "[\uE000-\uF8FF])['\"]",
                                result.source,
                            ),
                            "{0}/{1} exposes a private-use icon codepoint "
                            "instead of a semantic Fluent icon constant"
                            .format(entry.route_id, sample.id),
                        )
                        self.assertIsNone(
                            SEMANTIC_ICON_CATALOG_PATTERN.search(result.source),
                            "{0}/{1} uses a raw catalog name that has a public "
                            "semantic Fluent icon constant".format(
                                entry.route_id, sample.id
                            ),
                        )
                        # Compare the code available under Full example when the card has one.
                        from fluentqt_gallery.native_source_files import source_files_for_sample
                        files = source_files_for_sample(sample.id, result)
                        if files:
                            contract_source = files[0]["code"]
                            if entry.route_id == "web-view":
                                self.assertEqual(contract_source, web_hosts[sample.id])
                                contract_source = "\n".join(web_hosts.values())
                        elif entry.category_id in {"spatial", "qml-bridge"} or sample.id == "chart-view-linked-analysis":
                            contract_source = result.preview_source
                        else:
                            contract_source = result.source
                        if entry.route_id == "qml-view":
                            from fluentqt.qmlbridge import QmlView
                            from fluentqt_gallery.native_samples_qmlbridge import (
                                example_source_files, full_example_source,
                            )
                            contract_source = full_example_source(sample.id)
                        contract_tree = ast.parse(contract_source)
                        if entry.route_id == "qml-view":
                            files = example_source_files(sample.id)
                            host = next(file for file in files if file["name"] == "main.py")
                            qml = next(file for file in files if file["language"] == "qml")
                            self.assertEqual(host["code"], contract_source)
                            self.assertNotIn("import QtQuick", host["code"])
                            self.assertNotIn("_QML", host["code"])
                            self.assertFalse(any(
                                isinstance(node, ast.Call)
                                and isinstance(node.func, ast.Attribute)
                                and node.func.attr == "write_text"
                                for node in ast.walk(contract_tree)
                            ), "The Python host must load its separate QML page")
                            views = result.widget.findChildren(QmlView)
                            if isinstance(result.widget, QmlView):
                                views.insert(0, result.widget)
                            self.assertEqual(len(views), 1)
                            loaded_file = Path(views[0].source().toLocalFile())
                            self.assertEqual(
                                qml["code"].encode("utf-8"), loaded_file.read_bytes(),
                                "The copyable QML must be the asset used by this preview",
                            )
                        expected_design_tokens = {
                            "fluentqt.Typography.Icons.{0}".format(name)
                            for name in re.findall(
                                r"Typography::Icons::([A-Za-z0-9_]+)\b(?!\s*\()",
                                cpp_source,
                            )
                        }
                        expected_design_tokens.update(
                            "fluentqt.Typography.IconSize.{0}".format(name)
                            for name in re.findall(
                                r"Typography::IconSize::([A-Za-z0-9_]+)",
                                cpp_source,
                            )
                        )
                        expected_design_tokens.update(
                            "fluentqt.FontRole.{0}".format(name)
                            for name in re.findall(
                                r"Typography::FontRole::([A-Za-z0-9_]+)",
                                cpp_source,
                            )
                        )
                        expected_design_tokens.update(
                            "fluentqt.Spacing.{0}".format(
                                name.replace("::", ".")
                            )
                            for name in re.findall(
                                r"Spacing::((?:[A-Za-z0-9_]+::)*"
                                r"[A-Za-z0-9_]+)",
                                cpp_source,
                            )
                        )
                        expected_design_tokens.update(
                            "fluentqt.CornerRadius.{0}".format(
                                "None_" if name == "None" else name
                            )
                            for name in re.findall(
                                r"CornerRadius::([A-Za-z0-9_]+)",
                                cpp_source,
                            )
                        )
                        for design_token in expected_design_tokens:
                            self.assertIn(
                                design_token,
                                contract_source,
                                "{0}/{1} replaces canonical C++ design "
                                "token {2} with a hard-coded value or a "
                                "different alias".format(
                                    entry.route_id,
                                    sample.id,
                                    design_token,
                                ),
                            )
                        for cxx_token in (
                            "#include",
                            "QStringLiteral",
                            "fluent::",
                        ):
                            self.assertNotIn(cxx_token, result.source)
                        gallery_imports = tuple(
                            line
                            for line in result.source.splitlines()
                            if line.startswith("from fluentqt_gallery")
                        )
                        self.assertEqual(
                            gallery_imports,
                            (
                                "from fluentqt_gallery.metrics import "
                                "drawer_title_bar_avoidance_margins",
                            )
                            if (
                                entry.route_id,
                                sample.id,
                            )
                            == (
                                "drawer-view",
                                "drawer-view-close-policy",
                            )
                            else (),
                        )
                        self.assertNotIn("gallery_parent", result.source)
                        self.assertTrue(
                            result.source_driven,
                            "{0}/{1} preview was not built from its exact "
                            "preview source".format(entry.route_id, sample.id),
                        )
                        preview_namespace = getattr(
                            result.widget,
                            "_fluentqt_gallery_source_namespace",
                            None,
                        )
                        self.assertIsInstance(preview_namespace, dict)
                        self.assertTrue(
                            any(
                                value is result.widget
                                for value in preview_namespace.values()
                            )
                        )
                        compile(
                            result.source,
                            "<fluentqt-gallery-display-{0}-{1}>".format(
                                entry.route_id, sample.id
                            ),
                            "exec",
                        )
                        cpp_methods = set(
                            re.findall(
                                r"(?:->|\.)([A-Za-z_][A-Za-z0-9_]*)\s*\(",
                                cpp_api_source,
                            )
                        )
                        python_members = {
                            node.attr
                            for node in ast.walk(contract_tree)
                            if isinstance(node, ast.Attribute)
                        }
                        python_members.update(
                            _python_language_member_equivalents(contract_tree)
                        )
                        if entry.route_id == "web-view" and "partition" in python_members:
                            # str.partition both locates the marker and returns the two slices.
                            python_members.update({"indexOf", "mid"})
                        for member, aliases in (
                            _CPP_DISPLAY_MEMBER_ALIASES.items()
                        ):
                            if any(
                                alias in python_members
                                for alias in aliases
                            ):
                                python_members.add(member)
                        missing_cpp_methods = {
                            member
                            for member in cpp_methods
                            if member not in CPP_PYTHON_MEMBER_EQUIVALENTS
                            and member not in python_members
                            and _snake_case(member) not in python_members
                        }
                        if entry.route_id == "tooltip":
                            missing_cpp_methods.discard("setText")
                            self.assertIn(
                                "fluentqt.ToolTip.attach(",
                                result.source,
                            )
                        if entry.route_id == "web-view":
                            # QObject.property returns None in Python for an invalid QVariant.
                            self.assertIn('value = view.property("counterValue")', web_hosts["web-view-controls"])
                            self.assertIn("if value is None:", web_hosts["web-view-controls"])
                        self.assertEqual(
                            missing_cpp_methods,
                            set(),
                            "{0}/{1} drops canonical C++ member calls: {2}"
                            .format(
                                entry.route_id,
                                sample.id,
                                sorted(missing_cpp_methods),
                            ),
                        )

                        cpp_constructor_types = re.findall(
                            r"\bnew\s+([A-Z][A-Za-z0-9_]*)\b",
                            cpp_api_source,
                        )
                        for type_name in set(cpp_constructor_types):
                            if not hasattr(fluentqt, type_name):
                                continue
                            if (
                                entry.route_id == "tooltip"
                                and type_name == "ToolTip"
                            ):
                                continue
                            cpp_constructor_count = (
                                cpp_constructor_types.count(type_name)
                            )
                            python_constructor_count = sum(
                                isinstance(node, ast.Call)
                                and isinstance(node.func, ast.Attribute)
                                and isinstance(node.func.value, ast.Name)
                                and node.func.value.id == "fluentqt"
                                and node.func.attr == type_name
                                for node in ast.walk(contract_tree)
                            )
                            self.assertGreaterEqual(
                                python_constructor_count,
                                cpp_constructor_count,
                                "{0}/{1} omits {2} construction shown by "
                                "the canonical C++ card".format(
                                    entry.route_id,
                                    sample.id,
                                    type_name,
                                ),
                            )

                        python_text_literals = {
                            node.value
                            for node in ast.walk(contract_tree)
                            if isinstance(node, ast.Constant)
                            and isinstance(node.value, str)
                            and node.value
                        }
                        for raw_literal in re.findall(
                            r'"((?:\\.|[^"\\])*)"',
                            cpp_api_source,
                        ):
                            try:
                                cpp_literal = ast.literal_eval(
                                    '"{0}"'.format(raw_literal)
                                )
                            except (SyntaxError, ValueError):
                                cpp_literal = raw_literal
                            if (
                                not cpp_literal
                                or len(cpp_literal) <= 1
                                or cpp_literal.startswith((":/", "qrc:/"))
                                or cpp_literal.endswith(".h")
                                or "%" in cpp_literal
                            ):
                                continue
                            self.assertTrue(
                                any(
                                    cpp_literal in python_literal
                                    or python_literal in cpp_literal
                                    for python_literal in python_text_literals
                                ),
                                "{0}/{1} omits canonical visible text {2!r}"
                                .format(
                                    entry.route_id,
                                    sample.id,
                                    cpp_literal,
                                ),
                            )

                        for helper_name in FORBIDDEN_DISPLAY_HELPERS:
                            self.assertNotIn(
                                helper_name,
                                result.source,
                                "{0}/{1} exposes private Gallery helper {2}"
                                .format(
                                    entry.route_id,
                                    sample.id,
                                    helper_name,
                                ),
                            )
                        preview_code = compile(
                            result.preview_source,
                            "<fluentqt-gallery-preview-{0}-{1}>".format(
                                entry.route_id, sample.id
                            ),
                            "exec",
                        )
                        exec(preview_code, namespace)
                        source_roots = {
                            id(value): value
                            for value in namespace.values()
                            if (
                                isinstance(value, QWidget)
                                and shiboken6.isValid(value)
                                and value.parent() is None
                                and value.graphicsProxyWidget() is None
                            )
                        }
                        self.assertEqual(
                            len(source_roots),
                            1,
                            "{0}/{1} exact preview source must create one "
                            "root".format(entry.route_id, sample.id),
                        )
                        self.assertEqual(
                            type(next(iter(source_roots.values()))).__name__,
                            type(result.widget).__name__,
                        )
                    finally:
                        source_widgets = _take_top_level_widgets(namespace)
                        result_namespace: dict[str, object] = {}
                        if result is not None:
                            if shiboken6.isValid(result.widget):
                                result_namespace = _detach_sample_namespace(result.widget)
                                result.widget.close()
                                result.widget.deleteLater()
                        source_widget = None
                        for source_widget in source_widgets:
                            if shiboken6.isValid(source_widget):
                                source_widget.close()
                                source_widget.deleteLater()
                        # Keep snippet globals alive until all native callbacks
                        # and theme subscriptions have been disconnected.
                        QCoreApplication.sendPostedEvents(None, QEvent.Type.DeferredDelete)
                        app.processEvents()
                        result = None
                        source_widgets = ()
                        source_widget = None
                        result_namespace.clear()
                        namespace.clear()
                        app.processEvents()
                        self.assertIs(
                            QApplication.instance(),
                            app,
                            "QApplication lifetime changed after {0}/{1}".format(
                                entry.route_id, sample.id
                            ),
                        )

    def test_list_view_display_sources_execute_with_preview_surface_semantics(self):
        for sample_id, row_count, selected_rows in (
            ("list-view-basic", 12, 1),
            ("list-view-multi-select", 9, 2),
        ):
            with self.subTest(sample=sample_id):
                result = build_sample("list-view", sample_id)
                namespace: dict[str, object] = {
                    "__name__": "fluentqt_gallery_display_snippet",
                    "fluentqt": fluentqt,
                }
                source_widgets: tuple[QWidget, ...] = ()
                try:
                    exec(
                        compile(
                            result.source,
                            "<fluentqt-gallery-display-list-view>",
                            "exec",
                        ),
                        namespace,
                    )
                    list_view = namespace.get("list_view")
                    self.assertIsInstance(list_view, fluentqt.ListView)
                    self.assertEqual(list_view.size(), QSize(320, 234))
                    self.assertFalse(list_view.isBackgroundVisible())
                    self.assertFalse(list_view.isBorderVisible())
                    self.assertTrue(
                        list_view.property(
                            "fluentPreserveParentSurface"
                        )
                    )
                    self.assertTrue(
                        list_view.viewport().property(
                            "fluentPreserveParentSurface"
                        )
                    )
                    self.assertEqual(list_view.model().rowCount(), row_count)
                    self.assertEqual(
                        len(list_view.selectionModel().selectedRows()),
                        selected_rows,
                    )
                    decoration = list_view.model().index(0, 0).data(
                        Qt.ItemDataRole.DecorationRole
                    )
                    self.assertIsInstance(decoration, QPixmap)
                    self.assertFalse(decoration.isNull())
                finally:
                    source_widgets = _take_top_level_widgets(namespace)
                    if shiboken6.isValid(result.widget):
                        result.widget.close()
                    for source_widget in source_widgets:
                        if shiboken6.isValid(source_widget):
                            source_widget.close()
                    namespace.clear()
                    QApplication.processEvents()

    def test_window_builds_all_available_routes_and_sample_cards(self):
        window = GalleryWindow()
        window.show()
        QApplication.processEvents()
        try:
            self.assertEqual(window.all_route_ids(), tuple(route.id for route in ROUTES))
            built_sample_count = 0
            for route in ROUTES:
                self.assertIsNone(window.visit_route(route.id), route.id)
                entry = ENTRY_BY_ROUTE_ID.get(route.id)
                if entry is None:
                    continue
                _index, page = window._pages[entry.route_id]
                results = page._gallery_sample_results
                self.assertEqual(
                    tuple(result.sample_id for result in results),
                    tuple(sample.id for sample in entry.samples),
                )
                self.assertTrue(
                    all(result.parity_level == entry.parity_level for result in results)
                )
                self.assertTrue(all(result.source_driven for result in results))
                unsafe_labels = []
                for result in results:
                    labels = list(
                        result.widget.findChildren(fluentqt.Label)
                    )
                    if isinstance(result.widget, fluentqt.Label):
                        labels.insert(0, result.widget)
                    for label in labels:
                        has_own_color = re.search(
                            r"(?:^|[;{\n])\s*color\s*:",
                            label.styleSheet(),
                            flags=re.IGNORECASE,
                        )
                        if (
                            label.textColorRole()
                            == fluentqt.Label.TextColorRole.Default
                            and has_own_color is None
                        ):
                            unsafe_labels.append(label.text())
                self.assertEqual(
                    unsafe_labels,
                    [],
                    "{0} keeps palette-only labels below the styled Gallery "
                    "sample surface".format(entry.route_id),
                )
                built_sample_count += len(results)
            self.assertEqual(built_sample_count, len(SAMPLE_BY_KEY))
            self.assertLess(len(window._pages), len(ROUTES))
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_passive_pages_recycle_without_losing_interactive_or_edited_pages(self):
        window = GalleryWindow(startup_visuals=False)
        window.show()
        try:
            window.navigate("button")
            first = window._pages["button"][1]
            window.navigate("checkbox")
            interacted = window._pages["checkbox"][1]
            QTest.mouseClick(interacted._gallery_theme_button, Qt.LeftButton)
            self.assertTrue(interacted._gallery_sample_theme_explicit)
            window.navigate("line-edit")
            editor = window._pages["line-edit"][1]
            for route in (
                "slider", "rating-control", "toggle-button", "toggle-switch",
                "compound-button", "radio-button", "card", "divider", "expander",
                "progress-ring", "progress-bar", "info-badge",
            ):
                window.navigate(route)
            self.assertFalse(shiboken6.isValid(first))
            self.assertNotIn("button", window._page_visual_generations)
            self.assertEqual(len(window._pages), 15)  # Home, two retained pages and 12 demos.
            window.navigate("checkbox")
            self.assertIs(interacted, window._pages["checkbox"][1])
            self.assertTrue(interacted._gallery_sample_theme_explicit)
            window.navigate("line-edit")
            self.assertIs(editor, window._pages["line-edit"][1])
            window.navigate("button")
            window.navigate_back()
            for index, page in window._pages.values():
                self.assertIs(window._content_host.pageWidget(index), page)
            self.assertIs(window._content_host.pageWidget(window._content_host.currentIndex()), editor)
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_all_built_routes_survive_theme_refresh_cycles(self):
        window = GalleryWindow(startup_visuals=False)
        original_theme = int(window._settings.theme_mode)
        window.show()
        QApplication.processEvents()
        try:
            self.assertEqual(window.visit_all_routes(), [])
            window.navigate("button", record_history=False)
            window.navigate("settings", record_history=False)
            QApplication.processEvents()
            button_generation = window._page_visual_generations["button"]
            window._set_theme_mode(2 if original_theme != 2 else 1)
            self.assertGreater(window._visual_generation, button_generation)
            self.assertEqual(
                window._page_visual_generations["button"],
                button_generation,
                "hidden pages must not be synchronously walked on a style switch",
            )
            window.navigate("button", record_history=False)
            QApplication.processEvents()
            self.assertEqual(
                window._page_visual_generations["button"],
                window._visual_generation,
            )
            window.navigate("settings", record_history=False)
            for theme in (1, 2, 0):
                window._set_theme_mode(theme)
                QApplication.processEvents()

            _index, iconography = window._pages["foundation-iconography"]
            browser = iconography.findChild(
                GalleryIconBrowser, "galleryIconBrowser"
            )
            self.assertIsNotNone(browser)
            self.assertTrue(shiboken6.isValid(browser.grid._hover_tip))
            self.assertFalse(
                hasattr(browser.grid._hover_tip, "onThemeUpdated")
            )
        finally:
            window._set_theme_mode(original_theme)
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_window_shell_matches_native_gallery_geometry(self):
        window = GalleryWindow()
        window.show()
        QApplication.processEvents()
        try:
            launch_effect = window._pages["home"][1]._gallery_hero._particles.effect()
            self.assertIn(launch_effect, (
                ParticleBackdrop.Effect.FlowingRibbons,
                ParticleBackdrop.Effect.FloatingDots,
                ParticleBackdrop.Effect.Starfield,
            ))
            self.assertEqual(window.windowTitle(), "Fluent-Qt Gallery")
            self.assertEqual(window.titleBar().titleBarHeight(), 42)
            self.assertEqual(window._search.objectName(), "GalleryTitleBar.SearchBox")
            self.assertEqual(window._search.height(), 28)
            self.assertEqual(window._search.maximumWidth(), 360)
            self.assertEqual(
                window._search.x(),
                (window.titleBar().width() - window._search.width()) // 2,
            )
            self.assertEqual(
                window._search.placeholderText(),
                "Search components and examples...",
            )
            self.assertEqual(window._navigation_view.expandedPaneWidth(), 260)
            self.assertEqual(window._navigation_view.compactPaneWidth(), 48)
            self.assertEqual(
                window._navigation_view.compactModeThresholdWidth(), 640
            )
            self.assertEqual(
                window._navigation_view.expandedModeThresholdWidth(), 1008
            )
            trees = window.findChildren(fluentqt.TreeView)
            self.assertEqual(len(trees), 2)
            self.assertEqual(
                {tree.objectName() for tree in trees},
                {
                    "galleryMainNavigationTreeView",
                    "galleryFooterNavigationTreeView",
                },
            )
            main_tree = window.findChild(
                fluentqt.TreeView, "galleryMainNavigationTreeView"
            )
            for route, inset in (("foundation-typography", 36.0), ("home", 7.0)):
                window.navigate(route, animated=False)
                self.assertEqual(main_tree.selectionIndicatorInset(), inset)
                # The tree reveals its selected row independently of page transitions.
                self.assertTrue(
                    _wait_until(lambda: main_tree.selectedIndicatorRect().x() == inset),
                    f"{route}: expected x={inset}, got {main_tree.selectedIndicatorRect()}",
                )

            _index, home = window._pages["home"]
            self.assertEqual(home._gallery_hero._particles.effect(), launch_effect)
            home._gallery_hero.refresh_theme()
            self.assertEqual(home._gallery_hero._particles.effect(), launch_effect)
            recreated_hero = GalleryHomeHero(home)
            self.assertEqual(recreated_hero._particles.effect(), launch_effect)
            self.assertEqual(home._gallery_hero.height(), 390)
            self.assertEqual(
                home._gallery_hero._tagline.text(),
                "Interactive documentation for FluentQt: browse components, "
                "run live examples, and inspect focused API usage.",
            )
            self.assertEqual(len(home._gallery_featured_grid.cards), 9)
            self.assertEqual(home._gallery_featured_grid.columns, 3)
            root_categories = sum(not category.plugin for category in CATEGORIES)
            plugin_root = int(any(category.plugin for category in CATEGORIES))
            self.assertEqual(
                len(home._gallery_category_grid.cards), root_categories + plugin_root + 1
            )
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_home_particle_effect_settings_normalize_legacy_enum_names(self):
        self.addCleanup(fluentqt.set_motion_mode, fluentqt.current_motion_mode())
        self.addCleanup(fluentqt.set_theme, fluentqt.current_theme())
        identifiers = ("FlowingRibbons", "FloatingDots", "Starfield")
        cases = tuple(
            (value, identifier)
            for identifier in identifiers
            for value in (
                identifier,
                identifier.encode("ascii"),
                repr(identifier.encode("ascii")),
                f'b"{identifier}"',
            )
        ) + (("retired-effect", ""), (b"\xff", ""), ("", ""))
        with TemporaryDirectory() as temporary_dir:
            path = Path(temporary_dir) / "config.ini"
            with (
                patch.object(
                    gallery_settings_module, "persistence_available", return_value=True
                ),
                patch.object(gallery_settings_module, "config_file_path", return_value=path),
            ):
                persisted = QSettings(str(path), QSettings.IniFormat)
                key = "home/lastParticleEffect"
                for saved, expected in cases:
                    with self.subTest(saved=saved):
                        persisted.setValue(key, saved)
                        persisted.sync()
                        settings = gallery_settings_module.GallerySettings()
                        try:
                            self.assertEqual(settings.last_home_particle_effect, expected)
                            persisted.sync()
                            if expected:
                                self.assertIsInstance(persisted.value(key), str)
                                self.assertEqual(persisted.value(key), expected)
                            # Also normalize direct writes of old enum names.
                            settings.set_last_home_particle_effect("FlowingRibbons")
                            settings.set_last_home_particle_effect("FloatingDots")
                            settings.set_last_home_particle_effect(saved)
                            self.assertEqual(settings.last_home_particle_effect, expected)
                            persisted.sync()
                            self.assertIsInstance(persisted.value(key), str)
                            self.assertEqual(persisted.value(key), expected)
                        finally:
                            settings._system_theme_poll.stop()
                            settings.deleteLater()
                            QApplication.processEvents()
        for invalid in (None, 42, "ParticleBackdrop.Effect.FlowingRibbons"):
            with self.subTest(invalid=invalid):
                self.assertEqual(gallery_settings_module._home_particle_effect_id(invalid), "")

    def test_home_particle_effect_does_not_repeat_across_launches(self):
        probe = r'''
import json
import sys
from pathlib import Path
from unittest.mock import patch
import fluentqt
from fluentqt.particles import ParticleBackdrop
fluentqt.prepare_high_dpi_application()
from PySide6.QtCore import QStandardPaths
from PySide6.QtWidgets import QApplication
QStandardPaths.setTestModeEnabled(True)
app = QApplication([])
fluentqt.initialize_resources()
import fluentqt_gallery.settings as settings_module
import fluentqt_gallery.visual as visual_module
identifiers = ("FlowingRibbons", "FloatingDots", "Starfield")
with (
    patch.object(settings_module, "persistence_available", return_value=True),
    patch.object(settings_module, "config_file_path", return_value=Path(sys.argv[1])),
    patch.object(visual_module, "QRandomGenerator") as random,
):
    random.global_.return_value.bounded.return_value = 0
    settings = settings_module.gallery_settings()
    previous = settings.last_home_particle_effect
    first = visual_module.GalleryHomeHero()
    second = visual_module.GalleryHomeHero()
    enabled = settings.home_particles_enabled
    assert first._particles.effect() == second._particles.effect()
    assert first._particles.isAnimationEnabled() == enabled
    assert first._particles.isHidden() != enabled
    chosen = settings.last_home_particle_effect
    if enabled:
        candidates = tuple(name for name in identifiers if name != previous)
        assert chosen == candidates[0]
        assert first._particles.effect() == getattr(ParticleBackdrop.Effect, chosen)
        random.global_.return_value.bounded.assert_called_once_with(len(candidates))
        settings.set_home_particles_enabled(False)
        assert first._particles.isHidden() and second._particles.isHidden()
        assert not settings_module._config_settings().value("home/particlesEnabled", True, type=bool)
        settings.set_home_particles_enabled(True)
        assert first._particles.effect() == getattr(ParticleBackdrop.Effect, chosen)
        assert settings.last_home_particle_effect == chosen
        random.global_.return_value.bounded.assert_called_once()
    else:
        assert chosen == previous
        random.global_.assert_not_called()
    print(json.dumps({"previous": previous, "chosen": chosen}))
'''
        effects = ("FlowingRibbons", "FloatingDots", "Starfield")
        launches = (
            ("fresh", "", "", True),
            *((name, name, name, True) for name in effects),
            *(("bytes-" + name, name.encode("ascii"), name, True) for name in effects),
            *(("repr-" + name, repr(name.encode("ascii")), name, True) for name in effects),
            ("double-quoted-bytes", 'b"FlowingRibbons"', "FlowingRibbons", True),
            ("unknown", "retired-effect", "", True),
            ("saved-by-previous-process", None, None, True),
            ("disabled-legacy-bytes", b"Starfield", "Starfield", False),
            ("re-enabled-next-process", None, None, True),
        )
        with TemporaryDirectory() as temporary_dir:
            path = Path(temporary_dir) / "config.ini"
            persisted = QSettings(str(path), QSettings.IniFormat)
            key = "home/lastParticleEffect"
            previous_chosen = ""
            for launch, saved, previous, enabled in launches:
                with self.subTest(launch=launch):
                    if saved is not None:
                        persisted.setValue(key, saved)
                    else:
                        previous = previous_chosen
                    persisted.setValue("home/particlesEnabled", enabled)
                    persisted.sync()
                    result = subprocess.run(
                        [sys.executable, "-c", probe, str(path)],
                        capture_output=True, text=True, timeout=30,
                    )
                    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                    report = json.loads(result.stdout.strip().splitlines()[-1])
                    self.assertEqual(report["previous"], previous)
                    chosen = report["chosen"]
                    self.assertIn(chosen, effects)
                    if enabled:
                        expected = next(name for name in effects if name != previous)
                        self.assertEqual(chosen, expected)
                        self.assertNotEqual(chosen, previous)
                    else:
                        self.assertEqual(chosen, previous)
                    persisted.sync()
                    self.assertIsInstance(persisted.value(key), str)
                    self.assertEqual(persisted.value(key), chosen)
                    previous_chosen = chosen

    def test_startup_waits_for_splash_paint_and_builds_one_sample_per_turn(self):
        window = GalleryWindow(startup_visuals=True)
        try:
            self.assertEqual(window.current_route, "home")
            self.assertEqual(window._pages, {})
            QApplication.processEvents()
            self.assertEqual(window._pages, {})
            self.assertFalse(window._prewarm_started)
            window._prewarm_queue = ["button"]
            window._prewarm_total = 1
            window._prewarm_paused = True
            window.show()
            QApplication.processEvents()
            self.assertTrue(window._prewarm_started)
            self.assertEqual(window._pages, {})
            window._prewarm_paused = False
            window._prewarm_next_route()
            route, staged = window._prewarm_page
            self.assertEqual(route, "button")
            self.assertEqual(staged._gallery_sample_cards, ())
            self.assertTrue(staged.isHidden())
            for count in range(1, len(ENTRY_BY_ROUTE_ID[route].samples) + 1):
                window._prewarm_next_route()
                self.assertEqual(len(staged._gallery_sample_cards), count)
                self.assertNotIn(route, window._pages)
                self.assertEqual(window._prewarm_done, 0)
                self.assertEqual(window._splash.progress(), 0)
                # Navigation must not finish or reveal a partial page.
                window.navigate(route)
                self.assertNotIn(route, window._pages)
                self.assertTrue(staged.isHidden())
                with self.assertRaisesRegex(RuntimeError, "still being prepared"):
                    window._ensure_page(route)
            window._prewarm_next_route()
            self.assertIs(window._pages[route][1], staged)
            self.assertTrue(staged.isHidden())
            self.assertFalse(staged.testAttribute(Qt.WA_PendingResizeEvent))
            self.assertEqual(staged.size(), window._content_host.contentsRect().size())
            self.assertEqual(window._prewarm_done, 1)
            self.assertEqual(window._splash.progress(), 100)
        finally:
            delete_qobject(window)

    def test_startup_is_bounded_and_cold_pages_remain_cancellable(self):
        self.addCleanup(fluentqt.set_motion_mode, fluentqt.current_motion_mode())
        fluentqt.set_motion_mode(fluentqt.MotionMode.Disabled)
        window = GalleryWindow(startup_visuals=True)
        try:
            with patch("fluentqt_gallery.update_checker.GalleryUpdateChecker.check_for_updates") as network:
                window.show()
                self.assertTrue(_wait_until(lambda: window._startup_finished, 10000))
                self.assertEqual(set(window._pages), {"home", "settings"})
                self.assertEqual(window._prewarm_failures, {})
                network.assert_not_called()
            window.navigate("button")
            self.assertTrue(_wait_until(lambda: window._cold_page is not None, 1000))
            staged = window._cold_page[1]
            self.assertTrue(staged.isHidden())
            self.assertTrue(staged._gallery_pending_samples)
            window.navigate("settings")
            QApplication.sendPostedEvents(None, QEvent.DeferredDelete)
            self.assertFalse(shiboken6.isValid(staged))
            self.assertNotIn("button", window._pages)
            window.navigate("button")
            self.assertTrue(_wait_until(lambda: "button" in window._pages, 5000))
            page = window._pages["button"][1]
            self.assertFalse(page._gallery_pending_samples)
            window.navigate("settings")
            window.navigate("button")
            self.assertIs(window._pages["button"][1], page)
        finally:
            delete_qobject(window)

    def test_startup_catalog_grid_builds_one_entry_per_turn(self):
        window = GalleryWindow(startup_visuals=True)
        try:
            window._prewarm_queue = ["all-controls"]
            window._prewarm_total = 1
            window._prewarm_paused = True
            window.show()
            QApplication.processEvents()
            window._prewarm_paused = False
            window._prewarm_next_route()
            route, page = window._prewarm_page
            self.assertEqual(route, "all-controls")
            total = len(page._gallery_pending_entries)
            self.assertGreater(total, 80)
            self.assertEqual(page._gallery_buttons, ())
            for count in range(1, total + 1):
                window._prewarm_next_route()
                self.assertEqual(len(page._gallery_buttons), count)
                self.assertNotIn(route, window._pages)
                self.assertEqual(window._prewarm_done, 0)
                self.assertTrue(page.isHidden())
                self.assertEqual(
                    len(page._gallery_entry_grid.cards), total if count == total else 0
                )
            window._prewarm_next_route()
            self.assertIs(window._pages[route][1], page)
            self.assertEqual(window._prewarm_done, 1)
        finally:
            delete_qobject(window)

    def test_startup_hidden_page_activity_and_close_resume(self):
        window = GalleryWindow(startup_visuals=True)
        try:
            window._prewarm_queue = ["home", "button"]
            window._prewarm_total = 2
            window._prewarm_paused = True
            window.show()
            QApplication.processEvents()
            window._prewarm_paused = False
            window._prewarm_next_route()
            window._prewarm_next_route()
            home = window._pages["home"][1]
            self.assertTrue(home.isHidden())
            for backdrop in home.findChildren(ParticleBackdrop):
                self.assertFalse(backdrop.isAnimating())
            window._prewarm_next_route()
            window._prewarm_next_route()
            staged = window._prewarm_page[1]
            count = len(staged._gallery_sample_cards)
            window.close()
            _qwait(80)
            self.assertFalse(window._prewarm_step_timer.isActive())
            self.assertEqual(len(staged._gallery_sample_cards), count)
            window.show()
            self.assertTrue(_wait_until(lambda: window._startup_ready_timer.isValid(), 3000))
            self.assertIs(window._pages["button"][1], staged)
            self.assertEqual(window._prewarm_done, 2)
        finally:
            delete_qobject(window)

    def test_startup_failure_is_explicit_and_does_not_strand_splash(self):
        window = GalleryWindow(startup_visuals=True)
        failures = []
        window.prewarmFailed.connect(lambda route, detail: failures.append((route, detail)))
        original_create = window._create_page

        def fail_button(route_id, **kwargs):
            if route_id == "button":
                raise RuntimeError("sample initialization failed")
            return original_create(route_id, **kwargs)

        try:
            window._prewarm_queue = ["button", "slider"]
            window._prewarm_total = 2
            with patch.object(window, "_create_page", side_effect=fail_button):
                window.show()
                self.assertTrue(_wait_until(lambda: window._startup_ready_timer.isValid(), 5000))
            self.assertEqual(len(failures), 1)
            self.assertEqual(failures[0][0], "button")
            self.assertIn("sample initialization failed", failures[0][1])
            self.assertEqual(window.property("galleryPrewarmFailedRoutes"), ["button"])
            self.assertEqual(window._pages["button"][1].objectName(), "galleryPageLoadError")
            self.assertIn("slider", window._pages)
            self.assertEqual(window._prewarm_done, 1)
            self.assertEqual(window._splash.progress(), 50)
            self.assertIn("could not be prepared", window._splash.text())
            self.assertTrue(_wait_until(lambda: window._startup_finished, 3000))
        finally:
            delete_qobject(window)

    def test_splash_handoff_caches_native_pixels_and_invalidates(self):
        class PaintCounter(QLabel):
            paints = 0

            def paintEvent(self, event):
                self.paints += 1
                super().paintEvent(event)

        self.addCleanup(fluentqt.set_motion_mode, fluentqt.current_motion_mode())
        self.addCleanup(fluentqt.set_theme, fluentqt.current_theme())
        fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
        window = fluentqt.Window()
        host = window.contentHost()
        window.resize(640, 420)
        content = PaintCounter("Live Gallery content", host)
        content.setGeometry(10, 10, 300, 180)
        cover_host = QWidget(host)
        cover_host.setGeometry(320, 10, 300, 180)
        splash = GallerySplashScreen(cover_host)
        window.show()
        splash.show()
        QApplication.processEvents()
        try:
            # Capture through the Gallery's real top-level paint device, including transparent content.
            before = window.grab(QRect(content.mapTo(window, QPoint()), content.size())).toImage()
            splash.cache_dismissal_content(content)
            self.assertIsNotNone(content.graphicsEffect())
            after = window.grab(QRect(content.mapTo(window, QPoint()), content.size())).toImage()
            self.assertEqual(after.size(), before.size())
            self.assertEqual(after.devicePixelRatio(), before.devicePixelRatio())
            before_rgba = before.convertToFormat(QImage.Format_RGBA8888)
            after_rgba = after.convertToFormat(QImage.Format_RGBA8888)
            # The transparent sourcePixmap adds one 8-bit premultiplied-alpha
            # composition. Its rounding can differ by one channel level from
            # drawing text directly onto the window, even when geometry matches.
            before_bytes, after_bytes = bytes(before_rgba.constBits()), bytes(after_rgba.constBits())
            self.assertEqual(after_bytes[3::4], before_bytes[3::4])
            self.assertLessEqual(max(abs(a - b) for a, b in zip(after_bytes, before_bytes)), 1)
            paints = content.paints
            for _ in range(3):
                content.update()
                window.grab()
            self.assertEqual(content.paints, paints)
            content.resize(330, 185)
            window.grab()
            self.assertGreater(content.paints, paints)
            paints = content.paints
            next_theme = (
                fluentqt.Theme.Dark
                if fluentqt.current_theme() != fluentqt.Theme.Dark
                else fluentqt.Theme.Light
            )
            fluentqt.set_theme(next_theme)
            window.grab()
            self.assertGreater(content.paints, paints)
            splash.hide()
            self.assertIsNone(content.graphicsEffect())
            paints = content.paints
            window.grab()
            self.assertGreater(content.paints, paints)
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_splash_cache_preserves_effects_motion_and_particle_lifetime(self):
        self.addCleanup(fluentqt.set_motion_mode, fluentqt.current_motion_mode())
        fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
        host = QWidget()
        host.resize(640, 420)
        content = QWidget(host)
        content.setGeometry(0, 0, 300, 220)
        visible = ParticleBackdrop(content)
        disabled = ParticleBackdrop(content)
        disabled.setAnimationEnabled(False)
        hidden = ParticleBackdrop(content)
        hidden.hide()
        cover_host = QWidget(host)
        cover_host.setGeometry(310, 0, 300, 220)
        splash = GallerySplashScreen(cover_host)
        host.show()
        splash.show()
        QApplication.processEvents()
        try:
            effect = QGraphicsOpacityEffect(content)
            content.setGraphicsEffect(effect)
            splash.cache_dismissal_content(content)
            self.assertIs(content.graphicsEffect(), effect)
            content.setGraphicsEffect(None)
            splash.cache_dismissal_content(host)
            self.assertIsNone(host.graphicsEffect())
            splash.cache_dismissal_content(content)
            self.assertFalse(visible.isAnimationEnabled())
            self.assertFalse(disabled.isAnimationEnabled())
            self.assertTrue(hidden.isAnimationEnabled())
            splash.hide()
            self.assertTrue(visible.isAnimationEnabled())
            self.assertFalse(disabled.isAnimationEnabled())
            self.assertIsNone(content.graphicsEffect())
            splash.show()
            fluentqt.set_motion_mode(fluentqt.MotionMode.Reduced)
            splash.cache_dismissal_content(content)
            self.assertIsNone(content.graphicsEffect())
            fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
            splash.cache_dismissal_content(content)
            self.assertTrue(shiboken6.isValid(host))
            self.assertTrue(shiboken6.isValid(content))
            # Shiboken 6.2 leaves isQAppSingleton uninitialized: its delete()
            # can destroy QApplication. Flush Qt's native deferred deletion.
            splash.deleteLater()
            QCoreApplication.sendPostedEvents(splash, QEvent.DeferredDelete)
            self.assertFalse(shiboken6.isValid(splash))
            self.assertIs(QApplication.instance(), self.app)
            self.assertTrue(shiboken6.isValid(host))
            self.assertTrue(shiboken6.isValid(content))
            self.assertIsNone(content.graphicsEffect())
            self.assertTrue(visible.isAnimationEnabled())
        finally:
            host.close()
            host.deleteLater()
            QApplication.processEvents()

    def test_opt_in_startup_splash_matches_native_chrome_handoff(self):
        self.addCleanup(fluentqt.set_motion_mode, fluentqt.current_motion_mode())
        window = GalleryWindow(startup_visuals=True)
        fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
        try:
            splash = window._splash
            self.assertIsNotNone(splash)
            self.assertEqual(splash.objectName(), "gallerySplashScreen")
            self.assertIs(splash.parentWidget(), window.contentHost())
            self.assertIs(
                window._navigation_view.parentWidget(),
                window.contentHost(),
            )
            self.assertIsNotNone(
                splash.findChild(
                    fluentqt.ProgressRing, "splashProgressRing"
                )
            )
            self.assertTrue(window._menu_button.isHidden())
            # Empty readiness still waits for the first visible splash paint;
            # hidden time must not pay for the branded presentation.
            window._prewarm_queue.clear()
            window._prewarm_paused = False
            window._prewarm_next_route()
            _qwait(300)
            visible = QElapsedTimer()
            visible.start()
            window.show()
            QApplication.processEvents()
            self.assertTrue(splash.isVisible())
            self.assertEqual(splash.geometry(), window.contentHost().rect())
            _qwait(350)
            self.assertIs(window._splash, splash)
            self.assertIsNone(window.findChild(QWidget, "splashLogoTransition"))
            self.assertTrue(_wait_until(lambda: window._splash is None))
            self.assertGreaterEqual(visible.elapsed(), 1400)
            self.assertIsNone(window._splash)
            self.assertIsNotNone(window._navigation_view.graphicsEffect())
            window.navigate("button")
            self.assertIsNone(window._navigation_view.graphicsEffect())
            self.assertTrue(window._menu_button.isVisible())
            _qwait(500)
            self.assertIsNone(window._intro_tour)
            self.assertTrue(_wait_until(lambda: not shiboken6.isValid(splash)))
            self.assertIsNone(window._navigation_view.graphicsEffect())
            self.assertGreaterEqual(visible.elapsed(), 2000)
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_pending_startup_presentation_respects_reduced_motion(self):
        self.addCleanup(fluentqt.set_motion_mode, fluentqt.current_motion_mode())
        for mode in (fluentqt.MotionMode.Reduced, fluentqt.MotionMode.Disabled):
            with self.subTest(mode=mode):
                window = GalleryWindow(startup_visuals=True)
                fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
                try:
                    splash = window._splash
                    window._prewarm_queue.clear()
                    window._prewarm_paused = False
                    window._prewarm_next_route()
                    window.show()
                    _qwait(200)
                    self.assertIs(window._splash, splash)
                    fluentqt.set_motion_mode(mode)
                    self.assertTrue(_wait_until(
                        lambda: not shiboken6.isValid(splash), 400
                    ))
                    self.assertIsNone(window.findChild(QWidget, "splashLogoTransition"))
                finally:
                    window.close()
                    window.deleteLater()
                    QApplication.processEvents()

    def test_gallery_owned_splash_and_title_motion_follow_policy(self):
        original_motion = fluentqt.current_motion_mode()
        self.addCleanup(fluentqt.set_motion_mode, original_motion)
        window = GalleryWindow(startup_visuals=False)
        settings = window._settings
        original_setting = settings.motion_mode
        self.addCleanup(settings.set_motion_mode, original_setting)
        window.show()
        QApplication.processEvents()
        try:
            title = window._title_content
            settings.set_motion_mode(fluentqt.MotionMode.Reduced)

            title.set_back_available(True)
            self.assertEqual(title._back_animation.duration(), 50)
            title._back_animation.stop()
            title.set_chrome_visible(False)
            title.set_chrome_visible(True, animated=True)
            self.assertEqual(title._chrome_animation.duration(), 50)
            title._chrome_animation.stop()
            title._start_button_press(window._back_button)
            press = window._back_button._gallery_title_press_animation
            self.assertEqual(press.duration(), 50)
            press.stop()

            splash = GallerySplashScreen(window.contentHost())
            splash.show()
            splash.dismiss()
            self.assertEqual(splash.findChild(QPropertyAnimation, "splashDismissAnimation").duration(), 50)
            splash.findChild(QPropertyAnimation, "splashDismissAnimation").stop()
            splash.deleteLater()

            settings.set_motion_mode(fluentqt.MotionMode.Full)
            title.set_back_available(False)
            self.assertEqual(title._back_animation.duration(), 250)
            title._back_animation.setCurrentTime(100)
            fluentqt.set_motion_mode(fluentqt.MotionMode.Reduced)
            self.assertLessEqual(
                title._back_animation.duration()
                - title._back_animation.currentTime(),
                50,
            )
            fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
            self.assertEqual(title._back_animation.duration(), 250)

            settings.set_motion_mode(fluentqt.MotionMode.Reduced)

            settings.set_motion_mode(fluentqt.MotionMode.Full)
            title.set_back_available(True)
            dynamic_splash = GallerySplashScreen(window.contentHost())
            dynamic_splash.show()
            dynamic_splash.dismiss()
            settings.set_motion_mode(fluentqt.MotionMode.Disabled)
            self.assertAlmostEqual(title._back_reveal, 1.0, places=4)
            self.assertAlmostEqual(
                dynamic_splash.graphicsEffect().opacity(), 0.0, places=4
            )
            self.assertEqual(
                dynamic_splash.findChild(QPropertyAnimation, "splashDismissAnimation").state(),
                QAbstractAnimation.State.Stopped,
            )

            title.set_back_available(False)
            self.assertAlmostEqual(title._back_reveal, 0.0, places=4)
            self.assertEqual(
                title._back_animation.state(),
                QAbstractAnimation.State.Stopped,
            )
            title.set_chrome_visible(False)
            title.set_chrome_visible(True, animated=True)
            self.assertAlmostEqual(
                title._chrome_reveal_opacity, 1.0, places=4
            )
            self.assertEqual(
                title._chrome_animation.state(),
                QAbstractAnimation.State.Stopped,
            )
            title._start_button_press(window._back_button)
            self.assertAlmostEqual(
                window._back_button.iconScale(), 1.0, places=4
            )
            self.assertEqual(
                press.state(), QAbstractAnimation.State.Stopped
            )

            disabled_splash = GallerySplashScreen(window.contentHost())
            disabled_splash.show()
            disabled_splash.dismiss()
            self.assertAlmostEqual(
                disabled_splash.graphicsEffect().opacity(), 0.0, places=4
            )
            self.assertEqual(
                disabled_splash.findChild(QPropertyAnimation, "splashDismissAnimation").state(),
                QAbstractAnimation.State.Stopped,
            )
        finally:
            window.close()
            window.deleteLater()
            QApplication.sendPostedEvents(None, QEvent.DeferredDelete)
            QApplication.processEvents()

    def test_first_launch_intro_tour_matches_native_steps(self):
        window = GalleryWindow(startup_visuals=False)
        original_intro_completed = window._settings.intro_completed
        window._settings.set_intro_completed(False)
        window.show()
        QApplication.processEvents()
        try:
            window._maybe_start_intro_tour()
            tour = window._intro_tour
            self.assertIsNotNone(tour)
            self.assertTrue(tour._card.isOpen())
            self.assertEqual(tour._card.cardSize(), QSize(330, 168))
            self.assertEqual(tour._counter.text(), "1 / 4")
            self.assertEqual(
                tour._title.text(), "Welcome to Fluent Gallery"
            )
            self.assertEqual(
                tour._body.text(),
                "A live catalog of Fluent controls for Qt, with runnable "
                "samples. Here's a 15-second tour of the essentials.",
            )

            tour.go_to_step(3)
            self.assertEqual(tour._counter.text(), "4 / 4")
            self.assertEqual(tour._next.text(), "Finish")
            self.assertEqual(tour._title.text(), "Make it yours")

            tour.finish_tour()
            QApplication.processEvents()
            self.assertTrue(window._settings.intro_completed)
        finally:
            if window._intro_tour is not None:
                window._intro_tour.finish_tour()
            window._settings.set_intro_completed(original_intro_completed)
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_completed_intro_fade_releases_input_before_deferred_deletion(self):
        from fluentqt_gallery.intro_tour import GalleryIntroTour, TourStep

        try:
            for mode in (fluentqt.MotionMode.Full, fluentqt.MotionMode.Reduced,
                         fluentqt.MotionMode.Disabled):
                with self.subTest(mode=mode):
                    fluentqt.set_motion_mode(mode)
                    window = fluentqt.Window()
                    window.resize(800, 600)
                    window.show()
                    QApplication.processEvents()
                    tour = GalleryIntroTour(window, window)
                    try:
                        tour.set_steps([TourStep(None, "", "Welcome", "", centered=True)])
                        tour.start()
                        scrim = tour._scrim
                        dim = tour._dim_animation
                        dim.setCurrentTime(dim.duration())
                        self.assertTrue(scrim.isVisible())
                        tour.finish_tour()
                        dim.setCurrentTime(dim.duration())
                        # Deferred deletion is deliberately still pending.
                        self.assertTrue(shiboken6.isValid(scrim))
                        self.assertEqual(scrim.progress, 0.0)
                        self.assertFalse(scrim.isVisible())
                        self.assertIsNot(window.childAt(QPoint(20, 20)), scrim)
                        QApplication.sendPostedEvents(None, QEvent.DeferredDelete)
                        self.assertFalse(shiboken6.isValid(scrim))
                    finally:
                        window.close()
                        window.deleteLater()
                        QApplication.sendPostedEvents(None, QEvent.DeferredDelete)
        finally:
            fluentqt.set_motion_mode(fluentqt.MotionMode.Full)

    def test_destroying_window_with_active_intro_tour_releases_overlays(self):
        window = GalleryWindow(startup_visuals=False)
        settings = window._settings
        original_intro_completed = settings.intro_completed
        settings.set_intro_completed(False)
        try:
            window.show()
            QApplication.processEvents()
            window._maybe_start_intro_tour()
            tour = window._intro_tour
            self.assertIsNotNone(tour)
            card, scrim = tour._card, tour._scrim
            self.assertTrue(card.isOpen())

            # Exercise QObject child-removal events while the tour still filters
            # its host; finishing the tour first would hide this lifetime defect.
            delete_qobject(window)
            for obj in (window, tour, card, scrim):
                self.assertFalse(shiboken6.isValid(obj))
            self.assertFalse(settings.intro_completed)
        finally:
            settings.set_intro_completed(original_intro_completed)
            if shiboken6.isValid(window):
                delete_qobject(window)

    def test_gallery_owned_intro_and_navigation_motion_follow_policy(self):
        original_motion = fluentqt.current_motion_mode()
        self.addCleanup(fluentqt.set_motion_mode, original_motion)
        window = GalleryWindow(startup_visuals=False)
        settings = window._settings
        original_setting = settings.motion_mode
        self.addCleanup(settings.set_motion_mode, original_setting)
        original_navigation = settings.navigation_style
        self.addCleanup(
            settings.set_navigation_style, original_navigation
        )
        original_intro_completed = window._settings.intro_completed
        window._settings.set_intro_completed(False)
        window.setFixedSize(1440, 900)
        window.show()
        window._navigation_view.setAnimationEnabled(False)
        QApplication.processEvents()
        try:
            settings.set_motion_mode(fluentqt.MotionMode.Reduced)
            window._set_navigation_style(1)
            QApplication.processEvents()
            foundation = window._top_main_navigation_pane._buttons[
                "foundation"
            ]
            foundation.click()
            QApplication.processEvents()
            popup = window._top_main_navigation_pane._child_flyout
            entrance = popup.findChild(
                QPropertyAnimation,
                "galleryTopNavigationFlyoutEntranceAnimation",
                Qt.FindDirectChildrenOnly,
            )
            self.assertIsNotNone(entrance)
            self.assertLessEqual(entrance.duration(), 50)
            entrance.stop()

            settings_button = window._top_footer_navigation_pane._buttons[
                "settings"
            ]
            window._top_footer_navigation_pane._start_settings_icon_rotation(
                settings_button
            )
            rotation = settings_button._gallery_settings_rotation
            self.assertLessEqual(rotation.duration(), 50)
            rotation.stop()

            settings.set_motion_mode(fluentqt.MotionMode.Disabled)
            window._top_main_navigation_pane._close_child_flyout(False)
            foundation.click()
            disabled_popup = window._top_main_navigation_pane._child_flyout
            disabled_entrance = disabled_popup.findChild(
                QPropertyAnimation,
                "galleryTopNavigationFlyoutEntranceAnimation",
                Qt.FindDirectChildrenOnly,
            )
            self.assertIsNotNone(disabled_entrance)
            self.assertEqual(disabled_popup.pos(), disabled_entrance.endValue())
            self.assertEqual(
                disabled_entrance.state(),
                QAbstractAnimation.State.Stopped,
            )
            window._top_footer_navigation_pane._start_settings_icon_rotation(
                settings_button
            )
            self.assertAlmostEqual(
                settings_button.iconRotation(), 0.0, places=4
            )
            self.assertEqual(
                rotation.state(), QAbstractAnimation.State.Stopped
            )

            window._maybe_start_intro_tour()
            tour = window._intro_tour
            self.assertIsNotNone(tour)
            self.assertAlmostEqual(tour._scrim.progress, 1.0, places=4)
            self.assertEqual(
                tour._dim_animation.state(),
                QAbstractAnimation.State.Stopped,
            )
            tour.go_to_step(1)
            tour.go_to_step(2)
            expected_spot = tour._spotlight_rect(
                window._navigation_view.mainChromeWidget()
            )
            self.assertEqual(tour._scrim.spotlightRect, expected_spot)
            self.assertEqual(
                tour._spot_animation.state(),
                QAbstractAnimation.State.Stopped,
            )
            tour.finish_tour()
            self.assertAlmostEqual(tour._scrim.progress, 0.0, places=4)
        finally:
            if window._intro_tour is not None:
                window._intro_tour.finish_tour()
            window._settings.set_intro_completed(original_intro_completed)
            window.close()
            window.deleteLater()
            QApplication.sendPostedEvents(None, QEvent.DeferredDelete)
            QApplication.processEvents()

    def test_cold_route_uses_native_shimmer_handoff_without_page_motion(self):
        window = GalleryWindow(startup_visuals=False)
        window._startup_visuals = True
        window._startup_finished = True
        window.show()
        QApplication.processEvents()
        try:
            self.assertFalse(
                window._content_host.transitionAnimationEnabled()
            )
            self.assertNotIn("button", window._pages)
            window.navigate("button")
            skeleton_index, skeleton = window._skeleton
            self.assertEqual(skeleton.objectName(), "galleryPageSkeleton")
            self.assertEqual(
                window._content_host.currentIndex(), skeleton_index
            )
            self.assertEqual(window.current_route, "button")

            self.assertTrue(_wait_until(lambda: "button" in window._pages, 5000))
            button_index, button_page = window._pages["button"]
            self.assertEqual(
                window._content_host.currentIndex(), button_index
            )
            self.assertIs(
                window._content_host.pageWidget(button_index), button_page
            )
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_page_skeleton_reuses_native_shimmer_geometry_and_lifecycle(self):
        skeleton = GalleryPageSkeleton()
        skeleton.resize(1000, 700)
        skeleton.show()
        QApplication.processEvents()
        try:
            shimmers = skeleton.findChildren(fluentqt.Shimmer)
            self.assertEqual(len(shimmers), 1)
            shimmer = shimmers[0]
            self.assertEqual(
                shimmer.objectName(), "galleryPageSkeletonShimmer"
            )
            self.assertEqual(shimmer.geometry(), skeleton.rect())
            self.assertEqual(
                shimmer.shimmerTemplate(),
                fluentqt.Shimmer.ShimmerTemplate.Custom,
            )
            self.assertTrue(shimmer.isAnimationRunning())

            content = QRectF(skeleton.rect()).adjusted(24, 34, -24, -48)
            expected_rects = [
                QRectF(content.left(), 34.0, 320.0, 40.0),
                QRectF(content.left(), 90.0, 460.0, 24.0),
                QRectF(content.left(), 142.0, content.width(), 132.0),
                QRectF(content.left(), 290.0, content.width(), 132.0),
                QRectF(content.left(), 438.0, content.width(), 132.0),
            ]
            elements = shimmer.elements()
            self.assertEqual(len(elements), len(expected_rects))
            self.assertTrue(
                all(
                    element.shape
                    == fluentqt.Shimmer.Shape.RoundedRect
                    for element in elements
                )
            )
            self.assertEqual(
                [element.rect for element in elements], expected_rects
            )
            self.assertTrue(
                all(
                    element.radius == float(fluentqt.CornerRadius.Control)
                    for element in elements
                )
            )

            skeleton.hide()
            QApplication.processEvents()
            self.assertFalse(shimmer.isAnimationRunning())
        finally:
            skeleton.close()
            skeleton.deleteLater()
            QApplication.processEvents()

    def test_whats_new_includes_only_installed_candidate_and_earlier_gallery_releases(self):
        from fluentqt_gallery import whats_new

        def release(version, status, scope):
            return {
                "version": version,
                "status": status,
                "published_at": "2026-11-10T00:00:00Z" if status == "published" else None,
                "groups": [{"scope": scope, "summary": {"en": version}, "changes": []}],
            }

        versions = [
            release("1.9.0", "published", "gallery"),
            release("1.12.0", "published", "gallery"),
            release("1.11.0", "candidate", "gallery"),
            release("1.10.2", "published", "uilib"),
            release("1.10.1", "candidate", "gallery"),
            release("1.10.0", "published", "gallery"),
        ]
        previous = QCoreApplication.applicationVersion()
        self.addCleanup(QCoreApplication.setApplicationVersion, previous)
        QCoreApplication.setApplicationVersion("1.11.0")
        with TemporaryDirectory() as folder:
            path = Path(folder) / "release-history.json"
            path.write_text(json.dumps({"versions": versions}), encoding="utf-8")
            with patch.object(whats_new, "asset_path", return_value=path):
                entries = list(whats_new._entries())
        self.assertEqual([row[1] for row in entries], ["1.11.0", "1.10.0", "1.9.0"])
        self.assertFalse(entries[0][0].isValid())
        self.assertTrue(entries[1][0].isValid())

    def test_whats_new_reflows_long_history_and_can_revisit_the_first_release(self):
        from PySide6.QtCore import QDate
        from fluentqt_gallery import whats_new

        notes = ["A long paragraph with enough words to wrap across several lines. " * 8]
        releases = [(QDate(2026, 11, 18), f"1.12.{i}", f"Release {i}", notes) for i in range(64)]
        with patch.object(whats_new, "_entries", return_value=releases):
            view = whats_new._HistoryView(None)
        self.addCleanup(delete_qobject, view)
        view.resize(558, 400)
        view.show()
        model = view.model()
        self.assertEqual(model.rowCount(), len(releases))
        first, last = model.index(0, 0), model.index(len(releases) - 1, 0)
        self.assertTrue(_wait_until(lambda: view.visualRect(first).height() > 0))
        wide_height = view.visualRect(first).height()
        wide_range = view.verticalScrollBar().maximum()
        view.resize(380, 400)
        self.assertTrue(_wait_until(lambda: view.verticalScrollBar().maximum() > wide_range))
        narrow_height = view.visualRect(first).height()
        self.assertGreater(narrow_height, wide_height)
        view.scrollToBottom()
        self.assertTrue(_wait_until(lambda: view.viewport().rect().contains(view.visualRect(last).bottomLeft())))
        view.scrollToTop()
        self.assertEqual(view.indexAt(QPoint(4, 4)), first)
        self.assertEqual(view.visualRect(first).height(), narrow_height)
        self.assertEqual(first.data(Qt.AccessibleDescriptionRole), notes[0])

    def test_whats_new_opens_from_compact_title_bar_and_keeps_route(self):

        window = GalleryWindow()
        window.resize(460, 500)
        window.show()
        try:
            window.navigate("settings")
            entry = window._title_content._news
            self.assertTrue(_wait_until(lambda: entry.isVisible() and window._search.isVisible()))
            self.assertEqual(entry.fluentLayout(), fluentqt.Button.ButtonLayout.IconOnly)
            self.assertLess(window._search.geometry().right(), entry.x())
            bar = window.titleBar()
            self.assertLess(entry.geometry().right(), bar.width() - bar.systemReservedTrailingWidth())
            QTest.mouseClick(entry, Qt.LeftButton)
            dialog = window._title_content._updates_dialog
            self.assertTrue(_wait_until(lambda: dialog.isOpen()))
            scroll = dialog.findChild(fluentqt.ListView, "GalleryWhatsNew.History")
            self.assertGreater(scroll.verticalScrollBar().maximum(), 0)
            model = scroll.model()
            indices = [model.index(row, 0) for row in range(model.rowCount())]
            self.assertIn("Report a problem from Gallery", [index.data() for index in indices])
            self.assertTrue(all(scroll.indexWidget(index) is None for index in indices))
            self.assertTrue(any("v1.11.4" in index.data(Qt.AccessibleTextRole) for index in indices))
            self.assertTrue(any(index.data(Qt.AccessibleDescriptionRole) for index in indices))
            self.assertGreaterEqual(dialog.y() + dialog.shadowSize(), bar.mapTo(window, QPoint(0, bar.height())).y() + 12)
            close = dialog.findChild(fluentqt.Button, "GalleryWhatsNew.Close")
            QTest.mouseClick(close, Qt.LeftButton)
            self.assertTrue(_wait_until(lambda: not shiboken6.isValid(dialog)))
            self.assertEqual(window.current_route, "settings")
        finally:
            window.hide()
            window.deleteLater()

    def test_title_bar_search_and_back_reveal_match_native_interaction(self):
        window = GalleryWindow()
        window.show()
        QApplication.processEvents()
        try:
            window._filter_search_suggestions("split button", None)
            self.assertEqual(
                window._search.suggestions(),
                ["SplitButton", "ToggleSplitButton"],
            )
            window._submit_search("split button", None)
            self.assertEqual(window.current_route, "split-button")

            self.assertTrue(
                _wait_until(
                    lambda: (
                        window._back_button.width() == 24
                        and abs(window._back_button.contentOpacity() - 1.0)
                        <= 0.005
                    ),
                    timeout_ms=1000,
                )
            )
            self.assertEqual(window._back_button.width(), 24)
            self.assertAlmostEqual(
                window._back_button.contentOpacity(), 1.0, places=2
            )
            self.assertEqual(
                window._menu_button.x() - window._back_button.x(), 32
            )

            window.navigate_back()
            self.assertTrue(
                _wait_until(
                    lambda: (
                        window._back_button.width() == 0
                        and abs(window._back_button.contentOpacity()) <= 0.005
                    ),
                    timeout_ms=1000,
                )
            )
            self.assertEqual(window.current_route, "home")
            self.assertEqual(window._back_button.width(), 0)
            self.assertAlmostEqual(
                window._back_button.contentOpacity(), 0.0, places=2
            )
            self.assertEqual(
                window._menu_button.x(), window._back_button.x()
            )
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    @unittest.skipUnless(CHART_TOOLS_AVAILABLE, "optional ChartTools binding")
    def test_chart_tools_search_reveals_both_plugin_pages(self):
        window = GalleryWindow(startup_visuals=False)
        self.addCleanup(window.deleteLater)
        pane = window._main_navigation_pane
        pane.set_compact(False)
        root = pane._route_items["plugins"]
        module = pane._route_items["chart-tools"]
        self.assertIs(module.parent(), root)
        for query, route in (("ChartTools", "chart-tools"),
                             ("ChartToolsSession", "chart-tools-session"),
                             ("ChartDataset", "chart-dataset")):
            window._filter_search_suggestions(query, None)
            self.assertIn(query, window._search.suggestions())
            window._submit_search(query, None)
            self.assertEqual(window.current_route, route)
            self.assertTrue(pane._tree.isExpanded(root.index()))
            if route != "chart-tools":
                self.assertIs(pane._route_items[route].parent(), module)
                self.assertTrue(pane._tree.isExpanded(module.index()))

    def test_plugins_navigation_has_three_levels_and_root_shortcuts(self):
        window = GalleryWindow(startup_visuals=False)
        try:
            pane = window._main_navigation_pane
            if not SPATIAL_AVAILABLE:
                # Particles ships with every binding, so Plugins is always present.
                self.assertIn("plugins", pane._route_items)
                self.assertIn("plugins", window._top_main_navigation_pane._buttons)
                return
            # Complete route/count parity is covered against the generated
            # contract; this test owns the plugin navigation hierarchy.
            self.assertTrue(CATEGORY_BY_ID["spatial"].plugin)
            plugins = pane._route_items["plugins"]
            spatial = pane._route_items["spatial"]
            leaf = pane._route_items["spatial-view"]
            self.assertIsNone(plugins.parent())
            self.assertIs(spatial.parent(), plugins)
            self.assertIs(leaf.parent(), spatial)
            self.assertEqual([plugins.data(Qt.UserRole + 7), spatial.data(Qt.UserRole + 7),
                              leaf.data(Qt.UserRole + 7)], [0, 1, 2])
            self.assertEqual(spatial.data(Qt.UserRole + 5), 23)
            self.assertEqual(leaf.data(Qt.UserRole + 5), 4 + 43 - 3 - 8 + 32)
            pane.set_compact(False)
            pane.sync_selected("spatial-view")
            self.assertTrue(pane._tree.isExpanded(plugins.index()))
            self.assertTrue(pane._tree.isExpanded(spatial.index()))
            self.assertEqual(pane._tree.currentIndex().data(Qt.UserRole + 1), "spatial-view")
            self.assertEqual(pane._tree.selectionIndicatorInset(), 68)
            pane.sync_selected("spatial")
            self.assertEqual(pane._tree.selectionIndicatorInset(), 23)
            pane.sync_selected("spatial-view")
            pane.set_compact(True)
            self.assertEqual(pane._tree.currentIndex().data(Qt.UserRole + 1), "plugins")
            self.assertEqual(pane._tree.selectionIndicatorInset(), 7)
            top = window._top_main_navigation_pane
            self.assertNotIn("spatial", top._buttons)
            top.sync_selected("spatial-item")
            self.assertTrue(top._buttons["plugins"].isChecked())
            self.assertEqual(top._buttons["plugins"].text(), "Plugins")

            plugins_page = window._ensure_page("plugins")[1]
            self.assertEqual([card._route_id for card in plugins_page._gallery_buttons],
                             [category.id for category in CATEGORIES if category.plugin])
            headings = [label.text() for label in plugins_page.findChildren(fluentqt.Label)
                        if label.objectName() == "galleryContentSectionHeader"]
            self.assertEqual(headings, ["Plugin modules"])
            all_page = window._ensure_page("all-controls")[1]
            controls = {card._route_id for card in all_page._gallery_buttons}
            self.assertNotIn("spatial-view", controls)
            self.assertNotIn("spatial-item", controls)
            self.assertIn("button", controls)
            self.assertIn("font-icon", controls)
            home = window._ensure_page("home")[1]
            shortcuts = {card._route_id for card in home._gallery_category_grid.cards}
            self.assertIn("plugins", shortcuts)
            self.assertNotIn("spatial", shortcuts)
            self.assertEqual(shortcuts, {"all-controls", "foundation"} | {
                route.id for route in ROUTES if route.kind == "category" and route.depth == 0
            })
            self.assertEqual(ROUTE_BY_ID["spatial"].parent_id, "plugins")
        finally:
            delete_qobject(window)

    def test_plugins_top_and_compact_flyouts_drill_down_from_same_anchor(self):
        if not SPATIAL_AVAILABLE:
            self.assertIn("plugins", ROUTE_BY_ID)
            return
        # Particles precedes Spatial among plugin categories.
        spatial = [c.id for c in CATEGORIES if c.plugin].index("spatial")
        window = GalleryWindow(startup_visuals=False)
        window.setFixedSize(1180, 900)
        window.show()
        window._navigation_view.setAnimationEnabled(False)
        QApplication.processEvents()
        try:
            window._apply_navigation_style(gallery_settings_module.NavigationStyle.Left)
            window.navigate("spatial", animated=False)
            pane = window._main_navigation_pane
            tree = pane._tree
            tree.expand(pane._route_items["spatial"].index())
            # Select the child immediately while the subtree reveal is running.
            tree.setFocus()
            QTest.keyClick(tree, Qt.Key_Down)
            self.assertTrue(_wait_until(lambda: window.current_route == "spatial-view"),
                            f"Keyboard route={window.current_route}, current={tree.currentIndex().data(Qt.UserRole + 1)}, compact={pane._compact}")
            self.assertTrue(_wait_until(lambda: not tree.selectedIndicatorRect().isEmpty()),
                            f"Keyboard selection={tree.selectionModel().isSelected(tree.currentIndex())}, current={tree.currentIndex().data(Qt.UserRole + 1)}, rect={tree.visualRect(tree.currentIndex())}")
            self.assertTrue(tree.selectionModel().isSelected(pane._route_items["spatial-view"].index()))
            window._set_navigation_style(1)
            QApplication.processEvents()
            top = window._top_main_navigation_pane
            anchor = top._buttons["plugins"]
            QTest.mouseClick(anchor, Qt.LeftButton)
            self.assertTrue(_wait_until(lambda: top._child_flyout is not None))
            rows = top._child_flyout_panel.findChildren(QWidget, options=Qt.FindDirectChildrenOnly)
            self.assertEqual([row._route_id for row in rows], [c.id for c in CATEGORIES if c.plugin])
            QTest.mouseClick(rows[spatial], Qt.LeftButton, pos=rows[spatial].rect().center())
            self.assertTrue(_wait_until(lambda: top._child_flyout_panel is not None
                                       and [row._route_id for row in top._child_flyout_panel.findChildren(
                                           QWidget, options=Qt.FindDirectChildrenOnly)] == ["spatial-view", "spatial-item"]))
            self.assertIs(top._child_flyout_anchor, anchor)
            rows = top._child_flyout_panel.findChildren(QWidget, options=Qt.FindDirectChildrenOnly)
            self.assertEqual([row._route_id for row in rows], ["spatial-view", "spatial-item"])
            QTest.mouseClick(rows[0], Qt.LeftButton, pos=rows[0].rect().center())
            self.assertTrue(_wait_until(lambda: window.current_route == "spatial-view"))
            self.assertIsNone(top._child_flyout)
            self.assertTrue(anchor.isChecked())
            self.assertEqual(anchor.text(), "Plugins")
            top._show_child_flyout("plugins", anchor)
            rows = top._child_flyout_panel.findChildren(QWidget, options=Qt.FindDirectChildrenOnly)
            self.assertTrue(rows[spatial]._selected)
            top._close_child_flyout(False)
            QCoreApplication.sendPostedEvents(None, QEvent.DeferredDelete)

            window.setFixedSize(800, 900)
            window._set_navigation_style(0)
            QApplication.processEvents()
            pane = window._main_navigation_pane
            self.assertTrue(pane._compact)
            pane._activate_index(pane._route_items["plugins"].index())
            self.assertTrue(_wait_until(lambda: pane._compact_flyout_panel is not None))
            rows = pane._compact_flyout_panel.findChildren(QWidget, options=Qt.FindDirectChildrenOnly)
            self.assertEqual([row._route_id for row in rows], [c.id for c in CATEGORIES if c.plugin])
            anchor_geometry = pane._compact_flyout_anchor.geometry()
            QTest.mouseClick(rows[spatial], Qt.LeftButton, pos=rows[spatial].rect().center())
            self.assertTrue(_wait_until(lambda: pane._compact_flyout_panel is not None
                                       and [row._route_id for row in pane._compact_flyout_panel.findChildren(
                                           QWidget, options=Qt.FindDirectChildrenOnly)] == ["spatial-view", "spatial-item"]))
            self.assertEqual(pane._compact_flyout_anchor.geometry(), anchor_geometry)
            rows = pane._compact_flyout_panel.findChildren(QWidget, options=Qt.FindDirectChildrenOnly)
            self.assertEqual([row._route_id for row in rows], ["spatial-view", "spatial-item"])
            QTest.mouseClick(rows[1], Qt.LeftButton, pos=rows[1].rect().center())
            self.assertTrue(_wait_until(lambda: window.current_route == "spatial-item"
                                       and pane._compact_flyout is None))
            self.assertEqual(pane._tree.currentIndex().data(Qt.UserRole + 1), "plugins")
            pane._show_compact_flyout(pane._route_items["plugins"].index())
            rows = pane._compact_flyout_panel.findChildren(QWidget, options=Qt.FindDirectChildrenOnly)
            self.assertTrue(rows[spatial]._selected)
        finally:
            delete_qobject(window)

    def test_top_navigation_labels_and_overflow_keep_active_plugins_visible(self):
        window = GalleryWindow(startup_visuals=False)
        window.setFixedSize(760, 640)
        window.show()
        window._navigation_view.setAnimationEnabled(False)
        QApplication.processEvents()
        try:
            window._set_navigation_style(1)
            QApplication.processEvents()
            top = window._top_main_navigation_pane
            selected = "spatial-view" if SPATIAL_AVAILABLE else "button"
            root = "plugins" if SPATIAL_AVAILABLE else "basic-input"
            stable_size = top.sizeHint()
            top.sync_selected(selected)
            self.assertEqual(top.sizeHint(), stable_size)
            self.assertEqual(top.minimumSizeHint(), QSize(52, 48))
            self.assertEqual(top.layout().contentsMargins(), QMargins(8, 6, 8, 6))
            self.assertEqual(top._buttons["home"].text(), "Home")
            self.assertEqual(window._top_footer_navigation_pane._buttons["settings"].text(), "Settings")
            self.assertEqual(top._buttons[root].text(), ROUTE_BY_ID[root].title)
            self.assertTrue(top._buttons[root].isChecked())
            self.assertFalse(top._buttons[root].isHidden())
            self.assertFalse(top._buttons["home"].isHidden())
            self.assertTrue(top._more_button.isVisible())
            for route_id, button in top._buttons.items():
                self.assertEqual(button.height(), 36)
                if route_id not in (root, "home"):
                    self.assertEqual(button.text(), "")
                if not button.isHidden():
                    self.assertLessEqual(button.geometry().right(), top.rect().right())
            hidden = [route_id for route_id, button in top._buttons.items() if button.isHidden()]
            self.assertEqual([route_id for route_id, _title in top._children["overflow"]], hidden)
            target = next(route_id for route_id in hidden if top._children.get(route_id))
            QTest.mouseClick(top._more_button, Qt.LeftButton)
            self.assertTrue(_wait_until(lambda: top._child_flyout_panel is not None))
            row = top._child_flyout_panel.findChild(QWidget, "galleryCompactNavigationFlyoutRow_" + target)
            self.assertIsNotNone(row)
            QTest.mouseClick(row, Qt.LeftButton, pos=row.rect().center())
            self.assertTrue(_wait_until(lambda: window.current_route == target
                                       and top._child_flyout_panel is not None))
            self.assertTrue(top._buttons[target].isChecked())
            self.assertFalse(top._buttons[target].isHidden())
            self.assertEqual(top._buttons[target].text(), ROUTE_BY_ID[target].title)
            rows = top._child_flyout_panel.findChildren(QWidget, options=Qt.FindDirectChildrenOnly)
            self.assertEqual([row._route_id for row in rows],
                             [route_id for route_id, _title in top._children[target]])
        finally:
            delete_qobject(window)

    def test_top_navigation_uses_native_icon_bar_and_child_flyout(self):
        window = GalleryWindow()
        window.setFixedSize(1440, 900)
        window.show()
        window._navigation_view.setAnimationEnabled(False)
        QApplication.processEvents()
        try:
            window._set_navigation_style(1)
            QApplication.processEvents()
            self.assertEqual(
                window._navigation_view.effectiveDisplayMode(),
                fluentqt.NavigationView.DisplayMode.Top,
            )
            self.assertIs(
                window._navigation_view.mainChromeWidget(),
                window._top_main_navigation_pane,
            )
            self.assertIs(
                window._navigation_view.footerChromeWidget(),
                window._top_footer_navigation_pane,
            )
            self.assertTrue(window._menu_button.isHidden())
            self.assertEqual(window._content_host.geometry().top(), 48)
            self.assertEqual(
                window._top_main_navigation_pane.sizeHint().height(), 48
            )
            self.assertIsInstance(
                window._top_main_navigation_pane, fluentqt.FluentWidget
            )

            foundation = window._top_main_navigation_pane._buttons[
                "foundation"
            ]
            foundation.click()
            QApplication.processEvents()
            self.assertEqual(window.current_route, "foundation")
            popup = window._top_main_navigation_pane._child_flyout
            self.assertIsNotNone(popup)
            self.assertTrue(popup.isVisible())
            panel = window._top_main_navigation_pane._child_flyout_panel
            self.assertIsInstance(panel, fluentqt.FluentWidget)
            rows = panel.findChildren(
                QWidget, options=Qt.FindDirectChildrenOnly
            )
            self.assertEqual(len(rows), 7)
            self.assertTrue(
                all(isinstance(row, fluentqt.FluentWidget) for row in rows)
            )
            self.assertTrue(all(row.height() == 36 for row in rows))

            visible_card = popup.rect().marginsRemoved(
                popup.contentsMargins()
            )
            self.assertEqual(
                panel.geometry(),
                visible_card.marginsRemoved(QMargins(3, 4, 3, 4)),
            )
            entrance = popup.findChild(
                QPropertyAnimation,
                "galleryTopNavigationFlyoutEntranceAnimation",
                Qt.FindDirectChildrenOnly,
            )
            self.assertIsNotNone(entrance)
            motion = window._top_main_navigation_pane.theme_tokens()[
                "animation"
            ]
            self.assertEqual(
                entrance.duration(), int(motion["duration"]["fast"])
            )
            self.assertEqual(
                entrance.easingCurve(), motion["easing"]["decelerate"]
            )

            _qwait(int(motion["duration"]["fast"]) + 30)
            anchor_top_left = foundation.mapTo(window, QPoint(0, 0))
            visible_geometry = popup.geometry().marginsRemoved(
                popup.contentsMargins()
            )
            self.assertEqual(visible_geometry.left(), anchor_top_left.x())
            self.assertEqual(
                visible_geometry.top(),
                anchor_top_left.y() + foundation.height() + 8,
            )

            window._set_navigation_style(0)
            QApplication.processEvents()
            self.assertIs(
                window._navigation_view.mainChromeWidget(),
                window._main_navigation_pane,
            )
            self.assertIs(
                window._navigation_view.footerChromeWidget(),
                window._footer_navigation_pane,
            )
            self.assertTrue(window._menu_button.isEnabled())
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_top_to_left_navigation_releases_compact_density_after_animation(self):
        window = GalleryWindow(startup_visuals=False)
        window.setFixedSize(1440, 900)
        window.show()
        window._navigation_view.setAnimationEnabled(True)
        QApplication.processEvents()
        try:
            window._set_navigation_style(1)
            _qwait(300)
            window._set_navigation_style(0)
            self.assertTrue(window._main_navigation_pane._compact)
            _qwait(500)
            self.assertEqual(
                window._navigation_view.effectiveDisplayMode(),
                fluentqt.NavigationView.DisplayMode.Left,
            )
            self.assertTrue(window._navigation_view.isPaneOpen())
            self.assertEqual(
                window._main_navigation_pane.geometry().x(), 0
            )
            self.assertFalse(window._main_navigation_pane._compact)
            self.assertFalse(window._footer_navigation_pane._compact)
            self.assertTrue(window._main_navigation_pane._tree.isVisible())
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_compact_navigation_maps_children_and_opens_native_flyout(self):
        window = GalleryWindow()
        window.setFixedSize(800, 900)
        window.show()
        window._navigation_view.setAnimationEnabled(False)
        QApplication.processEvents()
        try:
            self.assertEqual(
                window._navigation_view.effectiveDisplayMode(),
                fluentqt.NavigationView.DisplayMode.LeftCompact,
            )
            window.navigate("button", animated=False)
            QApplication.processEvents()
            pane = window._main_navigation_pane
            self.assertTrue(pane._compact)
            _qwait(300)
            self.assertAlmostEqual(
                float(
                    pane._tree.property(
                        "galleryCompactVisualProgress"
                    )
                ),
                1.0,
                places=2,
            )
            self.assertAlmostEqual(
                float(
                    window._footer_navigation_pane._tree.property(
                        "galleryCompactVisualProgress"
                    )
                ),
                1.0,
                places=2,
            )
            category_index = pane._route_items["basic-input"].index()
            category_rect = pane._tree.visualRect(category_index)
            help_position = category_rect.center()
            help_event = QHelpEvent(
                QEvent.Type.ToolTip,
                help_position,
                pane._tree.viewport().mapToGlobal(help_position),
            )
            QApplication.sendEvent(pane._tree.viewport(), help_event)
            self.assertIsNotNone(pane._compact_tooltip)
            self.assertEqual(pane._compact_tooltip.text(), "Basic input")
            self.assertTrue(pane._compact_tooltip.isVisible())
            old_tip = pane._compact_tooltip
            pane._tree.viewport().repaint()
            QApplication.processEvents()
            self.assertTrue(shiboken6.isValid(old_tip))
            self.assertIs(pane._compact_tooltip, old_tip)
            anchor = old_tip.parentWidget()
            self.assertEqual(
                anchor.mapToGlobal(anchor.rect().center()),
                pane._tree.viewport().mapToGlobal(category_rect.center()),
            )
            delete_qobject(old_tip.parentWidget())
            self.assertFalse(shiboken6.isValid(old_tip))
            QApplication.sendEvent(pane._tree.viewport(), QEvent(QEvent.Type.Leave))
            QApplication.sendEvent(pane._tree.viewport(), help_event)
            self.assertIsNot(pane._compact_tooltip, old_tip)
            self.assertTrue(pane._compact_tooltip.isVisible())
            QApplication.sendEvent(
                pane._tree.viewport(), QEvent(QEvent.Type.Leave)
            )
            _qwait(180)
            self.assertFalse(pane._compact_tooltip.isVisible())

            activated_routes: list[str] = []
            pane.routeActivated.connect(activated_routes.append)
            pane._tree.setCurrentIndex(
                pane._route_items["home"].index()
            )
            pane._tree.setFocus()
            QTest.keyClick(pane._tree, Qt.Key.Key_Down)
            _qwait(20)
            self.assertEqual(activated_routes[-1], "foundation")

            window.navigate("button", animated=False)
            QApplication.processEvents()
            self.assertEqual(
                pane._tree.currentIndex().data(Qt.UserRole + 1),
                "basic-input",
            )
            pane.setProperty("fluentNavPaneFloating", True)
            QApplication.processEvents()
            self.assertTrue(pane._surface_visible)
            pane._activate_index(category_index)
            QApplication.processEvents()
            self.assertIsNone(pane._compact_flyout)
            self.assertTrue(pane._tree.isExpanded(category_index))
            pane.setProperty("fluentNavPaneFloating", False)
            pane._tree.collapse(category_index)
            QApplication.processEvents()
            self.assertFalse(pane._surface_visible)

            footer = window._footer_navigation_pane
            footer.setProperty("fluentNavPaneFloating", True)
            QApplication.processEvents()
            self.assertTrue(footer._surface_visible)
            self.assertTrue(
                footer._tree.property("fluentPreserveParentSurface")
            )
            self.assertTrue(
                footer._tree.viewport().property(
                    "fluentPreserveParentSurface"
                )
            )
            footer.setProperty("fluentNavPaneFloating", False)
            QApplication.processEvents()
            self.assertFalse(footer._surface_visible)

            pane._activate_index(category_index)
            QApplication.processEvents()
            popup = pane._compact_flyout
            self.assertIsNotNone(popup)
            self.assertTrue(popup.isVisible())
            rows = pane._compact_flyout_panel.findChildren(
                QWidget, options=Qt.FindDirectChildrenOnly
            )
            self.assertEqual(
                len(rows), len(entries_for_category("basic-input"))
            )
            rows[0].activated.emit("button")
            QApplication.processEvents()
            self.assertEqual(window.current_route, "button")
            self.assertIsNone(pane._compact_flyout)
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_minimal_navigation_keeps_categories_open_and_dismisses_leaves(self):
        window = GalleryWindow(startup_visuals=False)
        window.setFixedSize(520, 760)
        window.show()
        window._navigation_view.setAnimationEnabled(False)
        QApplication.processEvents()
        try:
            self.assertEqual(
                window._navigation_view.effectiveDisplayMode(),
                fluentqt.NavigationView.DisplayMode.LeftMinimal,
            )
            window._toggle_navigation_pane()
            QApplication.processEvents()
            self.assertTrue(window._navigation_view.isPaneOpen())

            pane = window._main_navigation_pane
            category_index = pane._route_items["layout"].index()
            pane._activate_index(category_index)
            QApplication.processEvents()

            self.assertEqual(window.current_route, "layout")
            self.assertTrue(window._navigation_view.isPaneOpen())
            self.assertTrue(pane._tree.isExpanded(category_index))

            pane._activate_index(pane._route_items["card"].index())
            QApplication.processEvents()

            self.assertEqual(window.current_route, "card")
            self.assertFalse(window._navigation_view.isPaneOpen())
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_settings_navigation_icon_uses_native_rotation_feedback(self):
        window = GalleryWindow()
        window.show()
        QApplication.processEvents()
        try:
            footer = window._footer_navigation_pane
            rotations: list[float] = []
            footer._settings_rotation_animation.valueChanged.connect(
                lambda value: rotations.append(float(value))
            )
            footer._activate_index(footer._item.index())
            self.assertEqual(window.current_route, "settings")
            self.assertTrue(
                _wait_until(
                    lambda: any(value > 0.0 for value in rotations),
                    timeout_ms=1000,
                )
            )
            self.assertTrue(
                _wait_until(
                    lambda: abs(footer._settings_icon_rotation) <= 0.005,
                    timeout_ms=1500,
                )
            )
            self.assertAlmostEqual(
                footer._settings_icon_rotation, 0.0, places=2
            )
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_component_page_matches_native_content_sections(self):
        window = GalleryWindow()
        window.show()
        window.navigate("button", animated=False)
        QApplication.processEvents()
        try:
            _index, page = window._pages["button"]
            labels = tuple(
                label.text() for label in page.findChildren(fluentqt.Label)
            )
            for heading in ("Button", "Overview", "Use", "Live examples", "Category"):
                with self.subTest(heading=heading):
                    self.assertIn(heading, labels)
            self.assertNotIn("C++ Gallery is the contract", labels)
            self.assertEqual(page.findChildren(fluentqt.Breadcrumb), [])
            self.assertEqual(
                len(page._gallery_sample_cards),
                len(ENTRY_BY_ROUTE_ID["button"].samples),
            )
            for card in page._gallery_sample_cards:
                self.assertEqual(
                    card._gallery_source_expander.headerText(),
                    "Source code",
                )
                self.assertEqual(
                    card._gallery_preview_surface.appearance(),
                    fluentqt.Card.Appearance.LayerAlt,
                )
            reference = page._gallery_reference_card
            self.assertEqual(
                reference.findChild(
                    fluentqt.Label, "galleryComponentReferenceImport"
                ).text(),
                "import fluentqt",
            )
            self.assertEqual(
                reference.findChild(
                    fluentqt.Label, "galleryComponentReferenceType"
                ).text(),
                "fluentqt.Button",
            )
            self.assertEqual(
                reference.findChild(
                    fluentqt.Label, "galleryComponentReferenceModule"
                ).text(),
                "fluentqt.basicinput",
            )
            reference_text = "\n".join(
                label.text()
                for label in reference.findChildren(fluentqt.Label)
            )
            self.assertNotIn(".h", reference_text)
            self.assertNotIn("fluent::", reference_text)
            self.assertNotIn("CMake", reference_text)
            category_card = page._gallery_category_card
            self.assertIsInstance(category_card, QFrame)
            self.assertNotIsInstance(category_card, fluentqt.Card)
            self.assertEqual(category_card.objectName(), "galleryEntryCard")
            self.assertEqual(
                category_card.property("galleryTargetRouteId"),
                "basic-input",
            )
            icon_tile = category_card.findChild(QWidget, "galleryIconTile")
            self.assertIsNotNone(icon_tile)
            self.assertEqual(icon_tile.size(), QSize(40, 40))
            self.assertTrue(
                icon_tile.testAttribute(Qt.WA_TransparentForMouseEvents)
            )
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_foundation_pages_match_native_sections_and_full_catalog(self):
        window = GalleryWindow()
        window.show()
        QApplication.processEvents()
        expected_sections = {
            "foundation-qmlplus": ("Bindings", "States", "Animation", "Anchors"),
            "foundation-typography": ("Type ramp", "Use semantic roles"),
            "foundation-color": (
                "Text",
                "Fill & accent",
                "Background & layers",
                "Stroke",
                "System",
                "Charts",
            ),
            "foundation-iconography": ("Complete Regular catalog",),
            "foundation-geometry": (
                "Corner radius",
                "Stroke widths",
                "Use geometry tokens",
            ),
            "foundation-spacing": (
                "Spacing scale",
                "Component padding",
                "Gaps",
                "Control heights",
            ),
        }
        foundation_code_blocks = []
        try:
            for route_id, expected in expected_sections.items():
                with self.subTest(route=route_id):
                    window.navigate(route_id, record_history=False, animated=False)
                    QApplication.processEvents()
                    _index, page = window._pages[route_id]
                    headings = tuple(
                        label.text()
                        for label in page.findChildren(fluentqt.Label)
                        if label.objectName() == "galleryContentSectionHeader"
                    )
                    self.assertEqual(headings, expected)
                    self.assertNotIn("Overview", headings)
                    foundation_code_blocks.extend(
                        page.findChildren(GalleryCodeBlock)
                    )

            # Twelve atomic QMLPlus examples, plus Typography and Geometry.
            self.assertEqual(len(foundation_code_blocks), 14)
            for block in foundation_code_blocks:
                with self.subTest(code_block=block.objectName()):
                    source = block._code
                    tree = ast.parse(source)
                    imports = [
                        node
                        for node in tree.body
                        if isinstance(node, (ast.Import, ast.ImportFrom))
                    ]
                    if imports:
                        self.assertIs(tree.body[0], imports[0])
                    loaded_names = {
                        node.id
                        for node in ast.walk(tree)
                        if isinstance(node, ast.Name)
                        and isinstance(node.ctx, ast.Load)
                    }
                    for imported in imports:
                        for alias in imported.names:
                            self.assertNotEqual(alias.name, "fluentqt")
                            if alias.name == "*":
                                continue
                            local_name = alias.asname or (
                                alias.name
                                if isinstance(imported, ast.ImportFrom)
                                else alias.name.split(".", 1)[0]
                            )
                            self.assertIn(local_name, loaded_names)
                    for statement in ast.walk(tree):
                        if not isinstance(
                            statement,
                            (ast.AnnAssign, ast.Assign, ast.Expr, ast.Return),
                        ):
                            continue
                        if statement.end_lineno is None or (
                            statement.lineno == statement.end_lineno
                        ):
                            continue
                        value = statement.value
                        if not isinstance(value, ast.Call):
                            continue
                        rendered = ast.unparse(statement)
                        self.assertTrue(
                            "\n" in rendered
                            or statement.col_offset + len(rendered)
                            > _DISPLAY_PREFERRED_LINE_LENGTH,
                            "{0} needlessly wraps a short call: {1}".format(
                                block.objectName(), rendered
                            ),
                        )
                    compiled = compile(
                        source,
                        "<{0}>".format(block.objectName()),
                        "exec",
                    )
                    self.assertLessEqual(
                        max(map(len, source.splitlines()), default=0),
                        _DISPLAY_HARD_LINE_LENGTH,
                    )
                    if block.objectName() != "galleryFoundationGeometryCodeBlock":
                        namespace = {
                            "__name__": "fluentqt_foundation_snippet",
                            "fluentqt": fluentqt,
                        }
                        if block.property("galleryRouteId") == "foundation-qmlplus":
                            namespace["panel"] = QWidget()
                        exec(compiled, namespace)
                        for widget in _take_top_level_widgets(namespace):
                            if shiboken6.isValid(widget):
                                widget.close()
                                widget.deleteLater()
                        namespace.clear()
                        QApplication.processEvents()

            geometry_code = next(
                block._code
                for block in foundation_code_blocks
                if block.objectName() == "galleryFoundationGeometryCodeBlock"
            )
            self.assertIn(
                "from PySide6.QtGui import QPen",
                geometry_code,
            )
            self.assertIn("tokens = self.theme_tokens()", geometry_code)
            self.assertIn(
                "fluentqt.Spacing.Border.Focused",
                geometry_code,
            )
            self.assertIn("tokens.colors.strokeFocusOuter", geometry_code)
            self.assertIn("fluentqt.CornerRadius.Control", geometry_code)
            self.assertIn(
                "painter.drawRoundedRect(control_rect, radius, radius)",
                geometry_code,
            )
            self.assertNotIn("class GeometryPreview", geometry_code)
            self.assertNotIn("preview.resize", geometry_code)
            self.assertLessEqual(len(geometry_code.splitlines()), 12)
            self.assertNotIn("colors.stroke_focus_outer", geometry_code)

            _index, typography = window._pages["foundation-typography"]
            ramp = typography.findChild(
                TypographyRampCard, "galleryTypographyTypeRamp"
            )
            self.assertIsNotNone(ramp)
            self.assertEqual(
                tuple(row[1] for row in ramp.ROWS),
                (
                    "Display",
                    "Title Large",
                    "Title",
                    "Subtitle",
                    "Body Large Strong",
                    "Body Large",
                    "Body Strong",
                    "Body",
                    "Caption",
                ),
            )

            _index, iconography = window._pages["foundation-iconography"]
            browser = iconography.findChild(GalleryIconBrowser, "galleryIconBrowser")
            self.assertIsNotNone(browser)
            self.assertEqual(browser.iconCount(), 9558)
            self.assertEqual(browser.visibleIconCount(), browser.iconCount())
            self.assertEqual(
                browser.search.placeholderText(),
                "Search name, 20, U+F109, or paste a lookup...",
            )
            self.assertEqual(browser.pager.numberOfPages(), 45)
            self.assertEqual(browser.pager.selectedPageIndex(), 0)
            self.assertIn("1-216", browser.page_label.text())
            self.assertIn("Page 1 of 45", browser.page_label.text())
            self.assertFalse(browser.page_label.wordWrap())

            records = _load_icon_catalog()
            native_catalog_path = (
                Path(__file__).resolve().parents[4]
                / "res"
                / "icons"
                / "FluentQtIcons.json"
            )
            native_catalog = json.loads(
                native_catalog_path.read_text(encoding="utf-8")
            )
            self.assertEqual(
                {record.name: record.codepoint for record in records},
                native_catalog,
            )
            records_by_name = {record.name: record for record in records}
            access_time_24 = records_by_name["ic_fluent_access_time_24_regular"]
            access_time_20 = records_by_name["ic_fluent_access_time_20_regular"]
            glyphs = _catalog_glyphs_for_size(records, 20)
            self.assertEqual(
                glyphs[access_time_24.codepoint],
                chr(access_time_20.codepoint),
            )
            icon_font = _icon_font(20)
            self.assertEqual(icon_font.family(), "FluentQt Icons")
            self.assertEqual(icon_font.pixelSize(), 20)
            self.assertEqual(
                icon_font.hintingPreference(),
                QFont.HintingPreference.PreferNoHinting
                if sys.platform == "win32"
                else QFont.HintingPreference.PreferVerticalHinting,
            )
            self.assertTrue(
                icon_font.styleStrategy()
                & QFont.StyleStrategy.NoSubpixelAntialias
            )
            self.assertEqual(browser.grid.page_item_count(), 216)
            self.assertEqual(browser.grid._large_glyphs, glyphs)

            browser.search.setText("ruler 20")
            QApplication.processEvents()
            self.assertGreater(browser.visibleIconCount(), 0)
            self.assertLess(browser.visibleIconCount(), browser.iconCount())
            self.assertFalse(browser.showingClosestMatches())

            browser.search.setText("calendar 20")
            QApplication.processEvents()
            exact_calendar_count = browser.visibleIconCount()
            self.assertGreater(exact_calendar_count, 0)
            self.assertFalse(browser.showingClosestMatches())
            browser.search.setText("calender 20")
            QApplication.processEvents()
            self.assertEqual(browser.visibleIconCount(), exact_calendar_count)
            self.assertTrue(browser.showingClosestMatches())

            browser.search.setText("delete 20")
            QApplication.processEvents()
            exact_delete_count = browser.visibleIconCount()
            self.assertGreater(exact_delete_count, 0)
            browser.search.setText("trash 20")
            QApplication.processEvents()
            self.assertEqual(browser.visibleIconCount(), exact_delete_count)
            self.assertTrue(browser.showingClosestMatches())

            browser.search.setText("qz")
            QApplication.processEvents()
            self.assertEqual(browser.visibleIconCount(), 0)
            self.assertFalse(browser.showingClosestMatches())
            browser.search.setText("U+F109")
            QApplication.processEvents()
            self.assertEqual(browser.visibleIconCount(), 1)
            self.assertFalse(browser.showingClosestMatches())
            browser.search.setText("ic_fluent_add_20_regular")
            QApplication.processEvents()
            self.assertEqual(browser.visibleIconCount(), 1)
            self.assertTrue(browser.pagination.isHidden())
            self.assertEqual(browser.pager.numberOfPages(), 1)

            browser.grid.resize(600, browser.grid.heightForWidth(600))
            window.resize(1180, 760)
            QApplication.processEvents()
            hover_position = QPoint(22, 22)
            hover_event = QMouseEvent(
                QEvent.MouseMove,
                QPointF(hover_position),
                QPointF(browser.grid.mapToGlobal(hover_position)),
                Qt.NoButton,
                Qt.NoButton,
                Qt.NoModifier,
            )
            QApplication.sendEvent(browser.grid, hover_event)
            _qwait(360)
            QApplication.processEvents()
            hover_tip = browser.findChild(
                fluentqt.ToolTip, "galleryIconHoverTip"
            )
            self.assertIsNotNone(hover_tip)
            self.assertIn("ic_fluent_add_20_regular", hover_tip.text())
            self.assertIn("U+", hover_tip.text())
            self.assertIn("20 px", hover_tip.text())
            self.assertIn("Click to copy lookup", hover_tip.text())

            QApplication.clipboard().clear()
            QTest.mouseClick(
                browser.grid,
                Qt.LeftButton,
                Qt.NoModifier,
                QPoint(22, 22),
            )
            self.assertEqual(
                QApplication.clipboard().text(),
                'fluentqt.FontIcon("ic_fluent_add_20_regular")',
            )
            self.assertIsNotNone(
                window.findChild(QWidget, "galleryToast")
            )
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_motion_setting_defaults_noops_persists_and_reloads(self):
        self.assertEqual(int(fluentqt.MotionMode.Full), 0)
        self.assertEqual(int(fluentqt.MotionMode.Reduced), 1)
        self.assertEqual(int(fluentqt.MotionMode.Disabled), 2)
        original_motion = fluentqt.current_motion_mode()
        original_theme = fluentqt.current_theme()
        self.addCleanup(fluentqt.set_motion_mode, original_motion)
        self.addCleanup(fluentqt.set_theme, original_theme)
        with TemporaryDirectory() as temporary_dir:
            path = Path(temporary_dir) / "config.ini"
            with (
                patch.object(
                    gallery_settings_module,
                    "persistence_available",
                    return_value=True,
                ),
                patch.object(
                    gallery_settings_module,
                    "config_file_path",
                    return_value=path,
                ),
            ):
                persisted = QSettings(str(path), QSettings.IniFormat)
                persisted.clear()
                persisted.sync()

                first = gallery_settings_module.GallerySettings()
                emitted: list[int] = []
                first.motionModeChanged.connect(emitted.append)
                try:
                    self.assertEqual(
                        first.motion_mode, fluentqt.MotionMode.Full
                    )
                    self.assertEqual(
                        fluentqt.current_motion_mode(),
                        fluentqt.MotionMode.Full,
                    )
                    first.set_motion_mode(fluentqt.MotionMode.Full)
                    self.assertEqual(emitted, [])

                    first.set_motion_mode(fluentqt.MotionMode.Reduced)
                    self.assertEqual(emitted, [1])
                    self.assertEqual(
                        fluentqt.current_motion_mode(),
                        fluentqt.MotionMode.Reduced,
                    )
                    persisted.sync()
                    self.assertEqual(
                        int(persisted.value("settings/motionMode")), 1
                    )
                finally:
                    first._system_theme_poll.stop()
                    first.deleteLater()
                    QApplication.processEvents()

                fluentqt.set_motion_mode(fluentqt.MotionMode.Full)
                reloaded = gallery_settings_module.GallerySettings()
                try:
                    self.assertEqual(
                        reloaded.motion_mode, fluentqt.MotionMode.Reduced
                    )
                    self.assertEqual(
                        fluentqt.current_motion_mode(),
                        fluentqt.MotionMode.Reduced,
                    )
                finally:
                    reloaded._system_theme_poll.stop()
                    reloaded.deleteLater()
                    QApplication.processEvents()

    def test_particle_gpu_request_is_component_owned_not_persisted(self):
        settings = gallery_settings_module.gallery_settings()
        self.assertFalse(hasattr(settings, "particle_acceleration_enabled"))
        backdrop = ParticleBackdrop()
        try:
            self.assertFalse(backdrop.isGpuAccelerationEnabled())
            changes = []
            backdrop.gpuAccelerationEnabledChanged.connect(changes.append)
            backdrop.setGpuAccelerationEnabled(False)
            backdrop.setGpuAccelerationEnabled(True)
            backdrop.setGpuAccelerationEnabled(True)
            self.assertEqual(changes, [True])
            backdrop.setGpuAccelerationEnabled(False)
            self.assertEqual(changes, [True, False])
        finally:
            delete_qobject(backdrop)

    def test_home_particles_restore_update_caps_when_acceleration_changes(self):
        hero = GalleryHomeHero()
        try:
            backdrop = hero.findChild(ParticleBackdrop, "galleryHomeParticles")
            self.assertIsNotNone(backdrop)
            self.assertEqual(backdrop.maximumFrameRate(), 30)
            # The 3D compositor requests acceleration only while it renders the backdrop.
            backdrop.setGpuAccelerationEnabled(True)
            self.assertEqual(backdrop.maximumFrameRate(), 60)
            backdrop.setGpuAccelerationEnabled(False)
            self.assertEqual(backdrop.maximumFrameRate(), 30)
        finally:
            delete_qobject(hero)

    def test_settings_page_matches_native_rows_and_choices(self):
        window = GalleryWindow()
        window.show()
        window.navigate("settings", animated=False)
        QApplication.processEvents()
        try:
            _index, page = window._pages["settings"]
            self.assertEqual(len(page._gallery_settings_rows), 9)
            particles = page.findChild(
                fluentqt.ToggleSwitch, "gallerySettingsHomeParticlesToggle"
            )
            self.assertIsNotNone(particles)
            self.assertEqual(particles.accessibleName(), "Home particle effects")
            settings = window._settings
            spatial = page.findChild(fluentqt.ToggleSwitch, "gallerySettingsSpatialModeToggle")
            self.assertIsNotNone(spatial)
            previous = (settings.spatial_available, settings.spatial_unavailable_reason)
            pending = settings.spatial_availability_pending
            try:
                reason = "Hardware acceleration is unavailable. Using 2D."
                settings.set_spatial_availability(False, reason)
                self.assertFalse(spatial.isEnabled())
                self.assertEqual(spatial.accessibleDescription(), reason)
                self.assertEqual(spatial.parentWidget().toolTip(), reason)
                settings.set_spatial_availability(True)
                if spatial.isEnabled():
                    self.assertEqual(spatial.parentWidget().toolTip(), "")
                else:
                    self.assertIn("Full motion", spatial.parentWidget().toolTip())
            finally:
                settings.set_spatial_availability(*previous)
                settings.spatial_availability_pending = pending
                settings.spatialAvailabilityChanged.emit()
            original_particles = settings.home_particles_enabled
            self.addCleanup(settings.set_home_particles_enabled, original_particles)
            settings.set_home_particles_enabled(True)
            self.assertTrue(particles.isOn())
            self.assertIsNone(page.findChild(
                fluentqt.ComboBox, "gallerySettingsParticleRenderingChoice"
            ))
            particles.setFocus(Qt.OtherFocusReason)
            QTest.keyClick(particles, Qt.Key_Space)
            self.assertFalse(settings.home_particles_enabled)
            _index, home = window._pages["home"]
            self.assertTrue(home._gallery_hero._particles.isHidden())
            self.assertFalse(home._gallery_hero._particles.isAnimating())
            settings.set_home_particles_enabled(True)
            self.assertTrue(particles.isOn())
            self.assertIsNone(
                page.findChild(
                    fluentqt.ComboBox, "gallerySettingsStyleChoice"
                )
            )
            labels = tuple(label.text() for label in page.findChildren(fluentqt.Label))
            for text in (
                "Appearance & behavior",
                "App theme",
                "Accent color",
                "Motion",
                "Home particle effects",
                "Navigation style",
                "Window background effect",
                "App behavior",
                "Close button behavior",
                "Updates",
                "Gallery updates",
            ):
                self.assertIn(text, labels)
            expected_choices = (
                ("Use system setting", "Light", "Dark", "High contrast"),
                ("Full", "Reduced", "Disabled"),
                ("Left", "Top"),
                ("Normal", "Mica", "Acrylic"),
                ("Minimize window", keep_running_choice(), "Quit app"),
            )
            for combo, expected in zip(
                page._gallery_settings_choices, expected_choices
            ):
                self.assertEqual(
                    tuple(combo.itemText(index) for index in range(combo.count())),
                    expected,
                )
            self.assertIsNotNone(
                page.findChild(
                    fluentqt.Button, "gallerySettingsCheckUpdatesButton"
                )
            )

            accent = page._gallery_settings_buttons[0]
            accent._open_flyout()
            QApplication.processEvents()
            accent_flyouts = [
                flyout
                for flyout in window.findChildren(fluentqt.Flyout)
                if flyout.isVisible()
            ]
            self.assertEqual(len(accent_flyouts), 1)
            accent_flyout = accent_flyouts[0]
            self.assertIn(
                "Accent color",
                {
                    label.text()
                    for label in accent_flyout.findChildren(fluentqt.Label)
                },
            )
            swatches = [
                widget
                for widget in accent_flyout.findChildren(QWidget)
                if widget.size() == QSize(30, 30)
                and widget.toolTip().startswith("#")
            ]
            self.assertEqual(len(swatches), 16)
            self.assertTrue(
                {"Custom…", "Reset"}.issubset(
                    {
                        button.text()
                        for button in accent_flyout.findChildren(
                            fluentqt.Button
                        )
                    }
                )
            )
            accent_flyout.close()
            QApplication.processEvents()

            handler = page._gallery_handle_update_result
            handler(
                UpdateResult(
                    status=UpdateStatus.UpdateAvailable,
                    current_version="1.0.0",
                    latest_version="2.0.0",
                    release_url=QUrl("https://example.com/release"),
                    asset_url=QUrl("https://example.com/gallery.exe"),
                )
            )
            self.assertEqual(page._gallery_update_button.text(), "Download")
            self.assertIn("Version 2.0.0 available", page._gallery_update_status.text())
            handler(
                UpdateResult(
                    status=UpdateStatus.UpToDate,
                    current_version="2.0.0",
                )
            )
            self.assertEqual(page._gallery_update_button.text(), "Check again")
            self.assertEqual(page._gallery_update_status.text(), "Latest version 2.0.0")
            handler(
                UpdateResult(
                    status=UpdateStatus.Error,
                    current_version="2.0.0",
                    message="offline",
                )
            )
            self.assertEqual(page._gallery_update_button.text(), "Try again")
            self.assertEqual(page._gallery_update_status.text(), "Update check failed")
            self.assertEqual(page._gallery_update_button.toolTip(), "offline")
            self.assertEqual(compare_versions("v2.0.0", "1.9.9"), 1)
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_snapshot_composites_the_platform_backdrop_fallback(self):
        window = GalleryWindow()
        window.show()
        QApplication.processEvents()
        try:
            window.navigate("expander", record_history=False, animated=False)
            QApplication.processEvents()
            _index, page = window._pages["expander"]
            scroll_bar = page.verticalScrollBar()
            self.assertIsInstance(scroll_bar, fluentqt.ScrollBar)
            overlay_bar = page.findChild(
                fluentqt.ScrollBar,
                "fluentScrollViewFloatingVerticalBar",
            )
            self.assertIsNotNone(overlay_bar)
            overlay_bar.setOpacity(1.0)
            _reset_current_page_scroll(window)
            self.assertEqual(scroll_bar.value(), scroll_bar.minimum())
            self.assertEqual(overlay_bar.opacity(), 0.0)
            _qwait(50)
            QApplication.processEvents()
            self.assertEqual(overlay_bar.opacity(), 0.0)
            with TemporaryDirectory() as temporary_dir:
                output = Path(temporary_dir) / "gallery.png"
                save_snapshot(window, output)
                image = QImage(str(output))
                self.assertFalse(image.isNull())
                self.assertEqual(image.size(), window.size())
                self.assertEqual(image.pixelColor(0, 0).alpha(), 255)
                self.assertEqual(
                    image.pixelColor(image.width() // 2, image.height() // 2).alpha(),
                    255,
                )
        finally:
            window.close()
            window.deleteLater()
            QApplication.processEvents()

    def test_snapshot_fills_logical_canvas_at_retina_dpr(self):
        physical = QImage(160, 80, QImage.Format_ARGB32_Premultiplied)
        physical.setDevicePixelRatio(2.0)
        physical.fill(QColor(210, 35, 45))

        image = _normalize_snapshot_capture(physical, QSize(80, 40))

        self.assertEqual(image.size(), QSize(80, 40))
        self.assertEqual(image.devicePixelRatioF(), 1.0)
        expected = QColor(210, 35, 45)
        self.assertEqual(image.pixelColor(0, 0), expected)
        self.assertEqual(image.pixelColor(79, 39), expected)


    def test_review_file_browser_search_uses_the_effective_theme(self):
        from fluentqt_gallery.native_samples import build_native_sample
        from fluentqt import _fluentqt as native
        from fluentqt.foundation import ThemeTokens
        original = fluentqt.current_theme()
        result = build_native_sample("list-detail-view", "list-detail-file-browser", None)
        panel = result.widget
        search = panel.findChild(fluentqt.LineEdit, "fileBrowserSearch")
        try:
            for theme in (fluentqt.Theme.Light, fluentqt.Theme.Dark, fluentqt.Theme.HighContrast):
                fluentqt.set_theme(theme)
                QApplication.processEvents()
                expected = QColor(panel.theme_tokens().colors.textSecondary)
                actual = QColor(ThemeTokens(native.themeTokensForWidgetForBinding(search)).colors.textTertiary)
                self.assertEqual(actual, expected)
        finally:
            fluentqt.set_theme(original)
            delete_qobject(panel)

    def test_review_full_source_entry_point_does_not_rewrite_literals(self):
        from fluentqt_gallery.samples import PreviewResult
        from fluentqt_gallery.native_source_files import source_files_for_sample
        widget = QWidget()
        source = ("import fluentqt\nfrom PySide6.QtWidgets import QWidget\n"
                  "root = QWidget()\ncaption = '    panel.show()'\n")
        result = PreviewResult(widget, source, ())
        files = source_files_for_sample("tag-input-project-members", result)
        self.assertEqual(len(files), 1)
        code = files[0]["code"]
        self.assertIn("caption = '    panel.show()'", code)
        self.assertIn('if __name__ == "__main__":\n    root.show()', code)
        compile(code, files[0]["name"], "exec")
        self.assertIsNone(source_files_for_sample("a-short-example", result))
        delete_qobject(widget)



class _GalleryTestResult(unittest.TextTestResult):
    def addError(self, test, err):
        super().addError(test, err)
        # A native teardown failure must not swallow the preceding Python error.
        traceback.print_exception(*err, file=self.stream)
        self.stream.flush()


class _GalleryTestRunner(unittest.TextTestRunner):
    resultclass = _GalleryTestResult


def _test_cases(suite):
    for item in suite:
        if isinstance(item, unittest.TestSuite):
            yield from _test_cases(item)
        else:
            yield item


def load_tests(_loader, tests, _pattern):
    """Partition Gallery checks after unittest applies its name filters."""
    group = os.environ.get("FLUENT_QT_GALLERY_TEST_GROUP", "all")
    if group == "all":
        return tests
    isolated = {
        "test_window_builds_all_available_routes_and_sample_cards": "routes",
        "test_all_built_routes_survive_theme_refresh_cycles": "routes",
        "test_gallery_app_is_single_instance_and_reactivates_primary": "single_instance",
    }
    if group != "core" and group not in isolated.values():
        raise ValueError(f"Unknown Gallery test group: {group}")
    if any(not hasattr(PythonGalleryTest, name) for name in isolated):
        raise RuntimeError("The Gallery test partition is stale")
    prefix = f"{PythonGalleryTest.__module__}.{PythonGalleryTest.__qualname__}."
    groups = {prefix + name: target for name, target in isolated.items()}
    return unittest.TestSuite(
        test for test in _test_cases(tests)
        if groups.get(test.id(), "core") == group
    )


if __name__ == "__main__":
    unittest.main(testRunner=_GalleryTestRunner, verbosity=2)
