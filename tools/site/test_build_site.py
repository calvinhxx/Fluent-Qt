#!/usr/bin/env python3
"""Regressions for automatic website generation, cache reuse and publication."""

from contextlib import redirect_stdout
import io
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import build_site
from docs_i18n import EXTRA_LOCALE_KEYS
import generate_component_previews as previews
from site_locales import LOCALES


class SiteArtifactTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.site = self.root / "site"
        self.files = (
            ".nojekyll",
            *(loc.output_relative for loc in LOCALES),
            *(f"{loc.url_prefix}api/index.html" for loc in LOCALES),
            *(f"{loc.url_prefix}api/foundation/index.html" for loc in LOCALES),
            "api/catalog.json",
            *(f"{loc.url_prefix}api/button/index.html" for loc in LOCALES),
            "sitemap.xml",
            *(f"{loc.url_prefix}api/releases/index.html" for loc in LOCALES),
            *(f"{loc.url_prefix}api/roadmap/index.html" for loc in LOCALES),
            *(f"api/playground-i18n/{lang}.json" for lang in EXTRA_LOCALE_KEYS),
            *(f"studio/locales/{lang}.json" for lang in EXTRA_LOCALE_KEYS),
            "studio/index.html",
            "field-condition.mjs",
            "preview-share.mjs",
            "preview-share.css",
            "studio/studio.js",
            "studio/studio-core.mjs",
            "studio/studio-metadata.mjs",
            "studio/studio-ai.mjs",
            "studio/studio-ai-prompt.mjs",
            "studio/studio-media.mjs",
            "studio/studio-heatmap.mjs",
            "studio/studio-locale.mjs",
            "studio/studio-ai-sdk.mjs",
            "studio/studio.css",
            "assets/component-previews/manifest.json",
            "assets/component-previews/button/light.png",
        )
        for name in self.files:
            path = self.site / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("current " + name, encoding="utf-8")
        for relative, canonical in build_site.COPIED_ASSETS.items():
            source = self.root / canonical
            source.parent.mkdir(parents=True, exist_ok=True)
            source.write_bytes(b"canonical artwork " + canonical.encode())
        build_site.copy_assets(self.site, self.root)
        self.receipt = {"schema_version": 1, "commit": "current-sha", "files": build_site.checksums(self.site)}
        (self.site / build_site.RECEIPT).write_text(json.dumps(self.receipt), encoding="utf-8")

    def test_artifact_must_match_commit_and_all_contents(self):
        build_site.verify(self.site, "current-sha")
        with self.assertRaisesRegex(ValueError, "requested commit"):
            build_site.verify(self.site, "older-sha")
        image = self.site / self.files[-1]
        image.write_bytes(b"old or corrupted screenshot")
        with self.assertRaisesRegex(ValueError, "contents differ"):
            build_site.verify(self.site, "current-sha")

    def test_missing_file_is_rejected(self):
        (self.site / "api/button/index.html").unlink()
        with self.assertRaisesRegex(ValueError, "contents differ"):
            build_site.verify(self.site, "current-sha")

    def test_extra_file_is_rejected(self):
        (self.site / "extra.html").write_text("unexpected page", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "contents differ"):
            build_site.verify(self.site, "current-sha")

    def test_symlink_cannot_replace_a_verified_file(self):
        path = self.site / "index.html"
        path.unlink()
        target = self.root / "outside.html"
        target.write_text("current index.html", encoding="utf-8")
        try:
            path.symlink_to(target)
        except OSError as error:
            # Windows grants symlink creation only with Developer Mode or elevation.
            self.skipTest(f"symlinks are unavailable: {error}")
        with self.assertRaisesRegex(ValueError, "symlinks"):
            build_site.verify(self.site, "current-sha")

    def test_staging_removes_retired_documents_and_previews(self):
        (self.site / "assets/app-icon.png").write_bytes(b"stale local duplicate")
        for name in ("api/retired/index.html", "zh-CN/api/retired/index.html", "ja/api/retired/index.html",
                     "api/playground-i18n/stale.json", "studio/locales/stale.json",
                     "assets/component-previews/retired/light.png", "gallery/local-only.wasm"):
            path = self.site / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("obsolete", encoding="utf-8")
        manifest = {"input_digest": "digest", "images": [{"path": self.files[-1]}]}
        pages = {name for name in self.files if name.endswith(".html") or name.startswith("api/playground-i18n/")}
        output = self.root / "build/site-pages"
        with patch.object(build_site, "ROOT", self.root), \
             patch.object(build_site, "validated_manifest", return_value=manifest):
            build_site.stage(output, "current-sha", pages)
            build_site.stage(output, "current-sha", pages)  # Repeat builds replace only their own artifact.
            with self.assertRaisesRegex(ValueError, "Missing generated website files"):
                build_site.stage(output, "current-sha", pages | {"ja/api/missing/index.html"})
            with self.assertRaisesRegex(ValueError, "separate"):
                build_site.stage(self.site, "current-sha", pages)
        build_site.verify(output, "current-sha")
        self.assertFalse((output / "api/retired").exists())
        self.assertFalse((output / "ja/api/retired").exists())
        self.assertFalse((output / "api/playground-i18n/stale.json").exists())
        self.assertTrue((output / "api/playground-i18n/ja.json").exists())
        self.assertFalse((output / "studio/locales/stale.json").exists())
        self.assertTrue((output / "studio/locales/ja.json").exists())
        self.assertFalse((output / "assets/component-previews/retired").exists())
        self.assertFalse((output / "gallery").exists())
        self.assertTrue((output / ".nojekyll").exists())
        self.assertTrue((self.site / "api/retired/index.html").exists())
        for relative, canonical in build_site.COPIED_ASSETS.items():
            self.assertEqual((output / relative).read_bytes(), (self.root / canonical).read_bytes())


class SiteGenerationTest(unittest.TestCase):
    def invoke(self, *arguments):
        return patch("sys.argv", ["build_site.py", *arguments])

    def test_explicit_gallery_rebuild_invalidates_local_capture_reuse(self):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "gallery"
            executable.write_bytes(b"first Qt kit")
            manifest = {"binary_sha256": hashlib.sha256(executable.read_bytes()).hexdigest()}
            with patch.object(build_site, "validated_manifest", return_value=manifest):
                self.assertTrue(build_site.current_previews(executable))
                executable.write_bytes(b"rebuilt with another Qt kit")
                self.assertFalse(build_site.current_previews(executable))
                executable.unlink()
                self.assertFalse(build_site.current_previews(executable))

    def test_source_and_recipe_edits_invalidate_previews(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "Button.cpp"
            source.write_text("old rendering", encoding="utf-8")
            recipe = [{"id": "button", "previews": [{"sample": "basic", "id": "basic"}]}]
            with patch.object(previews, "ROOT", root), \
                 patch.object(previews, "capture_inputs", return_value=["Button.cpp"]), \
                 patch.object(previews, "config", return_value=recipe):
                before = previews.capture_digest()
                source.write_text("new rendering", encoding="utf-8")
                self.assertNotEqual(before, previews.capture_digest())
                before = previews.capture_digest()
                recipe[0]["previews"][0]["sample"] = "another"
                self.assertNotEqual(before, previews.capture_digest())

    def test_real_input_discovery_covers_bootstrap_headers_and_capture_configuration(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            sources = (
                "CMakeLists.txt", "CMakePresets.json", "resources.qrc",
                "tools/site/generate_component_previews.py", "tools/site/generate_playgrounds.py",
                "tools/gallery/artwork/navigation/Stepper.svg", ".github/workflows/ci-site.yml",
                ".github/scripts/install-linux-dependencies.sh",
                "src/components/basicinput/Button.cpp", "app/main.cpp",
                "app/platform/desktop/GalleryApplication.cpp", "app/view/widgets/GallerySampleCard.h",
                "app/view/support/GalleryStyleSupport.h", "include/FluentQt/BasicInput.h",
                "support/spatial/SpatialTextureHost.cpp", "support/spatial/SpatialTextureHost.h",
                "support/spatial/shaders/spatial_rhi.qrc",
            )
            for name in sources:
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("original", encoding="utf-8")
            recipe = [{"id": "button", "previews": [{"id": "basic", "sample": "basic"}]}]
            with patch.object(previews, "ROOT", root), patch.object(previews, "config", return_value=recipe):
                original = previews.capture_digest()
                for name in sources:
                    with self.subTest(path=name):
                        (root / name).write_text("changed", encoding="utf-8")
                        self.assertNotEqual(original, previews.capture_digest())
                        (root / name).write_text("original", encoding="utf-8")
                (root / "README.md").write_text("prose only", encoding="utf-8")
                self.assertEqual(original, previews.capture_digest())
                with patch.dict(os.environ, {"QT_VERSION": "6.9.3", "QT_SCALE_FACTOR": "2",
                                             "QT_QPA_PLATFORM": "xcb", "LIBGL_ALWAYS_SOFTWARE": "1"}):
                    original = previews.capture_digest()
                    for name, value in (("QT_VERSION", "6.10.0"), ("QT_SCALE_FACTOR", "1"),
                                        ("QT_QPA_PLATFORM", "cocoa"), ("LIBGL_ALWAYS_SOFTWARE", "0")):
                        with self.subTest(setting=name), patch.dict(os.environ, {name: value}):
                            self.assertNotEqual(original, previews.capture_digest())
                    with patch.dict(os.environ, {"DISPLAY": ":99"}):
                        self.assertEqual(original, previews.capture_digest())

    def test_generated_outputs_are_untracked_but_site_sources_remain(self):
        if not (build_site.ROOT / ".git").exists():
            self.skipTest("Git index migration is checked in the repository checkout")
        ignored_tracked = subprocess.check_output(
            ["git", "ls-files", "-ci", "--exclude-standard", "site"], cwd=build_site.ROOT, text=True)
        self.assertEqual(ignored_tracked.strip(), "", "Generated website files are still tracked")
        tracked = set(subprocess.check_output(
            ["git", "ls-files"], cwd=build_site.ROOT, text=True).splitlines())
        self.assertTrue({"site/404.html", "site/app/index.html", "site/api/catalog.json",
                         "site/api/component.js", "site/api/component.css",
                         "tools/site/index.template.html"}.issubset(tracked))

    def build(self, *arguments, current=True, failing=None):
        def run(*command):
            if "--output-manifest" in command:
                Path(command[-1]).write_text('["api/catalog.json"]', encoding="utf-8")
            if failing and failing in command:
                raise subprocess.CalledProcessError(1, command)
        with self.invoke(*arguments), patch.object(build_site, "current_previews", return_value=current), \
             patch.object(build_site, "run", side_effect=run) as runner, \
             patch.object(build_site, "stage") as self.stage, \
             patch.object(build_site.subprocess, "check_output", return_value="sha\n"), \
             redirect_stdout(io.StringIO()):
            try:
                build_site.main()
            finally:
                self.commands = [call.args for call in runner.call_args_list]

    def test_capture_retries_once_after_a_stall(self):
        recovered = [subprocess.TimeoutExpired("gallery", 60), subprocess.CompletedProcess([], 0, "ok", "")]
        crashed = subprocess.CompletedProcess([], 1, "", "crash")
        with tempfile.TemporaryDirectory() as directory, redirect_stdout(io.StringIO()):
            log = Path(directory) / "button-styles-light.log"
            with patch.object(previews.subprocess, "run", side_effect=recovered) as run:
                self.assertTrue(previews.run_capture(["gallery"], log))
            self.assertEqual(run.call_count, 2)
            with patch.object(previews.subprocess, "run", return_value=crashed) as run:
                self.assertFalse(previews.run_capture(["gallery"], log))
            self.assertEqual(run.call_count, 2)
            self.assertEqual(log.read_text(encoding="utf-8"), "crash")

    def test_fresh_previews_skip_native_capture_but_regenerate_documents(self):
        self.build()
        self.assertIn(("tools/site/generate_localized_site.py",), self.commands)
        self.assertEqual(self.commands[-1][:-1], ("tools/site/generate_api_reference.py", "--require-current-previews", "--output-manifest"))
        self.assertEqual(self.stage.call_args.args[-1], {"api/catalog.json"})
        self.assertFalse(any("tools/site/generate_component_previews.py" in command for command in self.commands))
        self.stage.assert_called_once()

    def test_catalogs_are_generated_before_checks_and_invalid_sources_still_fail(self):
        self.build()
        self.assertEqual(self.commands[:7], [
            ("tools/site/release_history.py",),
            ("tools/site/generate_playgrounds.py",),
            ("tools/site/generate_studio_metadata.py", "--check"),
            ("tools/ai/generate_ai_catalog.py", "--project-root", str(build_site.ROOT)),
            ("tools/site/generate_api_reference.py", "--catalog-only"),
            ("tools/ai/generate_ai_catalog.py", "--project-root", str(build_site.ROOT), "--check"),
            ("tools/site/generate_api_reference.py", "--check")])
        self.stage.assert_called_once()
        with self.assertRaises(subprocess.CalledProcessError):
            self.build(failing="tools/ai/generate_ai_catalog.py")
        self.stage.assert_not_called()

    def test_only_the_same_prepared_checkout_reuses_catalogs(self):
        with tempfile.TemporaryDirectory() as directory, patch.object(build_site, "catalog_digest") as digest:
            stamp = Path(directory) / "stamp"
            option = ("--catalog-stamp", str(stamp))
            digest.return_value = "prepared"
            self.build("--prepare", *option)
            preparation = self.commands
            self.assertEqual(len(preparation), 7)
            self.assertEqual(stamp.read_bytes(), build_site.CATALOG_STAMP + b"prepared")
            self.build(*option)
            self.assertNotIn(preparation[0], self.commands)
            self.stage.assert_called_once()
            digest.return_value = "modified"
            self.build(*option)
            self.assertEqual(self.commands[:7], preparation)
            stamp.unlink()
            self.build(*option)
            self.assertEqual(self.commands[:7], preparation)
            with self.assertRaises(subprocess.CalledProcessError):
                self.build("--prepare", *option, failing="tools/site/generate_playgrounds.py")
            self.assertFalse(stamp.exists())

    def test_failed_refresh_invalidates_an_existing_record(self):
        with tempfile.TemporaryDirectory() as directory, patch.object(
                build_site, "catalog_digest", return_value="ready"):
            stamp = Path(directory) / "nested" / "stamp"
            option = ("--catalog-stamp", str(stamp))
            self.build("--prepare", *option)
            with self.assertRaises(subprocess.CalledProcessError):
                self.build("--prepare", *option, failing="tools/site/generate_playgrounds.py")
            self.build(*option)
            self.assertIn(("tools/site/release_history.py",), self.commands)

    def test_unrelated_file_is_never_replaced_or_removed_as_a_stamp(self):
        with tempfile.TemporaryDirectory() as directory:
            stamp = Path(directory) / "other"
            stamp.write_bytes(b"keep this")
            self.build("--catalog-stamp", str(stamp))
            self.assertIn(("tools/site/release_history.py",), self.commands)
            with self.assertRaisesRegex(ValueError, "unrelated file"):
                self.build("--prepare", "--catalog-stamp", str(stamp))
            self.assertEqual(stamp.read_bytes(), b"keep this")
            with self.assertRaisesRegex(ValueError, "regular catalog stamp"):
                self.build("--catalog-stamp", directory)

    def test_catalog_digest_distinguishes_missing_and_empty_inputs(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            path = root / "input"
            with patch.object(build_site, "ROOT", root), patch.object(
                    build_site.subprocess, "check_output", return_value=b"input\0"):
                missing = build_site.catalog_digest("head")
                path.touch()
                self.assertNotEqual(missing, build_site.catalog_digest("head"))
                path.unlink()
                self.assertEqual(missing, build_site.catalog_digest("head"))
                path.mkdir()
                with self.assertRaisesRegex(ValueError, "regular catalog input"):
                    build_site.catalog_digest("head")

    def test_catalog_inputs_and_stamps_reject_symlinks(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source, alias = root / "source", root / "alias"
            source.write_bytes(b"unmodified")
            try:
                alias.symlink_to(source)
            except OSError as error:
                self.skipTest(f"symlinks are unavailable: {error}")
            with patch.object(build_site, "ROOT", root), patch.object(
                    build_site.subprocess, "check_output", return_value=b"alias\0"):
                with self.assertRaisesRegex(ValueError, "symlink"):
                    build_site.catalog_digest("head")
            with self.assertRaisesRegex(ValueError, "regular catalog stamp"):
                self.build("--prepare", "--catalog-stamp", str(alias))
            self.assertEqual(source.read_bytes(), b"unmodified")

    def test_catalog_digest_covers_checkout_and_generated_results(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source, catalog = root / "source", root / "catalog"
            source.write_bytes(b"first")
            catalog.write_bytes(b"ready")
            with patch.object(build_site, "ROOT", root), patch.object(
                    build_site.subprocess, "check_output", return_value=b"source\0catalog\0"):
                original = build_site.catalog_digest("first-commit")
                self.assertNotEqual(original, build_site.catalog_digest("second-commit"))
                for path in source, catalog:
                    data = path.read_bytes()
                    path.write_bytes(b"other")
                    self.assertNotEqual(original, build_site.catalog_digest("first-commit"))
                    path.write_bytes(data)

    def test_invalid_release_copy_stops_before_catalogs_or_page_generation(self):
        with self.assertRaises(subprocess.CalledProcessError):
            self.build(failing="tools/site/release_history.py")
        self.assertEqual(self.commands, [("tools/site/release_history.py",)])
        self.stage.assert_not_called()

    def test_failed_recapture_never_stages_a_stale_site(self):
        with self.assertRaises(subprocess.CalledProcessError):
            self.build("--gallery", "/tmp/current-gallery", current=False,
                       failing="tools/site/generate_component_previews.py")
        self.assertEqual(self.commands[-1][0], "tools/site/generate_component_previews.py")
        self.stage.assert_not_called()

if __name__ == "__main__":
    unittest.main()
