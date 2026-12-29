#!/usr/bin/env python3
"""Unit and protocol tests for the read-only FluentQt Catalog MCP server."""

from __future__ import annotations

import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile

AI_TOOLS = Path(__file__).resolve().parent
PROJECT_ROOT = AI_TOOLS.parents[1]
if str(AI_TOOLS) not in sys.path:
    sys.path.insert(0, str(AI_TOOLS))

from fluentqt_catalog_mcp import CatalogIndex, CatalogMcpServer  # noqa: E402
from mcp_stdio import MAX_MESSAGE_BYTES, READ_ONLY_ANNOTATIONS  # noqa: E402


def parse_tool_json(reply: dict) -> dict:
    return json.loads(reply["content"][0]["text"])


class CatalogMcpTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.index = CatalogIndex(project_root=PROJECT_ROOT)

    def new_server(self, *, initialized: bool = True) -> CatalogMcpServer:
        server = CatalogMcpServer(self.index)
        if initialized:
            init = server.handle(
                {
                    "jsonrpc": "2.0",
                    "id": 1,
                    "method": "initialize",
                    "params": {"protocolVersion": "2025-11-25"},
                }
            )
            self.assertEqual(init["result"]["protocolVersion"], "2025-11-25")
            self.assertIsNone(server.handle({"jsonrpc": "2.0", "method": "notifications/initialized"}))
        return server

    def call(self, server: CatalogMcpServer, name: str, arguments: dict | None = None) -> tuple[dict, dict]:
        resp = server.handle(
            {
                "jsonrpc": "2.0",
                "id": 42,
                "method": "tools/call",
                "params": {"name": name, "arguments": arguments if arguments is not None else {}},
            }
        )
        self.assertIn("result", resp, resp)
        raw = resp["result"]
        return raw, parse_tool_json(raw)

    def test_protocol_lifecycle_validation_and_annotations(self) -> None:
        server = self.new_server(initialized=False)
        self.assertEqual(server.handle({"jsonrpc": "2.0", "id": 1, "method": "tools/list"})["error"]["code"], -32002)
        self.assertEqual(server.handle({"jsonrpc": "2.0", "id": 1, "method": "ping"})["result"], {})

        # Invalid request ids (bool / None / float) & malformed frames.
        for bad_id in (True, False, None, 1.5):
            self.assertEqual(
                server.handle({"jsonrpc": "2.0", "id": bad_id, "method": "ping"})["error"]["code"],
                -32600,
            )
        self.assertEqual(server.handle({"method": "ping"})["error"]["code"], -32600)

        # Fallback protocol version & unknown method.
        init = server.handle(
            {
                "jsonrpc": "2.0",
                "id": "init-1",
                "method": "initialize",
                "params": {"protocolVersion": "1999-01-01"},
            }
        )
        self.assertEqual(init["result"]["protocolVersion"], "2025-11-25")
        self.assertEqual(init["result"]["serverInfo"]["name"], "fluentqt-catalog")
        server.handle({"jsonrpc": "2.0", "method": "notifications/initialized"})
        self.assertEqual(
            server.handle({"jsonrpc": "2.0", "id": 2, "method": "unknown/method"})["error"]["code"],
            -32601,
        )

        tools = server.handle({"jsonrpc": "2.0", "id": 3, "method": "tools/list"})["result"]["tools"]
        self.assertEqual(
            {t["name"] for t in tools},
            {
                "catalog_overview",
                "catalog_search_components",
                "catalog_get_component",
                "catalog_get_api",
                "catalog_get_samples",
                "catalog_get_guidance",
                "catalog_validate_usage",
                "catalog_get_blocks",
            },
        )
        for t in tools:
            self.assertEqual(t.get("annotations"), READ_ONLY_ANNOTATIONS, t["name"])

        invalid_calls = [
            ("unknown_tool", {}),
            ("catalog_search_components", {}),
            ("catalog_search_components", {"query": ""}),
            ("catalog_search_components", {"query": "button", "extra": 1}),
            ("catalog_search_components", {"query": "button", "limit": True}),
            ("catalog_search_components", {"query": "button", "limit": 99}),
            ("catalog_get_api", {"symbol": "HeatMapChart", "kinds": ["bogusKind"]}),
            ("catalog_get_samples", {}),
            ("catalog_validate_usage", {"symbol": "HeatMapChart", "properties": {"a": float("nan")}}),
            ("catalog_get_blocks", {"language": "rust"}),
            ("catalog_get_blocks", {"block_id": "settings-page", "max_chars": 10}),
        ]
        for name, args in invalid_calls:
            res = server.handle(
                {
                    "jsonrpc": "2.0",
                    "id": 9,
                    "method": "tools/call",
                    "params": {"name": name, "arguments": args},
                }
            )
            self.assertEqual(res["error"]["code"], -32602, (name, args, res))

        outgoing = io.StringIO()
        oversize = ("{" + " " * (MAX_MESSAGE_BYTES + 10) + "}\n")
        server.serve(io.StringIO("not-json\n" + oversize + '{"jsonrpc":"2.0","id":7,"method":"ping"}\n'), outgoing)
        replies = [json.loads(line) for line in outgoing.getvalue().splitlines()]
        self.assertEqual([r["error"]["code"] if "error" in r else r["result"] for r in replies], [-32700, -32700, {}])

    def test_subprocess_stdio_round_trip(self) -> None:
        messages = [
            {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-11-25"}},
            {"jsonrpc": "2.0", "method": "notifications/initialized"},
            {"jsonrpc": "2.0", "id": 2, "method": "tools/call", "params": {"name": "catalog_overview"}},
            {
                "jsonrpc": "2.0",
                "id": "查询",
                "method": "tools/call",
                "params": {"name": "catalog_search_components", "arguments": {"query": "热力图"}},
            },
        ]
        proc = subprocess.run(
            [sys.executable, str(AI_TOOLS / "fluentqt_catalog_mcp.py"), "--project-root", str(PROJECT_ROOT)],
            input="\n".join(json.dumps(m, ensure_ascii=False) for m in messages) + "\n",
            encoding="utf-8",
            env={**os.environ, "PYTHONIOENCODING": "cp1252"},
            capture_output=True,
            timeout=10,
        )
        self.assertEqual(proc.returncode, 0, proc.stderr)
        replies = [json.loads(line) for line in proc.stdout.splitlines()]
        self.assertEqual([r["id"] for r in replies], [1, 2, "查询"])
        overview = parse_tool_json(replies[1]["result"])
        self.assertGreaterEqual(overview["counts"]["components"], 102)
        search_zh = parse_tool_json(replies[2]["result"])
        self.assertTrue(search_zh["results"], search_zh)
        self.assertEqual(search_zh["results"][0]["id"], "heat-map-chart")

    def test_overview_search_component_and_guidance(self) -> None:
        server = self.new_server()

        _, ov = self.call(server, "catalog_overview", {"include_patterns": True, "include_guides": True})
        self.assertEqual(ov["counts"]["components"], len(self.index.ai_catalog["components"]))
        self.assertTrue(all(ov["sources"].values()), ov["sources"])
        self.assertGreater(len(ov["application_patterns"]), 0)
        self.assertGreater(len(ov["selection_guides"]), 0)

        _, hm = self.call(server, "catalog_search_components", {"query": "heat map", "category": "charts"})
        self.assertEqual(hm["results"][0]["id"], "heat-map-chart")

        _, sp = self.call(
            server,
            "catalog_search_components",
            {"query": "perspective", "cmake_target": "FluentQt::Spatial", "python_only": True, "limit": 5},
        )
        self.assertTrue(any(item["id"] == "spatial-view" for item in sp["results"]))
        self.assertTrue(all(item["cpp"]["cmake_target"] == "FluentQt::Spatial" for item in sp["results"]))

        web_query = {"query": "WebView", "cmake_target": "FluentQt::WebBridge"}
        _, native = self.call(server, "catalog_search_components", web_query)
        self.assertEqual([item["id"] for item in native["results"]], ["web-view"])
        self.assertEqual(native["results"][0]["cpp"]["build_option"], "FLUENT_QT_BUILD_WEB_BRIDGE=ON")
        _, python = self.call(server, "catalog_search_components", {**web_query, "python_only": True})
        self.assertEqual(python["results"], [])

        for ident in ("heat-map-chart", "HeatMapChart", "fluent::charts::HeatMapChart"):
            raw, comp = self.call(server, "catalog_get_component", {"component": ident, "include_samples": True})
            self.assertFalse(raw.get("isError", False))
            self.assertEqual(comp["id"], "heat-map-chart")
            self.assertEqual(comp["accessibility"]["id"], "heat-map-chart")
            self.assertGreater(len(comp["playground_properties"]), 0)
            self.assertIn("api_summary", comp)
            self.assertIn("CoordinateMode", comp["api_summary"]["enums"])
            self.assertTrue(any(s["id"] == "heat-map-chart-interactive" and s["python_snippet"] for s in comp["samples"]))

        raw_missing, missing = self.call(server, "catalog_get_component", {"component": "HeatMapChrat"})
        self.assertTrue(raw_missing["isError"])
        self.assertIn("heat-map-chart", missing["suggestions"])

        _, all_g = self.call(server, "catalog_get_guidance", {})
        self.assertGreater(len(all_g["application_patterns"]), 0)
        _, pat = self.call(server, "catalog_get_guidance", {"pattern_id": all_g["application_patterns"][0]["id"]})
        self.assertIn("components", pat)
        _, gd = self.call(server, "catalog_get_guidance", {"guide_id": all_g["selection_guides"][0]["id"]})
        self.assertIn("candidates", gd)
        _, qg = self.call(server, "catalog_get_guidance", {"query": "overlay"})
        self.assertGreater(len(qg["selection_guides"]) + len(qg["integration_patterns"]), 0)
        raw_bad_g, _ = self.call(server, "catalog_get_guidance", {"guide_id": "nonexistent-guide"})
        self.assertTrue(raw_bad_g["isError"])

    def test_get_api_headers_support_types_inheritance_and_languages(self) -> None:
        server = self.new_server()

        _, api = self.call(
            server,
            "catalog_get_api",
            {"symbol": "HeatMapChart", "kinds": ["properties", "enums"], "language": "both"},
        )
        self.assertEqual(api["symbol"], "HeatMapChart")
        self.assertEqual(api["header"], "src/components/charts/HeatMapChart.h")
        self.assertTrue(api["python_binding"]["available"])
        self.assertIn("playground_defaults", api)
        self.assertTrue(all(m["kind"] in ("properties", "enums") for m in api["members"]))

        for support_sym in ("HeatMapModel", "HeatMapData", "Typography"):
            raw, sup = self.call(server, "catalog_get_api", {"symbol": support_sym, "language": "zh"})
            self.assertFalse(raw.get("isError", False), support_sym)
            self.assertEqual(sup["symbol"], support_sym)
            self.assertTrue(sup["python_binding"]["available"], support_sym)

        _, model_api = self.call(server, "catalog_get_api", {"symbol": "HeatMapModel", "filter": "setStdMatrix"})
        self.assertIn("setStdMatrix", model_api["python_binding"]["removed_in_typesystem"])

        _, line_api = self.call(
            server,
            "catalog_get_api",
            {"symbol": "LineChart", "include_inherited": True, "filter": "setModel", "language": "en"},
        )
        self.assertIn("fluent::charts::ChartView", line_api["inherited_fluent_bases"])
        self.assertTrue(
            any(m["name"] == "setModel" and m.get("declared_in") == "fluent::charts::ChartView" for m in line_api["members"])
        )

        _, limited = self.call(server, "catalog_get_api", {"symbol": "HeatMapChart", "limit": 3})
        self.assertEqual(len(limited["members"]), 3)
        self.assertTrue(limited["truncated"])

    def test_get_samples_and_truncation(self) -> None:
        server = self.new_server()
        _, one = self.call(
            server,
            "catalog_get_samples",
            {"sample_id": "heat-map-chart-interactive", "language": "both", "max_chars": 200},
        )
        self.assertEqual(one["total"], 1)
        sample = one["samples"][0]
        self.assertEqual(sample["component_id"], "heat-map-chart")
        self.assertLessEqual(len(sample["cpp_snippet"]), 200)
        self.assertTrue(sample["cpp_truncated"])
        self.assertIsNotNone(sample["python_snippet"])

        raw_miss, _ = self.call(server, "catalog_get_samples", {"sample_id": "does-not-exist"})
        self.assertTrue(raw_miss["isError"])

    def test_web_view_exposes_public_key_usage_instead_of_repeating_the_gallery_header(self) -> None:
        _, result = self.call(self.new_server(), "catalog_get_samples", {"component": "web-view", "language": "cpp"})
        samples = {sample["sample_id"]: sample for sample in result["samples"]}
        self.assertEqual(set(samples), {"web-view-page", "web-view-preview", "web-view-controls"})
        for sample in samples.values():
            self.assertFalse(sample["cpp_truncated"])
            code = sample["cpp_snippet"]
            self.assertIn("#include <FluentQt/WebBridge.h>", code)
            self.assertNotIn("FLUENT_QT_HAS_WEB_BRIDGE", code)
            self.assertNotIn("WebViewSample", code)
        self.assertIn("setHtml(", samples["web-view-page"]["cpp_snippet"])
        self.assertIn("setPreviewHtml(", samples["web-view-preview"]["cpp_snippet"])
        self.assertIn("messageReceived", samples["web-view-controls"]["cpp_snippet"])
        self.assertIn("postMessage(", samples["web-view-controls"]["cpp_snippet"])

    def test_button_auto_exclusive_uses_the_qt_spelling(self) -> None:
        for language in ("cpp", "python"):
            for member, expected in (("autoExclusive", True), ("isAutoExclusive", False)):
                with self.subTest(language=language, member=member):
                    result, _ = self.index.validate_usage(symbol="Button", language=language, members=[member])
                    self.assertEqual(result["valid"], expected)

    def test_standalone_skill_zip_starts_its_own_catalog_and_templates(self) -> None:
        from package_fluentqt_skill import build_skill_package

        with tempfile.TemporaryDirectory() as folder:
            dest = Path(folder)
            with zipfile.ZipFile(build_skill_package(PROJECT_ROOT, dest)) as archive:
                archive.extractall(dest)
            root = dest / "build-fluentqt-gui"
            messages = [
                {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-06-18"}},
                {"jsonrpc": "2.0", "method": "notifications/initialized"},
                {"jsonrpc": "2.0", "id": 2, "method": "tools/call", "params": {"name": "catalog_overview"}},
                {"jsonrpc": "2.0", "id": 3, "method": "tools/call", "params": {"name": "catalog_get_blocks", "arguments": {"block_id": "log-console"}}},
                {"jsonrpc": "2.0", "id": 4, "method": "tools/call", "params": {"name": "catalog_search_components", "arguments": {"query": "热力图"}}},
            ]
            proc = subprocess.run(
                [sys.executable, "-I", str(root / "tools/ai/fluentqt_catalog_mcp.py"), "--catalog",
                 str(root / "assets/fluentqt-ai-catalog.json")], cwd=dest, encoding="utf-8", capture_output=True,
                input="\n".join(map(json.dumps, messages)) + "\n", timeout=15, check=True,
            )
            init, overview, block, search = [json.loads(line)["result"] for line in proc.stdout.splitlines()]
            self.assertIn("serverInfo", init)
            self.assertTrue(parse_tool_json(overview)["sources"]["blocks_manifest"])
            self.assertFalse(block.get("isError"), block)
            self.assertIn("log-console", block["content"][0]["text"])
            self.assertEqual(parse_tool_json(search)["results"][0]["id"], "heat-map-chart")

    def test_validate_usage_cpp_and_python_contracts(self) -> None:
        server = self.new_server()

        _, ok_cpp = self.call(
            server,
            "catalog_validate_usage",
            {
                "symbol": "HeatMapChart",
                "language": "cpp",
                "properties": {
                    "title": "Thermal plate",
                    "colorScale": "Viridis",
                    "colorBarVisible": True,
                    "enabled": True,
                },
                "members": ["setModel", "setVisibleRegion", "show"],
                "enum_values": {"CoordinateMode": "Cartesian", "ColorScale": "CoolWarm"},
            },
        )
        self.assertTrue(ok_cpp["valid"], ok_cpp)
        self.assertFalse(ok_cpp["partial"])

        _, bad_cpp = self.call(
            server,
            "catalog_validate_usage",
            {
                "symbol": "HeatMapChart",
                "language": "cpp",
                "properties": {
                    "bogusProp": 1,
                    "zoomed": True,
                    "colorBarVisible": "yes",
                    "colorScale": "Rainbow",
                },
                "members": ["setModelMissing"],
                "enum_values": {"CoordinateMode": "Polar", "MissingEnum": "Foo"},
            },
        )
        self.assertFalse(bad_cpp["valid"])
        kinds = {err["kind"] for err in bad_cpp["errors"]}
        self.assertEqual(
            kinds,
            {
                "unknown_property",
                "read_only_property",
                "invalid_property_type",
                "invalid_enum_value",
                "unknown_member",
                "unknown_enum",
            },
        )

        # HeatMapModel::setStdMatrix: valid in C++, removed in Python typesystem.
        _, ok_std = self.call(
            server,
            "catalog_validate_usage",
            {"symbol": "HeatMapModel", "language": "cpp", "members": ["setStdMatrix"]},
        )
        self.assertTrue(ok_std["valid"], ok_std)

        _, bad_std_py = self.call(
            server,
            "catalog_validate_usage",
            {"symbol": "HeatMapModel", "language": "python", "members": ["setStdMatrix"]},
        )
        self.assertFalse(bad_std_py["valid"])
        self.assertEqual(bad_std_py["errors"][0]["kind"], "removed_in_python_binding")
        self.assertTrue(
            any(s in bad_std_py["errors"][0]["suggestions"] for s in ("setMatrix", "setValues"))
        )

        # HeatMapModel::setMatrix & HeatMapChart::cellAt (<add-function> replacement) pass in Python.
        _, ok_mat_py = self.call(
            server,
            "catalog_validate_usage",
            {"symbol": "HeatMapModel", "language": "python", "members": ["setMatrix"]},
        )
        self.assertTrue(ok_mat_py["valid"], ok_mat_py)
        self.assertEqual(ok_mat_py["checked"]["members"]["setMatrix"]["binding_status"], "cpp_header_not_removed")

        _, ok_cell_py = self.call(
            server,
            "catalog_validate_usage",
            {"symbol": "HeatMapChart", "language": "python", "members": ["cellAt"]},
        )
        self.assertTrue(ok_cell_py["valid"], ok_cell_py)

        # Inherited ChartView members validate on LineChart for both C++ and Python.
        for lang in ("cpp", "python"):
            _, ok_line = self.call(
                server,
                "catalog_validate_usage",
                {"symbol": "LineChart", "language": lang, "members": ["setModel", "model"]},
            )
            self.assertTrue(ok_line["valid"], (lang, ok_line))

    def test_standalone_catalog_mode_degrades_honestly(self) -> None:
        with tempfile.TemporaryDirectory() as tmpdir:
            copy_path = Path(tmpdir) / "fluentqt-ai-catalog.json"
            shutil.copyfile(PROJECT_ROOT / "docs/ai/generated/fluentqt-ai-catalog.json", copy_path)
            standalone_server = CatalogMcpServer(CatalogIndex(catalog_path=copy_path))
            self.assertIsNotNone(
                standalone_server.handle(
                    {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-11-25"}}
                )
            )
            standalone_server.handle({"jsonrpc": "2.0", "method": "notifications/initialized"})

            _, ov = self.call(standalone_server, "catalog_overview", {})
            _, search = self.call(standalone_server, "catalog_search_components", {"query": "热力图"})
            self.assertEqual(search["results"][0]["name_zh"], "热力图")
            _, setting = self.call(standalone_server, "catalog_get_component", {"component": "设置分组"})
            self.assertEqual(setting["id"], "setting-group")
            self.assertTrue(ov["sources"]["ai_catalog"])
            self.assertFalse(ov["sources"]["public_headers"])

            _, srch = self.call(standalone_server, "catalog_search_components", {"query": "button"})
            self.assertGreater(srch["total"], 0)

            _, comp = self.call(standalone_server, "catalog_get_component", {"component": "button"})
            self.assertEqual(comp["id"], "button")

            _, samp = self.call(standalone_server, "catalog_get_samples", {"component": "button", "language": "cpp"})
            self.assertGreater(samp["total"], 0)

            raw_api, err_api = self.call(standalone_server, "catalog_get_api", {"symbol": "Button"})
            self.assertTrue(raw_api["isError"])
            self.assertIn("--project-root", err_api["error"])

            _, val = self.call(
                standalone_server,
                "catalog_validate_usage",
                {"symbol": "HeatMapChart", "language": "python", "properties": {"title": "Test"}},
            )
            self.assertTrue(val["partial"])
            self.assertEqual(val["warnings"][0]["kind"], "missing_headers")

            raw_blk, err_blk = self.call(standalone_server, "catalog_get_blocks", {})
            self.assertTrue(raw_blk["isError"])
            self.assertIn("--project-root", err_blk["error"])

    def test_get_blocks_lists_filters_renders_and_truncates(self) -> None:
        server = self.new_server()

        _, ov = self.call(server, "catalog_overview", {})
        self.assertTrue(ov["sources"]["blocks_manifest"])
        self.assertEqual(ov["counts"]["blocks"], 6)

        _, all_blocks = self.call(server, "catalog_get_blocks", {})
        self.assertEqual(all_blocks["count"], 6)

        _, analytics = self.call(server, "catalog_get_blocks", {"category": "analytics"})
        self.assertEqual([b["id"] for b in analytics["blocks"]], ["telemetry-monitor"])

        _, heatmap_q = self.call(server, "catalog_get_blocks", {"query": "heatmap"})
        self.assertEqual([b["id"] for b in heatmap_q["blocks"]], ["telemetry-monitor"])

        _, details = self.call(
            server,
            "catalog_get_blocks",
            {
                "block_id": "settings-page",
                "language": "cpp",
                "include_files": True,
                "namespace": "acme::ui",
                "class_prefix": "Acme",
                "include_prefix": "ui/pages",
            },
        )
        self.assertFalse(details["truncated"])
        cpp = details["variants"]["cpp"]
        self.assertEqual(cpp["class_name"], "AcmeSettingsPage")
        self.assertEqual(cpp["files"], ["AcmeSettingsPage.cpp", "AcmeSettingsPage.h"])
        rendered = {f["path"]: f["content"] for f in cpp["rendered_files"]}
        self.assertIn("namespace acme::ui", rendered["AcmeSettingsPage.h"])
        self.assertIn('#include "ui/pages/AcmeSettingsPage.h"', rendered["AcmeSettingsPage.cpp"])

        _, clipped = self.call(
            server,
            "catalog_get_blocks",
            {
                "block_id": "settings-page",
                "language": "both",
                "include_files": True,
                "max_chars": 200,
            },
        )
        self.assertTrue(clipped["truncated"])
        total_len = sum(
            len(f["content"])
            for v in clipped["variants"].values()
            for f in v["rendered_files"]
        )
        self.assertLessEqual(total_len, 200)

        raw_unknown, err_unknown = self.call(server, "catalog_get_blocks", {"block_id": "does-not-exist"})
        self.assertTrue(raw_unknown["isError"])
        self.assertIn("settings-page", err_unknown["available_blocks"])


if __name__ == "__main__":
    unittest.main()
