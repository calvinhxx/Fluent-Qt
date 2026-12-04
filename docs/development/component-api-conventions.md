# Component API Conventions

> **Status:** Current guide

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › API, policy, and writing

[Contents](../SUMMARY.md) · [Development index](README.md) · [Technical debt roadmap →](technical-debt-roadmap.md)
<!-- docs-nav:top:end -->

Use these conventions when adding, reviewing, or auditing public Fluent component
APIs under `src/components/**`.

## Scope

- Treat public widgets under `src/components/**` as component API.
- Treat `fluent::FluentElement`, `fluent::QMLPlus`, private headers, design tokens, and
  compatibility helpers as supporting infrastructure unless the task explicitly
  targets them.
- Component foundation infrastructure lives under `src/components/foundation/`. Prefer
  canonical includes such as `components/foundation/FluentElement.h`,
  `components/foundation/QMLPlus.h`, and `components/foundation/overlay/...` in project
  code.
- Fluent is the only visual contract. New components and examples must not add
  a design-language selector, alternate geometry preset, or per-language paint
  branch. Product branding belongs in Fluent Light/Dark semantic tokens.
- Public reusable component APIs use the canonical `fluent` namespace. The
  previous `view::...` component namespace was removed as a deliberate breaking
  migration; do not add `view` namespace aliases, compatibility typedefs, or
  forwarding declarations for new code.
- Before a new public C++ component or non-trivial API ships, record whether it
  is supported by PySide6 in the same release slice or intentionally C++-only.
  A private prototype may precede binding work; an installed public header must
  not create an accidental, undocumented Python parity gap. Follow the
  [PySide6 API compatibility policy](../../bindings/pyside6/API_COMPATIBILITY.md).
- When performing an audit, update [Component API Audit](component-api-audit.md)
  with inventory, findings, intentional deviations, applied fixes, deferred
  follow-ups, and validation notes.
- Run `python3 tools/quality/validate_component_api.py --project-root .` after
  changing an installed component header, generated API catalog entry, or
  focused component-test mapping. The machine-readable compatibility freeze
  list is [component-api-policy.json](component-api-policy.json); a new entry
  requires a documented compatibility reason rather than normalizing a new
  exception into the baseline.

## Inheritance and Ownership

- Public widgets should expose Qt child containment, Fluent theme access, and
  `fluent::QMLPlus` support directly or through an established project base such as
  `fluent::basicinput::Button`.
- Button-like entry surfaces should derive from `fluent::basicinput::Button` when
  they do not require a more specialized Qt base class.
- Views and host components should keep caller-owned content caller-owned. Do
  not move application page choice, item composition, model ownership, or
  navigation routing into a reusable component just to normalize APIs.
- Hosted `QWidget` APIs that record `WidgetOwnership` use these names
  consistently:

  | API | Lifetime contract |
  | --- | --- |
  | `remove*()` / `take*()` | Detach and transfer the widget to the caller without applying the recorded ownership policy. |
  | `release*()` | Apply the recorded policy: destroy `Owned`, detach `Borrowed`, or restore the original parent for `Reparented`. |

  Keep legacy transfer behavior source-compatible; add a distinct `release*()`
  API instead of repurposing an existing removal method.
- Specialized Qt bases are acceptable when they carry essential behavior, such
  as item views, scroll bars, dialogs, or line edits.

## Properties, Setters, and Signals

- `Q_PROPERTY` names should match established Qt conventions and nearby project
  components.
- Getter, setter, and signal names should form an obvious trio, for example
  `value()`, `setValue(...)`, `valueChanged(...)`.
- Boolean getters should communicate state clearly with `is*`, `has*`, `are*`,
  or an established component-specific noun such as `canReorderItems()`.
- Existing noun-style boolean getters may remain for source compatibility, but
  new compatibility aliases should prefer the clearer `is*`, `has*`, or `are*`
  shape when the original name is ambiguous.
- Repeated setter calls with the currently stored value must be no-ops and must
  not emit duplicate changed signals.
- Setter normalization should be explicit in tests when values are clamped,
  snapped, or converted to an empty value.

## Nullable Values

- Invalid Qt values such as `QDate()` and `QTime()` may represent an empty
  selection when that matches WinUI-style picker semantics.
- Empty selection behavior must be visible through public getters and focused
  tests.
- Clearing APIs should be named explicitly, such as `clearDate()`,
  `clearSelectedDate()`, or `clearSelectedTime()`.
- Setting an invalid nullable value should either clear the selection or be
  documented as ignored; tests should cover the chosen behavior.

## Open State

- Components that expose popup, flyout, dropdown, calendar, or pane state should
  provide a clear boolean getter, a command or setter to open/close, and a
  changed signal. Same-window overlays use the state machine in
  [Overlay Behavior](../architecture/overlay-behavior.md): public `isOpen` is
  the logical requested state, not animation-complete and not `QWidget`
  visibility.
- `isOpen()` is the preferred common alias for button-like entry open state when
  a component also keeps a more specific legacy getter such as
  `isDropDownOpen()` or `isCalendarOpen()`.
- Existing specific getters and setters should remain for compatibility unless a
  separate breaking migration explicitly removes them.
- Light-dismiss behavior should be tested separately from programmatic close
  behavior.

## Inherited Qt Interaction Contracts

An unconfigured `Button` starts at `TextOnly`. Assigning its first nonempty
glyph or `QIcon` promotes it to `IconBefore`, preserving legacy icon-only
setter calls and their size hints. `setFluentLayout()` records an explicit
choice even when the value is already `TextOnly`: subsequent icon assignments
must not override that choice. The rule applies to both glyph overloads,
`setIcon()`, the Qt `icon` property, and generic derived buttons. Promotion emits
one `fluentLayoutChanged`; regular icon changes emit `iconChanged`.

`Button::IconAbove` and `Button::IconBelow` append to `ButtonLayout` without
changing the existing numeric values (4 and 5 respectively). They center the
icon above or below the label and include both rows and their token gap in
`sizeHint()`. A missing icon keeps the text-only
size; a missing label omits its row and gap. Font glyphs and `QIcon` share this
geometry. ToggleButton, RepeatButton, DropDownButton, SplitButton,
ToggleSplitButton, CompoundButton and HyperlinkButton support both layouts.
Split/drop-down controls retain their trailing action regions in LTR and RTL;
CompoundButton keeps its description after the title: with IconAbove it follows
the icon/title stack; with IconBelow the title and description precede the icon.
DatePicker/TimePicker and private command presenters keep their specialized
content layouts rather than treating them as generic text/icon buttons.

Standard single-line inputs and Standard buttons share the private
`ControlMetrics_p.h` height calculation: a 32 logical-pixel baseline that grows
for text metrics. A composition such as DataGridToolBar coordinates its child
size policies; do not patch each Gallery sample with fixed heights. Small/Large
buttons, multiline labels, headers, explicit AutoSuggestBox input heights and
wrapping tags keep their documented size semantics.

Unadorned editors and selection fields share `Spacing::Padding::TextFieldHorizontal`
(9 pixels) as their visible horizontal text inset. `ComboBoxHorizontal` keeps
the 11-pixel selector chrome inset that positions the ComboBox chevron.
`contentMargins` horizontal values include the native editor's internal padding;
`LineEditMetricsCompat_p.h` owns that compensation, including zero margins. Additional inherited `QLineEdit::textMargins()` remain caller-owned.
`FieldTextGeometry_p.h` owns the logical field rectangle, while native editor
geometry is adapted without replacing Qt text, cursor, selection or IME painting.
Leading icons, tags and segmented date/time fields retain their explicit spaces.

LineEdit and ComboBox expose one logical trailing-content slot. `setTrailingText`
and `setTrailingWidget` replace each other; the text getter reports only the
configured plain-text suffix, and the widget getter reports only caller-supplied
content. Custom widgets use explicit `WidgetOwnership`; reinstalling the same
widget with a different policy requires `takeTrailingWidget()` first.
`takeTrailingWidget()` always transfers content, while `releaseTrailingWidget()`
applies the recorded policy. Empty text or a null widget clears the slot. Suffixes
never become editor values. Components reserve native chrome and hosted content
before computing the editable rectangle, without writing caller text margins.
Plain suffixes use the Caption typography role and secondary text color. Disabled
fields dim them without changing the value. Custom widgets keep their own fonts.
For inline commands, Button's `textColorRole` selects Primary, Secondary or Accent
on an unfilled, unchecked button; filled, disabled and critical states retain
their contrast colors. Label's Critical role uses the theme's error color.
Application layouts must honor minimum size hints for custom action hit targets;
an explicitly undersized fixed widget cannot preserve arbitrary content sizes.

Text inputs and ComboBox default to a rounded outline with no unfocused
underline. The shared `TextInputFrameState` keeps that default; LineEdit and
TextEdit expose optional custom underline widths. Focus and validation retain
their accent or error feedback. Derived text inputs must honor LineEdit's
widths and `frameVisible` surface contract. `InputFrameTest` checks rendered
defaults across text inputs and composed selectors, including hover, read-only,
disabled, theme, layout direction and display scale.

NumberBox exposes `commitInput()` for consumers that must read the numeric value
before focus-out, including item delegates. Keep model commits in the delegate:
Enter, Tab and focus-out commit current text; Escape cancels. Preserve the model's
EditRole type, and do not route wide integers through a double-valued editor.
Unchanged formatted text must not reduce the stored value's precision.

NumberBox allows empty values by default. In a range containing a finite value,
`setEmptyAllowed(false)` fills an empty field with zero clamped to that range.
The user can still clear the text while editing. Committing a blank or invalid
draft restores the last number. The same policy applies to a nonfinite value
passed to `setValue()`. A required field ignores a range with no finite value.

`SpinButtonPlacementMode::Split` places the decrement button at the leading
edge and the increment button at the trailing edge. It centers the number,
uses `inlineSpinButtonSize` for both buttons and applies `spinButtonRightMargin`
at both ends. Button names, keyboard steps and press-and-hold repeat are shared
with Inline and Compact.

NumberBox includes its header, font and trailing content in its preferred height.
Qt minimum and maximum height constraints apply, including an explicit fixed
height equal to the default. When the header and a line of text cannot fit
together, the input row uses the available height. The header remains its
accessible name fallback and becomes visible again when space permits.
Resizing can reduce the rendered vertical padding and button size. The caller's
content margins and font survive layout changes.

`numericInputOnly` defaults to `false`. Enable it to filter interactive input
to ungrouped decimal or scientific notation, or to arithmetic expression
characters when `acceptsExpression` is enabled. A caller-installed validator
takes precedence. `NumberBox::setValidator(nullptr)` restores the numeric
filter immediately. When legacy code clears the validator through a
`QLineEdit*`, the next input event restores it. Call
`setNumericInputOnly(true)` to restore it before a direct `insert()` or `paste()`
through that base pointer. `commitInput()` applies the normal value and range rules.

- Public components derived from an interactive Qt control must preserve the
  base class's observable input signals with the same meaning and exact-once
  delivery. An event override may call the Qt base implementation or reproduce
  its signal contract explicitly; deliberate hit-zone exceptions must be
  documented and covered by focused pointer tests.

## Selection and Current Item Naming

- Selection APIs should distinguish selected item(s), current item, activation,
  and reorder state.
- Multi-selection must document whether selection is Qt item-view driven or
  component-specific.
- Signals named `activated`, `clicked`, `currentChanged`, or `selectionChanged`
  should match their Qt meaning where practical.
- Public collection views derived from `QAbstractItemView` must preserve the
  inherited `pressed(QModelIndex)` and `clicked(QModelIndex)` signals exactly
  once on valid non-drag pointer paths, even when custom selection visuals,
  release-time selection, or reorder handling intercepts the Qt event chain.
  Component-specific `itemPressed` or `itemClicked` signals supplement those
  inherited signals; they do not replace them.
- Collection views should not own business item composition when model/delegate
  ownership is caller-provided.
- Large item views must scale through `QAbstractItemModel`, views, and delegates.
  Do not create one persistent widget per row or cell, and do not copy model
  data into a second component-owned store merely to style it.

Transfer borrows one flat item model and stores only selected string keys.
Column zero supplies the label and a unique nonempty key in `keyRole` (default
`Qt::UserRole`). Duplicate or empty keys are excluded; changing or removing a
key reconciles membership. Search filters visibility, not membership, and both
move actions honor enabled/selectable flags. Programmatic membership can include
disabled items. `sourceView()` and `targetView()` expose owned views for delegates
and temporary row selection; keep their internal proxy models installed.

TextEdit exposes an unclipped `cursorRect()` in its own widget coordinates.
`cursorRectChanged()` coalesces effective changes after cursor movement, text
layout, viewport resize, and scrolling. Trigger parsing, completion data and
text insertion remain application policy; the Gallery example preserves native
editing focus and suppresses completion during input-method preedit.

## Accessibility

- Every public visible Gallery component must have exactly one entry in the
  [Accessibility Inventory](accessibility-inventory.md). Run
  `python3 tools/quality/validate_accessibility_inventory.py --project-root .`
  after adding, removing, or reclassifying a component.
- New or materially changed visible components follow the
  [Accessibility Contract](accessibility-contract.md): role, caller-owned name
  and description, value/state, keyboard path, real-change events, logical
  children, and platform compatibility are reviewed explicitly.
- A custom-painted interactive surface cannot be treated as accessible merely
  because its root `QWidget` has an `accessibleName`. Use native child controls
  or a private logical adapter; never create one persistent widget per model
  item only to satisfy accessibility.
- Focused semantic tests use the `Contract_Accessibility*` prefix and query
  `QAccessibleInterface`. VisualCheck evidence cannot substitute for roles,
  states, actions, or event/no-op contracts.

## Fix or Defer

- Prefer compatible aliases, missing no-op tests, missing nullable-value tests,
  and documentation updates inside an audit change.
- Do not remove, rename, or repurpose existing public API without a dedicated
  breaking migration proposal.
- Defer overlay open-state unification when modal, light-dismiss, visibility, or
  hosted-content semantics are not yet specified.
- Defer direct menu test expansion if the current change does not touch menu
  behavior; record the follow-up in the audit report.
- Remove obsolete entries from `component-api-policy.json` in the same change
  that adds a notify signal or clearer boolean reader. The validator rejects
  stale entries so the exception inventory can only shrink deliberately.

## Tests and VisualCheck

- Each component should have a focused `tests/components/<category>/Test<Name>.cpp`
  file when it exposes public behavior.
- Inheritance assertions are expected when the public contract depends on a Qt
  base or project base class.
- Signal no-op behavior should be tested for audited setters with changed
  signals.
- Nullable `QDate`, `QTime`, or equivalent empty value semantics should be
  tested directly.
- Visible business copy is owned by the application (`setText`, model roles,
  placeholders). Prefer empty library defaults over hard-coded English marketing
  strings (`InfoBar` title, `CalendarDatePicker` placeholder).
- Do not use Gallery's English-only presentation policy to restrict UILib data
  or force an English locale. Application models, item labels, placeholders,
  `QAction` text and status/error setters must retain caller-provided Unicode.
  Reuse those public interfaces instead of reaching into private child widgets.
- Caller-provided copy follows one `QString` / Python `str` path for every
  language. Do not detect its language, translate it, select a language-specific
  implementation, or replace it on theme/locale changes. A text setter must not
  require a translator or a separate language setting.
- Qt translation is an optional application choice for built-in generic action
  and accessibility defaults (`tr` / `QTranslator`), not a prerequisite for
  setting text. Applications using it install their translator before constructing
  controls; live retranslation is only guaranteed where explicitly supported.
  Scenario-specific status text has a public override: AutoSuggestBox
  exposes initial/paged loading, empty, more-results, retry and load-more text;
  TreeSelect exposes its placeholder and empty-result message.
- Culture-facing calendar/time labels (month names, weekday names, AM/PM) should
  follow `QLocale` / an explicit `setLocale` on the control, not a forced English
  locale inside the library.
- Caption-button tooltips on `fluent::windowing::Window` default to empty; apps
  that want language-specific tips call `setCaptionButtonToolTips(...)`.
- VisualCheck tests must keep the `SKIP_VISUAL_TEST` guard, block with
  `qApp->exec()`, and use project Fluent controls for visible demo UI when
  practical.

<!-- docs-nav:bottom:start -->
---
[Contents](../SUMMARY.md) · [Development index](README.md) · [Technical debt roadmap →](technical-debt-roadmap.md)
<!-- docs-nav:bottom:end -->
