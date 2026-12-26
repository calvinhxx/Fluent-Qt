#!/usr/bin/env python3
"""Run the cheap, deterministic gates before opening a stable-release PR."""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
COMPATIBILITY_BOUNDARY_CHECKER = "tools/quality/check_compatibility_boundaries.py"
VERSION_RE = re.compile(
    r"project\s*\(\s*FluentQt\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)"
)
STABLE_TAG_RE = re.compile(r"^v[0-9]+\.[0-9]+\.[0-9]+$")


class PreflightError(RuntimeError):
    pass


@dataclass(frozen=True)
class ReleaseContext:
    version: str
    branch: str
    base_ref: str
    head_sha: str
    previous_tag: str
    target_tag: str
    notes_path: Path


def run(
    command: list[str],
    *,
    root: Path,
    capture: bool = False,
) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command,
        cwd=root,
        check=False,
        stdout=subprocess.PIPE if capture else None,
        stderr=subprocess.PIPE if capture else None,
        text=True,
        encoding="utf-8",
        errors="replace",
    )


def git_output(root: Path, *args: str) -> str:
    result = run(["git", *args], root=root, capture=True)
    if result.returncode != 0:
        detail = (result.stderr or result.stdout or "").strip()
        raise PreflightError(detail or f"git {' '.join(args)} failed")
    return result.stdout.strip()


def project_version(root: Path) -> str:
    try:
        text = (root / "CMakeLists.txt").read_text(encoding="utf-8")
    except OSError as error:
        raise PreflightError(f"cannot read CMakeLists.txt: {error}") from error
    match = VERSION_RE.search(text)
    if not match:
        raise PreflightError("cannot resolve the FluentQt project version")
    return match.group(1)


def expected_branch(version: str) -> str:
    major, minor, _patch = version.split(".")
    return f"release/{major}.{minor}.x"


def latest_stable_tag(root: Path) -> str:
    tags = git_output(root, "tag", "--merged", "HEAD", "--sort=-version:refname")
    for tag in tags.splitlines():
        if STABLE_TAG_RE.fullmatch(tag):
            return tag
    raise PreflightError("no previous stable release tag is reachable from HEAD")


def collect_release_context(root: Path, base_ref: str) -> ReleaseContext:
    version = project_version(root)
    branch = git_output(root, "symbolic-ref", "--short", "HEAD")
    required_branch = expected_branch(version)
    if branch != required_branch:
        raise PreflightError(
            f"version {version} must be promoted from {required_branch}, not {branch}"
        )
    if git_output(root, "status", "--porcelain"):
        raise PreflightError("worktree is not clean; commit or remove local changes first")

    git_output(root, "rev-parse", "--verify", f"{base_ref}^{{commit}}")
    head_sha = git_output(root, "rev-parse", "HEAD^{commit}")
    ancestry = run(
        ["git", "merge-base", "--is-ancestor", base_ref, "HEAD"], root=root
    )
    if ancestry.returncode == 1:
        raise PreflightError(
            f"{branch} does not contain current {base_ref}; rebase before opening the PR"
        )
    if ancestry.returncode != 0:
        raise PreflightError(f"could not compare {branch} with {base_ref}")

    target_tag = f"v{version}"
    target = run(
        ["git", "show-ref", "--verify", "--quiet", f"refs/tags/{target_tag}"],
        root=root,
    )
    if target.returncode == 0:
        raise PreflightError(f"{target_tag} already exists")
    if target.returncode not in (0, 1):
        raise PreflightError(f"could not inspect refs/tags/{target_tag}")

    if git_output(root, "rev-list", "--merges", f"{base_ref}..HEAD"):
        raise PreflightError(
            f"release range contains merge commits; review and rebase the unpromoted "
            f"commits onto {base_ref} before opening the PR, so GitHub can rebase-merge "
            "without repeating full CI after a history rewrite"
        )

    notes_path = root / "docs" / "releases" / f"{target_tag}.md"
    try:
        notes = notes_path.read_text(encoding="utf-8").strip()
    except OSError as error:
        raise PreflightError(f"cannot read curated notes at {notes_path}: {error}") from error
    if not notes:
        raise PreflightError(f"curated notes are empty: {notes_path}")

    return ReleaseContext(
        version=version,
        branch=branch,
        base_ref=base_ref,
        head_sha=head_sha,
        previous_tag=latest_stable_tag(root),
        target_tag=target_tag,
        notes_path=notes_path,
    )


def compatibility_boundary_check() -> tuple[str, list[str]]:
    return (
        "compatibility boundaries",
        [sys.executable, COMPATIBILITY_BOUNDARY_CHECKER,
         "--project-root", ".", "--self-test"],
    )


def integration_checks(output_dir: Path) -> list[tuple[str, list[str]]]:
    """Run source/packaging contracts without a Qt SDK or an installed wheel."""
    python = sys.executable
    contract = str(output_dir / "gallery-contract.json")
    return [
        compatibility_boundary_check(),
        ("CI component registration", [python, ".github/scripts/test_classify_ci_changes.py"]),
        ("C++ build and install matrix", [python, ".github/scripts/validate-ci-cpp-matrix.py"]),
        ("WASM build cache", [python, ".github/scripts/test_wasm_build_cache.py"]),
        ("Python API policy", [python, "bindings/pyside6/tools/verify_api_policy.py"]),
        ("core wheel inventory", [python, "bindings/pyside6/tests/test_wheel_builder.py"]),
        ("desktop candidate assembly", [python, ".github/scripts/test_assemble_desktop_release_candidate.py"]),
        ("Python platform artifact coverage", [python, ".github/scripts/test_verify_pyside_platform_artifacts.py"]),
        ("binding verifier tests", [python, "bindings/pyside6/tests/test_generated_contract_verifier.py"]),
        ("binding test partition", [python, "bindings/pyside6/tests/test_binding_test_partition.py"]),
        ("catalog MCP protocol and package", [python, "tools/ai/test_fluentqt_catalog_mcp.py"]),
        ("Gallery wheel builder", [python, "bindings/pyside6/gallery/tests/test_wheel_builder.py"]),
        ("Gallery smoke contracts", [python, "bindings/pyside6/gallery/tests/test_gallery_wheel_smoke_contracts.py"]),
        ("homepage asset versions", [python, "tools/site/test_generate_localized_site.py"]),
        ("website release history", [python, "tools/site/test_release_history.py"]),
        ("WASM Gallery asset versions", [python, "tools/wasm/test_gallery_assets.py"]),
        ("Gallery artwork validator", [python, "tools/gallery/test_validate_control_artwork.py"]),
        ("Gallery artwork source contracts", [python, "tools/gallery/test_export_control_images.py", "SourceContract"]),
        ("Gallery artwork inventory", [python, "tools/gallery/validate_control_artwork.py"]),
        ("Designer registrations", [python, "tools/designer/prepare_catalog.py", "--check-catalog"]),
        ("Studio metadata and translations", [python, "tools/site/generate_studio_metadata.py", "--check"]),
        ("native Gallery contract", [python, "bindings/pyside6/gallery/tools/generate_gallery_contract.py", "--project-root", ".", "--output", contract]),
        ("Gallery contract coverage", [python, "bindings/pyside6/gallery/tests/test_gallery_contract_generator.py", "--project-root", ".", "--contract", contract]),
    ]


def lightweight_checks(
    context: ReleaseContext, output_path: Path, pyside_build_dir: Path | None = None
) -> list[tuple[str, list[str]]]:
    python = sys.executable
    checks = integration_checks(output_path.parent) + [
        ("tracked file size limits", [python, "tools/dev/fluent_qt_repository_size.py"]),
        ("C++ matrix contracts", [python, ".github/scripts/test_validate_ci_cpp_matrix.py"]),
        ("GitHub publication protocol", [python, "scripts/release/test_publish_github.py"]),
        ("vcpkg submission protocol", [python, "scripts/release/test_submit_vcpkg_port.py"]),
        ("Gallery public header boundary", [python, ".github/scripts/validate-gallery-boundary.py"]),
        ("project metadata", [python, ".github/scripts/validate-project-metadata.py"]),
        ("desktop package matrix", [python, ".github/scripts/validate-package-matrix.py"]),
        ("Python wheel matrix", [python, ".github/scripts/validate-pyside-wheel-matrix.py"]),
        ("CI workflow boundaries", [python, ".github/scripts/validate-ci-workflow-boundaries.py"]),
        ("Studio interactions", ["node", "--test", "tools/site/test_studio.mjs"]),
        ("source ZIP and plugin inventory", [
            "cmake", "-DFLUENT_QT_SOURCE_DIR=.",
            f"-DFLUENT_QT_SOURCE_PACKAGE_DIR={output_path.parent}",
            f"-DFLUENT_QT_SOURCE_PACKAGE_VERSION={context.version}",
            "-P", "cmake/CreateSourcePackage.cmake",
        ]),
        ("release preflight tests", [python, "scripts/release/test_preflight.py"]),
        ("release-branch freshness tests", [python, ".github/scripts/test_check_release_branch_freshness.py"]),
        ("AI assets", [python, "tools/ai/validate_ai_assets.py", "--project-root", "."]),
        ("onboarding doctor", [python, "tools/onboarding/test_fluentqt_doctor.py"]),
        ("onboarding create", [python, "tools/onboarding/test_fluentqt_create.py"]),
        ("onboarding trial", [python, "tools/onboarding/test_fluentqt_trial.py"]),
    ]
    if pyside_build_dir:
        checks.append(("native Python snippet freshness", [
            "ctest", "--test-dir", str(pyside_build_dir), "-C", "Release", "--no-tests=error", "--output-on-failure",
            "-R", "^test_pyside6_gallery_python_snippet_catalog$",
        ]))
    return checks + [
        (
            "curated changelog",
            [
                python,
                "scripts/release/generate_changelog.py",
                "--from",
                context.previous_tag,
                "--to",
                "HEAD",
                "--public-notes",
                str(context.notes_path),
                "--require-curated",
                "--check",
                "--output",
                str(output_path),
            ],
        ),
    ]


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Fail fast on stable-release mistakes without compiling Qt."
    )
    parser.add_argument("--base-ref", default="origin/main")
    parser.add_argument("--pyside-build-dir", type=Path,
                        help="Also check every teaching snippet with the built release PySide6 Gallery.")
    parser.add_argument(
        "--refresh",
        action="store_true",
        help="Fetch origin and tags before checking the release branch.",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.refresh:
        print("[preflight] Refreshing origin and tags...")
        fetched = run(["git", "fetch", "--prune", "--tags", "origin"], root=ROOT)
        if fetched.returncode != 0:
            return fetched.returncode

    try:
        context = collect_release_context(ROOT, args.base_ref)
        if args.pyside_build_dir:
            cache = args.pyside_build_dir / "CMakeCache.txt"
            source = next((line.partition("=")[2] for line in cache.read_text(encoding="utf-8").splitlines()
                           if line.startswith("CMAKE_HOME_DIRECTORY:INTERNAL=")), "")
            if not source or Path(source).resolve() != ROOT:
                raise PreflightError(f"{cache} does not belong to this checkout")
    except (OSError, PreflightError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="fluentqt-release-preflight-") as temp:
        output_path = Path(temp) / "release-notes.md"
        checks = lightweight_checks(context, output_path, args.pyside_build_dir)
        for index, (label, command) in enumerate(checks, start=1):
            print(f"[preflight {index}/{len(checks)}] {label}", flush=True)
            try:
                result = run(command, root=ROOT)
            except OSError as error:
                print(f"error: cannot run {label}: {error}", file=sys.stderr)
                return 1
            if result.returncode != 0:
                print(f"error: {label} failed", file=sys.stderr)
                return result.returncode

    if not args.pyside_build_dir:
        print("Native Python snippets were not executed. Supply --pyside-build-dir to check the release build.")
    print(
        f"Release preflight passed for {context.target_tag} at "
        f"{context.head_sha[:12]} ({context.previous_tag}..HEAD)."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
