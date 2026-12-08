#!/usr/bin/env python3
"""Check the installable SDK/Gallery pair produced by CPack on a native DEB host."""

import argparse
from pathlib import Path
import subprocess


def field(archive, key):
    return subprocess.check_output(["dpkg-deb", "-f", archive, key], text=True).strip()


def verify(directory, qt_major):
    files = sorted(directory.glob("*.deb"))
    packages = {field(path, "Package"): path for path in files}
    if len(files) != 2 or set(packages) != {"fluent-qt-dev", "fluent-qt-gallery"}:
        raise ValueError(f"Expected the SDK and Gallery in {directory}, found {files}")
    sdk = packages["fluent-qt-dev"]
    gallery = packages["fluent-qt-gallery"]
    version = field(sdk, "Version")
    arch = subprocess.check_output(["dpkg", "--print-architecture"], text=True).strip()
    if field(gallery, "Version") != version or any(field(path, "Architecture") != arch for path in files):
        raise ValueError("The DEB pair must have matching versions and native architectures")
    depends = {part.strip() for part in field(gallery, "Depends").split(",")}
    required = {f"fluent-qt-dev (= {version})", "hicolor-icon-theme"}
    if qt_major == 6:
        required.update(("qt6-qpa-plugins", "qml6-module-qtquick", "qml6-module-qtqml",
                         "qml6-module-qtqml-models", "qml6-module-qtqml-workerscript"))
    else:
        required.add("qml-module-qtquick2")
    widget_package = f"libqt{qt_major}widgets"
    missing = required - depends
    if not any(dep.startswith(widget_package) for dep in depends):
        missing.add(widget_package)
    if missing:
        raise ValueError(f"Missing Gallery dependencies: {', '.join(sorted(missing))}")
    dev_package = "qt6-base-dev" if qt_major == 6 else "qtbase5-dev"
    sdk_depends = {part.strip() for part in field(sdk, "Depends").split(",")}
    if (not any(dep.startswith(f"{dev_package} (") for dep in sdk_depends)
            or (qt_major == 6 and "libgl-dev" not in sdk_depends)
            or any(dep.startswith("fluent-qt-gallery") for dep in sdk_depends)):
        raise ValueError(f"Unexpected SDK dependencies: {sorted(sdk_depends)}")
    print(f"Verified {sdk.name} and {gallery.name}: {version}, {arch}, Qt {qt_major}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("qt_major", type=int, choices=(5, 6))
    args = parser.parse_args()
    verify(args.directory, args.qt_major)
