"""Smoke-test the standalone FluentQt Gallery wheel in a clean environment."""

import argparse
from importlib import metadata, util
import os
from pathlib import Path
import sys

def require_installed_below_prefix(path):
    prefix = Path(sys.prefix).resolve()
    resolved = Path(path).resolve()
    try:
        common = os.path.commonpath((str(prefix), str(resolved)))
    except ValueError:
        common = ""
    if os.path.normcase(common) != os.path.normcase(str(prefix)):
        raise AssertionError(
            "Expected {0} below clean environment {1}".format(resolved, prefix)
        )


def verify_control_images(package_dir, recorded_files):
    """Validate the installed wheel's own RECORD without a source checkout."""
    prefix = ("fluentqt_gallery", "assets", "control_images")
    expected = {
        Path(*path.parts[len(prefix):])
        for path in (recorded_files or ())
        if path.parts[:len(prefix)] == prefix and path.suffix == ".svg"
    }
    image_root = package_dir / "assets/control_images"
    actual = {path.relative_to(image_root) for path in image_root.rglob("*") if path.is_file()}
    if not expected or actual != expected:
        raise AssertionError(
            "Installed Gallery images differ from wheel RECORD: missing={0}, extra={1}".format(
                sorted(expected - actual), sorted(actual - expected)
            )
        )


def native_contract(project_root):
    generator_path = project_root / "bindings/pyside6/gallery/tools/generate_gallery_contract.py"
    if not generator_path.is_file():
        raise AssertionError("--project-root does not contain the Gallery contract generator")
    spec = util.spec_from_file_location("gallery_smoke_contract", generator_path)
    generator = util.module_from_spec(spec)
    sys.modules[spec.name] = generator
    spec.loader.exec_module(generator)
    return generator.generate_contract(project_root)


def verify_source_contract(project_root, package_dir, contract):
    """Optional CI check against the exact source checkout being packaged."""
    if contract != native_contract(project_root):
        raise AssertionError("Installed Gallery contract differs from native sources")
    source_root = project_root / "tools/gallery/artwork"
    image_root = package_dir / "assets/control_images"
    expected = {path.relative_to(source_root) for path in source_root.rglob("*.svg")}
    actual = {path.relative_to(image_root) for path in image_root.rglob("*") if path.is_file()}
    if not expected or actual != expected:
        raise AssertionError(
            "Gallery images differ from native sources: missing={0}, extra={1}".format(
                sorted(expected - actual), sorted(actual - expected)
            )
        )
    for path in expected:
        if (source_root / path).read_bytes() != (image_root / path).read_bytes():
            raise AssertionError("Gallery artwork differs from its SVG master: {0}".format(path))


def verify_runtime_catalog(contract, categories, entries, routes, support_types,
                           ported_keys, spatial_available, require_spatial=False,
                           qmlbridge_available=False, require_qmlbridge=False,
                           charttools_available=False, require_charttools=False):
    """Check the active subset without weakening the complete packaged contract."""
    if require_spatial and not spatial_available:
        raise AssertionError("Release Gallery must include Spatial; a 2D-only fallback is not a complete package")
    if require_qmlbridge and not qmlbridge_available:
        raise AssertionError("Release Gallery must include QmlView")
    if require_charttools:
        if not charttools_available:
            raise AssertionError("Release Gallery must include ChartTools")
        paths = {r["id"]: r["parent_id"] for r in contract["routes"]}
        if (paths.get("chart-tools") != "plugins"
                or paths.get("chart-tools-session") != "chart-tools"
                or paths.get("chart-dataset") != "chart-tools"):
            raise AssertionError("Release Gallery must include both ChartTools pages under Plugins")
    expected_categories = [c["id"] for c in contract["categories"]
                           if (spatial_available or c["id"] != "spatial")
                           and (charttools_available or c["id"] != "chart-tools")
                           and (qmlbridge_available or c["id"] != "qml-bridge")]
    expected_components = [c for c in contract["components"]
                           if c["category_id"] in expected_categories]
    hidden = {c["id"] for c in contract["categories"] if c["id"] not in expected_categories}
    if not any(c.get("plugin", False) and c["id"] in expected_categories for c in contract["categories"]):
        hidden.add("plugins")
    for route in contract["routes"]:
        if route["parent_id"] in hidden:
            hidden.add(route["id"])
    expected_routes = [r["id"] for r in contract["routes"] if r["id"] not in hidden]
    expected_keys = {(c["id"], sample["id"]) for c in expected_components for sample in c["samples"]}
    actual_keys = [(entry.route_id, sample.id) for entry in entries for sample in entry.samples]
    if ([category.id for category in categories] != expected_categories
            or [entry.route_id for entry in entries] != [c["id"] for c in expected_components]
            or [route.id for route in routes] != expected_routes
            or set(support_types) != set(contract["binding_support_types"])
            or len(actual_keys) != len(expected_keys)
            or set(actual_keys) != expected_keys
            or set(ported_keys) != expected_keys):
        raise AssertionError("Standalone Gallery catalog has wrong coverage")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project-root", type=Path,
                        help="Compare installed data with the source checkout once per wheel in CI.")
    args = parser.parse_args(argv)
    import fluentqt
    import fluentqt_gallery
    from fluentqt_gallery.catalog import CONTRACT, CATEGORIES, ENTRIES, ROUTES, SUPPORT_TYPES
    from fluentqt_gallery.native_samples import ported_sample_keys
    from fluentqt_gallery.catalog import CHART_TOOLS_AVAILABLE
    from fluentqt_gallery.spatial_support import SPATIAL_AVAILABLE
    from fluentqt_gallery.qmlbridge_support import QML_BRIDGE_AVAILABLE

    expected_version = os.environ["FLUENTQT_EXPECTED_VERSION"]
    if metadata.version("FluentQt") != expected_version:
        raise AssertionError("Installed FluentQt wheel has the wrong version")
    if metadata.version("FluentQt-Gallery") != expected_version:
        raise AssertionError("Installed Gallery wheel has the wrong version")
    if fluentqt.__version__ != expected_version:
        raise AssertionError("Gallery dependency and native UILib versions differ")
    if util.find_spec("fluentqt.gallery") is not None:
        raise AssertionError("Gallery leaked back into the fluentqt namespace")

    package_dir = Path(fluentqt_gallery.__file__).resolve().parent
    require_installed_below_prefix(package_dir)
    if args.project_root is not None:
        verify_source_contract(args.project_root.resolve(), package_dir, CONTRACT)
    native_files = tuple(
        path
        for path in package_dir.rglob("*")
        if path.suffix.lower() in {".so", ".pyd", ".dylib"}
    )
    if native_files:
        raise AssertionError("Standalone Gallery wheel contains native binaries")
    required_assets = (
        package_dir / "assets" / "app-icon.png",
        package_dir / "assets" / "icon_aliases.json",
        package_dir / "assets" / "icon_catalog.json",
        package_dir / "assets" / "control_images" / "Placeholder.svg",
        package_dir
        / "assets"
        / "home_header_tiles"
        / "Header-WindowsDesign.png",
        package_dir / "contract.json",
    )
    for asset in required_assets:
        if not asset.is_file():
            raise AssertionError("Standalone Gallery asset is missing: {0}".format(asset))
    verify_control_images(package_dir, metadata.files("FluentQt-Gallery"))
    expected_home_tiles = {
        "GitHub-Mark.png",
        "Header-Toolkit.png",
        "Header-WindowsDesign.png",
        "Qt-Logo.png",
    }
    actual_home_tiles = {
        path.name
        for path in (package_dir / "assets" / "home_header_tiles").glob("*.png")
    }
    if actual_home_tiles != expected_home_tiles:
        raise AssertionError(
            "Standalone Gallery has the wrong Home tiles: {0}".format(
                sorted(actual_home_tiles)
            )
        )

    verify_runtime_catalog(CONTRACT, CATEGORIES, ENTRIES, ROUTES, SUPPORT_TYPES,
                           ported_sample_keys(), SPATIAL_AVAILABLE,
                           require_spatial=os.environ.get("FLUENTQT_REQUIRE_SPATIAL") == "1",
                           require_charttools=os.environ.get("FLUENTQT_REQUIRE_CHART_TOOLS") == "1",
                           charttools_available=CHART_TOOLS_AVAILABLE,
                           qmlbridge_available=QML_BRIDGE_AVAILABLE,
                           require_qmlbridge=os.environ.get("FLUENTQT_REQUIRE_QML_BRIDGE") == "1")

    fluentqt.prepare_high_dpi_application()
    from PySide6.QtCore import QCoreApplication, QEvent
    from PySide6.QtWidgets import QApplication
    from fluentqt_gallery.window import GalleryWindow

    app = QApplication.instance() or QApplication([])
    app.setProperty("fluentqtGalleryAutomated", True)
    if not fluentqt.initialize_resources():
        raise AssertionError("FluentQt resources could not be initialized")
    from fluentqt_gallery.app import _prepare_qml_bridge_application
    _prepare_qml_bridge_application()
    window = GalleryWindow()
    window.show()
    QApplication.processEvents()
    failures = window.visit_all_routes()
    if failures:
        raise AssertionError(
            "Standalone Gallery route failures: {0}".format("; ".join(failures))
        )
    route_count = len(window.all_route_ids())
    if route_count != len(ROUTES):
        raise AssertionError(
            "Standalone Gallery route coverage: expected {0}, found {1}".format(
                len(ROUTES), route_count
            )
        )
    if QML_BRIDGE_AVAILABLE:
        from fluentqt.qmlbridge import QmlView
        window.navigate("qml-view", animated=False)
        app.processEvents()
        view = window.findChild(QmlView, "qmlBridgeLoadView")
        if view is None or view.status() != QmlView.Status.Ready or view.rootObject() is None:
            raise AssertionError("Packaged QmlView failed to load Basic.qml: " +
                                 (view.lastError() if view is not None else "missing view"))
    for route, kind, name in (
        ("markdown-view", fluentqt.MarkdownView, "sampleMarkdownView"),
        ("prompt-composer", fluentqt.PromptComposer, "samplePromptComposer"),
        ("thought-chain", fluentqt.ThoughtChain, "sampleThoughtChain"),
    ):
        window.navigate_component(route)
        app.processEvents()
        control = window.findChild(kind, name)
        if window.current_route != route or control is None:
            raise AssertionError(f"The installed Gallery did not build the {route} example")
    window.navigate_component("button")
    if window.current_route != "button":
        raise AssertionError("Standalone Gallery could not navigate")
    window.close()
    window.deleteLater()
    QCoreApplication.sendPostedEvents(None, QEvent.DeferredDelete)
    app.processEvents()
    print(
        "FluentQt Gallery {0} standalone wheel smoke passed ({1} components)".format(
            expected_version, len(ENTRIES)
        ),
        flush=True,
    )


if __name__ == "__main__":
    main()
