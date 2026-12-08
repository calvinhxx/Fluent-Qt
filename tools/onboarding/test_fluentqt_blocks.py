#!/usr/bin/env python3
"""Unit and CLI tests for the FluentQt source block registry (fluentqt blocks/add)."""

from __future__ import annotations

import compileall
from contextlib import contextmanager
import importlib.util
import json
from pathlib import Path
import re
import runpy
import subprocess
import sys
import tempfile
import unittest
from unittest import mock


ONBOARDING_DIR = Path(__file__).resolve().parent
PROJECT_ROOT = ONBOARDING_DIR.parents[1]
SCRIPT = ONBOARDING_DIR / "fluentqt_blocks.py"
LAUNCHER = ONBOARDING_DIR / "fluentqt"
SCHEMA_PATH = ONBOARDING_DIR / "block-report.schema.json"
MANIFEST_PATH = ONBOARDING_DIR / "blocks" / "manifest.json"
AI_CATALOG_PATH = PROJECT_ROOT / "docs/ai/generated/fluentqt-ai-catalog.json"

SPEC = importlib.util.spec_from_file_location("fluentqt_blocks", SCRIPT)
assert SPEC is not None and SPEC.loader is not None
MODULE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)


@contextmanager
def fixture_symlink(path: Path, target: Path):
    try:
        path.symlink_to(target, target_is_directory=target.is_dir())
    except OSError as error:
        if getattr(error, "winerror", None) != 1314:
            raise
        # Without the Windows symlink privilege, exercise the same rejection with a marked fixture.
        if target.is_dir():
            path.mkdir()
        else:
            path.touch()
        is_symlink = Path.is_symlink
        with mock.patch.object(Path, "is_symlink", lambda entry: entry == path or is_symlink(entry)):
            yield
    else:
        yield


class FluentQtBlocksTest(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)

    def tearDown(self) -> None:
        self.temporary.cleanup()

    def assert_matches_schema(self, report: dict) -> None:
        schema = json.loads(SCHEMA_PATH.read_text(encoding="utf-8"))
        required = set(schema["required"])
        self.assertEqual(set(report.keys()), required)
        self.assertEqual(report["schema_version"], 1)
        self.assertTrue(isinstance(report["blocks_version"], str) and report["blocks_version"])
        self.assertIn(report["status"], schema["properties"]["status"]["enum"])
        self.assertIn(report["language"], schema["properties"]["language"]["enum"])
        self.assertRegex(report["class_prefix"], schema["properties"]["class_prefix"]["pattern"])
        for list_key in ("files", "components"):
            vals = report[list_key]
            self.assertGreaterEqual(len(vals), 1)
            self.assertEqual(len(vals), len(set(vals)))
        self.assertEqual(report["files"], sorted(report["files"]))
        self.assertEqual(report["overwritten"], sorted(set(report["overwritten"])))
        self.assertGreaterEqual(len(report["next_steps"]), 1)

    def test_manifest_integrity_and_catalog_component_ids(self) -> None:
        manifest = MODULE.load_manifest(MANIFEST_PATH)
        blocks = manifest["blocks"]
        expected = {
            "settings-page",
            "auth-sign-in",
            "telemetry-monitor",
            "log-console",
            "ai-chat-workspace",
            "empty-error-state",
        }
        self.assertEqual(set(blocks.keys()), expected)

        catalog = json.loads(AI_CATALOG_PATH.read_text(encoding="utf-8"))
        valid_ids = {item["id"] for item in catalog["components"]}

        for block_id, definition in blocks.items():
            self.assertEqual(set(definition["variants"].keys()), {"cpp", "pyside6"}, block_id)
            self.assertTrue(definition["components"], block_id)
            for component_id in definition["components"]:
                self.assertIn(
                    component_id,
                    valid_ids,
                    f"{block_id} references unknown AI catalog component ID {component_id!r}",
                )

    def test_failed_batch_restores_contents_and_modes(self) -> None:
        destination = self.root / "output"
        destination.mkdir()
        original = destination / "SettingsPage.cpp"
        other = destination / "SettingsPage.h"
        original.write_text("original source")
        other.write_text("original header")
        original.chmod(0o640)
        original_mode = original.stat().st_mode
        real_replace = MODULE.os.replace

        def fail_second_file(source, target):
            if Path(target) == other.resolve() and Path(source).name.startswith("new-"):
                raise OSError("simulated write error")
            return real_replace(source, target)

        with mock.patch.object(MODULE.os, "replace", side_effect=fail_second_file):
            with self.assertRaisesRegex(OSError, "simulated write error"):
                MODULE.add_block(block_id="settings-page", target=destination, force=True)
        self.assertEqual(original.read_text(), "original source")
        self.assertEqual(other.read_text(), "original header")
        self.assertEqual(original.stat().st_mode, original_mode)
        self.assertEqual(set(destination.iterdir()), {original, other})
        MODULE.add_block(block_id="settings-page", target=destination, force=True)
        self.assertEqual(original.stat().st_mode, original_mode)
        self.assertIn("SettingsPage", other.read_text())

    @unittest.skipUnless(importlib.util.find_spec("fluentqt"), "requires the built PySide6 binding")
    def test_settings_page_can_be_opened_and_closed_repeatedly(self) -> None:
        import gc
        from PySide6.QtWidgets import QApplication
        from fluentqt import SettingGroup

        app = QApplication.instance() or QApplication([])
        MODULE.add_block(block_id="settings-page", target=self.root, language="pyside6")
        page_type = runpy.run_path(str(self.root / "settings_page.py"))["SettingsPage"]
        for _ in range(2):
            page = page_type()
            page.show()
            app.processEvents()
            self.assertEqual([group.count() for group in page.findChildren(SettingGroup)], [2, 2])
            page.close()
            del page
            gc.collect()
            app.processEvents()

    @unittest.skipUnless(importlib.util.find_spec("fluentqt"), "requires the built PySide6 binding")
    def test_log_console_keeps_retained_selection_across_multiline_eviction(self) -> None:
        from PySide6.QtWidgets import QApplication

        app = QApplication.instance() or QApplication([])
        MODULE.add_block(block_id="log-console", target=self.root, language="pyside6")
        template = runpy.run_path(str(self.root / "log_console_panel.py"))
        panel = template["LogConsolePanel"]()
        level = template["LogLevel"]
        panel.follow_switch.setIsOn(False)
        panel.set_max_entries(3)
        panel.append_entry(level.INFO, "first 🌐\nsecond line", "1")
        panel.append_entry(level.WARNING, "keep this", "2")
        panel.append_entry(level.INFO, "third", "3")
        cursor = panel.log_view.textCursor()
        self.assertFalse(cursor.document().isUndoRedoEnabled())
        selected = cursor.document().find("keep this")
        panel.log_view.setTextCursor(selected)
        panel.append_entry(level.ERROR, "fourth", "4")
        self.assertEqual(panel.log_view.textCursor().selectedText(), "keep this")
        self.assertEqual(panel.log_view.toPlainText(), panel.filtered_text())
        self.assertEqual(panel.visible_entry_count(), 3)
        panel.set_filter_text("keep")
        panel.append_entry(level.INFO, "ignored", "5")
        self.assertEqual(panel.visible_entry_count(), 0)
        self.assertEqual(panel.log_view.toPlainText(), "")
        panel.append_entry(level.INFO, "keep again", "6")
        self.assertEqual(panel.log_view.toPlainText(), panel.filtered_text())
        panel.set_filter_text("")
        panel.set_max_entries(1)
        self.assertEqual(panel.log_view.toPlainText(), panel.filtered_text())
        self.assertEqual(panel.visible_entry_count(), 1)
        panel.close()
        app.processEvents()

    def test_all_blocks_render_without_placeholders_or_absolute_paths(self) -> None:
        blocks = MODULE.list_blocks(manifest_path=MANIFEST_PATH)
        configs = [
            ("default", "app_ui", "", ""),
            ("prefixed", "acme::ui", "Acme", "ui/pages"),
        ]
        for entry in blocks:
            block_id = entry["id"]
            for language in ("cpp", "pyside6"):
                for tag, namespace, prefix, inc_prefix in configs:
                    with self.subTest(block=block_id, language=language, tag=tag):
                        target = self.root / f"{block_id}-{language}-{tag}"
                        report = MODULE.add_block(
                            block_id=block_id,
                            target=target,
                            language=language,
                            namespace=namespace,
                            class_prefix=prefix,
                            include_prefix=inc_prefix,
                        )
                        self.assertEqual(report["status"], "added")
                        self.assertEqual(report["overwritten"], [])
                        self.assert_matches_schema(report)

                        for rel in report["files"]:
                            out_file = target / rel
                            self.assertTrue(out_file.is_file(), out_file)
                            text = out_file.read_text(encoding="utf-8")
                            self.assertNotRegex(text, MODULE.PLACEHOLDER)
                            self.assertNotIn(str(target), text)
                            self.assertNotIn(str(target.resolve()), text)

                        if language == "cpp":
                            cpp_files = [rel for rel in report["files"] if rel.endswith(".cpp")]
                            self.assertEqual(len(cpp_files), 1)
                            cpp_text = (target / cpp_files[0]).read_text(encoding="utf-8")
                            expected_header = (
                                f"ui/pages/{prefix}" if inc_prefix else prefix
                            )
                            self.assertIn(f'#include "{expected_header}', cpp_text)
                        else:
                            self.assertTrue(compileall.compile_dir(target, quiet=1))

    def test_dry_run_and_overwrite_protection(self) -> None:
        target = self.root / "app-pages"
        planned = MODULE.add_block(
            block_id="settings-page",
            target=target,
            language="cpp",
            dry_run=True,
        )
        self.assertEqual(planned["status"], "planned")
        self.assertEqual(planned["overwritten"], [])
        self.assert_matches_schema(planned)
        self.assertFalse(target.exists())

        # Pre-create ONLY the second alphabetical file (.h comes after .cpp, so pre-create .h)
        # to ensure atomic preflight stops before writing SettingsPage.cpp.
        target.mkdir(parents=True)
        existing_h = target / "SettingsPage.h"
        existing_h.write_text("// user customized\n", encoding="utf-8")

        with self.assertRaisesRegex(MODULE.BlockError, "without --force"):
            MODULE.add_block(
                block_id="settings-page",
                target=target,
                language="cpp",
                force=False,
            )
        self.assertEqual(existing_h.read_text(encoding="utf-8"), "// user customized\n")
        self.assertFalse((target / "SettingsPage.cpp").exists())

        planned_force = MODULE.add_block(
            block_id="settings-page",
            target=target,
            language="cpp",
            dry_run=True,
            force=True,
        )
        self.assertEqual(planned_force["overwritten"], ["SettingsPage.h"])
        self.assertEqual(existing_h.read_text(encoding="utf-8"), "// user customized\n")

        applied = MODULE.add_block(
            block_id="settings-page",
            target=target,
            language="cpp",
            force=True,
        )
        self.assertEqual(applied["status"], "added")
        self.assertEqual(applied["overwritten"], ["SettingsPage.h"])
        self.assertIn("FluentQt block: settings-page", existing_h.read_text(encoding="utf-8"))
        self.assertTrue((target / "SettingsPage.cpp").is_file())

    def test_invalid_inputs_and_safety_guards(self) -> None:
        target = self.root / "safe-out"

        with self.assertRaisesRegex(MODULE.BlockError, "Unknown block"):
            MODULE.add_block(block_id="non-existent-block", target=target)

        for bad_ns in ("", "bad::123", "class", "foo::namespace"):
            with self.subTest(namespace=bad_ns):
                with self.assertRaises(MODULE.BlockError):
                    MODULE.add_block(
                        block_id="settings-page",
                        target=target,
                        language="cpp",
                        namespace=bad_ns,
                    )

        for bad_prefix in ("lower", "1Bad", "Bad-Name", "True"):
            with self.subTest(class_prefix=bad_prefix):
                with self.assertRaises(MODULE.BlockError):
                    MODULE.add_block(
                        block_id="settings-page",
                        target=target,
                        class_prefix=bad_prefix,
                    )

        for bad_inc in ("../up", "/abs/path", 'bad"quote', "win\\sep", "a<b>c", "a//b", "@NS@"):
            with self.subTest(include_prefix=bad_inc):
                with self.assertRaises(MODULE.BlockError):
                    MODULE.add_block(
                        block_id="settings-page",
                        target=target,
                        include_prefix=bad_inc,
                    )

        existing_file = self.root / "not-a-dir"
        existing_file.write_text("file", encoding="utf-8")
        with self.assertRaisesRegex(MODULE.BlockError, "not a directory"):
            MODULE.add_block(block_id="settings-page", target=existing_file)

        # Symlink inside custom template root is rejected.
        custom_root = self.root / "custom-blocks"
        variant_dir = custom_root / "custom" / "cpp"
        variant_dir.mkdir(parents=True)
        real_tpl = self.root / "outside.txt"
        real_tpl.write_text("hi", encoding="utf-8")
        custom_manifest = custom_root / "manifest.json"
        custom_manifest.write_text(
            json.dumps(
                {
                    "schema_version": 1,
                    "blocks": {
                        "custom": {
                            "title": "Custom",
                            "category": "forms",
                            "summary": "Custom block",
                            "components": ["button"],
                            "variants": {
                                "cpp": {
                                    "directory": "custom/cpp",
                                    "class_name": "@CLASS_PREFIX@Sample",
                                    "cmake_targets": ["FluentQt::FluentQt"],
                                    "next_steps": ["Step 1"],
                                }
                            },
                        }
                    },
                }
            ),
            encoding="utf-8",
        )
        with fixture_symlink(variant_dir / "Sample.h.in", real_tpl), self.assertRaisesRegex(MODULE.BlockError, "symlink"):
            MODULE.add_block(
                block_id="custom",
                target=self.root / "sym-out",
                blocks_root=custom_root,
                manifest_path=custom_manifest,
            )

        # Unresolved placeholder in custom template is rejected.
        (variant_dir / "Sample.h.in").unlink()
        (variant_dir / "Sample.h.in").write_text("class @UNKNOWN_TOKEN@ {};\n", encoding="utf-8")
        with self.assertRaisesRegex(MODULE.BlockError, "Unresolved block placeholder"):
            MODULE.add_block(
                block_id="custom",
                target=self.root / "bad-ph-out",
                blocks_root=custom_root,
                manifest_path=custom_manifest,
            )

        # Symlink inside target directory is rejected.
        escape_dest = self.root / "escape-target"
        escape_dest.mkdir()
        outside_dir = self.root / "outside-dir"
        outside_dir.mkdir()
        (variant_dir / "Sample.h.in").unlink()
        sub_tpl = variant_dir / "sub"
        sub_tpl.mkdir()
        (sub_tpl / "Sample.h.in").write_text("// ok\n", encoding="utf-8")
        with fixture_symlink(escape_dest / "sub", outside_dir), self.assertRaisesRegex(MODULE.BlockError, "symlink"):
            MODULE.add_block(
                block_id="custom",
                target=escape_dest,
                blocks_root=custom_root,
                manifest_path=custom_manifest,
            )

    def test_portable_launcher_cli_subcommands(self) -> None:
        help_res = subprocess.run(
            [sys.executable, str(LAUNCHER), "--help"],
            check=False,
            capture_output=True,
            text=True,
        )
        self.assertEqual(help_res.returncode, 0, help_res.stderr)
        self.assertIn("blocks", help_res.stdout)
        self.assertIn("add", help_res.stdout)

        list_res = subprocess.run(
            [sys.executable, str(LAUNCHER), "blocks", "--format", "json"],
            check=False,
            capture_output=True,
            text=True,
        )
        self.assertEqual(list_res.returncode, 0, list_res.stderr)
        listed = json.loads(list_res.stdout)
        self.assertEqual(listed["count"], 6)

        show_res = subprocess.run(
            [
                sys.executable,
                str(LAUNCHER),
                "blocks",
                "show",
                "auth-sign-in",
                "--include-files",
                "--format",
                "json",
            ],
            check=False,
            capture_output=True,
            text=True,
        )
        self.assertEqual(show_res.returncode, 0, show_res.stderr)
        shown = json.loads(show_res.stdout)
        self.assertEqual(shown["id"], "auth-sign-in")
        self.assertTrue(shown["variants"]["cpp"]["rendered_files"])

        dest = self.root / "cli-added"
        add_res = subprocess.run(
            [
                sys.executable,
                str(LAUNCHER),
                "add",
                "settings-page",
                str(dest),
                "--language",
                "cpp",
                "--format",
                "json",
            ],
            check=False,
            capture_output=True,
            text=True,
        )
        self.assertEqual(add_res.returncode, 0, add_res.stderr)
        report = json.loads(add_res.stdout)
        self.assertEqual(report["status"], "added")
        self.assert_matches_schema(report)
        self.assertTrue((dest / "SettingsPage.h").is_file())
        self.assertTrue((dest / "SettingsPage.cpp").is_file())

        # Adding again without --force should return exit code 1 + JSON error.
        conflict_res = subprocess.run(
            [
                sys.executable,
                str(LAUNCHER),
                "add",
                "settings-page",
                str(dest),
                "--language",
                "cpp",
                "--format",
                "json",
            ],
            check=False,
            capture_output=True,
            text=True,
        )
        self.assertEqual(conflict_res.returncode, 1)
        self.assertIn("--force", json.loads(conflict_res.stdout)["error"])


if __name__ == "__main__":
    unittest.main()
