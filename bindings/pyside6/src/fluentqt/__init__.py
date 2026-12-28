"""PySide6 bindings for FluentQt.

Importing this package does not create a QApplication or change global theme
state. Call ``prepare_high_dpi_application()`` before constructing the
application and ``initialize_resources()`` afterwards.
"""

from PySide6 import QtCore as _QtCore
from PySide6 import QtGui as _QtGui
from PySide6 import QtWidgets as _QtWidgets

# Python 3.8+ does not search PATH for extension dependencies on Windows.
# Keep optional renderers' Qt DLLs discoverable without importing their Python modules
# (or changing the dependency/import contract of a 2D-only package).
import sys as _sys
if _sys.platform == "win32":
    import os as _os
    from pathlib import Path as _Path
    if any(_Path(__file__).with_name(name).is_file()
           for name in ("spatial.py", "qmlbridge.py")):
        _spatial_dll_directory = _os.add_dll_directory(str(_Path(_QtCore.__file__).parent))

from ._fluentqt import (
    bindingBuildInfo,
    initializeResources,
    inspectHitRegionsForBinding,
    inspectWidgetForBinding,
    prepareHighDpiApplication,
)
from .basicinput import (
    Button,
    CheckBox,
    ColorPicker,
    ComboBox,
    CompoundButton,
    DropDownButton,
    FileDropZone,
    HyperlinkButton,
    MultiSelectComboBox,
    TreeSelect,
    RadioButton,
    RangeSlider,
    RatingControl,
    RepeatButton,
    Slider,
    SplitButton,
    ToggleButton,
    ToggleSplitButton,
    ToggleSwitch,
)
from .collections import (
    DataGrid,
    DataGridEditModel,
    DrawerView,
    FileListView,
    Timeline,
    TimeScrubber,
    Transfer,
    FlipView,
    FlowView,
    GridView,
    ListView,
    SelectionMode,
    SplitView,
    SplitViewPaneOptions,
    StackView,
    TreeView,
)
from .date_time import CalendarDatePicker, CalendarView, DatePicker, DateTimeRangePicker, TimePicker
from .design import (
    CornerRadius,
    Icons,
    IconSize,
    Spacing,
    ThemeTokens,
    Typography,
)
from .dialogs_flyouts import (
    CoachMark,
    ContentDialog,
    ContentDialogButton,
    Dialog,
    Flyout,
    Popup,
    TeachingTip,
)
from .foundation import (
    DiagnosticSession,
    AnchorEdge,
    AnchorLayout,
    AnchorSpec,
    BindingMode,
    BindingHandle,
    FluentWidget,
    FontIcon,
    FormController,
    FontRole,
    MotionKind,
    MotionMode,
    MotionPolicy,
    StateGroup,
    Theme,
    accent_color,
    accentColor,
    anchors,
    bind_managed,
    bind_computed,
    set_behavior,
    apply_brand_seed,
    apply_dtcg_tokens,
    apply_theme_overrides,
    set_widget_theme_overrides,
    widget_theme_overrides,
    widget_theme_tokens,
    apply_user_theme,
    applyUserTheme,
    bind,
    current_motion_mode,
    currentMotionMode,
    current_theme,
    currentTheme,
    derive_brand_overrides,
    export_dtcg_tokens,
    font_scale,
    font_for_role,
    fontScale,
    fontForRole,
    motion_policy,
    oklch_contrast_ratio,
    oklch_tonal_scale,
    parse_dtcg_overrides,
    reset_theme_tokens,
    resetThemeTokens,
    set_accent_color,
    set_font_scale,
    set_motion_mode,
    set_theme,
    setAccentColor,
    setFontScale,
    setMotionMode,
    setTheme,
    theme_revision,
    themeRevision,
    theme_uses_dark_appearance,
    themeUsesDarkAppearance,
)
from .charts import ChartValidationResult, ChartData, ChartModel, ChartOption, ChartView, LineChart, AreaChart, BarChart, HorizontalBarChart, PieChart, DonutChart, ScatterChart, Sparkline, HeatMapData, HeatMapModel, HeatMapOption, HeatMapChart
from .layout import Accordion, Card, DataGridToolBar, Divider, Expander, Field, FlexItemOptions, FlexLayout, ListDetailView
from .layout import PropertyDefinition, PropertyPanel, SettingCard, SettingGroup
from .menus_toolbars import (
    CommandBar,
    CommandBarFlyout,
    CommandPalette,
    FluentMenu,
    FluentMenuBar,
    FluentMenuItem,
)
from .navigation import (
    AddressBar,
    Breadcrumb,
    BreadcrumbItem,
    NavigationView,
    Pivot,
    PivotItem,
    SelectorBar,
    SelectorBarItem,
    Stepper,
    StepperItem,
    StackContentHost,
    TabView,
    TabViewItem,
)
from .scrolling import (
    AnnotatedScrollBar,
    AnnotatedScrollBarLabel,
    ImageViewer,
    PipsPager,
    ScrollBar,
    ScrollView,
    ScrollViewZoomAwareWidget,
    WidgetOwnership,
)
from .status_info import (
    Avatar,
    InfoBadge,
    InfoBar,
    ProgressBar,
    ProgressRing,
    SplashScreen,
    Shimmer,
    ThoughtChain,
    ThoughtStep,
    Toast,
    ToolTip,
)
from .textfields import (
    AutoSuggestBox,
    TagInput,
    CodeBlock,
    DiffView,
    EditingCommandRouter,
    Label,
    LineEdit,
    MarkdownView,
    PromptAttachment,
    PromptComposer,
    NumberBox,
    PasswordBox,
    TextEdit,
)
from .windowing import (
    BackdropBackend,
    BackdropCapabilities,
    BackdropEffect,
    BackdropFidelity,
    BackdropState,
    BackdropSurfaceMode,
    TitleBar,
    Window,
)

__version__ = str(bindingBuildInfo()["fluentqt_version"])
__api_version__ = ".".join(__version__.split(".")[:2])


def prepare_high_dpi_application():
    """Apply FluentQt's pre-QApplication high-DPI settings."""
    prepareHighDpiApplication()


def initialize_resources():
    """Initialize the fonts, icons, and other compiled FluentQt resources."""
    return initializeResources()


def binding_build_info():
    """Return the FluentQt and Qt versions used to compile this extension."""
    return dict(bindingBuildInfo())


def inspect_hit_regions(widget):
    """Return local pointer regions for a widget without synthesizing clicks."""
    if not isinstance(widget, _QtWidgets.QWidget):
        raise TypeError("widget must be a QWidget")
    return dict(inspectHitRegionsForBinding(widget))


def inspect_widget(
    widget,
    *,
    minimum_hit_area=(24, 24),
    spacing_grid=4,
    check_clipped_text=True,
    check_accessibility_names=True,
    check_hit_areas=True,
    check_focus_order=True,
    check_duplicate_actions=True,
    check_nested_scrolling=True,
    check_layout_grid=False,
):
    """Return a read-only, versioned quality report for a visible widget tree."""

    if not isinstance(widget, _QtWidgets.QWidget):
        raise TypeError("widget must be a QWidget")
    if isinstance(minimum_hit_area, _QtCore.QSize):
        minimum_width = minimum_hit_area.width()
        minimum_height = minimum_hit_area.height()
    elif isinstance(minimum_hit_area, (tuple, list)) and len(minimum_hit_area) == 2:
        minimum_width, minimum_height = minimum_hit_area
    else:
        raise TypeError("minimum_hit_area must be QSize or (width, height)")
    if (
        not isinstance(minimum_width, int)
        or isinstance(minimum_width, bool)
        or not isinstance(minimum_height, int)
        or isinstance(minimum_height, bool)
    ):
        raise TypeError("minimum_hit_area values must be integers")
    if not isinstance(spacing_grid, int) or isinstance(spacing_grid, bool):
        raise TypeError("spacing_grid must be an integer")
    if minimum_width < 1 or minimum_height < 1:
        raise ValueError("minimum_hit_area values must be positive")
    if spacing_grid < 1:
        raise ValueError("spacing_grid must be positive")

    checks = {
        "check_clipped_text": check_clipped_text,
        "check_accessibility_names": check_accessibility_names,
        "check_hit_areas": check_hit_areas,
        "check_focus_order": check_focus_order,
        "check_duplicate_actions": check_duplicate_actions,
        "check_nested_scrolling": check_nested_scrolling,
        "check_layout_grid": check_layout_grid,
    }
    if not all(isinstance(value, bool) for value in checks.values()):
        raise TypeError("Inspector check options must be bool values")
    return dict(
        inspectWidgetForBinding(
            widget,
            minimum_width,
            minimum_height,
            spacing_grid,
            check_clipped_text,
            check_accessibility_names,
            check_hit_areas,
            check_focus_order,
            check_duplicate_actions,
            check_nested_scrolling,
            check_layout_grid,
        )
    )


__all__ = [
    "DiagnosticSession",
    "Accordion",
    "AddressBar",
    "AnchorEdge",
    "AnchorLayout",
    "AnchorSpec",
    "BindingHandle",
    "bind_managed",
    "bind_computed",
    "set_behavior",
    "BackdropBackend",
    "BackdropCapabilities",
    "BackdropEffect",
    "BackdropFidelity",
    "BackdropState",
    "BackdropSurfaceMode",
    "AnnotatedScrollBar",
    "AnnotatedScrollBarLabel",
    "AutoSuggestBox",
    "TagInput",
    "CodeBlock",
    "DiffView",
    "MarkdownView",
    "PromptAttachment",
    "PromptComposer",
    "Avatar",
    "Breadcrumb",
    "BreadcrumbItem",
    "Button",
    "BindingMode",
    "CalendarDatePicker",
    "CalendarView",
    "Card",
    "ChartData",
    "ChartModel",
    "ChartOption",
    "ChartValidationResult",
    "ChartView",
    "LineChart",
    "AreaChart",
    "BarChart",
    "HorizontalBarChart",
    "PieChart",
    "DonutChart",
    "ScatterChart",
    "Sparkline",
    "HeatMapData",
    "HeatMapModel",
    "HeatMapOption",
    "HeatMapChart",
    "CheckBox",
    "ColorPicker",
    "ComboBox",
    "CommandBar",
    "CommandBarFlyout",
    "CommandPalette",
    "CoachMark",
    "CompoundButton",
    "ContentDialog",
    "ContentDialogButton",
    "CornerRadius",
    "DatePicker",
    "DateTimeRangePicker",
    "DataGrid",
    "DataGridEditModel",
    "DataGridToolBar",
    "PropertyDefinition",
    "PropertyPanel",
    "Dialog",
    "Divider",
    "DrawerView",
    "FileListView",
    "Timeline",
    "TimeScrubber",
    "Transfer",
    "DropDownButton",
    "FileDropZone",
    "EditingCommandRouter",
    "Expander",
    "Field",
    "FlexItemOptions",
    "FlexLayout",
    "ListDetailView",
    "FontIcon",
    "FormController",
    "FontRole",
    "MotionKind",
    "MotionMode",
    "MotionPolicy",
    "FlipView",
    "FlowView",
    "Flyout",
    "FluentMenu",
    "FluentMenuBar",
    "FluentMenuItem",
    "FluentWidget",
    "GridView",
    "HyperlinkButton",
    "ImageViewer",
    "InfoBadge",
    "InfoBar",
    "Icons",
    "IconSize",
    "Label",
    "LineEdit",
    "ListView",
    "MultiSelectComboBox",
    "TreeSelect",
    "NumberBox",
    "NavigationView",
    "PasswordBox",
    "TextEdit",
    "Pivot",
    "PivotItem",
    "PipsPager",
    "Popup",
    "ProgressBar",
    "ProgressRing",
    "SplashScreen",
    "RadioButton",
    "RangeSlider",
    "RatingControl",
    "RepeatButton",
    "ScrollBar",
    "ScrollView",
    "ScrollViewZoomAwareWidget",
    "SelectorBar",
    "SelectorBarItem",
    "SettingCard",
    "SettingGroup",
    "Stepper",
    "StepperItem",
    "SelectionMode",
    "Slider",
    "SplitButton",
    "Shimmer",
    "SplitView",
    "SplitViewPaneOptions",
    "Spacing",
    "StackView",
    "StackContentHost",
    "StateGroup",
    "TabView",
    "TabViewItem",
    "TeachingTip",
    "Theme",
    "ThemeTokens",
    "ThoughtChain",
    "ThoughtStep",
    "TimePicker",
    "TitleBar",
    "ToggleButton",
    "ToggleSplitButton",
    "ToggleSwitch",
    "Toast",
    "ToolTip",
    "TreeView",
    "Typography",
    "Window",
    "WidgetOwnership",
    "__api_version__",
    "__version__",
    "accent_color",
    "accentColor",
    "anchors",
    "apply_theme_overrides",
    "set_widget_theme_overrides",
    "widget_theme_overrides",
    "widget_theme_tokens",
    "apply_brand_seed",
    "apply_dtcg_tokens",
    "apply_user_theme",
    "applyUserTheme",
    "bind",
    "binding_build_info",
    "bindingBuildInfo",
    "current_motion_mode",
    "currentMotionMode",
    "current_theme",
    "currentTheme",
    "derive_brand_overrides",
    "export_dtcg_tokens",
    "font_scale",
    "font_for_role",
    "fontScale",
    "fontForRole",
    "motion_policy",
    "oklch_contrast_ratio",
    "oklch_tonal_scale",
    "parse_dtcg_overrides",
    "initialize_resources",
    "initializeResources",
    "inspect_hit_regions",
    "inspect_widget",
    "prepare_high_dpi_application",
    "prepareHighDpiApplication",
    "reset_theme_tokens",
    "resetThemeTokens",
    "set_accent_color",
    "set_font_scale",
    "set_motion_mode",
    "set_theme",
    "setAccentColor",
    "setFontScale",
    "setMotionMode",
    "setTheme",
    "theme_revision",
    "themeRevision",
    "theme_uses_dark_appearance",
    "themeUsesDarkAppearance",
]

# Generic extensions are optional in a 2D-only source build. Importing their
# Python entry point adds no OpenGL or Quick module dependency.
from ._fluentqt import fluent as _native_for_plugins
if hasattr(_native_for_plugins, "_PluginManager"):
    from .plugins import Plugin, WidgetPlugin, PluginMetadata, PluginContext, PluginManager
    __all__ += ["Plugin", "WidgetPlugin", "PluginMetadata", "PluginContext", "PluginManager"]
del _native_for_plugins
