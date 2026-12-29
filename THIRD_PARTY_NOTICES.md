# Third-party notices

FluentQt's MIT license covers only the project's own source code. Bundled
assets and runtime dependencies remain under their upstream licenses. Nothing
in FluentQt's MIT license relicenses those materials or grants trademark
rights.

## Inter

The text faces in `res/fonts/` are renamed derivatives of the hinted static
Inter 4.1 TrueType fonts, copyright The Inter Project Authors. Inter is
licensed under the SIL Open Font License 1.1. The derivatives use
FluentQt-specific family names and do not use Inter's Reserved Font Name.

- Source and provenance: `third_party/fonts/inter/README.md`
- License: `third_party/fonts/inter/LICENSE.txt`

## Noto Sans SC subset for WebAssembly and WebBridge

`FluentQt UI Simplified Chinese` is a GB 2312 subset of Noto Sans SC,
licensed under the SIL Open Font License 1.1. The derivative uses a
FluentQt-specific family name and does not use the upstream Reserved Font Name.
WebAssembly builds register this face as a fallback for Han characters.
On desktop, the optional WebBridge module embeds the same subset for HTML
content and loads it on demand. Native Qt widgets retain platform font fallback.

- Source and provenance: `third_party/fonts/noto-sans-sc/README.md`
- License: `third_party/fonts/noto-sans-sc/LICENSE.txt`

## Fluent UI System Icons

The complete Regular icon face and name-to-codepoint catalog in `res/icons/`
are renamed derivatives of Microsoft Fluent UI System Icons 1.1.328. Fluent UI
System Icons is licensed under the MIT License. The generator preserves every
upstream catalog entry and adds FluentQt's semantic shortcuts without copying
any proprietary Segoe font outlines.

- Source and provenance: `third_party/icons/fluentui-system-icons/README.md`
- License: `third_party/icons/fluentui-system-icons/LICENSE.txt`
- Notice: `third_party/icons/fluentui-system-icons/NOTICE.txt`

## webview

The optional desktop WebBridge module uses [webview 0.12.0](https://github.com/webview/webview/tree/3ab4b5d722438fc8a13e6ca830c5e2372d19a01d)
under the MIT License. The source archive includes the
`ports/fluentqt-webview` overlay, its patches and `third_party/webview/LICENSE`.
The overlay retrieves the pinned source when the feature is enabled.
FluentQt isolates the private C and C++ symbols and Objective-C class names.
The macOS patch validates script message types and removes private preference
writes for the clipboard and full screen. The Windows patch limits waits
during startup and script registration. It also helps the backend handle
WebView2 initialization failures, release native resources and callbacks,
report script and navigation errors, deny permission requests by default, and
isolate local browser profiles by executable path. The Linux patch leaves
script clipboard access disabled and scopes
the NVIDIA rendering workaround to the affected WebKitGTK view.
Packages built with WebBridge include a copy of the license. The host system
supplies the browser engine.

## Qt runtime

The reusable FluentQt library dynamically links to Qt Core, Qt GUI, and Qt
Widgets. The optional Spatial module additionally uses Qt OpenGL and
OpenGLWidgets on Qt 6, or QOpenGLWidget from Widgets on Qt 5. The Gallery also
dynamically links to Qt Network and Qt SVG. Qt SVG renders the bundled component
card artwork and is available under LGPLv3; see the upstream
[Qt SVG license information](https://doc.qt.io/qt-6/qtsvg-index.html#licenses-and-attributions).
Official Windows
and macOS Gallery packages use Qt's shared libraries and deploy only the Qt
libraries and plug-ins selected by `windeployqt` or `macdeployqt`. Linux DEB
packages do not bundle Qt; they depend on the distribution's Qt packages.

Open-source Gallery packages that contain Qt use the applicable Qt components
under the GNU Lesser General Public License version 3. A generated
`RUNTIME_DEPENDENCIES.txt` in each package records the exact Qt version and
whether the package contains Qt binaries. The full GPLv3/LGPLv3 terms,
corresponding-source offer, and replacement/relinking instructions are under
`third_party/runtime/qt/NOTICE.md` and are installed with binary packages.

For every official package that contains Qt binaries, the distributor must
retain the exact corresponding Qt module sources under its control for the period
stated in the written offer. `qtbase` covers the Qt Core, GUI, Widgets, Network, OpenGL, OpenGLWidgets,
and platform plug-in runtime contract currently used by Gallery, including the
third-party source and license material shipped inside Qt Base. `qtsvg` covers
the Gallery's SVG renderer. `qtdeclarative` covers the QmlBridge page's Qt QML,
Quick, QuickWidgets and QtQuick imports. If the runtime contract grows beyond these modules,
the corresponding module source must be added before publishing the package.

The C++ Web Gallery is a separate static WebAssembly distribution built with
Qt 6.9.3 `wasm_singlethread`. Its open-source binary is conveyed under GPLv3;
FluentQt's own source remains MIT licensed. The Pages payload includes the full
Qt license notice, a link to the exact Qt 6.9.3 corresponding source archive,
the Emscripten license, this notice, and the complete FluentQt source link.

The browser adapter applies two local accessibility lifecycle patches to
fixed official Qt 6.9.3 sources. The source manifest and patches are under
`src/compatibility/private/wasm/qt-6.9.3/`; the build helper fetches and checks
the corresponding files in an external source cache. Upstream copyright and
SPDX declarations remain intact. These Qt-derived objects retain their
upstream licensing and are not relicensed by FluentQt or copied into its
component implementations.

## Emscripten compiler runtime

The C++ Web Gallery is compiled with Emscripten 3.1.70. Emscripten is offered
under the MIT and University of Illinois/NCSA licenses, and its license also
records the bundled musl libc and Node.js notices. The generated Pages payload
includes `Emscripten-LICENSE.txt` copied from the active compiler SDK.

## spdlog

The Gallery's application-side logging support uses spdlog. The reusable
FluentQt library does not depend on spdlog. Windows packages may redistribute
the shared spdlog runtime selected by vcpkg; spdlog is licensed under the MIT
License.

- License: `third_party/runtime/spdlog/LICENSE.txt`

## fmt

spdlog uses fmt. Windows packages may redistribute the shared fmt runtime
selected by vcpkg; fmt is licensed under the MIT License with the optional
binary-embedding exception reproduced in its license file.

- License: `third_party/runtime/fmt/LICENSE.txt`

GoogleTest is used only by the test suite and is not included in Gallery or
library release packages. Platform runtime libraries, when present, retain
their vendor terms. See `TRADEMARKS.md` for names, logos, and external design
references that are not covered by the project license.
