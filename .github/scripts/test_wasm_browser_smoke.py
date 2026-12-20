#!/usr/bin/env python3
"""Qt/browser-free checks for source input geometry and Pages payloads."""

import ast
import importlib.util
from argparse import Namespace
import copy
import json
from pathlib import Path
import tempfile
import unittest
from unittest import mock


SPEC = importlib.util.spec_from_file_location(
    "wasm_browser_smoke", Path(__file__).with_name("run-wasm-browser-smoke.py")
)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)
STAGE_SPEC = importlib.util.spec_from_file_location(
    "wasm_pages_stage", Path(__file__).with_name("stage-wasm-pages.py")
)
STAGE = importlib.util.module_from_spec(STAGE_SPEC)
STAGE_SPEC.loader.exec_module(STAGE)


class BrowserTierTest(unittest.TestCase):
    def contracts(self, mode, group="all"):
        with mock.patch.object(MODULE, "run_timed_contract") as run:
            MODULE.run_fixed_viewport_contracts(mode, object(), "http://localhost", Path("output"), group)
            return [call.args[0] for call in run.call_args_list]

    def test_wide_pass_does_not_repeat_fixed_size_contracts(self):
        runs = {mode: self.contracts(mode) for mode in ("fast", "full", "viewport")}
        self.assertEqual(runs["viewport"], [])
        self.assertEqual(runs["fast"], [
            MODULE.run_hello_world_spatial_contract, MODULE.run_embedded_theme_contract,
            MODULE.run_plugin_extension_contract, MODULE.run_spatial_showcase_contract,
        ])
        self.assertEqual(runs["full"][-len(runs["fast"]):], runs["fast"])
        self.assertIn(MODULE.run_data_grid_contract, runs["full"])
        self.assertEqual(len(runs["full"]), len(set(runs["full"])))

    def test_full_groups_preserve_every_contract_once_and_keep_diagnostics_together(self):
        interaction = self.contracts("full", "interaction")
        self.assertEqual(interaction, [
            MODULE.run_command_submenus_contract, MODULE.run_command_palette_contract,
            MODULE.run_form_contract, MODULE.run_data_grid_contract,
        ])
        gallery = self.contracts("full", "gallery")
        self.assertCountEqual(gallery, [
            MODULE.run_list_detail_contract, MODULE.run_auto_suggest_contract,
            MODULE.run_gallery_search_contract, MODULE.run_tag_input_contract,
            MODULE.run_tree_select_contract, MODULE.run_chart_workbench_contract,
            MODULE.run_diagnostics_contract, *self.contracts("fast"),
        ])
        self.assertCountEqual(interaction + gallery + [MODULE.run_component_playground_contract],
                              self.contracts("full"))
        for group in MODULE.PLAYGROUND_GROUPS:
            with mock.patch.object(MODULE, "run_timed_contract") as run:
                browser = object()
                MODULE.run_fixed_viewport_contracts("full", browser, "url", Path("output"), group)
                run.assert_called_once_with(MODULE.run_component_playground_contract, browser, "url",
                                            Path("output/component-playground-validation"), group)
        for mode in ("fast", "viewport"):
            self.assertEqual(self.contracts(mode, "gallery"), self.contracts(mode))
            for group in ("interaction", *MODULE.PLAYGROUND_GROUPS):
                with self.assertRaisesRegex(ValueError, "requires full"):
                    self.contracts(mode, group)

    def test_playground_shards_match_the_unsharded_suite_including_new_routes(self):
        from wasm_component_playground import SHARED_EDITOR_WEIGHT, editor_weight, playground_selection
        root = Path(__file__).resolve().parents[2]
        descriptors = json.loads((root / "app/assets/playgrounds/components.json").read_text(encoding="utf-8"))
        registered = [item["component"] for item in descriptors]
        self.assertNotIn("button", registered)  # The shared editor suite owns Button.
        self.assertEqual(len(set(registered)), len(registered))
        future = {"component": "future-component", "properties": []}
        for components in (descriptors, [*descriptors, future]):
            routes = [item["component"] for item in components]
            with self.subTest(count=len(routes)):
                self.assertEqual(playground_selection(components, "all"), (True, routes))
                shards = [playground_selection(components, group) for group in MODULE.PLAYGROUND_GROUPS]
                self.assertEqual([shared for shared, _ in shards], [True, False, False])
                self.assertCountEqual([route for _, subset in shards for route in subset], routes)
                weights = {item["component"]: editor_weight(item) for item in components}
                loads = []
                for shared, subset in shards:
                    self.assertTrue(subset)
                    self.assertEqual(subset, [route for route in routes if route in subset])
                    loads.append(sum(weights[r] for r in subset) + (SHARED_EDITOR_WEIGHT if shared else 0))
                self.assertLessEqual(max(loads) - min(loads), max(weights.values()))


class MinimalExamplePresentationTest(unittest.TestCase):
    def spatial_state(self):
        return {"window": {"width": 720, "height": 520},
                "card": {"width": 320, "height": 200},
                "view": {"width": 696, "height": 460},
                "button": {"width": 153, "height": 33},
                "rotation": [6, -12, 0], "maximumTilt": [3, 5],
                "surfaceIntensity": 0.6, "text": "Hello from FluentQt",
                "spatialEnabled": True, "projected": True, "buttonCenter": [640, 400]}

    def test_spatial_rejects_different_card_pose_or_button_content(self):
        state = self.spatial_state()
        MODULE.validate_hello_world_spatial_state(state, "Hello from FluentQt")
        for key, value in (("card", {"width": 280, "height": 200}),
                           ("rotation", [-4, 6, 0]), ("text", "Enable Spatial")):
            with self.subTest(key=key), self.assertRaises(RuntimeError):
                changed = copy.deepcopy(state)
                changed[key] = value
                MODULE.validate_hello_world_spatial_state(changed, "Hello from FluentQt")

    def test_spatial_requires_finite_projected_click_coordinates(self):
        state = self.spatial_state()
        state["buttonCenter"] = [float("nan"), 400]
        with self.assertRaises(RuntimeError):
            MODULE.validate_hello_world_spatial_state(state, "Hello from FluentQt")

    def test_plugin_normalizes_equal_buttons_to_available_content(self):
        from wasm_plugin_contract import validate_plugin_presentation
        for width, button_width in ((600, 270), (576, 258)):
            with self.subTest(width=width):
                presentation = {
                    "window": [600, 500], "content": [width, 450],
                    "margins": [24, 24, 24, 24], "spacing": 12,
                    "status": {"text": "Extension inactive; created greetings stay available"},
                    "activation": {"text": "Activate extension", "enabled": True,
                                   "x": 24, "y": 53, "width": button_width, "height": 33},
                    "creation": {"text": "Create greeting", "enabled": False,
                                 "x": 36 + button_width, "y": 53,
                                 "width": button_width, "height": 33},
                }
                validate_plugin_presentation({"presentation": presentation})
                presentation["creation"]["y"] = 100
                with self.assertRaises(RuntimeError):
                    validate_plugin_presentation({"presentation": presentation})

    def test_plugin_measures_two_and_four_greeting_gaps_from_visible_geometry(self):
        from wasm_plugin_contract import validate_plugin_greeting_spacing
        for count in (2, 4):
            with self.subTest(count=count):
                state = {"greetings": [{"x": 185, "y": 227 + 45 * index,
                                         "width": 528, "height": 33}
                                        for index in range(count)]}
                self.assertEqual(validate_plugin_greeting_spacing(state, count),
                                 [12] * (count - 1))
                for index, greeting in enumerate(state["greetings"]):
                    greeting["y"] = 227 + 33 * index
                with self.assertRaisesRegex(RuntimeError, "observed.*0"):
                    validate_plugin_greeting_spacing(state, count)

    def test_plugin_spacing_requires_all_greetings_to_have_visible_geometry(self):
        from wasm_plugin_contract import validate_plugin_greeting_spacing
        for greetings in ([{"x": 0, "y": 0, "width": 20, "height": 33}],
                          [{"x": 0, "y": 0, "width": 20, "height": 33}, {}],
                          [{"x": 0, "y": 0, "width": 20, "height": 0},
                           {"x": 0, "y": 45, "width": 20, "height": 33}]):
            with self.subTest(greetings=greetings), self.assertRaises(RuntimeError):
                validate_plugin_greeting_spacing({"greetings": greetings}, 2)


class DrawerProxyLifetimeTest(unittest.TestCase):
    def nodes(self):
        from wasm_drawer_lifecycle import DRAWER_PROXY_TYPES
        return [
            {"id": "QApplication.Gallery.Drawer.Effects.QWidget.Gallery.Drawer." + suffix,
             "tag": tag, "type": kind, "hidden": "false"}
            for suffix, (tag, kind) in DRAWER_PROXY_TYPES.items()
        ]

    def test_accepts_all_named_proxy_types_and_empty_destroyed_snapshot(self):
        from wasm_drawer_lifecycle import validate_drawer_proxy_snapshot
        validate_drawer_proxy_snapshot(self.nodes(), opened=True)
        validate_drawer_proxy_snapshot([], opened=False)

    def test_rejects_wrong_tag_or_type_after_interface_address_reuse(self):
        from wasm_drawer_lifecycle import validate_drawer_proxy_snapshot
        for index in range(len(self.nodes())):
            for field, value in (("tag", "DIV"), ("type", "text")):
                nodes = self.nodes()
                nodes[index][field] = value
                with self.subTest(index=index, field=field), self.assertRaises(RuntimeError):
                    validate_drawer_proxy_snapshot(nodes, opened=True)

    def test_rejects_missing_duplicate_and_hidden_named_proxies(self):
        from wasm_drawer_lifecycle import validate_drawer_proxy_snapshot
        for index in range(len(self.nodes())):
            for mutation in ("missing", "duplicate", "hidden-duplicate", "hidden"):
                nodes = self.nodes()
                if mutation == "missing":
                    nodes.pop(index)
                elif mutation == "hidden":
                    nodes[index]["hidden"] = "true"
                else:
                    nodes.append(dict(nodes[index]))
                    if mutation == "hidden-duplicate":
                        nodes[-1]["hidden"] = "true"
                with self.subTest(index=index, mutation=mutation), self.assertRaises(RuntimeError):
                    validate_drawer_proxy_snapshot(nodes, opened=True)

    def test_closed_drawer_rejects_even_hidden_or_unnamed_construction_proxies(self):
        from wasm_drawer_lifecycle import validate_drawer_proxy_snapshot
        for nodes in (self.nodes(), [{"id": "Gallery.Drawer.Effects.QWidget", "hidden": "true"}]):
            with self.subTest(nodes=nodes), self.assertRaises(RuntimeError):
                validate_drawer_proxy_snapshot(nodes, opened=False)

    def test_full_command_palette_contract_invokes_lifetime_check(self):
        script = Path(__file__).with_name("wasm_command_palette.py")
        tree = ast.parse(script.read_text(encoding="utf-8"))
        calls = [node for node in ast.walk(tree) if isinstance(node, ast.Call)
                 and isinstance(node.func, ast.Name)
                 and node.func.id == "run_drawer_lifecycle_contract"]
        self.assertEqual(len(calls), 1)
        from wasm_drawer_lifecycle import DRAWER_LIFECYCLE_CYCLES
        self.assertEqual(DRAWER_LIFECYCLE_CYCLES, 5)


class GallerySearchPaginationTest(unittest.TestCase):
    def test_accepts_appended_results_after_scrolling_to_the_next_page(self):
        from wasm_auto_suggest import validate_gallery_search_pagination
        validate_gallery_search_pagination(
            8, [{"size": 16, "position": position} for position in range(11, 17)])

    def test_rejects_scrolling_only_the_initial_eight_results(self):
        from wasm_auto_suggest import validate_gallery_search_pagination
        # Six rows fit in the popup. Scrolling exposes rows 7 and 8 even when
        # Load more did nothing, so changed visible text cannot prove paging.
        with self.assertRaisesRegex(RuntimeError, "did not append"):
            validate_gallery_search_pagination(
                8, [{"size": 8, "position": position} for position in range(3, 9)])

    def test_requires_a_visible_row_from_the_appended_page(self):
        from wasm_auto_suggest import validate_gallery_search_pagination
        with self.assertRaisesRegex(RuntimeError, "no visible row beyond"):
            validate_gallery_search_pagination(
                8, [{"size": 16, "position": position} for position in range(1, 7)])

    def test_rejects_missing_or_invalid_accessibility_metadata(self):
        from wasm_auto_suggest import validate_gallery_search_pagination
        for rows in ([], [{}], [{"size": 16, "position": 17}],
                     [{"size": 16, "position": 0}], [{"size": 16, "position": None}],
                     [{"size": 16.5, "position": 9}], [{"size": 16, "position": True}]):
            with self.subTest(rows=rows), self.assertRaises(RuntimeError):
                validate_gallery_search_pagination(8, rows)


class PagesSpatialPayloadTest(unittest.TestCase):
    def stage_fixture(self, directory):
        source = directory / "source"
        destination = directory / "pages"
        groups = {
            "": STAGE.PAYLOAD_FILES,
            "hello-world": STAGE.HELLO_WORLD_PAYLOAD_FILES,
            "hello-world-spatial": STAGE.HELLO_WORLD_SPATIAL_PAYLOAD_FILES,
            "plugin-extension": STAGE.PLUGIN_EXTENSION_PAYLOAD_FILES,
        }
        for folder, names in groups.items():
            for name in names:
                path = source / folder / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(str(path.relative_to(source)))
        (source / "index.html").write_text(
            "qtloader.js fluent_qt_gallery.js licenses.html app-icon.png")
        return Namespace(source=source, destination=destination, qt_version="6.9.3",
                         emscripten_version="3.1.70", validation_mode="full", commit="test")

    def test_stages_independent_spatial_runtime_and_metadata(self):
        with tempfile.TemporaryDirectory() as temporary:
            args = self.stage_fixture(Path(temporary))
            STAGE.stage(args)
            for name in STAGE.HELLO_WORLD_SPATIAL_PAYLOAD_FILES:
                self.assertEqual((args.destination / "hello-world-spatial" / name).read_bytes(),
                                 (args.source / "hello-world-spatial" / name).read_bytes())
            self.assertEqual(json.loads((args.destination / "build-info.json").read_text())[
                "validation_mode"], "full")

    def test_rejects_missing_spatial_binary_before_staging(self):
        with tempfile.TemporaryDirectory() as temporary:
            args = self.stage_fixture(Path(temporary))
            (args.source / "hello-world-spatial/fluentqt_hello_world_spatial.wasm").unlink()
            with self.assertRaisesRegex(RuntimeError, "hello-world-spatial/.*wasm"):
                STAGE.stage(args)
            self.assertFalse(args.destination.exists())


class SourceInputGeometryTest(unittest.TestCase):
    def test_accepts_projected_nonhorizontal_lines(self):
        MODULE.validate_source_input_probe({
            "state": "expanded", "header": [300, 820], "copy": [970, 870],
            "lines": [[[310, 890], [1000, 875]], [[310, 912], [1000, 897]]],
        })

    def test_closed_source_requires_only_header(self):
        MODULE.validate_source_input_probe({"state": "ready", "header": [300, 820]})

    def test_rejects_proxy_rectangle_instead_of_projected_points(self):
        with self.assertRaises(RuntimeError):
            MODULE.validate_source_input_probe({
                "state": "ready", "header": {"x": 300, "y": 820, "width": 700, "height": 32},
            })

    def test_expanded_source_requires_two_complete_segments(self):
        for lines in (None, [], [[[1, 2]]], [[[1, 2], [3, 4]]]):
            with self.subTest(lines=lines), self.assertRaises(RuntimeError):
                MODULE.validate_source_input_probe({
                    "state": "expanded", "header": [1, 2], "copy": [3, 4], "lines": lines,
                })

    def test_rejects_invalid_coordinate_values(self):
        for value in (float("nan"), float("inf"), "3", True):
            with self.subTest(value=value), self.assertRaises(RuntimeError):
                MODULE.validate_source_input_probe({"state": "ready", "header": [value, 2]})


if __name__ == "__main__":
    unittest.main()
