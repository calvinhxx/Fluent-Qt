# Charts

> **Status:** Current contract

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Architecture](README.md) › Runtime contracts

[← Diagnostic reports](diagnostic-session.md) · [Contents](../SUMMARY.md) · [Architecture index](README.md) · [Files and feedback →](files-and-feedback.md)
<!-- docs-nav:top:end -->

Charts uses the existing Qt Core, Gui, and Widgets dependencies. It does not
require Qt Charts, Qt Graphs, a browser, or a third-party plotting engine.
Include `<FluentQt/Charts.h>` or the main `<FluentQt/FluentQt.h>` header.

The [presentation contract](../development/charts-api-proposal.md#frozen-c-contract)
is available as C++ value types and abstract interfaces only. The current
widgets do not implement `option()` or `setOption()`. Use the setters below.

The separate [data and interaction protocols](../development/charts-api-proposal.md#opt-in-data-and-interaction-protocols)
require `<FluentQt/ChartProtocol.h>`. Read-only versioned snapshots, atomic
series batches and legend overrides are protocol definitions only. They do
not change how existing charts bind models, ingest points, handle input or
export data. The [scene contract](../development/charts-api-proposal.md#gate-1-scene-contract-freeze)
uses the same opt-in header. Its series catalog is not a list of drawable
widget types.

## Model and view

`fluent::charts::ChartModel` is a `QAbstractTableModel`: column 0 is X,
column 1 is Y, and optional vertical headers contain category labels. One
model represents one series. Applications own models; `ChartView` borrows up
to 32 of them and removes a series when its model is destroyed. Multiple chart
or Qt table views can share the same model. The Python view retains model
wrappers without changing QObject parents.

```cpp
auto* model = new fluent::charts::ChartModel(this);
model->setName("Requests");
model->setPoints({{0, 18}, {1, 32}, {2, 24}});
auto* chart = new fluent::charts::AreaChart(this);
chart->setModel(model);
```

`ChartView` accepts indexed `ChartModel` instances. It does not silently scan
an arbitrary `QAbstractItemModel` to discover bounds on each repaint.
Applications adapting a database or another Qt model should publish a
prepared `ChartData` snapshot.

## Dedicated components

Use `LineChart`, `AreaChart`, `BarChart`, `HorizontalBarChart`, `PieChart`,
`DonutChart`, `ScatterChart`, or `Sparkline` for a fixed presentation. Each has
its own public header and renderer translation unit. Their type stays fixed,
including when addressed through a `ChartView*`; `setChartType()` remains an
option on the generic `ChartView` host.

The common host owns borrowed-model connections, frame scheduling, axes,
legend, data cursor, value readout and accessibility. The private renderer
contract owns projection and drawing; Cartesian sampling and radial sector
geometry are shared helpers. There is one factory dispatch, not a shared paint switch.
Adding a presentation does not add branches to the existing renderers.

The approved [Figma study](https://www.figma.com/design/eReWc8M7FqwF4PwUwRNEdf?node-id=7-15)
owns the visual direction: 24px card padding, Fluent typography, restrained
blue/teal series, quiet grids and shared hover readouts. `subtitle` and
`valueSuffix` describe units without changing the data. `setYRange(0, 100)`
keeps percentage tracks proportional to 100%. Automatic Y bounds use rounded
ticks. A DonutChart can show caller-supplied `centerText` and `centerCaption`;
these are not implicitly computed totals. Radial legends move below the plot
at narrow widths and expose `heightForWidth()` to Qt layouts. Sparkline owns
only the trend, without a metric or card.

`setLoading()` is host-controlled presentation while a snapshot is prepared;
it does not introduce a worker or alter model ownership. Disabled, empty,
hover and keyboard-selection states use the same component.

## Large data and streaming

- X must be finite and nondecreasing. Duplicate X values are allowed. A NaN Y
  marks missing data; infinities and mismatched label counts are rejected.
- `ChartData::fromPoints()` validates data and builds a multilevel min/max,
  count, and normalized-sum index in O(N). Its raw storage and index use O(N)
  memory. Copies share storage.
- Build large snapshots on a worker and deliver them to
  `ChartModel::setDataSnapshot()` on the model's thread, for example through a
  queued invocation guarded by `QPointer`. Model and widget operations stay on
  the GUI thread. `setPoints()` is the synchronous small-data convenience.
  Releasing the final reference to an old snapshot can still free O(N) storage;
  for latency-sensitive replacements, retain and release that snapshot on the
  worker after publication. Single-thread WASM must schedule data preparation
  outside interactive frames; it cannot use the desktop worker pattern.
- `appendPoints()` validates just the incoming batch, emits one insertion
  notification, and updates the affected index tail. Append batches, not one
  point per event. Holding an old snapshot or input vector can force an O(N)
  copy on the next write. Release those references before streaming.
- Set `ChartModel::maximumPoints` (default `0`, unbounded) to maintain a
  bounded sliding window automatically. When capacity is exceeded during
  `appendPoints()`, oldest leading rows are evicted first (`rowsRemoved`) before
  appending (`rowsInserted`) using an amortized front offset inside `ChartData`
  so existing multilevel index blocks stay intact without rebuilding the full
  prefix; if a single batch already meets or exceeds `maximumPoints`, only the
  newest tail is retained via `modelReset` (or `rowsInserted` on an empty
  model). Calling `setDataSnapshot()` or `setPoints()` while capped trims to
  the tail without mutating the caller's snapshot, and lowering
  `maximumPoints` below `rowCount()` evicts excess leading rows immediately.
  `ChartView` responds to `rowsRemoved` by invalidating cached projections and
  updating or clearing its active `currentRow`. A model reset clears the cursor
  only when that model supplies the selected series.
- Line/area/scatter projections binary-search the visible X range and query
  indexed bucket endpoints and extrema. Query work is bounded by the projection
  budget and index depth, rather than a full history scan. One outside point on
  each side keeps crossing segments visible. Automatic Y bounds cover the
  complete series and do not rescale with the X viewport.

- The total representative-point limit defaults to 4096 and is further limited
  by viewport resolution. Cached projections are reused on ordinary repaints.
  Dense strokes draw independently and area fills use adjacent trapezoids,
  avoiding Qt rasterization of a large overlapping path. Dense line strokes use
  flat caps without antialiasing; zoomed detail restores round caps and
  antialiasing.
  Data notifications coalesce at 30 Hz by default (configurable from 1 to 60);
  hidden views stop scheduling work and refresh once when shown. Resize and
  explicit configuration changes rebuild immediately.
- This is an in-memory model, not an unlimited-history store. Applications
  decide retention and publish a bounded window when history grows indefinitely.
  Rendering budgets do not remove input parsing, indexing, or storage costs.

## Discrete Heat Map (`HeatMapChart` and `HeatMapModel`)

`HeatMapModel` and `HeatMapChart` extend the same pure-Widgets, caller-owned
model architecture to 2D scalar matrices up to `1000 × 1000` (and larger snapshots
up to 16M cells built off-thread via `HeatMapData::fromValues()`,
`HeatMapData::fromMatrix()`, or `HeatMapData::fromStdMatrix()`):

- `HeatMapData` validates rectangular geometry in a single row-major `double`
  buffer, precomputing finite extrema (`NaN` marks missing/transparent gaps;
  infinities are rejected) without mutating source matrices.
- `HeatMapChart` maps finite matrix cells through a 1024-entry premultiplied
  color lookup table into one cached raster image (`rasterBuildCount()`),
  avoiding per-cell vector draw calls inside `paintEvent()`. Resize, hover,
  cursor moves, axis bounds, grid lines, and visible sub-region changes reuse
  that cached raster without remapping values. Ordinary repaints coalesce single-cell
  edits and incremental row updates at `maximumFrameRate`. An explicit image
  export uses the latest snapshot immediately.
- `HeatMapModel::maximumRows` (default `0`, unbounded), `appendRow()`,
  `appendRows()`, and `appendValues()` support rolling spectrogram and
  waterfall matrices without whole-matrix reallocations on every frame. Adding
  rows to an empty model initializes columns via `modelReset`; appending while
  capped emits `rowsRemoved` for evicted leading rows then `rowsInserted` for
  the new batch (or `modelReset` when a single batch already fills
  `maximumRows`). When a large window loses its last minimum or maximum, the
  model caches finite ranges for blocks of 512 cells. Later rotations combine
  those summaries and scan only the partial leading block.
  When an active `valueRange` matches the cached raster and the
  pushed window rolls steadily (`rowsRemoved(0..)` matched by appended bottom
  rows), `HeatMapChart` shifts existing raster scanlines and LUT-maps only the
  newly arrived rows while keeping selection and visible regions synchronized.
- `coordinateMode` switches between `Matrix` (top-left origin, discrete labels)
  and `Cartesian` (bottom-left origin, Y increasing upward, physical `xBounds` /
  `yBounds` ticks). `colorBarVisible`, `gridLinesVisible`, `minimumCellSize`,
  `cellPadding`, `valueRange`, and `setVisibleRegion()` customize display and
  sub-region inspection on demand. Replacing a zoomed matrix resets its visible region and
  emits `visibleRegionChanged()`. In PySide6, `cellAt(position)` returns a
  `(row, column)` tuple or `None` outside a visible cell, including cell padding.
  Mouse and keyboard selection stay active between scheduled frames. The readout uses
  the current model value. The loading placeholder suspends selection and activation.
- `exportCsv(visibleRegionOnly)` produces wide UTF-8 CRLF CSV matching the raw
  matrix rows and columns. Each painted frame uses one model snapshot. CSV captures the
  current snapshot at the time of the request. Large desktop clipboard copies format
  the snapshot on a worker, then write it on the GUI thread. Web copies start in the
  input event so the browser can grant clipboard access.
  The functions `exportImage()` / `copyImage()` / `copyData()` share
  the `ChartView` non-interactive export and clipboard guarantees.
  Hidden widgets use their current size for export and cell geometry even
  when Qt has deferred the resize event.
- Matrix axes use the actual spacing between cell centers to skip labels
  on dense grids. Mouse hover and activation preserve fractional coordinates
  so a subpixel cell center maps back to its original row and column.

The Gallery **Find hot cells and inspect profiles** example indexes the
original values from 70 to 100 °C before rendering. Rings identify matches
in dense rows or columns. Hovering or clicking a ring targets the nearest
matching cell center. Larger cells have inset outlines. Choosing a match calls
`setVisibleRegion()` and `setCurrentCell()` on the original matrix. Escape
closes an open match list first. With the closed picker or heat map focused,
Escape restores the full matrix so the same match can be located again.
The linked `LineChart` uses all values in the selected row or column, including
gaps. Moving within the same profile only moves its cursor. Activating the
same cell again realigns a cursor that was moved independently.
The example's alternative contour and relief views use a 40 × 40 grid of
block means. The contours follow discrete 10 °C bands. These summaries are
separate from the chart's color mapping and raw CSV export. Each inspector
retains the two fixed presets on demand as shared `HeatMapData` snapshots with
their means and candidate cells. The terrain retains one rendered surface
for its current data, size, pixel ratio, theme and tilt. Changing the filter
redraws the markers without rebuilding that surface.

## Presentations and aggregation

| Type | Representation |
|---|---|
| Line / Area / Sparkline | Bucket endpoints and extrema; conservative breaks around missing data |
| Scatter | Representative sampled points; not a density estimate |
| Bar / HorizontalBar | Grouped series; dense source ranges become arithmetic-mean bars |
| Pie / Donut | Positive values from the first model only; up to 12 rows render directly, otherwise the first 11 rows plus an `Other` tail |

Small datasets render individual values. Dense bar readouts identify the source
range and mean; pie tails identify the count and fraction. Pointer activation
emits `rangeActivated(series, first, last)`, a half-open source range. Keyboard
activation addresses one original row. Raw data stays accessible through the
model; aggregation does not mutate it. Missing-data buckets may show isolated
representatives instead of joining across a gap.

Use `setModel()` for Pie and Donut. Additional models passed to `addSeries()`
remain attached for generic `ChartView` presentation changes, but these radial
presentations draw only `seriesModel(0)`.

Log axes, stacked bars, financial series, density plots, editable points, and
GPU rendering are outside this initial module. Category labels appear on bar axes, in
readouts, and in pie legends; numeric axes use the widget locale.

## Interaction and accessibility

Data strokes and legend swatches use the chart semantic roles in
[`ChartTokens_p.h`](../../src/design/ChartTokens_p.h), the configured accent and
contrast adjustment against Fluent neutral surfaces. HighContrast uses the
theme chart palette. `BarChart` uses block legend swatches, `ScatterChart` uses
dots, and line legends preserve the series stroke styles.

### Readout layout

Hover hit testing reads cached projections. Each chart lazily reuses one passive
`Popup` with `Label` children for its readout; the popup supplies the shared
surface, shadow, theme, and placement lifecycle. It does not take focus or
intercept pointer events. The number of labels is bounded by the visible series,
not the data points.

Readout width follows the text within the chart's available space. Headings
and series names wrap instead of eliding; values use their
measured width and move below the name when two columns do not fit.
Comparison rows are limited by their measured height; any remaining series
are reported as a count, with the active series always shown first.

### Values and series comparison

`LineChart` and `AreaChart` show a shared readout at the active point's X.
The active series keeps its exact value; a keyboard-selected raw row is read
directly when absent from the projection. Other series appear only when their
cached projection contains
an exactly equal X. Nearby samples are omitted. The active series appears first
and uses Fluent `BodyStrong` typography, including keyboard selections. Bar,
radial and scatter readouts describe only the selected series or aggregate;
Sparkline shows cursor markers without a readout panel.

### Pointer and keyboard

The outer focus ring appears for keyboard navigation and hides on mouse clicks.
Mouse selection retains the data cursor without outlining the card. Readouts
close when the pointer moves away from data, leaves the chart, or focus leaves
the chart. Hiding, disabling, deactivating, or invalidating the chart also
dismisses the readout without clearing the selected raw point. Keyboard
navigation and explicit `setCurrentPoint()` calls show the current value again;
keyboard navigation takes precedence over a stationary pointer's hover.
Left/Right and Home/End navigate original rows; Up/Down select a series;
Enter/Space activate a row. For Cartesian presentations, Ctrl+wheel zooms the X
range. Escape consumes the key only when it restores an explicit X range to
automatic bounds. With automatic bounds, or for Pie and Donut, Escape follows
Qt key propagation so the parent dialog can apply its own close policy. After
resetting a zoomed chart, a second Escape can close the parent dialog.
Applications can set an exact viewport through `setXRange()`. Pie and Donut
always use the complete first model and ignore X-axis zoom.

### Accessible values

The root accessible role is Chart, with the application-supplied name and
description taking precedence. The current raw value is exposed as accessible
Value, with next/previous actions and value-change events. No widget or
accessible-object tree is allocated for every point. Applications needing a
tabular alternative can attach a Qt table view to the same model.

## Export and clipboard

All eight dedicated chart components inherit the same export and clipboard
operations from `ChartView`. Export is independent of the Gallery workbench.

`exportImage(scale)` and `exportPng(scale)` render the current logical layout at
the requested pixel scale without affecting the live widget's geometry,
selection, or attached models. They omit the data cursor, hover readout, and
focus ring while refreshing pending model changes against the current theme.
Invalid scales, empty dimensions or outputs above 16 million pixels return an
empty result. Rendering and encoding run on the GUI thread.

`exportCsv(visibleRangeOnly)` returns UTF-8 CSV with CRLF rows and the columns
`series,name,x,y,label,unit`. Series indexes disambiguate duplicate names;
numeric values use locale-independent precision, text cells are quoted, and
missing Y values are empty. Rows come from the original model rather than its
sampled projection. An explicit visible X range includes both endpoints.
Pie/Donut export the complete first series, matching their presentation.

CSV work and result memory grow with the exported row count. Applications with
large streaming histories should export bounded snapshots outside interactive
updates. The export methods return their results synchronously. File selection and storage
belong to the application. Gallery uses Qt's host-aware `saveFileContent` for
desktop saves and browser downloads.

`copyImage(scale)` and `copyData(visibleRangeOnly)` report completion through
`imageCopied(bool)` and `dataCopied(bool)`. Desktop CSV copies of at least 65,536 rows share the built-in model's
copy-on-write data snapshot and encode it on a worker. The first concurrent
append may detach shared data. For model subclasses, including binding wrappers,
the GUI thread reads the virtual coordinates before dispatching the worker.
The worker never reads a live model.
A newer copy supersedes a pending result. Browser copies start within the input
event. The clipboard compatibility adapter owns browser promises and suppresses completion after the requesting view is
destroyed. Browser permissions can deny a copy; the Gallery offers Save PNG/CSV
as an alternative and never reports a denied write as successful.

## Verification

`test_chart_model` covers validation, batch signals, snapshot independence,
index updates, extreme values, gaps, and million-point extrema preservation.
`test_chart_protocol` checks the presentation, data and interaction contracts
without constructing a chart widget.
`test_chart_view` covers non-owning model lifetimes, bounded model reads, cached
repainting, coalesced streaming, hidden views, all eight presentations, themes,
narrow geometry, and accessible keyboard navigation. `ChartViewTest.VisualCheck`
is a separate native review surface. The Gallery has a route for each dedicated component; `chart-view` demonstrates
runtime presentation changes and model sharing.

Point-count and query-count assertions are portable performance contracts.
For repeatable native measurements, run
[`benchmark_charts.py`](../../tools/dev/benchmark_charts.py) with the matching
PySide6 interpreter and `PYTHONPATH=<binding-build>/python`. It defaults to a
million points and 30 viewport changes per presentation; `--output` saves the
platform fingerprint and raw timings as JSON. Use a Release binding build.

Elapsed timings depend on the machine, Qt build, scale factor, and data shape;
they are diagnostics rather than universal frame-time guarantees.

<!-- docs-nav:bottom:start -->
---
[← Diagnostic reports](diagnostic-session.md) · [Contents](../SUMMARY.md) · [Architecture index](README.md) · [Files and feedback →](files-and-feedback.md)
<!-- docs-nav:bottom:end -->
