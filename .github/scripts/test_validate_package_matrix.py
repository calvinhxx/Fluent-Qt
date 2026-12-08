import runpy
import unittest
from pathlib import Path


VALIDATOR = runpy.run_path(str(Path(__file__).with_name("validate-package-matrix.py")))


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
