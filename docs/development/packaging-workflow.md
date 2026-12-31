# Packaging Workflow

> **Status:** Current guide

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › Packaging and release

[Contents](../SUMMARY.md) · [Development index](README.md) · [Release Governance →](release-governance.md)
<!-- docs-nav:top:end -->

Use CPack for DEB, DMG and NSIS artifacts, rpmbuild for Fedora and openSUSE,
and makepkg for Arch Linux. The Gallery app is the packaged runtime
surface; the reusable component library is installed through the separate
`Development` install component and exported as `FluentQt::FluentQt`.

## Prerequisites

- Configure with a Release packaging preset.
- Keep `VCPKG_ROOT` set for vcpkg manifest dependencies.
- Ensure the Qt deployment tool from the selected Qt kit is available:
  - macOS: `macdeployqt`.
  - Windows: `windeployqt`.
- The base SDK exports `FluentQt::FluentQt` with Widgets dependencies only.
  Gallery also requires Qt Network and Qt SVG; deployment tools include the
  linked SVG library, and its source archive is listed in the runtime notice.
  The optional `FluentQt::Spatial` target has its own export, loaded by
  `find_package(FluentQt COMPONENTS Spatial)`. Gallery release presets enable it;
  use `FLUENT_QT_BUILD_SPATIAL=OFF` for a 2D-only application/SDK.
  Spatial-enabled Gallery packages may include Qt 6 OpenGL/OpenGLWidgets;
  Qt 5 uses QOpenGLWidget from Widgets. Gallery restores native 2D when
  acceleration is unavailable; SpatialView has its own raster fallback.
  Release presets also enable QmlBridge. On Windows and macOS the deployment
  tool scans the Gallery's QML examples and ships the QtQuick imports they use.
  Windows skips Qt translations and the software GL, ANGLE and D3D compiler
  payloads. Package checks verify the QtQuick module and exercise QML loading
  and reloading against the full component catalog on native runners.
- Windows NSIS packaging requires NSIS to be installed and available to CPack.
  For an install-free local toolchain, extract the official ZIP under
  `build/nsis-toolchain/nsis-<version>`; the project wrapper discovers its
  top-level `makensis.exe` automatically. The `build` directory remains ignored.
- Linux DEB packaging requires `file` and `dpkg-shlibdeps` (provided by `dpkg-dev`).

The packaging install step runs the Qt deployment tool by default. Set
`FLUENT_QT_PACKAGE_DEPLOY_QT_RUNTIME=OFF` only for local smoke packages that are
allowed to depend on the developer machine's Qt installation.

Gallery packages intentionally include only the `GalleryRuntime` component. This
keeps DMG/NSIS artifacts focused on the showcase application while normal
`cmake --install` or `cmake --install --component Development` remains available
for SDK-style library installs.

Every Gallery package includes the project license, `THIRD_PARTY_NOTICES.md`,
`TRADEMARKS.md`, dependency license files, and a generated
`RUNTIME_DEPENDENCIES.txt` containing the resolved Qt, spdlog, and fmt versions.
Windows and macOS packages dynamically deploy Qt; before publishing one, retain
the exact Qt Base, Qt SVG and Qt Declarative corresponding sources named in that notice under maintainer
control for at least the period promised in
`third_party/runtime/qt/NOTICE.md`. Linux DEBs do not bundle Qt and instead
use the distribution's Qt packages.

If Gallery starts deploying a Qt module outside its current Qt Core, GUI,
Widgets, Network, SVG, OpenGL/OpenGLWidgets, QML/Quick and Qt Base plug-in contract, add that module's license and
corresponding source to the package process before release.

Tagged releases also publish `FluentQt-<version>-source.zip`. This portable,
archive includes the [Qt Designer tools](../../tools/designer/README.md) and the
SVG inputs for rebuilding their icons. The Gallery applications, top-level tests
and `support/logging` are excluded. Create it locally after any normal configure:

```bash
cmake --build <build-dir> --target fluent_qt_source_package
```

The release workflow generates the same archive directly through
`cmake/CreateSourcePackage.cmake` and includes it in the release-wide
`SHA256SUMS.txt`.

Gallery application identity is defined once in `app/GalleryMetadata.cmake`.
CMake applies it to the native metadata templates under `app/platform/windows`,
`app/platform/macos`, and `app/platform/linux`; do not duplicate the application
ID or display name in those templates.

## Using an installed SDK

`find_package(FluentQt CONFIG REQUIRED)` exposes `FluentQt_BUILD_SHARED` and
selects the library type installed in that prefix. Link through the imported
targets to inherit the correct DLL declarations. For an alternative build,
see [static and shared desktop libraries](build-workflow.md#static-and-shared-desktop-libraries).

For shared builds, deploy the core and each linked module alongside their Qt
runtime dependencies. On Windows, the SDK installs DLLs in `bin` and import
libraries in `lib`. Copy the DLLs beside the application or add that SDK's
`bin` to the process search path. On Linux and macOS, configure the application's
runtime search path to find the SDK library directory. The installed modules
can resolve sibling libraries relative to their own location. Rebuild the
application and SDK together when upgrading, following the
[C++ ABI policy](compatibility-policy.md#binary-abi).

The default Debug SDK uses release Qt dependencies. On Windows its code retains
Debug information and optimization settings while using the release CRT. A
consumer must use the same runtime across its executable and business libraries.

For a standalone application, discover its dependencies and call the SDK setup
directly in the top-level `CMakeLists.txt`, outside function scopes and before
creating targets or adding subdirectories:

```cmake
find_package(FluentQt CONFIG REQUIRED)
# Discover any other application dependencies here.
fluent_qt_use_sdk_runtime()

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE FluentQt::FluentQt)
```

This setup requires CMake 3.21 or newer. It selects the SDK's MSVC runtime for
subsequently created application targets and maps already imported dependencies
to release configurations when the SDK uses that policy. The installed FluentQt
targets retain their own Debug configuration. The C++ onboarding starters make
this call for standalone installed-SDK projects.

`find_package()` only exposes the contract and helper; it does not change the
host's runtime or Qt target mappings. Existing applications must coordinate the
runtime at their root before constructing their target graph. The helper
rejects late calls and calls from embedded subprojects. It does not retrofit
existing targets, and dependencies discovered later remain the host's
responsibility. The package exports `FluentQt_MSVC_RUNTIME_LIBRARY` and
`FluentQt_DEBUG_RELEASE_RUNTIME` for hosts that configure this themselves.

## Release Qt Policy

The Qt version used to produce an installer is a packaging-toolchain choice,
not the project's minimum supported Qt version. Current Qt 6 release packages
use the following policy:

- macOS arm64 and x64 DMGs use Qt 6.9.3.
- Windows x64 and ARM64 installers use Qt 6.9.3.
- Ubuntu 22.04 arm64 and x64 DEBs use Qt 6.2. Ubuntu 26.04 LTS and Debian 13 x86_64 DEBs use their native Qt 6 packages.

On Windows, Qt 6.2.4 can report two monitors with the same name as one screen.
Both overflow and tray menus can then open on the wrong monitor
([QTBUG-102356](https://qt-project.atlassian.net/browse/QTBUG-102356)).
The Windows x64 release candidate checks the Qt version loaded by the extracted
Gallery against the selected kit. Keep the Windows and macOS Qt 6.2 CI lanes
for source compatibility. Each Linux release target builds against its
distribution's Qt packages.

To check multi-monitor placement on Windows, extend the desktop across two
identical displays. Move Gallery to each display and open the ellipsis in
**Breadcrumb → OverflowMode**. The menu should stay on the display containing
the ellipsis. Also right-click the Gallery notification icon and confirm its
menu opens on the taskbar's display. Check `environment.qt_version` in the
[diagnostic report](../architecture/diagnostic-session.md) and confirm that
`environment.screens` lists both displays.

## Linux DEB

Linux packages are built natively per architecture. x64:

```bash
cmake --preset vcpkg-linux-release
cmake --build --preset vcpkg-linux-release
cpack --preset vcpkg-linux-deb
# -> Fluent-Qt-UILib-<version>-Linux-x86_64.deb and Fluent-Qt-Gallery-<version>-Linux-x86_64.deb
```

ARM64:

```bash
cmake --preset vcpkg-linux-arm64-release
cmake --build --preset vcpkg-linux-arm64-release
cpack --preset vcpkg-linux-arm64-deb
# -> Fluent-Qt-UILib-<version>-Linux-arm64.deb and Fluent-Qt-Gallery-<version>-Linux-arm64.deb
```

The Development component produces `fluent-qt-dev`. Gallery depends on the
exact SDK version, including the Debian revision identifying its Qt build.
Qt 6 SDKs also depend on `libgl-dev` because QtGui's CMake configuration
looks for the system OpenGL headers when a consumer loads Qt Widgets.
The GalleryRuntime component produces `fluent-qt-gallery` and installs the executable under `/usr/bin`, a freedesktop
entry under `/usr/share/applications`, and 48px, 256px and 1024px PNGs in the
hicolor icon theme. The DEB, RPM and Arch checks verify that the Gallery
package declares `hicolor-icon-theme` as a direct dependency, then resolve
the installed desktop entry's icon through GTK and KDE. The launch check uses a
temporary Gallery profile so it can run alongside the user's existing session.
CPack runs `dpkg-shlibdeps` so
the package declares the Qt and system libraries required by the binary on the
target distribution. See the [Linux installation guide](linux-workflow.md#ubuntu-and-debian-uilib-and-gallery) for filenames and APT commands. The Qt
runtime is intentionally consumed from distribution packages rather than
duplicated inside the DEB. Because `dpkg-shlibdeps` cannot see plugins loaded
dynamically by `QApplication`, Qt 6 packages also declare `qt6-qpa-plugins` as
an explicit dependency and recommend `qt6-wayland` for native Wayland sessions.
The QmlView page imports `QtQuick`. Qt 5 DEBs depend on `qml-module-qtquick2`,
and Qt 6 DEBs declare `qml6-module-qtquick` and its QtQml imports.
Do not use the ARM64 preset as a cross-compilation preset on x64; it is intended
for a native ARM64 Linux host or runner.

## Linux RPM

The [RPM recipe](../../packaging/rpm/fluent-qt.spec.in) installs the same CMake
`Development` and `GalleryRuntime` components into `fluent-qt-devel` and
`fluent-qt-gallery`. The package catalog selects each native image and RPM
release. Qt private headers are build dependencies of the optional
`FluentQt::InterfaceZoom` archive used by Gallery. Installed SDK consumers
use public Widgets development files and the matching Qt runtime. Both RPMs use system Qt.
The SDK keeps the symbols required for static linking and omits compiler debug
information from the installed archives.

The [RPM workflow](../../.github/workflows/linux-rpms.yml) builds the selected
Git commit and verifies the exact archives before uploading them. The standard
release candidate includes both RPM pairs and records their SHA-256 hashes.
The Leap 16.1 image is pinned to the official digest used for v1.13.1. Its
`libsystemd0` matches the `systemd-devel` available to Qt in the distribution repository.
See the [installation commands](linux-workflow.md#fedora-and-opensuse-uilib-and-gallery).

## macOS DMG

macOS ships **one single-architecture DMG per CPU**: Apple Silicon and Intel are
packaged separately rather than as a fat universal image. Each preset pins
`CMAKE_OSX_ARCHITECTURES` to a single slice, and the install step thins the
(universal) Qt frameworks `macdeployqt` copies down to that slice, so every image
carries only the code its CPU runs (roughly half the size of a universal build).

Apple Silicon (arm64):

```bash
cmake --preset vcpkg-osx-release
cmake --build --preset vcpkg-osx-release
cpack --preset vcpkg-osx-dmg
# -> Fluent-Qt-Gallery-<version>-Darwin-arm64.dmg
```

Intel (x86_64, cross-builds on Apple Silicon and runs under Rosetta):

```bash
cmake --preset vcpkg-osx-x64-release
cmake --build --preset vcpkg-osx-x64-release
cpack --preset vcpkg-osx-x64-dmg
# -> Fluent-Qt-Gallery-<version>-Darwin-x86_64.dmg
```

Each DMG uses the CPack `DragNDrop` generator and contains
`Fluent-Qt Gallery.app` (drag-to-install layout beside the `/Applications`
alias). The artifact's architecture suffix follows the requested
`CMAKE_OSX_ARCHITECTURES`, not the build host's processor.

## Windows Installer

```powershell
cmake --preset vcpkg-windows-release
cmake --build --preset vcpkg-windows-release
cpack --preset vcpkg-windows-installer
```

The generated installer uses the CPack `NSIS` generator and installs the Gallery
executable under the package `bin` directory. It always creates Start Menu and
desktop shortcuts, and offers a "run now" checkbox on the finish page.

### Elevation model

The Windows installer is a per-user installer. It installs by default under
`%LOCALAPPDATA%\Programs\Fluent-Qt Gallery`, writes uninstall metadata under the
current user registry hive, and creates Start Menu/Desktop shortcuts for the
current user. It must not require an administrator token for a normal install.

CPack 4.2's bundled NSIS template is machine-wide by default, so
`cmake/FluentQTPackaging.cmake` routes `makensis` through
`cmake/nsis-per-user-wrapper.cmd`. The wrapper patches the generated NSIS script
just before compilation, keeping the per-user policy centralized in the
packaging layer without maintaining a full copied NSIS template.

The executable embeds the app icon and version metadata via
`app/platform/windows/app.rc.in`
(compiled into a `.rc` at configure time), so Explorer, the taskbar, Alt-Tab and
the installer-created shortcuts all show the Fluent-Qt Gallery icon. The icon
source of truth is `app/assets/Fluent-Qt-Gallery.ico`, the Windows counterpart to
the macOS `app/assets/Fluent-Qt-Gallery.icns`. Both are derived from the shared
`app/assets/app-icon.png` master.

### Installer branding

The NSIS wizard keeps CPack's reliable installation behavior but applies a
project-owned Modern UI presentation layer:

- Installer/uninstaller window icon: `app/assets/Fluent-Qt-Gallery.ico`.
- Welcome/Finish sidebar (164x314) and inner-page header banner (150x57): light
  Fluent artwork in `app/assets/installer-welcome.bmp` and
  `app/assets/installer-header.bmp`, generated from `app-icon.png` by
  `cmake/GenerateNsisBranding.ps1`. Version text must not be baked into images.
- Windows system UI typography, concise page copy, centered version branding, a GitHub
  link, and a finish-page "launch Fluent-Qt Gallery" option.
- The unused Install Options page and interactive Start Menu folder page are
  skipped. Current-user Start Menu and desktop shortcuts are still created.

Branding assets are wired in `cmake/FluentQTPackaging.cmake`; the small,
template-independent page customization is applied by
`cmake/PatchNsisScript.ps1` immediately before `makensis` runs.

### Architectures

Windows is packaged per-architecture, mirroring the macOS arm64/x64 split. The
artifact name carries the architecture (`...-Windows-x64.exe`,
`...-Windows-arm64.exe`):

```powershell
# x64 (default)
cmake --preset vcpkg-windows-release
cmake --build --preset vcpkg-windows-release
cpack --preset vcpkg-windows-installer

# ARM64 cross-build from an x64 host via the Visual Studio generator
cmake --preset vcpkg-windows-arm64-release -D "CMAKE_PREFIX_PATH=C:/Qt/6.9.3/msvc2022_arm64" -D "QT_HOST_PATH=C:/Qt/6.9.3/msvc2022_64"
cmake --build --preset vcpkg-windows-arm64-release
cpack --preset vcpkg-windows-arm64-installer
```

The ARM64 presets work on native Windows ARM64 and as an x64-hosted cross-build.
Both routes require the **`msvc2022_arm64` Qt kit**. The cross-build additionally
requires a matching x64 host Qt kit supplied through `QT_HOST_PATH`; the native
route does not. Public presets intentionally do not hard-code machine paths;
pass them on the configure command line or put them in an ignored
`CMakeUserPresets.json`.

For an x64-hosted ARM64 package, the host `windeployqt` must receive the target
Qt kit's `qtpaths` wrapper. Otherwise it deploys x64 Qt DLLs beside the ARM64
Gallery executable and Windows rejects the process with
`STATUS_INVALID_IMAGE_FORMAT` (`0xc000007b`). CI verifies every packaged EXE and
DLL is ARM64 and that the app-local ARM64 MSVC runtime and Qt 6 Spatial runtime
are present before it uploads the installer.

CI runs the ARM64 binaries on the native `windows-11-arm` runner before release,
while the full CI and release workflows keep the established x64-hosted
cross-build for the installer artifact. A full CI run uploads
`fluent-qt-gallery-windows-arm64-installer`, which can be installed directly in
a Windows 11 ARM VM for visual review. This separates runtime compatibility
from deterministic packaging. The desktop release candidate then installs that
exact cross-built installer on a fresh `windows-11-arm` runner. It launches with
only Windows on `PATH`, checks startup completion and splash dismissal, rejects
failed GPU surface initialization, and retains the installer hash and logs as
`diagnostics-windows-arm64-installed`. Startup signals alone are insufficient:
they can fire even when a failed OpenGL child leaves the window blank.
Candidate assembly requires this check when the selected matrix includes ARM64.

An installed-package launch does not validate GPU rendering. The default
Windows x64 and ARM64 Gallery packages use the Direct3D 11 compositor when
Qt 6.7+ RHI support is available. Qt 5.15 and Qt 6.2 builds retain the OpenGL
path. Direct3D uses the system `d3dcompiler_47.dll`. Record the initialized
backend, adapter and native 3D visual/input results separately. If both
Direct3D and OpenGL are unavailable, verify the reported reason and native
2D fallback. A skipped GPU test is not a 3D pass.

> 32-bit x86 is intentionally not packaged: Qt 6 ships no 32-bit Windows binaries,
> so an `x86-windows` build would require a self-compiled 32-bit Qt.

## Desktop Compatibility Test Artifacts

The `Desktop Compat Packages` workflow is manual-only. Its `packages` input
accepts one or more comma-, space-, or newline-separated package IDs, so a
compatibility check starts only the requested runners. Use `standard` to select
all nine compatibility scenarios. The supported IDs are:

- `windows-x64-qt515`, `macos-x64-qt515`, `linux-x64-qt515`.
- `linux-x64-qt62`, `linux-arm64-qt62`.
- `macos-x64-qt693`, `macos-arm64-qt693`, `windows-x64-qt693`, `windows-arm64-qt693`.

Set `run_tests=true` to build and run the `ci_fast` test set before CPack; leave
it false for the fastest package-only path. Each selected lane uploads its
installer or DEB pair as an independent 14-day artifact. These temporary artifacts do not
duplicate per-package checksum files; a published tagged release contains one
`SHA256SUMS.txt` covering all of its installers. Tagged release assets continue
to be produced by `release.yml`. The Windows ARM64 package is
cross-built on Windows x64, so its executable tests remain in the native
Windows ARM64 `matrix=full` CI lane even when `run_tests=true`.

`.github/package-matrix.json` is the source of truth shared by this workflow
and `release.yml`. Update that catalog instead of maintaining package matrices
inside workflow YAML. Run
`python3 .github/scripts/validate-package-matrix.py` after editing it. Both
packaging workflows validate the release Qt policy before selecting jobs. Every
macOS Release lane also launches the built Gallery for ten seconds before CPack;
an unexpected exit or incomplete startup prewarm fails the job and preserves
its log as a packaging diagnostic.

## Version Contract

The root CMake `project(FluentQt VERSION X.Y.Z ...)` value is the package
version. Keep release tags, generated changelog entries, and CPack artifact
names aligned with that version.

<!-- docs-nav:bottom:start -->
---
[Contents](../SUMMARY.md) · [Development index](README.md) · [Release Governance →](release-governance.md)
<!-- docs-nav:bottom:end -->
