#!/usr/bin/env python3

"""Classify pull-request or push paths and select fail-closed native test coverage."""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from dataclasses import dataclass, replace
from pathlib import Path


DOCUMENTATION_PREFIXES = (
    "docs/",
    "site/",
    ".agents/skills/",
    ".github/ISSUE_TEMPLATE/",
    "tools/ai/",
    "tools/docs/",
    "tools/site/",
)

DOCUMENTATION_ROOT_FILES = {
    "llms.txt",
}

DESIGNER_CATALOG = "docs/ai/generated/fluentqt-ai-catalog.json"
STARTER_MANIFEST = "tools/onboarding/starters/manifest.json"
PACKAGE_RECIPE_PREFIXES = ("ports/fluent-qt/", "packaging/conan/")

NON_DOCUMENTATION_PATHS = {
    DESIGNER_CATALOG,
    "docs/development/component-api-policy.json",
    "docs/development/technical-debt-roadmap.md",
    "docs/development/visual-evidence-inventory.json",
    "site/api/catalog.json",
}

STUDIO_PREFIXES = ("site/studio/", "tools/site/studio-check/")
STUDIO_FILES = {
    "site/preview-share.mjs", "site/preview-share.css",
    "site/field-condition.mjs", "tools/site/generate_studio_metadata.py",
    "tools/site/test_studio.mjs", "tools/site/test_studio_browser.py",
}


def is_studio_path(path: str) -> bool:
    return path in STUDIO_FILES or path.startswith(STUDIO_PREFIXES)


PYSIDE_PREFIXES = (
    "app/",
    "bindings/",
    "cmake/",
    "examples/qml_bridge/",
    "include/",
    "plugin/",
    "src/",
    "third_party/",
    "tools/designer/",
    "tools/gallery/artwork/",
    "uilib/",
)

PYSIDE_ROOT_FILES = {
    "CMakeLists.txt",
    "CMakePresets.json",
    "resources.qrc",
    "vcpkg.json",
}

PYSIDE_CI_FILES = {
    ".github/scripts/install-linux-dependencies.sh",
    ".github/scripts/setup-shiboken-clang.py",
    ".github/scripts/smoke-pyside-wheel-interpreters.py",
    ".github/scripts/test_smoke_pyside_wheel_interpreters.py",
    ".github/scripts/test_validate_pyside_wheel_matrix.py",
    ".github/scripts/validate-pyside-wheel-matrix.py",
    ".github/workflows/ci.yml",
    ".github/workflows/ci-python.yml",
}

PYSIDE_ONBOARDING_FILES = {
    "tools/onboarding/blocks/manifest.json",
    "tools/onboarding/create-report.schema.json",
    "tools/onboarding/first-window-report.schema.json",
    "tools/onboarding/fluentqt",
    "tools/onboarding/fluentqt_blocks.py",
    "tools/onboarding/fluentqt_create.py",
    "tools/onboarding/fluentqt_trial.py",
    STARTER_MANIFEST,
    "tools/onboarding/test_fluentqt_blocks.py",
    "tools/onboarding/test_fluentqt_create.py",
    "tools/onboarding/test_fluentqt_trial.py",
}

PYSIDE_ONBOARDING_PREFIXES = (
    "tools/onboarding/starters/pyside6-",
)

WASM_PREFIXES = (
    "app/",
    "cmake/",
    "examples/hello_world/",
    "examples/plugin_extension/",
    "examples/qml_bridge/",
    "include/",
    "platforms/webassembly/",
    "plugin/",
    "res/",
    "src/",
    "support/logging/",
    "third_party/",
    "uilib/",
)

WASM_ROOT_FILES = {
    "CMakeLists.txt",
    "CMakePresets.json",
    "resources.qrc",
}

WASM_CI_FILES = {
    ".github/scripts/ci_action_policy.py",
    ".github/scripts/classify_ci_changes.py",
    ".github/scripts/run-wasm-browser-smoke.py",
    ".github/scripts/run-wasm-plugin-smoke.py",
    ".github/scripts/run-wasm-qml-bridge-smoke.py",
    ".github/scripts/run-wasm-qmlplus-smoke.py",
    ".github/scripts/run-wasm-spatial-smoke.py",
    ".github/scripts/test_wasm_browser_smoke.py",
    ".github/scripts/test_wasm_build_cache.py",
    ".github/scripts/test_wasm_spatial_smoke.py",
    ".github/scripts/wasm_build_cache.py",
    ".github/scripts/wasm_command_palette.py",
    ".github/scripts/wasm_drawer_lifecycle.py",
    ".github/scripts/wasm_command_submenus.py",
    ".github/scripts/wasm_form.py",
    ".github/scripts/wasm_gallery_ready.py",
    ".github/scripts/wasm_chart_workbench.py",
    ".github/scripts/wasm_data_grid.py",
    ".github/scripts/wasm_diagnostics.py",
    ".github/scripts/wasm_component_playground.py",
    "tools/site/test_component_playground_browser.py",
    "tools/site/playground_interaction_audit.py",
    "tools/site/playground_scroll_audit.py",
    "tools/site/test_input_playgrounds_browser.py",
    "tools/site/generate_playgrounds.py",
    ".github/scripts/wasm_auto_suggest.py",
    ".github/scripts/wasm_tree_select.py",
    ".github/scripts/wasm_tag_input.py",
    ".github/scripts/wasm_list_detail.py",
    ".github/scripts/wasm_plugin_contract.py",
    ".github/scripts/stage-wasm-pages.py",
    ".github/scripts/test_classify_ci_changes.py",
    ".github/scripts/validate-ci-workflow-boundaries.py",
    ".github/workflows/ci.yml",
    ".github/workflows/ci-wasm.yml",
    ".github/workflows/pages.yml",
    # These mixed UI/runtime hosts own iframe lifecycle and messages to WASM.
    "site/site.js",
    "site/spatial-showcase.js",
    "site/api/component.js",
    "site/api/component.css",
    "site/api/playground.js",
    "tools/site/component-preview.template.html",
    "tools/site/component.template.html",
    "tools/site/component_docs.py",
}

# These paths build only the opt-in browser adapter, even when they live under
# the shared CMake or private compatibility trees. Keep one routing inventory.
WASM_ONLY_FILES = {
    "cmake/FluentQtWasmAccessibility.cmake",
}
WASM_ONLY_PREFIXES = (
    "cmake/wasm-accessibility/",
    "src/compatibility/private/wasm/",
    "tools/wasm/",
)

# These paths build only the opt-in desktop WebBridge plugin, whose native
# tests live in .github/workflows/webbridge.yml rather than ci-cpp/python/wasm.
WEBBRIDGE_ONLY_FILES = {
    ".github/scripts/check-webbridge-symbols.py",
    ".github/workflows/webbridge.yml",
    "cmake/FluentQtWebBridge.cmake",
    "include/FluentQt/WebBridge.h",
}
WEBBRIDGE_ONLY_PREFIXES = (
    "plugin/WebBridge/",
    "ports/fluentqt-webview/",
    "src/compatibility/private/web/",
    "src/components/webbridge/",
    "tests/components/webbridge/",
    "third_party/webview/",
)

GITHUB_PULL_FILES_LIMIT = 3000

GIT_COMMIT_PATTERN = re.compile(r"[0-9a-f]{40}")

CPP_COMPONENT_TEST_GROUPS = frozenset(
    {
        "basicinput",
        "charttools",
        "charts",
        "collections",
        "date_time",
        "dialogs_flyouts",
        "layout",
        "menus_toolbars",
        "navigation",
        "particles",
        "qmlbridge",
        "scrolling",
        "spatial",
        "status_info",
        "textfields",
        "windowing",
    }
)
# Component categories whose native tests run in an independent opt-in
# workflow rather than ci-cpp.yml (where FLUENT_QT_BUILD_WEB_BRIDGE is OFF).
INDEPENDENT_CPP_COMPONENT_GROUPS = frozenset({"webbridge"})
CPP_TEST_GROUPS = CPP_COMPONENT_TEST_GROUPS | {"gallery"}

CPP_COMPONENT_PATH_PREFIXES = (
    "src/components/",
    "tests/components/",
)

CPP_TEST_IRRELEVANT_PREFIXES = (
    *PACKAGE_RECIPE_PREFIXES,
    ".agents/",
    ".github/ISSUE_TEMPLATE/",
    "bindings/",
    "docs/",
    "examples/",
    "platforms/",
    "site/",
    "tools/",
)

CPP_TEST_IRRELEVANT_ROOT_FILES = {
    "LICENSE",
    "llms.txt",
}

@dataclass(frozen=True)
class ChangeClassification:
    should_build: bool
    should_build_pyside: bool
    should_build_wasm: bool


@dataclass(frozen=True)
class CppTestSelection:
    """A workflow-safe C++ test selection derived only from static allowlists."""

    scope: str
    groups: tuple[str, ...] = ()

    @property
    def label_regex(self) -> str:
        if self.scope == "none":
            return ""
        if self.scope == "all":
            return "^qt$"
        return "^(" + "|".join(self.groups) + ")$"

    @property
    def targets(self) -> tuple[str, ...]:
        if self.scope == "none":
            return ()
        if self.scope == "all":
            return ("fluent_qt_all_tests",)
        return tuple(f"fluent_qt_{group}_tests" for group in self.groups)

    def output_values(self) -> tuple[str, str, str]:
        """Return values only after matching an exact static-output contract."""
        if self.scope not in {"none", "selected", "all"}:
            raise ValueError("Unknown C++ test scope")
        if self.scope != "selected" and self.groups:
            raise ValueError("Only selected C++ test scope may name groups")
        if self.scope == "selected" and (
            not self.groups
            or list(self.groups) != sorted(set(self.groups))
            or any(group not in CPP_TEST_GROUPS for group in self.groups)
        ):
            raise ValueError("Selected C++ test groups are not allowlisted")

        return self.scope, self.label_regex, " ".join(self.targets)


def is_documentation_path(path: str) -> bool:
    """Return whether a path is covered by the documentation-only gate."""
    if path in NON_DOCUMENTATION_PATHS or path in WASM_CI_FILES or is_studio_path(path):
        return False
    return (
        path.endswith(".md")
        or path == "LICENSE"
        or path.startswith("LICENSE.")
        or path in DOCUMENTATION_ROOT_FILES
        or path.startswith(DOCUMENTATION_PREFIXES)
    )


def is_wasm_only_path(path: str) -> bool:
    """Return whether a path belongs exclusively to the browser adapter build."""
    return path in WASM_ONLY_FILES or path.startswith(WASM_ONLY_PREFIXES)


def is_webbridge_only_path(path: str) -> bool:
    """Return whether a path belongs exclusively to the opt-in desktop WebBridge plugin."""
    return path in WEBBRIDGE_ONLY_FILES or path.startswith(WEBBRIDGE_ONLY_PREFIXES)


def affects_pyside(path: str) -> bool:
    """Return whether a non-documentation path can affect PySide6 artifacts."""
    if is_wasm_only_path(path) or is_webbridge_only_path(path):
        return False
    return (
        is_studio_path(path)
        or path in PYSIDE_ROOT_FILES
        or path in (DESIGNER_CATALOG, "tools/gallery/export_control_images.py")
        or path in PYSIDE_CI_FILES
        or path in PYSIDE_ONBOARDING_FILES
        or (path.startswith("tools/onboarding/blocks/") and "/pyside6/" in path)
        or path.startswith(PYSIDE_PREFIXES)
        or path.startswith(PYSIDE_ONBOARDING_PREFIXES)
        or path.endswith(".qrc")
    )


def affects_wasm(path: str) -> bool:
    """Return whether a non-documentation path can affect browser artifacts."""
    if is_webbridge_only_path(path):
        return False
    return (
        is_studio_path(path)
        or is_wasm_only_path(path)
        or path in WASM_ROOT_FILES
        or path in WASM_CI_FILES
        or path.startswith(WASM_PREFIXES)
        or path.endswith(".qrc")
    )


def _all_cpp_tests() -> CppTestSelection:
    return CppTestSelection("all")


def _cpp_tests_for_groups(groups: set[str]) -> CppTestSelection:
    """Resolve trusted component groups to static targets and a label regex."""
    unknown_groups = groups.difference(CPP_TEST_GROUPS)
    if unknown_groups:
        raise ValueError(
            "Unknown C++ component test groups: "
            + ", ".join(sorted(unknown_groups))
        )
    if not groups:
        return CppTestSelection("none")

    ordered_groups = sorted(groups)
    selection = CppTestSelection("selected", tuple(ordered_groups))
    selection.output_values()
    return selection


def _has_unsafe_path_syntax(path: str) -> bool:
    """Reject path spellings that could hide a wider-impact repository path."""
    return (
        path != path.strip()
        or path.startswith("/")
        or "\\" in path
        or any(ord(character) < 32 or ord(character) == 127 for character in path)
        or any(part in {"", ".", ".."} for part in path.split("/"))
    )


def _component_group_for_path(path: str) -> str | None:
    """Return a precise component group, or an empty marker for a broad path."""
    for prefix in CPP_COMPONENT_PATH_PREFIXES:
        if not path.startswith(prefix):
            continue
        remainder = path.removeprefix(prefix)
        group, separator, nested_path = remainder.partition("/")
        if (
            not separator
            or not nested_path
            or group not in CPP_COMPONENT_TEST_GROUPS
        ):
            return ""
        return group
    return None


def select_cpp_tests(paths: list[str]) -> CppTestSelection:
    """Select component tests, failing closed for any broad-impact path."""
    normalized = [path for path in paths if path]
    if not normalized:
        raise ValueError("No changed files were provided")

    groups: set[str] = set()
    for path in normalized:
        if not isinstance(path, str) or _has_unsafe_path_syntax(path):
            return _all_cpp_tests()
        if is_documentation_path(path) or is_wasm_only_path(path) or is_webbridge_only_path(path):
            continue
        if path.startswith(("app/", "tests/gallery/")):
            groups.add("gallery")
            continue
        if path in CPP_TEST_IRRELEVANT_ROOT_FILES or path.startswith(
            CPP_TEST_IRRELEVANT_PREFIXES
        ):
            continue

        group = _component_group_for_path(path)
        if group is None or not group:
            return _all_cpp_tests()
        groups.add(group)

    return _cpp_tests_for_groups(groups)


def classify_changes(paths: list[str]) -> ChangeClassification:
    """Classify a non-empty list of repository-relative changed paths."""
    normalized = [path.strip() for path in paths if path.strip()]
    if not normalized:
        raise ValueError("No changed files were provided")

    build_paths = [
        path for path in normalized
        if not is_documentation_path(path) and not path.startswith(PACKAGE_RECIPE_PREFIXES)
    ]
    return ChangeClassification(
        should_build=bool(build_paths),
        should_build_pyside=any(affects_pyside(path) for path in build_paths),
        should_build_wasm=any(affects_wasm(path) for path in build_paths),
    )


def github_changed_paths(
    value: object, expected_count: int
) -> tuple[str, ...] | None:
    """Validate slurped PR-file pages and return None when API data is incomplete."""
    if (
        not isinstance(expected_count, int)
        or isinstance(expected_count, bool)
        or expected_count < 1
    ):
        raise ValueError("Expected pull-request changed_files must be positive")
    if not isinstance(value, list) or not all(
        isinstance(page, list) for page in value
    ):
        raise ValueError("GitHub pull-request files must be a list of pages")

    current_paths: list[str] = []
    previous_paths: list[str] = []
    for page in value:
        for item in page:
            if not isinstance(item, dict):
                raise ValueError("GitHub pull-request file entries must be objects")
            filename = item.get("filename")
            if not isinstance(filename, str) or not filename:
                raise ValueError("GitHub pull-request file entry has no filename")
            current_paths.append(filename)
            previous = item.get("previous_filename")
            if previous is not None:
                if not isinstance(previous, str) or not previous:
                    raise ValueError(
                        "GitHub pull-request previous_filename must be non-empty"
                    )
                previous_paths.append(previous)

    api_is_incomplete = (
        expected_count > GITHUB_PULL_FILES_LIMIT
        or len(current_paths) != expected_count
        or len(set(current_paths)) != len(current_paths)
    )
    if api_is_incomplete:
        return None
    return tuple([*current_paths, *previous_paths])


def classify_github_file_pages(
    value: object, expected_count: int
) -> ChangeClassification:
    """Classify slurped PR-file pages, failing closed on API truncation."""
    paths = github_changed_paths(value, expected_count)
    if paths is None:
        return ChangeClassification(True, True, True)
    return classify_changes(list(paths))


def select_cpp_tests_from_github_file_pages(
    value: object, expected_count: int
) -> CppTestSelection:
    """Select tests from PR-file pages, using all tests if the API is incomplete."""
    paths = github_changed_paths(value, expected_count)
    if paths is None:
        return _all_cpp_tests()
    return select_cpp_tests(list(paths))


def push_changed_paths(
    event: object, cwd: Path | None = None
) -> tuple[str, ...] | None:
    """Return paths changed since the previous branch tip, or None if unknown."""
    if not isinstance(event, dict):
        return None
    before = event.get("before")
    after = event.get("after")
    if not all(
        isinstance(revision, str) and GIT_COMMIT_PATTERN.fullmatch(revision)
        for revision in (before, after)
    ) or set(before) == {"0"}:
        return None

    def git(*arguments: str) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            ["git", *arguments],
            cwd=cwd,
            capture_output=True,
            text=True,
            check=False,
        )

    for revision in (before, after):
        if (
            git("cat-file", "-e", f"{revision}^{{commit}}").returncode != 0
            and git("fetch", "--no-tags", "--depth=1", "origin", revision).returncode
            != 0
        ):
            return None
    diff = git("diff", "--name-only", "--no-renames", "-z", before, after)
    if diff.returncode != 0:
        return None
    # An identical tree proves nothing about the previous run, so keep full CI.
    return tuple(path for path in diff.stdout.split("\0") if path) or None


def only_starter_tag_changed(before: str, after: str, cwd: Path | None) -> bool:
    """Only narrow coverage when both committed manifests prove a release-tag-only edit."""
    manifests = []
    tags = []
    for revision in (before, after):
        blob = subprocess.run(["git", "show", f"{revision}:{STARTER_MANIFEST}"],
                              cwd=cwd, capture_output=True)
        if blob.returncode:
            return False
        try:
            data = json.loads(blob.stdout)
        except (UnicodeDecodeError, ValueError):
            return False
        if not isinstance(data, dict) or not isinstance(data.get("templates"), dict):
            return False
        tag = data.pop("cpp_ci_tag", None)
        if not isinstance(tag, str) or not re.fullmatch(r"v\d+\.\d+\.\d+", tag):
            return False
        tags.append(tag)
        manifests.append(json.dumps(data, sort_keys=True))
    return tags[0] != tags[1] and manifests[0] == manifests[1]


def classify_push_event(
    event: object, cwd: Path | None = None
) -> tuple[ChangeClassification, CppTestSelection] | None:
    """Classify a push that cannot become release evidence.

    Pages publishes the website and Web Gallery from the same run, so a
    classified push always keeps the WebAssembly validation lane. Its module
    can reuse an exact-input build while rerunning the checks. None means the previous
    tip could not be compared and the complete matrix must run.
    """
    paths = push_changed_paths(event, cwd)
    if paths is None:
        return None
    if STARTER_MANIFEST in paths and only_starter_tag_changed(event["before"], event["after"], cwd):
        paths = tuple(path for path in paths if path != STARTER_MANIFEST)
        if not paths:
            return ChangeClassification(False, False, True), CppTestSelection("none")
    return (
        replace(classify_changes(list(paths)), should_build_wasm=True),
        select_cpp_tests(list(paths)),
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--github-files-json", action="store_true")
    parser.add_argument("--expected-count", type=int)
    parser.add_argument("--push-event", type=Path)
    args = parser.parse_args()
    try:
        if args.push_event is not None:
            if args.github_files_json or args.expected_count is not None:
                raise ValueError(
                    "--push-event cannot be combined with pull-request inputs"
                )
            try:
                event = json.loads(args.push_event.read_text(encoding="utf-8"))
            except (OSError, ValueError):
                event = None
            classified = classify_push_event(event)
            if classified is None:
                print(
                    "::warning::The previous branch tip could not be compared; "
                    "running the complete validation matrix.",
                    file=sys.stderr,
                )
                result = ChangeClassification(True, True, True)
                cpp_tests = CppTestSelection("none")
            else:
                result, cpp_tests = classified
        elif args.github_files_json:
            if args.expected_count is None:
                raise ValueError(
                    "--expected-count is required with --github-files-json"
                )
            github_files = json.loads(sys.stdin.read())
            result = classify_github_file_pages(github_files, args.expected_count)
            cpp_tests = select_cpp_tests_from_github_file_pages(
                github_files, args.expected_count
            )
        else:
            if args.expected_count is not None:
                raise ValueError(
                    "--expected-count requires --github-files-json"
                )
            paths = sys.stdin.read().splitlines()
            result = classify_changes(paths)
            cpp_tests = select_cpp_tests(paths)
    except (ValueError, RecursionError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1

    print(f"should_build={str(result.should_build).lower()}")
    print(f"should_build_pyside={str(result.should_build_pyside).lower()}")
    print(f"should_build_wasm={str(result.should_build_wasm).lower()}")
    cpp_scope, cpp_label_regex, cpp_targets = cpp_tests.output_values()
    print(f"cpp_test_scope={cpp_scope}")
    print(f"cpp_test_label_regex={cpp_label_regex}")
    print(f"cpp_test_targets={cpp_targets}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
