# FluentQt Onboarding Tools

> **Status:** Current guide

<!-- docs-nav:top:start -->
[Documentation](../../docs/README.md) › [AI-assisted development](../../docs/ai/README.md) › Workflow

[← Choosing and migrating to FluentQt](../../docs/ai/choosing-fluentqt.md) · [Contents](../../docs/SUMMARY.md) · [AI-assisted development index](../../docs/ai/README.md) · [Add a FluentQt GUI to a project →](../../docs/ai/add-gui-to-project.md)
<!-- docs-nav:top:end -->

## Environment doctor

`fluentqt_doctor.py` runs a read-only local check without modifying your project
or making network calls. The C++ check configures a tiny temporary Qt Widgets
build and cleans it up afterward.

From a FluentQt checkout or source package:

```bash
python3 tools/onboarding/fluentqt_doctor.py --profile cpp
python3 tools/onboarding/fluentqt_doctor.py --profile python
```

If Qt is not on CMake's default search path:

```bash
python3 tools/onboarding/fluentqt_doctor.py \
  --profile cpp \
  --cmake-prefix-path /path/to/Qt/6.9.3/platform
```

The C++ profile also accepts `--toolchain-file`. When no prefix is supplied,
the tool checks `CMAKE_PREFIX_PATH`, `Qt6_DIR`/`Qt5_DIR`, and common `qmake` or
`qtpaths` commands before using CMake's default search.

Agents should use the stable JSON form:

```bash
python3 tools/onboarding/fluentqt_doctor.py --profile cpp --format json
```

The report follows [doctor-report.schema.json](doctor-report.schema.json). It
has `schema_version: 1`, a `ready` boolean, pass/warning/failure counts, and
ordered checks with repair hints. Exit code `0` means no blocking finding;
warnings do not block. Exit code `1` means at least one required capability is
missing.

The Python profile checks the interpreter version and installed packages.
Release wheels cover CPython 3.11–3.13 on supported platforms, with a 3.12
minimum on Linux ARM64. With source-built FluentQt bindings, all three
generated Python projects also install on CPython 3.10.

## Project creator

`fluentqt create` writes a maintained starter into a new directory. It never
overwrites an existing target and never embeds the target's absolute path in
generated files.

```bash
python3 tools/onboarding/fluentqt create my-app \
  --language cpp --starter workbench
```

Choose `existing-qt` for a bounded panel that can be added to an existing
application. Choose `workbench` for an app shell with domain, application,
infrastructure, UI, tests, and CI boundaries, or `monitor` for an operations
telemetry console with KPI cards, a `LineChart`, and a filterable `DataGrid`.
All three starters are available for `cpp` and `pyside6`; C++ is the canonical
implementation.

```bash
python3 tools/onboarding/fluentqt create my-panel \
  --language cpp --starter existing-qt --dry-run
python3 tools/onboarding/fluentqt create my-monitor \
  --language cpp --starter monitor
python3 tools/onboarding/fluentqt create my-python-app \
  --language pyside6 --starter workbench --format json
```

Use `--name`, `--id`, and `--accent #RRGGBB` to set product identity. The JSON
report follows [create-report.schema.json](create-report.schema.json). Every
project includes `.fluentqt/architecture.json`, which can be checked with the
Skill's project-structure validator.

Both `workbench` and `monitor` starters expose `--quality-report`. It lays out the generated
window, prints a versioned FluentQt Inspector report, and exits without changing
the interface.

## Source blocks

`fluentqt blocks` and `fluentqt add` copy maintained, copy-and-own C++ and PySide6
page blocks into an existing project without creating a new repository wrapper or
overwriting existing files unless `--force` is passed. A batch write failure restores the
previous files and permissions. If restoration itself fails, the command reports
the destination’s `.fluentqt-add.pending` directory containing the originals.

The six maintained blocks are `settings-page`, `auth-sign-in`, `telemetry-monitor`,
`log-console`, `ai-chat-workspace`, and `empty-error-state`.

```bash
python3 tools/onboarding/fluentqt blocks
python3 tools/onboarding/fluentqt blocks show settings-page --include-files
python3 tools/onboarding/fluentqt add settings-page path/to/src/ui/pages \
  --language cpp --namespace acme::ui --class-prefix Acme --include-prefix ui/pages
python3 tools/onboarding/fluentqt add auth-sign-in path/to/pkg/ui \
  --language pyside6 --dry-run --format json
```

Use `--language` (`cpp` or `pyside6`), `--namespace`, `--class-prefix`, and
`--include-prefix` to match your application's layout, and `--dry-run` before writing.
The JSON report follows [block-report.schema.json](block-report.schema.json), lists
required `FluentQt` CMake targets or Python modules, and never embeds absolute target
paths in generated files.

## First-window trial

`fluentqt trial` runs the same `doctor` and `create` commands a new user sees,
then configures, builds, tests, and enters the generated application's real
window show path. A C++ test or window step fails if its CTest filter matches
no tests. The trial makes no network requests and removes its temporary project
unless `--target` is supplied.

From a checkout, measure the C++ Workbench against that source tree:

```bash
python3 tools/onboarding/fluentqt trial \
  --profile cpp \
  --starter workbench \
  --fluentqt-source . \
  --output first-window.json
```

Against an installed development package, omit `--fluentqt-source` and pass its
prefix with `--cmake-prefix-path` when CMake does not find it automatically.
For an installed Python wheel, use `--profile python`.

The report follows
[first-window-report.schema.json](first-window-report.schema.json). A passing
run proves that the starter reached `window.show()` through its packaged smoke
path; it is not a visual-quality score. Keep reports from clean machines to
measure completion rate and time-to-first-window instead of estimating them.

<!-- docs-nav:bottom:start -->
---
[← Choosing and migrating to FluentQt](../../docs/ai/choosing-fluentqt.md) · [Contents](../../docs/SUMMARY.md) · [AI-assisted development index](../../docs/ai/README.md) · [Add a FluentQt GUI to a project →](../../docs/ai/add-gui-to-project.md)
<!-- docs-nav:bottom:end -->
