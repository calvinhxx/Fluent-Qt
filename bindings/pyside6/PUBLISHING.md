# Python Publishing Runbook

> **Status:** Current release guide

<!-- docs-nav:top:start -->
[Documentation](../../docs/README.md) › [Python bindings](README.md) › Compatibility and delivery

[← PySide6 manylinux build and audit policy](MANYLINUX.md) · [Contents](../../docs/SUMMARY.md) · [Python bindings index](README.md) · [PySide6 compatibility and coverage →](ROADMAP.md)
<!-- docs-nav:top:end -->

This document is the release contract for the `FluentQt` and
`FluentQt-Gallery` Python distributions. It complements the general
[release governance](../../docs/development/release-governance.md), the
[wheel matrix](wheel-matrix.json), and the [manylinux policy](MANYLINUX.md).

A release is complete when one immutable candidate bundle passes TestPyPI,
PyPI, attestation, and clean public-install verification. Published files must
match the candidate hashes; no wheel is rebuilt during promotion.

## Immutable release bundle

The automatic Release Candidate workflow builds one artifact named
`fluentqt-python-release-bundle` while desktop packages build in
parallel. The stable Release workflow promotes that exact artifact instead of
rebuilding wheels after the tag. Scheduled or manual full CI can still build
the same bundle by setting `python_release_bundle=true` for isolated checks.

```text
python-release-bundle/
├── dist/                         # wheels declared by wheel-matrix.json
├── audits/                       # required manylinux audit reports
├── PYTHON_SHA256SUMS.txt
└── python-release-manifest.json
```

`.github/scripts/assemble-pyside-release-bundle.py` rejects compatibility-only
CPython 3.10 wheels, raw `linux_*` wheels, missing or extra matrix entries,
wrong package metadata, missing PyPI Markdown descriptions or project links,
mismatched manylinux evidence, and non-identical Gallery wheels. Every build
lane must produce a byte-identical Gallery wheel; the bundle retains one copy.
The wheel matrix, rather than prose totals, defines the required file set.

Release builds include the native APIs, Python modules and stubs for Spatial,
ChartTools and QmlBridge. Enable all three in each release configuration,
including the manylinux repair build. Candidate, TestPyPI and PyPI install
checks set `FLUENTQT_REQUIRE_SPATIAL=1`, `FLUENTQT_REQUIRE_CHART_TOOLS=1`
and `FLUENTQT_REQUIRE_QML_BRIDGE=1`. The Gallery wheel must expose both
**ChartToolsSession** and **ChartDataset** under **Plugins → ChartTools**.
Spatial can still fall back to 2D at runtime on unsupported hardware.

The manifest records the project version, source commit, originating workflow
run and attempt, every wheel hash, and every audit hash. TestPyPI and PyPI must
receive the files from this artifact. A publication run never rebuilds wheels.

## Stable-ABI wheel set

Each platform and architecture publishes one `FluentQt` wheel tagged
`cp3XY-abi3`. Its release lane builds with the oldest CPython in the lane's
`test_python_versions`: 3.11, or 3.12 on Linux ARM64 (see the
[manylinux policy](MANYLINUX.md)). The tag is therefore the install floor, and
`Requires-Python: >=3.11,<3.14` remains the upper bound. After the
build-interpreter checks, the lane installs that exact wheel in a fresh
environment for each newer listed interpreter and runs the core and Gallery
wheel smoke and `pip check` through
[`smoke-pyside-wheel-interpreters.py`](../../.github/scripts/smoke-pyside-wheel-interpreters.py).

Before promoting a stable-ABI candidate, every release platform and architecture
in the matrix must pass its native build, installed-wheel acceptance, and
additional interpreter checks on the final source commit. Linux checks use the
repaired manylinux wheel. Windows checks must reject version-specific Python
runtime DLL imports. One platform's successful build does not validate the
others; local helper tests do not replace these candidate jobs or the TestPyPI
and PyPI verification stages.

The extension compiles with `Py_LIMITED_API=0x03090000`, matching the
`cp39-abi3` PySide6 and Shiboken6 6.9.3 runtime. Under the limited API,
Shiboken 6.9's `pep384impl.h` redeclares the buffer functions, which conflicts
with CPython's own declarations from the 3.11 level on, so do not raise the
macro for this runtime. On Windows the module links `python3.lib`, and the
wheel builder rejects a `.pyd` that imports any `python3XY.dll`.

`FLUENT_QT_PYSIDE6_STABLE_ABI=OFF` builds a `cp3XY-cp3XY` wheel for local
comparison only. The wheel matrix, bundle assembler, and index verifier accept
only the stable-ABI set. The non-published Qt 6.2.4 compatibility artifact
stays single-version. Releases that predate this policy published one wheel
per CPython version; their index files are immutable and unaffected.

## One-time Trusted Publishing setup

The top-level [Python Release workflow](../../.github/workflows/python-release.yml)
must exist on the default branch before GitHub can dispatch it for a release
branch or tag. It is the workflow identity registered with the package indexes;
the reusable `ci-python.yml` workflow is not a publisher.

Create these GitHub deployment environments:

| Environment | Deployment branch/tag policy | Approval |
|---|---|---|
| `testpypi` | Selected branches `release/*` and protected tags `v*` | Workflow gate |
| `testpypi-gallery` | Selected branches `release/*` and protected tags `v*` | Workflow gate |
| `pypi` | Protected tags matching `v*` | Workflow gate |
| `pypi-gallery` | Protected tags matching `v*` | Workflow gate |

For a single-maintainer repository, do not configure required reviewers on the
four environments. The stable Release workflow is the publication boundary;
the environments still enforce the ref and package-scoped Trusted Publisher
identities. Disable administrator bypass. If release ownership expands,
required reviewers can be added as a second gate.

The `release/*` policy supports manual TestPyPI checks before tagging. The
standard stable path runs both index stages from the protected `v*` tag. A
mismatched release branch or tag is rejected before a publisher receives OIDC.

The package-specific environments are intentional. PyPI rejects two pending
projects that use the same owner/repository/workflow/environment identity,
because that identity would be ambiguous when it creates a project for the
first time. After the projects exist, one publisher may technically authorize
multiple projects, but retaining separate identities keeps first publication
and later releases consistent and limits each short-lived token to one
distribution.

Register four Trusted Publisher records, one for each distribution and index:

| Index | PyPI project | Owner | Repository | Workflow | Environment |
|---|---|---|---|---|---|
| TestPyPI | `FluentQt` | `calvinhxx` | `Fluent-Qt` | `python-release.yml` | `testpypi` |
| TestPyPI | `FluentQt-Gallery` | `calvinhxx` | `Fluent-Qt` | `python-release.yml` | `testpypi-gallery` |
| PyPI | `FluentQt` | `calvinhxx` | `Fluent-Qt` | `python-release.yml` | `pypi` |
| PyPI | `FluentQt-Gallery` | `calvinhxx` | `Fluent-Qt` | `python-release.yml` | `pypi-gallery` |

If the `FluentQt` pending records were already registered with `testpypi` and
`pypi`, keep them. Add only the two Gallery environments and register the two
Gallery records with the `-gallery` environment names. Do not delete and
recreate a valid Core record.

Use pending publishers when a project does not yet exist. Do not add a PyPI or
TestPyPI API token to repository, organization, or environment secrets. Only
the two matrix upload job definitions receive `id-token: write`; each expands
to package-scoped Core and Gallery jobs. They do not checkout source or execute
repository scripts. Both jobs download package-specific subsets of the same
verified candidate; neither job may build or substitute artifacts.

## Prepare a release candidate

1. Integrate the release into `release/X.Y.x`, then promote it to `main` as
   described in the release governance document.
2. Keep the CMake, vcpkg, documentation, Python API manifest, Core wheel, and
   Gallery wheel versions aligned at `X.Y.Z`.
3. Review `docs/releases/vX.Y.Z.md` and the maintainer changelog.
4. Require the automatic `CI full` and `Release Candidate` runs on the final
   `main` commit to pass `Release ready` and `Release Candidate ready`.

The normal main-push CI intentionally omits the publication bundle.
The separate candidate workflow builds it once before tagging, in parallel
with desktop packages and normal validation. Its receipt binds both candidate
manifests to the exact repository, commit, run, and producing attempts.

## Optional TestPyPI check

For an isolated pre-tag package check, manually run bundle-enabled full CI on
the matching release branch and then dispatch:

```bash
gh workflow run CI \
  --ref release/X.Y.x \
  -f matrix=full \
  -f python_release_bundle=true

gh workflow run python-release.yml \
  --ref release/X.Y.x \
  -f stage=testpypi \
  -f recovery=false
```

This check is optional and never authorizes PyPI. It locates the successful
bundle-enabled CI run, verifies the manifest and existing index files, uploads
with `skip-existing`, then performs clean installation and smoke tests.

## Stable tag and synchronized publication

Create the annotated tag only after the final `main` commit passes both
`Release ready` and `Release Candidate ready`:

```bash
git tag -a vX.Y.Z -m "Release vX.Y.Z"
git push origin vX.Y.Z
```

The tag starts one standard chain:

1. Release resolves the successful candidate run for the exact tag commit and
   verifies both manifests and checksums without recompiling.
2. Release packages the source and Agent Skill, then publishes the stable
   GitHub Release with the prebuilt desktop packages.
3. Release dispatches `python-release.yml` at the same tag with `stage=all`.
   It follows the run ID returned by GitHub. A temporary failure to read that
   run's status triggers a read retry. A failed or cancelled run fails Release.
4. The Python workflow publishes and verifies TestPyPI before any PyPI upload.
5. It publishes the same files to PyPI, verifies all attestations, installs
   both public distributions, and runs the smoke suites.

The Release run is successful only when the synchronized Python run succeeds.
The Python preflight verifies the tag, public GitHub Release, source commit,
originating Release Candidate run and artifact-producing attempt, bundle
manifest, hashes, and package-index state. No wheel is rebuilt after the final
`main` candidate or between indexes.

The TestPyPI smoke uses Linux x64 with CPython 3.11 to:

- install PySide6-Essentials and Shiboken6 6.9.3 from production PyPI;
- install both FluentQt distributions from TestPyPI with `--no-deps`;
- run `pip check`, version/import/UILib smoke, and Gallery offscreen smoke,
  requiring the installed Spatial API and the complete Gallery route catalog.

Package-index JSON and Simple API edges can converge at different times. The
exact-version install therefore uses bounded, cache-free retries after the
hash gate passes. Existing files are skipped only after their hashes match the
manifest. A mismatch requires a new version because package-index files are
immutable.

If the synchronized publisher is interrupted, rerun the failed Release jobs.
`stage=all` accepts only exact manifest subsets on both indexes. When all
files of a distribution already match, its upload step is skipped. Partial
uploads resume, and installation and production attestation checks run again.

If candidate artifacts expire or a post-tag packaging recovery is required,
manually run `Release Candidate` from the stable tag, wait for
`Release Candidate ready`, and rerun Release. Do not use `require_ci=false` to
substitute artifacts from another commit.

## Partial production recovery

Use recovery only when a production run uploaded some, but not all, files:

```bash
gh workflow run python-release.yml \
  --ref vX.Y.Z \
  -f stage=pypi \
  -f recovery=true
```

Recovery first requires every existing PyPI file for `X.Y.Z` to be a subset of
the manifest with an identical SHA-256. Only then may the publish action skip
existing files. Never use recovery to replace a file, upload a rebuilt wheel,
or bypass TestPyPI.

`source_tag` remains an emergency input for a missed TestPyPI stage from a
bundle-enabled release-branch CI run. It is not part of the standard release
path and never moves a ref or rebuilds a wheel.

<a id="m6-closure-evidence"></a>

## Release evidence

Record the following in the release evidence:

- Release Candidate run ID, artifact-producing attempts, and source commit;
- promoting Release run ID;
- synchronized Python workflow run ID;
- `FluentQt` and `FluentQt-Gallery` PyPI project URLs;
- SHA-256 of `python-release-manifest.json`;
- successful public-index clean-install and attestation verification.

The stable tag is cut from the validated `main` commit. After publication,
merge that tagged `main` commit back into the matching `release/X.Y.x` branch
before the next patch, following release governance. Compatibility-only wheels
remain validation artifacts and must not enter the publication bundle.

<a id="v160-closure-record"></a>
<a id="v161-standard-publication-record"></a>

The [v1.6.0 closure](publication-history.md#v160-closure-record) and
[v1.6.1 publication](publication-history.md#v161-standard-publication-record)
records preserve the former M6 evidence separately from this current runbook.

<!-- docs-nav:bottom:start -->
---
[← PySide6 manylinux build and audit policy](MANYLINUX.md) · [Contents](../../docs/SUMMARY.md) · [Python bindings index](README.md) · [PySide6 compatibility and coverage →](ROADMAP.md)
<!-- docs-nav:bottom:end -->
