# Charts

> **Status:** Current contract

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Architecture](README.md) › Runtime contracts

[← Diagnostic reports](diagnostic-session.md) · [Contents](../SUMMARY.md) · [Architecture index](README.md) · [Files and feedback →](files-and-feedback.md)
<!-- docs-nav:top:end -->

Charts uses the existing Qt Core, Gui, and Widgets dependencies. It does not
require Qt Charts, Qt Graphs, a browser, or a third-party plotting engine.
Include `<FluentQt/Charts.h>` or the main `<FluentQt/FluentQt.h>` header.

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

## Change a presentation while data arrives

Bind the model once. Start from `option()` to retain any settings already
applied by individual setters. Here X holds Unix timestamps in milliseconds.

```cpp
using namespace fluent::charts;
ChartModel latency;
latency.setMaximumPoints(600);
latency.setPoints({{1704067200000.0, 18}, {1704067201000.0, 32}});
ChartView chart;
chart.setModel(&latency);
auto options = chart.option();
options.xAxisFormat = ChartView::UtcMilliseconds;
options.seriesColors = {QColor("#0078d4")};
options.valueSuffix = " ms";
options.legendVisible = false;
chart.setOption(options);

latency.appendPoints({{1704067202000.0, 24}});
options.type = ChartView::Bar;
chart.setOption(options);
```

`ChartOption` describes one presentation across all series. A fixed chart
rejects a different type. The first 32 palette entries correspond to series
or to slices in radial charts. Omitted entries use the theme. Colors are
adjusted for readability and High Contrast uses the system palette.
`gridLinesVisible` controls the horizontal grid above the baseline.
`UtcMilliseconds` formats X ticks and readouts in UTC. Explicit labels win.
For spans below one millisecond the axis shows numeric X ticks.
Raw X values in the model, selection, viewport and CSV retain their units.
Use `autoYRange = false` with finite `minimumY < maximumY` for a fixed Y scale.

`HeatMapChart` uses `HeatMapOption` with the same title, subtitle, value suffix,
grid and readout fields. Set `autoValueRange = false` with finite
`minimumValue < maximumValue` to fix the color scale. A nonempty
`customStops` list requires at least two valid colors with nondecreasing
positions in [0, 1]. Select `HeatMapChart::Custom` to use it.
Changes to labels or grid visibility reuse the matrix raster.

Both views apply a complete value copy. Automatic ranges ignore the supplied
limits and store 0 and 1 as placeholders. Read the resolved bounds on the view.
Use `validateOption()` to check a value without applying it and `applyOption()`
to commit it. Both return a structured result with the field and reason.
For a boolean or a message, `setOption()` and `optionError()` use the same
validation. Invalid input leaves the view untouched. An identical option
succeeds silently. Changed properties notify after the complete update,
followed by `optionChanged()`. Replacing the option in a handler supersedes
the previous notification sequence. Models, X zoom, matrix viewport, selection,
loading state and frame limits stay with the view. Setting `readoutEnabled` to
false hides the floating readout while keeping keyboard navigation available.

Try **ChartView → Chart presentations** in Gallery. Append batches, switch
between Line and Bar, then clear **Show readout** and navigate with arrow keys.

## Stable selection and late results

For measurements acquired in arbitrary X order, use `ChartData::InputOrder`.
The following scatter plot retains PCB-042 across a full refresh, even though
its row and measured value change. A second worker finishing against the same
old revision cannot overwrite that refresh.

```cpp
using namespace fluent::charts;
ChartModel boards;
boards.setSamples({{8, 12}, {3, 24}}, ChartData::InputOrder, {"PCB-041", "PCB-042"});
ScatterChart view;
view.setModel(&boards);
view.setSeriesId(0, "inspection");
view.setCurrentPointById("inspection", "PCB-042");

const auto before = boards.dataSnapshot();
const auto next = ChartData::fromSamples({{3, 25}, {8, 12}}, ChartData::InputOrder,
                                         {"PCB-042", "PCB-041"});
const auto applied = boards.replaceIfCurrent(next, before.revision());
const auto late = boards.replaceIfCurrent(before, before.revision());
// applied.success is true. The selected record is now at row 0.
// late.error is ChartValidationResult::RevisionConflict.
```

- Series IDs belong to the view and must be unique there. An empty ID clears a
  series ID. Data IDs belong to the snapshot. Provide one unique nonempty
  string per row or omit the entire ID list. Labels may repeat and can change
  independently. `dataId(row)` returns an empty string for an anonymous or
  absent point. `rowForId(id)` returns -1 when the ID is missing.
- Use `appendSamples(points, ids, labels)` for identified rows. Appends keep
  the model's order and ID mode. The incoming IDs must be distinct and must
  not collide with retained rows. Anonymous series allocate no per-row IDs.
  The optional lookup index uses O(N) storage and expected O(1) lookup.
- A surviving ID stays selected on replacement. Dropping that record clears
  the selection. `currentPointChanged` reports position changes.
  `currentPointIdChanged` reports identity changes, so moving the same
  record to another row does not trigger a second identity selection.
  An unknown ID passed to `setCurrentPointById()` leaves the selection intact.
- `ChartModel` and `HeatMapModel` assign revisions independently. Capture
  `dataSnapshot()` on the model thread and pass the value to the worker.
  Return the result to that same model's thread with the **original**
  revision. Newly constructed, unpublished snapshots have revision 0.
  `setDataSnapshot()` remains an unconditional replacement.
- A successful data change advances the revision once, including a combined
  eviction and append. Observe `revisionChanged` for the completed batch.
  The Qt row notifications can expose intermediate row counts. A rejected
  operation, republishing the same shared snapshot, or changing capacity
  without dropping data does not advance the revision. Reentrant data writes
  during publication are rejected.
- `validateOption()` checks a configuration without changing the widget.
  `applyOption()` checks and applies it in one call. Both and
  `replaceIfCurrent()` return a `ChartValidationResult`. Check `success` and
  branch on `error`. Paths such as `/seriesColors/1`, `/customStops/0` and
  `/revision` locate the input. Use `message` for display.

Try **ScatterChart → Track a board across updates** in Gallery. Reorder
the rows and try a stale update. The status shows the selected ID, one-based
row number and accepted revision. The API uses zero-based rows.

## Optional ChartTools

Basic charts, time and numeric axes, selection by ID, revision checks, CSV
and image export are part of `FluentQt::FluentQt`. Sorted data stores only
value summaries. Only input-order data allocates the extra X extrema index.
An ID lookup table is populated only for identified data.

For linked analysis, build the SDK with `-DFLUENT_QT_BUILD_CHART_TOOLS=ON`.
Standalone builds default to off. In the C++, PySide6 and WebAssembly
Galleries, open **Plugins → ChartTools** or search for the page name.

- **ChartToolsSession** has four independent examples. Use the first switch to remove
  and restore scatter colors, a threshold, a peak annotation and a trend
  line. Image export includes active marks. CSV export keeps the source values.
  In the second sample, select a row in the reverse-ordered table, hover
  either chart or hold Shift and drag to zoom. Disable individual links or
  the session. Disconnecting keeps the current range. Use **Reset range**
  to return to the full series. In **Oven readings**, toggle the combined
  temperature and heater power example to compare both effects at once.
  In **Save an analysis view**, select **Overview**, **Refresh data**, then
  **Peak**. The new first row moves reading T7 from row 8 to row 9. The
  selection follows T7 and restores the zoom, threshold and annotation.
  Zoom again, enter a note and choose **Save my view** to keep another view.
- **ChartDataset** compares 60 incoming records with time sorting, filtering,
  downsampling and five-minute reductions. The switch selects raw or processed
  data. These transforms need no active session.

**Charts → ScatterChart** demonstrates basic plotting and tracking a record
by ID. Both examples work without ChartTools.

For a bookmark, assign a stable ID to each series and to any selected point.
Call `saveBookmark(chart, name, note)` to save or replace the current X range,
selection, marks, color mappings and note. The session holds no copy of the
dataset. The application can inspect `bookmarkSeriesIds(chart, name)` to
reattach the same series before calling `restoreBookmark(chart, name)`.
The order may change. A different set of series or a missing selected point
returns false without selecting a neighbor. Read the note with
`bookmarkNote(chart, name)`. Bookmarks expire when the chart is destroyed
or the session is deactivated.

```cmake
find_package(FluentQt CONFIG REQUIRED COMPONENTS ChartTools)
target_link_libraries(my_app PRIVATE FluentQt::ChartTools)
```

Use a single session per group of views. Here `temperature` and `power` are
existing scatter and line views. The grid and temperature series share a
model, optionally through one or more Qt proxy models.

```cpp
#include <FluentQt/ChartTools.h>

auto* tools = new fluent::charttools::ChartToolsSession(window);
if (tools->activate()) {
    tools->linkXAxis({temperature, power});
    tools->linkSelection(temperature, grid);
    tools->enableBrush(temperature);
    tools->addThreshold(temperature, 68, "Limit");
    tools->addTrendLine(power);
}
```

For a different grid model, pass a column containing unique string IDs as
the third argument of `linkSelection()`. Provide its data role as the fourth
argument when needed. The series must carry matching IDs. Call the method
again after replacing a model or selection model. One binding per grid and
one X group per chart are supported in each session. Selection from a proxy
view reaches the chart on the next event loop turn so filtering can finish.
The chart retains a filtered record and selects it again when it reappears.
An ID column is indexed on demand. Edits, row changes and sorting invalidate
the index. Use `unlinkSelection(grid)` or `unlinkXAxis(chart)` to disconnect one
view while retaining its selection or range.

```python
from fluentqt.charttools import ChartDataset, ChartEncode, ChartToolsSession

fields = ChartEncode()
fields.xColumn = 0
fields.yColumn = 2
fields.idColumn = 1
expected = model.revision()
samples = ChartDataset.fromModel(table_model, fields)
result = samples.filterY(0, 100).sortByX().downsample(500).publish(model, expected)
if not result.success:
    print(result.path, result.message)

tools = ChartToolsSession(window)
if tools.activate():
    tools.linkXAxis([temperature, power])
    tools.enableBrush(temperature)
    tools.linkSelection(temperature, grid, 1)
```

- `ChartDataset::fromModel()` reads a flat model on its own thread. Use
  finite numeric X values or `QDateTime` cells, converted to Unix milliseconds.
  Numeric Y values may include NaN to mark gaps. Optional IDs must be unique
  and nonempty. Filtering includes both bounds and keeps gaps. Sorting is
  stable. Triangle sampling preserves gap rows, the endpoints of each segment,
  labels and IDs. It rejects limits below three or too small for those rows.
- `aggregateX(width, reduction)` reuses sorted input. Each zero-aligned bin
  uses its lower edge and the mean, sum, minimum, maximum or count of finite
  readings. A bin containing only gaps remains a gap. Aggregates have no
  source ID or label.
- For small inputs, `publish()` builds and publishes a snapshot on the model
  thread. For large inputs, record `expected = model.revision()` before
  starting work. Run transforms and `snapshot = samples.toChartData(order)`
  on a worker. Return to the model thread and call
  `model.replaceIfCurrent(snapshot, expected)`. Invalid inputs propagate
  through the chain. Both paths default to InputOrder. Pass SortedX explicitly
  for nondecreasing time series.
- X linking works on line, area and scatter charts. The first view supplies
  the initial manual range. Reset restores each chart's automatic bounds.
  A single vertical cursor follows X. Single-series charts also show the
  nearest projected Y value. Move the pointer away to clear the guides.
  Hold Shift and drag to zoom. Escape cancels a drag. Use `brushX()` from
  a keyboard-accessible control and `resetXRange()` to restore bounds.
- Link a table with a unique ID column to keep its selection in sync even
  when rows arrive in a different order. A matching new row is selected
  immediately. Tail appends extend the ID index without rereading earlier rows.
- Scatter `setVisualMap()` colors points by Y. Updating the default map
  (`series = -1`) preserves individual overrides in either call order.
  `clearVisualMap(chart, i)` restores the default for series `i`.
  Call `clearVisualMap(chart)` first to replace all maps. High Contrast keeps
  system colors.
- Thresholds, annotations and the brush remain visible across gaps in the
  current X range. Loading suppresses marks and brushing. Trends use only
  visible rendered samples and can change with zoom. Use the raw data for
  statistical analysis.
- ChartTools paints through a single borrowed `ChartExtension` per chart.
  A second session cannot take over that slot. Native C++ paint callbacks
  borrow the current coordinates and projected samples only for the call.
  Static marks and colors appear in images, PNGs and clipboard images.
  Selection, focus, cursor guides and the brush are interactive only.
  CSV always uses the underlying data.
- A session borrows its views and data. Keep Python wrappers alive or give
  them a Qt parent. Deactivation removes overlays and connections, retaining
  the current selection and ranges. Register links again after activation.
  WebAssembly uses the same C++ implementation.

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

- `fromPoints()`, `setPoints()` and `SortedX` require finite, nondecreasing X.
  `InputOrder` accepts finite X in acquisition order. Both allow duplicate X
  and use NaN Y for gaps. Infinities and mismatched label counts are rejected.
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
  updating or clearing its active `currentRow`. A reset of the selected model
  restores its selected data ID if present and clears anonymous selections.
- Sorted line, area and scatter projections binary-search the visible X range and query
  indexed bucket endpoints and extrema. Query work is bounded by the projection
  budget and index depth, rather than a full history scan. One outside point on
  each side keeps crossing segments visible. Automatic Y bounds cover the
  complete series and do not rescale with the X viewport.
- In `InputOrder`, `lowerBound()` and `upperBound()` return -1 because the visible
  rows may be disjoint. The full projection samples X and Y extrema in source
  order. A zoomed projection skips blocks outside the X window, retaining
  crossing segments for connected charts. Interleaved X values can require an
  O(N) scan on a viewport change. Rendering stays bounded by the point budget.
  This mode suits trajectories and inspection data. Prefer `SortedX` for high-rate
  time series.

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
| Bar / HorizontalBar | Grouped series. Dense sorted ranges use arithmetic means. Input-order bars use representative source rows. |
| Pie / Donut | Positive values from the first model only; up to 12 rows render directly, otherwise the first 11 rows plus an `Other` tail |

Small datasets render individual values. Dense sorted bar readouts identify the source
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
Disabling the readout leaves the selection marker and accessible value active.
Scatter plots outline the current point even when its readout is hidden.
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
selection, or attached models. They include static ChartTools marks and
color maps. They omit the data cursor, brush, hover readout and focus ring
while refreshing pending model changes against the current theme.
Invalid scales, empty dimensions or outputs above 16 million pixels return an
empty result. Rendering and encoding run on the GUI thread.

`exportCsv(visibleRangeOnly)` returns UTF-8 CSV with CRLF rows and the columns
`series,name,x,y,label,unit`. Series indexes disambiguate duplicate names;
numeric values use locale-independent precision, text cells are quoted, and
missing Y values are empty. Rows come from the original model rather than its
sampled projection. An explicit visible X range includes both endpoints.
Input-order CSV filters each row by X and preserves acquisition order. Its
six-column schema remains unchanged. Read stable IDs from the model.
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
