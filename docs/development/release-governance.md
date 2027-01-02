# Release Governance

> **Status:** Accepted contract

<!-- docs-nav:top:start -->
[Documentation](../README.md) › [Development](README.md) › Packaging and release

[← Packaging Workflow](packaging-workflow.md) · [Contents](../SUMMARY.md) · [Development index](README.md)
<!-- docs-nav:top:end -->

Use this workflow when planning branches, commit messages, release tags,
changelog generation, and release automation.

This is a lightweight single-maintainer flow. The project does not use a
long-lived `develop` branch. Maintenance branches such as `release/1.0.x`
represent supported patch lines, not Git Flow release branches.

## Branches

- `main` is the default branch, the stable-tag source, and the latest promoted
  baseline. A release-candidate push to `main` (curated notes, untagged
  version) runs both the standard full validation gate and the immutable
  desktop/Python release candidate build. Other pushes, such as post-release
  history updates, use path classification and do not produce `Release ready`.
- `release/<major>.<minor>.x` branches are long-lived patch lines. The highest
  active version is the normal working branch for features, fixes, CI,
  packaging, documentation, and other maintenance.
- Commit routine single-maintainer changes directly to the latest long-lived
  release branch after appropriate validation. Do not create a short-lived
  `feat/*`, `fix/*`, `docs/*`, `ci/*`, or `chore/*` branch by default. Keeping
  the patch line linear makes tag-to-tag changelog review straightforward.
- Use older supported release branches only for deliberate backports to those
  patch lines. Do not mix new-line development into an older branch.
- Promote the intended `release/X.Y.x` commit to `main` before a stable release,
  normally with a rebase merge after the release pull request's full `CI Gate`
  passes. Wait for both `Release ready` and
  `Release Candidate ready` on that final `main` SHA, then cut `vX.Y.Z` from
  the same commit. Treat tag creation as the publication boundary and obtain
  explicit maintainer approval first.
- After publication, merge the tagged `main` commit back into the matching
  release branch before new patch work. This synchronization merge is the
  deliberate exception to the otherwise linear patch line; it keeps the public
  tag in that branch's ancestry after a rebase merge changed commit IDs.
- Create a temporary branch only when explicitly needed for external review,
  contributor work, or risky isolation. Rebase-merge it to keep history linear,
  then delete it promptly.
- Do not create a permanent `develop` branch, and do not delete supported
  long-lived release branches.

## Bilingual website history

Public release notes in `docs/releases/vX.Y.Z.md` remain the canonical record.
Maintain their bilingual summaries, publication metadata, related documentation
IDs, and migration instructions in `tools/site/release-history.json`.
The website's version history is generated from that input during
the ordinary website build; generated HTML stays untracked.

Schema version 2 keeps one version timeline with explicit `groups`. Each group
owns its bilingual `summary`, `changes`, `migrations`, `related` document IDs,
and public `headers`. Use one group per scope in an entry:

| Scope | Audience and content |
|---|---|
| `uilib` | Applications using the C++ or PySide6 library: APIs, component behavior, library dependencies and package compatibility |
| `gallery` | Gallery users and builders: examples, navigation, app settings, diagnostics, Gallery packages and app-only build requirements |
| `project` | Historical website or community updates with no library or Gallery behavior change; shown only under All |

Split a sentence that combines a library API with its Gallery example into the
respective groups. Do not repeat a mixed summary above those groups. Migration
requirements inherit the group's scope: the Gallery private-header requirement
must never appear as a library migration. The six-bullet budget applies to the
whole version, across all groups. Published groups require a summary; empty
Unreleased uses `"groups": []`.

The page filters entire groups, including summaries, search terms and migration
badges. Scope, keyword, upgrade baseline and migration-only filters combine and
persist in the URL. Existing version and migration anchors stay stable; without
JavaScript, all groups remain readable.

Opening a version or migration link reveals its target, clearing conflicting
filters if needed. When a reader changes a filter and hides the current target,
remove that anchor from the URL so a later reload keeps the chosen filters.
Keep anchors whose targets remain visible, and leave unknown or unrelated page
anchors untouched.

When preparing a release:

1. Add the canonical release note and its English and Chinese summary. Mark a
   not-yet-published version as `candidate`, with no publication timestamp.
   List the note in `docs/navigation.json` and run
   `python3 tools/docs/generate_navigation.py` to refresh the contents and release index.
2. Describe every breaking change with affected callers, before/after names or
   code, and the action needed to migrate. Add affected component/guide IDs or
   public header paths so the release search finds the change. A breaking-change
   heading starting with `## Breaking` requires a migration record; headings
   such as `## Non-breaking changes` do not.
   Keep removed document IDs in `retired_document_ids` so historical component
   searches remain useful after an API page is retired.
   Add source-only API additions to the `uilib` group in `unreleased` before merging. Related
   component, guide, and header-reference pages show a notice linked to the
   pending record. Move those associations with the change when it ships so
   published APIs no longer show an unreleased notice.
3. After reviewing the translation, record the source digest with
   `python3 tools/site/release_history.py --refresh-digest X.Y.Z`. Navigation-only
   regeneration does not invalidate this digest.
4. When publication is confirmed, set `status` to `published` and record the
   actual GitHub `published_at` timestamp in UTC. Move delivered entries out of
   `unreleased`, update its `after` baseline, and retain pending changes there.
   Set `cpp_ci_tag` in `tools/onboarding/starters/manifest.json` to the published
   tag so newly generated C++ projects test against that release.
   Do not infer publication from the CMake version or assign a release number
   to development-only changes.
5. Run `python3 tools/site/build_site.py --prepare` and
   `python3 tools/site/test_release_history.py`. These checks require every
   version note to have a current translation and pass the copy-quality gate.
   Website artifacts must include both languages of the version history and the
   legacy roadmap redirects.

### Release and migration writing rules

`tools/site/release_history.py` enforces deterministic copy checks during website
preparation and release preflight. Follow these authoring rules when writing or
updating `tools/site/release-history.json`:

- **Write for upgraders, not repository maintainers.** Include public APIs,
  component behavior, packaging/CMake changes, and user-visible Gallery features
  or fixes. Omit internal CI caching, grouped test executables, benchmark
  workflows, sponsor widgets, and documentation-chrome tweaks.
- **Scale detail to the release.** Put small patch releases directly in
  `summary` with `"changes": []` instead of repeating the summary in bullets.
  Keep larger releases to at most 6 `changes` bullets, one topic per bullet; do
  not splice unrelated fixes with `;` or `；` in either language. Semicolons
  inside inline code are allowed.
- **Format every identifier as inline code.** Wrap component and session classes
  (`` `LineEdit` ``, `` `Transfer` ``, `` `DiagnosticSession` ``), qualified
  symbols (`` `FontIcon::setFontFamily()` ``), CMake options
  (`` `FLUENT_QT_BUILD_GALLERY` ``), headers (`` `<FluentQt/Particles.h>` ``),
  and system packages (`` `qt6-base-private-dev` ``) in backticks. Inline code
  spans count as a single word toward the prose length budget, so naming exact
  APIs is never penalized. Known API names also require backticks when directly
  adjacent to Chinese prose; a name inside a longer ASCII identifier is not a match.
- **Cut defensive filler and Doxygen jargon.** Avoid LLM boilerplate such as
  `without changing ...`, `while preserving ...`, `seamless`, `comprehensive`,
  `robust`, or raw header-comment terms like `bounded collector`. When an edge
  condition matters to callers, state the concrete fact plainly (for example,
  `unit suffixes such as px (kept separate from the edited text)`). Neutral
  technical verbs such as `deliver`, `delivers`, and `delivering` are allowed
  for event or signal delivery; promotional qualifiers remain subject to the gate.
- **Author Chinese natively.** Write `zh` from the engineering meaning rather than translating English clauses word for word; avoid stacked modifiers and calques such as `保留调用方的所有权约定`, `有容量上限的诊断采集`, or `支持保持编辑焦点的成员补全示例`.

| Avoid | Prefer |
|---|---|
| `LineEdit and ComboBox support plain-text suffixes and custom trailing widgets without changing edited values or caller ownership.` | `` `LineEdit` and `ComboBox` display unit suffixes such as `px` (kept separate from the edited text) or host a custom trailing widget. `` |
| `Editable ComboBox geometry stays stable after selection and model changes; the NumberBox drag indicator is centered across display scales.` | Split unrelated fixes or group them under a clear `Fixes ...` lead without semicolon splicing, with `` `ComboBox` `` and `` `NumberBox` `` in backticks. |
| `Build and release validation reuse compiler output and grouped test executables, with paired performance measurements and the existing validation coverage.` | Omit internal CI/test-runner plumbing from public upgrade notes. |
| `新增有容量上限的诊断采集与 ZIP 打包能力` | ``新增 `DiagnosticSession`，将近期交互事件与控件快照打包为内存 ZIP。`` |

Keep engineering plans in `docs/development/technical-debt-roadmap.md`; the
website does not duplicate this internal maintenance queue as a public roadmap.
The former `api/roadmap/` and `zh-CN/api/roadmap/` URLs redirect to their respective
release histories. Historical roadmaps remain delivery records, not new commitments.

## Commits

Use Angular-style Conventional Commits:

```text
<type>(<scope>): <summary>
```

The scope is optional. Keep the summary imperative, concise, and without a final
period.

Allowed commit types:

- `feat`: user-visible feature or new capability.
- `fix`: bug fix.
- `perf`: performance improvement.
- `refactor`: internal code change that does not alter behavior.
- `docs`: documentation-only change.
- `test`: tests or test infrastructure.
- `build`: CMake, packaging, dependencies, or build system change.
- `ci`: GitHub Actions and other CI automation.
- `style`: formatting-only change.
- `chore`: repository maintenance that does not fit another type.
- `revert`: revert a previous commit.

Suggested scopes include `components`, `gallery`, `foundation`, `windowing`,
`navigation`, `cmake`, `docs`, `ci`, and `release`.

Examples:

```text
feat(gallery): add platform design hero cards
fix(windowing): keep macOS traffic lights aligned
ci(release): add tagged release workflow
build(cmake): add release packaging preset
docs(release): document tag policy
```

For breaking changes, use either `!` in the header or a `BREAKING CHANGE:`
footer:

```text
feat(components)!: rename legacy namespace exports

BREAKING CHANGE: Consumers must include fluent component headers from
src/components.
```

Keep unrelated changes in separate commits so changelog generation can classify
them accurately.

## Versions

Use SemVer:

```text
MAJOR.MINOR.PATCH
```

- Increment `PATCH` for compatible bug fixes.
- Increment `MINOR` for new compatible functionality.
- Increment `MAJOR` for incompatible public API or packaging contract changes.
- While the project is `0.x`, incompatible public changes may use a `MINOR`
  bump, but the commit or release notes should still call out the break.

Until a dedicated version file exists, the root CMake project version is the
source of truth:

```cmake
project(FluentQt VERSION X.Y.Z LANGUAGES CXX C)
```

Release automation must verify that the tag version and CMake project version
match.

## Tags

Use annotated SemVer tags with a leading `v`:

```text
vX.Y.Z
vX.Y.Z-rc.N
```

Examples:

```bash
git tag -a v0.2.0 -m "Release v0.2.0"
git tag -a v0.2.0-rc.1 -m "Release v0.2.0-rc.1"
```

Rules:

- Stable releases use `vX.Y.Z`.
- Release candidates use `vX.Y.Z-rc.N`.
- Tags must point at a commit whose CMake project version matches the tag.
- Do not move or replace a public release tag. Publish a patch release instead.
- Prefer a `chore(release): vX.Y.Z` commit when the release updates version
  metadata, changelog files, or packaging metadata before tagging.

## Changelog

Use Conventional Commits between release tags as the auditable maintainer
changelog. Do not publish that commit list directly as public release notes.
Public notes need an editorial pass that groups iterative commits into a few
user-visible outcomes and explains why the release matters.

Store reviewed public notes at `docs/releases/vX.Y.Z.md` before creating the
tag. Start with a short release theme, then describe capabilities and fixes in
user language. Avoid commit scopes, implementation-only terminology, repeated
entries for the same problem, and generic maintenance summaries. Link to the
full comparison when commit-level detail is useful.

Maintainer changelog review can still group commits as follows:

| Commit type | Changelog section |
| --- | --- |
| `feat` | Features |
| `fix` | Bug Fixes |
| `perf` | Performance |
| `build`, `ci` | Build & CI |
| `docs` | Documentation |
| `refactor` | Refactoring |
| `test` | Tests |
| `chore`, `style` | Maintenance or omitted |

Breaking changes must be called out in a dedicated section even when the project
is still below `1.0.0`.

Use the generator for both reviewed public notes and maintainer changelog
review:

```bash
python scripts/release/generate_changelog.py --from v1.0.0 --to HEAD
python scripts/release/generate_changelog.py --from v1.0.0 --to HEAD --audience maintainer
python scripts/release/generate_changelog.py --tag v1.1.0 --require-curated --output release-notes.md
```

While developing the current patch line, review only its unreleased range:

```bash
python scripts/release/generate_changelog.py --from v1.3.2 --to release/1.4.x --audience maintainer --check
```

`--tag` resolves the previous release tag automatically when `--from` is not
provided. For public output, the generator automatically discovers
`docs/releases/<tag>.md`. `--require-curated` fails when that reviewed file is
missing, which is mandatory in the GitHub Release workflow. Without it, the
script may produce a commit-derived draft for local review, but that draft must
not be published unchanged.

The generator skips merge commits and `chore(release): vX.Y.Z` release-marker
commits. Use `--audience maintainer` for the detailed commit-by-commit view with
stable section ordering and short SHAs for traceability.

Use `--check` before tagging when you want to fail on commits that cannot be
classified by the Conventional Commit rules:

```bash
python scripts/release/generate_changelog.py --from v1.0.0 --to HEAD --check
```

The GitHub Release workflow publishes notes from this generator with
`--notes-file` instead of GitHub's default generated notes.

## Release Checklist

Before creating a stable tag:

1. During development, run the
   [local integration preflight](testing-workflow.md#local-integration-preflight)
   and review any missing Qt/PySide version coverage. On the matching
   `release/X.Y.x` branch, run
   `python scripts/release/preflight.py --refresh`. The gate checks current
   `main` ancestry, a clean worktree, version and notes, the C++ build matrix,
   Designer registrations, Studio metadata and interactions, publication
   contracts, and a temporary source ZIP. Have CMake and Node.js on `PATH`.
   With a built release PySide6 Gallery, append
   `--pyside-build-dir <build-directory>` to compare the live samples with
   the checked-in Python catalog. A missing test fails this explicit check.
   Without that option, run the snippet check in the PySide6 validation lane.
   Keep platform compatibility tests in CI. Then
   confirm the maintainer has explicitly approved making the version public.
   The unpromoted range must be linear. If it still contains the previous
   post-release synchronization merge, review and rebase the commits after that
   synchronization onto current `main` before opening the PR. Verify that the
   resulting tree retains the intended changes. The preflight rejects merge
   commits in this range so an unsuccessful GitHub rebase does not force a
   history rewrite and another full PR validation after the first run finishes.
   Merges already included in `main` do not block promotion.
2. Add and review `docs/releases/vX.Y.Z.md`, then preview it with
   `--require-curated` and review the maintainer changelog from the previous
   release tag. The automatic candidate refuses to package an untagged version
   without these curated notes.
3. Open the `release/X.Y.x` → `main` pull request and wait for its full
   `CI Gate`. Fix failures on the release branch; rerun failed jobs for an
   external failure. Record the reviewed head SHA and watch the checks with
   `gh pr checks <pr> --required --watch --interval 10`. When the full gate
   passes, rebase with `gh pr merge <pr> --rebase --match-head-commit <sha>`.
   An administrator using an authorized review exception must first verify that
   the review count is the only blocker and all required checks passed on that
   head. In that case use the same pinned merge with `--admin`. Tag the final
   `main` commit after steps 5 and 6.
4. Confirm `main` and the worktree are clean, point at the intended commit, and
   declare the intended CMake project version.
5. Wait for the automatic `CI full` run triggered by the `main` push. If a
   manual rerun is needed, use
   `gh workflow run CI --ref main -f matrix=full -f python_release_bundle=false`.
   The GitHub Release workflow requires the exact tagged commit to have a
   successful `Release ready` check; do not substitute a tree-equivalent run
   from the release branch or disable `require_ci` for a standard release.
   For an untagged release-ready version, the simultaneous Release Candidate
   owns the macOS ARM64 CPython 3.11 wheel, the Windows ARM64 installer, and
   the Linux x64 and ARM64 Qt 6.2 DEBs. Full CI runs the Linux C++ suites
   and the Windows ARM64 native platform tests.
   If the change touches CMake, tests, Qt compatibility, platform behavior, or
   component input/windowing behavior, include the Ubuntu 22.04 Linux validation
   covered in [Linux Workflow](linux-workflow.md).
6. Wait for `Release Candidate ready` on the same `main` SHA. It must contain
   the verified desktop packages, the complete Python wheel bundle, and a receipt binding
   both candidates to that repository and commit. Together with `Release ready`,
   this covers the macOS ARM64 Python representative and the installed Windows
   ARM64 Gallery on the release commit. For a post-tag recovery, run
   `Release Candidate` manually from the tag instead of weakening the identity
   checks. For Windows/macOS packages, verify the installed runtime notices and
   retain the exact corresponding Qt source required by their Qt `NOTICE.md`.
7. Create and push an annotated tag on that exact SHA.
8. Let the stable Release workflow verify and promote the immutable candidates,
   package the source and Agent Skill, then publish the GitHub Release, one
   aggregate `SHA256SUMS.txt`, and the synchronized Python release.
9. Require the linked Python run to verify TestPyPI, PyPI, attestations, and
   clean installation of both distributions. Release then queues the independent
   vcpkg registry workflow and links its run in the job summary.
10. Merge the tagged `main` commit back into `release/X.Y.x` before continuing
   patch development on that line.

### GitHub asset verification and retries

Tag pushes and manual publications share one writer group per tag. Validation-only
runs use a separate group. The [publisher](../../scripts/release/publish_github.py)
checks the staged files against `SHA256SUMS.txt` before writing. A new release
starts as a draft. The publisher uploads the packages, verifies their GitHub
SHA-256 digests, uploads the checksum list last, then verifies the entire remote
inventory including the checksum file. If GitHub omits an asset digest, the
publisher streams the asset to compute it. Only a verified inventory can be
published. A requested draft stays private.

After creating a draft, the publisher checks for it immediately and retries
an absent result after 1, 2, 4 and 8 seconds. This loop only reads the release
list. An API error, duplicate tag or unexpected publication state stops the
job before any upload.

If publication fails, rerun the failed job with the original candidate and
`release-source` artifacts. Matching assets are reused. A draft can replace
staged files with the same name. A public release can only receive missing
files. Unexpected names, duplicate names, or a public asset with a conflicting
digest or incomplete upload stop publication. Investigate the inventory before
retrying. Rebuilding ZIPs can change their digests even for the same source.
Never replace published bytes to force a match. Use a patch release when the
published content needs to change.

Stable releases publish the supported PySide6 distributions to TestPyPI and
PyPI; follow the
[Python publishing runbook](../../bindings/pyside6/PUBLISHING.md). The normal
`CI full` run remains focused on validation. In parallel, the automatic
`Release Candidate` workflow builds the complete Python wheel bundle and desktop
packages before tagging. A stable tag verifies their commit-bound manifests
and promotes them without recompiling, then runs TestPyPI → verification →
PyPI → attestation and install verification. Release is not green until the
linked Python workflow succeeds. Manual candidate and Python dispatches are
recovery tools, not standard release steps.

The two index verification jobs share the wheel smoke script inside the
workflow so recovery can check out older source tags. Each job creates its
own environment. TestPyPI uses pinned Qt dependencies and installs the
candidate wheels with `--no-deps`. Public PyPI resolves dependencies normally
and retains its separate attestation checks.

Each public stable Release also includes `fluent-qt-vX.Y.Z-vcpkg.zip` in its
assets and checksum list. Release renders this overlay from the tagged port
recipe using the version and SHA512 of GitHub's tag archive.
The [vcpkg registry workflow](../../.github/workflows/vcpkg-registry.yml)
checks that the public asset has the digest computed during publication. Windows and
Linux install that asset and run the external Widgets consumer in Debug and
Release. On success, the registry workflow submits the tested port to `microsoft/vcpkg`
through `calvinhxx/vcpkg`. An existing Fluent-Qt update PR advances to the
newer stable version while it awaits review. Each release keeps its own
downloadable overlay. Follow the registry run separately for the PR link.
Registry availability follows the upstream merge.

For v1.14.4 only, after verifying the original ZIP, both consumers and the
submitter apply the [same pinned port correction](../../scripts/release/backport_vcpkg_port.py).
It disables the private Qt live zoom probe in the Widgets port. The release
ZIP and source checksum remain unchanged. See the
[overlay installation instructions](build-workflow.md#platform-prerequisites-and-overlay-fallback).

Set the repository Actions secret `VCPKG_PR_TOKEN` once using a contributor
credential that can push to `calvinhxx/vcpkg` and open or edit its PRs in
`microsoft/vcpkg` (for a classic GitHub PAT, use the `public_repo` scope).
Before pushing a new port revision, the submitter checks the fork parent,
write access and `master` ancestry. When upstream workflow files changed on a
fast-forward path, it syncs the fork without force and verifies the resulting
commit against the checkout. A diverged branch or a concurrent upstream update
stops submission. Inspect the fork before retrying. If GitHub denies the sync,
use **Sync fork** on [calvinhxx/vcpkg](https://github.com/calvinhxx/vcpkg)
and rerun **Submit vcpkg port**. A dry run leaves remote branches untouched.
If the credential expires, replace it and rerun the failed registry job. To
retry from scratch, dispatch `vcpkg-registry.yml` on `main` with the stable
`release_tag` and `overlay_sha256` from its published `SHA256SUMS.txt`.
If dispatch fails, retry the queue job. GitHub and PyPI packages are already public.
Reruns recognize a matching open PR or published version and skip older
releases when a newer version is pending or already registered.

### Upstream registry PR checklists

When opening or updating a distribution PR, use the target registry's current
PR template. If it provides a checklist, keep the wording, order, and nesting
of every item in the applicable checklist. Fill in template placeholders and
check only items verified for this submission. Leave other boxes unchecked.
Put explanations, test results, and screenshots outside the checklist unless
the template asks for them in a specific place.

For vcpkg, choose the new-port checklist for a first submission and the
port-update checklist for an existing port. The
[submission script](../../scripts/release/submit_vcpkg_port.py) reads both from
the upstream template. If the checklist changes during review, verify the new
items before marking them complete. See the
[vcpkg maintainer's feedback on the first submission](https://github.com/microsoft/vcpkg/pull/55305#issuecomment-7176990435).

## Release Package Sets

- `standard` publishes 22 desktop assets:
  - Windows installers for x64 (Qt 5.15 and 6.9.3) and ARM64 (Qt 6.9.3).
  - macOS DMGs for x64 (Qt 5.15 and 6.9.3) and arm64 (Qt 6.9.3).
  - Five UILib/Gallery DEB pairs: Ubuntu 22.04 x64 (Qt 5.15 and 6.2),
    Ubuntu 22.04 ARM64 (Qt 6.2), Ubuntu 26.04 x64 and Debian 13 x64 (distribution Qt 6).
  - An Arch Linux x86_64 UILib/Gallery pair. The candidate verifies the
    package release against the Arch recipe and includes both files in the checksums.
  - Two x86_64 RPM pairs for Fedora 45 and openSUSE Leap 16.1. Each distribution
    verifies the SDK on its own and Gallery with its matching SDK before promotion.
- `smoke` runs only the Qt 6.9.3 macOS x64 and Windows x64 package
  lanes without publishing and is intended for manual release workflow
  validation.

The package catalog lives in `.github/package-matrix.json`; `standard` and
`smoke` are selected from that shared source of truth.

<!-- docs-nav:bottom:start -->
---
[← Packaging Workflow](packaging-workflow.md) · [Contents](../SUMMARY.md) · [Development index](README.md)
<!-- docs-nav:bottom:end -->
