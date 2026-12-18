# Charts API proposal

> **Status:** Frozen C++ presentation contract; widget integration and rendering are deferred.

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › API, policy, and writing

[← Component API Conventions](component-api-conventions.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [Technical debt roadmap →](technical-debt-roadmap.md)
<!-- docs-nav:top:end -->

Agree on what callers can configure, observe and recover from before
implementing a renderer. The [current Charts contract](../architecture/charts.md)
remains the usage guide. This proposal addresses
[Discussion #177](https://github.com/calvinhxx/Fluent-Qt/discussions/177#discussioncomment-20481224).

## Frozen C++ contract

Include `<FluentQt/Charts.h>`. The [contract header](../../src/components/charts/ChartContract.h)
defines value types and two abstract interfaces in `fluent::charts`.
Neither widget inherits these interfaces yet. There is no runtime factory,
Python binding, new signal or graphics dependency. Keep using the
[current widget API](../architecture/charts.md) in applications.

| Abstract interface | Read by value | Replace atomically |
| --- | --- | --- |
| `ChartViewContract` | `ChartOption option() const` | `ChartOptionResult setOption(const ChartOption&)` |
| `HeatMapChartContract` | `HeatMapOption option() const` | `ChartOptionResult setOption(const HeatMapOption&)` |

Both interfaces have virtual destructors. They describe a GUI-thread
operation, not ownership of a widget or model. The following code accepts
a contract reference, **not** a current `ChartView&`:

```cpp
using namespace fluent::charts;

ChartOptionResult hideLegend(ChartViewContract& presentation)
{
    auto next = presentation.option();
    next.legendVisible = false;
    return presentation.setOption(next);
}
```

### Defaults and ownership

- `ChartCommonOption`: empty title, subtitle and value suffix; invalid text
  and background colors inherit Fluent tokens. Legend on, tooltip trigger
  Item (None disables it, Axis compares a shared coordinate).
- `ChartOption`: visible Value axes with empty titles, no series and empty
  center text/caption. Each `ChartSeriesOption` starts visible with Line,
  inherited color and no line-width override. An explicit width must be
  finite and positive. Axis kinds describe requested coordinates, not a
  promise that every renderer supports them.
- `HeatMapOption`: Matrix, Thermal, grid and color bar on, cell values off.
  Empty row/column lists use model labels; overrides must match the respective
  dimensions. Custom requires at least two valid color stops in nondecreasing
  order with finite positions in [0, 1]. Presets use theme colors.
- `ChartSeriesId` is an opaque unsigned 64-bit binding key; zero means
  unassigned. `ChartPointRef` carries it with a record ID and zero-based
  source indices. Empty data ID means index-only input; -1 means no index.
  IDs do not require metadata allocations in the existing XY model.
- Models, viewport, selection, loading, history capacity, drawing budget and
  frame rate stay outside the replacement. The interface does not add
  storage or change the current views' ABI.

### Acceptance rules for future implementations

`ChartOptionResult::success()` means `code == Ok`. On success the path and
message are empty and seriesId is zero. On failure use the stable code and
zero-based field path, not translated message text. Supply the offending
binding ID when available. Validate binding identity first, then types and
buckets, then presentation fields. Report the first error in input order;
for missing bindings use binding order.

| Error | Example path |
| --- | --- |
| DuplicateSeries, UnknownSeries (including retired IDs) | `/series/1/id` |
| MissingSeries | `/series` |
| InvalidType, FixedType, IncompatibleTypes, BucketMismatch | `/series/1/type` |
| InvalidAxis, InvalidStyle | `/xAxis/type`, `/series/0/lineWidth` |
| InvalidCoordinateMode, InvalidColorScale | `/coordinateMode`, `/colorScale` or `/colorStops/0` |
| LabelCountMismatch | `/rowLabels` or `/columnLabels` |

InvalidAction and UnknownData are reserved for future interaction validation.
No action dispatcher is shipped. The [contract tests](../../tests/components/charts/TestChartView.cpp)
check signatures, defaults, copy isolation and sentinels without constructing
a view. They do not establish runtime acceptance or rendering support.

### Change a presentation during streaming

This is a future acceptance scenario, not runnable widget code.
Bind two caller-owned models once. Both count events in the same time buckets.
In this proposed call sequence, changing the request layer to bars leaves
the error layer as a line. Producers continue appending to the same models.

```cpp
// The host has already bound requests and errors, in that order.
// view is a ChartViewContract&.
auto next = view.option();
next.series[0].type = ChartView::Bar;
next.series[1].type = ChartView::Line;
const auto result = view.setOption(next);
```

- `option()` returns a detached value with one entry per binding. Assign an
  opaque ID when binding a model. Removing or destroying it retires that ID.
  A new model never inherits the old entry by position.
- `setOption()` replaces the whole presentation. Require exactly one entry
  per live ID. Reject duplicate, missing or stale IDs and incompatible
  types before changing any property. Return the failing path, for example
  `/series/1/type`. A rejected update emits no property changes.
- Existing setters update the same state. A successful batch exposes all
  changes before notifying observers, once per changed property. Reapplying
  the current value emits nothing. Keep viewport and selection outside options.
- On the generic host, `setChartType()` sets all layers to one type.
  For mixed layers, `chartType()` must report the first binding's
  type; use `option().series` to inspect every layer. Fixed widgets reject
  conflicting options. Pie and donut still display only the first series.
- Initially allow only line and bar layers with shared X buckets and one Y
  scale. Draw bars first. Reject mismatched buckets rather than aligning
  records by row number. Heat maps retain their matrix model.

## Discussion #177: remaining design requirements

Beyond the value types above, the following items are design targets, not
implemented APIs.

The numbers and priorities below follow the linked comment. They guide API
review, not release dates. Keep the existing `QPointF`, `setModel()` and
`appendPoints()` path simple. Advanced metadata must not force compact XY
series to allocate a variant list or string ID for every point.

### P0: identity and ordering

**3. Stable identity.** A series ID identifies a binding. A data ID identifies
a source record independently of its display name and current row. Include
both IDs and the current source index in point events. Store selections by
ID, even when a series is hidden. After sorting, filtering or dropping the
first 20 rows, resolve PCB-042 to its new position for table and chart
highlighting. Clear its selection on eviction, not on temporary hiding.
For index-only inputs, do not promise persistence across a reset.

**5. General data versus ordered series.** Make ordered X an explicit
capability. Accept unordered scatter coordinates and acquisition-order
trajectories through a general adapter; sorting would change the path.
Keep finite, nondecreasing X for indexed `ChartModel` data so binary range
search, incremental multilevel summaries and sliding windows remain viable.

### P1: data publication and acceptance

**1. Multidimensional records.** Give each dimension a unique name, type and
display label. A row carries an ID, a repeatable display name, dimension
values and a validity flag. An invalid `QVariant` represents a missing field,
not zero. An invalid row retains its source index and ID but contributes no
geometry. Break a line at missing samples.

**2. Encode mappings.** Resolve dimensions by name or index before drawing.
Two series can share a table and map X to time while mapping Y to requests
or errors. Allow an ordered list of dimensions per channel, such as open,
close, low and high for a candle. Review radius, angle, geographic and
parallel channels separately from renderer support.

**4. Versioned snapshots.** Workers can read immutable snapshots and prepare
replacements. Commit on the model thread. Reject a replacement based on
revision 10 if revision 11 has committed. Only successful publications
increment the model-assigned revision. Keep held snapshots valid, reject
reentrant writes during notification and evaluate shared chunks for frequent
appends and prefix removal.

**7. Structured validation.** Use a common validation result for data,
options and actions: success, machine-readable error code, field path and
diagnostic message. For example, report `InvalidDimension` at
`/series/0/encode/x`. Include the affected series ID when known. Reject an
invalid option batch atomically, retaining the previous options and frame.

**10. Independent acceptance.** A successful model publication does not
guarantee that each binding can use it. If revision 12 removes temperature,
retain revision 11 for the temperature series while pressure can advance to
12 in the same view and in other views. Report the attempted revision via
`modelUpdateRejected(revision, result)` for a model-wide rejection or
`seriesModelUpdateRejected(seriesId, revision, result)` for a binding.
Readouts and CSV use each series' accepted snapshot. For shared buckets,
check compatibility against the other accepted layers before advancing.

### P2: interaction and extensibility

**8. Actions and events.** Route pointer, keyboard and external commands
through `dispatchAction(action)`. Cover highlight and downplay, selection
and deselection, tooltip visibility, zoom, legend selection and restore.
Expose `interactionState()` for inspection and restoration. Carry the origin
through linked views so they do not echo the same action.

| Action result | State | Returned event and `chartEvent` signal |
| --- | --- | --- |
| Invalid | Unchanged | Neither; return validation details |
| Valid, already applied | Unchanged | Neither; return success |
| Valid, changed | Updated before notification | Return the event and emit it once |

**6. Data topology.** Separate protocol support from drawable chart types.
Review these shapes before adding type-specific public APIs:

| Shape | Required relationships | Example use |
| --- | --- | --- |
| Table | Rows and named dimensions | XY plots and statistical summaries |
| Hierarchy | Roots and child nodes | Tree maps |
| Graph | Edge ID, source and target IDs, optional weight | Flow diagrams |
| Paths | Ordered vertices grouped by path | Trajectories |

Keep the dedicated heat map matrix. Accepting a shape in the data protocol
does not imply a renderer exists for it.

**9. Layout and rendering.** A data snapshot represents one business data
revision. A render snapshot captures the accepted series revisions, options,
viewport, widget size and interaction state for one frame. Layout owns
coordinate conversion and visible ranges. Resize invalidates layout, not
business data. Hover changes interaction state, not the model. A renderer
can rebuild resources from the accepted frame.

### 11. Performance controls across all priorities

Keep `maximumPoints` (retained history), `maximumPointCount` (drawing budget)
and `maximumFrameRate` (refresh rate) independent. For example, retaining
100,000 samples with a 2,000-point budget at 30 fps must not throttle ingestion.

- Coalesce updates into the next frame and skip unnecessary drawing while
  hidden. On show, use the latest accepted state.
- Derive a sampling budget from viewport pixel width within the configured
  limit. Compare optional MinMax and LTTB strategies against the existing
  extrema-preserving path. Test gaps, spikes and source-index/ID recovery.
- Distinguish the full source range, visible range and sampled drawing range.
  Compare series by X rather than sampled offset. Export raw rows, not
  representative points.

## Integration gates before implementation

1. **Review widget integration.** Verify the frozen defaults, error codes,
   mixed-type getter and ID lifetime. Specify notification order. Record C++ and Python
   examples for initial binding, partial edits via read-modify-write, stale
   options and model destruction. Check existing callers against the
   [API conventions](component-api-conventions.md).
2. **Define runtime fixtures.** Agree on expected results for each example,
   including rejected updates, selection after eviction and independent
   view failures. Record the accepted signatures and behavior before
   starting backend work. No public option may require a graphics API.
3. **Implement against the contract.** Start with QPainter on Qt 5.15 and
   Qt 6.2+. Check setter parity, mixed-layer alignment, keyboard readouts,
   accessibility and export. Keep history capacity, point budget and frame
   rate independent.

## Deferred backend evaluation (no QRhi work in this phase)

Share layout, sampling, projection and hit testing. Keep image export on
QPainter. Evaluate QRhi for data layers in an optional Qt 6.6+ plugin with
a private `GuiPrivate` dependency and a matching Qt build. Keep graphics
dependencies out of base package discovery. On plugin absence, initialization
failure or device loss, redraw the accepted frame with QPainter and retain
the viewport and selection.

Use the [Charts benchmark](../architecture/charts.md#verification) with the
same machine, scale and point budget. Compare frame-time percentiles, upload
cost and peak memory across a million points and 30 viewport changes. Check
streaming and device loss separately on native backends. Require repeatable
gains and equivalent interaction results before shipping acceleration.

<!-- docs-nav:bottom:start -->
---
[← Component API Conventions](component-api-conventions.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [Technical debt roadmap →](technical-debt-roadmap.md)
<!-- docs-nav:bottom:end -->
