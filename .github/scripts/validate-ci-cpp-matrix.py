#!/usr/bin/env python3

"""Validate the catalog that drives the reusable C++ CI workflow."""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path
from typing import Any


ROOT = Path(__file__).resolve().parents[2]
DEFAULT_CATALOG = ROOT / ".github" / "ci-cpp-matrix.json"

EXPECTED_IDS = {
    "fast": {
        "linux-x64-qt62-fast",
        "win-x64-qt62-fast",
        "mac-arm64-qt62-build",
    },
    "full": {
        "linux-x64-qt62-full",
        "linux-x64-qt62-contract-sanitizers",
        "linux-arm64-qt62-full",
        "linux-x64-qt515-full",
        "mac-arm64-qt62-full",
        "mac-x64-qt62-gallery",
        "win-x64-qt62-platform",
        "win-x64-qt515-api",
        "win-arm64-qt693-native",
        "win-arm64-qt693-cross",
    },
}

EXPECTED_FIRST_WINDOW_TRIAL_IDS = {
    "fast": {
        "linux-x64-qt62-fast",
        "win-x64-qt62-fast",
        "mac-arm64-qt62-build",
    },
    "full": {
        "linux-x64-qt62-full",
        "linux-arm64-qt62-full",
        "linux-x64-qt515-full",
        "mac-arm64-qt62-full",
        "win-x64-qt62-platform",
    },
}

REQUIRED_FIELDS = {
    "mode",
    "id",
    "name",
    "os",
    "preset",
    "qt_version",
    "qt_source",
    "qt_arch",
    "qt_archives",
    "host_qt_arch",
    "vcpkg_triplet",
    "build",
    "test",
    "build_targets",
    "build_parallel",
    "compiler_cache",
    "compiler_cache_max_size",
    "test_labels",
    "exclude_labels",
    "ctest_timeout",
    "ctest_parallel",
    "timeout_minutes",
    "configure_args",
    "first_window_trial",
    "windows_arm64_cross",
}

REQUIRED_EXECUTION_LANES = {
    "ci_fast": {
        "id": "linux-x64-qt62-fast",
        "mode": "fast",
        "build_target": "fluent_qt_ci_fast_tests",
        "additional_build_targets": ("FluentQtChartTools", "FluentQtQmlBridge"),
        "configure_options": ("-DFLUENT_QT_BUILD_QML_BRIDGE=ON",),
        "test_labels": "^ci_fast$",
        "exclude_labels": "^(manual_visual|local_desktop)$",
    },
    "ci_full": {
        "id": "linux-x64-qt62-full",
        "mode": "full",
        "build_target": "fluent_qt_ci_full_tests",
        "configure_options": ("-DFLUENT_QT_BUILD_QML_BRIDGE=ON",),
        "test_labels": "^ci_full$",
        "exclude_labels": "^(manual_visual|local_desktop)$",
    },
    "contract": {
        "id": "linux-x64-qt62-contract-sanitizers",
        "mode": "full",
        "build_target": "fluent_qt_contract_tests",
        "configure_options": ("-DFLUENT_QT_BUILD_QML_BRIDGE=ON",),
        "test_labels": "^contract$",
        "exclude_labels": "^(known_contract_gap|manual_visual|local_desktop)$",
    },
}


# Sum of the owner lanes' local ccache limits, in ccache's decimal megabytes.
# The repository shares one 10 GiB Actions cache with Qt, Python, vcpkg and
# WebAssembly caches, whose current entries held about 7.5 GiB in November 2026.
COMPILER_CACHE_BUDGET_MB = 2048
COMPILER_CACHE_SIZE = re.compile(r"[1-9][0-9]*M")
# Fields that must match for a lane to reuse another lane's compiler output.
COMPILER_CACHE_SHARED_FIELDS = ("os", "preset", "qt_version", "qt_source", "qt_arch")


def compiler_cache_errors(scenarios: list[Any]) -> list[str]:
    """Keep ccache snapshots main-owned, Unix-only and inside the cache budget."""
    errors: list[str] = []
    by_id = {
        scenario["id"]: scenario
        for scenario in scenarios
        if isinstance(scenario, dict) and isinstance(scenario.get("id"), str)
    }
    budget = 0
    for scenario_id, scenario in by_id.items():
        context = f"{scenario_id}.compiler_cache"
        owner_id = scenario.get("compiler_cache")
        size = scenario.get("compiler_cache_max_size")
        if not isinstance(owner_id, str) or not isinstance(size, str):
            errors.append(f"{context} and its max size must be strings")
            continue
        if not owner_id:
            if size:
                errors.append(f"{context}_max_size requires an enabled compiler cache")
            continue
        if str(scenario.get("os", "")).startswith("windows"):
            errors.append(
                f"{context} must stay empty on Windows; MSBuild has no compiler launcher"
            )
        if not COMPILER_CACHE_SIZE.fullmatch(size):
            errors.append(f"{context}_max_size must be a whole number of megabytes, such as 384M")
        owner = by_id.get(owner_id)
        if owner is None or owner.get("compiler_cache") != owner_id:
            errors.append(f"{context} must name a lane that owns that cache")
            continue
        if owner.get("mode") != "full":
            errors.append(
                f"{context} must be owned by a full lane; only full runs save from main"
            )
        if owner_id == scenario_id:
            if COMPILER_CACHE_SIZE.fullmatch(size):
                budget += int(size[:-1])
            continue
        for field in COMPILER_CACHE_SHARED_FIELDS:
            if scenario.get(field) != owner.get(field):
                errors.append(f"{context} must share {field} with {owner_id}")
        if size != owner.get("compiler_cache_max_size"):
            errors.append(f"{context}_max_size must match {owner_id}")
    if budget > COMPILER_CACHE_BUDGET_MB:
        errors.append(
            f"compiler cache owners use {budget}M; the repository budget is "
            f"{COMPILER_CACHE_BUDGET_MB}M"
        )
    return errors


def ctest_parallel_errors(context: str, scenario: dict[str, Any]) -> list[str]:
    """Keep parallel CTest on lanes with proven isolation and pinned capacity."""
    value = scenario.get("ctest_parallel")
    if not isinstance(value, int) or isinstance(value, bool) or value <= 1:
        return []
    errors: list[str] = []
    os_name = scenario.get("os")
    if isinstance(os_name, str) and os_name.startswith("windows"):
        errors.append(
            f"{context}.ctest_parallel must stay 1 on Windows until its test "
            "isolation is proven"
        )
    if (scenario.get("qt_qpa_platform") or "offscreen") not in ("offscreen", "minimal"):
        errors.append(
            f"{context}.ctest_parallel must stay 1 on a native QPA platform"
        )
    pinned = scenario.get("build_parallel")
    if not isinstance(pinned, str) or not pinned.isdigit():
        errors.append(
            f"{context}.ctest_parallel requires a pinned build_parallel runner capacity"
        )
    elif value > int(pinned):
        errors.append(
            f"{context}.ctest_parallel must not exceed build_parallel {pinned}"
        )
    return errors


def validate_catalog(data: Any) -> list[str]:
    errors: list[str] = []
    if not isinstance(data, dict):
        return ["catalog root must be an object"]
    if data.get("schema_version") != 1:
        errors.append("schema_version must be 1")

    scenarios = data.get("scenarios")
    if not isinstance(scenarios, list):
        errors.append("scenarios must be an array")
        return errors

    ids_by_mode = {mode: set() for mode in EXPECTED_IDS}
    trial_ids_by_mode = {mode: set() for mode in EXPECTED_IDS}
    all_ids: set[str] = set()
    scenarios_by_id: dict[str, dict[str, Any]] = {}
    for index, scenario in enumerate(scenarios):
        context = f"scenarios[{index}]"
        if not isinstance(scenario, dict):
            errors.append(f"{context} must be an object")
            continue

        missing = sorted(REQUIRED_FIELDS - scenario.keys())
        if missing:
            errors.append(f"{context} is missing fields: {', '.join(missing)}")

        scenario_id = scenario.get("id")
        mode = scenario.get("mode")
        if not isinstance(scenario_id, str) or not scenario_id:
            errors.append(f"{context}.id must be a non-empty string")
        elif scenario_id in all_ids:
            errors.append(f"duplicate scenario id: {scenario_id}")
        else:
            all_ids.add(scenario_id)
            scenarios_by_id[scenario_id] = scenario
            if mode in ids_by_mode:
                ids_by_mode[mode].add(scenario_id)

        if mode not in EXPECTED_IDS:
            errors.append(f"{context}.mode must be fast or full")
        if scenario.get("qt_source") not in {"apt", "aqt"}:
            errors.append(f"{context}.qt_source must be apt or aqt")
        zoom_args = scenario.get("configure_args", "")
        if not isinstance(zoom_args, str) or "-DFLUENT_QT_REQUIRE_INTERFACE_ZOOM=ON" not in zoom_args.split():
            errors.append(f"{context}.configure_args must require live Gallery zoom")
        archives = scenario.get("qt_archives")
        if isinstance(archives, str) and archives and "qtsvg" not in archives.split():
            errors.append(f"{context}.qt_archives must include qtsvg for Gallery")
        for field in (
            "build",
            "test",
            "first_window_trial",
            "windows_arm64_cross",
        ):
            if not isinstance(scenario.get(field), bool):
                errors.append(f"{context}.{field} must be a boolean")
        if (
            mode in trial_ids_by_mode
            and isinstance(scenario_id, str)
            and scenario.get("first_window_trial") is True
        ):
            trial_ids_by_mode[mode].add(scenario_id)
        for field in ("ctest_timeout", "ctest_parallel", "timeout_minutes"):
            value = scenario.get(field)
            if not isinstance(value, int) or isinstance(value, bool) or value <= 0:
                errors.append(f"{context}.{field} must be a positive integer")
        errors.extend(ctest_parallel_errors(context, scenario))

        targets = scenario.get("build_targets", "")
        if (scenario.get("test_labels") == "^ci_full$"
                and isinstance(targets, str)
                and "fluent_qt_all_tests" in targets.split()):
            errors.append(
                f"{context} ci_full selection must not build the exhaustive local test set"
            )

    errors.extend(compiler_cache_errors(scenarios))

    for mode, expected_ids in EXPECTED_IDS.items():
        actual_ids = ids_by_mode[mode]
        missing = sorted(expected_ids - actual_ids)
        unexpected = sorted(actual_ids - expected_ids)
        if missing:
            errors.append(f"{mode} matrix is missing: {', '.join(missing)}")
        if unexpected:
            errors.append(f"{mode} matrix has unexpected ids: {', '.join(unexpected)}")

        actual_trial_ids = trial_ids_by_mode[mode]
        expected_trial_ids = EXPECTED_FIRST_WINDOW_TRIAL_IDS[mode]
        missing_trials = sorted(expected_trial_ids - actual_trial_ids)
        unexpected_trials = sorted(actual_trial_ids - expected_trial_ids)
        if missing_trials:
            errors.append(
                f"{mode} first-window trials are missing: {', '.join(missing_trials)}"
            )
        if unexpected_trials:
            errors.append(
                f"{mode} first-window trials have unexpected ids: "
                f"{', '.join(unexpected_trials)}"
            )

    for sdk_id, required in (
        ("mac-arm64-qt62-build", ("FluentQt", "FluentQtChartTools", "FluentQtSpatial", "FluentQtQmlBridge")),
        ("mac-arm64-qt62-full", ("fluent_qt_ci_full_tests", "FluentQtQmlBridge")),
    ):
        sdk = scenarios_by_id.get(sdk_id)
        if sdk is None:
            continue
        if sdk.get("verify_relocatable_sdk") is not True:
            errors.append(f"{sdk_id} must verify the relocatable SDK")
        targets = str(sdk.get("build_targets", "")).split()
        for target in required:
            if target not in targets:
                errors.append(f"macOS SDK installation lane must build target {target}")
        if "-DFLUENT_QT_BUILD_QML_BRIDGE=ON" not in str(sdk.get("configure_args", "")).split():
            errors.append("macOS SDK installation lane must enable QmlBridge")

    win_fast = scenarios_by_id.get("win-x64-qt62-fast")
    if win_fast is not None:
        win_fast_targets = str(win_fast.get("build_targets", "")).split()
        if "FluentQtChartTools" not in win_fast_targets:
            errors.append(
                "win-x64-qt62-fast must build target FluentQtChartTools for SDK installation"
            )

    for lane, contract in REQUIRED_EXECUTION_LANES.items():
        scenario_id = contract["id"]
        scenario = scenarios_by_id.get(scenario_id)
        if scenario is None:
            continue
        context = f"{lane} execution lane {scenario_id}"
        if scenario.get("mode") != contract["mode"]:
            errors.append(f"{context} must use mode={contract['mode']}")
        if scenario.get("build") is not True:
            errors.append(f"{context} must build")
        if scenario.get("test") is not True:
            errors.append(f"{context} must test")
        targets = scenario.get("build_targets")
        if (
            not isinstance(targets, str)
            or contract["build_target"] not in targets.split()
        ):
            errors.append(
                f"{context} must build target {contract['build_target']}"
            )
        for target in contract.get("additional_build_targets", ()):
            if not isinstance(targets, str) or target not in targets.split():
                errors.append(f"{context} must build target {target} for SDK installation")
        if scenario.get("test_labels") != contract["test_labels"]:
            errors.append(
                f"{context} must select labels {contract['test_labels']}"
            )
        if scenario.get("exclude_labels") != contract["exclude_labels"]:
            errors.append(
                f"{context} must exclude labels {contract['exclude_labels']}"
            )
        options = scenario.get("configure_args", "")
        for option in contract.get("configure_options", ()):
            if not isinstance(options, str) or option not in options.split():
                errors.append(f"{context} must configure {option}")

    return errors


def main() -> int:
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_CATALOG
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        print(f"error: unable to read {path}: {error}", file=sys.stderr)
        return 1

    errors = validate_catalog(data)
    if errors:
        for error in errors:
            print(f"error: {error}", file=sys.stderr)
        return 1

    print(
        f"Validated {len(EXPECTED_IDS['fast'])} fast and "
        f"{len(EXPECTED_IDS['full'])} full C++ CI scenarios in {path}."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
