#!/usr/bin/env python3

"""Generate FluentQt component documents and the installed public API catalog."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[2]
INSTALL_HEADERS = ROOT / "cmake" / "FluentQtInstallHeaders.cmake"
AI_CATALOG = ROOT / "docs" / "ai" / "generated" / "fluentqt-ai-catalog.json"
OUTPUT = ROOT / "site" / "api" / "catalog.json"
REPOSITORY_BLOB = "https://github.com/calvinhxx/Fluent-Qt/blob/main/"
GALLERY_BASE = "https://calvinhxx.github.io/Fluent-Qt/gallery/"
INSTALL_BLOCK = re.compile(
    r"set\(FLUENT_QT_INSTALL_HEADERS\s*(.*?)\n\)", re.DOTALL
)
BRIEF = re.compile(r"@brief\s+([^\n*]+)")
TYPE_DECLARATION = re.compile(
    r"^\s*(?:class|struct)\s+(?:[A-Z][A-Z0-9_]*\s+)?([A-Za-z_]\w*)\b[^;{}]*\{",
    re.MULTILINE,
)
ENUM_DECLARATION = re.compile(
    r"^\s*enum(?:\s+class)?\s+([A-Za-z_]\w*)\b[^;{}]*\{", re.MULTILINE
)


def _installed_header_paths() -> list[str]:
    source = INSTALL_HEADERS.read_text(encoding="utf-8")
    match = INSTALL_BLOCK.search(source)
    if match is None:
        raise ValueError("Could not read FLUENT_QT_INSTALL_HEADERS")
    paths = [
        line.split("#", 1)[0].strip()
        for line in match.group(1).splitlines()
        if line.split("#", 1)[0].strip()
    ]
    if len(paths) != len(set(paths)):
        raise ValueError("FLUENT_QT_INSTALL_HEADERS contains duplicate entries")
    missing = [path for path in paths if not (ROOT / path).is_file()]
    if missing:
        raise ValueError("Installed public headers are missing: " + ", ".join(missing))
    return paths


def _installed_include(source_path: str) -> str:
    path = Path(source_path)
    if path.parts[0] == "include":
        relative = Path(*path.parts[1:])
    elif path.parts[0] == "src":
        relative = Path("FluentQt", *path.parts[1:])
    else:
        raise ValueError(f"Unsupported installed header path: {source_path}")
    return f"<{relative.as_posix()}>"


def _header_summary(contents: str, stem: str) -> str:
    match = BRIEF.search(contents)
    if match is not None:
        return " ".join(match.group(1).strip().split())
    return f"Public declarations provided by {stem}."


def _declarations(contents: str) -> list[str]:
    values = TYPE_DECLARATION.findall(contents) + ENUM_DECLARATION.findall(contents)
    return list(dict.fromkeys(value for value in values if value not in {"final"}))


def _property_reference(contents: str) -> list[dict[str, object]]:
    """Read Q_PROPERTY documentation from the comment on its READ accessor."""
    properties = []
    for macro in re.findall(r"Q_PROPERTY\((.*?)\)", contents, re.DOTALL):
        declaration = " ".join(macro.split())
        match = re.match(r"(\S+)\s+(\w+)\s+READ\s+(\w+)\b", declaration)
        if not match:
            continue
        property_type, name, reader = match.groups()
        comment = re.search(
            r"/\*\*((?:(?!\*/).)*)\*/\s*[\w:<>,*&\s]+\b"
            + re.escape(reader) + r"\(\)\s+const\s*;",
            contents,
            re.DOTALL,
        )
        if not comment:
            continue
        body = " ".join(re.sub(r"^\s*\* ?", "", line).strip()
                        for line in comment.group(1).splitlines()).strip()
        if not body.startswith("@brief "):
            continue
        english, _, chinese = body.removeprefix("@brief ").partition("zh_CN:")
        properties.append({
            "name": name,
            "type": property_type,
            "read_only": "WRITE" not in declaration.split(),
            "description": {"en": english.strip(), "zh": chinese.strip() or english.strip()},
        })
    return properties


def _public_headers(paths: list[str]) -> list[dict[str, object]]:
    headers: list[dict[str, object]] = []
    for source_path in paths:
        path = ROOT / source_path
        contents = path.read_text(encoding="utf-8")
        headers.append(
            {
                "include": _installed_include(source_path),
                "source": source_path,
                "summary": _header_summary(contents, path.stem),
                "declarations": _declarations(contents),
                "source_url": REPOSITORY_BLOB + source_path,
            }
        )
    return headers


def _component_records(
    catalog: dict[str, object], installed_paths: set[str]
) -> list[dict[str, object]]:
    records: list[dict[str, object]] = []
    for raw in catalog["components"]:
        component = dict(raw)
        cpp = component["cpp"]
        gallery = component["gallery"]
        tests = component["tests"]
        declaration = cpp["declaration"]
        if declaration not in installed_paths:
            raise ValueError(
                f"Catalog component {component['id']} is not in the installed-header allowlist"
            )
        if gallery["route_id"] != component["id"]:
            raise ValueError(f"Catalog route drift for {component['id']}")
        if not tests:
            raise ValueError(f"Catalog component {component['id']} has no focused test")
        for test in tests:
            if not (ROOT / test["source"]).is_file():
                raise ValueError(
                    f"Catalog component {component['id']} references a missing test"
                )
        records.append(
            {
                "id": component["id"],
                "title": component["title"],
                "category_id": component["category_id"],
                "description": component["description"],
                "capabilities": component["capabilities"],
                "cpp": {
                    "public_header": cpp["public_header"],
                    "installed_declaration_header": _installed_include(declaration),
                    "qualified_type": cpp["qualified_type"],
                    "target": cpp["cmake_target"],
                    **({"build_option": cpp["build_option"]} if "build_option" in cpp else {}),
                    "declaration_url": REPOSITORY_BLOB + declaration,
                },
                "python": component["python"],
                "gallery": {
                    "route_id": gallery["route_id"],
                    "url": GALLERY_BASE + "?route=" + gallery["route_id"],
                    "sample_source_url": REPOSITORY_BLOB + gallery["sample_source"],
                },
                "tests": [
                    {
                        "target": test["target"],
                        "ctest_label": test["ctest_label"],
                        "source_url": REPOSITORY_BLOB + test["source"],
                    }
                    for test in tests
                ],
                "sample_count": len(component["samples"]),
            }
        )
        # Spatial publishes a complete parameter reference from its public headers.
        # Other categories keep their current index until their accessor docs are reviewed.
        if component["category_id"] == "spatial":
            contents = (ROOT / declaration).read_text(encoding="utf-8")
            properties = _property_reference(contents)
            if len(properties) != len(re.findall(r"\bQ_PROPERTY\(", contents)):
                raise ValueError(f"Incomplete property documentation for {component['id']}")
            records[-1]["properties"] = properties
    return records


def generate_reference() -> dict[str, object]:
    from public_api import inventory
    catalog = json.loads(AI_CATALOG.read_text(encoding="utf-8"))
    if catalog.get("schema_version") != 2:
        raise ValueError("AI catalog schema_version must be 2")
    paths = _installed_header_paths()
    components = _component_records(catalog, set(paths))
    categories = [
        {
            "id": category["id"],
            "title": category["title"],
            "component_count": len(category["components"]),
        }
        for category in catalog["categories"]
        if any(component["category_id"] == category["id"] for component in components)
    ]
    return {
        "schema_version": 1,
        "project": catalog["project"],
        "generated_from": [
            "cmake/FluentQtInstallHeaders.cmake",
            "docs/ai/generated/fluentqt-ai-catalog.json",
        ],
        "summary": {
            "components": len(components),
            "public_headers": len(paths),
            "categories": len(categories),
        },
        "categories": categories,
        "components": components,
        "public_headers": _public_headers(paths),
        "types": inventory(),
    }


def _encoded(reference: dict[str, object]) -> str:
    # Full type members are consumed at generation time by the HTML reference.
    published = {key: value for key, value in reference.items() if key != "types"}
    return json.dumps(published, ensure_ascii=False, indent=2) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check",
        action="store_true",
        help="Fail when the committed API catalog is stale (document pages are not tracked)",
    )
    parser.add_argument(
        "--catalog-only",
        action="store_true",
        help="Refresh the machine-readable catalog without rendering document pages",
    )
    parser.add_argument(
        "--require-current-previews",
        action="store_true",
        help="Fail instead of reusing stale or placeholder previews (publication)",
    )
    parser.add_argument("--output-manifest", type=Path, help="Write the list of generated site paths for packaging")
    arguments = parser.parse_args()
    if arguments.output_manifest and (arguments.check or arguments.catalog_only):
        parser.error("--output-manifest requires full document generation")
    from validate_documentation_claims import validate
    errors, coverage = validate()
    if errors:
        print('\n'.join(errors), file=sys.stderr)
        return 1
    for row in coverage:
        for reference in row['callable_references']:
            if 'warning' in reference:
                print('Review required: ' + reference['warning'], file=sys.stderr)
    from component_docs import collect, generated_outputs
    from generate_component_previews import available_previews, validated_manifest
    reference = generate_reference()
    capture = validated_manifest() if arguments.require_current_previews else available_previews()
    documents = collect(reference, capture)
    outputs = {OUTPUT: _encoded(reference)}
    if not arguments.check and not arguments.catalog_only:
        if capture.get("notice"):
            print(capture["notice"], file=sys.stderr)
        outputs.update({ROOT / "site" / path: content for path, content in generated_outputs(documents).items()})
    stale = []
    for path, expected in outputs.items():
        data = expected.encode("utf-8") if isinstance(expected, str) else expected
        current = path.read_bytes() if path.is_file() else None
        if current == data:
            continue
        stale.append(path)
        if not arguments.check:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
    if arguments.check and stale:
        for path in stale:
            print(f"stale {path.relative_to(ROOT)}")
        return 1
    if arguments.check:
        print(f"Verified API catalog: {OUTPUT.relative_to(ROOT)}")
        return 0
    if arguments.catalog_only:
        print(f"Generated API catalog: {OUTPUT.relative_to(ROOT)}")
        return 0
    if arguments.output_manifest:
        paths = sorted(path.relative_to(ROOT / "site").as_posix() for path in outputs)
        arguments.output_manifest.write_text(json.dumps(paths) + "\n", encoding="utf-8")
    pages = sum(path.suffix == '.html' for path in outputs)
    print(f"Generated API catalog and {pages} document pages ({len(outputs)} files)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
