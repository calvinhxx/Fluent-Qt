# Linux Workflow

> **Status:** Current guide

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › Build, tests, and diagnostics

[← High-DPI Workflow](high-dpi-workflow.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [WebAssembly Workflow →](webassembly-workflow.md)
<!-- docs-nav:top:end -->

Use this workflow for desktop Linux development, CI, testing, and packaging.
WSL2 is one optional local host for that workflow; product code must not depend
on WSL paths, environment variables, or Windows-installed resources.

## Portability Target

- Runtime target: general glibc-based x64 and ARM64 desktop Linux with Qt's X11
  (`xcb`) or Wayland platform plugin and a standards-compliant window
  manager/compositor.
- Source CI uses Ubuntu 22.04 x64 and ARM64. Binary release targets also
  cover Ubuntu 26.04 LTS, Debian 13, Arch Linux, Fedora 45 and openSUSE Leap
  16.1 on x86_64. Each target uses its distribution's Qt packages.
- Qt 6 baseline: distro packages from Ubuntu 22.04, currently Qt 6.2.x, on x64
  and ARM64.
- Qt 5 baseline: official Qt 5.15.2 `gcc_64` on x64. The ARM64 contract starts
  at Qt 6.2 because the official Qt 5 desktop kit is x64-only.
- CMake presets require CMake 3.25 or newer.
- Public presets require `VCPKG_ROOT` and intentionally do not hard-code Qt
  paths. Put machine-specific Qt paths in `CMakeUserPresets.json` or pass them
  on the configure command line.

## Optional WSL2 Layout

When WSL2 is used as the Linux development host, prefer keeping the source
checkout and build tree inside its ext4 filesystem, for example
`/home/<user>/ws/Fluent-QT`.

Building from `/mnt/c` or `/mnt/d` works, but it is much slower because CMake,
AUTOMOC, the compiler, and CTest perform many small file and metadata
operations across the Windows/WSL filesystem boundary.

Windows tools can still open the WSL checkout through:

```text
\\wsl$\Ubuntu-22.04\home\<user>\ws\Fluent-QT
```

This layout guidance affects development performance only. Runtime behavior and
build configuration are the same as on a native Linux installation.

### Repeated validation from a Windows checkout

If `.fluentqt-wsl.json` already exists on the device, reuse it with
`tools/dev/fluent_qt_wsl.py`. Keep one persistent Linux workspace and separate
Qt5, Qt6, and PySide build profiles. New report directories do not require new
build trees. Use CMake/CTest 3.25+ for this runner. The local JSON is ignored by
Git and stays outside `build/` so ordinary build cleanup does not remove it.
SDK, compiler, Python environment,
dependencies, and build directories should all reside in Linux storage.

Run from PowerShell in the Windows checkout:

```powershell
python tools/dev/fluent_qt_wsl.py --profile qt6 --target test_range_slider --test-label '^test_range_slider$'
python tools/dev/fluent_qt_wsl.py --profile qt5 --target test_range_slider --test-label '^test_range_slider$'
python tools/dev/fluent_qt_wsl.py --profile pyside --target fluentqt_pyside6_stubs --test-regex '^test_pyside6_bindings$'
```

The launcher enters the configured WSL distribution. It synchronizes tracked
files and untracked, non-ignored source files, including working-tree deletions.
Windows scans its own checkout and passes the content manifest to the worker;
WSL only reads changed files across the mount. Executable bits follow the Git
index, so stage a new executable script's mode before relying on direct execution.
Identical files retain their destination timestamps. It only deletes files that
its prior manifest owns, rejects edits made directly in the snapshot, and locks
the workspace across sync, build, and test. Unknown snapshot files also block
validation without being deleted; keep notes and build artifacts outside
`source/`. Python bytecode under `__pycache__/` is allowed for repeated tool runs.
The runner directs native QmlBridge evidence to its run log directory through
`FLUENTQT_QMLBRIDGE_NATIVE_EVIDENCE_DIR`, unless explicitly overridden.
Make source edits in the original checkout. A source change during validation
makes the run fail instead of claiming that an older snapshot validates the
current working tree.

The first run configures a profile. Later runs reuse that configuration and let
Ninja handle changed CMake inputs. Use `--configure` to explicitly reconfigure,
or `--sync-only` to prepare the source without building. A different Qt kit,
Python environment, compiler or toolchain requires a fresh `build_dir` or profile.
The runner retains the Release Qt default and uses the adaptive build wrapper;
`--jobs` is an optional override. Always select the owning `--target` explicitly.
The worker removes inherited Windows drive entries (`/mnt/c/...`, `/mnt/d/...`)
from its child processes' `PATH`. Otherwise a missing optional package can make
CMake search Windows directories even when the build itself is on ext4. Linux
and WSLg paths are retained; explicit `environment.PATH` values override this
default. The effective path participates in configuration reuse. This does not
change the user's shell, Windows environment, or WSL configuration.

Minimal local configuration (replace the paths with installed tools):

```json
{
  "version": 1,
  "distribution": "Ubuntu-22.04",
  "workspace": "/home/<user>/.cache/fluentqt-wsl/main",
  "cmake": "/home/<user>/.local/bin/cmake",
  "ctest": "/home/<user>/.local/bin/ctest",
  "environment": {"VCPKG_ROOT": "/home/<user>/vcpkg"},
  "profiles": {
    "qt6": {
      "cmake_args": [
        "-DCMAKE_BUILD_TYPE=Debug",
        "-DCMAKE_TOOLCHAIN_FILE=/home/<user>/vcpkg/scripts/buildsystems/vcpkg.cmake",
        "-DVCPKG_TARGET_TRIPLET=x64-linux",
        "-DVCPKG_MANIFEST_FEATURES=tests",
        "-DFLUENT_QT_BUILD_GALLERY=OFF",
        "-DFLUENT_QT_BUILD_TESTS=ON",
        "-DBUILD_TESTING=ON"
      ]
    }
  }
}
```

Profiles may specify `build_dir`, `python`, and additional `environment` values.
Without `build_dir`, builds live under `<workspace>/build/<profile>`. To reuse an
existing identical source snapshot, pass `--adopt-source` once; changed or unknown
files prevent adoption. The runner does not install or upgrade dependencies.

Each run writes commands, durations, sync changes, source digest and exit codes
to `<workspace>/logs/`. The Windows launcher's final source check and overall
result are in `build/wsl-validation/last-run.json`; a worker's `passed-snapshot`
record alone does not validate the latest Windows working tree. Direct Linux
runs perform that source check in the worker. Tests always
execute when selected; successful results are not cached. Manual/native desktop
labels are excluded unless `--desktop` is supplied. That flag does not turn a
skip or an offscreen run into native visual approval. Stabilize shared header and
sample edits before the final multi-profile build to avoid repeated binding
generation and resource relinks.

## Optional Apple Silicon Lima Layout

On an ARM64 Mac, Lima provides a lightweight native ARM64 Linux VM with a
WSL2-like command-line workflow. Create an Ubuntu 22.04 instance and confirm the
guest architecture before installing the reference packages:

```bash
limactl start --name=fluent-linux-arm --arch=aarch64 --cpus=6 --memory=8 --disk=80 template:ubuntu-22.04
limactl shell fluent-linux-arm
uname -m  # aarch64
```

Prefer cloning the repository and keeping the build tree in the guest's own
Linux filesystem. The default macOS home mount is convenient for file exchange,
but vcpkg, AUTOMOC, and CTest perform better without crossing the shared-filesystem
boundary. Lima validates native ARM64 build and headless runtime behavior; use a
full X11 or Wayland desktop VM for final visual review.

## Ubuntu Reference Packages

Use the same dependency installer as CI so the local and hosted environments
cannot silently drift. `apt` installs Ubuntu's Qt 6 development kit in addition
to the common desktop dependencies; `aqt` leaves Qt installation to the
official Qt installer and is used for the Qt 5.15.2 route:

```bash
# Ubuntu Qt 6
bash .github/scripts/install-linux-dependencies.sh apt

# Official Qt 5.15.2 or another externally installed Qt kit
bash .github/scripts/install-linux-dependencies.sh aqt
```

When enabling QmlBridge with Ubuntu's Qt 6.2 packages, also install its Quick
development headers and QML runtime modules. The matching private headers are
needed only for the Qt 6.2–6.5 embedded-focus adapter:

```bash
sudo apt-get install -y --no-install-recommends \
  qt6-base-private-dev qt6-declarative-dev qt6-declarative-private-dev \
  qml6-module-qtquick qml6-module-qtqml \
  qml6-module-qtqml-models qml6-module-qtqml-workerscript
```

If the Ubuntu `cmake` package is older than 3.25, install a newer user-local
CMake or use another supported CMake distribution before running presets.

## Qt 6 Build

x64:

```bash
export VCPKG_ROOT=/home/<user>/vcpkg
cmake --preset vcpkg-linux -DFLUENT_QT_BUILD_GALLERY=OFF -DFLUENT_QT_BUILD_TESTS=ON -DVCPKG_MANIFEST_FEATURES=tests
python3 tools/dev/fluent_qt_build.py --preset vcpkg-linux --target fluent_qt_ci_fast_tests
ctest --preset vcpkg-linux -L '^ci_fast$' --output-on-failure
```

ARM64, on a native ARM64 Linux host such as Lima or an ARM64 VM:

```bash
export VCPKG_ROOT=/home/<user>/vcpkg
cmake --preset vcpkg-linux-arm64 -DFLUENT_QT_BUILD_GALLERY=OFF -DFLUENT_QT_BUILD_TESTS=ON -DVCPKG_MANIFEST_FEATURES=tests
python3 tools/dev/fluent_qt_build.py --preset vcpkg-linux-arm64 --target fluent_qt_ci_fast_tests
ctest --preset vcpkg-linux-arm64 -L '^ci_fast$' --output-on-failure
```

Run the broader Linux lane locally with:

```bash
python3 tools/dev/fluent_qt_build.py --preset vcpkg-linux --target fluent_qt_ci_full_tests
ctest --preset vcpkg-linux -L '^ci_full$' --output-on-failure
```

Use the same commands with `vcpkg-linux-arm64` on ARM64. The x64 and ARM64
presets use separate build directories and vcpkg triplets (`x64-linux` and
`arm64-linux`), so their caches cannot be mixed accidentally.

The `vcpkg-linux` and `vcpkg-linux-arm64` test presets exclude `local_desktop`
tests by default because they require a real desktop and window manager
behavior.

## Qt 5.15.2 Build

Install official Qt 5.15.2 `gcc_64` and include the official ICU archive. The
Ubuntu packages above are still required for the official Qt 5 kit. Then use a
separate build directory so the Qt 5 and Qt 6 CMake caches do not mix:

```bash
export VCPKG_ROOT=/home/<user>/vcpkg
export PATH=/home/<user>/.local/bin:$PATH
QT5_ROOT=/home/<user>/Qt/5.15.2/gcc_64

cmake -S . -B build/vcpkg-linux-qt5 \
  -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake \
  -DVCPKG_TARGET_TRIPLET=x64-linux \
  -DCMAKE_BUILD_TYPE=Debug \
  -DVCPKG_MANIFEST_FEATURES=tests \
  -DBUILD_TESTING=ON \
  -DFLUENT_QT_BUILD_TESTS=ON \
  -DFLUENT_QT_BUILD_GALLERY=OFF \
  -DCMAKE_PREFIX_PATH=$QT5_ROOT

python3 tools/dev/fluent_qt_build.py build/vcpkg-linux-qt5 --target fluent_qt_ci_full_tests
LD_LIBRARY_PATH=$QT5_ROOT/lib:$LD_LIBRARY_PATH \
  ctest --test-dir build/vcpkg-linux-qt5 -L '^ci_full$' -LE '^local_desktop$' --output-on-failure
```

Do not switch between Qt 5 and Qt 6 in the same CMake build directory. If a Qt
major version was discovered incorrectly, remove that build directory or create
a fresh one before reconfiguring.

## Manual Desktop Tests

Use the dedicated preset to list real-desktop tests. Build the specific test
target you want to review, or build `fluent_qt_all_tests`, before listing the
preset:

```bash
python3 tools/dev/fluent_qt_build.py --preset vcpkg-linux --target fluent_qt_all_tests
ctest --preset vcpkg-linux-local-desktop -N
```

On ARM64, use `vcpkg-linux-arm64` and
`vcpkg-linux-arm64-local-desktop` respectively.

Automated CTest runs inject `SKIP_VISUAL_TEST=1`, and the Linux desktop preset
is primarily for discovery and grouping. For real desktop behavior, run the
target binary directly without `SKIP_VISUAL_TEST` in an X11 or Wayland desktop
session. WSLg may be used as one optional local display host:

```bash
QT_QPA_PLATFORM=xcb ./build/vcpkg-linux/tests/components/collections/test_group_collections_ci_full \
  --gtest_filter='ListViewTest.SelectedIndicatorSettlesAfterDragReorder'
```

For QmlBridge on WSLg with Qt 6.2.4, use `QT_QPA_PLATFORM=xcb` for the desktop
checks. The tested Ubuntu 22.04 environment can crash while rendering multiple
`QQuickWidget` scenes through Wayland, including in a standalone Qt program
without FluentQt. Track that environment limitation separately from XCB results;
a passing XCB run does not validate Wayland.

WSLg can report a physical D3D12 GPU while CPU-to-GPU uploads are slow. The
[WSL upload regression report](https://github.com/microsoft/WSL/issues/41784)
includes WSL 3.0.3. A local x64/glibc comparison reproduced the slow upload in
a standalone Qt program without FluentQt. For that environment, the following
process-only workaround selects a different small-copy path without changing
rendering density or multisampling:

```bash
env GLIBC_TUNABLES=glibc.cpu.x86_rep_movsb_threshold=1048576 \
  ./build/vcpkg-linux/app/fluent_qt_gallery

env GLIBC_TUNABLES=glibc.cpu.x86_rep_movsb_threshold=1048576 \
  python3 -m fluentqt_gallery
```

Use the matching built/installed executable or Python environment. If
`GLIBC_TUNABLES` already contains settings, preserve its other keys and replace
only `glibc.cpu.x86_rep_movsb_threshold`. glibc reads this setting at process
startup. Keep it out of application defaults and global shell configuration;
record default and workaround runs separately. Improved upload timing does not
by itself establish that Gallery interaction or native visual checks pass.

The OpenGL 3D Gallery can expose this cost because its changed frames pass
through the GL-composed window. In a local 1382 x 842 window measurement, one 3D scroll
step took about 300 ms by default and 20–45 ms with the workaround, for both
Wayland and XCB; `paintGL()` itself was unchanged. Without the workaround,
that XCB configuration was fast only when the window's device width was a multiple
of 64 pixels. These timings and alignment effects describe that environment,
not a portable sizing rule. Product code does not resize windows or select a
platform for this environment.
When presentation stays slow, the 3D Gallery returns to 2D once (see
[Spatial presentation](../architecture/spatial-view.md#incremental-updates)).

VisualCheck tests remain manual and use the same direct-binary pattern with
`--gtest_filter="*VisualCheck*"`.

## GitHub Actions

The default fast CI matrix runs Ubuntu 22.04 / Qt 6.2.x on x64. Native ARM64
validation runs in the scheduled/manual full matrix, which builds the curated
tests, Gallery, and a DEB smoke package for both architectures, plus the Ubuntu
22.04 x64 / official Qt 5.15.2 `gcc_64` compatibility lane.

### Ubuntu and Debian UILib and Gallery

The **Linux DEB packages** workflow builds and installs both packages inside
the target distribution. Pick the pair that matches your system and architecture.

| Distribution | Architecture and Qt | Release filename suffix |
| --- | --- | --- |
| Ubuntu 22.04 LTS | x86_64 Qt 6 or arm64 Qt 6 | `Linux-x86_64.deb` or `Linux-arm64.deb` |
| Ubuntu 22.04 LTS | x86_64 Qt 5.15 | `Linux-x86_64-Qt5.15.deb` |
| Ubuntu 26.04 LTS | x86_64 Qt 6 | `Linux-x86_64-Ubuntu26.04.deb` |
| Debian 13 | x86_64 Qt 6 | `Linux-x86_64-Debian13.deb` |

Download the files from the same standard [GitHub Release](https://github.com/calvinhxx/Fluent-Qt/releases)
into an empty directory. The first release with split packages follows v1.13.0.
For builds under review, download the matching `fluentqt-desktop-package-*`
artifact from Actions and extract it first.

```bash
# Develop an application with the C++ SDK
sudo apt install ./Fluent-Qt-UILib-*.deb

# Install the matching SDK and Gallery together
sudo apt install ./Fluent-Qt-UILib-*.deb ./Fluent-Qt-Gallery-*.deb
fluent_qt_gallery
```

`fluent-qt-dev` supplies the headers, static libraries and CMake exports.
Use `find_package(FluentQt CONFIG REQUIRED)` and link `FluentQt::FluentQt`.
The SDK-only job builds and runs an external Widgets app. Another clean image
installs Gallery by package name from a temporary APT repository and verifies
the home screen, catalog and QML view under X11. On all three Ubuntu 22.04
targets an upgrade test installs the published v1.13.0 Gallery first, then
checks that the header changes ownership from Gallery to the SDK.

### Fedora and openSUSE UILib and Gallery

Choose the x86_64 RPM pair matching your distribution. Fedora 45 filenames end
in `.fc45.x86_64.rpm` and openSUSE Leap 16.1 filenames end in `.lp161.x86_64.rpm`.
`fluent-qt-devel` installs the C++ SDK. `fluent-qt-gallery` requires the exact
matching SDK. Both use the distribution's Qt 6.

Download the desired files from the same standard GitHub Release into an empty
directory. Before the first release with RPMs, use the **Linux RPM packages**
Actions artifacts. Verify the files against the release's `SHA256SUMS.txt`
(or `RPM_SHA256SUMS.txt` in the corresponding CI diagnostics).
The local-file options below accept these unsigned project RPMs for this
transaction. The distribution repositories retain their signature settings.

```bash
# Fedora 45, SDK only
sudo dnf --setopt=localpkg_gpgcheck=False install ./fluent-qt-devel-*.fc45.x86_64.rpm
# Fedora 45, Gallery with its SDK
sudo dnf --setopt=localpkg_gpgcheck=False install ./fluent-qt-{devel,gallery}-*.fc45.x86_64.rpm

# openSUSE Leap 16.1, SDK only
sudo zypper install --allow-unsigned-rpm ./fluent-qt-devel-*.lp161.x86_64.rpm
# openSUSE Leap 16.1, Gallery with its SDK
sudo zypper install --allow-unsigned-rpm ./fluent-qt-{devel,gallery}-*.lp161.x86_64.rpm
```

After installing the SDK, use `find_package(FluentQt CONFIG REQUIRED)` and
link `FluentQt::FluentQt`. Launch the installed Gallery with `fluent_qt_gallery`.
CI compiles and runs an external Widgets app with only the SDK installed.
A second clean container requests Gallery by name from a temporary local
repository and verifies the home screen, full route list and QML lifecycle
under X11 with software rendering.

### Arch Linux UILib and Gallery

The **Arch Linux UILib and Gallery** workflow builds two x86_64 packages from
the same commit using Arch's Qt 6. Pull requests changing the recipe or its
verification run it automatically. Once the workflow is on the default branch,
use **Actions → Arch Linux UILib and Gallery → Run workflow** to test a branch.

| Package | Actions artifact | Use |
| --- | --- | --- |
| `fluent-qt` | `arch-uilib-x86_64` | C++ SDK with public headers, static libraries and CMake targets. A Widgets application uses `find_package(FluentQt CONFIG REQUIRED)` and links `FluentQt::FluentQt`. |
| `fluent-qt-gallery` | `arch-gallery-x86_64` | Desktop Gallery. It requires the exact matching UILib package version and Arch package release. |

On an up-to-date Arch system, download the two matching files from the
standard GitHub Release into an empty directory, or extract the Actions artifacts there. Install just the SDK, or install both local files in one
transaction to use Gallery:

```bash
# SDK only
sudo pacman -U ./fluent-qt-[0-9]*.pkg.tar.zst

# SDK and Gallery from the same run
sudo pacman -U ./fluent-qt-[0-9]*.pkg.tar.zst ./fluent-qt-gallery-*.pkg.tar.zst
fluent_qt_gallery
```

Two fresh Arch containers verify the packages independently. The SDK job
installs only `fluent-qt` and compiles, links and runs the external Widgets
consumer. **arch-uilib-evidence** records its installation and build. The
Gallery job creates a temporary file-based pacman repository from the two
artifacts and requests only `fluent-qt-gallery`, so pacman must resolve the
matching SDK. **arch-gallery-evidence** contains the installation log, system
package versions, home and QmlView screenshots, and the QML lifecycle report.
The desktop check uses X11 with Xvfb and software rendering. The next standard release after v1.13.0 promotes these verified binaries and
includes them in its public SHA256SUMS.txt. Installing by name with `pacman -S`
requires a configured package repository.

<!-- docs-nav:bottom:start -->
---
[← High-DPI Workflow](high-dpi-workflow.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [WebAssembly Workflow →](webassembly-workflow.md)
<!-- docs-nav:bottom:end -->
