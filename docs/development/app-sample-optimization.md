# App Sample Optimization

> **Status:** Current guide

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › Gallery and site

[Contents](../SUMMARY.md) · [Development index](README.md) · [Gallery preview workflow →](gallery-preview-workflow.md)
<!-- docs-nav:top:end -->

Use this workflow when improving Gallery app examples for a component under
`app/view/widgets/samples/` or its PySide6 counterpart under
`bindings/pyside6/gallery/src/fluentqt_gallery/`.

The goal is to make each Gallery example a small, trustworthy explanation of one
component capability: the preview UI must demonstrate the same behavior that the
snippet shows, and the snippet must contain the meaningful properties, signals,
slots, and setup used by the preview.

## Shared Gallery contract

Core controls and optional plugin pages follow the same rule. The C++ catalog
owns category order, routes, sample IDs and teaching intent. Keep the same
entries in the Python contract and browser Gallery. Verify search, navigation,
the visible interactions, example order and the source shown on each card.
Desktop C++ shows C++ source, Python shows Python source, and WebAssembly offers
both languages. Regenerate the shared snippets after changing a Python example.

An unavailable native feature must be described accurately. For example,
[WebBridge](../architecture/plugins.md#webbridge) uses the same three cards on all
platforms. Each **HTML** tab must show the source used by its example.
Keep the journal's `fluent`, `article` and `cover` comment pairs intact when
editing `app/view/widgets/samples/webbridge/index.html`. They identify the
trusted host fragment, portable article and inline SVG respectively. The
cover dimensions come from its SVG view box.
A host with **Key usage** and one standalone HTML, CSS or JavaScript file
shows that file as a tab. Larger bundles retain the file selector.
A portable Qt example can illustrate the interaction without
claiming an unavailable Python binding, a browser engine or script execution.
Keep the native integration tests separate from the portable preview tests.
For new pages, run the [Python Gallery contract and snippet checks](../../bindings/pyside6/gallery/README.md)
and the [full browser smoke](webassembly-workflow.md) alongside the C++ Gallery tests.

## Hard Rule: Snippet ↔ Preview Alignment

Gallery sample cards must keep the **Source code** snippet semantically aligned
with the live preview above it.

- Every visible control, label text, severity, placement, and non-default
  property in the preview must appear in the snippet (or an equivalently named
  variable that performs the same call).
- Every property assignment, signal connection, and ownership choice shown in
  the snippet must be visible or exercised by the preview.
- Do not leave illustrative stubs such as undeclared `options` / `status`
  variables, fewer buttons than the preview shows, or a single divider when the
  preview renders two.
- When the preview grows or shrinks, update the snippet in the same change.

This rule applies to new component samples and to later sample edits. Reviewers
should reject cards where the code block and UI tell different stories.

## Action feedback

Use the existing `Toast` for one-time button and command results, such as copying,
preparing an export, saving a demo view, or choosing a menu command. Keep counts,
selection, progress, validation errors, and explicit lifecycle/event readouts
inline. An operation result must not overwrite those persistent values.

Gallery feedback uses `Toast::showOrUpdateToast` with the window-scoped key
`gallery.action-feedback`, top placement, and `QMargins(16, 50, 16, 16)` to clear
the title bar. Ordinary notices last 2200 ms; warnings and errors last 4500 ms.
Repeated actions update one notification and preserve keyboard focus. The Gallery
helper applies this policy; copyable examples show the equivalent public Toast API.

Report asynchronous results from their completion signals. A save dialog opening
means the export is ready, not that a file has been saved. C++ previews, displayed
source, PySide6 examples, and browser checks must use the same feedback semantics.

## Start with an atomic example

Put a small, runnable example of the component itself first. Add application
scenarios after it, with a short **Key usage** excerpt and a copyable **Full
example** for model data, services and supporting controls.

Keep composition on the page that owns it. For example, `DataGrid` demonstrates
its own selection, editing, scrolling and columns without `DataGridToolBar`.
`DataGridToolBar` may include a DataGrid because connecting to a table is its
purpose. Do not duplicate the combined workspace on both pages.

Preserve component defaults unless the card specifically teaches an override.
Scrollable collection examples must not enable scroll chaining just to scroll
the surrounding Gallery at the collection boundary.

## Entry Prompts

Single component:

```text
Follow docs/development/app-sample-optimization.md to optimize the <ComponentName> app examples.
```

Batch:

```text
Follow docs/development/app-sample-optimization.md to optimize these <Category> app examples:
<ComponentA>, <ComponentB>, <ComponentC>.
Handle each component independently and split commits when requested.
```

## Required Inputs

For each target component, inspect these sources before editing examples:

- Component API: `src/components/<category>/<Component>.h`
- Component implementation when behavior is not clear from the header:
  `src/components/<category>/<Component>.cpp`
- Component tests: `tests/components/<category>/Test<Component>.cpp`
- Current Gallery examples: `app/view/widgets/samples/<Category>Samples.cpp`
- Shared sample helpers: `app/view/widgets/samples/SampleBuilders.*`
- WinUI Gallery reference for the same or nearest equivalent component:
  `https://github.com/microsoft/WinUI-Gallery/tree/main`

Use the WinUI Gallery examples as semantic references, not as code to copy.
Map XAML/C# concepts to this repository's Qt API and local design conventions.

## Capability Matrix

Build a small matrix from the component tests before designing cards:

| Source | What to Extract |
| --- | --- |
| Default property tests | Required baseline example state |
| Property/signal tests | Independent properties that deserve cards |
| Input/keyboard/pointer tests | Interaction flows worth making visible |
| Layout/geometry tests | Size constraints, orientation, overflow, scroll range |
| VisualCheck tests | Existing visual states, theme behavior, disabled/empty states |
| WinUI Gallery examples | User-facing grouping and terminology |

Do not blindly create one card per test. Group closely related behavior when the
UI reads as one concept, but do not mix unrelated concepts in a single card.

## Acceptance Environments

Gallery examples are also the app-level acceptance input for reusable controls.
Every component route must build from public UILib APIs and survive these common
preview environments without clipping or app-owned behavior fixes:

| Environment | Evidence |
| --- | --- |
| Light and Dark | The component-page preview override plus semantic theme assertions |
| LTR and RTL | The same live preview tree with its layout direction changed |
| Enabled and disabled | The same preview tree with inherited enabled state changed |
| Keyboard focus | A focusable live control receives tab focus when the component supports input |
| Fractional/high DPI | The Gallery acceptance test runs in separate 125%, 200%, and 300% Qt processes |
| Hover and pressed | A focused component sample or component test renders the real interaction state |

Not every state applies to every component: a `Label`, for example, has no
pressed state. Marking an unsupported state as if the Gallery implemented it is
worse than leaving it out. High-contrast or reduced-motion behavior must first
exist as a UILib contract; the Gallery must not simulate it with application-only
style sheets or event filters.

The Gallery boundary check rejects private UILib headers under `app/`. If an
example needs a private implementation detail to look correct, fix the component
and its focused tests instead.

## Card Contract

Each `GallerySample` card should satisfy all of these requirements:

- `id` is stable and names the demonstrated capability.
- `title` describes one clear behavior or property family.
- `description` explains why the behavior matters to a user.
- Preview UI demonstrates only the card's semantic focus plus minimal supporting
  state needed to make it understandable.
- Snippet includes the key setup used by the preview: meaningful properties,
  signal/slot connections, model/content wiring, and button actions.
- The page-level **Use** section owns the shared `import fluentqt` declaration;
  do not repeat it in every PySide6 Source code card. Keep any additional
  PySide6 imports that the card actually uses so their public types remain
  identifiable, and remove unused names.
- Keep a Python call on one line when it fits comfortably within the 84-column
  Gallery reading target. Use 88 columns only as the hard ceiling for an
  indivisible expression. When the canonical C++ card intentionally wraps the
  same constructor or component method, mirror that semantic call/argument
  boundary in Python instead of relying on visual word wrapping. Do not carry
  preview-source wrapping into a shorter teaching snippet.
- Keep corresponding C++ and PySide6 snippets at the same teaching granularity.
  If the canonical C++ block is a focused fragment that assumes surrounding
  variables such as `painter` or `controlRect`, the Python block may assume the
  equivalent context too. Do not wrap it in a complete widget subclass, event
  override, and runnable setup merely to make that one block executable.
- Put preview-surface sizing in a named sample helper on both sides, such as
  `imageViewerSurface()` and `make_image_viewer_surface()`, so it stays out of
  both teaching snippets. A focused PySide6 helper keeps its `return`, as the
  C++ lambda returns the configured control to its caller.
- PySide6 icon examples use semantic constants such as
  `fluentqt.Typography.Icons.Add`. Never expose private-use font codepoints such
  as `"\uE710"` in a teaching snippet. Direct catalog names remain a supported
  low-level API, but semantic constants keep Python and C++ examples aligned
  and still resolve to the appropriate optical size.
- When the canonical C++ snippet uses a design token, the PySide6 snippet uses
  the corresponding public Python token instead of its current numeric value;
  for example, map `Typography::IconSize::Standard` to
  `fluentqt.Typography.IconSize.Standard`, not `16`. Preserve the exact semantic
  icon name used by C++ when several public aliases resolve to the same glyph.
- In PySide6 cards, construct a small fixed set of controls with explicit,
  role-named variables, matching the canonical C++ example. Do not hide two to
  eight fixed controls behind a one-use `values`/`specs` table, comprehension,
  factory, or `for` loop. Keep iteration when the data set is genuinely dynamic
  or the canonical example is specifically demonstrating repeated model data.
- A named helper may centralize shared behavior or configuration, but it must
  not obscure which public FluentQt controls the example creates.
- If the preview has interactive controls, the snippet names the same controls or
  equivalent variables and shows the same calls.
- If the snippet shows a behavior, the preview must make that behavior visible.
- Status labels are used when state changes are otherwise invisible, such as
  selected index, current route, offset, range, zoom factor, or selected item.

Avoid cards where the preview demonstrates several hidden features but the
snippet only says `auto* control = new Component(this);`.

## UI Guidelines

- Gallery-owned labels, helper text, sample names/model data, search keywords and
  displayed snippets use English in C++, PySide6 and WebAssembly. Gallery startup
  selects an English `QLocale` so sample dates do not mix with the host language.
  This is application policy, not a UILib locale override.
- Keep CJK/Unicode fixtures in component and browser input tests. Users may enter
  arbitrary Unicode text into a live text-input example; never filter, translate or rewrite
  their input to enforce the Gallery copy policy. Default demo models use English.
- Run `python3 tools/quality/check_gallery_language.py --self-test`. The existing
  Gallery boundary gate also checks C++/Python literals and generated snippets
  for accidental CJK copy, excluding comments and library/test sources. This
  mechanical check supplements the English copy review; it is not a language detector.
- Prefer existing Fluent components over raw Qt widgets when an equivalent
  exists.
- Reuse local sample helpers before adding new preview infrastructure.
- Use a rounded, token-driven surface when a complex preview needs a clear
  visual boundary.
- Keep dimensions stable with fixed sizes, `sizeHint()` synchronization, or
  responsive constraints so state changes do not reflow the card unexpectedly.
- Keep labels short and wrap status text when it can grow.
- Use multiple small cards instead of one large control panel when properties are
  conceptually independent.
- Do not add instructional text inside the preview that merely describes how to
  use the app. Use labels/status only when they represent live state.

## Snippet Alignment Checklist

Before finishing a component, check every card:

- Every visible toggle/button/selector has a corresponding snippet connection or
  property setup.
- Every non-default property that changes the preview's behavior appears in the
  snippet.
- Every snippet variable name matches the preview's role closely enough to be
  readable.
- The snippet does not include unrelated behavior that the preview does not show.
- The preview does not rely on hidden helper behavior that changes the component
  semantics without being represented in the snippet.

Small helper functions are acceptable in snippets when they keep the snippet
focused, but they must not hide the component API being demonstrated.

## Batch Strategy

When optimizing multiple components:

1. Work one component at a time.
2. Read the component API and tests before editing that component's app samples.
3. Keep helper additions local to the category sample file unless reuse is clear.
4. Build and run the focused test target for that component before moving on.
5. If commits are requested, split commits by component or by tightly related
   sample families.
6. Do not rewrite already accepted cards unless the current component requires a
   shared helper adjustment.

## Verification

For fast visual iteration, use the persistent
[Gallery preview workflow](gallery-preview-workflow.md), then verify the accepted
result against the compiled C++ SampleCard. The Python scene is not canonical
and does not replace the gates below.

At minimum, verify the Gallery target:

```bash
cmake --build --preset vcpkg-osx --target fluent_qt_gallery
```

Then run the focused component tests:

```bash
ctest --preset vcpkg-osx -L '^test_<component>$' --output-on-failure
```

If the component has important visual behavior that is not covered by automated
tests, use the VisualCheck binary or Gallery app for manual review. VisualCheck
tests are interactive by design and may be skipped in automated CTest runs.

For the cross-component acceptance matrix:

```bash
ctest --preset vcpkg-linux -L '^gallery_acceptance$' --output-on-failure
```

## Final Report

Summarize:

- Which cards were added or reworked.
- How UT and WinUI Gallery references informed the grouping.
- Build and focused test results.
- Any dirty worktree state intentionally left untouched.

<!-- docs-nav:bottom:start -->
---
[Contents](../SUMMARY.md) · [Development index](README.md) · [Gallery preview workflow →](gallery-preview-workflow.md)
<!-- docs-nav:bottom:end -->
