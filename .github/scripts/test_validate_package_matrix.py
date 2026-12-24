import runpy
import unittest
from pathlib import Path


VALIDATOR = runpy.run_path(str(Path(__file__).with_name("validate-package-matrix.py")))
PACKAGE_SMOKE = runpy.run_path(str(Path(__file__).with_name("verify-packaged-gallery.py")))


class WindowsRuntimePolicyTest(unittest.TestCase):
    def test_windows_x64_does_not_ship_the_qt624_monitor_regression(self):
        catalog = VALIDATOR["load_catalog"](VALIDATOR["DEFAULT_CATALOG"])
        packages = {entry["asset_suffix"]: entry for entry in catalog["scenarios"]
                    if entry["platform"] == "windows" and entry["arch"] == "x64"}
        default = packages[""]
        self.assertEqual((default["qt_version"], default["qt_arch"]), ("6.9.3", "win64_msvc2022_64"))
        self.assertTrue(default["smoke"])
        self.assertEqual(packages["Qt5.15"]["qt_version"], "5.15.2")
        default.update(id="windows-x64-qt62", qt_version="6.2.4", qt_label="Qt6.2",
                       qt_arch="win64_msvc2019_64")
        self.assertTrue(any("must use version/label/source" in error
                            for error in VALIDATOR["validate_catalog"](catalog)))

    def test_runtime_is_checked_against_the_selected_kit(self):
        verify = PACKAGE_SMOKE["verify_qt_runtime"]
        verify({"environment": {"qt_version": "6.9.3"}}, "6.9.3")
        for report in ({}, {"environment": {"qt_version": "6.2.4"}}):
            with self.subTest(report=report), self.assertRaisesRegex(RuntimeError, "Expected packaged Qt"):
                verify(report, "6.9.3")


class RpmImagePolicyTest(unittest.TestCase):
    def test_distribution_image_and_digest_policy(self):
        catalog = VALIDATOR["load_catalog"](VALIDATOR["DEFAULT_CATALOG"])
        digest = "@sha256:" + "a" * 64
        for entry in catalog["rpms"]:
            target = entry["id"]
            original = entry["image"]
            name = original.partition("@")[0]
            for image, valid in (
                (name, target == "fedora45-x64"),
                (name + digest, True),
                (name + "@sha256:1234", False),
                ("another/image:latest" + digest, False),
            ):
                with self.subTest(target=target, image=image):
                    entry["image"] = image
                    errors = VALIDATOR["validate_catalog"](catalog)
                    self.assertEqual(not errors, valid, errors)
            entry["image"] = original


if __name__ == "__main__":
    unittest.main()
