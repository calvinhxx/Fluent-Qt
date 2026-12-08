#!/usr/bin/env python3
"""Read-only MCP stdio server exposing FluentQt catalogs, headers, samples, and usage checks."""

from __future__ import annotations

import argparse
import ast
import difflib
import importlib.util
import json
import re
import sys
import xml.etree.ElementTree as ET
from functools import lru_cache
from pathlib import Path
from typing import Any

AI_DIR = Path(__file__).resolve().parent
if str(AI_DIR) not in sys.path:
    sys.path.insert(0, str(AI_DIR))

from mcp_stdio import (  # noqa: E402
    ProtocolError,
    READ_ONLY_ANNOTATIONS,
    StdioMcpServer,
    json_tool_result,
    make_tool,
)


CJK_RE = re.compile(r"[\u4e00-\u9fff]")
HEADER_ENTRY_RE = re.compile(r"\b(?:src|include)/[^\s)]+\.h\b")
XML_TYPE_TAGS = ("object-type", "value-type", "interface-type", "namespace-type")
DEFAULT_MEMBER_LIMIT = 120
DEFAULT_SEARCH_LIMIT = 8
DEFAULT_MAX_SAMPLE_CHARS = 12000
DEFAULT_MAX_BLOCK_CHARS = 28000

QT_OBJECT_PROPERTIES = {
    "objectName": "QString",
}
QT_WIDGET_PROPERTIES = {
    **QT_OBJECT_PROPERTIES,
    "enabled": "bool",
    "visible": "bool",
    "windowTitle": "QString",
    "toolTip": "QString",
    "whatsThis": "QString",
    "styleSheet": "QString",
    "minimumWidth": "int",
    "minimumHeight": "int",
    "maximumWidth": "int",
    "maximumHeight": "int",
    "cursor": "QCursor",
    "font": "QFont",
    "focusPolicy": "Qt::FocusPolicy",
    "accessibleName": "QString",
    "accessibleDescription": "QString",
}
QT_BUTTON_PROPERTIES = {
    **QT_WIDGET_PROPERTIES,
    "text": "QString",
    "icon": "QIcon",
    "checkable": "bool",
    "checked": "bool",
    "autoExclusive": "bool",
}

QT_OBJECT_METHODS = {
    "objectName",
    "setObjectName",
    "property",
    "setProperty",
    "parent",
    "setParent",
    "deleteLater",
    "connect",
    "disconnect",
    "metaObject",
    "findChild",
    "findChildren",
}
QT_WIDGET_METHODS = QT_OBJECT_METHODS | {
    "isEnabled",
    "setEnabled",
    "isVisible",
    "setVisible",
    "show",
    "hide",
    "close",
    "resize",
    "move",
    "size",
    "rect",
    "geometry",
    "setGeometry",
    "minimumSize",
    "setMinimumSize",
    "minimumWidth",
    "setMinimumWidth",
    "minimumHeight",
    "setMinimumHeight",
    "maximumSize",
    "setMaximumSize",
    "maximumWidth",
    "setMaximumWidth",
    "maximumHeight",
    "setMaximumHeight",
    "setFixedSize",
    "setFixedWidth",
    "setFixedHeight",
    "setSizePolicy",
    "sizeHint",
    "minimumSizeHint",
    "windowTitle",
    "setWindowTitle",
    "toolTip",
    "setToolTip",
    "whatsThis",
    "setWhatsThis",
    "styleSheet",
    "setStyleSheet",
    "cursor",
    "setCursor",
    "font",
    "setFont",
    "focusPolicy",
    "setFocusPolicy",
    "setFocus",
    "clearFocus",
    "accessibleName",
    "setAccessibleName",
    "accessibleDescription",
    "setAccessibleDescription",
    "update",
    "updateGeometry",
    "repaint",
    "window",
    "layout",
    "setLayout",
    "setContentsMargins",
    "contentsMargins",
}
QT_BUTTON_METHODS = QT_WIDGET_METHODS | {
    "text",
    "setText",
    "icon",
    "setIcon",
    "isCheckable",
    "setCheckable",
    "isChecked",
    "setChecked",
    "toggle",
    "click",
    "clicked",
    "toggled",
    "pressed",
    "released",
    "autoExclusive",
    "setAutoExclusive",
}

QT_VALIDATION_NOTE = (
    "Qt base-class checks cover a curated subset of common QObject/QWidget/QAbstractButton "
    "properties and methods and are not an exhaustive Qt header inventory."
)


def _load_query_catalog(project_root: Path | None) -> Any:
    candidates = []
    if project_root is not None:
        candidates.append(project_root / ".agents/skills/build-fluentqt-gui/scripts")
    repo_root = Path(__file__).resolve().parents[2]
    candidates.extend((repo_root / ".agents/skills/build-fluentqt-gui/scripts", repo_root / "scripts"))
    for directory in candidates:
        if (directory / "query_catalog.py").is_file():
            if str(directory) not in sys.path:
                sys.path.insert(0, str(directory))
            import query_catalog  # type: ignore[import-not-found]

            return query_catalog
    raise RuntimeError("Could not locate build-fluentqt-gui/scripts/query_catalog.py.")


def _load_public_api(project_root: Path | None) -> Any | None:
    if project_root is None:
        return None
    site_tools = project_root / "tools/site"
    if not (site_tools / "public_api.py").is_file():
        return None
    if str(site_tools) not in sys.path:
        sys.path.insert(0, str(site_tools))
    import public_api  # type: ignore[import-not-found]

    return public_api


def _load_fluentqt_blocks(project_root: Path | None) -> Any | None:
    if project_root is None:
        return None
    script = project_root / "tools/onboarding/fluentqt_blocks.py"
    if not script.is_file():
        return None
    existing = sys.modules.get("fluentqt_blocks")
    if existing is not None:
        return existing
    spec = importlib.util.spec_from_file_location("fluentqt_blocks", script)
    if spec is None or spec.loader is None:
        return None
    module = importlib.util.module_from_spec(spec)
    sys.modules["fluentqt_blocks"] = module
    spec.loader.exec_module(module)
    return module


def _resolve_default_project_root(project_root: Path | None, catalog_path: Path | None) -> Path | None:
    if project_root is not None:
        return project_root.resolve()
    if catalog_path is not None:
        # Standalone catalog mode: only use optional checkout sources when --project-root is explicit.
        return None
    candidate = Path(__file__).resolve().parents[2]
    if (candidate / "docs/ai/generated/fluentqt-ai-catalog.json").is_file():
        return candidate
    return None


def _python_module_from_manifest(binding: dict[str, Any], manifest: dict[str, Any] | None, symbol: str) -> tuple[str | None, str | None]:
    if binding:
        return binding.get("module"), binding.get("build_option")
    if manifest is None:
        return None, None
    if symbol in manifest.get("classes", []) or symbol in manifest.get("enums", []):
        return "fluentqt", None
    for module_name, module_info in manifest.get("optional_modules", {}).items():
        if symbol in module_info.get("classes", []):
            return module_name, module_info.get("build_option")
    return None, None


class CatalogIndex:
    """Lazy, read-only index over FluentQt catalogs, samples, headers, and PySide6 metadata."""

    def __init__(self, project_root: Path | None = None, catalog_path: Path | None = None) -> None:
        self.project_root = _resolve_default_project_root(project_root, catalog_path)
        self._explicit_catalog_path = catalog_path.resolve() if catalog_path is not None else None
        self._query_catalog = _load_query_catalog(self.project_root)
        package_root = Path(__file__).resolve().parents[2]
        self._block_root = self.project_root
        if self._block_root is None and (package_root / "scripts/query_catalog.py").is_file():
            self._block_root = package_root
        self._public_api = _load_public_api(self.project_root)
        self._ai_catalog_cache: dict[str, Any] | None = None
        self._api_catalog_cache: dict[str, Any] | None | object = _UNSET
        self._python_snippets_cache: dict[str, Any] | None | object = _UNSET
        self._playgrounds_cache: dict[str, dict[str, Any]] | None | object = _UNSET
        self._accessibility_cache: dict[str, dict[str, Any]] | None | object = _UNSET
        self._python_manifest_cache: dict[str, Any] | None | object = _UNSET
        self._typesystem_cache: dict[str, dict[str, set[str]]] | None = None
        self._header_cache: dict[str, list[dict[str, Any]]] = {}
        self._install_header_cache: dict[str, str] | None = None
        self._python_ext_cache: dict[tuple[str, str], dict[str, dict[str, Any]]] = {}
        self._blocks_module_cache: Any | None | object = _UNSET

    @property
    def ai_catalog_path(self) -> Path:
        if self._explicit_catalog_path is not None:
            return self._explicit_catalog_path
        if self.project_root is not None:
            checkout_catalog = self.project_root / "docs/ai/generated/fluentqt-ai-catalog.json"
            if checkout_catalog.is_file():
                return checkout_catalog
        return Path(self._query_catalog.BUNDLED_CATALOG)

    def _checkout_file(self, relative: str) -> Path | None:
        if self.project_root is None:
            return None
        path = self.project_root / relative
        return path if path.is_file() else None

    @property
    def ai_catalog(self) -> dict[str, Any]:
        if self._ai_catalog_cache is None:
            self._ai_catalog_cache = self._query_catalog.load_catalog(self.ai_catalog_path)
        return self._ai_catalog_cache

    @property
    def api_catalog(self) -> dict[str, Any] | None:
        if self._api_catalog_cache is _UNSET:
            path = self._checkout_file("site/api/catalog.json")
            self._api_catalog_cache = json.loads(path.read_text(encoding="utf-8")) if path else None
        return self._api_catalog_cache  # type: ignore[return-value]

    @property
    def python_snippets(self) -> dict[str, Any] | None:
        if self._python_snippets_cache is _UNSET:
            path = self._checkout_file("app/data/gallery_python_snippets.json")
            if path is None:
                self._python_snippets_cache = None
            else:
                payload = json.loads(path.read_text(encoding="utf-8"))
                by_route: dict[tuple[str, str], str] = {}
                by_sample: dict[str, list[dict[str, str]]] = {}
                for entry in payload.get("samples", []):
                    route_id = entry.get("route_id", "")
                    sample_id = entry.get("sample_id", "")
                    source = entry.get("source", "")
                    if route_id and sample_id:
                        by_route[(route_id, sample_id)] = source
                    if sample_id:
                        by_sample.setdefault(sample_id, []).append(entry)
                self._python_snippets_cache = {"by_route": by_route, "by_sample": by_sample}
        return self._python_snippets_cache  # type: ignore[return-value]

    @property
    def playgrounds(self) -> dict[str, dict[str, Any]] | None:
        if self._playgrounds_cache is _UNSET:
            path = self._checkout_file("app/assets/playgrounds/components.json")
            if path is None:
                self._playgrounds_cache = None
            else:
                entries = json.loads(path.read_text(encoding="utf-8"))
                self._playgrounds_cache = {
                    item["component"]: item for item in entries if isinstance(item, dict) and "component" in item
                }
        return self._playgrounds_cache  # type: ignore[return-value]

    @property
    def accessibility(self) -> dict[str, dict[str, Any]] | None:
        if self._accessibility_cache is _UNSET:
            path = self._checkout_file("docs/development/accessibility-inventory.json")
            if path is None:
                self._accessibility_cache = None
            else:
                payload = json.loads(path.read_text(encoding="utf-8"))
                self._accessibility_cache = {
                    item["id"]: item
                    for item in payload.get("components", [])
                    if isinstance(item, dict) and "id" in item
                }
        return self._accessibility_cache  # type: ignore[return-value]

    @property
    def python_manifest(self) -> dict[str, Any] | None:
        if self._python_manifest_cache is _UNSET:
            path = self._checkout_file("bindings/pyside6/api-manifest.json")
            self._python_manifest_cache = json.loads(path.read_text(encoding="utf-8")) if path else None
        return self._python_manifest_cache  # type: ignore[return-value]

    @property
    def has_public_headers(self) -> bool:
        return (
            self.project_root is not None
            and self._public_api is not None
            and (self.project_root / "src").is_dir()
        )

    @property
    def blocks_manifest_path(self) -> Path | None:
        if self._block_root is None:
            return None
        path = self._block_root / "tools/onboarding/blocks/manifest.json"
        return path if path.is_file() else None

    @property
    def fluentqt_blocks(self) -> Any | None:
        if self._blocks_module_cache is _UNSET:
            self._blocks_module_cache = _load_fluentqt_blocks(self._block_root)
        return None if self._blocks_module_cache is _UNSET else self._blocks_module_cache

    def sources_status(self) -> dict[str, bool]:
        typesystem_present = self._checkout_file("bindings/pyside6/native/typesystem_fluentqt.xml") is not None
        return {
            "ai_catalog": self.ai_catalog_path.is_file(),
            "api_catalog": self._checkout_file("site/api/catalog.json") is not None,
            "python_snippets": self._checkout_file("app/data/gallery_python_snippets.json") is not None,
            "playgrounds": self._checkout_file("app/assets/playgrounds/components.json") is not None,
            "accessibility": self._checkout_file("docs/development/accessibility-inventory.json") is not None,
            "python_manifest": self._checkout_file("bindings/pyside6/api-manifest.json") is not None,
            "typesystems": typesystem_present,
            "public_headers": self.has_public_headers,
            "blocks_manifest": self.blocks_manifest_path is not None,
        }

    def typesystem_info(self) -> dict[str, dict[str, set[str]]]:
        if self._typesystem_cache is not None:
            return self._typesystem_cache
        info: dict[str, dict[str, set[str]]] = {}
        if self.project_root is None:
            self._typesystem_cache = info
            return info
        native_dir = self.project_root / "bindings/pyside6/native"
        if not native_dir.is_dir():
            self._typesystem_cache = info
            return info
        for xml_path in sorted(native_dir.glob("*.xml")):
            try:
                root = ET.parse(xml_path).getroot()
            except ET.ParseError:
                continue
            for tag in XML_TYPE_TAGS:
                for element in root.iter(tag):
                    cls_name = element.get("name")
                    if not cls_name:
                        continue
                    slot = info.setdefault(cls_name, {"removed": set(), "added": set()})
                    for mod in element.findall("modify-function"):
                        if mod.get("remove") != "all":
                            continue
                        sig = (mod.get("signature") or "").strip()
                        if not sig or sig.startswith("^.*"):
                            continue
                        head = sig.split("(", 1)[0].strip()
                        if head.startswith("^"):
                            match = re.match(r"^\^([A-Za-z_~][A-Za-z0-9_]*)", head)
                            if match:
                                slot["removed"].add(match.group(1))
                        elif head:
                            slot["removed"].add(head)
                    for added in element.findall("add-function"):
                        sig = (added.get("signature") or "").strip()
                        if not sig:
                            continue
                        head = sig.split("(", 1)[0].strip()
                        if head:
                            slot["added"].add(head)
        self._typesystem_cache = info
        return info

    def _python_extension_methods(self, module: str | None, type_name: str) -> dict[str, dict[str, Any]]:
        if not module or self.project_root is None:
            return {}
        cache_key = (module, type_name)
        if cache_key in self._python_ext_cache:
            return self._python_ext_cache[cache_key]
        rel = Path("bindings/pyside6/src") / (module.replace(".", "/") + ".py")
        py_path = self.project_root / rel
        result: dict[str, dict[str, Any]] = {}
        if py_path.is_file():
            try:
                tree = ast.parse(py_path.read_text(encoding="utf-8"))
            except SyntaxError:
                tree = ast.Module(body=[], type_ignores=[])
            cls = next((n for n in tree.body if isinstance(n, ast.ClassDef) and n.name == type_name), None)
            if cls is not None:
                for node in cls.body:
                    if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)) and not node.name.startswith("_"):
                        args_str = re.sub(r"^(self|cls)(?:,\s*|$)", "", ast.unparse(node.args))
                        sig = f"{node.name}({args_str})"
                        if node.returns:
                            sig += " -> " + ast.unparse(node.returns)
                        result[node.name] = {
                            "kind": "methods",
                            "name": node.name,
                            "signature": sig,
                            "description": {"en": ast.get_docstring(node) or "", "zh": ""},
                            "source": rel.as_posix(),
                            "line": node.lineno,
                            "access": "public",
                            "python_extension": True,
                        }
        self._python_ext_cache[cache_key] = result
        return result

    def resolve_component(self, identifier: str) -> dict[str, Any] | None:
        direct = self._query_catalog.component_by_id(self.ai_catalog, identifier)
        if direct is not None:
            return direct
        needle = identifier.strip().casefold()
        for component in self.ai_catalog["components"]:
            if component["title"].casefold() == needle or component["cpp"]["qualified_type"].casefold() == needle:
                return component
        # Also allow matching Chinese component title if API catalog is present.
        if self.api_catalog is not None:
            for item in self.api_catalog.get("components", []):
                zh_name = item.get("documentation", {}).get("name", {}).get("zh", "")
                if zh_name and zh_name.casefold() == needle:
                    return self._query_catalog.component_by_id(self.ai_catalog, item["id"])
        return None

    def component_suggestions(self, query: str, limit: int = 5) -> list[str]:
        candidates: list[str] = []
        id_by_name: dict[str, str] = {}
        for comp in self.ai_catalog["components"]:
            cid = comp["id"]
            candidates.extend((cid, comp["title"]))
            id_by_name[cid.casefold()] = cid
            id_by_name[comp["title"].casefold()] = cid
        matches = difflib.get_close_matches(query.casefold(), [c.casefold() for c in candidates], n=limit * 2, cutoff=0.45)
        ordered: list[str] = []
        for m in matches:
            cid = id_by_name[m]
            if cid not in ordered:
                ordered.append(cid)
            if len(ordered) >= limit:
                break
        return ordered

    def _api_component_doc(self, component_id: str) -> dict[str, Any] | None:
        if self.api_catalog is None:
            return None
        return next(
            (item for item in self.api_catalog.get("components", []) if item.get("id") == component_id),
            None,
        )

    def _python_snippet(self, route_id: str, sample_id: str) -> str | None:
        snippets = self.python_snippets
        if snippets is None:
            return None
        source = snippets["by_route"].get((route_id, sample_id))
        if source is not None:
            return source
        matches = snippets["by_sample"].get(sample_id, [])
        return matches[0]["source"] if len(matches) == 1 else None

    @lru_cache(maxsize=1)
    def _known_symbol_headers(self) -> dict[str, list[str]]:
        mapping: dict[str, list[str]] = {}

        def add(sym: str, rel: str) -> None:
            for key in (sym, sym.casefold()):
                bucket = mapping.setdefault(key, [])
                if rel not in bucket:
                    bucket.append(rel)

        for comp in self.ai_catalog["components"]:
            decl = comp.get("cpp", {}).get("declaration")
            if not decl:
                continue
            add(comp["title"], decl)
            add(comp["cpp"]["qualified_type"], decl)
        if self.api_catalog is not None:
            for hdr in self.api_catalog.get("public_headers", []):
                src = hdr.get("source")
                if not src:
                    continue
                for decl in hdr.get("declarations", []):
                    add(decl, src)
        return mapping

    def _fallback_install_headers(self) -> dict[str, str]:
        if self._install_header_cache is not None:
            return self._install_header_cache
        mapping: dict[str, str] = {}
        cmake_path = self._checkout_file("cmake/FluentQtInstallHeaders.cmake")
        if cmake_path is not None and self.project_root is not None:
            text = cmake_path.read_text(encoding="utf-8")
            for rel in HEADER_ENTRY_RE.findall(text):
                if rel.startswith("src/"):
                    stem = Path(rel).stem
                    mapping.setdefault(stem.casefold(), rel)
        self._install_header_cache = mapping
        return mapping

    def _parse_header_rel(self, rel_path: str) -> list[dict[str, Any]]:
        if rel_path in self._header_cache:
            return self._header_cache[rel_path]
        if self.project_root is None or self._public_api is None:
            return []
        full_path = self.project_root / rel_path
        if not full_path.is_file():
            self._header_cache[rel_path] = []
            return []
        records = self._public_api.parse_header(full_path.read_text(encoding="utf-8"), rel_path)
        self._header_cache[rel_path] = records
        return records

    def resolve_header_record(self, symbol: str) -> tuple[dict[str, Any] | None, dict[str, Any] | None]:
        """Resolve a symbol or component identifier to (header_record, matching_ai_component)."""
        comp = self.resolve_component(symbol)
        if comp is not None:
            target_qname = comp["cpp"]["qualified_type"]
            target_name = comp["title"]
            decl_rel = comp["cpp"]["declaration"]
            if self.has_public_headers:
                for rec in self._parse_header_rel(decl_rel):
                    if rec.get("qualified_name") == target_qname or rec.get("name") == target_name:
                        return rec, comp
            return None, comp

        if not self.has_public_headers:
            return None, None

        needle = symbol.strip()
        short_name = needle.split("::")[-1]
        symbol_headers = self._known_symbol_headers()
        candidate_rels = list(symbol_headers.get(needle) or symbol_headers.get(needle.casefold()) or [])
        if not candidate_rels:
            candidate_rels = list(symbol_headers.get(short_name) or symbol_headers.get(short_name.casefold()) or [])
        if not candidate_rels:
            install_map = self._fallback_install_headers()
            fallback_rel = install_map.get(short_name.casefold())
            if fallback_rel:
                candidate_rels.append(fallback_rel)
        if not candidate_rels and "::" not in needle:
            # Last-resort scan across installed public headers under src/ for nested/non-stem declarations.
            install_map = self._fallback_install_headers()
            for rel in install_map.values():
                for rec in self._parse_header_rel(rel):
                    if rec.get("name", "").casefold() == short_name.casefold():
                        return rec, self.resolve_component(rec["name"])

        for rel in candidate_rels:
            records = self._parse_header_rel(rel)
            exact = next(
                (
                    rec
                    for rec in records
                    if rec.get("qualified_name", "").casefold() == needle.casefold()
                    or rec.get("name", "").casefold() == short_name.casefold()
                ),
                None,
            )
            if exact is not None:
                return exact, self.resolve_component(exact["name"])
        return None, None

    def symbol_suggestions(self, symbol: str, limit: int = 5) -> list[str]:
        pool: set[str] = set()
        for comp in self.ai_catalog["components"]:
            pool.add(comp["id"])
            pool.add(comp["title"])
        for hdr in (self.api_catalog or {}).get("public_headers", []):
            for decl in hdr.get("declarations", []):
                pool.add(decl)
        pool.update(self._fallback_install_headers().keys())
        sorted_pool = sorted(pool)
        folded = {item.casefold(): item for item in sorted_pool}
        matches = difflib.get_close_matches(symbol.casefold(), list(folded.keys()), n=limit, cutoff=0.45)
        return [folded[m] for m in matches]

    def inherited_fluent_records(self, record: dict[str, Any]) -> list[dict[str, Any]]:
        seen = {record.get("qualified_name")}
        ancestors: list[dict[str, Any]] = []
        queue = list(record.get("bases", []))
        while queue:
            base_name = queue.pop(0)
            if base_name.startswith("Q") and base_name != "QMLPlus":
                continue
            base_rec, _ = self.resolve_header_record(base_name)
            if base_rec is not None and base_rec.get("qualified_name") not in seen:
                seen.add(base_rec["qualified_name"])
                ancestors.append(base_rec)
                queue.extend(base_rec.get("bases", []))
        return ancestors

    def _python_binding_summary(
        self,
        record: dict[str, Any] | None,
        comp: dict[str, Any] | None,
        ancestors: list[dict[str, Any]],
    ) -> dict[str, Any]:
        symbol_name = record["name"] if record is not None else (comp["title"] if comp else "")
        binding = comp.get("python") if comp is not None else None
        manifest = self.python_manifest
        module_name, build_option = _python_module_from_manifest(binding or {}, manifest, symbol_name)
        in_manifest = False
        manifest_methods: list[str] = []
        if manifest is not None:
            for base_rec in ([record] if record is not None else []) + ancestors:
                if base_rec is None:
                    continue
                bname = base_rec["name"]
                if bname in manifest.get("classes", []) or bname in manifest.get("enums", []):
                    if base_rec is record:
                        in_manifest = True
                    manifest_methods.extend(manifest.get("methods", {}).get(bname, []))
                for mod_info in manifest.get("optional_modules", {}).values():
                    if bname in mod_info.get("classes", []):
                        if base_rec is record:
                            in_manifest = True
                        manifest_methods.extend(mod_info.get("methods", {}).get(bname, []))
            if not in_manifest and symbol_name in manifest.get("classes", []):
                in_manifest = True
                manifest_methods.extend(manifest.get("methods", {}).get(symbol_name, []))
        manifest_method_set = list(dict.fromkeys(manifest_methods))

        ts = self.typesystem_info()
        removed_raw: set[str] = set()
        added_raw: set[str] = set()
        ext_methods: dict[str, dict[str, Any]] = {}
        for base_rec in ([record] if record is not None else []) + ancestors:
            if base_rec is None:
                continue
            bname = base_rec["name"]
            if bname in ts:
                removed_raw.update(ts[bname]["removed"])
                added_raw.update(ts[bname]["added"])
            b_comp = self.resolve_component(bname)
            b_mod, _ = _python_module_from_manifest((b_comp or {}).get("python") or {}, manifest, bname)
            if b_mod or module_name:
                ext_methods.update(self._python_extension_methods(b_mod or module_name, bname))

        effective_removed = sorted(
            m
            for m in removed_raw
            if m not in added_raw and m not in manifest_method_set and m not in ext_methods
        )
        available = True
        if comp is not None and comp.get("python") is None:
            available = False
        elif manifest is not None and not in_manifest and module_name is None:
            available = False
        return {
            "available": available,
            "module": module_name,
            "build_option": build_option,
            "in_manifest": in_manifest,
            "manifest_methods": manifest_method_set,
            "removed_in_typesystem": effective_removed,
            "python_extensions": ext_methods,
            "deprecations": (manifest or {}).get("deprecations", []),
        }

    # --- Tool implementations ---

    def overview(
        self,
        *,
        include_categories: bool = True,
        include_patterns: bool = False,
        include_guides: bool = False,
    ) -> dict[str, Any]:
        ai = self.ai_catalog
        blocks_count = 0
        manifest_path = self.blocks_manifest_path
        blocks_mod = self.fluentqt_blocks
        if manifest_path is not None and blocks_mod is not None:
            blocks_count = len(blocks_mod.load_manifest(manifest_path).get("blocks", {}))
        result: dict[str, Any] = {
            "project": ai.get("project", {}),
            "counts": {
                "components": len(ai.get("components", [])),
                "samples": sum(len(c.get("samples", [])) for c in ai.get("components", [])),
                "categories": len(ai.get("categories", [])),
                "application_patterns": len(ai.get("application_patterns", [])),
                "integration_patterns": len(ai.get("integration_patterns", [])),
                "selection_guides": len(ai.get("selection_guides", [])),
                "routes": len(ai.get("routes", [])),
                "blocks": blocks_count,
            },
            "sources": self.sources_status(),
        }
        if include_categories:
            result["categories"] = [
                {
                    "id": cat["id"],
                    "title": cat["title"],
                    "count": sum(1 for c in ai["components"] if c["category_id"] == cat["id"]),
                }
                for cat in ai.get("categories", [])
            ]
        if include_patterns:
            result["application_patterns"] = [
                {"id": p["id"], "title": p["title"], "components": p["components"]}
                for p in ai.get("application_patterns", [])
            ]
            result["integration_patterns"] = [
                {"id": p["id"], "title": p["title"], "window_ownership": p["window_ownership"]}
                for p in ai.get("integration_patterns", [])
            ]
        if include_guides:
            result["selection_guides"] = [
                {"id": g["id"], "question": g["question"], "candidate_ids": [c["component_id"] for c in g["candidates"]]}
                for g in ai.get("selection_guides", [])
            ]
        return result

    def _cjk_search(self, query: str) -> list[dict[str, Any]]:
        api = self.api_catalog
        if api is None:
            return []
        folded = query.strip().casefold()
        cjk_chunks = CJK_RE.findall(folded)
        scored: list[tuple[int, str, dict[str, Any]]] = []
        for item in api.get("components", []):
            cid = item["id"]
            ai_comp = self._query_catalog.component_by_id(self.ai_catalog, cid)
            if ai_comp is None:
                continue
            doc = item.get("documentation", {})
            zh_name = str(doc.get("name", {}).get("zh", "")).casefold()
            zh_desc = str(doc.get("description", {}).get("zh", "")).casefold()
            zh_usage = str(doc.get("usage", {}).get("zh", "")).casefold() if isinstance(doc.get("usage"), dict) else ""
            score = 0
            if folded == zh_name:
                score += 2000
            elif folded in zh_name:
                score += 400
            if folded in zh_desc:
                score += 180
            if folded in zh_usage:
                score += 90
            if not score and cjk_chunks:
                combined = f"{zh_name} {zh_desc} {zh_usage}"
                hits = sum(1 for ch in set(cjk_chunks) if ch in combined)
                if hits == len(set(cjk_chunks)):
                    score += 40 + hits * 10
            if score > 0:
                scored.append((score, cid, ai_comp))
        scored.sort(key=lambda entry: (-entry[0], entry[1]))
        return [comp for _, _, comp in scored]

    def search_components(
        self,
        *,
        query: str,
        category: str | None = None,
        cmake_target: str | None = None,
        python_only: bool = False,
        limit: int = DEFAULT_SEARCH_LIMIT,
    ) -> dict[str, Any]:
        total_comps = len(self.ai_catalog.get("components", []))
        candidates: list[dict[str, Any]] = []
        seen_ids: set[str] = set()

        def append_candidate(comp: dict[str, Any]) -> None:
            cid = comp["id"]
            if cid not in seen_ids:
                seen_ids.add(cid)
                candidates.append(comp)

        has_cjk = bool(CJK_RE.search(query))
        if has_cjk:
            for comp in self._cjk_search(query):
                append_candidate(comp)
            ascii_query = " ".join(self._query_catalog.TERM_PATTERN.findall(query))
            if ascii_query:
                for comp in self._query_catalog.search_components(self.ai_catalog, ascii_query, limit=total_comps):
                    append_candidate(comp)
        else:
            for comp in self._query_catalog.search_components(self.ai_catalog, query, limit=total_comps):
                append_candidate(comp)
            exact = self.resolve_component(query)
            if exact is not None and exact["id"] not in seen_ids:
                candidates.insert(0, exact)
                seen_ids.add(exact["id"])

        filtered: list[dict[str, Any]] = []
        for comp in candidates:
            if category is not None and comp["category_id"] != category:
                continue
            if cmake_target is not None and comp["cpp"]["cmake_target"] != cmake_target:
                continue
            if python_only and comp["python"] is None:
                continue
            api_doc = self._api_component_doc(comp["id"])
            zh_doc = api_doc.get("documentation", {}) if api_doc else {}
            card: dict[str, Any] = {
                "id": comp["id"],
                "title": comp["title"],
                "category_id": comp["category_id"],
                "description": comp["description"],
                "cpp": comp["cpp"],
                "python": comp["python"],
                "capabilities": comp["capabilities"],
                "sample_ids": [s["id"] for s in comp.get("samples", [])],
            }
            zh_name = zh_doc.get("name", {}).get("zh")
            zh_desc = zh_doc.get("description", {}).get("zh")
            if zh_name:
                card["name_zh"] = zh_name
            if zh_desc:
                card["description_zh"] = zh_desc
            filtered.append(card)
            if len(filtered) >= limit:
                break

        return {
            "query": query,
            "total": len(filtered),
            "results": filtered,
        }

    def get_component(
        self,
        *,
        component: str,
        include_samples: bool = False,
        include_api_summary: bool = True,
    ) -> tuple[dict[str, Any], bool]:
        comp = self.resolve_component(component)
        if comp is None:
            return (
                {
                    "error": f"Unknown component: {component}",
                    "suggestions": self.component_suggestions(component),
                },
                True,
            )

        cid = comp["id"]
        result: dict[str, Any] = {
            "id": cid,
            "title": comp["title"],
            "category_id": comp["category_id"],
            "description": comp["description"],
            "capabilities": comp["capabilities"],
            "search_terms": comp["search_terms"],
            "cpp": comp["cpp"],
            "python": comp["python"],
            "tests": comp.get("tests", []),
            "gallery": comp.get("gallery", {}),
        }

        api_doc = self._api_component_doc(cid)
        if api_doc is not None and "documentation" in api_doc:
            result["documentation"] = api_doc["documentation"]

        if self.accessibility is not None and cid in self.accessibility:
            result["accessibility"] = self.accessibility[cid]

        related_guides = [
            {"id": g["id"], "question": g["question"]}
            for g in self.ai_catalog.get("selection_guides", [])
            if any(cand["component_id"] == cid for cand in g.get("candidates", []))
        ]
        related_patterns = [
            {"id": p["id"], "title": p["title"], "preferred_integrations": p.get("preferred_integrations", [])}
            for p in self.ai_catalog.get("application_patterns", [])
            if cid in p.get("components", [])
        ]
        result["related_guides"] = related_guides
        result["related_patterns"] = related_patterns

        pg_map = self.playgrounds
        if pg_map is not None and cid in pg_map:
            pg = pg_map[cid]
            compact_props = []
            for prop in pg.get("properties", []):
                entry: dict[str, Any] = {
                    "id": prop["id"],
                    "type": prop.get("type"),
                }
                for key in ("property", "setter", "default", "options", "minimum", "maximum", "maximumLength", "nullable"):
                    if key in prop:
                        entry[key] = prop[key]
                compact_props.append(entry)
            result["playground_properties"] = compact_props

        route = comp.get("gallery", {}).get("route", cid)
        summaries = []
        full_samples = []
        for sample in comp.get("samples", []):
            py_src = self._python_snippet(route, sample["id"])
            summaries.append(
                {
                    "id": sample["id"],
                    "title": sample["title"],
                    "description": sample.get("description", ""),
                    "python_available": py_src is not None,
                }
            )
            if include_samples:
                full_samples.append(
                    {
                        "id": sample["id"],
                        "title": sample["title"],
                        "description": sample.get("description", ""),
                        "cpp_snippet": sample.get("cpp_snippet", ""),
                        "python_snippet": py_src,
                    }
                )
        result["sample_summaries"] = summaries
        if include_samples:
            result["samples"] = full_samples

        if include_api_summary and self.has_public_headers:
            record, _ = self.resolve_header_record(cid)
            if record is not None:
                members = record.get("members", [])
                enums = {}
                for m in members:
                    if m["kind"] == "enums" and m.get("access") == "public":
                        enums[m["name"]] = [v["name"] for v in m.get("values", [])]
                result["api_summary"] = {
                    "bases": record.get("bases", []),
                    "property_names": [m["name"] for m in members if m["kind"] == "properties"],
                    "enums": enums,
                    "signal_names": [m["name"] for m in members if m["kind"] == "signals"],
                    "public_method_count": sum(
                        1 for m in members if m["kind"] == "methods" and m.get("access") == "public"
                    ),
                    "constructors": [
                        m["signature"] for m in members if m["kind"] == "constructors" and m.get("access") == "public"
                    ],
                }
        return result, False

    def _format_description(self, desc: dict[str, Any], language: str) -> Any:
        en = desc.get("en", "")
        zh = desc.get("zh", "")
        if language == "en":
            return en
        if language == "zh":
            return zh or en
        return {"en": en, "zh": zh}

    def get_api(
        self,
        *,
        symbol: str,
        kinds: list[str] | None = None,
        filter_text: str | None = None,
        include_inherited: bool = False,
        language: str = "both",
        limit: int = DEFAULT_MEMBER_LIMIT,
    ) -> tuple[dict[str, Any], bool]:
        if not self.has_public_headers:
            return (
                {
                    "error": (
                        "Public C++ header inspection is unavailable in standalone --catalog mode. "
                        "Launch fluentqt_catalog_mcp.py with --project-root <FluentQt checkout> to inspect C++ headers."
                    )
                },
                True,
            )
        record, comp = self.resolve_header_record(symbol)
        if record is None:
            return (
                {
                    "error": f"Unknown public C++ symbol: {symbol}",
                    "suggestions": self.symbol_suggestions(symbol),
                },
                True,
            )

        ancestors = self.inherited_fluent_records(record)
        chain = [record, *ancestors] if include_inherited else [record]
        requested_kinds = set(kinds) if kinds is not None else None
        include_destructors = requested_kinds is not None and "destructors" in requested_kinds
        filter_folded = filter_text.casefold() if filter_text else None

        collected: list[dict[str, Any]] = []
        seen_keys: set[tuple[str, str]] = set()
        for idx, rec in enumerate(chain):
            is_inherited = idx > 0
            for member in rec.get("members", []):
                mkind = member["kind"]
                if mkind != "signals" and member.get("access") != "public":
                    continue
                if mkind == "destructors" and not include_destructors:
                    continue
                if requested_kinds is not None and mkind not in requested_kinds:
                    continue
                dedupe_key = (mkind, member["signature"])
                if dedupe_key in seen_keys:
                    continue
                seen_keys.add(dedupe_key)
                if filter_folded:
                    haystack = f"{member['name']} {member['signature']}".casefold()
                    if filter_folded not in haystack:
                        continue
                item: dict[str, Any] = {
                    "kind": mkind,
                    "name": member["name"],
                    "signature": member["signature"],
                    "description": self._format_description(member.get("description", {}), language),
                    "line": member.get("line"),
                }
                if mkind == "properties":
                    for pkey in ("type", "read", "write", "reset", "notify"):
                        if member.get(pkey) is not None:
                            item[pkey] = member[pkey]
                elif mkind == "enums":
                    item["values"] = [
                        {
                            "name": v["name"],
                            "signature": v.get("signature", v["name"]),
                            "description": self._format_description(v.get("description", {}), language),
                        }
                        for v in member.get("values", [])
                    ]
                if is_inherited:
                    item["declared_in"] = rec.get("qualified_name")
                collected.append(item)

        py_summary = self._python_binding_summary(record, comp, ancestors)
        if py_summary["python_extensions"] and (requested_kinds is None or "methods" in requested_kinds):
            known_names = {m["name"] for m in collected}
            for ext_name, ext_meta in py_summary["python_extensions"].items():
                if ext_name in known_names:
                    continue
                if filter_folded and filter_folded not in f"{ext_name} {ext_meta['signature']}".casefold():
                    continue
                collected.append(
                    {
                        "kind": "methods",
                        "name": ext_meta["name"],
                        "signature": ext_meta["signature"],
                        "description": self._format_description(ext_meta["description"], language),
                        "line": ext_meta.get("line"),
                        "python_only": True,
                    }
                )

        total = len(collected)
        truncated = total > limit
        sliced = collected[:limit]

        response: dict[str, Any] = {
            "symbol": record["name"],
            "qualified_name": record["qualified_name"],
            "kind": record["kind"],
            "header": record["source"],
            "bases": record.get("bases", []),
            "inherited_fluent_bases": [a["qualified_name"] for a in ancestors],
            "description": self._format_description(record.get("description", {}), language),
            "python_binding": {k: v for k, v in py_summary.items() if k != "python_extensions"},
            "total_members": total,
            "truncated": truncated,
            "members": sliced,
        }
        if comp is not None and self.playgrounds is not None and comp["id"] in self.playgrounds:
            response["playground_defaults"] = {
                prop["id"]: prop.get("default")
                for prop in self.playgrounds[comp["id"]].get("properties", [])
                if "default" in prop
            }
        return response, False

    def get_samples(
        self,
        *,
        component: str | None = None,
        sample_id: str | None = None,
        language: str = "both",
        max_chars: int = DEFAULT_MAX_SAMPLE_CHARS,
    ) -> tuple[dict[str, Any], bool]:
        if component is not None:
            comp = self.resolve_component(component)
            if comp is None:
                return (
                    {
                        "error": f"Unknown component: {component}",
                        "suggestions": self.component_suggestions(component),
                    },
                    True,
                )
            components_to_scan = [comp]
        else:
            components_to_scan = self.ai_catalog.get("components", [])

        matches: list[dict[str, Any]] = []
        all_sample_ids: list[str] = []
        for comp in components_to_scan:
            route = comp.get("gallery", {}).get("route", comp["id"])
            gallery_source = comp.get("gallery", {}).get("sample_source", "")
            for sample in comp.get("samples", []):
                all_sample_ids.append(sample["id"])
                if sample_id is not None and sample["id"] != sample_id:
                    continue
                entry: dict[str, Any] = {
                    "component_id": comp["id"],
                    "component_title": comp["title"],
                    "sample_id": sample["id"],
                    "title": sample["title"],
                    "description": sample.get("description", ""),
                    "gallery_source": gallery_source,
                }
                if language in ("both", "cpp"):
                    cpp = sample.get("cpp_snippet", "")
                    cpp_trunc = len(cpp) > max_chars
                    entry["cpp_snippet"] = cpp[:max_chars] if cpp_trunc else cpp
                    entry["cpp_truncated"] = cpp_trunc
                if language in ("both", "python"):
                    py_src = self._python_snippet(route, sample["id"])
                    if py_src is None:
                        entry["python_snippet"] = None
                        entry["python_truncated"] = False
                    else:
                        py_trunc = len(py_src) > max_chars
                        entry["python_snippet"] = py_src[:max_chars] if py_trunc else py_src
                        entry["python_truncated"] = py_trunc
                matches.append(entry)

        if not matches:
            suggestions = difflib.get_close_matches(sample_id or "", all_sample_ids, n=5, cutoff=0.45)
            return (
                {
                    "error": f"No matching sample found (component={component!r}, sample_id={sample_id!r}).",
                    "suggestions": suggestions,
                },
                True,
            )
        return {"total": len(matches), "samples": matches}, False

    def get_guidance(
        self,
        *,
        pattern_id: str | None = None,
        guide_id: str | None = None,
        query: str | None = None,
    ) -> tuple[dict[str, Any], bool]:
        if pattern_id is not None or guide_id is not None:
            payload: dict[str, Any] = {}
            if pattern_id is not None:
                pattern = self._query_catalog.pattern_by_id(self.ai_catalog, pattern_id)
                if pattern is None:
                    ids = [
                        p["id"]
                        for p in (
                            *self.ai_catalog.get("application_patterns", []),
                            *self.ai_catalog.get("integration_patterns", []),
                        )
                    ]
                    return (
                        {
                            "error": f"Unknown pattern_id: {pattern_id}",
                            "suggestions": difflib.get_close_matches(pattern_id, ids, n=5, cutoff=0.4),
                        },
                        True,
                    )
                if guide_id is None:
                    return pattern, False
                payload["pattern"] = pattern
            if guide_id is not None:
                guide = self._query_catalog.guide_by_id(self.ai_catalog, guide_id)
                if guide is None:
                    ids = [g["id"] for g in self.ai_catalog.get("selection_guides", [])]
                    return (
                        {
                            "error": f"Unknown guide_id: {guide_id}",
                            "suggestions": difflib.get_close_matches(guide_id, ids, n=5, cutoff=0.4),
                        },
                        True,
                    )
                if pattern_id is None:
                    return guide, False
                payload["guide"] = guide
            return payload, False

        app_patterns = self.ai_catalog.get("application_patterns", [])
        int_patterns = self.ai_catalog.get("integration_patterns", [])
        guides = self.ai_catalog.get("selection_guides", [])
        if query is not None:
            q = query.casefold()
            app_patterns = [p for p in app_patterns if q in json.dumps(p, ensure_ascii=False).casefold()]
            int_patterns = [p for p in int_patterns if q in json.dumps(p, ensure_ascii=False).casefold()]
            guides = [g for g in guides if q in json.dumps(g, ensure_ascii=False).casefold()]
            return {
                "query": query,
                "application_patterns": app_patterns,
                "integration_patterns": int_patterns,
                "selection_guides": guides,
            }, False

        return {
            "application_patterns": [
                {"id": p["id"], "title": p["title"], "components": p["components"]} for p in app_patterns
            ],
            "integration_patterns": [
                {"id": p["id"], "title": p["title"], "window_ownership": p["window_ownership"]} for p in int_patterns
            ],
            "selection_guides": [
                {
                    "id": g["id"],
                    "question": g["question"],
                    "candidates": [c["component_id"] for c in g["candidates"]],
                }
                for g in guides
            ],
        }, False

    def get_blocks(
        self,
        *,
        block_id: str | None = None,
        query: str | None = None,
        category: str | None = None,
        language: str = "both",
        include_files: bool = False,
        namespace: str = "app_ui",
        class_prefix: str = "",
        include_prefix: str = "",
        max_chars: int = DEFAULT_MAX_BLOCK_CHARS,
    ) -> tuple[dict[str, Any], bool]:
        manifest_path = self.blocks_manifest_path
        blocks_mod = self.fluentqt_blocks
        if manifest_path is None or blocks_mod is None:
            return (
                {
                    "error": (
                        "Source blocks registry requires a FluentQt checkout or SDK onboarding layout "
                        "(--project-root)."
                    ),
                    "available_in_standalone": False,
                },
                True,
            )

        blocks_root = manifest_path.parent
        if block_id is not None:
            try:
                details = blocks_mod.get_block(
                    block_id,
                    language=language,
                    include_files=include_files,
                    namespace=namespace,
                    class_prefix=class_prefix,
                    include_prefix=include_prefix,
                    blocks_root=blocks_root,
                    manifest_path=manifest_path,
                )
            except blocks_mod.BlockError as error:
                manifest = blocks_mod.load_manifest(manifest_path)
                return (
                    {
                        "error": str(error),
                        "available_blocks": sorted(manifest["blocks"].keys()),
                    },
                    True,
                )

            if include_files:
                remaining = max_chars
                any_truncated = False
                for variant in details.get("variants", {}).values():
                    for file_entry in variant.get("rendered_files", []):
                        content = file_entry["content"]
                        if len(content) <= remaining:
                            file_entry["truncated"] = False
                            remaining -= len(content)
                        elif remaining > 0:
                            file_entry["content"] = content[:remaining]
                            file_entry["truncated"] = True
                            remaining = 0
                            any_truncated = True
                        else:
                            file_entry["content"] = ""
                            file_entry["truncated"] = True
                            any_truncated = True
                details["truncated"] = any_truncated
                details["max_chars"] = max_chars
            return details, False

        list_lang = "all" if language == "both" else language
        items = blocks_mod.list_blocks(
            language=list_lang,
            category=category,
            query=query,
            manifest_path=manifest_path,
        )
        note = (
            "Pass block_id with include_files=true to fetch rendered source files."
            if include_files
            else "Copy a block into a project via 'fluentqt add <block_id> <target_dir>'."
        )
        return {"count": len(items), "blocks": items, "note": note}, False

    def _qt_base_tier(self, bases: list[str]) -> tuple[dict[str, str], set[str]]:
        base_set = set(bases)
        if any(b in base_set for b in ("Button", "CheckBox", "RadioButton", "ToggleButton", "QAbstractButton", "QPushButton", "QCheckBox", "QRadioButton")):
            return QT_BUTTON_PROPERTIES, QT_BUTTON_METHODS
        if any(
            b in base_set
            for b in ("QWidget", "QFrame", "QScrollArea", "QAbstractScrollArea", "QAbstractItemView", "QTableView", "QTreeView", "QListView", "QComboBox", "QLineEdit", "QPlainTextEdit", "QTextEdit", "QSlider", "FluentElement")
        ):
            return QT_WIDGET_PROPERTIES, QT_WIDGET_METHODS
        if any(b.startswith("Q") and b != "QMLPlus" for b in base_set):
            return QT_OBJECT_PROPERTIES, QT_OBJECT_METHODS
        return {}, set()

    def _check_scalar_type(self, cpp_type: str, value: Any, enum_names: set[str]) -> str | None:
        if value is None:
            return None
        base_type = cpp_type.split("::")[-1].strip()
        if base_type in enum_names:
            if not isinstance(value, str):
                return f"Expected enum string value for {cpp_type}, got {type(value).__name__}."
            return None
        if base_type == "bool":
            if not isinstance(value, bool):
                return f"Expected boolean for {cpp_type}, got {type(value).__name__}."
        elif base_type in ("int", "qint64", "uint", "qsizetype", "long"):
            if not isinstance(value, int) or isinstance(value, bool):
                return f"Expected integer for {cpp_type}, got {type(value).__name__}."
        elif base_type in ("double", "float", "qreal"):
            if not isinstance(value, (int, float)) or isinstance(value, bool):
                return f"Expected number for {cpp_type}, got {type(value).__name__}."
        elif base_type == "QString":
            if not isinstance(value, str):
                return f"Expected string for {cpp_type}, got {type(value).__name__}."
        return None

    def validate_usage(
        self,
        *,
        symbol: str,
        language: str = "cpp",
        properties: dict[str, Any] | None = None,
        members: list[str] | None = None,
        enum_values: dict[str, str] | None = None,
    ) -> tuple[dict[str, Any], bool]:
        properties = properties or {}
        members = members or []
        enum_values = enum_values or {}

        record, comp = self.resolve_header_record(symbol)
        if record is None and comp is None:
            return (
                {
                    "error": f"Unknown FluentQt symbol: {symbol}",
                    "suggestions": self.symbol_suggestions(symbol),
                },
                True,
            )

        errors: list[dict[str, Any]] = []
        warnings: list[dict[str, Any]] = []

        if record is None:
            # Component exists in AI catalog, but C++ public headers are not available.
            assert comp is not None
            if language == "python" and comp.get("python") is None:
                errors.append(
                    {
                        "kind": "cpp_only_symbol",
                        "symbol": comp["title"],
                        "message": f"{comp['title']} is C++-only and is not exported in PySide6 bindings.",
                    }
                )
            warnings.append(
                {
                    "kind": "missing_headers",
                    "message": (
                        "C++ headers are not available in standalone --catalog mode; "
                        "property, member, and enum checks were skipped."
                    ),
                }
            )
            return (
                {
                    "valid": len(errors) == 0,
                    "partial": True,
                    "language": language,
                    "symbol": comp["title"],
                    "checked": {"properties": {}, "members": {}, "enums": {}},
                    "errors": errors,
                    "warnings": warnings,
                    "note": QT_VALIDATION_NOTE,
                },
                False,
            )

        ancestors = self.inherited_fluent_records(record)
        chain = [record, *ancestors]
        py_summary = self._python_binding_summary(record, comp, ancestors)
        if language == "python" and not py_summary["available"]:
            errors.append(
                {
                    "kind": "cpp_only_symbol",
                    "symbol": record["qualified_name"],
                    "message": f"{record['name']} is not exported in FluentQt PySide6 bindings.",
                }
            )

        merged_props: dict[str, dict[str, Any]] = {}
        merged_enums: dict[str, list[str]] = {}
        merged_members: dict[str, str] = {}
        all_bases: list[str] = []
        for rec in chain:
            all_bases.extend(rec.get("bases", []))
            for m in rec.get("members", []):
                mkind = m["kind"]
                if mkind != "signals" and m.get("access") != "public":
                    continue
                if mkind == "properties":
                    merged_props.setdefault(m["name"], m)
                    for accessor_key in ("read", "write", "reset", "notify"):
                        acc = m.get(accessor_key)
                        if acc:
                            merged_members.setdefault(acc, "cpp_header")
                elif mkind == "enums":
                    merged_enums.setdefault(m["name"], [v["name"] for v in m.get("values", [])])
                elif mkind in ("methods", "signals", "slots"):
                    merged_members.setdefault(m["name"], "cpp_header")

        manifest_set = set(py_summary["manifest_methods"])
        removed_set = set(py_summary["removed_in_typesystem"])
        py_ext_set = set(py_summary["python_extensions"])
        for mname in manifest_set:
            merged_members.setdefault(mname, "manifest")
        for mname in py_ext_set:
            merged_members.setdefault(mname, "python_extension")

        qt_props, qt_methods = self._qt_base_tier(all_bases)
        enum_name_set = set(merged_enums)
        checked_props: dict[str, Any] = {}
        checked_members: dict[str, Any] = {}
        checked_enums: dict[str, Any] = {}

        # Validate properties
        for prop_name, prop_val in properties.items():
            if prop_name in merged_props:
                prop_meta = merged_props[prop_name]
                writer = prop_meta.get("write")
                if not writer:
                    errors.append(
                        {
                            "kind": "read_only_property",
                            "property": prop_name,
                            "message": f"Property {prop_name} on {record['name']} is read-only.",
                        }
                    )
                    continue
                if language == "python" and writer in removed_set:
                    suggestions = difflib.get_close_matches(
                        writer,
                        [m for m in sorted(merged_members) if m not in removed_set],
                        n=4,
                        cutoff=0.4,
                    )
                    errors.append(
                        {
                            "kind": "removed_in_python_binding",
                            "property": prop_name,
                            "setter": writer,
                            "message": f"Setter {writer}() for property {prop_name} is removed in PySide6 bindings.",
                            "suggestions": suggestions,
                        }
                    )
                    continue
                type_err = self._check_scalar_type(prop_meta.get("type", ""), prop_val, enum_name_set)
                if type_err is not None:
                    errors.append(
                        {
                            "kind": "invalid_property_type",
                            "property": prop_name,
                            "expected_type": prop_meta.get("type", ""),
                            "message": type_err,
                        }
                    )
                    continue
                enum_key = prop_meta.get("type", "").split("::")[-1].strip()
                if enum_key in merged_enums and isinstance(prop_val, str):
                    valid_vals = merged_enums[enum_key]
                    token = prop_val.split("::")[-1].split(".")[-1]
                    if token not in valid_vals:
                        errors.append(
                            {
                                "kind": "invalid_enum_value",
                                "property": prop_name,
                                "enum": enum_key,
                                "value": prop_val,
                                "message": f"Invalid value {prop_val!r} for enum {enum_key}.",
                                "valid_values": valid_vals,
                                "suggestions": difflib.get_close_matches(token, valid_vals, n=4, cutoff=0.4),
                            }
                        )
                        continue
                checked_props[prop_name] = {
                    "source": "fluent_header",
                    "type": prop_meta.get("type", ""),
                    "setter": writer,
                }
            elif prop_name in qt_props:
                type_err = self._check_scalar_type(qt_props[prop_name], prop_val, set())
                if type_err is not None:
                    errors.append(
                        {
                            "kind": "invalid_property_type",
                            "property": prop_name,
                            "expected_type": qt_props[prop_name],
                            "message": type_err,
                        }
                    )
                    continue
                checked_props[prop_name] = {"source": "qt_base", "type": qt_props[prop_name]}
            else:
                pool = sorted(set(merged_props) | set(qt_props))
                errors.append(
                    {
                        "kind": "unknown_property",
                        "property": prop_name,
                        "message": f"Unknown property {prop_name} on {record['name']}.",
                        "suggestions": difflib.get_close_matches(prop_name, pool, n=5, cutoff=0.4),
                    }
                )

        # Validate members
        non_removed_python_pool = sorted((set(merged_members) | manifest_set | py_ext_set) - removed_set)
        for member_name in members:
            if language == "python" and member_name in removed_set:
                errors.append(
                    {
                        "kind": "removed_in_python_binding",
                        "member": member_name,
                        "message": f"Member {member_name} on {record['name']} is removed in PySide6 typesystem.",
                        "suggestions": difflib.get_close_matches(member_name, non_removed_python_pool, n=5, cutoff=0.4),
                    }
                )
            elif member_name in merged_members:
                if language == "python":
                    status = (
                        "manifest_verified"
                        if member_name in manifest_set or member_name in py_ext_set
                        else "cpp_header_not_removed"
                    )
                else:
                    status = "python_only" if merged_members[member_name] == "python_extension" else "cpp_header"
                if language == "cpp" and status == "python_only":
                    errors.append(
                        {
                            "kind": "python_only_member",
                            "member": member_name,
                            "message": f"Member {member_name} is a Python wrapper helper, not a C++ member on {record['name']}.",
                        }
                    )
                else:
                    checked_members[member_name] = {"source": "fluent", "binding_status": status}
            elif member_name in qt_methods:
                checked_members[member_name] = {"source": "qt_base", "binding_status": "qt_base"}
            else:
                pool = non_removed_python_pool if language == "python" else sorted(set(merged_members) | qt_methods)
                errors.append(
                    {
                        "kind": "unknown_member",
                        "member": member_name,
                        "message": f"Unknown member {member_name} on {record['name']}.",
                        "suggestions": difflib.get_close_matches(member_name, pool, n=5, cutoff=0.4),
                    }
                )

        # Validate enums
        for enum_name, enum_val in enum_values.items():
            if enum_name not in merged_enums:
                errors.append(
                    {
                        "kind": "unknown_enum",
                        "enum": enum_name,
                        "message": f"Unknown enum {enum_name} on {record['name']}.",
                        "suggestions": difflib.get_close_matches(enum_name, sorted(merged_enums), n=5, cutoff=0.4),
                    }
                )
                continue
            valid_vals = merged_enums[enum_name]
            if enum_val not in valid_vals:
                errors.append(
                    {
                        "kind": "invalid_enum_value",
                        "enum": enum_name,
                        "value": enum_val,
                        "message": f"Invalid enumerator {enum_val!r} for {record['name']}::{enum_name}.",
                        "valid_values": valid_vals,
                        "suggestions": difflib.get_close_matches(enum_val, valid_vals, n=4, cutoff=0.4),
                    }
                )
                continue
            checked_enums[enum_name] = {"value": enum_val, "source": "fluent_header"}

        return (
            {
                "valid": len(errors) == 0,
                "partial": False,
                "language": language,
                "symbol": record["qualified_name"],
                "checked": {
                    "properties": checked_props,
                    "members": checked_members,
                    "enums": checked_enums,
                },
                "errors": errors,
                "warnings": warnings,
                "note": QT_VALIDATION_NOTE,
            },
            False,
        )


_UNSET = object()

VALID_API_KINDS = ["properties", "enums", "methods", "signals", "slots", "constructors", "destructors"]

CATALOG_TOOLS = [
    make_tool(
        "catalog_overview",
        "Summarize FluentQt catalog counts, available local documentation/header sources, categories, and optional patterns/guides.",
        {
            "include_categories": {"type": "boolean"},
            "include_patterns": {"type": "boolean"},
            "include_guides": {"type": "boolean"},
        },
        annotations=READ_ONLY_ANNOTATIONS,
    ),
    make_tool(
        "catalog_search_components",
        "Search FluentQt components by English/Chinese keywords, category, CMake target, or PySide6 availability.",
        {
            "query": {"type": "string", "minLength": 1, "maxLength": 512},
            "category": {"type": "string", "minLength": 1},
            "cmake_target": {"type": "string", "minLength": 1},
            "python_only": {"type": "boolean"},
            "limit": {"type": "integer", "minimum": 1, "maximum": 50},
        },
        required=("query",),
        annotations=READ_ONLY_ANNOTATIONS,
    ),
    make_tool(
        "catalog_get_component",
        "Get detailed component metadata, bilingual docs, accessibility coverage, playground properties, and optional API/sample summaries.",
        {
            "component": {"type": "string", "minLength": 1},
            "include_samples": {"type": "boolean"},
            "include_api_summary": {"type": "boolean"},
        },
        required=("component",),
        annotations=READ_ONLY_ANNOTATIONS,
    ),
    make_tool(
        "catalog_get_api",
        "Inspect parsed C++ public header declarations (properties, enums, methods, signals, constructors) and PySide6 binding availability for a component or support class.",
        {
            "symbol": {"type": "string", "minLength": 1},
            "kinds": {"type": "array", "maxItems": 16, "items": {"type": "string", "enum": VALID_API_KINDS}},
            "filter": {"type": "string", "minLength": 1},
            "include_inherited": {"type": "boolean"},
            "language": {"type": "string", "enum": ["both", "en", "zh"]},
            "limit": {"type": "integer", "minimum": 1, "maximum": 300},
        },
        required=("symbol",),
        annotations=READ_ONLY_ANNOTATIONS,
    ),
    make_tool(
        "catalog_get_samples",
        "Fetch Gallery C++ and PySide6 sample snippets by component and/or exact sample_id.",
        {
            "component": {"type": "string", "minLength": 1},
            "sample_id": {"type": "string", "minLength": 1},
            "language": {"type": "string", "enum": ["both", "cpp", "python"]},
            "max_chars": {"type": "integer", "minimum": 200, "maximum": 40000},
        },
        annotations=READ_ONLY_ANNOTATIONS,
    ),
    make_tool(
        "catalog_get_guidance",
        "Read FluentQt selection guides, application architecture patterns, and window-ownership integration patterns.",
        {
            "pattern_id": {"type": "string", "minLength": 1},
            "guide_id": {"type": "string", "minLength": 1},
            "query": {"type": "string", "minLength": 1},
        },
        annotations=READ_ONLY_ANNOTATIONS,
    ),
    make_tool(
        "catalog_validate_usage",
        "Validate property names/types, method/signal calls, and enum values against parsed FluentQt headers and PySide6 binding metadata.",
        {
            "symbol": {"type": "string", "minLength": 1},
            "language": {"type": "string", "enum": ["cpp", "python"]},
            "properties": {
                "type": "object",
                "maxProperties": 64,
                "additionalProperties": {"type": ["string", "number", "boolean", "null"]},
            },
            "members": {
                "type": "array",
                "maxItems": 64,
                "items": {"type": "string", "minLength": 1},
            },
            "enum_values": {
                "type": "object",
                "maxProperties": 64,
                "additionalProperties": {"type": "string", "minLength": 1},
            },
        },
        required=("symbol",),
        annotations=READ_ONLY_ANNOTATIONS,
    ),
    make_tool(
        "catalog_get_blocks",
        "List, inspect, or retrieve rendered copy-and-own FluentQt page blocks (C++ and PySide6) installed via fluentqt add.",
        {
            "block_id": {"type": "string", "minLength": 1},
            "query": {"type": "string", "minLength": 1, "maxLength": 256},
            "category": {"type": "string", "minLength": 1},
            "language": {"type": "string", "enum": ["both", "cpp", "pyside6"]},
            "include_files": {"type": "boolean"},
            "namespace": {"type": "string", "minLength": 1, "maxLength": 128},
            "class_prefix": {"type": "string", "maxLength": 64},
            "include_prefix": {"type": "string", "maxLength": 256},
            "max_chars": {"type": "integer", "minimum": 200, "maximum": 40000},
        },
        annotations=READ_ONLY_ANNOTATIONS,
    ),
]


class CatalogMcpServer(StdioMcpServer):
    """Read-only stdio MCP adapter over FluentQt catalog, header, and PySide6 metadata."""

    def __init__(self, index: CatalogIndex) -> None:
        super().__init__(
            server_name="fluentqt-catalog",
            server_version="1.0.0",
            tools=CATALOG_TOOLS,
            instructions=(
                "Read-only FluentQt catalog and API server. Search components first, inspect exact C++ headers "
                "or PySide6 bindings via catalog_get_api, browse starter blocks via catalog_get_blocks, and verify "
                "generated property/member/enum names with catalog_validate_usage."
            ),
        )
        self.index = index

    def dispatch_tool(self, name: str, arguments: dict[str, Any]) -> dict[str, Any]:
        if name == "catalog_overview":
            payload = self.index.overview(
                include_categories=arguments.get("include_categories", True),
                include_patterns=arguments.get("include_patterns", False),
                include_guides=arguments.get("include_guides", False),
            )
            return json_tool_result(payload)
        if name == "catalog_search_components":
            payload = self.index.search_components(
                query=arguments["query"],
                category=arguments.get("category"),
                cmake_target=arguments.get("cmake_target"),
                python_only=arguments.get("python_only", False),
                limit=arguments.get("limit", DEFAULT_SEARCH_LIMIT),
            )
            return json_tool_result(payload)
        if name == "catalog_get_component":
            payload, is_err = self.index.get_component(
                component=arguments["component"],
                include_samples=arguments.get("include_samples", False),
                include_api_summary=arguments.get("include_api_summary", True),
            )
            return json_tool_result(payload, is_error=is_err)
        if name == "catalog_get_api":
            payload, is_err = self.index.get_api(
                symbol=arguments["symbol"],
                kinds=arguments.get("kinds"),
                filter_text=arguments.get("filter"),
                include_inherited=arguments.get("include_inherited", False),
                language=arguments.get("language", "both"),
                limit=arguments.get("limit", DEFAULT_MEMBER_LIMIT),
            )
            return json_tool_result(payload, is_error=is_err)
        if name == "catalog_get_samples":
            if "component" not in arguments and "sample_id" not in arguments:
                raise ProtocolError(-32602, "Provide at least one of component or sample_id.")
            payload, is_err = self.index.get_samples(
                component=arguments.get("component"),
                sample_id=arguments.get("sample_id"),
                language=arguments.get("language", "both"),
                max_chars=arguments.get("max_chars", DEFAULT_MAX_SAMPLE_CHARS),
            )
            return json_tool_result(payload, is_error=is_err)
        if name == "catalog_get_guidance":
            payload, is_err = self.index.get_guidance(
                pattern_id=arguments.get("pattern_id"),
                guide_id=arguments.get("guide_id"),
                query=arguments.get("query"),
            )
            return json_tool_result(payload, is_error=is_err)
        if name == "catalog_validate_usage":
            payload, is_err = self.index.validate_usage(
                symbol=arguments["symbol"],
                language=arguments.get("language", "cpp"),
                properties=arguments.get("properties"),
                members=arguments.get("members"),
                enum_values=arguments.get("enum_values"),
            )
            return json_tool_result(payload, is_error=is_err)
        if name == "catalog_get_blocks":
            payload, is_err = self.index.get_blocks(
                block_id=arguments.get("block_id"),
                query=arguments.get("query"),
                category=arguments.get("category"),
                language=arguments.get("language", "both"),
                include_files=arguments.get("include_files", False),
                namespace=arguments.get("namespace", "app_ui"),
                class_prefix=arguments.get("class_prefix", ""),
                include_prefix=arguments.get("include_prefix", ""),
                max_chars=arguments.get("max_chars", DEFAULT_MAX_BLOCK_CHARS),
            )
            return json_tool_result(payload, is_error=is_err)
        raise ProtocolError(-32602, "Unknown tool: " + str(name))


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--project-root",
        type=Path,
        help="Path to a FluentQt checkout containing docs/, site/api/, bindings/pyside6/, and src/.",
    )
    parser.add_argument(
        "--catalog",
        type=Path,
        help="Explicit fluentqt-ai-catalog.json path (for standalone SDK use without a full checkout).",
    )
    args = parser.parse_args(argv)
    index = CatalogIndex(project_root=args.project_root, catalog_path=args.catalog)
    CatalogMcpServer(index).serve(sys.stdin, sys.stdout)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
