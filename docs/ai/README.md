# AI-assisted GUI development

> **Status:** Current guide

[Documentation home](../README.md) · [Contents](../SUMMARY.md)

Use the [build-fluentqt-gui Skill](../../.agents/skills/build-fluentqt-gui/SKILL.md)
to create, integrate, redesign, or fix a C++ or PySide6 interface.

## Choose an entry point

| Task | Start here |
|---|---|
| Evaluate FluentQt or migrate an existing Qt Widgets / PySide6 app | [Choosing and migrating to FluentQt](choosing-fluentqt.md) |
| Build a new app or add a GUI to an existing project | [Integration guide](add-gui-to-project.md), then the Skill's new-interface workflow |
| Fix an existing application | The Skill's existing-interface workflow and the owning code/tests |
| Generate a page layout in Page Studio | [Connect a Worker or use OpenAI directly](../../tools/site/studio-ai-worker/README.md#connect-to-page-studio) |
| Maintain FluentQt components, Gallery, or bindings | Repository `AGENTS.md` and [maintainer gates](../../.agents/skills/build-fluentqt-gui/references/fluentqt-maintainer-gates.md) |
| Edit docs, catalogs, or Skill guidance | [Documentation style](../development/documentation-style.md) and asset checks below |

## Describe the change

Name the action a user should be able to take and what they should see
afterward. For an existing app, point to the screen, model, or sample data
the agent can use to verify the result. If appearance matters, identify the
reference and which details to carry over.

> In our C++ binary-size viewer, let me filter the symbol table by name.
> Reuse the existing symbol model and match the search field and typography
> on the Files page. With the sample binary open, typing `main` should show
> only matching symbols. Clearing the field should restore all rows in their
> previous sort order. Build the app and try both actions.

This example uses an existing screen as its visual reference. For a new
interface, the [design workflow](../../.agents/skills/build-fluentqt-gui/SKILL.md#new-or-redesigned-interfaces)
lets you compare concepts and select one before implementation.

## Set up a consumer project

Run the read-only `doctor` command first, then use `create` if you need a new project directory:

```bash
python3 tools/onboarding/fluentqt doctor --profile cpp
python3 tools/onboarding/fluentqt create my-app --language cpp --starter workbench
```

Use `--profile python` and `--language pyside6` for PySide6. `workbench` sets
up a standalone app window, while `existing-qt` generates a panel you can drop
into an existing Qt app. See the [onboarding tools guide](../../tools/onboarding/README.md)
for prefix detection, dry runs, JSON output, and first-window smoke tests.

## Find a component

The [API Explorer](https://calvinhxx.github.io/Fluent-Qt/api/) is the browsable
reference. Catalog queries return a small structured result:

```bash
python3 tools/ai/query_ai_catalog.py --search "expandable hierarchy"
python3 tools/ai/query_ai_catalog.py --component tree-view
python3 tools/ai/query_ai_catalog.py --pattern direct-library --json
```

Confirm candidates against their public headers or Python imports, Gallery
examples, and tests. A catalog result does not establish the target project's
ownership, event loop, cancellation, or persistence behavior.

### Query the catalog through MCP

For AI coding clients (Claude Code, Cursor, Codex, or Antigravity) that prefer
tool discovery over manual CLI calls, start the read-only catalog MCP server
from a FluentQt checkout:

```json
{
  "command": "python3",
  "args": [
    "/absolute/Fluent-QT/tools/ai/fluentqt_catalog_mcp.py",
    "--project-root",
    "/absolute/Fluent-QT"
  ]
}
```

After extracting the Skill ZIP, start the included server from the
`build-fluentqt-gui` directory with
`python3 tools/ai/fluentqt_catalog_mcp.py --catalog assets/fluentqt-ai-catalog.json`.
The bundled templates are available through `catalog_get_blocks`.

The catalog snapshot carries the Chinese component names and descriptions used by
the website, so Chinese searches also work when the JSON file is copied on its
own. The installed SDK and Skill ZIP expose the six source blocks when the server
uses their bundled catalog.

In a standalone SDK layout without C++ headers, pass
`--catalog /path/to/fluentqt-ai-catalog.json` instead. Catalog search,
component summaries, sample snippets, and guidance work without headers;
C++ header inspection (`catalog_get_api`) reports an explicit error and
`catalog_validate_usage` returns a partial result warning when headers are
absent.

| Tool | Read-only purpose |
|---|---|
| `catalog_overview` | Catalog counts, source availability, categories, and pattern/guide indexes |
| `catalog_search_components` | Search components by English or Chinese keywords, category, CMake target, or PySide6 support |
| `catalog_get_component` | Full component metadata, accessibility coverage, playground schema, and sample summaries |
| `catalog_get_api` | Parsed C++ public header declarations, enums, inheritance, and PySide6 manifest/typesystem status |
| `catalog_get_samples` | Bounded Gallery C++ and PySide6 source snippets by component or sample ID |
| `catalog_get_guidance` | Application patterns, integration ownership rules, and component selection guides |
| `catalog_validate_usage` | Check property names/types, members, and enum values against headers and PySide6 metadata |
| `catalog_get_blocks` | List, inspect, or fetch rendered copy-and-own C++ and PySide6 starter blocks (`fluentqt add`) |

Qt base-class checks in `catalog_validate_usage` cover a curated subset of common
`QObject`, `QWidget`, and `QAbstractButton` members rather than an exhaustive Qt
header inventory. All eight tools declare MCP read-only annotations and make no
writes or Qt runtime imports. See [Source blocks](../../tools/onboarding/README.md#source-blocks)
to copy rendered blocks directly into a consumer project via `fluentqt add`.

## Inspect the result

For a running development preview, use the
[preview session and MCP workflow](../development/gallery-preview-workflow.md#operate-a-running-preview).
It lets an AI client inspect the real widget tree, capture screenshots, click,
type, and stage exposed data/state values. Python previews update on save;
C++ `--watch` rebuilds and restarts after successful compilation.

Use the [Inspector contract](../architecture/inspector-report.md) for commands
and diagnostic rules. The Skill's
[completion workflow](../../.agents/skills/build-fluentqt-gui/SKILL.md#validate-and-finish)
owns consumer acceptance; the
[repository verifier](../development/gui-verification-workflow.md) owns named
FluentQt component and Gallery scenarios.

## Package and maintain the Skill

Agents that discover `.agents/skills/` can use the repository copy directly.
The checkout uses the catalog in `docs/ai/generated/`. The standalone Skill, SDK,
and source package include a copy at the Skill’s local asset path.
Other compatible agents can install the archive, including its catalog,
onboarding tools, starters, references, and validators:

```bash
python3 tools/ai/package_fluentqt_skill.py --project-root . --output-dir dist
```

For local development, a personal Skill installation can symlink to the
checkout's `.agents/skills/build-fluentqt-gui` directory. This keeps its
instructions, scripts, and catalog current together. Use the archive when an
installation must work independently of that checkout; refresh the whole
package after updates. Avoid separately edited copies under the same name.

Package checks verify portability and asset contracts; quality claims require the
[benchmark](../../.agents/skills/build-fluentqt-gui/references/cross-agent-benchmark.md).

| Information | Source of truth |
|---|---|
| Components, routes, samples, names, and tests | [Generated AI catalog](generated/fluentqt-ai-catalog.json) |
| Selection and integration guidance | [guidance.json](guidance.json) |
| Installed public API | [API catalog](../../site/api/catalog.json) |
| Built-application review scenes | [Application scene manifest](evals/application-scenes.json) |
| Agent workflow and consumer acceptance | [build-fluentqt-gui](../../.agents/skills/build-fluentqt-gui/SKILL.md) |
| Optional project analysis exchange | [Project analysis schema](project-analysis.schema.json) |

For WebView, the AI catalog and website use the desktop C++ branch of each
Gallery **Key usage** example. The Gallery **Full example** tab retains the
shared implementation, and **HTML** contains the corresponding page or fragment.

Do not hand-edit generated catalogs or the Skill snapshot. Regenerate after
component, sample, binding, test, or guidance changes:

```bash
python3 tools/ai/generate_ai_catalog.py --project-root .
python3 tools/dev/fluent_qt_repository_size.py
```

After Skill or AI documentation changes, run the asset gate. It checks catalog
freshness and evaluation cases, reachable Skill resources, design/review
validators, and package portability:

```bash
python3 tools/ai/validate_ai_assets.py --project-root .
```

The [AI delivery record](../development/adoption-and-ai-roadmap.md) preserves
historical milestones and benchmark evidence.

## Compatibility and safety

C++ consumers use C++17, Qt Widgets 5.15+ or 6.2+, and `FluentQt::FluentQt`.
Python consumers use Python 3.10+, PySide6/Shiboken6 6.2+, and the `FluentQt`
package; published binaries follow the [wheel matrix](../../bindings/pyside6/wheel-matrix.json).
Use exported APIs and preserve existing entry points unless replacement is
requested. Doctor and Inspector run locally and read-only; project source,
screenshots, and usage data are not collected automatically.
