#!/usr/bin/env python3

"""List, inspect, and copy maintained FluentQt source blocks into a project."""

from __future__ import annotations

import argparse
import json
import keyword
import os
from pathlib import Path
import re
import shutil
from typing import Any, Iterable, Mapping


BLOCKS_VERSION = "0.1.0"
ONBOARDING_ROOT = Path(__file__).resolve().parent
BLOCKS_ROOT = ONBOARDING_ROOT / "blocks"
BLOCKS_MANIFEST = BLOCKS_ROOT / "manifest.json"

PLACEHOLDER = re.compile(r"@[A-Z][A-Z0-9_]*@")
NAMESPACE_PATTERN = re.compile(
    r"^[A-Za-z_][A-Za-z0-9_]*(::[A-Za-z_][A-Za-z0-9_]*)*$"
)
CLASS_PREFIX_PATTERN = re.compile(r"^([A-Z][A-Za-z0-9_]*)?$")

_CPP_KEYWORDS = frozenset(
    {
        "alignas",
        "alignof",
        "and",
        "and_eq",
        "asm",
        "auto",
        "bitand",
        "bitor",
        "bool",
        "break",
        "case",
        "catch",
        "char",
        "char8_t",
        "char16_t",
        "char32_t",
        "class",
        "compl",
        "concept",
        "const",
        "consteval",
        "constexpr",
        "constinit",
        "const_cast",
        "continue",
        "co_await",
        "co_return",
        "co_yield",
        "decltype",
        "default",
        "delete",
        "do",
        "double",
        "dynamic_cast",
        "else",
        "enum",
        "explicit",
        "export",
        "extern",
        "false",
        "float",
        "for",
        "friend",
        "goto",
        "if",
        "inline",
        "int",
        "long",
        "mutable",
        "namespace",
        "new",
        "noexcept",
        "not",
        "not_eq",
        "nullptr",
        "operator",
        "or",
        "or_eq",
        "private",
        "protected",
        "public",
        "register",
        "reinterpret_cast",
        "requires",
        "return",
        "short",
        "signed",
        "sizeof",
        "static",
        "static_assert",
        "static_cast",
        "struct",
        "switch",
        "template",
        "this",
        "thread_local",
        "throw",
        "true",
        "try",
        "typedef",
        "typeid",
        "typename",
        "union",
        "unsigned",
        "using",
        "virtual",
        "void",
        "volatile",
        "wchar_t",
        "while",
        "xor",
        "xor_eq",
    }
)


class BlockError(RuntimeError):
    """Raised when a source block cannot be resolved or copied safely."""


def _read_json(path: Path) -> dict[str, Any]:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        raise BlockError(f"Could not read {path}: {error}") from error
    if not isinstance(data, dict):
        raise BlockError(f"Expected JSON object in {path}.")
    return data


def load_manifest(manifest_path: Path = BLOCKS_MANIFEST) -> dict[str, Any]:
    """Load and validate the source blocks registry manifest."""
    if manifest_path.is_symlink():
        raise BlockError(f"Block manifest cannot be a symlink: {manifest_path}")
    manifest = _read_json(manifest_path)
    blocks = manifest.get("blocks")
    if not isinstance(blocks, dict):
        raise BlockError(f"Block manifest missing 'blocks' mapping: {manifest_path}")
    return manifest


def _validate_namespace(namespace: str, language: str) -> str:
    value = namespace.strip()
    if not value:
        raise BlockError("Namespace must not be empty.")
    if not NAMESPACE_PATTERN.fullmatch(value):
        raise BlockError(
            "Namespace must match C++ identifier rules (for example 'app_ui' or 'acme::ui')."
        )
    if language == "cpp":
        for segment in value.split("::"):
            if segment in _CPP_KEYWORDS:
                raise BlockError(f"Namespace segment cannot be a C++ keyword: {segment}")
    return value


def _validate_class_prefix(class_prefix: str) -> str:
    value = class_prefix.strip()
    if not CLASS_PREFIX_PATTERN.fullmatch(value):
        raise BlockError(
            "Class prefix must be empty or start with an uppercase ASCII letter followed by letters, digits, or underscores."
        )
    if value and (keyword.iskeyword(value) or value in _CPP_KEYWORDS):
        raise BlockError(f"Class prefix cannot be a language keyword: {value}")
    return value


def _validate_include_prefix(include_prefix: str) -> str:
    raw = include_prefix.strip()
    if not raw:
        return ""
    if any(ord(ch) < 32 for ch in raw):
        raise BlockError("Include prefix cannot contain control characters.")
    if any(ch in raw for ch in ('\\', '"', "<", ">", "@")):
        raise BlockError("Include prefix contains invalid path characters.")
    if raw.startswith("/"):
        raise BlockError("Include prefix must be relative, not start with '/'.")
    trimmed = raw.rstrip("/")
    if not trimmed:
        raise BlockError("Include prefix cannot consist only of slashes.")
    segments = trimmed.split("/")
    for segment in segments:
        if not segment or segment in {".", ".."}:
            raise BlockError(f"Invalid include prefix path segment: {include_prefix!r}")
    return "/".join(segments) + "/"


def _snake_case_prefix(class_prefix: str) -> str:
    if not class_prefix:
        return ""
    step1 = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", class_prefix)
    step2 = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", step1)
    return step2.lower() + "_"


def _replacement_values(
    *,
    block_id: str,
    language: str,
    namespace: str,
    class_prefix: str,
    include_prefix: str,
) -> dict[str, str]:
    valid_ns = _validate_namespace(namespace, language)
    valid_prefix = _validate_class_prefix(class_prefix)
    valid_include = _validate_include_prefix(include_prefix)
    file_prefix = valid_prefix if language == "cpp" else _snake_case_prefix(valid_prefix)
    return {
        "@BLOCK_ID@": block_id,
        "@CPP_NAMESPACE@": valid_ns,
        "@CLASS_PREFIX@": valid_prefix,
        "@FILE_PREFIX@": file_prefix,
        "@INCLUDE_PREFIX@": valid_include,
    }


def _render(value: str, replacements: Mapping[str, str]) -> str:
    rendered = value
    for marker, replacement in replacements.items():
        rendered = rendered.replace(marker, replacement)
    unresolved = PLACEHOLDER.search(rendered)
    if unresolved:
        raise BlockError(f"Unresolved block placeholder: {unresolved.group(0)}")
    return rendered


def _render_relative_path(path: Path, replacements: Mapping[str, str]) -> Path:
    parts = [_render(part, replacements) for part in path.parts]
    if parts[-1].endswith(".in"):
        parts[-1] = parts[-1][:-3]
    if any(not part or part in {".", ".."} for part in parts):
        raise BlockError(f"Block template path escapes target directory: {path}")
    rendered = Path(*parts)
    if rendered.is_absolute() or ".." in rendered.parts:
        raise BlockError(f"Block template path escapes target directory: {rendered}")
    return rendered


def _collect_variant_files(
    *,
    variant_root: Path,
    replacements: Mapping[str, str],
) -> list[tuple[Path, Path]]:
    if variant_root.is_symlink():
        raise BlockError(f"Block template directory cannot be a symlink: {variant_root}")
    if not variant_root.is_dir():
        raise BlockError(f"Missing block template directory: {variant_root}")

    planned: dict[Path, Path] = {}
    has_files = False
    for entry in sorted(variant_root.rglob("*")):
        if entry.is_symlink():
            raise BlockError(f"Block templates cannot contain symlinks: {entry}")
        if entry.is_dir():
            continue
        if not entry.is_file() or entry.name == ".DS_Store":
            continue
        has_files = True
        relative = _render_relative_path(
            entry.relative_to(variant_root), replacements
        )
        if relative in planned:
            raise BlockError(f"Duplicate rendered block path: {relative}")
        planned[relative] = entry
    if not has_files:
        raise BlockError(f"Empty block template directory: {variant_root}")
    return sorted(
        ((source, relative) for relative, source in planned.items()),
        key=lambda item: item[1].as_posix(),
    )


def _render_variant_contents(
    *,
    variant_root: Path,
    replacements: Mapping[str, str],
) -> list[tuple[str, str]]:
    files = _collect_variant_files(
        variant_root=variant_root, replacements=replacements
    )
    rendered_files: list[tuple[str, str]] = []
    for source, relative in files:
        content = _render(source.read_text(encoding="utf-8"), replacements)
        rendered_files.append((relative.as_posix(), content))
    return rendered_files


def list_blocks(
    *,
    language: str = "all",
    category: str | None = None,
    query: str | None = None,
    manifest_path: Path = BLOCKS_MANIFEST,
) -> list[dict[str, Any]]:
    """List available FluentQt source blocks matching optional filters."""
    if language not in {"all", "cpp", "pyside6"}:
        raise BlockError(f"Unsupported language filter: {language}")
    manifest = load_manifest(manifest_path)
    query_terms = [t for t in (query or "").strip().casefold().split() if t]
    cat_filter = category.strip().casefold() if category else None

    items: list[dict[str, Any]] = []
    for block_id, definition in sorted(manifest["blocks"].items()):
        variants = definition.get("variants", {})
        if language != "all" and language not in variants:
            continue
        block_cat = str(definition.get("category", ""))
        if cat_filter is not None and block_cat.casefold() != cat_filter:
            continue
        searchable = " ".join(
            [
                block_id,
                str(definition.get("title", "")),
                block_cat,
                str(definition.get("summary", "")),
                " ".join(definition.get("components", [])),
                " ".join(definition.get("tags", [])),
            ]
        ).casefold()
        if query_terms and not all(term in searchable for term in query_terms):
            continue
        items.append(
            {
                "id": block_id,
                "title": definition.get("title", block_id),
                "category": block_cat,
                "summary": definition.get("summary", ""),
                "languages": sorted(variants.keys()),
                "components": list(definition.get("components", [])),
                "tags": list(definition.get("tags", [])),
            }
        )
    return items


def get_block(
    block_id: str,
    *,
    language: str = "both",
    include_files: bool = False,
    namespace: str = "app_ui",
    class_prefix: str = "",
    include_prefix: str = "",
    blocks_root: Path = BLOCKS_ROOT,
    manifest_path: Path = BLOCKS_MANIFEST,
) -> dict[str, Any]:
    """Return metadata and optional rendered source files for one block."""
    if language not in {"both", "cpp", "pyside6"}:
        raise BlockError(f"Unsupported language: {language}")
    manifest = load_manifest(manifest_path)
    blocks = manifest["blocks"]
    if block_id not in blocks:
        available = ", ".join(sorted(blocks.keys()))
        raise BlockError(f"Unknown block '{block_id}'. Available: {available}")
    definition = blocks[block_id]
    variants_def = definition.get("variants", {})
    requested_langs = (
        sorted(variants_def.keys())
        if language == "both"
        else [language]
    )
    variants_out: dict[str, Any] = {}
    for lang in requested_langs:
        if lang not in variants_def:
            raise BlockError(f"Block '{block_id}' does not define variant '{lang}'.")
        vdef = variants_def[lang]
        replacements = _replacement_values(
            block_id=block_id,
            language=lang,
            namespace=namespace,
            class_prefix=class_prefix,
            include_prefix=include_prefix,
        )
        variant_root = blocks_root / vdef["directory"]
        rendered_files = _render_variant_contents(
            variant_root=variant_root, replacements=replacements
        )
        variant_payload: dict[str, Any] = {
            "class_name": _render(vdef["class_name"], replacements),
            "files": [rel for rel, _ in rendered_files],
            "cmake_targets": list(vdef.get("cmake_targets", [])),
            "python_modules": list(vdef.get("python_modules", [])),
            "next_steps": [_render(step, replacements) for step in vdef.get("next_steps", [])],
        }
        if include_files:
            variant_payload["rendered_files"] = [
                {"path": rel, "content": content}
                for rel, content in rendered_files
            ]
        variants_out[lang] = variant_payload

    return {
        "schema_version": 1,
        "blocks_version": BLOCKS_VERSION,
        "id": block_id,
        "title": definition.get("title", block_id),
        "category": definition.get("category", ""),
        "summary": definition.get("summary", ""),
        "ownership_note": definition.get("ownership_note", ""),
        "components": list(definition.get("components", [])),
        "tags": list(definition.get("tags", [])),
        "variants": variants_out,
    }


def _ensure_safe_target_paths(
    destination: Path, rendered_files: list[tuple[str, str]]
) -> None:
    if destination.exists() and not destination.is_dir():
        raise BlockError(f"Target path is not a directory: {destination}")
    for relative, _ in rendered_files:
        candidate = destination
        for part in Path(relative).parts:
            candidate = candidate / part
            if candidate.is_symlink():
                raise BlockError(f"Refusing to traverse or overwrite symlink: {candidate}")
        resolved_out = (destination / relative).resolve(strict=False)
        try:
            resolved_out.relative_to(destination)
        except ValueError as error:
            raise BlockError(
                f"Target path escapes destination directory: {relative}"
            ) from error


def _install_files(destination: Path, files: list[tuple[str, str]], force: bool) -> list[str]:
    """Prepare the whole block before replacing files and keep originals until the last write."""
    staging = destination / ".fluentqt-add.pending"
    try:
        staging.mkdir(mode=0o700)
    except FileExistsError as error:
        raise BlockError(f"Another installation is active or its recovery files remain in {staging}.") from error

    prepared: list[tuple[Path, Path, Path | None]] = []
    installed: list[tuple[Path, Path | None]] = []
    overwritten: list[str] = []
    keep_backups = False
    try:
        _ensure_safe_target_paths(destination, files)
        for index, (relative, content) in enumerate(files):
            output = destination / relative
            output.parent.mkdir(parents=True, exist_ok=True)
            pending = staging / f"new-{index}"
            pending.write_text(content, encoding="utf-8")
            backup = None
            if output.exists():
                if not force:
                    raise BlockError(f"Refusing to overwrite existing file without --force: {relative}")
                backup = staging / "original" / relative
                backup.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(output, backup)
                shutil.copymode(backup, pending)
                overwritten.append(relative)
            prepared.append((output, pending, backup))

        for output, pending, backup in prepared:
            os.replace(pending, output)
            installed.append((output, backup))
    except BaseException:
        for output, backup in reversed(installed):
            try:
                if backup is None:
                    output.unlink(missing_ok=True)
                else:
                    os.replace(backup, output)
            except OSError as error:
                keep_backups = True
                raise BlockError(f"Could not restore {output}. Recovery files are in {staging}.") from error
        raise
    finally:
        if not keep_backups:
            shutil.rmtree(staging)
    return sorted(overwritten)


def add_block(
    *,
    block_id: str,
    target: Path,
    language: str = "cpp",
    namespace: str = "app_ui",
    class_prefix: str = "",
    include_prefix: str = "",
    dry_run: bool = False,
    force: bool = False,
    blocks_root: Path = BLOCKS_ROOT,
    manifest_path: Path = BLOCKS_MANIFEST,
) -> dict[str, Any]:
    """Copy a rendered source block into an existing or new target directory."""
    if language not in {"cpp", "pyside6"}:
        raise BlockError(f"Unsupported language: {language}")
    manifest = load_manifest(manifest_path)
    blocks = manifest["blocks"]
    if block_id not in blocks:
        available = ", ".join(sorted(blocks.keys()))
        raise BlockError(f"Unknown block '{block_id}'. Available: {available}")
    definition = blocks[block_id]
    variants_def = definition.get("variants", {})
    if language not in variants_def:
        raise BlockError(f"Block '{block_id}' does not support language '{language}'.")
    vdef = variants_def[language]

    raw_target = str(target.expanduser())
    destination = target.expanduser().resolve()
    replacements = _replacement_values(
        block_id=block_id,
        language=language,
        namespace=namespace,
        class_prefix=class_prefix,
        include_prefix=include_prefix,
    )
    variant_root = blocks_root / vdef["directory"]
    rendered_files = _render_variant_contents(
        variant_root=variant_root, replacements=replacements
    )
    for rel, content in rendered_files:
        if str(destination) in content or (raw_target and raw_target in content and os.path.isabs(raw_target)):
            raise BlockError(
                f"Generated file contains an absolute target path: {rel}"
            )

    _ensure_safe_target_paths(destination, rendered_files)

    existing_files: list[str] = []
    for rel, _ in rendered_files:
        out_path = destination / rel
        if out_path.exists():
            if not out_path.is_file():
                raise BlockError(f"Target output path exists and is not a file: {out_path}")
            existing_files.append(rel)
    existing_files.sort()

    if existing_files and not force:
        raise BlockError(
            "Refusing to overwrite existing file(s) without --force: "
            + ", ".join(existing_files)
        )

    file_list = sorted(rel for rel, _ in rendered_files)
    overwritten = existing_files if force else []
    next_steps = [_render(step, replacements) for step in vdef.get("next_steps", [])]

    report: dict[str, Any] = {
        "schema_version": 1,
        "blocks_version": BLOCKS_VERSION,
        "status": "planned" if dry_run else "added",
        "block": block_id,
        "title": str(definition.get("title", block_id)),
        "category": str(definition.get("category", "")),
        "language": language,
        "target": str(destination),
        "namespace": replacements["@CPP_NAMESPACE@"],
        "class_prefix": replacements["@CLASS_PREFIX@"],
        "files": file_list,
        "overwritten": overwritten,
        "components": list(definition.get("components", [])),
        "cmake_targets": list(vdef.get("cmake_targets", [])),
        "python_modules": list(vdef.get("python_modules", [])),
        "next_steps": next_steps,
    }
    if dry_run:
        return report

    destination.mkdir(parents=True, exist_ok=True)
    report["overwritten"] = _install_files(destination, rendered_files, force)
    return report


def _print_list(items: list[dict[str, Any]], output_format: str) -> None:
    if output_format == "json":
        print(
            json.dumps(
                {
                    "schema_version": 1,
                    "blocks_version": BLOCKS_VERSION,
                    "count": len(items),
                    "blocks": items,
                },
                ensure_ascii=False,
                indent=2,
                sort_keys=True,
            )
        )
        return
    if not items:
        print("No matching source blocks found.")
        return
    for item in items:
        langs = ", ".join(item["languages"])
        print(f"{item['id']} [{item['category']}] ({langs}): {item['title']}")
        print(f"  {item['summary']}")


def _print_show(details: dict[str, Any], output_format: str) -> None:
    if output_format == "json":
        print(json.dumps(details, ensure_ascii=False, indent=2, sort_keys=True))
        return
    print(f"{details['id']} — {details['title']} [{details['category']}]")
    print(details["summary"])
    if details.get("ownership_note"):
        print(f"Ownership: {details['ownership_note']}")
    print("Components: " + ", ".join(details["components"]))
    for lang, variant in details["variants"].items():
        print(f"Variant ({lang}) — class {variant['class_name']}:")
        for rel in variant["files"]:
            print(f"  - {rel}")
        for rendered in variant.get("rendered_files", []):
            print(f"\n--- {rendered['path']} ---")
            print(rendered["content"], end="" if rendered["content"].endswith("\n") else "\n")


def _print_add_report(report: Mapping[str, Any], output_format: str) -> None:
    if output_format == "json":
        print(json.dumps(report, ensure_ascii=False, indent=2, sort_keys=True))
        return
    verb = "Would add" if report["status"] == "planned" else "Added"
    print(f"{verb} block '{report['block']}' ({report['language']}) to {report['target']}")
    for rel in report["files"]:
        tag = " (overwrite)" if rel in report["overwritten"] else ""
        print(f"  - {rel}{tag}")
    print("Next:")
    for step in report["next_steps"]:
        print(f"  {step}")


def parse_args(argv: Iterable[str] | None = None) -> argparse.Namespace:
    args_list = list(argv) if argv is not None else None
    if args_list is not None:
        if not args_list or (
            args_list[0] not in {"list", "show", "add"}
            and not any(flag in args_list for flag in ("-h", "--help", "--version"))
        ):
            args_list = ["list", *args_list]

    parser = argparse.ArgumentParser(prog="fluentqt blocks", description=__doc__)
    parser.add_argument("--version", action="version", version=BLOCKS_VERSION)
    subparsers = parser.add_subparsers(dest="subcommand", required=True)

    list_parser = subparsers.add_parser("list", help="List available source blocks")
    list_parser.add_argument(
        "--language", choices=("all", "cpp", "pyside6"), default="all"
    )
    list_parser.add_argument("--category", help="Filter by block category")
    list_parser.add_argument("--query", help="Filter by keyword across title, summary, tags, and components")
    list_parser.add_argument("--format", choices=("human", "json"), default="human")

    show_parser = subparsers.add_parser("show", help="Inspect one source block")
    show_parser.add_argument("block", help="Block identifier")
    show_parser.add_argument(
        "--language", choices=("both", "cpp", "pyside6"), default="both"
    )
    show_parser.add_argument(
        "--include-files", action="store_true", help="Include rendered source file contents"
    )
    show_parser.add_argument("--namespace", default="app_ui", help="C++ namespace for previewing templates")
    show_parser.add_argument("--class-prefix", default="", help="Optional UpperCamelCase class prefix")
    show_parser.add_argument("--include-prefix", default="", help="Optional relative header include prefix for .cpp files")
    show_parser.add_argument("--format", choices=("human", "json"), default="human")

    add_parser = subparsers.add_parser("add", help="Copy a rendered block into a target directory")
    add_parser.add_argument("block", help="Block identifier")
    add_parser.add_argument("target", help="Target directory where files should be written")
    add_parser.add_argument(
        "--language", choices=("cpp", "pyside6"), default="cpp"
    )
    add_parser.add_argument("--namespace", default="app_ui", help="C++ namespace for generated classes")
    add_parser.add_argument("--class-prefix", default="", help="Optional UpperCamelCase class prefix")
    add_parser.add_argument("--include-prefix", default="", help="Optional relative header include prefix for .cpp includes")
    add_parser.add_argument("--dry-run", action="store_true")
    add_parser.add_argument("--force", action="store_true", help="Allow overwriting existing block files")
    add_parser.add_argument("--format", choices=("human", "json"), default="human")

    return parser.parse_args(args_list)


def main(argv: Iterable[str] | None = None) -> int:
    import sys

    raw_argv = list(sys.argv[1:] if argv is None else argv)
    args = parse_args(raw_argv)
    output_format = getattr(args, "format", "human")
    try:
        if args.subcommand == "list":
            items = list_blocks(
                language=args.language,
                category=args.category,
                query=args.query,
            )
            _print_list(items, output_format)
            return 0
        if args.subcommand == "show":
            details = get_block(
                args.block,
                language=args.language,
                include_files=args.include_files,
                namespace=args.namespace,
                class_prefix=args.class_prefix,
                include_prefix=args.include_prefix,
            )
            _print_show(details, output_format)
            return 0
        if args.subcommand == "add":
            report = add_block(
                block_id=args.block,
                target=Path(args.target),
                language=args.language,
                namespace=args.namespace,
                class_prefix=args.class_prefix,
                include_prefix=args.include_prefix,
                dry_run=args.dry_run,
                force=args.force,
            )
            _print_add_report(report, output_format)
            return 0
    except (BlockError, OSError) as error:
        if output_format == "json":
            print(json.dumps({"schema_version": 1, "error": str(error)}, indent=2))
        else:
            print(f"Error: {error}")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
