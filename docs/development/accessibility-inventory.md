# Accessibility Inventory

> **Status:** Living reference

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › API, policy, and writing

[← Accessibility Contract](accessibility-contract.md) · [Contents](../SUMMARY.md) · [Development index](README.md)
<!-- docs-nav:top:end -->

This is the review view of the machine-checked
[accessibility-inventory.json](accessibility-inventory.json). The inventory is
keyed by the canonical Gallery component catalog, so every public visible
component has one classification before release.

## WebView in Gallery

[WebView](../../src/components/webbridge/WebView.h) has a shared Gallery page.
Python, WebAssembly and desktop builds without the native plugin use the
accessible Qt rich text document and local links. In Gallery, verify keyboard
activation of the travel journal's chapter links, focus return and theme/zoom
updates across 100%–200% for all three examples. Use the keyboard to select
**HTML** under **Source code** and check that copying returns the displayed
markup. For native WebView pages with fixed controls, also check
that a fixed toolbar stays in place during keyboard scrolling across the
supported 50%, 100%, and 200% zoom range (covered in automated geometry checks
by `TestWebBridgeNative.cpp`). With the native desktop
plugin enabled, the platform browser supplies the accessibility tree. The host has
a default accessible name and forwards focus to the web surface. The interactive
sample labels the window, uses a native HTML button and announces changes with
`aria-live`. For each platform, review keyboard navigation, text scaling and
screen-reader output in all three sample windows. The [native tests](../../tests/components/webbridge/TestWebBridgeNative.cpp)
check text bounds, contrast mode, reduced motion and runtime changes to
layout direction and font size. Preview tables retain header and data cells.
Screen-reader behavior
requires separate manual review.

## Current baseline

NavigationView mode transitions keep an inline pane inline until it actually
overlaps the content. Switching between Left, Compact, Minimal and Top does
not create a transient drawer surface or light-dismiss input layer. Explicit
Compact/Minimal flyouts retain their surface throughout opening and closing,
including Escape dismissal. `NavigationViewTransitionTest` and the C++/Python
Gallery display-mode sample regressions cover these distinct transitions.
Layout motion uses the standard smooth-start/smooth-end theme curve. Reversing
a running pane transition starts at the currently visible geometry instead of
replacing its endpoint mid-flight. Full, Reduced and Disabled motion policies
remain effective; the transition regression checks each policy explicitly.

`Button::IconAbove` and `Button::IconBelow` change content arrangement and preferred height while
retaining the primary label, accessible role, focus and activation semantics.
The layout also applies to generic toggle, repeat, dropdown, split, compound
and hyperlink buttons. Compound descriptions remain separate from the primary
label, and split/menu targets retain their own action regions. IconBelow places
the compound description between its title and icon. `ButtonIconAboveTest` and `ButtonIconBelowTest`
checks glyph and QIcon placement across themes, sizes, layout directions and
pixel ratios, together with empty content and existing-layout round trips.
The `button-icon-above` and `button-icon-below` Gallery cards and their C++/Python contracts demonstrate
enabled and disabled states with matching displayed source.
Default icon assignment remains visible without an explicit layout call: the
first glyph or QIcon promotes an unconfigured Button to IconBefore and reserves
its width. Explicit TextOnly, including a selection made before setting the
icon, remains text-only. The default-layout regression covers all eight generic
button families, both glyph overloads, direct QIcon and Qt property assignment.
All eight generic button families share horizontal icon/text painting as well
as stacked painting. HyperlinkButton supports before/after and icon-only layouts,
and its hover underline follows the painted text rectangle. SplitButton and
ToggleSplitButton apply inherited rotation, scale and offset within their primary
region. `ButtonIconConfigurationTest` verifies all six layouts with glyphs and
QIcons in Light/Dark and both layout directions, including invisible transforms
in TextOnly. These offscreen checks are not native visual approval.

TreeView uses Fluent row selection and indicator painting instead of the macOS
outer focus ring. The existing platform adapter disables only that native
decoration; keyboard focus, arrow navigation and selection remain active.
The adapter clears Qt's focus-ring attribute consistently on all backends.
`TreeViewTest.Contract_FluentSelectionKeepsKeyboardFocusWithoutNativeOuterRing`
covers the interaction across themes. The Cocoa-only
`GallerySpatialTest.Contract_LiveZoomFooterFocusUsesOnlyFluentChrome` exercises
live zoom to 80% followed by clicking Settings in both 2D and 3D. Native screen
captures cover the composited focus-ring boundary, which is absent from GL
texture captures. These checks do not constitute screen-reader certification.

During elastic scrolling, the selection indicator and pointer hit area move
with the row. The exposed space at either edge has no item target.
`TreeViewTest.SelectionIndicatorAndHitTestingFollowElasticRows` checks both
edges. `TreeViewTest.AnimatedCollapseHitTestingFollowsVisualRows` checks the
indicator and hit area as a preceding branch collapses.

The optional sticky parent uses a keyboard-focusable Fluent button at the top
of the viewport. The title changes in place as the next folder reaches the
top, without resizing the row or changing the scroll range. When aligned
with the actual folder, the button yields pointer and keyboard input to the
tree. Its accessible name includes the full parent title, even when elided.
Keyboard navigation keeps the destination below the pinned row. Activation
scrolls back without changing selection. New scroll input interrupts this
transition, which follows MotionPolicy. The root index is excluded.
See the sticky-parent cases in TestTreeView.cpp.

TreeView uses a Fluent QHeaderView that applications can show with `setHeaderHidden(false)`.
The optional `headerText` caption precedes the column header. The rows and
scroll overlay start below it. With both headers hidden, applications can set
`headerlessTopInset` to zero to place the first row flush against an external
heading. The default inset is two logical pixels. Column-header hit areas,
replacement headers and the last scrollable row have regressions in
`TestTreeView.cpp`. Gallery's `tree-view-column-headers` sample demonstrates
both header arrangements in C++ and Python. The independent `tree-view-projects`
sample shows sibling sorting, check states and numeric alignment. Labeled controls
change the minimum row height, grid lines, alternating colors and editing triggers.
Only Owner and Status allow editing. Selection stays on the same item when the
row height changes. With the built-in delegate, taller content can still expand
the row. Custom delegates provide their own size hints. The built-in
delegate reserves expansion space only in the tree column. Row selection spans
the indentation and column seams. The check indicator uses the same cell bounds
for painting and pointer input in either layout direction. Application-supplied
headers and delegates retain their own rendering.

| Classification | Meaning |
| --- | --- |
| Native | The Qt base class supplies the appropriate role, state, actions, and logical children. |
| Augmented | Native semantics are retained while FluentQt manages additional text or events. |
| Adapter | A private accessible interface represents custom-drawn or composite semantics. |
| Gap | No known inventory contract is open. |
| Not applicable | The component is presentation-only; semantics belong to its containing control. |

All inventoried gaps are closed. `covered` means
there is deterministic repository evidence for the component boundary; it is
not a claim of platform assistive-technology certification.

Control and option-row text share the font-line centering policy in
[TextPaintCompat.h](../../src/compatibility/TextPaintCompat.h). Descenders, accents,
and elision do not add per-label vertical offsets. Isolated selection-count
badges explicitly retain glyph-ink centering. This changes painted text placement;
accessible names, roles, selection state, focus, and hit targets retain their
existing component contracts. `ControlTextAlignment` exercises actual controls
and option delegates at integer and fractional pixel ratios.

Editors and selection fields share the 9 logical-pixel horizontal text inset
in `Spacing::Padding::TextFieldHorizontal`. `LineEditMetricsCompat_p.h` removes
Qt's additional editor padding; explicit content margins, including zero, refer
to the resulting text area. ComboBox uses the same text rectangle in painted
and editable modes, including immediately after padding changes and selection
commits. Repeated indices, model updates and popup selection preserve editor
geometry and caller-owned text margins. LineEdit,
PasswordBox, NumberBox, AutoSuggestBox, empty TagInput, TreeSelect, MultiSelectComboBox
and TextEdit are covered by `InputTextInsetsTest`. Prefix icons, tags and picker
segments retain their own reserved space. These painting changes preserve native
editing, selection, ownership, accessible names and hit targets.

LineEdit and its derived AutoSuggestBox, NumberBox, PasswordBox, and TagInput
default to no unfocused underline (`unfocusedBorderWidth = 0`), while retaining
the 2-pixel accent underline for keyboard/input focus. Their frame painting uses
LineEdit's widths and `frameVisible` switch, including custom input bounds below
headers. Explicit widths remain configurable. Setting `focusedBorderWidth` or `unfocusedBorderWidth` to zero
suppresses the underline in the corresponding state. The shared input-frame
painter draws the background and rounded outline separately from that underline.
`LineEditTest.Contract_ZeroBorderWidthOmitsUnderlineWithoutPaintingTopEdge`
covers both focus states in Light and Dark at integer and fractional pixel ratios.
`LineEditTest.Contract_DerivedInputsHonorInheritedFrameConfiguration` compares
each derived field with LineEdit for default/custom/zero widths, frame visibility,
and header bounds under the same themes, focus states, and pixel ratios.

ComboBox also omits the unfocused underline in both editing modes, including a
read-only editor, while preserving the rounded outline and the accent underline
for focus or an open popup. `ComboBoxSurfaceTest.Contract_UnfocusedFrameOmitsUnderline`
covers Light, Dark, High Contrast, narrow/normal widths and fractional pixel ratios;
`ComboBoxSurfaceTest.Contract_LayoutContainsBoundsAndBothEditorModesShowFocus`
checks focus and open-popup feedback. Accessible roles and input behavior are unchanged.

TextEdit uses the same zero-width unfocused default; its explicit focused and
unfocused width settings and `frameVisible` remain effective. The shared
`TextInputFrameState` also defaults to zero, so a new caller does not silently
restore the old underline. `InputFrameTest` renders the text inputs, both ComboBox
and TreeSelect modes, MultiSelectComboBox, and date/time picker entries under
Light/Dark/High Contrast, LTR/RTL, normal/narrow widths and four pixel ratios.
Rest, hover, read-only and disabled states are checked separately from focus
and validation. `TextEditTest.Contract_FrameWidthsControlOnlyTheUnderline`
covers explicit widths and frame visibility. The Python binding regression
checks the same native defaults and visible resting edges.

LineEdit and its derived fields, plus both ComboBox editing modes, support one
logical trailing text or widget slot. Suffix text is a non-focusable label and
does not enter the editor value, selection, validation or clipboard text. Custom
widgets keep their own focus policy and accessible name; disabled hosts disable
their children, while read-only fields leave application actions available.
Clear-action names and focus policies are configurable without changing their
existing defaults. AutoSuggestBox preserves physical Left/Right query positions
and adds logical Leading/Trailing positions. The trailing-content tests cover
native action coexistence, headers, RTL, inherited chrome, keyboard exit,
replacement and ownership. Gallery demonstrates units and actions at
`line-edit-trailing-content`, a size unit at `combobox-editable`, and an inline
loading/count indicator at `auto-suggest-box-async`. AutoSuggestBox owns a single
non-focusable loading indicator in its input; the popup keeps status text and
retry/paging actions. Cancel, disable, read-only and teardown stop that indicator.
Inline actions retain a 24-pixel target even with 12-pixel icons and captions.
The three examples wrap their field columns at narrow widths and preserve RTL order.
ComboBox's accessible adapter enumerates actual editor and trailing-content
children rather than Qt's unused fallback popup. It preserves the ComboBox role,
field name/value and open-menu actions, and reports the Fluent popup's expanded
state and controller relation. Its focusable option list has a translated name.
Tests verify hosted action names, focus and popup
state in editable and non-editable modes; native screen-reader certification is
still a separate platform review.

## Hierarchical selection

`TreeSelect` exposes a ComboBox role, selected full paths, expanded/read-only
state and a show-menu action. Its input has one pointer target; the trailing
chevron is decorative rather than a second button. It composes native text input, TagInput removal
buttons and the existing TreeView, retaining hierarchy and check-state semantics.
The source model stays caller-owned; its values are never edited by selection.
The empty-result message is caller-configurable through `setEmptyText`; the same
text is exposed by the visible empty-state label.
Up/Down browse, Enter selects, Escape dismisses and Tab exits without selecting.
IME preedit does not filter or activate rows. The `tree-select` project-team
sample shares its behavior across C++, PySide6 and WebAssembly. Automated event
checks do not certify physical input methods or native screen readers.

On the pinned WebAssembly backend, the runtime reuses bounded visible-row
proxies for lists and trees. Qt-owned DOM nodes retain listbox/option or tree/treeitem
roles, selection, disabled and check states, row positions and the current item.
Selection-model updates refresh these states; reset and dismissal clear stale
active-descendant references. Popup relations follow the explicit accessible
Controller relation or owning presentation model; unrelated navigation trees
never attach themselves to the focused input. Browser tests inspect Chromium's
accessibility tree for selected and disabled options, including late activation.
Keyboard and composition events continue through Qt's native editor bridge.
The active input is created independently of the tree popup, which is created
on first opening. Mode changes retain selected values without exposing a hidden
second editor. Model updates keep selection synchronous and batch tree refreshes.
For large trees, rapid typed queries are coalesced; keyboard navigation and
confirmation apply the latest query first. Programmatic search remains immediate.
Custom input fonts determine the minimum control height. Shared single-line
control metrics include the native editor's vertical inset and positive leading,
so 18, 28, and 36 pixel fonts keep matching editor and selector heights without
clipping the text.

## Tagged member input

`TagInput` extends the AutoSuggestBox editable-text interface and exposes each
selected value as a label with a dedicated native removal Button. Pointer clicks
on the label focus its tag without deleting it; only the 24-pixel close target
removes the value. Its accessible bounds match that close target. Keys distinguish equal labels. Empty
Backspace moves focus to the previous tag before deletion; Left/Right and Tab
preserve the native focus path. Space and Enter activate the focused removal
button without inserting query text. Read-only values expose labels without removal
actions. Adding, reordering or renaming values retains existing tag widgets and
accessible identities; read-only changes hide removal actions without rebuilding
the tags. Batch token resolution updates the selection once. Qt owns IME preedit
and replacement ranges; preedit does not submit a
value, navigate suggestions, or remove a tag. A focused tag forwards composition
to the native editor and preserves its cursor rectangle. A standalone Space text
commit activates removal only outside composition. Focus returns after
the native commit finishes, unless the application moved it elsewhere. The `tag-input` Gallery sample
uses the same control in C++, PySide6 and WebAssembly. Injected IME event tests
and browser semantic checks remain distinct from physical input-method and
screen-reader acceptance.

## Adaptive list and detail

`ListDetailView` is a presentation container with native QWidget children. At
widths below `compactThreshold` it exposes only the current pane; wide mode shows
both, mirrored in RTL. Content widgets keep their identity, selection, document,
and scroll state. If switching hides the focused control, focus returns to the
last usable control in the destination, or its first tab stop. The application
can observe that transfer without a transient focus visit outside the container.
It supplies accessible names and a back control; the Gallery file browser includes
the keyboard-focusable **Files** button. No transition animation is required.

The file browser includes modified dates in accessible row names. Its search,
new-file and save actions are named, and returning with **Files** restores list
focus. Draft status is expressed in text as well as a status dot. The embedded
`TextEdit` keeps its native editing surface when its frame is hidden and its
height is assigned by the parent layout; selection and undo stay native.

`TestListDetailView.cpp` covers threshold geometry, focus, child lifetime,
selection, scrolling, text selection, and undo through repeated switches. The
The `list-detail-view` Gallery route exercises the same native component in C++,
PySide6, and WebAssembly. Native screen-reader acceptance remains a manual check.

`FlexLayout` is a non-visual `QLayout` geometry manager (`flex-layout`); child
widgets remain standard `QWidget` children with their own native accessible roles
and keyboard focus order. A single row or column reports the height that
word-wrapped children need at the available width. `TestFlexLayout.cpp` checks
that following controls start below the text, along with ordering, wrapping,
alignment, and hidden-item skipping.

## DataGrid filters and columns

`DataGridToolBar` composes named native inputs, multi-selection controls and
Fluent menus. Its column menu provides keyboard alternatives to header drag
reordering, exposes checked visibility/pinning state, and prevents hiding the
last visible column. The Columns trigger describes the visible column order and
pinned columns to assistive technology. The Gallery's view-name editor and
saved-view selector expose separate accessible names. Save, Restore and
Delete use named buttons. The example tracks selections by project ID
independently of saved views. The summary counts hidden selections.
Changing the selection resets the Include hidden checkbox so priority edits
default to visible selections. Clear selection also forgets hidden rows.
The Qt 6.9.3 WebAssembly adapter mirrors a button's
disabled state to its HTML element on show and on state changes. The browser
test checks that Restore becomes available after saving a view and is disabled
again after deleting it. `TestDataGridToolBar.cpp` covers search semantics,
named view round trips, repeated menu actions, borrowed-grid lifetime,
filter notifications and narrow/RTL layout. Toolbar controls share a 32 px height, growing together
for larger text, and keep their state when wrapping. Multi-select popups align
their visible card to the trigger's leading edge with an 8 px gap; RTL, upward
placement, and window-edge clamping are covered by geometry tests. DataGrid's
default numeric cell editor reuses NumberBox for int, uint, float and double,
preserves EditRole types and unchanged precision, and parses text before Tab or
focus-out commits. Every default editor suppresses the old cell content while
open. Text cells select their initial value and expose a clear button. Presentation-only model
updates preserve the draft and selection. Escape restores the model value after clearing or typing.
NumberBox's inherited `frameVisible`
switch controls its whole surface. Numeric text and editors leave clearance for
the shared overlay scrollbar. The validation example starts with valid data and
uses a single error underline after a rejected edit.
The batch editing example reports accepted, skipped and rejected paste counts
in text. Undo and Redo treat each paste as one step. A source refresh clears
the history. Conflicting cells use bold, underlined text and the summary lists
the original, draft and latest quantities. Use latest and Keep mine resolve
one conflict at a time. Invalid values include the allowed range. Apply stays
disabled while any draft is invalid or in conflict, even on a filtered row.
Find error reveals the first conflict or invalid value and returns keyboard
focus to the cell. The Gallery tests cover filtered drafts, conflict resolution,
and stock changes during Apply.

In the Gallery's **Hierarchical project rows** example, DataGrid keeps its
table semantics. The application's proxy model exposes the row level and
expanded or collapsed state as accessible text in the Project column.
Click a group in that column or press Space or Enter to toggle it. Right
expands and Left collapses in left-to-right layouts, with reversed arrows
in right-to-left layouts. With Editable on, F2 edits Owner or Status.
The clipboard receives plain names without indentation or chevrons.

DataGrid and multi-column TreeView support Ctrl+C (Command+C on macOS)
for read-only cells, rows and ranges. An inline editor keeps its own text
copy shortcut. Single-column trees keep their existing keyboard behavior.
The optional copy menu provides separate actions for the cell, row and
selection. Applications can report the result of `copyCompleted` in text
even when a clipboard write finishes asynchronously.

Selected cells use the shared neutral collection surface. During inline editing the
selected row continues around the input, including in pinned columns. The leading accent
indicator marks the row, and the focused input draws its own underline.
The browser regression also checks that committed numbers update Chromium's
accessibility tree. The private table compatibility adapter refreshes changed
visible cells when Qt's WASM backend omits the standard model-data notification;
native backends retain their existing notification path.

DataGrid uses the same background for row headers, column headers, pinned headers,
and the corner where the headers meet. The default follows the theme, including
High Contrast. Customizing the color preserves the accessible column headers,
sort controls, and the corner's select-all action when the application enables it.
Replacing the model or sorting sends one model-reset notification for the logical
table. Qt handles the notification when its accessibility bridge is active.
With the bridge inactive, DataGrid still invalidates cached cell interfaces.
DataGrid's pinned surface shares the logical table selection and model. DataGrid rows and
MultiSelectComboBox triggers retain logical mouse focus but show the extra focus
outline only for keyboard navigation. Row outlines close at the visible column
edge, including pinned, hidden and RTL columns. Default wheel containment
covers both DataGrid surfaces, pixel/momentum scrolling and scrollbar boundaries;
a table with no scrollable range still allows its parent to scroll. Focused
tests cover these rules alongside hit testing and editing. The WebAssembly browser smoke
discovers current menu items on every reopening, checks their presence in
Chromium's accessibility tree, and verifies column changes through the live
Columns description. It covers command execution, Escape and outside-click
closures. Native screen-reader behavior still requires platform review.

Pinned editors retain Tab and Shift+Tab navigation across the whole table. The
main view owns row submission; the secondary surface forwards editor policy
without owning application delegates. Accessible visible-cell enumeration uses
the pinned surface after horizontal scrolling, and RTL scrollbar space remains
outside pinned cells.

Header dividers expose column boundaries for resizing; the sort arrow indicates
the active direction when a title is clicked. The Gallery starts in ascending
order and uses fixed-width numeric columns through the model's `FontRole`.
Default text editing reuses a frameless `LineEdit`: the editor owns text, caret
and selection, while the delegate paints a single focus underline without a
second cell-selection background. Tests cover plain editing surfaces in both
themes and pinned panes, alongside commit/cancel behavior.
Sorting also invalidates cached logical cell positions and sends a table-model
notification. The WebAssembly adapter hides retired virtual entries and
republishes the bounded visible children because Qt's browser bridge does not
handle that notification. Browser tests verify the exposed row order after
clicking the same header in both directions.

The pinned viewport also shares the main viewport's theme background painting,
including empty space below rows and transparent composition. A styled-ancestor
regression covers repeated global light/dark changes.
Pinned-column synchronization is inert when state is unchanged; painting must
settle without requesting more layout or frames. The fixed pane stays below
the border and scroll targets. Regressions also preserve selection, both scroll
positions and an unfinished edit through theme changes. Gallery's 3D theme
change invalidates navigation and content textures together with the material
so the next frame cannot combine old widget colors with a new background.
The horizontal track and thumb page size exclude the fixed pane, including
RTL and column resizing. The surface clips its header and frozen pane to the
same rounded boundary. Text editors reuse an inset Fluent LineEdit without a
clear action; the Gallery validation delegate retains that editor and geometry
instead of falling back to an unthemed Qt editor.

## Read-only code

`CodeBlock` exposes the existing Expander header, a named and focusable Copy
button, and selectable native Label text. The header can fold the block without
changing its code; copying does not toggle folding. Keyboard selection and copy
retain source whitespace, including repeated Unicode spaces. HTML tags and
embedded styles and scripts remain selectable source text. Their syntax colors
are disabled in high contrast, as for other languages. Unified diffs keep
their literal `+` and `-` markers in every theme. High contrast uses primary text
without row tints. Focused tests are in
`tests/components/textfields/TestCodeBlock.cpp`, including clipped rendering
against native Label selection and wrapping in both light and dark themes.
Focused and unfocused text use the same clipped rendering; native selection and
clipboard behavior remain available.
Its internal scroll viewport remains transparent through repeated theme changes,
so the surrounding CodeBlock surface remains visible behind highlighted text.
Native screen-reader navigation
through highlighted source still requires platform review.

`DiffView` exposes named previous/next hunk, view-mode toggle, and copy-patch
buttons alongside `F7` / `Shift+F7` / `Alt+Up` / `Alt+Down` keyboard hunk navigation,
and updates `accessibleDescription` (notified via `fluentNotifyAccessibleDescriptionChanged`)
with added, removed, and hunk counts. Line annotations identify the side and
line number in the accessible description. The current decision appears in
the header as text. The review sample exposes named buttons and a labeled
note field. When a large region uses approximate matching, the visible summary
and accessible description identify it. `TestDiffView.cpp` covers computation, folding,
navigation, patch copy, and Light/Dark/HighContrast themes. The header reflows
on content and font changes, keeping the navigation and copy actions available
at narrow widths without requiring a window resize.

Registered Markdown citations are keyboard and pointer links in rich labels.
The label identifies the reference, the title supplies its source, and the
application resolves the activated id. Unregistered references remain text.
Streaming retains stable list rows and table cells. A source title update
refreshes its own links, preserving selections in unrelated cells. See the
streaming citation and row reuse tests in TestMarkdownView.cpp.

`MarkdownView` updates `accessibleName` and `accessibleDescription` from the rendered document heading, block count, embedded code-block count, and streaming state, reuses accessible `CodeBlock` copy buttons and selectable `Label` prose/table cells, and is covered by `TestMarkdownView.cpp` across Light, Dark, and HighContrast themes.

`ThoughtChain` synchronizes `accessibleName` and `accessibleDescription` (notified via `fluentNotifyAccessibleNameChanged` and `fluentNotifyAccessibleDescriptionChanged`) across the chain root, header toggle button (aggregate status, completed/total count, and expanded state), and each step button (optional `[badge]` prefix, status label, formatted duration, and expanded state), and is covered by `TestThoughtChain.cpp` across Light, Dark, and HighContrast themes.

The chain header and step buttons show a focus ring for keyboard navigation and
activation. Clicking a button clears its ring, including when it already has focus.
The chain header and step details follow MotionPolicy. Collapsing a section returns
keyboard focus to its header when focus is inside. Reduced motion shortens the
transition and disabled motion applies the requested state immediately. Embedded
Markdown code blocks use the same motion settings through CodeBlock.

`PromptComposer` sets an explicit `accessibleName` (`"Prompt composer"`),
updates `accessibleDescription` (via `fluentNotifyAccessibleDescriptionChanged`)
to reflect generating, read-only, attachment-count, and character-limit state,
forwards widget focus to the editor named `Prompt`, and assigns accessible names
to its attach button, built-in model selector, and Send/Stop button. With
`setModeWidget()`, the application supplies accessible names for its custom
controls. The composer disables their container during generation and in
read-only mode, preserving any disabled child states. Moving the control to
another parent restores the built-in selector when mode options are available.
Each attachment is a named button. Tab reaches it and its separate 24 × 24
remove action when available. The action names the attachment it removes.
Enter or Space opens the attachment. Editor focus strengthens the card border.
High Contrast uses a two-pixel focus outline. A separate underline indicates
text over the limit. Confirming an IME candidate leaves the draft in the editor.
With `setFollowUpEnabled(true)`, the same send shortcut requests a follow-up
during generation. The host decides when to clear the draft. Shift+Enter
inserts a line break and IME candidate confirmation still takes precedence.
Generating and exceeding the UTF-16 limit trigger polite
announcements. `TestPromptComposer.cpp` covers these keyboard actions,
submission policies, focus, and attachment metadata.

## Field and form coordination

`PropertyPanel` generates the existing accessible Fluent editors and labels them
through Field. Offscreen property rows can be reached by Tab or search. Once
created, their editors retain focus behavior and identity across filtering and scrolling.
Search preserves values; reset actions have
field-specific names and tooltips, and enter the tab order only while reset is
available. Reset actions align with the editor's center in inline, stacked, and
right-to-left layouts, including wrapped labels and validation messages. Their
reserved space keeps editors from moving when reset becomes available. Adaptive
layouts retain the same editors and label buddies. Numeric dragging retains keyboard stepping and precise
text entry through NumberBox's existing value interface. Color properties open
the shared ColorPicker in a Flyout; the swatch also has a readable color value.
The panel closes its color flyout when destroyed, including after overlay
reparenting. Modified-state comparisons respect color values and numeric roundoff.
Value assignment preserves distinct representable floating-point edits, including
adjacent large values on Qt 5; modified-state tolerance remains separate.
`TestPropertyPanel.cpp` covers editor names,
keyboard edits, read-only behavior and replacement lifetime; native screen-reader
and popup review remain platform-specific.

`Field` places its caption above or beside the editor, with a single helper/status position, while keeping
the hosted editor's native role, focus proxy and caller-owned value. Its
Validating state has informational text and no error glyph. `FormController` aggregates
errors in registration order and focuses the first visible, enabled invalid
editor after a failed submit. The connection Gallery sample uses the same
native controller through C++, PySide6 and WebAssembly. These contracts are
covered by `TestField.cpp` and `TestFormController.cpp`; native screen-reader
announcements remain a platform review boundary.

## Live Scene editing tools

The opt-in Python preview editor composes existing Fluent buttons, sliders,
toggle switches, combo boxes, and labels. Each parameter has an accessible
name. A named region combo box is the keyboard alternative to mouse picking;
`F8` toggles picking and `Esc` cancels it. Picking consumes the selection click
instead of activating the application control. Its outline is a transparent,
non-interactive development overlay. The tools panel scrolls at short window
heights, and comparison windows close independently of the scene.

The [preview editor tests](../../bindings/pyside6/gallery/tests/test_preview_editor.py)
cover selection, state retention, source-conflict protection, and comparison
lifetime. This development surface adds no public component classification or
platform screen-reader certification. See the
[region-editing workflow](gallery-preview-workflow.md#select-edit-and-compare-a-region).

## Website component property editor

Core component pages with playground descriptors have a labeled **Playground** button.
The original Button examples retain keyboard focus targets: Enter selects a
component, and Escape closes the dialog and restores focus to the launcher.
The modal property dialog provides labeled text, multiline text, range,
checkbox, multiple-choice and select controls, plus arrow-key radio groups for
button style and size. Keyboard-navigable tabs group properties. Narrow screens provide Properties
and Code views, including language selection and copying. Status
messages announce loading, invalid input and copy errors. While the dialog is
open, background content is inert and Tab/Shift+Tab stays within the dialog.
Startup displays a labeled progress ring and noninteractive field/code
placeholders, without an empty image or stale values from the previous session.
Reduced motion stops the ring animation. Load failures replace the progress
indicator with a retry action; closing remains available during loading.
Dropdown listboxes remain inside the dialog, expose their field label and
support arrow keys, Home/End and Escape. Closing restores the prior background
state. Timeout and unavailable states disable property editing until a fresh
preview is ready; retry reapplies field dependencies. The preview is a labeled,
independent Qt canvas. The viewport-bounded dialog reserves visible space for
the property editor; overflowing properties scroll within their pane with a
stable scrollbar gutter. Native popups overlay the editor without changing
the dialog or category positions, and action feedback does not shift layout.
The preview supports
native pointer, keyboard and text interaction. Tab
and Shift+Tab cross the canvas boundary into the surrounding property dialog.
A text editor configured to accept Tab keeps that native behavior; Ctrl+Tab can
leave its canvas.
Escape first lets an open native overlay close, then closes the outer dialog.
Read-only and disabled behavior comes from the actual component. Its values
update property fields and both code exports, including full tri-state and model
selection. Hover and focus are native transient states, with no duplicate
simulation controls. Action-only controls report their recent activation.
The Button focus-ring field explains that actual focus is required. Browser
pixel checks distinguish resting, focused, blurred and disabled states in
Light/Dark and all three button styles. Hover effects are checked using real
pointer movement. Conditional labels and progress values explain their visible
state, and are checked separately from setter readback. ToggleSwitch uses an
Off/On radio group and a shared text editor that updates both native state labels.
An explicit disclosure exposes separate On/Off text fields; switching editing
modes preserves their values. Unequal incoming labels open the separate mode.
Native toggle input updates the state and exported code. Arrow keys operate the
state selector, and the disclosure reports its expanded state.
ComboBox selection lists the real model's text and a No selection entry, keeps
disabled rows unavailable, and exports the corresponding numeric index. Property
and code scrollbars sit at the pane's right edge with a narrow thumb.
Display conditions no longer disable otherwise valid property edits. Icon
groups distinguish main icons from dropdown indicators. Dependent icon editors
are hidden until their icon and supported layout are selected, preserving their
values and removing hidden inputs from keyboard navigation. Fieldset legends
distinguish multiple groups within one tab; a single group uses the field labels
directly. Group guidance is associated with the icon selector.
Context
notes are associated with their fields through `aria-describedby`; a truly
unavailable edit, such as Checked without Checkable, explains its prerequisite.
Hover-dependent effects can be inspected by moving the pointer over the component. Placeholder edits remain available with selected content, and
nullable dates use an empty date input. MultiSelectComboBox distinguishes the
popup row limit from selections across the whole model.
Slider tick choices follow horizontal/vertical orientation and expose each Qt
value once. Navigation and page selection editors use current item labels;
changing item/page counts updates the available choices. TreeSelect uses native
radio inputs for single selection (including clearing) and checkboxes for
multiple selection, preserving label activation and keyboard navigation when
the mode changes. Linked numeric editors
refresh their bounds and explain when only one value is allowed; LineEdit's text
editor follows its maximum length. Sentinel value
labels also provide `aria-valuetext`, including automatic tick spacing and an
unrated RatingControl. Slider and RangeSlider share tick painting on both axes,
including the both-sides mode; focused pixel tests cover light and dark themes.

Chart and collection playground data editors label each cell by field, row
and column, retain focus while native state refreshes, and use human-readable
item names for selection. Tree rows show their parent path. Data tables scroll
horizontally within the property pane; the pane owns vertical scrolling.
FlowView and GridView preserve the standard Qt model roles, including icons,
color swatches, fonts, foregrounds and check states. Each row uses its own data;
Gallery photo cards use application-owned delegates and illustrations. Selection
remains visible in both light and dark themes when focus moves to the property
editor. TreeView supplies a default text delegate with clickable expansion
chevrons, visible selection, inherited text editing and disabled-state handling.
Application-supplied delegates retain their own painting contract.
In both the C++ and PySide6 Gallery, the empty downloads ListView uses its
header as its accessible name. The selection indicator example names its
TreeView “Folders and documents” so it remains identifiable with its header hidden.
The DrawerView playground has a labeled open button and an icon close button
with an explicit accessible name. Its detail content uses Fluent ScrollView at
small drawer sizes, while the close action stays in a separate header. The
application surface and editor positions remain fixed during open/close motion.

Collection views refresh disabled colors without replacing an application-set
font. Focused ListView, GridView, FlowView and TreeView tests cover disabling
and re-enabling with an explicit font.
The shared collection scrolling controller bounds elastic travel from the first
pixel input, accepts reverse scrolling during a return animation, and cancels
elastic displacement when a scrollbar moves. ListView, FileListView, GridView,
FlowView, TreeView and Timeline have shared input regressions for these behaviors
and for momentum tails. Horizontal gestures retain the view's native horizontal
scrolling path, including a tree whose rows fit vertically. Browser checks cover independent property-pane scrolling
and stable preview geometry. Injected wheel and drag events do not establish
physical trackpad or native desktop acceptance.
An input axis without scrollable range leaves the active vertical elastic return
intact. Narrow menu bars expose remaining actions through a named More menus
button, including right-to-left layouts, without copying actions or taking
ownership of their menus. Menu trigger/hide callbacks may destroy their menu
or owning surface; focused lifetime regressions cover those paths.
SplitButton and ToggleSplitButton keep the unchecked Subtle surface transparent
in light, dark and disabled states; their split-action accessibility contract is
unchanged. ScrollView keeps its floating bar above content when rendering a
hidden ancestor, so raster comparison captures preserve the same overlay stacking.

The preview runs in a separate Qt runtime, disposed when the dialog closes.
The original sample retains its native input and accessibility behavior. Input
fixtures include their own models and content. Browser checks cover all editor
fields, real input for interactive families, source isolation and reset. Native
checks cover input policies and ownership. Browser theme, narrow-layout and
keyboard checks remain distinct from native platform and screen-reader approval.

## Cross-cutting motion and contrast contract

ListView keeps the full model selection when only visible rows animate.
Transfer updates the action names and enabled state if a selected row becomes
unavailable. Pivot preserves the selected item when an earlier item is removed.
For Pivot, TabView and SelectorBar, a handler that changes selection supersedes
the pending notifications for the previous selection. An indeterminate
ProgressRing outside the scroll viewport pauses its visual timer while its
logical status and accessible busy state remain available.

QMLPlus reactive composition preserves the accessible roles and actions of its
native controls. Managed motion follows MotionPolicy, while conditional states
apply enabled/value changes to the actual controls. The focused C++ QML+
examples supply accessible names for its inputs and controls; its focused
Gallery tests cover observable final state. This supporting infrastructure is
not a new visible component classification. See [QMLPlus](../architecture/qmlplus.md).

The component classifications above do not change when visual motion is
reduced or disabled. `MotionPolicy::Reduced` keeps only short finite
transitions and stops continuous motion; `MotionPolicy::Disabled` settles
finite transitions at their final state and stops continuous motion. Logical
open, selected, expanded, busy, value, focus, and action state therefore remain
observable without depending on an intermediate animation frame. Shared policy
contracts live in `tests/components/TestMotionPolicy.cpp`; focused component and
Gallery-shell contracts cover active-transition convergence and local animation
switches.

`TextEdit` animates only its wrapper height; the native editor remains the value,
selection, and focus surface. Reduced and Disabled modes preserve the same final
line-count geometry without requiring an intermediate frame. Focused contracts
cover focus retention, motion-policy timing, and final geometry in
`tests/components/textfields/TestTextEditMotion.cpp`; they are not a claim of
platform assistive-technology certification. Input-method preedit leaves the
wrapper height stable until composition commits, so candidate exploration does
not repeatedly reflow the surrounding form.

The LineEdit Gallery's window-scoped editing example labels both editor types
and preserves TextEdit's default automatic height and visible-line range. Its
growth and collapse use the component's motion policy, with no sample animation.

When the initial editor viewport is shorter than a fallback-font caret, height
growth restores the whole caret instead of retaining Qt's temporary scroll
offset. Later resizing preserves an ordinary user scroll position. These
contracts are covered in `tests/components/textfields/TestTextEdit.cpp`.

`TextEdit::appendPlainText()` allows programmatic updates in read-only mode
while preserving the native editor's cursor and selection. Appending follows
the tail only when the reader was already at the bottom; browsing earlier
records retains the scroll offset. C++ and PySide6 contract tests cover these
behaviors, and Gallery's `text-edit-log-append` sample provides named log,
append, and clear controls. This does not establish native screen-reader
announcement behavior.

`FluentElement::HighContrast` resolves a complete third semantic palette, so
controls continue to expose the same roles, state, actions, and logical child
trees while using opaque high-contrast foreground, background, focus, disabled,
and status colors. Native applications currently select this deterministic
theme explicitly; the WebAssembly host additionally maps browser
`forced-colors` state to it. Palette completeness, contrast ratios, local theme
overrides, and legacy theme-envelope compatibility are covered in
`tests/components/TestHighContrastTheme.cpp`. This repository evidence is not
a claim that native builds import or certify every operating-system custom
contrast scheme.

Custom global and per-element theme token overrides preserve the existing accessible
roles and actions. Typography and per-mode color resolution are covered by
`tests/components/TestThemeOverrides.cpp`; caller-defined colors still require
contrast review. See [custom themes](../design-languages/custom-themes.md).

`CheckBox` and `RadioButton` keep enabled, unchecked indicators visible with a softer
resting outline in Light/Dark and a stronger outline on hover. High Contrast retains
full outline opacity. Their focused tests check rendered visibility and the hover
contrast increase at 1x and 2x scale. Disabled and selected states retain their
existing treatment. These pixel checks supplement native Gallery review; they do
not certify contrast on every application background or custom palette.
`CheckBox` and `RadioButton` use only their Fluent keyboard focus cue; the platform adapter disables
the additional Cocoa focus ring. Tab and Space retain native checkbox behavior,
and mouse input removes the keyboard-only cue. C++ and PySide6 regression checks
cover this contract; the native documentation focus capture supplies visual evidence.

The pointer target of `CheckBox` and `RadioButton` includes the indicator, gap,
full label and padding in either layout direction. Extra space after a stretched
control's content is inactive. The `MultiSelectComboBox` select-all checkbox
uses the same target and acts on selectable rows in the current filter.

In the Gallery's **Inspect pointer regions** example (`checkbox-hit-regions`),
the overlay ignores pointer input. Dashes outline label text, dots mark unused
space and stripes show the covered area. **Cover the last letters** blocks
only the end of each label in either layout direction. Turning off **Show pointer
regions** removes the obstruction and disables the cover option. Both controls
support Space. The diagram describes pointer reachability inside the widget
hierarchy and does not change keyboard focus or accessible names.

`RadioButton` reserves space around its indicator so the keyboard cue does not
overpaint the selected circle and fractional scaling does not clip its edge.
At an explicitly fixed legacy size, optional horizontal padding yields to the
indicator and label; keyboard focus uses the indicator outline when a surrounding
frame would overlap the content.
Focused rendering tests cover both text directions, custom circle sizes and
Light, Dark and High Contrast. Mouse, arrow-key and Space selection preserve
the native exclusive-group behavior.

`CheckBox` and `ComboBox` reserve their full painted widget bounds in layouts;
native optical margins cannot push their borders outside a parent with zero
padding. Both editable and non-editable combo boxes show the focus underline.
`RatingControl` leaves space between the star tips and the keyboard cue and
centers the stars when its row is taller than its content. Fixed legacy sizes
drop optional padding and use an underline for keyboard focus, preserving the
original leading hit target. `HyperlinkButton` shows keyboard focus by default
and clears that cue on mouse input. Its inherited `focusVisual` opt-in remains
available; the base Button default is unchanged.
`Button::focusVisual` enables a cue only while the enabled button actually has
focus. Tab, Backtab and shortcuts reveal the cue. Pressing an already focused
button with the pointer hides it until keyboard interaction resumes. The widget
keeps its focus, accessible state and activation behavior. This applies to
Expander/CodeBlock headers, Stepper buttons, Toast actions and command presenters.
FileDropZone tracks input on its Browse focus proxy. Regression tests cover
pointer and keyboard transitions in Light, Dark and High Contrast. Collapsed
code headers retain keyboard activation without idle outlines.
The interactive website preview uses the button's actual focus. With
`focusVisual` enabled, Tab shows the ring and clicking the focused button
hides it. Only static capture fixtures simulate focus with `paintButtonState`.
`Slider` and `RangeSlider` show the current thumb position throughout a drag.
With tracking off, the hint changes during the drag and the committed value
changes on release. Hiding or disabling the slider ends the drag and releases
the automatic hint. Moving or scrolling a visible owner repositions the hint
without a second visibility announcement.
`Slider` uses a single thumb outline for keyboard focus and updates its layout
hints when handle or track dimensions change. Its minimum size accommodates
the painted handle at both endpoints plus at least one handle's width of drag
travel. Focus and edge regression tests cover
Light/Dark/High Contrast, both text directions and 1x/1.25x/1.5x/2x rendering.
PySide6 exercises the same shared implementations.
`RangeSlider` exposes a grouping root with one logical `Slider` child per
thumb. Each child reports bounds that follow the other thumb and the minimum
range, offers increase, decrease and set-focus actions, and receives its own
value and focus events. Tab and Shift+Tab visit both thumbs before leaving
the control, and the keyboard cue follows the active thumb. Contract tests
cover Light/Dark/High Contrast painting, both text directions and
1x/1.5x/2x focus rendering. Slider and RangeSlider share one painter, so
their unfilled tracks use the same strong control fill.

The [WebAssembly runtime](../../platforms/webassembly/Runtime.cpp) keeps Qt's HTML
accessibility proxies readable and focusable without painting a second control
surface through the transparent desktop canvas. A stylesheet scoped to each
application Qt screen makes only identified proxy nodes transparent; it excludes
the screen-reader enable button and leaves the separate keyboard/IME input,
ARIA state, geometry, and event handlers unchanged. The proxy container clips
overflow without becoming a scroll container, so focusing an offscreen proxy
does not scroll the sibling Qt canvas out of view. Browser source-copy feedback
waits for the actual clipboard write result; a rejected write reports failure
and leaves the action available for retry. This presentation adaptation
does not repair upstream accessibility geometry updates or replace native
screen-reader and IME acceptance.

## Pointer feedback

Field text, built-in buttons and drag handles have distinct hit areas. Read-only
editors retain native selection and cursor behavior. An interrupted pick or drag releases
its temporary cursor. Keyboard actions, focus and accessible names are owned
by the same widgets as before. See the [cursor contract](../architecture/pointer-cursors.md)
and [interaction tests](../../tests/components/TestWidgetCursors.cpp).

NumberBox exposes increase and decrease actions in each button layout. In
Split mode the minus and plus buttons keep their accessible names when the
layout direction changes. With empty values disabled, a blank edit can be
typed and replaced; committing it restores the previous numeric value.
If a fixed height leaves too little space for the header and an editable line,
the value and its actions use the available row. The header still supplies the
fallback accessible name. Growing the control restores the visible label.

## Component contracts

`FontIcon` remains a non-focusable, mouse-transparent decoration with either
bundled icons or an explicit application-registered `fontFamily`. Both paths
retain theme and disabled text colors, explicit color overrides, rotation, and
the same size hints. Font selection does not create an action or an accessible
name from a private-use glyph; the caller supplies meaningful names and labels
on the containing control. `TestFontIcon.cpp` covers family notifications,
restoring the bundled mode, raw supplementary glyphs, and fractional/high DPI.

Desktop Gallery zoom commands show a transient bubble with named decrease,
increase, and reset buttons. Shortcuts and the command palette use the same
commands; opening the bubble preserves the active editor's focus without a
temporary focus-out or an `editingFinished` notification. C++ and Python share the
50–200% levels. Desktop Gallery requires the matching Qt development interfaces
at build time; it does not silently downgrade the zoom controls or repaint path.
Saved window geometry records the applied level. The optional fade on a Fluent
window, a central widget or a plain top-level widget takes no focus or mouse
input. It respects reduced and disabled motion. Focus and limit-state
contracts are covered by the Gallery shell and Python Gallery
tests; native screen-reader announcements still require human verification.

In the C++ Gallery Settings, the accent flyout labels its adaptive contrast switch and
exposes its checked state to assistive technology. Space toggles the focused switch.
HyperlinkButton uses the accent text color in both its resting and pressed states.

The Gallery’s What’s new dialog exposes each release as a read-only list item.
Its accessible name includes the date, version, and headline. Its description
contains the release notes. The C++ and Python Gallery shell tests check these
model roles and that the list uses a delegate to display the entries.

Batch command registration refreshes the result model once, keeping the
current enabled command and its accessible selection when still available.
`CommandPalette` composes the native accessible search editor and model-backed
`ListView` rows inside a same-window `Popup`. Row names include the command group
and shortcut; enabled and checked states follow the borrowed `QAction`.
Parent rows expose an accessible description for the next step. Up/Down
select available commands. Enter opens a parent or executes a leaf once.
Tab cycles through search, results and the named Back button at nested
levels. Alt+Left (Option+Left on macOS) goes back one level. Escape cancels the flow and restores
the invoking focus. The search editor provides an accessible keyboard
description. Search does not replace the
`EditingCommandRouter` target. Optional backdrop blur is suppressed in High Contrast.
`TestCommandPalette.cpp` covers these semantics and Light/Dark, narrow and RTL
geometry. `TestCommandPaletteSamples.cpp` also covers the full Gallery surface,
editor focus restoration, resetting an empty editing sample, and modal dismissal
without activating Gallery navigation.

`Popup`, `Dialog`, and `DrawerView` share modal pointer blocking, background
shortcut suppression, focus containment, and topmost-overlay input routing.
Calendar triggers retain their normal press/release/click signals and toggle
open state once per activation. Their outside-dismissal exclusions do not
weaken modal background blocking or Escape handling; C++ and PySide6 regressions
cover both standalone and date-range triggers.
Their Gallery effect samples expose named blur/dim sliders and checkboxes for
modality, dimming, and outside dismissal. A background counter verifies that
visual effects and input blocking remain independent. `TestOverlayContract.cpp`
runs the same interaction contract against all three components, and
`TestGalleryOverlaySamples.cpp` checks their controls and full Gallery navigation.
Backdrop capture preserves external effect shadows, including when only the
shadow intersects the scrim. The shared snapshot adapter retains widget masks,
geometry, visibility, effect state and focus; `OverlayScrimTest` covers these
contracts without changing modal input routing or accessible widget bounds.
Gallery's `InterfaceZoomRepaintTest` also covers effective DPR 0.5: native effect
colors, half-transparent content, unchanged widget/effect state, local repainting,
and GPU captures and compositor unlocks. The compatibility adapter changes paint
density, not layout coordinates, focus ownership, or accessible bounds.
Modal surfaces default to a subtle 4 px content blur unless explicitly configured;
non-modal surfaces remain clear by default. High Contrast suppresses blur without
weakening modal input containment.
Blur, dimming, and the surface share one transition and settle together when
motion is reduced or disabled. CommandPalette cancellation fades out; command
execution still restores focus before dispatch.
Native screen-reader and IME acceptance remain platform review work.

`Button` retains Qt's native role, keyboard actions, and accessible widget
bounds. Layouts use its whole painted widget rectangle, so declared spacing
separates adjacent Buttons, including dynamically added outputs. The focused
geometry contract in [TestButton.cpp](../../tests/components/basicinput/TestButton.cpp)
covers native-style layout insets and multiple Buttons.

The companion TimeScrubber in Timeline's replay example composes a native
slider, the two accessible range thumbs, icon buttons for frame stepping and
playback, and a speed button. The icon buttons expose tooltips, keyboard focus
and accessible names. The play button switches its glyph and name to Pause
without moving the hit target. The slider uses relative milliseconds and arrow
keys step by the configured frame interval. Moving the cursor with the keyboard
or dragging the interval pauses playback. In the Gallery example, arrow keys
browse the log without seeking. Enter or Space seeks to the focused event.
TestTimeline.cpp and TestGalleryContentPages.cpp cover both paths.

Timeline exposes a read-only list with logical model rows, including caller
names, supporting text, timestamps and node status. Stepper exposes a page-tab
list whose native focus buttons share the same step interfaces, with selected,
disabled and focused states. Tab entry skips an unavailable current step.
Its press action emits a
navigation request; acceptance remains application-controlled. Shared logical
adapters retain full item text when visual captions elide. Focused contracts
are in `TestTimeline.cpp` and `TestStepper.cpp`; see the
[sequence controls contract](../architecture/sequence-controls.md).

CommandBar and CommandBarFlyout retain their toolbar/menu roles, action state
and focus contracts when embedded in a graphics proxy. Presented-window
validation and inverse anchor hit testing preserve reopen and dismissal
behavior; the focused command-bar tests cover these paths and ordinary 2D
behavior. These tests do not certify native screen-reader geometry for
transformed content.

Menu-bearing CommandBar and CommandBarFlyout presenters expose popup availability,
expanded/collapsed state, and Show Menu. Inline branches use the menu-button role;
overflow branches retain the menu-item role. The same QAction owns the caption,
check state, and enablement. `TestCommandSubmenus.cpp` covers these semantics,
three-level navigation, focus return, and borrowed-menu lifetime across all five
presentation locations. Pointer activation retains logical focus without a focus
outline. Tab, arrow-key navigation, and Escape focus return show the outline;
popup restoration preserves the input mode.

Menu-button expanded state follows a real menu. An empty `QMenu` can emit
`aboutToShow` without opening; DropDownButton and SplitButton restore their
collapsed state in that case, while still allowing actions to be populated
inside `aboutToShow`.

FluentMenu preserves an open submenu while the pointer crosses overlapping
popup shadows. Actual parent reentry, keyboard navigation, and action activation
retain Qt behavior; `TestMenu.cpp` covers the boundary event sequence and native
pointer traversal. The boundary test includes follow-up mouse moves and the
close timeout under both parent-reentry policies. These checks do not establish
native screen-reader acceptance.

The WebAssembly runtime republishes a menu's direct accessible children after
each opening. Qt can recreate the popup window while retaining action proxies
in the old browser container; standard Qt visibility events attach those same
proxies to the current window and refresh their names and geometry. Unopened
submenus are left alone. `wasm_command_submenus.py` and `wasm_data_grid.py` check
reopened items in both the DOM and Chromium accessibility tree. The C++ menu
and PySide6 binding tests cover repeated opening, action names, checked/disabled
states, hidden items and keyboard activation. These automated checks do not
replace VoiceOver or NVDA acceptance.

Resting checked FluentMenu items show their check glyph without a selection fill;
hover and keyboard selection retain the Fluent highlight. Command menu rows
keep their existing target sizes and keyboard focus outline. The menu surface
tests cover Light/Dark theme refresh and reopening, and cascade geometry tests
cover LTR, RTL, and screen-edge containment.

FluentMenu icons and checkmarks share the content inset and a centered icon
slot. `TestMenu.cpp` checks painted bounds across Light/Dark themes, enabled,
active and disabled icons, and fractional/integer paint scales. Switching to a
checkmark preserves the label position and row surface. Menu checkmarks and
submenu chevrons center their visible glyphs; CommandBar overflow and
CommandBarFlyout secondary rows center icons using extent-based coordinates.
Menu labels and shortcut text share a capital-height baseline, aligned through
the painter's device transform so redirected fractional-scale rendering retains
the same alignment. `MenuTest.LabelsAndShortcutsKeepOneBaselineNextToCenteredIcons`
checks the rendered text and icon bounds from 100% through 300% scale.
The Gallery Menu sample includes a keyboard-operable third level at
Sort by → Order with mutually exclusive choices.

FlipView independently repaints its navigation and page-indicator overlay when
hover, current page, orientation or visibility settings change, including above
opaque page widgets. With drag-to-flip enabled, previewing a neighbor leaves
the current index unchanged. Escape cancels and only a committed turn reports
a new page. Arrow keys and accessible navigation remain available. Up to seven
dots follow the current page, with smaller end dots for additional pages.
The Gallery's long album displays the page number and total and provides a
keyboard-operable “Album page” slider synchronized with all 30 pages.
The Gallery image comparison uses a named percentage slider for keyboard access to the
divider. Home and End reveal each whole image. A checkbox switches axes.

In **Review thermal alerts**, the named DataGrid lists each marked sensor,
its temperature and its review status. Moving to another row with the keyboard
zooms the ImageViewer to that alert. **Locate** returns to the selected alert
after panning. **Fit** restores the full image. **Reviewed** changes the
status text and switches the outline from solid to dashed. Every marked area
can be reviewed without pointing at the image or distinguishing colors.

In the full
Gallery, projected input now enters and leaves the complete widget ancestor
chain, retaining common parents when moving between child widgets. The native
FlipView regression exercises the real window input path in 2D and projected
presentation, including live zoom, and checks the Gallery compositor output for arrows
and mouse activation. C++ and PySide6 Gallery use the same containment rules.
Navigation clicks, hover and programmatic layout/animation repaints keep the same
text sampling density throughout their intermediate frames. Only the panel with
recent wheel input or an actual pointer drag can use adaptive density. A full
Gallery regression samples unchanged navigation text during route clicks at
75%/100% zoom; PySide6 also checks Light/Dark navigation and retained input behavior.
The projection router also preserves opted-in Qt hover enter/leave events and
mouse timestamps/device identity. Hover paths are recomputed after reparenting;
a receiver removed by an input callback is not used again. Full-window native
regressions traverse all non-plugin catalog samples for parent/child hover,
exercise original buttons, fields and collection views in 2D/projected modes at
75%/100% zoom, and open the original Menu sample through all three popup levels.
They cover disabled/read-only behavior, focus, selection, drag and release outside
the pressed control. Implicit mouse capture retains Qt hover semantics while
dragging; releasing the last button resolves hover at the actual pointer location,
including outside the scene. These native checks skip on headless hosts; a skipped or
isolated-preview run does not establish full Gallery input acceptance.

`QmlView` is the optional QWidget host under **Plugins → QmlBridge**. It delegates
input to its Quick scene; the application QML page supplies its own
Accessible names, roles, actions, and keyboard order through Qt Quick semantics.
Scene unloading immediately removes its old interactive surface from the host;
scene/engine deletion follows on the next event-loop turn. The caller-owned host
and context models are preserved. `QmlPlugin`, `QmlSession`, `QmlTheme`, and
`QmlTextureLayer` are nonvisual lifecycle, theme, and rendering infrastructure.
Fluent theme and motion values
are explicit QML bindings, not automatic restyling or platform assistive-technology
certification. See [QmlBridge](../architecture/qml-bridge.md) and its
[host contracts](../../tests/components/qmlbridge/TestQmlBridge.cpp).

Gallery's QmlView source cards use a named **Source file** combo box to select
the host, QML page, or build file. **Source detail** switches between the host's
key usage and full example; QML and build files show their complete source.
The copy action and keyboard text selection use the selected file's source.
These behaviors are covered by the
[Gallery source contracts](../../tests/gallery/TestGalleryQmlBridge.cpp).

Visible Quick widgets require direct composition outside ancestor graphics
effects. On supported OpenGL hosts, Gallery hides that native Quick child and
uses `QmlTextureLayer` to include the same QML scene in its projected panel,
sharing the shell's inverse input mapping. Unsupported composition or texture
failure restores native 2D without changing the 3D preference. Models and
surrounding native controls remain intact; motion and contrast policy still
apply. This rendering boundary does not change the host's accessibility
classification or certify projected screen-reader or IME behavior.

The telemetry example pairs its projected sensor labels with a keyboard
selector. The physical board keeps its sensor order in RTL layouts while
the surrounding controls mirror. A collapsed label remains reachable using the selector. View-space
rays are an application input path. The native selector also works in 2D.
**Next alert** shows the number of open readings at or above 80 °C and skips
reviewed sensors. **Reviewed** can reopen a reading and is disabled for cooler
sensors. Both actions use the same per-sensor state across 2D and projected
views. The ImageViewer example has its own independent review state.
Hardware XR input and headset accessibility require device verification.

`SpatialView` is a C++ composition surface in the **Spatial** category. Its
native accessibility contract applies in **2D mode**: the same widgets, values,
names and ownership remain in a normal scrollable layout. Scene Tab/Escape,
reduced motion and high contrast select that layout. Projected proxy geometry
is not a platform screen-reader or IME contract. `SpatialItem` is a non-visual
QObject pose and finish handle; semantics belong to the hosted content. Optional
shadow and rim decoration has no input or accessibility target. Hover lift freezes
during pointer input and disappears in native 2D, reduced-motion and high-contrast
layouts, preserving the original controls and values. Repeated clicks cycle
through enabled readings at the same pin. The telemetry sample also exposes
the readings through a keyboard-accessible list. Hidden views reject ray activation.

`SpatialPlugin` and `SpatialSession` add nonvisual lifecycle infrastructure.
Deactivating a session returns its tracked views to flat raster/native 2D
presentation while retaining the same controls, values, ownership, and models.
Activation does not override reduced-motion or HighContrast policy and does
not automatically re-enable old views. This integration does not add an
accessibility target or extend projected screen-reader/IME acceptance.

Anchored overlays from an embedded Spatial card now resolve the actual host
window through the shared Qt presentation adapter. Chart readouts no longer
clip to the card; menus and attached tooltips stay native rather than becoming
child scene proxies. Existing focus policies, target relations and values are
unchanged. `TestFoundationContracts.cpp` and `TestSpatialView.cpp` cover
ownership, containment, movement and source hiding. This is not projected
screen-reader or IME acceptance.

Gallery provides controls, lists, calendar, navigation and chart compositions
with one mode switch in Settings > 3D Gallery. It controls the shell and every
Spatial example, including hidden and newly opened examples; values and models
remain intact. Spatial pages link to Settings and disclose additional component
combinations in a keyboard-accessible Expander. Navigation and
content share a finite transition into opposing Y rotations (left navigation) or
X rotations (top navigation). A single GL compositor preserves window material;
the title bar, native widget ownership and focus remain stable. Long-lens
perspective limits text distortion, with thin material surfaces and low-elevation
content cards; decoration has no input target. Resize settles
the transition. Sub-degree pointer following stops when settled and freezes during
held input, scrolling and popups. Startup completes the Splash and logo handoff
before starting 3D. Desktop Splash prepares only Home/Settings, not unvisited
demos; cold pages yield between samples and retain completed pages for reuse.
Splash reports completed page readiness rather than
a time-based percentage; failed pages are identified explicitly. Cached hidden
pages keep their continuous animations stopped. The first 2D-to-3D opt-in on
Qt 6.4+ desktop hosts prepares the native surface before display, preserving
the visible window, focus and restore geometry. Reduced/Disabled motion and
High Contrast restore native 2D.
Projected text uses bounded cubic reconstruction to reduce texture-sampling
softness, with color-range and premultiplied-alpha limits to avoid halos.
Stronger minification smoothly returns to footprint filtering to preserve thin
strokes. Native regressions check contrast, text coverage during subpixel motion,
and translucent edges; focus and hit geometry retain the original projection.
The low-DPI glyph adapter rasterizes unhinted text at the existing panel-cache density,
including Home's particle foreground. Hinted text retains its native pixel grid so
small-text contrast is preserved; the policy follows each shaped item's font.
Each Gallery surface retains at most 2 MiB of exact raster tiles, including a
fixed metadata charge per entry. The 192 MiB renderer plan reserves another
2 MiB for their GPU copies in addition to scratch space. Pixel content, geometry
and density determine reuse; text is never reshaped for a cache lookup. Leaving
3D or losing the GL context releases these images. Cache regressions preserve
mixed-script shaping, opacity and fractional coverage while checking eviction.
Perspective still differs from native 2D text. At DPR 2 and above, the OpenGL
Gallery uses up to 1.5 times native sampling density and native window output, reducing
paint-strip repetition while retaining detail through projection. Native GPU
regressions compare both flat and projected text with the original 2D rendering.
Material-to-Solid changes publish the opaque state and refresh the 3D caches
before the platform removes the old
material, preserving window identity and avoiding a transparent handoff. Window
startup prepares the effective theme background before native exposure; palette
and native background updates retain the window, geometry, alpha format and focus.
Hidden native-surface preparation also preserves the caller's requested geometry
when configuring the title bar, so first-show navigation and focus targets use the
intended window size. The Windows native window regression covers this ordering.
In an inactive window, the self-drawn Minimize, Maximize/Restore, and Close
buttons dim their resting glyphs. Hovering or pressing an enabled button uses
its active-window colors in Light, Dark, and High Contrast. Moving the pointer
away restores the dimmed glyph. Disabled buttons retain their disabled glyph.
On Windows 11, the existing maximize/restore control also advertises the native
Snap Layouts hit target. Its accessible name, role and action remain those of
the same Fluent button. The Windows adapter returns pointer interactions to
that button and cancels capture safely when it is blocked or destroyed.
`WindowsSnapLayoutTest` covers hit geometry, modal occlusion, single-action
clicks and capture cleanup; shell flyout visibility and layout selection require
the separate native desktop check.
The low-DPI text adapter reports only its actual backend's paint capabilities,
so focused native editors do not request unsupported XOR caret drawing in 3D.
Automated input checks cover text fields, editable ComboBox and collection-cell
editors; injected IME commits do not replace a native IME candidate-window review.
AutoSuggestBox exposes busy state while asynchronous suggestions load, keeps the
editor linked to its suggestion list after overlay reparenting, and provides native
keyboard-focusable Retry and Load more actions. Tab enters that action; Shift+Tab
returns to the editor. Escape, outside press, hiding and disabling invalidate pending
requests. Compact status rows grow with wrapped descriptions in narrow popups,
keeping the Retry button separate from the text and reachable by keyboard.
Applications can override initial/paged loading, more-results and action captions;
visible labels and accessible button names use the same configured text. TagInput
inherits those overrides without changing application-owned selected labels.
Late results cannot reopen the dismissed popup. Component tests cover
request races, pagination retention and borrowed-model lifetime; the browser check
exercises loading, empty, retry, paging and repeated opening with Qt accessibility
proxies. The WebAssembly runtime republishes visible list cells through Qt events
after model changes and hides them on dismissal; it does not copy the whole model
into browser nodes. Actual assistive-technology announcements remain a manual check.
Unchanged hover repaints do not republish list semantics. Enabling accessibility
after widgets are already open explicitly refreshes their current presentation.
Synchronous suggestions also honor focus loss and Escape dismissal until new input.

The AutoSuggestBox Gallery check also verifies visible unselected text in Light
and Dark GPU frames. LineEdit finishes its frame painter before native text
painting, preserving text contrast when widgets render into the projected cache.
Gallery keeps the 3D preference separate from runtime availability. Without acceleration,
its Settings switch is off and disabled with an accessible explanation, and the shell
restores native 2D widgets in both the shell and the Spatial examples. Tab/Escape
from a scene also restores the shared 2D mode for native input.
Spatial navigation and the Settings switch have matching InfoBadge indicators:
neutral while checking or available, critical after runtime fallback. Their hover
tooltips and accessible descriptions explain GPU requirements or the fallback
reason; selecting 2D or reduced motion does not report a hardware failure.
The fallback badge remains enabled beside the disabled switch.
ParticleBackdrop is listed under **Plugins → Particles**. Moving its source and
build ownership does not change its decorative, non-focusable role or child
controls' semantics. ParticlesSession pauses tracked widgets on deactivation;
reduced motion, High Contrast, hidden/clipped surfaces and inactive windows
retain the existing animation policy. See the [module contract](../architecture/particles.md).

Particle acceleration follows the existing 3D Gallery control; there is no
second renderer preference. The component defaults to CPU and requires an
explicit request plus a capable host. 2D and fallback restore CPU painting.
The separate Home particle effects switch continues to control visibility and motion.
Pointer hits and drags are mapped back from the displayed panels; keyboard and
IME input still reach the focused native control. Projected shell geometry is not
a platform screen-reader geometry contract; use 2D for assistive technology.
Anchored overlays and tooltips follow the presented target bounds through scrolling,
panel motion and return to 2D. First-level native menus map before screen containment;
submenus remain in native coordinates, while dialogs and drawers retain window-relative
placement. Existing focus, modal blocking and light-dismiss contracts are unchanged.
The sensor comparison exposes both endpoints through labeled native selectors.
Letter markers and a temperature difference stay visible in flat mode.
In the inspection replay, the timeline, chart and time scrubber remain outside
the scene. Checkpoint names, timestamps and numeric temperatures convey the
state without relying on the route color or motion. An active menu, blocking
modal layer or scene pointer gesture prevents a second activation by ray.

Text editing and dropdowns in the local Spatial examples
remain outside the scene. The pose workbench hosts its parameter sliders in a
separate projected card, with a stable pose while adjusting the preview, responsive
placement. The view workbench keeps camera/zoom sliders and its follow switch
outside the projection. Scene controls are disabled
in 2D and their values are retained when switching back. The item workbench limits
its controls to surface intensity, rotation and depth, with native input in 2D.
Spatial source blocks offer a keyboard-accessible SelectorBar for the focused
excerpt and full example; Copy uses the currently displayed source.
Top mode hides the unavailable title-bar menu button and reclaims its space.
The Gallery's Top navigation labels Home, Settings and the active category;
icon-only categories retain accessible names and tooltips. Narrow layouts keep
the active category visible and expose the remaining routes through More.
The 3D shell captures navigation and content independently, so an overlapping
compact drawer preserves complete rows, projected hit targets and light dismiss.
Intro keeps its modal scrim and CoachMark above the compositor, with matching
projected anchors in Left and Top layouts. Pointer following pauses during the
tour; finishing restores window chrome and normal input. The scrim hides as soon
as its fade completes, including Disabled motion, so deferred destruction cannot
leave an invisible input barrier. Settings update status
uses the description column beside the action and wraps in narrow layouts.
Toggle tracks and labels, checkbox clicks,
slider dragging, list/tree selection and expansion, ratings, date selection and tabs have projected-input
regressions. Native GPU checks cover nested opacity above and below paint-strip
boundaries and StackView's SlideFade/ScaleFade start and intermediate frames.
The C++ and Python Gallery compositors preserve the same effect coordinates;
full-opacity StackView and SplashScreen frames bypass unnecessary effects.
`SpatialView` releases the OpenGL viewport while hidden or fully clipped, and
uses Raster under an ancestor graphics effect without changing the requested
render mode. Its private Qt proxy adapter refreshes cached pixels when the
embedded widget requests a repaint, while unchanged content keeps using the cache;
hidden construction defers GPU initialization so startup prewarm preserves the
native window surface. Desktop Gallery checks OpenGL before creating its GPU
child; an unavailable driver retains native 2D controls and the Settings reason.
The original Home Hero is unchanged. See the [composition guide](../architecture/spatial-view.md),
[core tests](../../tests/components/spatial/TestSpatialView.cpp) and
[Gallery tests](../../tests/gallery/TestGallerySpatial.cpp). Native animation
and assistive-technology acceptance remain human-required.

Private adapters preserve caller-owned content and the existing public APIs.
The table lists the semantic boundary and its focused regression source.

Toast sizes short messages to their content and wraps complete titles and messages
within the host. Actions sit below the message, wrap long captions, and retain
native Button keyboard semantics. The optional close button keeps its accessible
name, keyboard focus, and 24-pixel target at the top trailing corner. Semantic
icons, announcements, dismissal reasons, and
reduced-motion behavior remain available in both compact and detailed layouts.

| Components | Contract | Tests |
| --- | --- | --- |
| CalendarView | Day, month, and year tables; locale-aware names; partially visible scroll rows with clipped hit targets and coalesced end-of-gesture resets; paging, selection, range, focus, and no-op events | [CalendarView](../../tests/components/date_time/TestCalendarView.cpp) |
| DateTimeRangePicker | Compact combo-box entry with expanded state and open actions; nullable values, range-calendar selected cells, compact endpoint calendars, inline time inputs that retain the range locale across overlay attachment, locale-aware presets and default labels with Simplified/Traditional Chinese fallback and application-translation refresh, embedded clear actions, and shared range validation | [Date/time range](../../tests/components/date_time/TestDateTimeRangePicker.cpp) |
| Breadcrumb, Pivot, SelectorBar, TabView, PipsPager | Ordered logical items, selection, focus, and press actions without per-item widgets; TabView add/close/reorder and all PipsPager pages | [Navigation](../../tests/components/navigation/TestNavigationAccessibility.cpp) |
| AddressBar (Breadcrumb sample) | Breadcrumb ancestors with leading overflow collapsing, scrollable bounded child choice popup, Down for child choices, F2 or window shortcuts for the LineEdit, Enter to request navigation and Escape to cancel. Field labels the editor. | [AddressBar](../../tests/components/navigation/TestAddressBar.cpp) |
| ToggleSwitch, RatingControl, NumberBox, ProgressBar, ProgressRing | Toggle and bounded value actions; NumberBox editable text, selection and invalid state; determinate values and observable busy state | [Values](../../tests/components/TestValueAccessibility.cpp) |
| SplitButton, ToggleSplitButton | Separate primary and menu actions; real menu state; Space, Alt+Down, and F4; menu replacement and destruction | [Split actions](../../tests/components/basicinput/TestSplitButtonAccessibility.cpp) |
| Popup, Flyout, TeachingTip, CoachMark | Pane/help-balloon roles, real child trees, target relations, logical open/modal state, dismissal, focus and announcements | [Transient surfaces](../../tests/components/dialogs_flyouts/TestTransientAccessibility.cpp) |
| ColorPicker, DatePicker, TimePicker, AnnotatedScrollBar, AutoSuggestBox | Color/value controls, pending picker values, authored jump links, autocomplete relations and editor focus | [Complex inputs](../../tests/components/TestComplexInputAccessibility.cpp) |
| DropDownButton, DrawerView, ToolTip | Menu actions, drawer content and focus return, tooltip text/target relations and logical visibility. Replacing a hint clears its previous logical visibility without moving focus. Nested modeless popups preserve the underlying modal focus and shortcut boundary. | [Auxiliary surfaces](../../tests/components/TestAuxiliarySurfaceAccessibility.cpp), [Overlay contracts](../../tests/components/dialogs_flyouts/TestOverlayContract.cpp) |
| FlipView, SplitView | Ordered pages and navigation; native pane subtrees and keyboard-operable splitter grips with value bounds | [Collections](../../tests/components/TestCollectionSurfaceAccessibility.cpp) |
| HyperlinkButton, InfoBar, Shimmer | Link/visited state, notification severity and dismissal, loading/busy state independent of animation | [Presentation](../../tests/components/TestSemanticPresentationAccessibility.cpp) |
| SplashScreen | Covered-host input and focus restoration, busy state and progress; cached painting preserves live child controls and motion-policy behavior | [SplashScreen](../../tests/components/status_info/TestSplashScreen.cpp) |
| MultiSelectComboBox | Button-menu root, selected labels, expanded state, popup relation and named trigger/search/list | [Multi-selection](../../tests/components/basicinput/TestMultiSelectComboBox.cpp) |
| ComboBox | Explicit fonts reach the field, editor and dropdown. Rows grow with text. The focused list stages selection with arrows, commits once on Enter/Return and cancels with focus return on Escape. With selected-row alignment enabled, moving the field preserves the user's scroll position and installing an editor moves the popup away from it. Disabled items and an unselected placeholder cannot activate | [ComboBox](../../tests/components/basicinput/TestComboBox.cpp) |
| ImageViewer | Graphic root with caller-owned name; zoom percentage as its value with effective fit-inclusive bounds; increase/decrease zoom actions that disappear at a limit; a named toolbar of non-focusable buttons as its only child; value and action-change events only for real zoom changes | [ImageViewer](../../tests/components/scrolling/TestImageViewer.cpp) |

`ToggleSwitch` keeps a minimum interactive height of 24 logical pixels.
`visualScale` changes its graphics while the accessible rectangle continues to
cover the whole widget; the default scale retains the 40 × 20 Fluent track.

Each family checks effective-change events and no-op silence. New or changed
visible components need an inventory classification and a focused contract
before release. Native screen-reader acceptance remains a separate gate in the
[technical debt roadmap](technical-debt-roadmap.md#td-4-acceptance-boundary).

## Validation

```bash
python3 tools/quality/validate_accessibility_inventory.py --project-root .
ctest --preset vcpkg-osx -R 'AccessibilityInventory|CalendarViewTest\.Contract_Accessibility|NavigationAccessibilityTest\.Contract_Accessibility|ValueAccessibilityTest\.Contract_Accessibility|SplitButtonAccessibilityTest\.Contract_Accessibility|TransientAccessibilityTest\.Contract_Accessibility|ComplexInputAccessibilityTest\.Contract_Accessibility|AuxiliarySurfaceAccessibilityTest\.Contract_Accessibility|CollectionSurfaceAccessibilityTest\.Contract_Accessibility|SemanticPresentationAccessibilityTest\.Contract_Accessibility' --output-on-failure
```

When Python 3.10+ is available, CTest registers
`AccessibilityInventory.Contract_Complete` in the `ci_fast`, `ci_full`,
`contract`, and `local_full` labels. The validator rejects missing, duplicate,
or unknown component IDs, invalid classifications, missing evidence paths, and
open gaps without a next gate.

## Charts

`ChartView` and its eight dedicated chart subclasses expose a Chart role, a caller-owned name/description, and a raw-data
cursor with value-change events and next/previous actions. Arrow keys navigate
original rows, including rows omitted from the visual projection. Attach a Qt
table view to the same `ChartModel` when a tabular alternative is needed.
The outer focus ring is visible for Tab or keyboard interaction; mouse clicks
hide it while retaining focus and the selected data point.
Readouts reuse a passive `Popup` with `Label` children. Pointer exit and focus
loss dismiss the readout while preserving selection and the accessible value;
keyboard navigation shows it again without moving focus into the popup.
Both `ChartOption` and `HeatMapOption` can disable the floating readout with
`readoutEnabled = false`. Arrow keys, selection and the accessible value
remain available. Unlabeled UTC points include the date, time and milliseconds
in their accessible value. Explicit point labels take precedence.
Scatter plots outline the current marker. For identified samples, a model
reset follows the record to its new row and refreshes the accessible value.
An evicted selection clears. Input-order keyboard navigation follows acquisition
order even when X decreases.
Escape resets an explicit Cartesian X range once; otherwise it propagates to
the parent, preserving dialog close policies. Pie and Donut always propagate
Escape because their rendering ignores X ranges.

ChartTools uses the chart's own paint and input path. It adds no tab stop,
keeps selection and focus above static marks and preserves the chart's
accessible role and keyboard navigation. The ChartToolsSession
oven sample exposes the temperature limit and peak through the chart
description and a DataGrid. Zoom to peak and Reset range provide keyboard
alternatives to Shift-drag. The system palette wins in High Contrast.
Under **Plugins → ChartTools**, the bookmark sample offers keyboard-accessible
buttons to restore a zoomed view or the full series, a named note field and
a text readout of the active data ID and row. The other examples have named switches. Separate
checkboxes control individual marks and links in the first two samples.
Turning off a session disables only its dependent controls. Zooming into a gap
keeps the selection rectangle visible. Edge annotations retain their full ring.
The dataset example exposes the operation and row counts in both the chart
description and a visible label. Neither helper is a separate accessible widget.
See `tests/components/charttools/TestChartTools.cpp` and
`GalleryContentPagesTest.ChartToolsCoordinatesMeasuredValuesAndTable`.

`HeatMapChart` follows the same `QAccessible::Chart` contract for 2D caller-owned
`HeatMapModel` matrices: arrow keys step across visible cells (inverting vertical
direction cleanly between `Matrix` top-down and `Cartesian` bottom-up coordinates),
Enter or Space activates `cellActivated()`, hover and keyboard navigation share one
passive `ChartReadout` popup, and Escape resets zoomed sub-regions once before
propagating. Visible padding is outside the hit area. Mouse and keyboard selection remain active between frames.
While the loading placeholder is visible, the accessible value is empty and cell actions are suspended.
Inline numeric labels choose a light or dark foreground against the
composited cell background, including custom translucent color scales.
The Gallery inspector lists matching source coordinates and temperatures in a
keyboard-accessible ComboBox. Choosing a result opens a 17 × 17 region, while
the row or column profile retains the entire source slice. Escape closes
the popup first. With the closed picker or heat map focused, Escape restores
the full matrix. The contour and
relief views summarize 40 × 40 blocks. Use the heat map and profile to inspect
individual values, including missing cells.


FileDropZone retains a native browse Button as its single tab stop and exposes
full application validation feedback. FileListView exposes complete row text,
status, and guarded remove/retry actions through a private accessible adapter;
its model remains caller-owned. Their focused owner tests cover these boundaries.
FileListView keeps status beside its supporting text and retains 32-pixel action
targets in compact rows. Long text still wraps fully, and keyboard focus remains
visible independently of hover. The Gallery queue labels accepted, rejected
and waiting counts. Keyboard users can add a sample batch, retry waiting files
after removing an accepted file, and clear rejected rows without dragging.
The transfer sample shows a separate Retry failed action for eligible rows.

Transfer composes named native search editors, multi-select ListViews, and
Fluent buttons. Membership is distinct from the temporary selection within each
list; unavailable model rows cannot be moved by user actions. Counts remain
visible while filtering. Focused tests query the child list interface and exercise
keyboard selection and transfers. Direction buttons use icons with stable geometry;
their accessible names and tooltips describe the destination and selected count.
This does not establish native screen-reader
acceptance on every supported platform.


Gallery feedback uses a focusable icon Button named "Report a problem" beside Settings,
including compact and top navigation. Enter/Space activate the same one-click flow.
A closable TeachingTip beside the clicked button announces preparation, the packaged
`fluentqt-report.zip` artifact and clipboard/download state, or failure without
moving keyboard focus. Its action and close button remain focusable with 24 px
targets. The file capsule and 12 px secondary paste hint stay readable in both
themes. Escape and outside clicks dismiss it; reduced motion suppresses the slide,
spinner, and height morph. The "Open GitHub issue" action is the only browser
handoff; failures provide a retry action while keeping the ready ZIP capsule when
available. Repeated input shares the pending operation. No recording or
file-picker controls are required.

`SelectorBar`, `Pivot`, and `Breadcrumb` keep logical accessible names and item metrics unchanged at default body/title roles while expanding row height for larger explicit typography roles and reserving horizontal elision safety margin in `SelectorBar` and `Pivot` so default labels render untruncated. `Stepper` retains checkable active `StepButton` focus and accessible states without painting a resting subtle fill box behind the active step marker. When a `ListView` with `TopToBottom` flow and `DecorationRole` icons is narrower than a compact navigation rail (`<= 72 px`), the default delegate centers the icon cleanly without clipped ellipsis while retaining `Qt::DisplayRole` text for assistive technology and property adapters. `AnnotatedScrollBar` defaults `labelColumnWidth` to `48 px` (with `Qt::ElideRight` elision when narrowed further) and centers its top and bottom carets horizontally over the indicator column so default four-digit labels and carets render cleanly without edge clipping. `Avatar` exposes `effectiveBackgroundColor()` and `effectiveForegroundColor()` for resolved theme/fallback inspection while retaining initials and accessible name behavior, and `ToolTip` uses the shared `0.18` `Elevation::Medium` overlay shadow intensity without altering keyboard or screen-reader contracts.

`SettingCard` switches its dynamic `SettingCardAccessible` adapter between `QAccessible::Button` with `pressAction` when `clickable` is enabled and `QAccessible::Grouping` otherwise, propagating managed accessible name and description metadata to the attached `actionWidget` and `focusProxy` while restoring caller-authored accessible metadata when the action widget changes or is released. `SettingGroup` exposes `QAccessible::Grouping` with its section `title` and `description` via `SettingGroupAccessible` while keeping hosted `SettingCard` and `Expander` rows independently navigable.

<!-- docs-nav:bottom:start -->
---
[← Accessibility Contract](accessibility-contract.md) · [Contents](../SUMMARY.md) · [Development index](README.md)
<!-- docs-nav:bottom:end -->
