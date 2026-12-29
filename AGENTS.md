# Project Guidelines

## Start with the task

Read the owning code and the guide sections relevant to the task below.
[README.md](README.md) owns supported versions and entry points;
[docs/README.md](docs/README.md) owns the reader tree. Use the
[development index](docs/development/README.md) for workflows not listed here.

For implementation requests, identify the caller-visible result and how to
check it. Resolve routine choices from the owning code and proceed through
the relevant checks below. Ask when a decision would change the requested
scope or needs user approval, such as selecting a new GUI design. At handoff,
report any assumption that affects the result and how you verified it.

| Task | Read |
|---|---|
| Local setup and builds | [Build workflow](docs/development/build-workflow.md); [Linux workflow](docs/development/linux-workflow.md) for Linux |
| C++ or test changes | [Testing workflow](docs/development/testing-workflow.md), including the local static gate; [test conventions](docs/development/qt-component-test-conventions.md) when authoring tests |
| Any component source change, including private implementation | [Required website alignment review](docs/development/documentation-style.md#component-changes-require-a-website-review); verify affected component pages and shared guides against the changed code |
| New component behavior or Qt/platform fix, including private implementation | [Design before implementation](docs/development/compatibility-policy.md#design-before-implementation); establish ownership before editing and run the Qt-free boundary gate |
| Public API change | [API conventions](docs/development/component-api-conventions.md), [compatibility policy](docs/development/compatibility-policy.md) |
| Trace an earlier API decision or audit a baseline | [Historical API audit](docs/development/component-api-audit.md); its dated addenda are evidence, not current rules |
| Runtime ownership or overlays | [Architecture](docs/architecture/README.md); [overlay behavior](docs/architecture/overlay-behavior.md) for popups, flyouts, dropdowns, and drawers |
| Optional plugin extensions | [Plugin contract](docs/architecture/plugins.md) for lifecycle, dependencies, thread affinity, and caller-owned widgets |
| Application QML hosting | [QmlBridge](docs/architecture/qml-bridge.md) for explicit Quick initialization, session unloading, borrowed context models, and scene-owned roots |
| Visible component change | [Accessibility inventory](docs/development/accessibility-inventory.md), [visual review](docs/development/visual-review.md) |
| Cross-cutting maintenance or high-risk visual work | [Technical debt roadmap](docs/development/technical-debt-roadmap.md) and its [visual evidence inventory](docs/development/visual-evidence-inventory.json) |
| Gallery samples or card images | [Sample/source alignment](docs/development/app-sample-optimization.md), [preview workflow](docs/development/gallery-preview-workflow.md), or [card images](docs/development/gallery-control-images.md) |
| FluentQt application creation, integration, or GUI improvement | Canonical [build-fluentqt-gui Skill](.agents/skills/build-fluentqt-gui/SKILL.md); [AI tools index](docs/ai/README.md) for discovery and catalogs |
| Documentation or Skill maintenance | [Documentation style](docs/development/documentation-style.md), [AI tools index](docs/ai/README.md); a docs-only change does not require GUI design work |
| CI, packaging, or release | [CI workflow](docs/development/ci-workflow.md), [packaging](docs/development/packaging-workflow.md), [release governance](docs/development/release-governance.md) |
| Diagnostics | [Logging workflow](docs/development/logging-workflow.md) |

## Boundaries to preserve

- CMake target ownership follows [uilib/](uilib/) for the Widgets library and its
  minimal example, [plugin/](plugin/) for the lifecycle framework and its
  `plugin_extension`, `ChartTools`, `Particles`, `Spatial`, `QmlBridge`, and `WebBridge` subdirectories, and [app/](app/)
  for Gallery and its support targets. Keep this `add_subdirectory()` hierarchy
  consistent across IDEs. Library sources remain under `src/`; standalone
  example entry points and sources remain under `examples/`.
- The project uses C++17 and Qt Widgets 5.15+ or 6.2+. `FluentQt` itself has no
  spdlog dependency. Library diagnostics use Qt logging with a `fluentqt.*`
  category; Gallery/tests use [support/logging/Log.h](support/logging/Log.h).
- [src/design/](src/design/) owns tokens; [src/compatibility/](src/compatibility/)
  owns Qt/platform helpers; [src/utils/](src/utils/) owns diagnostics.
  [src/components/](src/components/) is grouped by category with mirrored tests
  under [tests/components/](tests/components/). Shared infrastructure belongs in
  `foundation/`, composition surfaces in `layout/`, and model/view surfaces in
  `collections/`. Indexed plotting models and views belong in `charts/`. Perspective widget hosts
  and item transforms belong in `spatial/` (`fluent::spatial`), built by the opt-in
  `FluentQt::Spatial` target with `FluentQt::Plugins` as a public dependency.
  Use `SpatialSession` for shared extension activation and cleanup; preserve
  the native 2D fallback. Keep Plugins and OpenGL out of base package discovery.
  Preserve caller-owned collection and chart models.
- Optional chart transformations, linked interactions and visual annotations
  live in `charttools/` (`fluent::charttools`), owned by `plugin/ChartTools`.
  `FluentQt::ChartTools` links Plugins. Keep basic plotting in the Widgets library.
- Particle effects live in `particles/` (`fluent::particles`), built only by the
  optional `FluentQt::Particles` target owned by `plugin/Particles`. Keep them out
  of the base library. Spatial links Particles for its GPU layer; keep
  dependencies acyclic (Spatial → Particles → Plugins → FluentQt).
- Nonvisual plugin infrastructure lives in `foundation/plugins/`
  (`fluent::plugins`), built by opt-in `FluentQt::Plugins`. Concrete extension
  dependencies belong in separate targets; preserve borrowed plugin/host
  ownership and application-owned models, permissions, and widget lifetimes.
  Python authoring uses `fluentqt.plugins`; WebAssembly compiles the shared C++
  lifecycle into the application. Keep plugin/host ownership borrowed; Python
  callers retain unparented plugin wrappers or provide a Qt owner. Do not add
  a separate browser manager.
- Desktop web content lives in `webbridge/` (`fluent::webbridge`), owned by
  `plugin/WebBridge`. Keep system web engines in `compatibility/private/web/`
  and out of Widgets, PySide6 and browser builds. Use `WebSession` for the
  borrowed view lifecycle and separate trusted scripts from markup previews.
- Application QML hosts live in `qmlbridge/` (`fluent::qmlbridge`), built by
  opt-in `FluentQt::QmlBridge` with public Plugins and private Qt Qml/Quick/
  QuickWidgets dependencies. Keep Quick out of the Widgets core and base package
  discovery. Use `QmlSession` for activation and unloading; application context
  models remain borrowed. Select the Quick backend explicitly before the first
  Quick surface, and keep QWidget-only QMLPlus independent of this module.
- Use `FluentEnterEvent` from `compatibility/InputEventCompat.h` in new `enterEvent`
  overrides; `QtCompat.h` remains the compatible umbrella. Include compatibility
  helpers by domain, keep private adapters in `compatibility/private/`, and put
  native window backends in `compatibility/platform/`. Qt/OS branches, including
  indirect version capability guards, belong in those adapters rather than
  component implementations. Inside `namespace fluent::<category>`, inherit shared mixins as
  `public FluentElement, public QMLPlus`; qualify them with `fluent::` outside.
- [FluentQtInstallHeaders.cmake](cmake/FluentQtInstallHeaders.cmake) is the
  installed-header allowlist. Update it with public headers; keep private
  implementation headers out. Application examples use `<FluentQt/FluentQt.h>`.
- Fluent is the only visual contract. Branding uses Light/Dark semantic tokens
  and accent customization, not a second design-language enum or geometry
  branch. Compose existing Fluent components before duplicating widgets or
  paint/style code, including visible tests and demos.
- Non-trivial public APIs use concise English Doxygen `@brief` and a `zh_CN:`
  line. Follow [comment style](docs/development/comment-style.md) without
  mechanically rewriting untouched comments.
- Update the accessibility inventory for new or materially changed visible
  components. Keep Gallery previews and displayed source semantically aligned.
- Keep core and plugin Gallery entries in the shared ordered catalog. Synchronize
  routes, sample IDs, interactions and teaching source across C++, Python and
  WebAssembly. Desktop Galleries show their own language and the browser shows
  both. Label portable examples honestly when an SDK binding or engine is
  unavailable. Never invent a binding or drop a route from the shared contract.
- Keep `examples/` focused on minimal library integration. Interactive component
  demonstrations belong in Gallery samples.
- Do not keep empty component directories. A category addition/removal updates
  the README overview, tests CMake, and this map.
- Register tests with `add_qt_test_module`. Modules of one directory and CI
  tier share an executable: customize `test_<name>_objects`, use
  `${test_<name>_EXECUTABLE}` in custom commands, and keep test-local helpers
  in anonymous namespaces. Shared QApplication, resources,
  style, and fonts belong in [QtGTestMain.cpp](tests/support/QtGTestMain.cpp);
  `SetUpTestSuite()` is for component-specific setup.

## Validate the changed surface

Use the current host preset and the adaptive build wrapper. For a configured
macOS arm64 checkout, replace `test_<name>` with the owning target:

```bash
python3 tools/dev/fluent_qt_build.py --preset vcpkg-osx --target test_<name>
ctest --preset vcpkg-osx -L '^test_<name>$' --output-on-failure
```

Run focused checks and required owner gates, then broaden only for changed
dependencies or unresolved risks. Before committing or pushing C++ changes,
run the read-only [local static gate](docs/development/testing-workflow.md#local-static-gate).

Every component source change requires the
[website alignment review](docs/development/documentation-style.md#component-changes-require-a-website-review).
Fix mismatched English/Chinese descriptions, usage examples and API comments
in the same change; do not defer documentation alignment to a later task.
If the review finds no documentation impact, record the affected pages and why
they remain accurate. Report the review outcome and checks at handoff, and
distinguish local regeneration from publication to the live website.

Follow the [VisualCheck contract](docs/development/testing-workflow.md#visualcheck)
for window lifetime, layout, skips, and snapshots. A skipped test, registered
scenario, or offscreen result is not native visual approval. Close maintenance
phases only with the roadmap's checked-in exit condition and evidence.

After adding, removing, or reordering reader-facing Markdown, update
`docs/navigation.json` and run:

```bash
python3 tools/docs/generate_navigation.py --project-root .
python3 tools/docs/validate_documentation.py --project-root .
```

Never hand-edit generated navigation or catalogs. Report what was verified
and any remaining platform or visual-review boundary separately.
