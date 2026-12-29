"""Native-parity data model for the standalone PySide6 Gallery."""

from __future__ import annotations

from dataclasses import dataclass
from importlib.util import find_spec
import json
import os
from pathlib import Path
import re
from typing import Iterable

from .spatial_support import SPATIAL_AVAILABLE
from .qmlbridge_support import QML_BRIDGE_AVAILABLE


@dataclass(frozen=True)
class GallerySampleEntry:
    """One SampleCard authored by the canonical C++ Gallery."""

    id: str
    title: str
    description: str
    cpp_snippet: str
    preview_orientation: str | None
    preview_spacing: int | None
    fill_available_width: bool = False


@dataclass(frozen=True)
class GalleryCategory:
    """One native Gallery component category."""

    id: str
    title: str
    components: tuple[str, ...]
    plugin: bool = False


@dataclass(frozen=True)
class GalleryEntry:
    """One native component route and all of its SampleCards."""

    route_id: str
    title: str
    name: str
    category_id: str
    description: str
    samples: tuple[GallerySampleEntry, ...]
    portable_widget: str = ""

    @property
    def parity_level(self) -> str:
        return "portable" if self.portable_widget else "native-equivalent"

    @property
    def preview_type(self) -> str:
        return self.portable_widget or self.name

    @property
    def support_type(self) -> bool:
        """Compatibility shim: component routes are never support types."""

        return False


@dataclass(frozen=True)
class GalleryRoute:
    """One route in the same order as the native Gallery navigation model."""

    id: str
    title: str
    kind: str
    parent_id: str
    description: str
    group: str = ""
    depth: int = 0


def _load_contract() -> dict[str, object]:
    # Live Scene may import helpers from source while keeping the generated
    # contract paired with its selected native build. Packaged Gallery keeps
    # loading its colocated contract unless the preview launcher opts in.
    override = os.environ.get("FLUENTQT_LIVE_PREVIEW_CONTRACT")
    path = Path(override) if override else Path(__file__).with_name("contract.json")
    if not path.is_file():
        raise RuntimeError(
            "PySide6 Gallery contract is missing: {0}. Reconfigure the "
            "FluentQt PySide6 build or reinstall the wheel.".format(path)
        )
    contract = json.loads(path.read_text(encoding="utf-8"))
    if contract.get("schema_version") != 1:
        raise RuntimeError(
            "Unsupported PySide6 Gallery contract schema: {0}".format(
                contract.get("schema_version")
            )
        )
    routes = contract["routes"]
    components = contract["components"]
    for component in components:
        if "portable_widget" in component:
            widget = component["portable_widget"]
            if not isinstance(widget, str) or not re.fullmatch(r"Q[A-Z][a-zA-Z0-9]*", widget):
                raise RuntimeError("Invalid portable Gallery widget for " + component["id"])
    route_ids = {r["id"] for r in routes}
    component_ids = {c["id"] for c in components}
    samples = [(c["id"], s["id"]) for c in components for s in c["samples"]]
    if (len(route_ids) != len(routes) or len(component_ids) != len(components)
            or len(set(samples)) != len(samples)):
        raise RuntimeError("Duplicate route, component or sample in native Gallery contract")
    category_entries = [(category["id"], cid) for category in contract["categories"]
                        for cid in category["components"]]
    expected_entries = {(c["category_id"], c["id"]) for c in components}
    if (len(category_entries) != len(components) or set(category_entries) != expected_entries
            or {(r["parent_id"], r["id"]) for r in routes if r["kind"] == "component"} != expected_entries):
        raise RuntimeError("Invalid category or route reference in native Gallery contract")
    # The Controls section is a navigation heading without a page of its own.
    for route in routes:
        parent = route["parent_id"]
        if parent == "controls" and route["kind"] in {"category", "all-controls"}:
            continue
        if parent and parent not in route_ids:
            raise RuntimeError(f"Unknown parent {parent!r} for Gallery route {route['id']!r}")
    summary = contract.get("summary", {})
    expected = {
        "route_count": len(routes),
        "component_count": len(components),
        "sample_count": len(samples),
    }
    if summary != expected:
        raise RuntimeError(
            "Unexpected native Gallery contract summary: {0!r}; expected {1!r}"
            .format(summary, expected)
        )
    return contract


CHART_TOOLS_AVAILABLE = find_spec("fluentqt.charttools") is not None
CONTRACT = _load_contract()

# Package one canonical catalog. Optional routes are exposed only when the
# installed binding includes the module; the same Gallery wheel supports 2D users.
_categories = [c for c in CONTRACT["categories"]
               if (SPATIAL_AVAILABLE or c["id"] != "spatial")
               and (CHART_TOOLS_AVAILABLE or c["id"] != "chart-tools")
               and (QML_BRIDGE_AVAILABLE or c["id"] != "qml-bridge")]
_category_ids = {category["id"] for category in _categories}
_components = [c for c in CONTRACT["components"] if c["category_id"] in _category_ids]
_hidden_routes = {category["id"] for category in CONTRACT["categories"]
                  if category["id"] not in _category_ids}
if not any(category.get("plugin", False) for category in _categories):
    _hidden_routes.add("plugins")
for route in CONTRACT["routes"]:
    if route["parent_id"] in _hidden_routes:
        _hidden_routes.add(route["id"])
_routes = [route for route in CONTRACT["routes"] if route["id"] not in _hidden_routes]

CATEGORIES = tuple(
    GalleryCategory(
        id=category["id"],
        title=category["title"],
        components=tuple(category["components"]),
        plugin=category.get("plugin", False),
    )
    for category in _categories
)

ENTRIES = tuple(
    GalleryEntry(
        route_id=component["id"],
        title=component["title"],
        name=component["api_type"],
        portable_widget=component.get("portable_widget", ""),
        category_id=component["category_id"],
        description=component["description"],
        samples=tuple(
            GallerySampleEntry(
                id=sample["id"],
                title=sample["title"],
                description=sample["description"],
                cpp_snippet=sample["cpp_snippet"],
                preview_orientation=(sample.get("preview_layout") or {}).get(
                    "orientation"
                ),
                preview_spacing=(sample.get("preview_layout") or {}).get("spacing"),
                fill_available_width=sample.get("fill_available_width", False),
            )
            for sample in component["samples"]
        ),
    )
    for component in _components
)

ROUTES = tuple(
    GalleryRoute(
        id=route["id"],
        title=route["title"],
        kind=route["kind"],
        parent_id=route["parent_id"],
        description=route["description"],
        group=route["group"],
        depth=route["depth"],
    )
    for route in _routes
)

SUPPORT_TYPES = frozenset(CONTRACT["binding_support_types"])
CATEGORY_BY_ID = {category.id: category for category in CATEGORIES}
ENTRY_BY_ROUTE_ID = {entry.route_id: entry for entry in ENTRIES}
ENTRY_BY_NAME = {entry.name: entry for entry in ENTRIES}
ROUTE_BY_ID = {route.id: route for route in ROUTES}
SAMPLE_BY_KEY = {
    (entry.route_id, sample.id): sample
    for entry in ENTRIES
    for sample in entry.samples
}


def display_name(name: str) -> str:
    """Split a public CamelCase symbol into a readable title."""

    return re.sub(r"(?<!^)(?=[A-Z])", " ", name)


def entries_for_category(category_id: str) -> tuple[GalleryEntry, ...]:
    """Return component routes in native catalog order for a category."""

    category = CATEGORY_BY_ID[category_id]
    return tuple(ENTRY_BY_ROUTE_ID[route_id] for route_id in category.components)


def search_entries(query: str) -> tuple[GalleryEntry, ...]:
    """Return case-insensitive route, type, title, and description matches."""

    needle = query.strip().casefold()
    if not needle:
        return ENTRIES
    return tuple(
        entry
        for entry in ENTRIES
        if needle in entry.route_id.casefold()
        or needle in entry.name.casefold()
        or needle in entry.title.casefold()
        or needle in entry.description.casefold()
    )


def catalog_coverage_errors(manifest_classes: Iterable[str]) -> list[str]:
    """Compare routed plus embedded support types with the binding manifest."""

    manifest = set(manifest_classes)
    # Every PySide6 build includes the Particles module.
    manifest.add("ParticleBackdrop")
    if SPATIAL_AVAILABLE:
        manifest.update(("SpatialView", "SpatialItem"))
    if CHART_TOOLS_AVAILABLE:
        manifest.update(("ChartToolsSession", "ChartDataset"))
    if QML_BRIDGE_AVAILABLE:
        manifest.add("QmlView")
    routed = {entry.name for entry in ENTRIES if not entry.portable_widget}
    covered = routed | set(SUPPORT_TYPES)
    errors = []
    if len(ENTRIES) != len(ENTRY_BY_NAME):
        errors.append("Gallery component routes contain duplicate API types")
    missing = sorted(manifest - covered)
    extra = sorted(covered - manifest)
    if missing:
        errors.append("Gallery coverage is missing: {0}".format(", ".join(missing)))
    if extra:
        errors.append(
            "Gallery coverage has non-manifest classes: {0}".format(", ".join(extra))
        )
    return errors


__all__ = [
    "CHART_TOOLS_AVAILABLE",
    "CATEGORIES",
    "CATEGORY_BY_ID",
    "CONTRACT",
    "ENTRIES",
    "ENTRY_BY_NAME",
    "ENTRY_BY_ROUTE_ID",
    "GalleryCategory",
    "GalleryEntry",
    "GalleryRoute",
    "GallerySampleEntry",
    "ROUTES",
    "ROUTE_BY_ID",
    "SAMPLE_BY_KEY",
    "SUPPORT_TYPES",
    "catalog_coverage_errors",
    "display_name",
    "entries_for_category",
    "search_entries",
]
