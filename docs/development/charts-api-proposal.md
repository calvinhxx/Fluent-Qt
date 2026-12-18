# Charts API proposal

> **Status:** Frozen C++ presentation contract and opt-in data, interaction and scene protocols. Widget integration and rendering are deferred.

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › API, policy, and writing

[← Component API Conventions](component-api-conventions.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [Technical debt roadmap →](technical-debt-roadmap.md)
<!-- docs-nav:top:end -->

Agree on what callers can configure, observe and recover from before
implementing a renderer. The [current Charts contract](../architecture/charts.md)
remains the usage guide. This proposal addresses
[Discussion #177](https://github.com/calvinhxx/Fluent-Qt/discussions/177#discussioncomment-20481224).

## Frozen C++ contract

Include `<FluentQt/Charts.h>`. The [contract header](../../src/components/charts/ChartTypes.h)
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
No action dispatcher is shipped. The [contract tests](../../tests/components/charts/TestChartProtocol.cpp)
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

## Opt-in data and interaction protocols

Include [ChartProtocol.h](../../include/FluentQt/ChartProtocol.h) explicitly.
Neither the Charts nor the FluentQt umbrella imports it. The declarations
reuse `ChartSeriesId`, `ChartPointRef` and the action validation codes from
the presentation contract. No existing model or widget implements the new
interfaces. There are no new signals, registered metatypes or Python bindings.

### Data and mappings

[ChartDatas.h](../../src/components/charts/ChartDatas.h)
keeps the general dataset separate from compact `ChartData`. A producer can
describe a metric once and map two series to different columns without
copying the table into the presentation:

```cpp
#include <FluentQt/ChartProtocol.h>
using namespace fluent::charts;

ChartDataset metrics;
metrics.dimensions = {
    {QStringLiteral("t"), ChartDimensionType::Time, QStringLiteral("Time"), QStringLiteral("ms")},
    {QStringLiteral("cpu"), ChartDimensionType::Number, QStringLiteral("CPU"), QStringLiteral("%")},
    {QStringLiteral("gpu"), ChartDimensionType::Number, QStringLiteral("GPU"), QStringLiteral("%")}
};
metrics.topology = ChartTable{{
    {QStringLiteral("sample-1"), QStringLiteral("Host"), {1000, 32.5, QVariant()}, true},
    {QStringLiteral("sample-2"), QStringLiteral("Host"), {2000, 36.0, 0.0}, true}
}};

ChartSeriesMapping cpu;
cpu.seriesId = 1; // illustrative live binding IDs
cpu.ordering = ChartOrdering::NondecreasingX;
cpu.encode.x = {QStringLiteral("t")};
cpu.encode.y = {QStringLiteral("cpu")};
auto gpu = cpu;
gpu.seriesId = 2;
gpu.encode.y = {2}; // zero-based column index
```

- Dimension names are unique and nonempty. Number is finite, Integer is
  integral, Time is milliseconds since the Unix epoch, Boolean is a bool,
  and Text and Category are strings. Labels and units are display metadata.
  Each row has one value per dimension. Invalid QVariant means missing;
  a numeric zero is data. An invalid row retains its ID and source index.
- Record names may repeat. Nonempty IDs are unique within a dataset.
  Only index-only tables may omit IDs. A hierarchy uses an empty parent ID
  for roots and must be acyclic. Graph edges have unique IDs and reference
  existing nodes; absent weight differs from zero. Paths have unique IDs
  and preserve vertex order. The matrix model remains separate.
- A channel is an ordered list of names or indices. Empty means unmapped.
  SourceOrder never sorts; NondecreasingX requires one finite ordered X
  dimension. Radius, angle and radar describe mappings, not new chart types.
  Shared axes, time windows and compatible units remain application choices.

### Publication and acceptance

A publisher owns a non-null source UUID for its lifetime. A replacement
source gets a new UUID even if it restarts at the same revision. Bindings
record the expected source at bind time, not from the first candidate.
Changing sources retires the binding; clearing rows does not reset its clock.

| Interface | Contract for an implementation |
| --- | --- |
| `ChartDatasetContract::snapshot()` | Return a non-null `ChartSnapshotPtr` for the current publication, initially revision 0. Share the immutable snapshot with workers, never a model pointer. |
| `publish(mutation)` | Compare both fields of `baseVersion` with the current version on the model thread. Reject a different source, any revision mismatch and reentrant writes. Return the current version on failure; advance once on success. |
| `ChartSeriesContract::accept(mapping, snapshot)` | Equivalent to a one-entry batch. Return the attempted and retained versions independently. |
| `acceptBatch(candidates)` | Validate the proposed group before committing any binding. Return one result per input in order. An empty batch is a no-op. |
| `acceptedSnapshot(seriesId)` | Return the last accepted read-only snapshot, or null before acceptance or after retirement. |

Only a publisher issues snapshots via `makeSnapshot()`. One version identifies
one dataset. Build a frame privately, finish editing, then share it read-only.
Before calling `publish()` or `makeSnapshot()`, both caller and publisher must
release writable pointers, references and iterators into the input, including
nested rows, values and string buffers. Materialize externally backed data
in owned storage first. Neither a move nor a shared pointer to const detaches
Qt storage. Writing through an old element reference can bypass copy-on-write.

To edit after handoff, copy the dataset and obtain fresh writable references
through the copy. Holding the original snapshot keeps its data and version
together, even after eviction or model destruction.

```cpp
ChartMutation prepareReplacement(const ChartSnapshotPtr& current)
{
    return {current->version, ChartReplace{current->data}};
}
```

Replace supplies a complete dataset. Append adds a batch of table rows;
RemoveBefore removes the half-open prefix [0, firstRow), including the
whole table when firstRow equals its size. Clear removes records and keeps
schema and topology. Non-table append and prefix removal are invalid.
Publication and acceptance use `ChartPublicationResult::Code`. A write can
fail with WrongSource at `/baseVersion/sourceId` or StaleRevision at
`/baseVersion/revision`. A missing accepted version differs from revision zero.

#### Shared buckets and atomic acceptance

1. Reject unknown or repeated binding IDs. For each candidate, check its
   snapshot against the bound source and last accepted revision (initially
   zero). Reject null snapshots, wrong sources and older revisions. In the standalone series protocol the same
   version may be reused to validate a different mapping; identical replay
   is a no-op. Never compare revision numbers across publishers.
2. Validate dimensions and ordering. For shared X buckets compare **all
   candidates together**, using the current snapshots only for omitted
   bindings. Never compare a candidate to the old version of a peer included
   in this batch. Compare the complete mapped X sequences in source order,
   not just row counts, endpoints, record IDs or sampled pixels. Hidden
   bindings still participate.
3. On success switch all mappings and snapshots before notifying observers
   once for the changed group. On failure retain all prior mappings and
   snapshots, emit no change notification and return the first error in
   input order. Other entries report BatchRejected. Each result includes
   its attempted version (absent for null input) and the version actually
   retained. Independent groups can advance in separate calls.

For example, when A and B both use [1, 2], submit both [1, 2, 3] snapshots
in one batch. The next batch can slide both to [2, 3]. If B instead supplies
[2, 4], report BucketMismatch and keep both at [1, 2, 3]. Neither step
requires a temporary mismatched frame or a retry of individual series.

### Actions, events and hit testing

[ChartInteractions.h](../../src/components/charts/ChartInteractions.h)
uses a tagged payload instead of string action names. The active alternative
determines the operation. No separate discriminator can contradict it.

| Payload | Meaning |
| --- | --- |
| ChartHighlightAction | Highlight one point or remove emphasis with false. |
| ChartSelectionAction | Replace, select, unselect or toggle source points. Empty replacement clears selection. |
| ChartLegendAction | Show, hide or toggle a binding without evicting its selection. |
| ChartTooltipAction | Show a point readout; absent tooltip hides it. |
| ChartDataZoom | Supply finite increasing axis ranges; absent axes use automatic ranges. |
| ChartBrushAction | Select a data-space rectangle; report source hits, not sampled offsets. |
| ChartRestoreAction | Restore a saved interaction state or reset to defaults when absent. |

```cpp
ChartActionResult selectRecord(ChartInteractionContract& host, ChartPointRef point)
{
    ChartAction action{ChartSelectionAction{{point}, ChartSelectionMode::Replace},
                       QStringLiteral("inspection-table"), ChartEventSource::Programmatic};
    return host.dispatchAction(action);
}
```

**Visibility precedence.** `option().series[i].visible` is the configured
baseline. `interactionState().visibilityOverrides` stores explicit booleans
by live binding ID. `isSeriesVisible(series)` uses the override when present,
otherwise the baseline. Show and Hide set true and false respectively;
Toggle inverts the effective value. Repeating an identical override is a
no-op. Setting an override equal to the baseline still pins that value.
Reading or replacing options never writes back the effective value or
clears overrides. A saved Restore replaces the override map; Restore
without state clears it and reveals the latest baseline. Reject stale IDs
on restore and discard overrides on retirement, not on temporary hiding.

`interactionState()` returns a value. `hitTest()` takes widget-local logical
coordinates and returns no event on a miss. Absent coordinates are not the
origin (0, 0). Events carry stable identity, current indices and an origin
token for echo suppression. A dispatch error or successful no-op has no
event. Only a state change returns one; the event carries the triggering
payload. A pointer hit need not have an action.

[Protocol tests](../../tests/components/charts/TestChartProtocol.cpp) check
signatures and value semantics only. Thread checks, rejection, dispatch,
geometry and signal delivery require future implementations.

## Gate 1: scene contract freeze

Frozen 2026-12-18 against the six interface packages in szx_ui dev_charts
(1c2d1aa). This is an opt-in C++17 **type and behavior contract**, not a new
widget, renderer, Qt Quick dependency or claim of ECharts runtime parity.
[ChartScene.h](../../src/components/charts/ChartScene.h) reuses the option,
series acceptance and interaction interfaces above. Include
`<FluentQt/ChartProtocol.h>`. Recompile consumers of the extended opt-in
encode, brush, zoom and event aggregates. The existing widget enum, simple
presentation and model ownership do not change.

### Series, coordinates and components

The active variant is the discriminator. Never persist its numeric index.
The following table defines the data roles for each series. A role is a
channel in `ChartEncode` unless it names an existing topology.

| Series | Input and behavior |
| --- | --- |
| Line, bar, scatter, effectScatter, pictorialBar | Table X/Y. Area and sparkline are line flags; horizontal bars retain source order. Stack by nonempty stack name and matching buckets; hit each segment separately. |
| Pie, funnel, gauge | Named values. Radii are fractions of available radius; positive pie inner radius means doughnut. Zero total gives equal sectors. Gauge thresholds ascend within the range; value updates retain interaction. |
| Radar, parallel | One channel entry per indicator or axis, in declaration order. Radar axis hits report dimensionIndex. |
| Heatmap | Use HeatMapOption directly. Grid cells use X/Y/value, calendar cells date/value; half-open cell bounds. The dedicated matrix widget keeps its model. |
| Candlestick, boxplot | X plus ordered Y: open/close/low/high or min/Q1/median/Q3/max. |
| Tree, treemap, sunburst | Hierarchy with parent references and optional value weights. |
| Graph (ChartNetwork), sankey | Graph topology. Fixed network uses X/Y; Sankey uses nonnegative edge weights. |
| Lines, map, themeRiver, custom | Ordered paths; keyed geographic regions with values; single-axis time and named values; or an application renderer ID with an agreed schema. |

Coordinate and component IDs are nonempty and unique within their respective
lists. A series references its coordinate by ID; empty is for self-positioned
series such as gauge and pie. Grid takes X/Y, polar radius/angle, geo
longitude/latitude, calendar a date, singleAxis one scalar. Radar and
parallel require a zero-based axis for individual projections. For other
projections -1 means the complete tuple. Layout uses logical pixels, not
device pixels. Unknown IDs, invalid domains and ambiguous inverses yield
no result. Axis ranges must be finite and increasing, log minima positive.
Absent ranges are automatic. Calendar dates are inclusive.

Absent components are off. An inserted component uses its header defaults:
title top left, horizontal multi-select legend, item tooltip, line pointer,
inside zoom, rectangular single brush, export/restore tools and paused
timeline. Empty visual pieces select continuous interpolation; otherwise
pieces are ordered nonoverlapping half-open intervals (last upper bound
included). Invalid colors inherit Fluent tokens. A graphic parent must
identify a group and cannot form a cycle. Marks target a live series in
data coordinates. Component series ID zero means no series target.
Animations default off and respect reduced motion. No option carries a
widget, callback or graphics handle.

### Binding, editing and recovery

The application assigns a nonzero binding ID and supplies the mapping in
the scene together with the non-null publisher UUID. Validate the scene
before accepting data. Even the first candidate must match the live mapping
and bound source (checkVersion with revision zero before first acceptance).
Removing a binding retires its ID. A new source needs a fresh ID.
The application bridges publisher lifetime to the GUI thread. Capture the
bound UUID **by value** at registration, never read the dying model. Use a
GUI context whose lifetime is contained in the host lifetime; a non-QObject
publisher must explicitly report teardown through the same entry point.

```cpp
void watchSource(QObject& model, QObject& guiContext, ChartSceneContract& host,
                 QUuid sourceId)
{
    QObject::connect(&model, &QObject::destroyed, &guiContext,
                     [&host, sourceId] { host.retireSource(sourceId); });
}
```

The host serializes retireSource after any active notification, removes all
bindings of that UUID and dependent components (including nested graphics)
via removeSource on a copy, then atomically drops their accepted entries,
selection, legend overrides, brush hits and tooltip. Advance the option
revision once and notify only on change. Unknown or repeated teardown is a
no-op. Pass the UUID by value, including when it comes from the first
binding being removed. Index graphics by parent and visit each discarded
subtree once, independent of list order. Reject later candidates for retired
IDs. Held frames stay valid.
For a failed publish the application forwards the attempted base version
and result to the same weak observer's modelUpdateRejected on the GUI thread,
not through acceptBatch. Do not forward successes or notify expired observers.

The application forwards publications through accept or acceptBatch, never
through setOption. A pending binding has no accepted entry.

```cpp
ChartOptionResult configureLoad(ChartSceneContract& scene, ChartSeriesId id, const QUuid& source)
{
    ChartSceneSeries load;
    load.mapping.seriesId = id;
    load.sourceId = source;
    load.mapping.encode.value = {QStringLiteral("load")};
    load.spec = ChartGauge{{0, 100}, {75, 90}, true};
    ChartSceneOption next;
    next.series.append(load);
    return scene.setOption(next);
}

ChartOptionResult stopMotion(ChartSceneContract& scene)
{
    ChartOptionPatch patch;
    patch.baseRevision = scene.optionRevision();
    patch.animation = ChartAnimationOption{};
    return scene.updateOption(patch);
}
```

Revision starts at zero. A full successful set establishes a new restore
baseline without replacing data. Patches replace only supplied sections;
edit a single item by copying its section first. Check baseRevision before
merging (StaleOption at /baseRevision). The appliedTo helper only checks
revision and merges; validate the whole candidate before committing.

For scenes, setOption, updateOption and full restore are the only mapping
writers. Ordinary accept/acceptBatch calls must match the committed mapping
(including ordering); reject a mismatch as InvalidReference at /mapping.
For an option edit, run retainedBatch on the proposed scene with the current
accepted snapshots, not the baseline's old data. It skips pending and removed
bindings, checks source and all named/indexed channels, and returns UnknownData
on incompatibility. Run the **validation phase** of the shared batch rules
above on the returned candidates against the proposed bindings, including
ordering and complete shared buckets. Do not call a mutating acceptBatch
before option validation succeeds. Map ordering and bucket errors to InvalidAxis
and BucketMismatch respectively. On any failure keep the previous mapping,
snapshots, interaction, revision, restore baseline and frame; notify nothing.
On success install the mappings and option together without republishing data.

Reject invalid references, cycles and incompatible controls with
InvalidComponent and the indexed field path. No partial commit. Each changed
presentation advances once. Keep live selections, zoom and tooltip across
edits, pruning retired targets. Full restore returns to the last full set
and default interaction, never rewinds data or resurrects retired bindings:
reject a stale baseline atomically with UnknownSeries. ChartRestoreAction
only restores interaction and does not touch the option revision.

### Notifications and frame lifetime

Use one GUI-thread weak observer, locking separately for each callback.
Commit before notification. Notify changed fields once in observer declaration
order, then chartEvent for a changed action. No event for invalid or redundant
actions. Reject nested writes during delivery. Report publication failure
with attempted version and current result; binding rejection reports each
acceptance result in input order after the atomic batch decision. Rejection
never emits success notifications. Mode changes use setInteractionMode.
State priority is disabled, selected, emphasis, blur, normal. A series is
enabled by default. A disabled series suppresses input without dropping
selection. Construct one `ChartElementIndex` per frame, outside the draw
loop. It owns the enabled series and selected/highlighted identity sets,
not references into the frame. Building the index takes expected linear
time in series and interaction entries; each lookup takes expected constant
time. Rebuild after interaction or enablement changes, not per point.

```cpp
const ChartElementIndex states(frame); // frame is a const ChartRenderSnapshot&
for (const ChartPointRef& point : visiblePoints) {
    const auto state = states.elementState(point);
    // Use state to choose the style for this point.
}
```

The index derives blur for non-highlighted peers of a
highlighted point in the same series only. Match by binding and stable data
ID, falling back to source row only when both IDs are empty. Do not store
derived states in interaction history; recompute after restore. Screen positions
are global logical pixels; -1 means no component or dimension index.

Use either a positive rectangle or nonempty polygon regions (at least three
distinct vertices each), never both. Union hits by source identity. Zoom
actions use x/y only with exactly one grid (other coordinate kinds do not
count). This includes an empty shorthand reset. Otherwise supply explicit
grid IDs. resolvedZoom normalizes to named windows; reject mixed forms,
unknown/non-grid targets and nonfinite or unordered ranges as InvalidAction
before changing state. For each target, a supplied range on a log axis
must have a strictly positive minimum. Validate both axes independently,
including linked targets, and reject the entire action on any failure.
Named updates merge per target; absent axes reset that target to automatic.
Each zoom control with a nonempty linkGroup connects its grid to the other
grids in that group. Expand each reachable group once, even across shared
grids or cycles. Propagate the complete X/Y window, including automatic
resets. Explicit windows in the same connected group must agree on both
axes, including which ranges are absent. Reject conflicts and unknown
targets atomically. Empty groups do not link grids.
Restore replaces the complete named window map
after validation; an empty saved map clears all zoom, not a shorthand action. Axis tooltips
compare shared X, not sampled index; on aligned buckets these coincide.

Publish a complete immutable frame on the GUI thread with no writable
aliases, following the dataset rules above. Before the first frame return
null. Layout must permit concurrent reads and destruction on any thread;
no GUI objects, thread-bound resources or unsynchronized lazy caches.
Serialize render and idempotent releaseResources on the render owner.
A scene graph invalidation releases resources there; rebuild from the next
frame, never read a model or retain node pointers in the frame. Marshal
results to the GUI thread, discard obsolete frame IDs and results after
teardown. A failed frame reports renderError and retains the last good
display. Successful statistics distinguish raw, visible and sampled counts.
A zero frame limit or point budget requests the host default.

| Gate 1 fixture | Expected result |
| --- | --- |
| Destroy one of two publishers | Remove its bindings and dependent graphics only; repeated teardown is harmless. |
| Remap a retained Y column to a missing name or index | UnknownData; no peer commits. |
| Send unnamed zoom to two grids | InvalidAction; both windows stay unchanged. |
| First candidate has another publisher UUID | WrongSource, no accepted snapshot. |
| Omit series, explicitly clear components | Gauge thresholds survive; original option unchanged. |
| Submit revision 3 after 4 | No candidate, frame change or notification. |
| Select and hover a disabled item | Disabled style wins without losing selection. |
| Restore two independent grids | Each keeps its own X range. |
| Repaint after revision 4 and 7 from different sources | Held frame keeps both publications even after eviction. |
| Resize, lose graphics resources, then show | Recompute layout and rebuild resources without republishing data. |

The protocol tests cover values and signatures. Notification delivery,
hit geometry, resource loss and actual rendering remain Gate 2 fixtures.
Python uses the existing widget path in the [Charts guide](../architecture/charts.md);
there is deliberately no Python scene example until a concrete host exists.

## Discussion #177: implementation requirements

The following rationale describes runtime targets, not shipped widget APIs.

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

**7. Structured validation.** Use common validation fields for data,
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
validate the proposed group as described in [atomic acceptance](#shared-buckets-and-atomic-acceptance).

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
Use these shapes independently of renderer availability:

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
