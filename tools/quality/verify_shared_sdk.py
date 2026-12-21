#!/usr/bin/env python3
"""Build the desktop SDK once and run consumers against a relocated installation."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[2]
FIXTURE = ROOT / ".github/integration"
MODULES = [
    f"-DFLUENT_QT_INTEGRATION_{name}=ON"
    for name in ("CHART_TOOLS", "PARTICLES", "SPATIAL", "QML_BRIDGE")
]


def verify(work: Path, source: Path, qt: str, jobs: str) -> None:
    build = work / "source"
    stage = work / "stage"
    sdk = work / "relocated"
    configure = ["cmake", "-S", str(FIXTURE), "-DCMAKE_BUILD_TYPE=Release"]
    if qt:
        configure.append(f"-DCMAKE_PREFIX_PATH={Path(qt).as_posix()}")
    builder = [sys.executable, str(ROOT / "tools/dev/fluent_qt_build.py"), "--jobs", jobs]
    project = [*configure, "-B", str(build), f"-DFLUENT_QT_SOURCE_DIR={source.as_posix()}", *MODULES]
    # Exercise both directions in an embedding application with the opposite
    # global preference. Only the shared variant needs a second SDK build in CI.
    subprocess.run([*project, "-DBUILD_SHARED_LIBS=ON", "-DFLUENT_QT_INTEGRATION_EXPECT_SHARED=OFF"],
                   check=True)
    subprocess.run([*project, "-DBUILD_SHARED_LIBS=OFF", "-DFLUENT_QT_BUILD_SHARED=ON",
                    "-DFLUENT_QT_INTEGRATION_EXPECT_SHARED=ON"], check=True)
    subprocess.run([*builder, str(build), "--config", "Release", "--target", "fluent_qt_development"],
                   check=True)
    subprocess.run(["cmake", "--install", str(build), "--config", "Release",
                    "--component", "Development", "--prefix", str(stage)], check=True)
    stage.rename(sdk)
    configs = list(sdk.glob("**/FluentQtConfig.cmake"))
    if len(configs) != 1:
        raise RuntimeError(f"Expected one relocated FluentQt package, found {configs}")

    env = dict(os.environ, QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software")
    if os.name == "nt":
        runtime_dirs = [str(sdk / "bin")]
        if qt:
            runtime_dirs.append(str(Path(qt) / "bin"))
        env["PATH"] = os.pathsep.join([*runtime_dirs, env["PATH"]])
    for name, flags in (("base", []), ("modules", MODULES)):
        consumer = work / name
        subprocess.run([*configure, "-B", str(consumer), "-DFLUENT_QT_INTEGRATION_MODE=INSTALLED",
                        "-DFLUENT_QT_INTEGRATION_EXPECT_SHARED=ON",
                        f"-DFluentQt_DIR={configs[0].parent.as_posix()}", *flags], check=True)
        subprocess.run([*builder, str(consumer), "--config", "Release"], check=True)
        subprocess.run(["ctest", "-C", "Release", "--output-on-failure", "--no-tests=error"],
                       cwd=consumer, env=env, check=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-dir", type=Path, default=ROOT, help="Checkout or extracted source SDK")
    parser.add_argument("--qt-prefix", default=os.environ.get("QT_ROOT_DIR", ""))
    parser.add_argument("--jobs", default="auto")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="fluentqt-sdk-") as temporary:
        verify(Path(temporary).resolve(), args.source_dir.resolve(), args.qt_prefix, args.jobs)


if __name__ == "__main__":
    main()
