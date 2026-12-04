# Window Chrome Architecture

> **Status:** Accepted contract

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Architecture](README.md) › Runtime contracts

[← QmlBridge: application QML in a QWidget host](qml-bridge.md) · [Contents](../SUMMARY.md) · [Architecture index](README.md) · [Mouse cursors in Widgets →](pointer-cursors.md)
<!-- docs-nav:top:end -->

## Ownership and boundary

The three window background choices—`Solid`, `Mica`, and `Acrylic`—are UILib
capabilities. Gallery selects and persists a requested effect, but it does not
decide which platform backend is usable and it does not infer transparency from
an operating-system name.

The implementation separates the shared protocol from widgets and platform code:

1. `compatibility/WindowBackdropTypes.*` defines requests, resolved states, and
   capabilities. The types retain their `fluent::windowing` names and Qt metadata.
2. `compatibility/WindowChromeCompat*` probes and applies native compositor
   facilities. Each platform file implements the same capability/result
   contract.
3. `components/windowing/WindowBackdrop.*` publishes states, queries descendant
   widgets, and resolves chrome fills. Its public header also exposes the shared
   types, so existing component includes remain valid.
4. `components/windowing/WindowBackdropMaterial.*` provides the portable,
   app-painted material used when a native/compositor backdrop is unavailable or
   fails to apply.

Platform code does not include component headers. It posts backdrop reevaluation
requests through `compatibility/private/WindowBackdropEvents_p.h`; `Window`
coalesces those requests before resolving the state. This private transport is
excluded from installed headers. Run
`python3 .github/scripts/validate-gallery-boundary.py` to check the source boundaries.

`Window` owns resolution and publishes the effective state. Application code may
call `Window::setBackdropEffect()` and observe `backdropStateChanged`, but should
not read private dynamic-property strings or duplicate platform checks.

## Native maximize-button integration

`Window` publishes its existing maximize/restore button through the borrowed
`WindowChromeOptions::maximizeButton` reference. The Windows adapter supplies
the Win11 Snap Layouts hit target using `HTMAXBUTTON`, following Microsoft's
[desktop Snap Layouts guidance](https://learn.microsoft.com/windows/apps/desktop/modernize/ui/apply-snap-layout-menu).
It translates non-client pointer input back to the same Qt button, so ordinary
clicks and accessibility actions retain the existing maximize/restore commands.
The adapter owns native mouse capture, hover, cancellation and physical-to-logical
coordinate conversion; components contain no Windows-version or message logic.

The hit target follows the live button geometry and is unavailable while the
button is hidden, disabled, covered by another widget, or chrome is locked. A
full-screen or fixed-size window does not advertise the target. Native resize
edges retain precedence on resizable normal windows; maximized and full-screen
windows zero the resize border so the top edge stays draggable (`HTCAPTION`) and
caption controls reach the screen edge. Losing capture, hiding/deactivating the
window or destroying it clears the pressed state without invoking a second action.

Windows 10 and other platforms retain ordinary Qt button handling. Windows
chooses the available layouts and controls whether the hover flyout is enabled;
FluentQt does not draw a substitute menu or change system settings. Application
minimum sizes still constrain which snap zones can contain the window.

`WindowsSnapLayoutTest` covers native-message hit testing, geometry, modal
occlusion, one-click commands, drag cancellation and destruction. Those tests do
not prove that the shell flyout appeared; native desktop review must separately
check hovering, selecting a layout and restoring the window.

## Typed backdrop state

`BackdropState` deliberately separates intent from what is actually visible:

| Field | Meaning |
| --- | --- |
| `requestedEffect` | Caller intent: `Solid`, `Mica`, or `Acrylic`. |
| `effectiveEffect` | Visual effect currently represented. A painted Mica/Acrylic fallback still represents the requested effect. |
| `backend` | Producer of the visible surface: `Solid`, `PaintedMaterial`, `DwmSystemBackdrop`, `MacVibrancy`, or `LinuxCompositor`. |
| `fidelity` | Quality tier: `Solid`, `Emulated`, `Composited`, or `Native`. |
| `surfaceMode` | Backing-store paint contract: `SolidOpaque`, `PaintedOpaque`, or `CompositedTransparent`. |
| `platformApplied` | Whether a native/compositor material was actually applied. |
| `reason` | Diagnostic resolution/apply result, including fallback reasons. |

`BackdropCapabilities` is a session probe, not a promise. It records alpha
surface availability, native Mica/Acrylic support, compositor blur support, and
the provider name. The authoritative transition to a transparent surface occurs
only after `WindowChromeCompat::applySystemBackdropDetailed()` returns a successful
`BackdropApplyResult`.

This distinction prevents the old failure mode in which theoretical OS support
was treated as successful installation and Qt cleared its backing store over no
real system material.

The normal resolution flow is:

```text
requested Solid
  -> Solid / Solid / SolidOpaque

requested Mica or Acrylic
  -> native or compositor capability advertised
     -> apply succeeds
        -> platform backend / Native or Composited / CompositedTransparent
     -> apply fails
        -> PaintedMaterial / Emulated / PaintedOpaque
  -> no transparent-material capability
     -> PaintedMaterial / Emulated / PaintedOpaque
```

Before a native window is ready, the state remains safely opaque. A later show or
explicit reapply may promote it to `CompositedTransparent` only after a successful
platform call. Runtime loss/failure similarly resolves back to `PaintedOpaque`.

First exposure and material removal share a private surface-preparation protocol.
`Window` seeds Qt's window palette before native-handle creation. Solid uses its
active/inactive theme colors; material fallbacks use the same guaranteed-opaque
base and options as `WindowBackdropMaterial`. Active and Inactive palette groups
are prepared together, with Disabled using the inactive base. Activation selects
the current native base without broadcasting a new palette to descendants.
Preparation and state publication discard superseded synchronous callbacks.
The platform adapter prepares an opaque native base for opaque modes;
only a successfully resolved `CompositedTransparent` state may clear that base.
Cocoa prepares both `NSWindow.backgroundColor` and Qt's existing content layer;
Windows uses the prepared current base for native background erasure before the first
real paint, and consumes later erase requests without overwriting the existing
client pixels. Cache renders cannot mark a native surface painted, and handle
replacement resets that record. X11 prepares its
native background pixel through an application-owned optional XCB connection.
Checked requests return protocol errors locally. Preparation caches each native
surface's effective background and orders creation once; unchanged activation
does not open connections or issue server requests. Wayland maps the surface
through Qt's first buffer commit. Preparation must not hide, resize, or recreate
an existing window.

When a native material changes to Solid or a painted fallback, publish the opaque state so descendants
and cached/GL content can repaint, but retain the old native material until the
replacement has been painted into the real Qt backing store and submitted.
`QWidget::render()` cache captures do not satisfy this commit. Suspended updates
retain the material; a superseding effect request cancels the pending removal.
Painting is requested with `update()` so an input handler cannot synchronously
re-enter Cocoa rendering. Pending commits belong to one native handle; surface
replacement discards the old paint evidence and prepares an opaque new base.
After submission, the native opaque base is also prepared before teardown.
Cocoa colors its current content layer. If an existing vibrancy view cannot
match the content geometry, a correctly sized opaque sibling covers it below
Qt's content view, and a mask prevents the invalid material from extending
outside the content. The cover and old material remain until the opaque-frame
handoff; a successful native retry restores the material and hides the cover.
Windows background erasure and X11 future exposure use their prepared bases.
These are not a cross-platform
GPU failure or device-loss guarantee.
The commit policy is platform-neutral. DWM flush, Cocoa layer-transaction flush,
and the X11 server round trip implement their respective submission boundaries
without dispatching arbitrary Qt events. Server submission is not proof that
every physical desktop compositor has displayed the frame; native startup and
material-switch review remains required on each operating system.
Qt 6 uses its public XCB connection for an ordered reply; a protocol error still
completes that round trip, while transport loss does not. Qt 5's public screen
capture path first waits for root geometry on Qt's own connection. A later empty
image does not invalidate the submission boundary, and no captured pixels are kept.

## Surface-mode paint contract

`surfaceMode`—not the requested effect and not `WA_TranslucentBackground`—decides
whether a widget may erase backing-store pixels.

| Surface mode | Top-level behavior | Descendant chrome behavior | May use `CompositionMode_Clear` or transparent `CompositionMode_Source`? |
| --- | --- | --- | --- |
| `SolidOpaque` | Paint the normal opaque theme surface. | Paint/use the normal opaque chrome surface. | No. |
| `PaintedOpaque` | Paint deterministic Mica/Acrylic material in the app. | Leave shared chrome/page-gap regions unfilled so the top-level material remains visible; never punch top-level alpha holes. | No. |
| `CompositedTransparent` | Clear the material region so DWM, macOS, or the Linux compositor is visible. | Clear only the regions that are designed to expose that compositor surface. | Yes. |

Use the typed helpers from `WindowBackdrop.h`:

- `windowBackdropRequiresTransparentClear(widget)` for operations that really
  erase to transparent;
- `windowBackdropUsesPaintedMaterial(widget)` when chrome should reveal the
  UILib-painted root material without erasing it;
- `windowHasMaterialBackdrop(widget)` when either a painted or composited
  Mica/Acrylic effect matters visually.

The top-level may carry `WA_TranslucentBackground` for native frame/shadow
integration even while its effective surface is opaque. Therefore that Qt
attribute is never evidence that clearing is safe.

`fluentMicaBackdrop` remains only as a compatibility alias for older consumers.
It is now `true` exactly when `surfaceMode == CompositedTransparent`; it is not a
Mica identity flag, a capability flag, or an apply-success substitute. New UILib
and Gallery code must use the typed API. The published
`fluentWindowBackdropState` dynamic property is also an implementation detail;
prefer `Window::backdropState()` or the typed helper functions.

## App-painted material

`WindowBackdropMaterial` makes Mica and Acrylic useful on Win10, Wayland, Linux
desktops without a supported blur protocol, and any native-apply failure path.
It always establishes an opaque base before decorative layers, so the final
surface is deterministic and cannot reveal black/undefined backing-store pixels.

The renderer intentionally performs no screen capture and no CPU blur. It uses
theme material tokens, low-frequency color fields, tint/luminosity layers, and a
small cached deterministic grain tile. Mica is quieter and more cohesive;
Acrylic has stronger luminosity/tint/grain separation. The output remains stable
across frames and safe for virtual machines and remote sessions.

This is a visual-semantic fallback, not a claim of desktop sampling. Its state is
therefore `PaintedMaterial / Emulated / PaintedOpaque`, which lets diagnostics and
applications explain the actual fidelity without changing the requested setting.

## Platform matrix

| Platform/session | Effect backend | Resolved state | Notes |
| --- | --- | --- | --- |
| Windows 11 22H2+ with successful DWM call | `DwmSystemBackdrop` | `Native / CompositedTransparent` | Uses `DWMWA_SYSTEMBACKDROP_TYPE`; Mica maps to main-window material and Acrylic to transient-window material. A first-show recomposition nudge handles the observed DWM activation race. |
| Windows 10, older Windows 11, unavailable DWM entry point, or failed DWM call | `PaintedMaterial` | `Emulated / PaintedOpaque` | Legacy Win10 Acrylic is intentionally not used for a whole Qt Widgets window because transparent backing-store regions can render black, especially in VMs. |
| macOS Cocoa with a successfully installed `NSVisualEffectView` | `MacVibrancy` | `Native / CompositedTransparent` | One native effect view lives in the same `NSWindow`, immediately below Qt's original `QNSView`; the tint is a child of that effect view. The top-level alpha format is selected before Cocoa creates the native handle, repeated applies reuse the same views, and fullscreen/state transitions re-resolve their native host. Mica and Acrylic use distinct material/tint mappings; the native title-bar separator is disabled. |
| macOS host/view resolution or vibrancy installation failure | `PaintedMaterial` | `Emulated / PaintedOpaque` | Apply failure is authoritative even if the class was discovered during capability probing. |
| Linux X11 with active compositor, ARGB window, advertised `_KDE_NET_WM_BLUR_BEHIND_REGION`, and successful property update | Acrylic: `LinuxCompositor`; Mica: `PaintedMaterial` | Acrylic: `Composited / CompositedTransparent`; Mica: `Emulated / PaintedOpaque` | KWin blur-behind represents Acrylic's live background sampling. Mica deliberately keeps the stable UILib-painted material. Detection is capability-based; it is not gated only by desktop-environment environment variables. |
| Linux Wayland, X11 without an active/supported blur compositor, missing alpha visual, or failed blur-property update | `PaintedMaterial` | `Emulated / PaintedOpaque` | Qt Widgets has no stable cross-compositor Wayland blur API, so UILib paints the full material instead of degrading to a flat color. |
| WebAssembly browser canvas | `PaintedMaterial` | `Emulated / PaintedOpaque` | One browser-sized Qt desktop surface hosts bounded Fluent windows with an opaque active title surface, cached static window material, client-side caption buttons, manual move/resize, and maximize/restore. OS-native chrome, tray, system move/resize, and compositor APIs remain unavailable. |
| Other platforms | `PaintedMaterial` for Mica/Acrylic | `Emulated / PaintedOpaque` | The generic compatibility backend remains free of platform-specific assumptions. |

On Linux, client-side move/resize remains independent from the backdrop tier.
Both X11 and Wayland first use `QWindow::startSystemMove()` /
`QWindow::startSystemResize()`. X11 may use a manual geometry fallback; Wayland
must not choose global window geometry. The client-side shadow margin is removed
while maximized/fullscreen so the window still reaches screen edges.

Foreground activation is also routed through the window adapter. X11 combines
Qt's EWMH activation request with map/raise/input-focus operations for explicit
user-initiated actions such as a second single-instance launch. Wayland remains
token/compositor-controlled and uses Qt's best-effort activation request. When
restoring an iconified Linux Gallery window, the app performs a controlled
unmap/map before refreshing the UILib frame; this handles WSLg/X11 sessions where
Qt clears `WindowMinimized` before the outer shell surface is actually restored.

On macOS, Qt zooms a window shown maximized before ordering it in. With Stage
Manager, AppKit then fits the ordered-in frame into the stage, so the window
appears unmaximized and later restores to that clipped frame. `Window` reapplies
the standard zoom frame through the window adapter right after showing, without
animation, so AppKit keeps the restore frame recorded by Qt's zoom.

While KWin Acrylic blur is active, a low-frequency capability probe detects compositor
or blur-effect shutdown even when Qt emits no window event. Loss disables the
native hint and asks `Window` to re-resolve to `PaintedOpaque`; surface, screen,
DPR, and window-state changes still trigger immediate validation.

## Z-order and content surfaces

The window is still organized as three visual layers:

```text
z-0  Window material root
z-1  title bar and navigation chrome
z-2  content pages and opaque cards/controls
```

- In `CompositedTransparent`, z-0/z-1 expose the native/compositor surface.
- In `PaintedOpaque`, z-0 paints the software material and z-1 shares it without
  replacing it with a flat fallback color.
- Transparent page gaps share the same z-0 material in both modes. A content
  surface retains the alpha of its configured fill. A divider preserves that
  fill, including the tint on a navigation page and the card behind floating
  navigation chrome. On exposed compositor material it replaces its own pixels
  on each repaint. Surface lookup ends at the current top-level window.

## Historical pitfalls retained as rules

Several bugs established the current contract:

- Clearing based on `WA_TranslucentBackground` produced black navigation/title
  seams in Normal mode because the attribute describes the top-level window
  setup, not the effective material.
- An unconditional `CompositionMode_Clear` in the raised content-corner overlay
  punched a transparent hole through an opaque surface, producing dark/light
  artifacts where title bar, navigation, and content meet.
- On macOS, repeatedly drawing translucent pixels without first replacing the
  backing-store content caused ghosting, cumulative darkening, and first-frame
  flashes. Transparent replacement is still needed for real vibrancy, but is now
  gated strictly by `CompositedTransparent`. Page switches request a coalesced
  replacement frame with `update()`; they must not synchronously re-enter Cocoa
  painting with `repaint()` from inside a navigation input handler.
- On macOS, setting `WA_TranslucentBackground` after a platform helper had
  already called `winId()` was too late: Cocoa had created an opaque `QNSWindow`
  from the initial surface format while Qt later painted transparent pixels.
  Backdrop capabilities and the alpha requirement must therefore be resolved
  before any native-handle creation. The alpha-capable surface remains sticky;
  Solid mode becomes opaque by painting every pixel rather than recreating the
  native window.
- A later attempt to put vibrancy in a companion `NSWindow` looked correct in a
  Qt/app-local capture but retained stale foreground samples in a full
  WindowServer capture after repeated Normal/Mica/Acrylic and page switches.
  Text, dividers, and card borders then appeared darker even though their tokens
  had not changed. The material now stays in the same native window, below the
  sole Qt backing store; repeated effect application must reuse one effect and
  one tint view, and no companion window may be created.
- Qt owns `NSWindow.contentView`, and AppKit exposes no public slot behind that
  view. The Cocoa adapter therefore validates the current content view, window,
  frame host, z-order, and applied geometry every time it installs or re-resolves
  the material. If any relationship cannot be established, native apply fails and
  the typed backdrop resolver selects the painted fallback instead of clearing
  an invalid surface.
- Treating support detection as apply success could clear over a rejected DWM,
  Cocoa, or X11 operation. Capability probing and structured apply results are
  now separate stages.
- On Windows, Qt 5 and Qt 6.2 may rewrite native window styles after a handle,
  DPI, or window-state transition. Custom chrome reasserts its Win32 style after
  those transitions and verifies `WS_THICKFRAME` again when serving
  `WM_NCHITTEST`, so resize cannot remain disabled until the next process start.
  Cocoa's window-state material-host repair is macOS-only: maximizing or
  restoring a Windows window must not retrigger the first-show DWM activation
  compensation. Linux retains its existing compositor-update paths.

These lead to one hard rule: **only `CompositedTransparent` may clear pixels to
reveal a system/compositor background. `PaintedOpaque` must remain opaque from
the first pixel through the final frame.**

## Code map

| Concern | Location |
| --- | --- |
| Public effect/state/capability types and widget helpers | `src/components/windowing/WindowBackdrop.h/.cpp` |
| Opaque fallback material renderer | `src/components/windowing/WindowBackdropMaterial.h/.cpp` |
| Resolution, publication, and root painting | `src/components/windowing/Window.h/.cpp` |
| Platform-neutral chrome facade | `src/compatibility/WindowChromeCompat.h/.cpp` |
| Internal backend declarations shared by all platforms | `src/compatibility/private/WindowChromeBackend_p.h` |
| DWM backend | `src/compatibility/platform/WindowChromeCompat_win.cpp` |
| Cocoa vibrancy backend | `src/compatibility/platform/WindowChromeCompat_mac.cpp` |
| X11/KWin blur and Linux chrome behavior | `src/compatibility/platform/WindowChromeCompat_linux.cpp` |
| Unsupported-platform adapter | `src/compatibility/platform/WindowChromeCompat_fallback.cpp` |
| Shared title/navigation/content paint consumers | `src/components/windowing/TitleBar.cpp`, `src/components/navigation/NavigationView.cpp`, `src/components/navigation/StackContentHost.cpp` |

## Review checklist

When changing backdrop behavior, verify:

1. requested and effective state can differ in backend/fidelity without losing
   the user's selected effect;
2. a failed native apply resolves to `PaintedOpaque` in the same update;
3. no Clear/transparent Source path is reachable outside
   `CompositedTransparent`;
4. painted Mica and Acrylic are visually distinct in Light/Dark and remain fully
   opaque;
5. content islands and their rounded-corner overlays do not expose black or
   undefined pixels;
6. runtime effect/theme changes and the Win11 first-show reapply update the typed
   state consistently;
7. Linux tests cover Wayland/unsupported compositor fallback as well as the X11
   compositor capability path.

<!-- docs-nav:bottom:start -->
---
[← QmlBridge: application QML in a QWidget host](qml-bridge.md) · [Contents](../SUMMARY.md) · [Architecture index](README.md) · [Mouse cursors in Widgets →](pointer-cursors.md)
<!-- docs-nav:bottom:end -->
