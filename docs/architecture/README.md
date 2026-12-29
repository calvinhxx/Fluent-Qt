# Architecture

> **Status:** Current index

[Documentation home](../README.md) · [Contents](../SUMMARY.md)

These contracts describe behavior that component implementations must preserve.
Use the development guides for commands and review steps; use this section for
state, ownership, rendering, and platform boundaries.

```mermaid
flowchart TD
    App[Application]
    Window[Window and native chrome]
    Components[FluentQt components]
    Overlay[Same-window overlays]
    Typography[Typography resolution]
    Inspector[Read-only Inspector]
    Plugins[Optional plugin lifecycle]
    Platform[Qt and platform capabilities]

    App --> Window
    App --> Plugins
    Window --> Components
    Components --> Overlay
    Components --> Typography
    Inspector -. observes .-> Window
    Inspector -. observes .-> Components
    Window --> Platform
```

| Contract | Use it when changing |
|---|---|
| [QMLPlus](qmlplus.md) | Managed/computed bindings, conditional states, binding restoration, motion, or stateful anchors |
| [Plugins](plugins.md) | Optional extension registration, dependency-ordered activation, non-owning plugin lifetime, widget factories, or desktop [WebBridge](plugins.md#webbridge) |
| [QmlBridge](qml-bridge.md) | Optional QmlSession lifecycle, application QML hosting, app-owned context models, theme tokens, and Quick initialization |
| [Files and feedback](files-and-feedback.md) | File entry, file model lifecycle, transfer presentation, or actionable Toast |
| [CodeBlock](code-block.md) | Read-only syntax colors, exact copying, bounded scrolling and Gallery reuse |
| [Form state](form-state.md) | Non-owning Fields, validation tokens, edit tracking, submission and error focus |
| [Date and time range picker](date-time-range-picker.md) | Nullable endpoints, minute precision, date-only mode, and inclusive or exclusive query bounds |
| [Charts](charts.md) | Model lifetime, indexed projections, streaming, chart aggregation, or accessibility |
| [Timeline and Stepper](sequence-controls.md) | App-owned sequences, step requests, layout, motion, and accessibility |
| [Particles](particles.md) | Particle presets, scoped motion lifecycle, and CPU drawing |
| [Spatial](spatial-view.md) | SpatialSession lifecycle, composition with SpatialView and SpatialItem, parameters, ownership, and native 2D fallback |
| [Overlay behavior](overlay-behavior.md) | Popup, Flyout, Dialog, TeachingTip, dropdown, drawer, or another same-window transient surface |
| [Window chrome](window-chrome.md) | Title bars, native move/resize, backdrops, hit testing, or platform window behavior |
| [Mouse cursors in Widgets](pointer-cursors.md) · [Component audit](pointer-cursor-audit.md) | Text and button hit areas, drag feedback, cursor inheritance and restoration |
| [Typography resolution](typography-resolution.md) | Fonts, inherited application typography, role resolution, or text scaling |
| [Diagnostic sessions](diagnostic-session.md) | Bounded recent history, support bundles and application-owned storage and export |
| [Inspector report](inspector-report.md) · [schema](inspector-report.schema.json) | Diagnostic rules, findings, generated workbenches, or report consumers |

Public compatibility rules and the source-layer ownership map are in the
[compatibility policy](../development/compatibility-policy.md). Visual choices
are governed by the [Fluent design contract](../design-languages/README.md).
