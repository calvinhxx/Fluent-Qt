# CI workflow

> **Status:** Current guide

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › Build, tests, and diagnostics

[← Qt Component Test Conventions](qt-component-test-conventions.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [Logging Workflow →](logging-workflow.md)
<!-- docs-nav:top:end -->

Use this guide when changing GitHub Actions, validation tiers, or release
artifact routing. Local build and test commands belong to the
[testing workflow](testing-workflow.md); publication order and authorization
belong to [release governance](release-governance.md).

For a corrupt exact-input WebAssembly cache hit, CI rebuilds from source and
warns instead of trusting the entry. If the same key keeps failing, increment
the repository variable `FLUENTQT_WASM_CACHE_EPOCH` to move both restore and
trusted save to a fresh key. This does not grant cache writes to pull requests.

## Select a tier

| Trigger | Validation | Python publication bundle |
|---|---|---|
| Pull request | `fast`; path classification may skip native builds | Disabled |
| Release pull request (`release/*` → `main`, same repository) | `full`; path classification still applies; no `Release ready` | Disabled |
| Push to `main` for a release candidate (curated notes, version not yet tagged) | `full`; no path classification | Built separately by Release Candidate |
| Other push to `main` | `full`; path classification against the previous `main` tip; WebAssembly validation stays enabled for Pages and may reuse an exact-input build; no `Release ready` | Disabled |
| Weekly schedule | `full` | Enabled |
| Manual CI | `fast` by default; `full` selectable | Opt in with `python_release_bundle=true`; requires `full` |

[ci.yml](../../.github/workflows/ci.yml) and
[classify_ci_changes.py](../../.github/scripts/classify_ci_changes.py) define
the current triggers and path rules. The classifier must keep build lanes
enabled for unknown inputs. The vcpkg and Conan recipes have dedicated consumer jobs on PRs and on `main`. The stable
`CI Gate` check still runs when native builds are skipped.

Release pull requests run the full tier before promotion. The representative
Linux job in either tier also runs the C++ tests selected by the changed paths.
Both macOS ARM64 tiers move the installed development SDK and build an external
consumer. The Linux and Windows Python compatibility jobs install the core wheel
and run the first-window trial before full validation adds the Gallery wheel to
the same environment. Only a successful unclassified full run supplies
`Release ready`: a release-candidate push, the weekly schedule, or a manual
full run.

The Linux Qt 5 and Qt 6 integration jobs build the Designer plugin and sample
from the release source archive against the installed Widgets SDK. The macOS
PySide6 wheel job checks the Designer catalog, icons, template resources and
form behavior with the installed bindings. Linux builds and runs the C++ pages
exported from Studio's built-in templates and an aligned-row test fixture.
The check opens each page and counts the widgets directly in its root layout.
On macOS the installed wheel runs the same forms. PySide6 Designer opens them
to check their widgets, data, and layouts. Website and WebAssembly jobs exercise
the schematic and native browser renderers respectively.

Other pushes to `main`, such as post-release history updates, compare the
pushed commit with the previous `main` tip. Pages deploys the website and Web
Gallery from one run, so these pushes always keep the WebAssembly lane. A new
branch, rewritten history, an identical tree, or an unavailable previous tip
runs the complete matrix. Classification does not re-check a failed earlier
`main` run; the weekly schedule and the next release candidate still run the
full matrix. When only the starter manifest's `cpp_ci_tag` changes, CI compares
both committed JSON documents before skipping native builds. Changes to the
templates or an unreadable manifest still select native validation. Starter
generation tests run in the source-contract job in both cases.

`ci_fast` and `ci_full` are curated CTest subsets. `local_full` is the exhaustive
non-manual host set; a full CI run is not an exhaustive local or native visual
review. Real desktop tests and host-bound pixel baselines remain separate.

[WebBridge native tests](../../.github/workflows/webbridge.yml) runs on
manual dispatch and on pull requests or pushes to `main` that change the
web host, its native adapters, shared plugin lifecycle, `FluentElement`,
WebBridge samples, tests, workflow, root CMake configuration, vcpkg manifest
or WebBridge overlay. The workflow's `webbridge_paths` list
defines the filter for both automatic triggers. For changes to shared build
files outside that list, start the workflow manually. Keep it independent of
`CI Gate` and the release matrix because unrelated changes skip the workflow.

| Runner | SDK | Native checks |
|---|---|---|
| Linux x64 | Static | WebKitGTK under Xvfb and the installed package's GTK link dependencies |
| macOS arm64 | Static | WKWebView, framework linkage and the WebBridge Gallery examples |
| Windows x64 | Shared | WebView2 and DLL exports used by an external application |

Each runner checks that `fluentqt-webview` resolves from the active vcpkg
triplet. Linux and macOS check the static archive for all 17 private
entry points and reject unprefixed upstream symbols. macOS also checks
the runtime class names. Each job builds the SDK once, installs the `Development` component and
runs two external consumers. The first requests only Widgets and checks that
WebBridge stays unloaded. The second requests `COMPONENTS WebBridge` and
exercises the session lifecycle. Each job saves GoogleTest XML with viewport,
text bounds and control geometry for 100%, 125%, 150% and 200% content zoom at
normal and fractional application scale.

## Keep workflow ownership explicit

| Owner | Responsibility | Matrix source |
|---|---|---|
| [ci.yml](../../.github/workflows/ci.yml) | Classify paths, choose modules, expose `CI Gate` and `Release ready` | Module outputs |
| [ci-cpp.yml](../../.github/workflows/ci-cpp.yml) | Native Qt builds, CTest, CMake consumers, desktop packages | [C++ matrix](../../.github/ci-cpp-matrix.json) |
| [webbridge.yml](../../.github/workflows/webbridge.yml) | Opt-in desktop WebBridge native builds, symbol isolation, installed consumer checks, and zoom geometry metrics (independent of `CI Gate` and release) | Linux x64, macOS arm64, and Windows x64 |
| [vcpkg-port.yml](../../.github/workflows/vcpkg-port.yml) | Install the checked-in overlay on port changes or the published overlay ZIP during a stable release, then run the external consumer in Debug and Release | Windows x64 and Linux x64 |
| [vcpkg-registry.yml](../../.github/workflows/vcpkg-registry.yml) | Verify the public overlay digest, run both port consumers, then submit the tested port to the upstream registry | Published stable tag |
| [conan-package.yml](../../.github/workflows/conan-package.yml) | Create the latest version in the Conan recipe with the Qt 6.9.3 SDK and run the external CMake consumer in Release | Windows x64 and Linux x64 |
| [ci-python.yml](../../.github/workflows/ci-python.yml) | Bindings, compatibility, wheels, clean installs, manylinux audits | [Wheel matrix](../../bindings/pyside6/wheel-matrix.json) |
| [ci-wasm.yml](../../.github/workflows/ci-wasm.yml) | Browser toolchain, Hello World, Gallery, smoke tests, Pages payload | Workflow toolchain and smoke configuration |
| [ci-site.yml](../../.github/workflows/ci-site.yml) | Native component captures, bilingual documents, API reference, website artifact | Gallery catalog and installed headers |

The port consumer bootstraps vcpkg at the manifest baseline and asks it for the
resolved dependency ABIs on the current runner. The cache contains only those
archives. A new FluentQt version rebuilds the port and can reuse Qt when its ABI
matches. Registry runs use the tagged consumer and baseline. They save dependencies
on `main` so later releases and PRs can reuse them. Cache planning and transport
failures fall back to a normal consumer build. To prewarm a cold cache, dispatch
`vcpkg port` on `main`. Check vcpkg's restored package count in the install
log to measure reuse. The Python jobs download wheels without persisting a
second copy of their pip downloads in the repository Actions cache.

Compiler, SDK, package-manager, and platform steps belong in the owning module,
not the orchestrator. The Wasm module explicitly fetches and verifies the
pinned Qt accessibility sources before offline CMake configuration; its cache
key includes the Qt revision and manifest. The same cache supports the
installed consumer check. Overlay-only helper, manifest and patch changes
select the Wasm lane without PySide or native CTest selection; shared core
and package configuration changes retain their broader lanes.

Modules upload artifacts into the caller's run. The
[Pages workflow](../../.github/workflows/pages.yml) consumes the payload from
main CI; its manual entry prepares both the website and Gallery for recovery.

The required website job runs the build, asset, hero-particle and Spatial
showcase tests on pull requests and `main`. Both the source-contract and website
jobs install the pinned source formatter before preparing the
playground factories and descriptors, so clean runners do not depend on a
developer's local formatter environment. The Gallery language gate validates
localized category labels as well as property and preset labels.
The source-contract job
regenerates the AI catalog and `site/api/catalog.json` from current source before
running their consistency checks. The website module prepares its own checkout
before discovering preview recipes. It records the commit and checkout contents
in a job-local digest. Final assembly reuses that preparation only if the
digest still matches. It always checks the native preview manifest and generates
the homepage and component documents from the installed headers, Gallery
examples, and editorial translations. Generated pages and captures are not tracked in
Git. Catalog snapshots remain available for tools that run without a build;
their checked-in freshness is not a prerequisite for publication. Generation
does not write commits or push back to the branch.

When preview inputs change, the website module builds the native Gallery with
Spatial and QmlBridge, then captures the real widgets under Xvfb. Each capture
is retried once before the build fails. An exact source, recipe, and Qt version
cache key allows unchanged captures to be reused; every image is checked
against its manifest before reuse. These automated captures do not replace
human desktop visual review. The digest covers the complete library and Gallery
source trees, installed headers, resources, build files, and capture workflow.
Qt version, platform, scale, rendering and locale settings also participate;
the transient Xvfb display number does not. Capture settings are job-wide so
cache lookup, capture and publication validate the same environment.

Pages downloads `fluentqt-site-pages` and `fluentqt-wasm-pages` from the same CI
run. It checks both commit receipts, the website file hashes, and full WASM
validation before deploying them together. The website module is required by
`CI Gate`; stale or failed generation cannot silently publish the old documents.
New components still need Gallery registration, examples, and bilingual prose.
CI generates their pages and previews, not their usage guidance.

Website CI runs the static browser theme contract against that generated artifact
before upload, on every pull request. It checks all nine homepage languages, three
themes, forced colors, and wide/narrow layouts without loading WebAssembly.
Website styles, homepage templates, and generation helpers therefore use the
required website lane without starting native validation or a WASM build.
The WASM module retains the real embedded Gallery theme and Spatial contracts;
changes to its runtime, shell, or browser helpers still select that module.
The mixed UI/runtime scripts `site/site.js` and `site/spatial-showcase.js` also
keep the WASM lane because they own real iframe lifecycle and host messages.
The component preview templates, `component_docs.py`, and `site/api/`'s
`component.js`, `component.css`, and `playground.js` use the same lane. Its full
browser suite checks the Button property editor against the built Qt payload,
including accepted values, code copying, stale replies, and recovery. Frontend
changes can reuse a matching compiled payload; they still run the browser checks.

WASM CI builds an external consumer from the installed SDK on every run. It can
reuse the Gallery, examples and SDK when their complete build-input fingerprint
matches a cached build. The fingerprint covers tracked project files, Qt and
Emscripten versions, the pinned emsdk revision, build-tool versions and the runner
image. Website-only files, website generators, release-note Markdown and other non-SDK
documentation are excluded. The playground descriptor generator and release-history JSON
are inputs because the Gallery embeds their data. Installed AI documentation, the bundled Skill,
licenses, resources, presets and unknown new tracked paths remain inputs.

The cache contains only the staged browser payload and installed SDK, with a
complete file hash and permission inventory. It has no prefix restore keys.
Only successful `main` build jobs for push, schedule or manual events write it;
pull requests can restore the default branch's matching cache. A missing,
corrupt or mismatched entry triggers normal compilation. Cache transport errors
also fall back to compilation; a save failure does not fail validated output.
The first run after adopting or changing the cache format needs a normal build.

On a full build-cache miss, Emscripten uses ccache for individual Clang
compilations. Resources are generated and applications are linked in the fresh
build tree. The object cache holds up to 512 MB and is scoped by Ubuntu release,
architecture, Qt version and emsdk revision. Compatible runner image updates
share objects; ccache checks Clang by content plus the compiler inputs. Main
and manually dispatched branches can populate one weekly snapshot per key. Pull requests only restore it.
A manual dispatch with `object_cache=disabled` runs the original compiler path.

After a full build-cache hit, the current run executes its browser groups, wide viewport,
Spatial fallback and installed-consumer checks.
The new run stages its own input artifact and publishes it only after those
checks pass. `build-info.json` keeps `commit` as the current validation/deployment
commit, records the actual compiler source as `build_commit`, and includes
`build_inputs_sha256`. Pages still requires the current run's website and tested
WASM artifacts. Gallery embeds `tools/site/release-history.json` for offline
reading. Editing that file changes the build fingerprint.

Browser failures retain diagnostics for each group, including chart-workbench
screenshots. The log includes the failing Python call stack. Retrying an
intermittent failure must not require discarding successful checks or rebuilding
their shared input.

Full validation sends the same staged files to five parallel Chromium jobs.
Gallery owns route traversal, examples, wide viewport and Spatial fallback.
Interaction owns command menus, the command palette, forms and DataGrid.
Three playground jobs split the registered editors in catalog order. Each editor
goes to the group with the least estimated work, based on its property count
and a fixed cost for opening and resetting the editor. The first group starts
with the cost of checking Button, layout, loading and editor entry points.
Fast validation uses the Gallery job alone. Pages receives
the tested files after every selected group passes.

To compare Chromium environments, dispatch `ci-wasm.yml` directly with
`mode=full` and `compare_chromium=true`. The build stages one artifact for
both sets of five jobs. The `(image)` jobs use the digest-pinned Ubuntu 24.04
Playwright Python image. Compare each pair's complete job duration, including
container initialization and diagnostic uploads, and the last successful browser
job in each set. Inspect queue delays separately. The usual CI and Pages callers
continue to use the hosted setup alone.

Use CMake aggregate targets rather than duplicating lists in YAML:
`fluent_qt_ci_fast_tests`, `fluent_qt_ci_full_tests`, and
`fluent_qt_ci_windows_platform_tests`. When registering a test, choose its
membership in `FLUENT_QT_CI_FAST_TARGETS`, `FLUENT_QT_CI_FULL_TARGETS`, or the
local-only set. `fluent_qt_all_tests` and `fluent_qt_contract_tests` serve local
host and focused contract validation.

Every lane that installs the `Development` component builds
`fluent_qt_development`. This target depends on the base library and all
enabled SDK modules, including plugins that no selected test happens to link.
The matrix validator checks both first-window trials and relocatable installs.
The source package checks the registry, CMake entry points and public umbrella
headers in the finished ZIP even when the packaging host disabled a module.

Build `fluent_qt_ci_full_tests` when selecting `^ci_full$`. Compiling
`fluent_qt_all_tests` for that selection adds local-only binaries that the job
never runs. Test modules link into one executable per test directory and CI
tier, so the aggregates link a few dozen executables rather than one per
module; see [shared test executables](testing-workflow.md#ctest-labels). Exhaustive local builds remain available through `fluent_qt_all_tests`;
the sanitizer lane still builds its separate contract aggregate.

CI may pin build parallelism to its measured runner capacity. Local builds and
matrix builds without an explicit job count use the
[adaptive wrapper](build-workflow.md).

### Measure build changes on the same runner

Dispatch [CI build performance](../../.github/workflows/ci-performance.yml)
on the branch containing the measurement harness. Select a suite and provide
full commit SHAs for `baseline` and `candidate`. This optional workflow measures
builds and tests; it does not replace `CI Gate`, produce release packages, or
publish compiler caches.

The default SHAs replay the historical experiment. To compare the dispatched
revision, select `compare_dispatch` and set the baseline SHA. The job summary
shows both revisions. Uncommitted changes are never included.

The Linux sanitizer and Windows targeted suites alternate clean baseline and
candidate builds in baseline/candidate/candidate/baseline order. The Intel
Gallery suite compares uncached, cold-cache, warm-cache, and uncached builds.
The macOS Python suite compares wrapper PCH off/on/on/off. WASM repeats the
same clean build twice and records each Ninja edge's timing. WASM and Intel
cache comparisons require identical runtime build inputs in both revisions.

Each suite keeps its runner, source path, build path, and parallelism fixed.
Dependency setup is reported separately from compilation. The harness then
removes only linked outputs and rebuilds, rejecting a relink measurement if
any compiled object changes. Baseline test fixtures receive the listed
candidate reliability fixes without changing their test selection. The
`ci-performance-*` artifacts contain the exact variants, phase durations,
cache statistics, and raw logs, including failed phases. Use these paired
measurements to explain build changes; a complete CI run still measures
queueing, artifact transfer, packaging, and browser validation.

### Reuse compiler output and run tests in parallel

The [C++ matrix](../../.github/ci-cpp-matrix.json) sets `ctest_parallel` within
each lane's build capacity. Windows and native display lanes run C++ tests serially.
Tests sharing settings, files or desktop focus must use a CTest `RESOURCE_LOCK`
or `RUN_SERIAL`. See the [testing workflow](testing-workflow.md#ctest-labels).

The full PySide6 binding test steps use two CTest workers for `-L '^pyside$'`,
including the manylinux builds. The Gallery single-instance probe has its own
serial CTest entry. The other Gallery tests can still run in parallel.
Native desktop checks, the focused Spatial tests and Windows heap diagnostics
run separately. The interpreter checks still install each wheel in clean
environments.

Linux and macOS lanes use ccache. A lane's `compiler_cache` names the full lane
that owns its snapshot. The cache key combines that lane, runner OS and
architecture, Qt version, a hash of the `c++ --version` line, and the UTC ISO
week. A successful push or scheduled run on `main` saves the owner's snapshot
once a week. Pull requests, including release pull requests, only restore.
The fast tier never runs on `main`. Its Linux x64 and macOS ARM64 lanes therefore
reuse the identically configured full-lane snapshots.

Each owner sets `compiler_cache_max_size`. The matrix validator keeps the total
within the 2048 MB ccache budget, leaving room for the other caches under the
repository's 10 GiB limit. ccache stores entries at zstd level 5; measured on
local Debug objects, this is about 18% smaller than the default level.

Hosted runners reuse the same absolute workspace path, so keys stay stable
without `base_dir`. Do not set it: ccache would pass relative paths to the
compiler, and tests such as `TestQtCompat` locate repository files from
`__FILE__`. Directory hashing is disabled. Launchers are enabled only after
ccache initializes, before the first CMake configure. Cache setup and transfer
failures fall back to ordinary compilation. The installed first-window trial
clears the launchers so that it times an uncached application build.

Intel macOS runners use ccache when it is preinstalled. If it is missing, they
build Gallery directly. Building ccache and its Homebrew dependencies from
source can exhaust the Gallery smoke check's time budget.

On macOS runners, ccache's Homebrew installation can also expose a newer `fmt`
in the global compiler include path. CI unlinks that formula from Homebrew's
prefix before configuring the project. Its installed keg remains available to
ccache, while Gallery uses matching headers and libraries from vcpkg.

Windows lanes stay on Visual Studio/MSBuild without a compiler cache. MSBuild
has no CMake compiler launcher. Moving to Ninja would change the generator,
architecture selection and debug-information format of presets shared with
desktop packaging. Track ccache hit rates, `Build` step times and repository
cache use after a warm `main` run before changing a lane's limit.

Full Python validation also builds the optional Spatial binding on one Linux
Qt 6.9 lane. It checks the binding and Gallery contracts offscreen, then OpenGL
resource destruction under Xvfb. Release wheels enable Spatial and QmlBridge on every
platform. Candidate and package-index clean installs check the native APIs,
stubs and complete Gallery catalog, then load the bundled Basic.qml scene. These checks do not replace native desktop rendering
and input review.

Run the [local integration preflight](testing-workflow.md#local-integration-preflight)
before pushing. CI runs its Qt-free source and packaging checks in parallel with platform
validation. Website generation depends on these checks, so failure blocks
Pages, `CI Gate` and release readiness. The shared preflight starts with the Qt-free compatibility boundary
checker and its regressions; do not move that gate behind a native/PySide build
or a platform-specific module condition. For a runtime failure, reproduce the failing test with the same
Qt/PySide line and rerun that job before requesting another full matrix. A
same-commit retry can reuse the failed job; a code change needs new validation.
Keep full validation on the final release commit.

## Repository size and font inputs

The source-contract job reports the total size of tracked files with
`python3 tools/dev/fluent_qt_repository_size.py`. It enforces the per-file
limits in `tools/dev/repository-size-budget.json`, including allowances for
reviewed runtime assets. The check also rejects any tracked file that matches
`.gitignore`, so generated site assets and upstream font inputs are listed in
one place. Review resource changes before changing a file limit. The total
excludes Git history, filesystem allocation, and untracked build caches. Use
`--ref` to inspect a committed tree against the current `.gitignore`, or
`--json` for machine-readable results.

Font-generation inputs are cached by their manifest hash. The source-contract
check explicitly prepares verified inputs before the existing typography and
WebAssembly font reproducibility checks. Cached content is always revalidated;
missing or corrupt inputs cannot skip those checks. Ordinary CMake builds do
not fetch font sources.

## Build release artifacts once

For an untagged release version on `main`,
[Release Candidate](../../.github/workflows/release-candidate.yml) builds desktop
packages and the complete Python publication bundle in parallel. It emits
`Release Candidate ready` only after both commit-bound manifests pass. The tag
workflow promotes those artifacts without rebuilding them.

The desktop candidate also installs its Windows ARM64 package on a native
ARM64 runner without a Qt SDK. Architecture, required Spatial DLLs, completed
startup, splash dismissal, and no GPU surface initialization errors are required
before assembly. The retained launch
report explicitly leaves hardware 3D unvalidated; GPU rendering and input need
a capable graphics environment and separate native review.

On an untagged release push with curated notes, Release Candidate owns the
Windows ARM64 installer, the five Ubuntu/Debian SDK and Gallery pairs, the
Arch x86_64 pair, Fedora and openSUSE RPM pairs, and the macOS ARM64 stable-ABI wheel. The Linux jobs test
installation and external SDK consumption before the candidate is assembled. Both Linux full jobs still build Gallery and run their complete C++ test
selection. The Windows candidate requires live interface zoom and verifies the
staged ARM64 runtime before the native installation test. Main CI keeps the
Windows ARM64 native component tests. Full PR, manual, scheduled and
already-tagged main runs keep the independent installer build and both CI DEB
uploads. Bundle-enabled Python runs build one stable-ABI wheel per platform
with its oldest supported CPython, then install and smoke-test that
same wheel on every newer interpreter in the lane's `test_python_versions`.
The dynamic matrix lists Windows ARM64 first and Windows x64 second.
CI, Release Candidate and release recovery share the default of five concurrent
jobs in `ci-python.yml`. All five dynamic wheels can start together. The fixed
macOS ARM64 wheel and the compatibility jobs run outside this limit.
Consult the wheel matrix for supported ABIs and the
[Python publishing runbook](../../bindings/pyside6/PUBLISHING.md) for promotion,
index verification, and recovery.

Both macOS stable-ABI wheel jobs precompile the generated Shiboken module
header once per build. Each wrapper still compiles separately. The compiler
tracks header changes within that build, and each new runner starts from source.

A release push starts Release Candidate and full CI together. They share
hosted-runner capacity, including the account's platform-specific limits. A
matrix's `max-parallel` specifies how many jobs may run together. Actual start
times depend on runner availability. The C++ matrix allows up to ten concurrent
jobs. After a matrix change, compare queue time, execution time and the last
required job to finish across runs with the same validation scope.

The main matrix builds in C++ CI, desktop Release Candidate, and Desktop Compat
Packages use `tools/dev/fluent_qt_build.py --jobs auto` when `build_parallel` is
empty, including on Windows. The workflow validator checks all three entry
points, preserves explicit job counts, and requires build failures to propagate.
The Intel macOS Gallery build logs the CPU model, starting load, wall time and
CPU time alongside the selected compiler job count.

Require a successful full `CI Gate` before merging a release-to-main pull
request. Merging earlier sends full-only failures to `main`, where every fix
costs another full run and candidate rebuild.
Configure that required check in the `main` branch rules; workflow source checks
alone do not enforce repository settings. For an external failure, rerun failed
jobs in the same run and commit: successful lanes and their retained artifacts
can be reused. A source change requires validation of the new commit.

## Validate CI changes

The full Windows x64 and Linux x64 Qt 6.2 jobs also run
[`verify_shared_sdk.py`](../../tools/quality/verify_shared_sdk.py).
It checks the default static targets in a shared-library host project, builds
the shared SDK with all five modules, relocates its installation, and runs
separate Widgets-only and all-module applications. The Windows fixture enables
automatic exports in the host and verifies that each SDK DLL keeps its explicit
exports. With Visual Studio 2022 or newer the fixture treats duplicate exports
(`LNK4197`) as errors. To repeat this with a desktop Qt kit, run
`python3 tools/quality/verify_shared_sdk.py --qt-prefix /path/to/Qt`.

External actions use full commit SHAs with readable version comments;
container actions use image digests. Concrete revisions live in workflow YAML,
where Dependabot can update them and their version comments. Do not duplicate
Action SHAs in Python validators or test expectations.

[ci_action_policy.py](../../.github/scripts/ci_action_policy.py) owns the shared
pinning rules and the allowed Actions and invocation counts for the Pages
pipeline. The boundary validator applies that policy to workflows and checks
immutable references in starter templates. Step comparisons accept updated
full SHAs while still checking the Action repository, inputs, permissions, and
artifact provenance. Action upgrades remain subject to PR review and the
owning CI lanes; a valid pin alone does not establish compatibility.

```bash
python3 .github/scripts/test_classify_ci_changes.py
python3 .github/scripts/test_validate_ci_cpp_matrix.py
python3 .github/scripts/test_validate_ci_workflow_boundaries.py
python3 .github/scripts/validate-ci-workflow-boundaries.py
```

Run the tests for any changed release or packaging helper as well. A passing
classifier or matrix check does not prove a native runner or publication path
has executed; record that distinction in the change's validation results.

<!-- docs-nav:bottom:start -->
---
[← Qt Component Test Conventions](qt-component-test-conventions.md) · [Contents](../SUMMARY.md) · [Development index](README.md) · [Logging Workflow →](logging-workflow.md)
<!-- docs-nav:bottom:end -->
