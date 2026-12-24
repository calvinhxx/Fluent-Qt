"""Static consumer contract for the generated FluentQt type stubs.

This file is checked by mypy in CI; it is not executed as a runtime test.
"""

from typing_extensions import assert_type

from PySide6.QtGui import QColor, QFont
from PySide6.QtWidgets import QWidget

import fluentqt
from fluentqt.basicinput import Button
from fluentqt.navigation import AddressBar
from fluentqt.scrolling import ScrollView
from fluentqt.windowing import BackdropState, TitleBar, Window


fluentqt.prepare_high_dpi_application()
assert_type(fluentqt.__version__, str)
assert_type(fluentqt.__api_version__, str)
assert_type(fluentqt.initialize_resources(), bool)
assert_type(fluentqt.binding_build_info(), dict[str, object])
assert_type(fluentqt.inspect_widget(QWidget()), dict[str, object])
assert_type(fluentqt.current_motion_mode(), fluentqt.MotionMode)
assert_type(fluentqt.motion_policy(), fluentqt.MotionPolicy)
assert_type(fluentqt.current_theme(), fluentqt.Theme)
assert_type(fluentqt.accent_color(), QColor)
assert_type(fluentqt.font_for_role(fluentqt.FontRole.Body), QFont)
assert_type(fluentqt.font_scale(), float)
assert_type(fluentqt.theme_revision(), int)
assert_type(
    fluentqt.theme_uses_dark_appearance(fluentqt.Theme.HighContrast),
    bool,
)
assert_type(fluentqt.set_motion_mode(fluentqt.MotionMode.Reduced), None)
assert_type(fluentqt.set_theme(fluentqt.Theme.HighContrast), None)

motion_policy = fluentqt.motion_policy()
assert_type(motion_policy.mode(), fluentqt.MotionMode)
assert_type(motion_policy.resolvedDuration(250), int)
assert_type(
    motion_policy.shouldAnimate(True, fluentqt.MotionKind.Continuous),
    bool,
)
assert_type(motion_policy.setMode(fluentqt.MotionMode.Full), None)

fluent_widget = fluentqt.FluentWidget()
assert_type(fluent_widget.effective_theme(), fluentqt.Theme)
assert_type(fluent_widget.theme_font(), QFont)
assert_type(fluent_widget.theme_tokens(), fluentqt.ThemeTokens)
assert_type(fluentqt.Icons.Add, str)
assert_type(fluentqt.Typography.Icons.Add, str)
assert_type(fluentqt.IconSize.Standard, int)
assert_type(fluentqt.Spacing.Border.Focused, int)
assert_type(fluentqt.CornerRadius.Control, int)

button = Button("Typed button")
toggle_switch = fluentqt.ToggleSwitch()
assert_type(toggle_switch.visualScale(), float)
assert_type(toggle_switch.setVisualScale(2.0), None)
button.setFluentStyle(Button.ButtonStyle.Accent)
assert_type(fluentqt.bind(button, "enabled", fluent_widget, "enabled"), None)

states = fluentqt.StateGroup()
assert_type(
    states.add("disabled", {button: {"enabled": False}}),
    fluentqt.StateGroup,
)
anchor_spec = fluentqt.anchors(center_in=fluent_widget)
assert_type(anchor_spec, fluentqt.AnchorSpec)
anchor_layout = fluentqt.AnchorLayout(fluent_widget)
anchor_layout.addWidget(button, anchor_spec)

address_bar = AddressBar()
assert_type(address_bar.setLocation("/docs", ["Home", "Documents"]), None)
assert_type(address_bar.address(), str)
assert_type(address_bar.segments(), list[str])
assert_type(address_bar.setChildItems(0, ["Documents"]), None)
assert_type(address_bar.childItems(0), list[str])
assert_type(address_bar.isEditing(), bool)

scroll_view = ScrollView()
scroll_view.setOwnedContentWidget(QWidget())

window = Window()
assert_type(window.titleBar(), TitleBar)
assert_type(window.backdropState(), BackdropState)
