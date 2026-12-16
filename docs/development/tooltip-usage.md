# Tooltip Usage

> **Status:** Current guide

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › Gallery and site

[← Gallery Control Images](gallery-control-images.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [Project site workflow →](site-workflow.md)
<!-- docs-nav:top:end -->

All hover help shown by Fluent-Qt must use `fluent::status_info::ToolTip`.
Do not present hover help with `QToolTip` or direct call-site uses of
`QWidget::setToolTip()`, because native tooltip styling, placement, animation,
and theme behavior differ across platforms.

Attach hover help with the component helper:

```cpp
fluent::status_info::ToolTip::attach(button, QStringLiteral("Back"));
```

The default placement is above the target and automatically falls back to the
opposite side when screen space is insufficient. Pass `ToolTip::Below`,
`ToolTip::Left`, or `ToolTip::Right` only when the interaction calls for a
specific direction.

For PySide6, use the same attachment on the target widget.

```python
tip = fluentqt.ToolTip.attach(button, "Back")
```

Calling `attach` again updates the same target-owned bubble. Each target keeps
its own placement, theme, font, margins and motion setting. An application can
have one automatic Fluent hint visible at a time. Qt supplies the hover delay.
A new hint replaces the previous one immediately, even during fade-out. A normal
pointer exit still uses the configured hide animation.

- Nonempty attached help takes precedence over an elided Label's automatic
  full text. Clear the attached text to restore the default on the next hover.
- A drag value takes precedence over hover help until the drag ends.
- Attached hints follow the target as its container scrolls. Changing the text,
  font or margins updates placement while the hint is visible. A fully clipped
  target dismisses its hint.
- Slider and RangeSlider show the live thumb position even with tracking off.
  In this mode the value is committed on release. Hiding or disabling a slider
  also ends the drag and commits its last position. Elided text and scroll bar
  details also follow their owners.
- Clearing the text, disabling or hiding the owner, losing the host window,
  or covering the owner with a modal surface dismisses the hint. Hover help
  remains available inside the modal surface and its active child popups.

Library controls with many text-only targets can use the internal
`ToolTipService::setHelp` helper to defer bubble creation until the first help
event. An explicit attachment replaces that pending request. Applications use
`attach` and clear the text to disable help. The target owns the returned
widget, including in PySide6. If the attachment is destroyed first, it clears
its own mirrored Qt text and leaves later application-supplied text intact.
A standalone `ToolTip` shown explicitly by
its caller keeps its own lifetime. Menus, teaching tips, toasts and system tray
messages have separate presentation rules.

Keep `accessibleName` or equivalent accessibility text on icon-only controls;
a tooltip is supplemental help, not the accessible label. Tests for hover help
should send `QEvent::ToolTip` to the target and assert against the attached
`ToolTip`, rather than inspecting a platform-native tooltip window.

<!-- docs-nav:bottom:start -->
---
[← Gallery Control Images](gallery-control-images.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [Project site workflow →](site-workflow.md)
<!-- docs-nav:bottom:end -->
