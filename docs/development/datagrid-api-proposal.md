# DataGrid API Contract

> **Status:** Accepted contract. The original DataGrid shipped in FluentQt 1.7.0.
> This document also covers additions on the current branch.

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › Accepted component contracts

[← Field API Contract](field-api-proposal.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [MultiSelectComboBox API Contract →](multi-select-combobox-api-proposal.md)
<!-- docs-nav:top:end -->

`fluent::collections::DataGrid` is a Fluent table surface built on
`QTableView`. It presents large two-dimensional models, column interaction,
selection, and delegate-based editing without becoming a data source, form
engine, or spreadsheet.

## Core boundary

DataGrid owns presentation and interaction state. The application remains
authoritative for:

- `QAbstractItemModel` data, headers, flags, sorting, filtering, paging, and
  persistence;
- a caller-supplied `QItemSelectionModel`;
- a caller-supplied `QAbstractItemDelegate`, including painting, editors,
  validation, and commit behavior; and
- domain schemas, loading, serialization, and business rules.

The view does not copy the complete model into an internal store. Normal cells
are delegate-painted, and editor widgets exist only while an index is being
edited.

## Public surface

DataGrid inherits `QTableView`, `FluentElement`, and `QMLPlus`. It reuses Qt
APIs wherever they already carry the contract:

- model, selection model, delegate, headers, sorting, grid, word wrapping, row
  and column sizing, and edit triggers remain standard item-view APIs;
- `selectionBehavior` remains the Qt item/row/column choice;
- `headerData()` and `QHeaderView` remain the column-label, visibility,
  resize, reorder, and sort boundary; and
- model flags and delegate behavior remain authoritative for editing.

FluentQt adds:

- the shared `fluent::collections::SelectionMode`;
- `placeholderText` and `isShowingPlaceholder()`;
- border and background visibility;
- selection, row and cell copying, an optional copy menu and rectangular paste;
- scroll chaining; and
- borrowed horizontal and vertical Fluent overlay scroll bars.

New properties follow the getter/setter/changed-signal pattern and remain
silent when their effective value does not change.

## Search, facets and column layouts

`fluent::layout::DataGridToolBar` composes `LineEdit`, `MultiSelectComboBox`,
`Button`, `DropDownButton` and `FluentMenu`. It borrows its DataGrid and wraps
controls at narrow widths without recreating them. Search text and selected
facet values are presentation state. Connect `searchTextChanged` and
`filtersChanged` to an application-owned proxy model; the toolbar never
replaces the grid model. Empty facet selection means no restriction in the
Gallery example. Values within one facet are combined with OR, and facets
are combined with AND by the example's proxy.

Column management uses logical column indexes. `setColumnVisible()` controls
visibility; `setColumnPinned()` places a column in the leading group. Pinned
columns preserve their order and share the model and selection model with the
scrolling surface. The auxiliary view is created only when pinning is used;
it paints delegates and does not create persistent cell widgets. Columns may
be resized or moved within their pinned/unpinned group. The toolbar prevents
hiding the final visible column, while the underlying Qt API remains available.

`saveColumnState()` returns versioned bytes containing order, widths,
visibility, pinning and sorting. `restoreColumnState()` validates the entire
record and its column count/header labels before changing the view. An invalid
or incompatible record is a no-op. Applications own storage and migration;
restoring a different model schema requires an application decision. Model
replacement/reset clears pinning; column insertion/removal shifts pinned
logical indexes.

`DataGridToolBar::saveView(name)` captures the search text, selected facet
values and column state in memory. Names are trimmed, nonempty and
case-sensitive. Reusing a name updates the saved view. `viewNames()` lists
the available names. `restoreView(name)` requires compatible column headers
and all selected facet options. It reports failure without clearing the
current criteria if either check fails. Removing a view with `removeView()`
leaves the current grid unchanged.

The Gallery offers two starting views, **All projects** and **In review**.
For persistence, the application can store the bytes returned by `saveViews()`.
`restoreViews(bytes)` replaces the saved collection without selecting a view.
Call `restoreView(name)` after attaching the grid and configuring its filters.
`viewsChanged` signals changes to the collection, including an update under
an existing name. The toolbar does not access storage or serialize row data.

## Appearance and motion

The table uses a flat header, 36-pixel default rows, 12-pixel cell padding,
and a subtle accent tint plus Fluent selection indicator. Text editing uses
the existing Fluent `LineEdit`; other editor types retain Qt's editor factory.
Models and custom delegates retain control of data and validation.

Hover, selection and sort-direction feedback use the shared fast transition
duration and decelerate curve. `animationEnabled` can disable local motion;
global `MotionPolicy` still controls Reduced/Disabled behavior. Selection
transitions are bounded to visible cells, including bulk selection on large
models. These APIs are exposed in C++, PySide6 and the shared WebAssembly build.

## Scale and lifetime

- Initial display, resize, and scroll work must follow visible cells plus a
  bounded margin, not total model size.
- Retained delegates, editors, indexes, and helper objects must not scale with
  the total row or column count.
- Models, selection models, and delegates remain caller-owned. Replacement or
  destruction disconnects the old object without extending its lifetime.
- Model reset, row/column changes, layout changes, and replacement must
  invalidate stale logical cells, editors, focus targets, and accessibility
  cache entries.
- Fluent overlay scroll bars mirror native ranges and remain borrowed internal
  children.

## Selection and columns

- Current index, selected indexes, activation, and row/cell selection remain
  distinct Qt concepts.
- Keyboard and pointer input use the same model and selection state.
- Header resize, reorder, hide/show, and sort requests stay in `QHeaderView`
  and the caller model; pinning retains only view layout metadata.
- Persisting column layout is an application responsibility.
- Model-provided accessible text and descriptions do not replace display or
  edit values.

## Copying read-only data

Press Ctrl+C (Command+C on macOS) to copy the selection. By default,
selecting one cell and pressing the shortcut copies that cell's text.
With `QAbstractItemView::SelectRows`, the same command copies the selected
rows. An active editor keeps its own text selection and copy shortcut.
Copying works independently of editing and `clipboardPasteEnabled`.

DataGrid and multi-column TreeView share three copy operations.

- `copyCell(index)` copies the displayed value at a model index.
- `copyRow(index)` copies that row across the visible columns.
- `copySelection()` copies the selection or the current cell if nothing is
  selected. Use `copySelection(true)` or `copyRow(index, true)` to include
  column headers.

Use indexes from the view's model, including when a proxy filters or sorts
the data. Copy reads `Qt::DisplayRole` in display order. Multiple cells use
tab-separated values with one record per row. Only rows and columns that
contain selected cells participate. For example, selecting A1 and C3 yields
two rows and two columns. The positions for C1 and A3 stay empty. Hidden rows
and columns are omitted. Pinned columns appear once. TreeView skips descendants
of collapsed nodes.

The built-in context menu is off by default. To enable it, keep Qt's default
context menu policy and call `setCopyMenuEnabled(true)`. Applications that
supply a custom menu can connect its actions to the same methods. Connect to
`copyCompleted(bool success)` before requesting a copy. A browser may report
the clipboard result asynchronously.

## Editing and validation

DataGrid is read-only until the caller enables inherited edit triggers, and an
index remains editable only when its model flags allow it.

- The default path keeps `QStyledItemDelegate` editor, commit, cancel, and
  geometry semantics.
- Enter, F2, Tab, and Escape travel through the real item-view/delegate path.
- A failed `setData(..., Qt::EditRole)` does not become a successful commit
  and does not cause DataGrid to synthesize a replacement value.
- Validation state may travel through application-defined model roles and a
  caller delegate. DataGrid reserves no public validation-role range.
- Only the active index may own a transient editor. Commit, cancel, model
  reset, model replacement, and view destruction release it.

Use `Field` as a reference for validation presentation. Keep table cell
feedback in the model and delegate instead of installing a widget per cell.

For optional batch editing, set the source on a
`fluent::collections::DataGridEditModel` and give the grid this proxy.
Keep a filtering proxy above it so that `pendingIndexes()` still includes
filtered-out rows. The edit proxy borrows the source and stages only edited
cell values. Editing and pasting through the grid use the same buffer.
The proxy rejects `clearItemData()` because clearing all roles would also
remove the source cell's metadata. Stage an empty value with `setData()`
when the source accepts empty values.
Changing the current row does not apply drafts.

To group a paste into one application undo step, start collecting edits at
`pasteStarted()` and finish at `pasteCompleted(applied, skipped, rejected)`.
Counts describe writes to the grid's model. A staged value may still fail
business validation. The Gallery order example clears undo history on source
refresh and requires an explicit choice between the latest and draft values
when they conflict.

Validate all drafts in the application, including hidden ones. Use
`originalValue()` for the review and `hasConflict()` to detect source changes.
`discardChanges()` drops drafts without writing. `applyChanges()` checks
conflicts before writing and stops on rejection. Earlier accepted writes
remain in the model and unwritten cells remain pending. Applications that
require an atomic commit must provide a transaction in their data layer.
Replacing, resetting or destroying the source clears its drafts.

## Accessibility

DataGrid exposes logical table, header, and cell semantics without creating a
child widget per cell.

- Caller-provided accessible names and descriptions remain authoritative.
- The placeholder becomes an automatic description only when no application
  description is present.
- Logical cells expose model-provided names, descriptions, focus, selection,
  read-only/editable state, and supported actions.
- Structural model changes produce the matching table-model accessibility
  change and invalidate cached logical interfaces.
- Platform-wide hierarchy enumeration that is unstable in the underlying Qt
  plugin remains a manual platform diagnostic rather than a FluentQt-specific
  automated gate.

## Cross-language and platform delivery

The installed C++ header, PySide6 facade, native and Python Gallery samples,
and WebAssembly Gallery share this model/view contract. Exact exports, routes,
and sample inventory come from generated manifests and catalogs rather than
hand-maintained counts in this document.

Python retains wrappers for caller-supplied models, selection models, and
delegates while they are installed, but Qt ownership does not transfer.

## Verification

The maintained `test_data_grid` target covers large-model bounds, model and
selection lifetime, structural changes, headers, sorting, keyboard selection,
editing, rejected commits, accessibility, scroll behavior, theme rendering,
RTL, and high-DPI presentation. Installed-package, PySide6, catalog, Gallery,
and WebAssembly gates protect the public delivery boundary.

## Deferred from the MVP

- Spreadsheet formulas, merged cells, pivoting, grouping, and tree tables
- Frozen rows, fill handles, and Excel-style range editing
- Built-in filtering UI, pagination, remote-data adapters, CSV import/export,
  and application persistence
- A FluentQt-owned column schema duplicating model header roles
- Built-in validation roles that could collide with application roles

Each addition needs a concrete use case and a separate compatible contract; it
is not an implicit DataGrid responsibility.

<!-- docs-nav:bottom:start -->
---
[← Field API Contract](field-api-proposal.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [MultiSelectComboBox API Contract →](multi-select-combobox-api-proposal.md)
<!-- docs-nav:bottom:end -->
