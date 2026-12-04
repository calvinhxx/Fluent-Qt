#!/usr/bin/env python3
"""Assemble and verify the immutable desktop release candidate."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
from typing import Any


ROOT = Path(__file__).resolve().parents[2]
DEFAULT_CATALOG = ROOT / ".github" / "package-matrix.json"
COMMIT_PATTERN = re.compile(r"^[0-9a-f]{40}$")
REPOSITORY_PATTERN = re.compile(r"^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$")
VERSION_PATTERN = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+$")
PACKAGE_TARGETS = {
    ("windows", "x64"): ("Windows", "x64", ".exe"),
    ("windows", "arm64"): ("Windows", "arm64", ".exe"),
    ("macos", "x64"): ("Darwin", "x86_64", ".dmg"),
    ("macos", "arm64"): ("Darwin", "arm64", ".dmg"),
    ("linux", "x64"): ("Linux", "x86_64", ".deb"),
    ("linux", "arm64"): ("Linux", "arm64", ".deb"),
}


class CandidateError(RuntimeError):
    """Raised when desktop packages violate the promotion contract."""


def load_json(path: Path) -> dict[str, Any]:
    try:
        value = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        raise CandidateError(f"cannot read valid JSON from {path}: {error}") from error
    if not isinstance(value, dict):
        raise CandidateError(f"{path} must contain a JSON object")
    return value


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def validate_identity(
    repository: str,
    commit: str,
    ci_run_id: str,
    ci_run_attempt: str,
) -> None:
    if REPOSITORY_PATTERN.fullmatch(repository) is None:
        raise CandidateError(f"invalid GitHub repository identity: {repository!r}")
    if COMMIT_PATTERN.fullmatch(commit) is None:
        raise CandidateError("commit must be a lowercase 40-character SHA")
    if not ci_run_id.isdigit() or int(ci_run_id) <= 0:
        raise CandidateError("CI run id must be a positive integer")
    if not ci_run_attempt.isdigit() or int(ci_run_attempt) <= 0:
        raise CandidateError("CI run attempt must be a positive integer")


def selected_scenarios(
    catalog: dict[str, Any], package_set: str
) -> list[dict[str, Any]]:
    if package_set not in {"smoke", "standard"}:
        raise CandidateError(f"unsupported package set: {package_set!r}")
    scenarios = catalog.get("scenarios")
    if not isinstance(scenarios, list):
        raise CandidateError("package catalog must contain a scenarios array")
    selected = [
        scenario
        for scenario in scenarios
        if isinstance(scenario, dict) and scenario.get(package_set) is True
    ]
    expected_count = 2 if package_set == "smoke" else 9
    if len(selected) != expected_count:
        raise CandidateError(
            f"{package_set} package set must contain {expected_count} scenarios, "
            f"found {len(selected)}"
        )
    if package_set == "standard":
        selected.extend(catalog["additional_debs"])
    return sorted(selected, key=lambda scenario: str(scenario.get("id", "")))


def expected_package_filename(scenario: dict[str, Any], version: str) -> str:
    try:
        system, architecture, extension = PACKAGE_TARGETS[
            (str(scenario["platform"]), str(scenario["arch"]))
        ]
    except KeyError as error:
        raise CandidateError(
            f"scenario {scenario.get('id')!r} has an unsupported platform target"
        ) from error
    suffix = str(scenario.get("asset_suffix", ""))
    suffix_text = f"-{suffix}" if suffix else ""
    return (
        f"Fluent-Qt-Gallery-{version}-{system}-{architecture}"
        f"{suffix_text}{extension}"
    )


def expected_checksum_text(records: list[dict[str, Any]]) -> str:
    return "".join(
        f"{record['sha256']}  {record['filename']}\n"
        for record in sorted(records, key=lambda item: str(item["filename"]))
    )


def expected_layout(catalog: dict[str, Any], package_set: str, version: str) -> dict[str, list[str]]:
    """Map each release artifact to the exact files its verification job produced."""
    layout = {}
    for scenario in selected_scenarios(catalog, package_set):
        gallery = expected_package_filename(scenario, version)
        files = [gallery]
        if scenario["platform"] == "linux":
            files.append(gallery.replace("Fluent-Qt-Gallery-", "Fluent-Qt-UILib-", 1))
        layout[scenario["id"]] = files
    if package_set == "standard":
        for target in catalog["rpms"]:
            layout[target["id"]] = [
                f"fluent-qt-{kind}-{version}-{target['release']}.x86_64.rpm"
                for kind in ("devel", "gallery")
            ]
        recipe = (ROOT / "packaging/arch/PKGBUILD.in").read_text(encoding="utf-8")
        release = re.search(r"^pkgrel=([1-9][0-9]*(?:\.[0-9]+)?)$", recipe, re.MULTILINE)
        if not release:
            raise CandidateError("missing numeric package release in the Arch recipe")
        layout["arch-x64"] = [
            f"{name}-{version}-{release[1]}-x86_64.pkg.tar.zst"
            for name in ("fluent-qt", "fluent-qt-gallery")
        ]
    filenames = [name for names in layout.values() for name in names]
    if len(filenames) != len(set(filenames)):
        raise CandidateError("package scenarios must use distinct release filenames")
    return layout


def assemble_candidate(
    *,
    input_dir: Path,
    output_dir: Path,
    catalog_path: Path,
    version: str,
    package_set: str,
    repository: str,
    commit: str,
    ci_run_id: str,
    ci_run_attempt: str,
) -> dict[str, Any]:
    if VERSION_PATTERN.fullmatch(version) is None:
        raise CandidateError(f"invalid release version: {version!r}")
    validate_identity(repository, commit, ci_run_id, ci_run_attempt)
    if not input_dir.is_dir():
        raise CandidateError(f"input artifact directory does not exist: {input_dir}")
    if output_dir.exists():
        raise CandidateError(f"output candidate directory already exists: {output_dir}")

    layout = expected_layout(load_json(catalog_path), package_set, version)
    expected_artifacts = {
        f"fluentqt-desktop-package-{scenario_id}": scenario_id for scenario_id in layout
    }
    actual_entries = sorted(input_dir.iterdir(), key=lambda path: path.name)
    root_files = [path.name for path in actual_entries if not path.is_dir() or path.is_symlink()]
    if root_files:
        raise CandidateError(
            "desktop artifact root must contain directories only: "
            + ", ".join(root_files)
        )
    actual_artifacts = {path.name: path for path in actual_entries}
    missing = sorted(set(expected_artifacts) - set(actual_artifacts))
    extra = sorted(set(actual_artifacts) - set(expected_artifacts))
    if missing or extra:
        details = []
        if missing:
            details.append("missing: " + ", ".join(missing))
        if extra:
            details.append("unexpected: " + ", ".join(extra))
        raise CandidateError("desktop artifact set mismatch (" + "; ".join(details) + ")")

    output_dir.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output_dir.parent) as temporary:
        staging = Path(temporary) / output_dir.name
        dist = staging / "dist"
        dist.mkdir(parents=True)
        records: list[dict[str, Any]] = []
        for artifact_name, scenario_id in sorted(expected_artifacts.items()):
            artifact_dir = actual_artifacts[artifact_name]
            files = sorted(artifact_dir.iterdir())
            if ([path.name for path in files] != sorted(layout[scenario_id])
                    or any(not path.is_file() or path.is_symlink() for path in files)):
                raise CandidateError(
                    f"artifact {artifact_name} must contain only "
                    f"{layout[scenario_id]}, found {[path.name for path in files]}"
                )
            for file in files:
                destination = dist / file.name
                shutil.copy2(file, destination)
                records.append({
                    "scenario_id": scenario_id,
                    "filename": file.name,
                    "sha256": sha256_file(destination),
                    "size": destination.stat().st_size,
                })

        manifest = {
            "schema_version": 1,
            "version": version,
            "package_set": package_set,
            "source": {
                "repository": repository,
                "commit": commit,
                "ci_run_id": int(ci_run_id),
                "ci_run_attempt": int(ci_run_attempt),
            },
            "packages": records,
        }
        (staging / "desktop-release-manifest.json").write_text(
            json.dumps(manifest, indent=2, sort_keys=True) + "\n",
            encoding="utf-8",
        )
        (staging / "DESKTOP_SHA256SUMS.txt").write_text(
            expected_checksum_text(records), encoding="utf-8"
        )
        staging.replace(output_dir)
    return manifest


def verify_candidate(
    *,
    candidate_dir: Path,
    catalog_path: Path,
    version: str,
    package_set: str,
    repository: str,
    commit: str,
    ci_run_id: str,
    ci_run_attempt: str,
) -> dict[str, Any]:
    validate_identity(repository, commit, ci_run_id, ci_run_attempt)
    manifest_path = candidate_dir / "desktop-release-manifest.json"
    manifest = load_json(manifest_path)
    expected_source = {
        "repository": repository,
        "commit": commit,
        "ci_run_id": int(ci_run_id),
        "ci_run_attempt": int(ci_run_attempt),
    }
    if manifest.get("schema_version") != 1:
        raise CandidateError("desktop candidate schema_version must be 1")
    if manifest.get("version") != version:
        raise CandidateError("desktop candidate version does not match the release")
    if manifest.get("package_set") != package_set:
        raise CandidateError("desktop candidate package set does not match the release")
    if manifest.get("source") != expected_source:
        raise CandidateError("desktop candidate source identity does not match the run")

    layout = expected_layout(load_json(catalog_path), package_set, version)
    owners = {name: scenario_id for scenario_id, names in layout.items() for name in names}
    packages = manifest.get("packages")
    if not isinstance(packages, list):
        raise CandidateError("desktop candidate packages must be an array")
    records = {
        str(record.get("filename")): record
        for record in packages
        if isinstance(record, dict)
    }
    if set(records) != set(owners) or len(records) != len(packages):
        raise CandidateError("desktop candidate manifest has an unexpected package set")

    dist = candidate_dir / "dist"
    if not dist.is_dir():
        raise CandidateError("desktop candidate has no dist directory")
    actual_files = sorted(dist.iterdir())
    if ([path.name for path in actual_files] != sorted(owners)
            or any(not path.is_file() or path.is_symlink() for path in actual_files)):
        raise CandidateError("desktop candidate dist file set does not match the catalog")
    for filename, scenario_id in owners.items():
        record = records[filename]
        package = dist / filename
        if record.get("scenario_id") != scenario_id:
            raise CandidateError(f"desktop candidate scenario mismatch for {filename}")
        if record.get("size") != package.stat().st_size:
            raise CandidateError(f"desktop candidate size mismatch for {filename}")
        if record.get("sha256") != sha256_file(package):
            raise CandidateError(f"desktop candidate checksum mismatch for {filename}")

    checksum_path = candidate_dir / "DESKTOP_SHA256SUMS.txt"
    try:
        checksum_text = checksum_path.read_text(encoding="utf-8")
    except OSError as error:
        raise CandidateError(f"cannot read {checksum_path}: {error}") from error
    if checksum_text != expected_checksum_text(packages):
        raise CandidateError("DESKTOP_SHA256SUMS.txt does not match the manifest")
    return manifest


def add_identity_arguments(parser: argparse.ArgumentParser) -> None:
    parser.add_argument("--version", required=True)
    parser.add_argument("--package-set", choices=("smoke", "standard"), required=True)
    parser.add_argument("--repository", default=os.environ.get("GITHUB_REPOSITORY", ""))
    parser.add_argument("--commit", default=os.environ.get("GITHUB_SHA", ""))
    parser.add_argument("--ci-run-id", default=os.environ.get("GITHUB_RUN_ID", ""))
    parser.add_argument(
        "--ci-run-attempt", default=os.environ.get("GITHUB_RUN_ATTEMPT", "")
    )
    parser.add_argument("--catalog", type=Path, default=DEFAULT_CATALOG)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    subparsers = parser.add_subparsers(dest="command", required=True)
    assemble = subparsers.add_parser("assemble")
    assemble.add_argument("--input", type=Path, required=True)
    assemble.add_argument("--output", type=Path, required=True)
    add_identity_arguments(assemble)
    verify = subparsers.add_parser("verify")
    verify.add_argument("--candidate", type=Path, required=True)
    add_identity_arguments(verify)
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    try:
        if args.command == "assemble":
            assemble_candidate(
                input_dir=args.input,
                output_dir=args.output,
                catalog_path=args.catalog,
                version=args.version,
                package_set=args.package_set,
                repository=args.repository,
                commit=args.commit,
                ci_run_id=args.ci_run_id,
                ci_run_attempt=args.ci_run_attempt,
            )
        else:
            verify_candidate(
                candidate_dir=args.candidate,
                catalog_path=args.catalog,
                version=args.version,
                package_set=args.package_set,
                repository=args.repository,
                commit=args.commit,
                ci_run_id=args.ci_run_id,
                ci_run_attempt=args.ci_run_attempt,
            )
    except (CandidateError, OSError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    print(f"Desktop release candidate {args.command} validation passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
