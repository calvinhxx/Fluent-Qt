#!/usr/bin/env python3

import ast
import importlib.util
import json
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).with_name("classify_ci_changes.py")
PROJECT_ROOT = SCRIPT.parents[2]
SPEC = importlib.util.spec_from_file_location("classify_ci_changes", SCRIPT)
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)


class ClassifyCiChangesTest(unittest.TestCase):
    def assert_classification(self, paths, *, native, pyside, wasm):
        result = MODULE.classify_changes(paths)
        self.assertEqual(result.should_build, native)
        self.assertEqual(result.should_build_pyside, pyside)
        self.assertEqual(result.should_build_wasm, wasm)

    def assert_cpp_selection(self, paths, *, scope, labels, targets):
        result = MODULE.select_cpp_tests(paths)
        self.assertEqual(result.scope, scope)
        self.assertEqual(result.label_regex, labels)
        self.assertEqual(result.targets, tuple(targets))

    def test_documentation_only_skips_all_builds(self):
        self.assert_classification(
            [
                "README.md",
                "docs/development/testing-workflow.md",
                "site/index.html",
                "tools/docs/validate_documentation.py",
                "tools/site/generate_api_reference.py",
            ],
            native=False,
            pyside=False,
            wasm=False,
        )

    def test_ai_contract_only_skips_native_builds(self):
        self.assert_classification(
            [
                "llms.txt",
                ".agents/skills/build-fluentqt-gui/SKILL.md",
                "docs/ai/guidance.json",
                "tools/ai/query_ai_catalog.py",
                ".agents/skills/build-fluentqt-gui/agents/openai.yaml",
            ],
            native=False,
            pyside=False,
            wasm=False,
        )

    def test_component_api_policy_runs_native_validation(self):
        self.assert_classification(
            ["docs/development/component-api-policy.json"],
            native=True,
            pyside=False,
            wasm=False,
        )

    def test_visual_evidence_inventory_runs_native_validation(self):
        self.assert_classification(
            ["docs/development/visual-evidence-inventory.json"],
            native=True,
            pyside=False,
            wasm=False,
        )

    def test_technical_debt_roadmap_runs_native_validation(self):
        self.assert_classification(
            ["docs/development/technical-debt-roadmap.md"],
            native=True,
            pyside=False,
            wasm=False,
        )

    def test_canonical_component_catalog_runs_native_validation(self):
        self.assert_classification(
            ["site/api/catalog.json"],
            native=True,
            pyside=False,
            wasm=False,
        )

    def test_renamed_governance_files_keep_native_validation(self):
        rename_pairs = (
            (
                "docs/development/component-api-policy-v2.json",
                "docs/development/component-api-policy.json",
            ),
            (
                "docs/development/technical-debt-roadmap-v2.md",
                "docs/development/technical-debt-roadmap.md",
            ),
            (
                "docs/development/visual-evidence-inventory-v2.json",
                "docs/development/visual-evidence-inventory.json",
            ),
            ("site/api/catalog-v2.json", "site/api/catalog.json"),
        )
        for current_path, previous_path in rename_pairs:
            with self.subTest(previous_path=previous_path):
                self.assert_classification(
                    [current_path, previous_path],
                    native=True,
                    pyside=False,
                    wasm=False,
                )

    def test_github_pages_include_rename_sources(self):
        result = MODULE.classify_github_file_pages(
            [
                [
                    {
                        "filename": (
                            "docs/development/visual-evidence-inventory-v2.json"
                        ),
                        "previous_filename": (
                            "docs/development/visual-evidence-inventory.json"
                        ),
                    }
                ]
            ],
            1,
        )
        self.assertEqual(
            result,
            MODULE.ChangeClassification(True, False, False),
        )

    def test_github_pages_preserve_exact_documentation_only_classification(self):
        result = MODULE.classify_github_file_pages(
            [
                [{"filename": "README.md"}],
                [{"filename": "docs/development/testing-workflow.md"}],
            ],
            2,
        )
        self.assertEqual(
            result,
            MODULE.ChangeClassification(False, False, False),
        )

    def test_github_file_cap_and_count_mismatch_enable_every_matrix(self):
        pages = [[{"filename": "README.md"}]]
        for expected_count in (2, MODULE.GITHUB_PULL_FILES_LIMIT + 1):
            with self.subTest(expected_count=expected_count):
                self.assertEqual(
                    MODULE.classify_github_file_pages(pages, expected_count),
                    MODULE.ChangeClassification(True, True, True),
                )
                self.assertEqual(
                    MODULE.select_cpp_tests_from_github_file_pages(
                        pages, expected_count
                    ),
                    MODULE.CppTestSelection("all"),
                )

    def test_github_file_payload_is_closed(self):
        invalid_payloads = (
            {},
            [["README.md"]],
            [[{"previous_filename": "README.md"}]],
            [[{"filename": "README.md", "previous_filename": ""}]],
        )
        for payload in invalid_payloads:
            with self.subTest(payload=payload):
                with self.assertRaises(ValueError):
                    MODULE.classify_github_file_pages(payload, 1)

    def test_library_change_runs_both_matrices(self):
        self.assert_classification(
            ["src/components/basicinput/Button.cpp"],
            native=True,
            pyside=True,
            wasm=True,
        )

    def test_module_cmake_entries_run_all_consuming_lanes_and_cpp_tests(self):
        for path in (
            "uilib/CMakeLists.txt",
            "plugin/CMakeLists.txt",
            "plugin/plugin_extension/CMakeLists.txt",
            "plugin/Spatial/CMakeLists.txt",
            "plugin/QmlBridge/CMakeLists.txt",
            "plugin/future_extension/CMakeLists.txt",
        ):
            with self.subTest(path=path):
                self.assert_classification(
                    [path], native=True, pyside=True, wasm=True,
                )
                self.assert_cpp_selection(
                    [path], scope="all", labels="^qt$",
                    targets=["fluent_qt_all_tests"],
                )

    def test_binding_change_runs_both_matrices(self):
        self.assert_classification(
            ["bindings/pyside6/native/typesystem_fluentqt.xml"],
            native=True,
            pyside=True,
            wasm=False,
        )

    def test_gallery_asset_change_runs_pyside_matrix(self):
        self.assert_classification(
            ["app/assets/control_images/Button.png"],
            native=True,
            pyside=True,
            wasm=True,
        )

    def test_designer_and_its_catalog_inputs_run_native_and_python_checks(self):
        for path in ("tools/designer/register_fluentqt.py", "tools/designer/icons/FluentButton.png",
                     "tools/gallery/export_control_images.py", "tools/gallery/artwork/basic-input/Button.svg",
                     "docs/ai/generated/fluentqt-ai-catalog.json"):
            with self.subTest(path=path):
                self.assert_classification([path], native=True, pyside=True, wasm=False)

    def test_studio_changes_run_export_and_browser_checks(self):
        for path in ("site/field-condition.mjs", "site/preview-share.mjs", "site/preview-share.css",
                     "site/studio/studio-core.mjs", "tools/site/studio-check/export.mjs",
                     "tools/site/test_studio_browser.py", "tools/site/generate_studio_metadata.py"):
            with self.subTest(path=path):
                self.assert_classification([path], native=True, pyside=True, wasm=True)

    def test_native_test_only_change_skips_pyside_matrix(self):
        self.assert_classification(
            ["tests/components/basicinput/TestButton.cpp"],
            native=True,
            pyside=False,
            wasm=False,
        )

    def test_onboarding_tool_runs_native_matrix_only(self):
        self.assert_classification(
            ["tools/onboarding/fluentqt_doctor.py"],
            native=True,
            pyside=False,
            wasm=False,
        )

    def test_shared_starter_creator_runs_native_and_pyside_matrices(self):
        self.assert_classification(
            ["tools/onboarding/fluentqt_create.py"],
            native=True,
            pyside=True,
            wasm=False,
        )

    def test_first_window_trial_runs_native_and_pyside_matrices(self):
        self.assert_classification(
            ["tools/onboarding/fluentqt_trial.py"],
            native=True,
            pyside=True,
            wasm=False,
        )

    def test_python_starter_runs_native_and_pyside_matrices(self):
        self.assert_classification(
            [
                "tools/onboarding/starters/pyside6-workbench/"
                "src/app_module/app/main.py.in"
            ],
            native=True,
            pyside=True,
            wasm=False,
        )

    def test_cpp_starter_skips_pyside_matrix(self):
        self.assert_classification(
            [
                "tools/onboarding/starters/cpp-workbench/"
                "src/app/main.cpp.in"
            ],
            native=True,
            pyside=False,
            wasm=False,
        )

    def test_source_blocks_run_the_owning_language_matrix(self):
        for path, pyside in (
            ("tools/onboarding/blocks/log-console/pyside6/@FILE_PREFIX@log_console_panel.py.in", True),
            ("tools/onboarding/blocks/log-console/cpp/@FILE_PREFIX@LogConsolePanel.cpp.in", False),
            ("tools/onboarding/blocks/manifest.json", True),
            ("tools/onboarding/fluentqt_blocks.py", True),
            ("tools/onboarding/test_fluentqt_blocks.py", True),
        ):
            with self.subTest(path=path):
                self.assert_classification([path], native=True, pyside=pyside, wasm=False)

    def test_unrelated_workflow_change_skips_pyside_matrix(self):
        self.assert_classification(
            [".github/workflows/site.yml"],
            native=True,
            pyside=False,
            wasm=False,
        )

    def test_ci_workflow_change_runs_pyside_matrix(self):
        self.assert_classification(
            [".github/workflows/ci.yml"],
            native=True,
            pyside=True,
            wasm=True,
        )

    def test_python_module_change_runs_pyside_matrix(self):
        self.assert_classification(
            [".github/workflows/ci-python.yml"],
            native=True,
            pyside=True,
            wasm=False,
        )

    def test_cpp_module_change_skips_pyside_matrix(self):
        self.assert_classification(
            [".github/workflows/ci-cpp.yml", ".github/ci-cpp-matrix.json"],
            native=True,
            pyside=False,
            wasm=False,
        )

    def test_mixed_test_and_library_change_runs_pyside_matrix(self):
        self.assert_classification(
            [
                "tests/components/basicinput/TestButton.cpp",
                "src/components/basicinput/Button.h",
            ],
            native=True,
            pyside=True,
            wasm=True,
        )

    def test_wasm_module_change_runs_wasm_only(self):
        self.assert_classification(
            [".github/workflows/ci-wasm.yml"],
            native=True,
            pyside=False,
            wasm=True,
        )

    def test_shared_action_policy_change_runs_wasm_validation(self):
        self.assert_classification(
            [".github/scripts/ci_action_policy.py"],
            native=True,
            pyside=False,
            wasm=True,
        )

    def test_wasm_smoke_change_runs_wasm_only(self):
        for path in (
            ".github/scripts/run-wasm-browser-smoke.py",
            "tools/site/playground_interaction_audit.py",
            "tools/site/playground_scroll_audit.py",
            ".github/scripts/run-wasm-plugin-smoke.py",
            ".github/scripts/run-wasm-qml-bridge-smoke.py",
            ".github/scripts/run-wasm-qmlplus-smoke.py",
            ".github/scripts/run-wasm-spatial-smoke.py",
            ".github/scripts/test_wasm_browser_smoke.py",
            ".github/scripts/test_wasm_build_cache.py",
            ".github/scripts/test_wasm_spatial_smoke.py",
            ".github/scripts/wasm_build_cache.py",
            ".github/scripts/wasm_command_palette.py",
            ".github/scripts/wasm_form.py",
            ".github/scripts/wasm_plugin_contract.py",
        ):
            with self.subTest(path=path):
                self.assert_classification(
                    [path], native=True, pyside=False, wasm=True,
                )

    def test_wasm_adapter_change_runs_wasm_only(self):
        self.assert_classification(
            ["platforms/webassembly/CMakeLists.txt"],
            native=True,
            pyside=False,
            wasm=True,
        )

    def test_static_website_browser_inputs_use_the_always_required_site_lane(self):
        for path in (
            "tools/site/serve.py",
            "tools/site/site_assets.py",
            "tools/site/generate_localized_site.py",
            "tools/site/index.template.html",
            "tools/site/test_theme_browser.py",
            "tools/site/test_theme_browser_runner.py",
            "site/styles.css",
        ):
            with self.subTest(path=path):
                self.assert_classification([path], native=False, pyside=False, wasm=False)
                self.assert_cpp_selection([path], scope="none", labels="", targets=())

    def test_website_runtime_hosts_keep_wasm_routing(self):
        for path in ("site/site.js", "site/spatial-showcase.js", "site/api/component.js", "site/api/component.css",
                     "site/api/playground.js", "tools/site/component-preview.template.html",
                     "tools/site/component.template.html", "tools/site/component_docs.py"):
            for paths in ([path], ["site/styles.css", path]):
                with self.subTest(paths=paths):
                    self.assert_classification(paths, native=True, pyside=False, wasm=True)
                    self.assert_cpp_selection(paths, scope="none", labels="", targets=())

    def test_embedded_runtime_inputs_and_mixed_website_changes_keep_wasm(self):
        for path in (
            "platforms/webassembly/fluentqt_shell.html",
            "app/platform/wasm/GallerySpatialShowcase.cpp",
            ".github/scripts/run-wasm-browser-smoke.py",
        ):
            for paths in ([path], ["site/styles.css", path]):
                with self.subTest(paths=paths):
                    self.assertTrue(MODULE.classify_changes(paths).should_build_wasm)
                    self.assertTrue(MODULE.classify_changes(paths).should_build)

    def test_unrelated_website_documents_keep_documentation_only_routing(self):
        for path in (
            "tools/site/generate_api_reference.py",
            "docs/development/site-workflow.md",
        ):
            with self.subTest(path=path):
                self.assert_classification([path], native=False, pyside=False, wasm=False)
                self.assert_cpp_selection([path], scope="none", labels="", targets=())

    def test_command_submenu_smoke_helper_alone_runs_wasm(self):
        self.assert_classification(
            [".github/scripts/wasm_command_submenus.py"],
            native=True,
            pyside=False,
            wasm=True,
        )

    def test_browser_smoke_local_dependencies_run_wasm(self):
        directory = SCRIPT.parent
        site_directory = PROJECT_ROOT / "tools/site"
        # Include website helper imports if the WASM runner gains a real one;
        # pure website contracts belong to the always-required website lane.
        pending = [directory / "run-wasm-browser-smoke.py"]
        import_directories = (site_directory, directory)
        visited = set()
        while pending:
            script = pending.pop()
            if script in visited:
                continue
            visited.add(script)
            tree = ast.parse(script.read_text(encoding="utf-8"), filename=str(script))
            for node in ast.walk(tree):
                if isinstance(node, ast.Import):
                    modules = [alias.name for alias in node.names]
                elif isinstance(node, ast.ImportFrom) and node.module:
                    modules = [node.module]
                else:
                    continue
                for module in modules:
                    for import_directory in import_directories:
                        dependency = import_directory / (module.split(".", 1)[0] + ".py")
                        if dependency.is_file():
                            pending.append(dependency)
                            break
        for script in visited:
            path = script.relative_to(PROJECT_ROOT).as_posix()
            with self.subTest(path=path):
                self.assert_classification([path], native=True, pyside=False, wasm=True)

    def test_wasm_overlay_inputs_do_not_enable_pyside_or_native_ctest(self):
        paths = (
            "tools/wasm/qt_accessibility_overlay.py",
            "tools/wasm/test_qt_accessibility_overlay.py",
            "src/compatibility/private/wasm/qt-6.9.3/manifest.json",
            "src/compatibility/private/wasm/qt-6.9.3/qaccessiblecache.cpp.patch",
            "src/compatibility/private/wasm/qt-6.9.3/qwasmaccessibility.cpp.patch",
            "cmake/wasm-accessibility/CMakeLists.txt",
            "cmake/FluentQtWasmAccessibility.cmake",
        )
        for path in paths:
            with self.subTest(path=path):
                self.assert_classification([path], native=True, pyside=False, wasm=True)
                self.assert_cpp_selection([path], scope="none", labels="", targets=[])

    def test_wasm_overlay_routing_does_not_hide_shared_or_mixed_core_changes(self):
        browser = "src/compatibility/private/wasm/qt-6.9.3/manifest.json"
        for path in (
            "src/compatibility/private/ItemViewSelectionCompat_p.h",
            "cmake/FluentQtConfig.cmake.in", "CMakeLists.txt",
            "src/compatibility/private/wasm_common.h",
        ):
            for paths in ([path], [browser, path]):
                with self.subTest(paths=paths):
                    self.assert_classification(paths, native=True, pyside=True, wasm=True)
                    self.assert_cpp_selection(paths, scope="all", labels="^qt$",
                                              targets=["fluent_qt_all_tests"])
        self.assert_cpp_selection(
            [browser, "src/components/collections/ListView.cpp"],
            scope="selected", labels="^(collections)$",
            targets=["fluent_qt_collections_tests"],
        )

    def test_shared_plugin_example_change_runs_native_and_wasm(self):
        for path in (
            "examples/plugin_extension/PluginExtensionWindow.cpp",
            "examples/plugin_extension/platform/wasm/PluginExtensionApplication.cpp",
            "examples/plugin_extension/CMakeLists.txt",
        ):
            with self.subTest(path=path):
                self.assert_classification(
                    [path], native=True, pyside=False, wasm=True,
                )

    def test_empty_input_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "No changed files"):
            MODULE.classify_changes([])
        with self.assertRaisesRegex(ValueError, "No changed files"):
            MODULE.select_cpp_tests([])

    def test_each_component_directory_has_a_precise_test_selection(self):
        for group in MODULE.CPP_COMPONENT_TEST_GROUPS:
            with self.subTest(group=group):
                self.assert_cpp_selection(
                    [f"src/components/{group}/Changed.cpp"],
                    scope="selected",
                    labels=f"^({group})$",
                    targets=[f"fluent_qt_{group}_tests"],
                )

    def test_component_groups_match_registered_subdirectories(self):
        contents = (PROJECT_ROOT / "tests/components/CMakeLists.txt").read_text(
            encoding="utf-8"
        )
        registered = set(re.findall(r"add_subdirectory\(([a-z_]+)\)", contents))
        self.assertFalse(MODULE.CPP_COMPONENT_TEST_GROUPS & MODULE.INDEPENDENT_CPP_COMPONENT_GROUPS)
        self.assertEqual(
            registered,
            set(MODULE.CPP_COMPONENT_TEST_GROUPS) | set(MODULE.INDEPENDENT_CPP_COMPONENT_GROUPS),
        )

    def test_source_categories_cannot_be_omitted_from_both_test_lists(self):
        source_groups = {
            path.name for path in (PROJECT_ROOT / "src/components").iterdir()
            if path.is_dir()
        }
        # Foundation owns the tests registered directly in tests/components.
        self.assertEqual(
            source_groups - {"foundation"},
            set(MODULE.CPP_COMPONENT_TEST_GROUPS) | set(MODULE.INDEPENDENT_CPP_COMPONENT_GROUPS),
            "Register each new component category in tests and CI selection",
        )

    def test_selected_categories_have_cmake_aggregate_targets(self):
        contents = (PROJECT_ROOT / "tests/CMakeLists.txt").read_text(encoding="utf-8")
        groups = re.search(r"set\(_fluent_qt_component_groups\s+([^)]*)\)", contents).group(1).split()
        optional_groups = set(re.findall(
            r"list\(APPEND _fluent_qt_component_groups ([a-z_]+)\)", contents,
        )) - {"gallery"}
        self.assertEqual(
            set(groups) | optional_groups,
            set(MODULE.CPP_COMPONENT_TEST_GROUPS) | set(MODULE.INDEPENDENT_CPP_COMPONENT_GROUPS),
        )
        self.assertIn("list(APPEND _fluent_qt_component_groups gallery)", contents)

    def test_webbridge_only_paths_stay_out_of_pyside_wasm_and_default_cpp_selection(self):
        paths = (
            *sorted(MODULE.WEBBRIDGE_ONLY_FILES),
            "plugin/WebBridge/CMakeLists.txt",
            "ports/fluentqt-webview/portfile.cmake",
            "src/compatibility/private/web/WebHost_mac.mm",
            "src/components/webbridge/WebView.cpp",
            "src/components/webbridge/webbridge.qrc",
            "tests/components/webbridge/TestWebBridge.cpp",
            "third_party/webview/LICENSE",
        )
        for path in paths:
            with self.subTest(path=path):
                self.assert_classification([path], native=True, pyside=False, wasm=False)
                self.assert_cpp_selection([path], scope="none", labels="", targets=())
        readme = "third_party/webview/README.md"
        self.assert_classification([readme], native=False, pyside=False, wasm=False)
        self.assert_cpp_selection([readme], scope="none", labels="", targets=())

    def test_webbridge_routing_does_not_hide_shared_or_gallery_changes(self):
        web_file = "src/components/webbridge/WebView.cpp"
        for path in ("CMakeLists.txt", "src/components/foundation/FluentElement.cpp"):
            with self.subTest(path=path):
                self.assert_classification([web_file, path], native=True, pyside=True, wasm=True)
                self.assert_cpp_selection(
                    [web_file, path], scope="all", labels="^qt$", targets=["fluent_qt_all_tests"],
                )
        for gallery_sample in ("app/view/widgets/samples/WebViewSample.h",
                               "app/view/widgets/samples/webbridge/index.html"):
            with self.subTest(path=gallery_sample):
                self.assert_classification([web_file, gallery_sample], native=True, pyside=True, wasm=True)
                self.assert_cpp_selection(
                    [web_file, gallery_sample], scope="selected", labels="^(gallery)$",
                    targets=["fluent_qt_gallery_tests"],
                )
        self.assert_cpp_selection(
            [web_file, "src/components/basicinput/Button.cpp"],
            scope="selected", labels="^(basicinput)$", targets=["fluent_qt_basicinput_tests"],
        )

    def test_qml_bridge_changes_select_its_optional_owner(self):
        for path in (
            "src/components/qmlbridge/QmlView.cpp",
            "tests/components/qmlbridge/TestQmlBridge.cpp",
            "tests/components/qmlbridge/fixtures/Bridge.qml",
        ):
            with self.subTest(path=path):
                self.assert_cpp_selection(
                    [path], scope="selected", labels="^(qmlbridge)$",
                    targets=["fluent_qt_qmlbridge_tests"],
                )

    def test_shared_qml_bridge_example_runs_all_consuming_lanes(self):
        for path in (
            "examples/qml_bridge/QmlBridgePanel.cpp",
            "examples/qml_bridge/qml/Preview.qml",
            "examples/qml_bridge/platform/wasm/QmlBridgeApplication.cpp",
        ):
            with self.subTest(path=path):
                self.assert_classification([path], native=True, pyside=True, wasm=True)

    def test_gallery_uses_its_own_tests_instead_of_all_components(self):
        for path in ("app/view/ContentPresenter.cpp", "app/assets/app-icon.png",
                     "tests/gallery/TestGalleryShellFramework.cpp"):
            with self.subTest(path=path):
                self.assert_cpp_selection([path], scope="selected", labels="^(gallery)$",
                                          targets=["fluent_qt_gallery_tests"])

    def test_gallery_and_component_changes_combine_without_losing_either(self):
        self.assert_cpp_selection(
            ["app/view/widgets/samples/ChartsSamples.cpp", "src/components/charts/ChartView.cpp"],
            scope="selected", labels="^(charts|gallery)$",
            targets=["fluent_qt_charts_tests", "fluent_qt_gallery_tests"],
        )

    def test_component_test_path_selects_its_own_group(self):
        self.assert_cpp_selection(
            ["tests/components/date_time/TestDatePicker.cpp"],
            scope="selected",
            labels="^(date_time)$",
            targets=["fluent_qt_date_time_tests"],
        )

    def test_multiple_component_groups_are_stable_and_deduplicated(self):
        self.assert_cpp_selection(
            [
                "src/components/collections/ListView.cpp",
                "tests/components/basicinput/TestButton.cpp",
                "src/components/basicinput/Button.h",
            ],
            scope="selected",
            labels="^(basicinput|collections)$",
            targets=[
                "fluent_qt_basicinput_tests",
                "fluent_qt_collections_tests",
            ],
        )

    def test_wide_cpp_paths_fail_closed_to_all_tests(self):
        paths = (
            "src/components/foundation/FluentElement.cpp",
            "src/design/FluentTheme.cpp",
            "src/compatibility/QtCompat.h",
            "src/utils/FluentQtLogging.cpp",
            "include/FluentQt/FluentQt.h",
            "CMakeLists.txt",
            "cmake/FluentQtInstallHeaders.cmake",
            "tests/CMakeLists.txt",
            "tests/components/CMakeLists.txt",
            "tests/support/QtGTestMain.cpp",
            "src/components/unknown/NewComponent.cpp",
        )
        for path in paths:
            with self.subTest(path=path):
                self.assert_cpp_selection(
                    [path],
                    scope="all",
                    labels="^qt$",
                    targets=["fluent_qt_all_tests"],
                )

    def test_non_cpp_product_surfaces_do_not_select_component_tests(self):
        paths = (
            "README.md",
            "docs/development/testing-workflow.md",
            "bindings/pyside6/native/typesystem_fluentqt.xml",
            "site/api/catalog.json",
            "tools/docs/validate_documentation.py",
        )
        for path in paths:
            with self.subTest(path=path):
                self.assert_cpp_selection(
                    [path], scope="none", labels="", targets=[]
                )

    def test_irrelevant_path_does_not_widen_a_precise_component_change(self):
        self.assert_cpp_selection(
            [
                "docs/components/button.md",
                "src/components/basicinput/Button.cpp",
            ],
            scope="selected",
            labels="^(basicinput)$",
            targets=["fluent_qt_basicinput_tests"],
        )

    def test_component_rename_selects_source_and_destination_groups(self):
        selection = MODULE.select_cpp_tests_from_github_file_pages(
            [
                [
                    {
                        "filename": "src/components/layout/Card.cpp",
                        "previous_filename": (
                            "src/components/status_info/Card.cpp"
                        ),
                    }
                ]
            ],
            1,
        )
        self.assertEqual(selection.scope, "selected")
        self.assertEqual(selection.label_regex, "^(layout|status_info)$")
        self.assertEqual(
            selection.targets,
            ("fluent_qt_layout_tests", "fluent_qt_status_info_tests"),
        )

    def test_unknown_or_unsafe_component_names_cannot_reach_outputs(self):
        paths = (
            "src/components/basicinput|all/Injected.cpp",
            "src/components/basicinput/../../foundation/FluentElement.cpp",
            "src/components/basicinput\\Injected.cpp",
            " src/components/basicinput/Button.cpp",
            "src/components/basicinput/Button.cpp\rmalicious=true",
        )
        for path in paths:
            with self.subTest(path=path):
                self.assert_cpp_selection(
                    [path],
                    scope="all",
                    labels="^qt$",
                    targets=["fluent_qt_all_tests"],
                )
        with self.assertRaisesRegex(ValueError, "Unknown C\\+\\+ component"):
            MODULE._cpp_tests_for_groups({"basicinput|all"})
        invalid_selections = (
            MODULE.CppTestSelection("all\nmalicious=true"),
            MODULE.CppTestSelection("all", ("basicinput",)),
            MODULE.CppTestSelection("selected", ("basicinput|all",)),
        )
        for selection in invalid_selections:
            with self.subTest(selection=selection):
                with self.assertRaises(ValueError):
                    selection.output_values()

    def test_cli_outputs_only_single_line_allowlisted_values(self):
        completed = subprocess.run(
            [sys.executable, str(SCRIPT)],
            input=(
                "src/components/collections/ListView.cpp\n"
                "src/components/basicinput/Button.cpp\n"
            ),
            text=True,
            capture_output=True,
            check=True,
        )
        output = completed.stdout.splitlines()
        self.assertEqual(output[3], "cpp_test_scope=selected")
        self.assertEqual(
            output[4], "cpp_test_label_regex=^(basicinput|collections)$"
        )
        self.assertEqual(
            output[5],
            "cpp_test_targets=fluent_qt_basicinput_tests fluent_qt_collections_tests",
        )
        self.assertEqual(len(output), 6)
        for value in output[3:]:
            self.assertNotIn("\r", value)


class ClassifyPushEventTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.repository = Path(temporary.name)
        self.git("init", "--quiet")
        self.write("src/components/basicinput/Button.cpp", "// button\n")
        self.write("tools/site/release-history.json", "{}\n")
        self.before = self.commit("base")

    def git(self, *arguments):
        return subprocess.run(
            ["git", "-c", "user.name=CI", "-c", "user.email=ci@example.invalid",
             "-c", "commit.gpgsign=false", *arguments],
            cwd=self.repository,
            text=True,
            capture_output=True,
            check=True,
        ).stdout.strip()

    def write(self, path, text):
        target = self.repository / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text)

    def commit(self, message):
        self.git("add", "--all")
        self.git("commit", "--quiet", "--allow-empty", "-m", message)
        return self.git("rev-parse", "HEAD")

    def classify(self, event):
        return MODULE.classify_push_event(event, self.repository)

    def test_documentation_push_keeps_only_the_pages_web_gallery(self):
        self.write("tools/site/release-history.json", '{"published": true}\n')
        after = self.commit("docs")
        result, cpp_tests = self.classify({"before": self.before, "after": after})
        self.assertEqual(result, MODULE.ChangeClassification(False, False, True))
        self.assertEqual(cpp_tests, MODULE.CppTestSelection("none"))

    def test_post_release_push_keeps_pages_and_leaves_recipes_to_their_consumers(self):
        path = MODULE.STARTER_MANIFEST
        original = {"cpp_ci_tag": "v1.12.3", "schema_version": 1, "templates": {"cpp": {}}}
        self.write(path, json.dumps(original))
        before = self.commit("old release")
        self.write(path, json.dumps(dict(original, cpp_ci_tag="v1.12.4")))
        self.write("tools/site/release-history.json", '{"published": true}')
        self.write("packaging/conan/conandata.yml", "sources: {}")
        after = self.commit("record release")
        result, tests = self.classify({"before": before, "after": after})
        self.assertEqual(result, MODULE.ChangeClassification(False, False, True))
        self.assertEqual(tests.scope, "none")

        for other in (dict(original, templates={"python": {}}), dict(original, cpp_ci_tag="typo")):
            self.write(path, json.dumps(other))
            result, _ = self.classify({"before": before, "after": self.commit("change starter")})
            self.assertTrue(result.should_build and result.should_build_pyside)

    def test_port_changes_still_select_any_accompanying_product_changes(self):
        port = "ports/fluent-qt/portfile.cmake"
        self.assertEqual(MODULE.classify_changes([port]), MODULE.ChangeClassification(False, False, False))
        paths = [port, "src/components/basicinput/Button.cpp"]
        self.assertEqual(MODULE.classify_changes(paths), MODULE.ChangeClassification(True, True, True))
        self.assertEqual(MODULE.select_cpp_tests(paths).groups, ("basicinput",))

    def test_product_push_selects_native_lanes_and_owned_tests(self):
        self.write("src/components/basicinput/Button.cpp", "// changed\n")
        after = self.commit("fix")
        result, cpp_tests = self.classify({"before": self.before, "after": after})
        self.assertEqual(result, MODULE.ChangeClassification(True, True, True))
        self.assertEqual(cpp_tests.output_values()[0], "selected")

    def test_rename_classifies_both_paths(self):
        self.git("mv", "tools/site/release-history.json", "src/history.json")
        after = self.commit("move")
        result, _ = self.classify({"before": self.before, "after": after})
        self.assertTrue(result.should_build)

    def test_unknown_or_unchanged_history_requires_the_complete_matrix(self):
        same_tree = self.commit("empty")
        missing = "1" * 40
        for event in (
            {"before": "0" * 40, "after": same_tree},
            {"before": missing, "after": same_tree},
            {"before": self.before, "after": same_tree},
            {"before": self.before.upper(), "after": same_tree},
            {"before": self.before},
            [self.before, same_tree],
            None,
        ):
            with self.subTest(event=event):
                self.assertIsNone(self.classify(event))

    def test_cli_falls_back_to_full_validation_without_a_comparable_tip(self):
        event = self.repository / "event.json"
        event.write_text('{"before": "' + "0" * 40 + '"}')
        completed = subprocess.run(
            [sys.executable, str(SCRIPT), "--push-event", str(event)],
            cwd=self.repository,
            text=True,
            capture_output=True,
            check=True,
        )
        self.assertEqual(
            completed.stdout.splitlines(),
            ["should_build=true", "should_build_pyside=true", "should_build_wasm=true",
             "cpp_test_scope=none", "cpp_test_label_regex=", "cpp_test_targets="],
        )
        self.assertIn("::warning::", completed.stderr)

    def test_cli_classifies_a_documentation_push(self):
        self.write("docs/releases/v9.9.9.md", "# Notes\n")
        after = self.commit("notes")
        event = self.repository / "event.json"
        event.write_text(f'{{"before": "{self.before}", "after": "{after}"}}')
        completed = subprocess.run(
            [sys.executable, str(SCRIPT), "--push-event", str(event)],
            cwd=self.repository,
            text=True,
            capture_output=True,
            check=True,
        )
        self.assertEqual(completed.stdout.splitlines()[:3],
                         ["should_build=false", "should_build_pyside=false",
                          "should_build_wasm=true"])

    def test_push_event_cannot_mix_pull_request_inputs(self):
        completed = subprocess.run(
            [sys.executable, str(SCRIPT), "--push-event", "event.json",
             "--github-files-json", "--expected-count", "1"],
            text=True,
            capture_output=True,
            check=False,
        )
        self.assertEqual(completed.returncode, 1)
        self.assertIn("cannot be combined", completed.stderr)


if __name__ == "__main__":
    unittest.main()
