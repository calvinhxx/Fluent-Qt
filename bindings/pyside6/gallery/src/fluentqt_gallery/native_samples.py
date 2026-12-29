"""Standalone Gallery ports of canonical C++ SampleCards.

Every registered builder owns one or more exact ``(route_id, sample_id)`` keys.
Returning a ``PreviewResult`` with ``native-equivalent`` means the preview and
the displayed Python source exercise the same public capability as the native
card.  Unregistered cards intentionally fall back to ``component-smoke`` and
are rejected by the parity acceptance test. Portable examples must be
explicitly declared in the catalog and exercise the declared Qt preview type.
"""

from __future__ import annotations

import ast
import copy
from collections.abc import Callable, Mapping, Sequence
from functools import lru_cache
import io
import json
import keyword
from pathlib import Path
import re
from textwrap import dedent
import tokenize

import fluentqt
from PySide6.QtCore import QRect, QRectF, QSize, Qt
from PySide6.QtGui import (
    QColor,
    QFont,
    QGuiApplication,
    QPainter,
    QPainterPath,
    QPixmap,
)
from PySide6.QtWidgets import (
    QStyle,
    QStyledItemDelegate,
    QWidget,
)

from ._teaching import _source
from .catalog import ENTRY_BY_ROUTE_ID, SAMPLE_BY_KEY
from .samples import PreviewResult


Builder = Callable[[str, QWidget | None], PreviewResult]
_BUILDERS: dict[tuple[str, str], Builder] = {}
SourceSpec = tuple[str, str]


def _stable_unparse(node: ast.AST) -> str:
    """Keep Python 3.10+ display output stable without rewriting literal text."""

    rendered = ast.unparse(node)
    if "lambda :" not in rendered and "for (" not in rendered:
        return rendered
    lines = rendered.splitlines(keepends=True)
    offsets = [0]
    for line in lines:
        offsets.append(offsets[-1] + len(line.encode("utf-8")))
    encoded = rendered.encode("utf-8")
    edits: list[tuple[int, int]] = []
    tokens = list(tokenize.generate_tokens(io.StringIO(rendered).readline))
    for before, after in zip(tokens, tokens[1:]):
        if before.type == tokenize.NAME and before.string == "lambda" and after.string == ":":
            row, column = before.end
            start = offsets[row - 1] + len(lines[row - 1][:column].encode("utf-8"))
            row, column = after.start
            end = offsets[row - 1] + len(lines[row - 1][:column].encode("utf-8"))
            edits.append((start, end))
    try:
        parsed = ast.parse(rendered)
    except SyntaxError:
        parsed = None  # Some call sites unparse a standalone argument list.
    for part in ast.walk(parsed) if parsed is not None else ():
        if not isinstance(part, (ast.comprehension, ast.For, ast.AsyncFor)):
            continue
        target = part.target
        if not isinstance(target, ast.Tuple):
            continue
        start = offsets[target.lineno - 1] + target.col_offset
        end = offsets[target.end_lineno - 1] + target.end_col_offset
        if encoded[start:end].startswith(b"(") and encoded[start:end].endswith(b")"):
            edits.extend(((start, start + 1), (end - 1, end)))
    for start, end in sorted(edits, reverse=True):
        encoded = encoded[:start] + encoded[end:]
    return encoded.decode("utf-8")


def _apply_root_layout_contract(
    route_id: str,
    sample_id: str,
    source: str,
    widget_name: str,
) -> str:
    """Give source-driven roots the zero-margin C++ sample-group contract."""

    sample = SAMPLE_BY_KEY[(route_id, sample_id)]
    orientation = sample.preview_orientation
    expected_layout_type = {
        "horizontal": "QHBoxLayout",
        "vertical": "QVBoxLayout",
    }.get(orientation)
    if expected_layout_type is None:
        return source
    expected_alignment = {
        "horizontal": (
            "Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter"
        ),
        "vertical": (
            "Qt.AlignmentFlag.AlignTop | Qt.AlignmentFlag.AlignLeft"
        ),
    }[orientation]
    pattern = re.compile(
        r"^(?P<layout>[A-Za-z_][A-Za-z0-9_]*) = "
        r"Q(?:HBox|VBox)Layout\({0}\)$".format(re.escape(widget_name)),
        re.MULTILINE,
    )
    match = pattern.search(source)
    if match is None:
        return source
    layout_name = match.group("layout")
    replacement = "{0} = {1}({2})\n".format(
        layout_name, expected_layout_type, widget_name
    )
    replacement += "{0}.setContentsMargins(0, 0, 0, 0)\n".format(layout_name)
    replacement += "{0}.setSpacing({1})".format(
        layout_name, sample.preview_spacing
    )
    replacement += "\n{0}.setAlignment({1})".format(
        layout_name, expected_alignment
    )
    qt_core_imports = re.findall(
        r"from\s+PySide6\.QtCore\s+import\s+(?:\([^)]*\)|[^\n]*)",
        source,
        flags=re.MULTILINE,
    )
    if not any(re.search(r"\bQt\b", imported) for imported in qt_core_imports):
        source = "from PySide6.QtCore import Qt\n" + source
    return pattern.sub(replacement, source, count=1)


def _apply_root_parent_contract(source: str, widget_name: str) -> str:
    """Construct QWidget sample roots with the C++ preview parent immediately.

    Reparenting an already-polished widget tree can leave native child effects
    with stale source offsets.  The C++ Gallery passes the preview host into
    every sample factory up front, so source-driven Python samples do the same
    while remaining executable without a Gallery host.
    """

    pattern = re.compile(
        r"^{0} = QWidget\(\)$".format(re.escape(widget_name)),
        re.MULTILINE,
    )
    return pattern.sub(
        "{0} = QWidget(globals().get('gallery_parent'))".format(widget_name),
        source,
        count=1,
    )


def native_samples(route_id: str, *sample_ids: str):
    """Register one builder for exact native SampleCard ids."""

    def decorate(builder: Builder) -> Builder:
        for sample_id in sample_ids:
            key = (route_id, sample_id)
            if key in _BUILDERS:
                raise RuntimeError("duplicate Python Gallery sample builder: {0}".format(key))
            _BUILDERS[key] = builder
        return builder

    return decorate


def _load_catalog_names_by_glyph() -> dict[str, str]:
    """Map legacy private-use glyphs to stable public catalog names."""

    path = Path(__file__).with_name("assets") / "icon_aliases.json"
    try:
        aliases = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    return {
        chr(int(codepoint, 16)): str(name)
        for codepoint, name in aliases.items()
    }


_CATALOG_NAME_BY_GLYPH = _load_catalog_names_by_glyph()
_SEMANTIC_ICON_EXPRESSION_BY_CATALOG = {}
for _icon_alias, _catalog_name in vars(fluentqt.Typography.Icons).items():
    if _icon_alias.startswith("_") or not isinstance(_catalog_name, str):
        continue
    _SEMANTIC_ICON_EXPRESSION_BY_CATALOG.setdefault(
        _catalog_name,
        "fluentqt.Typography.Icons.{0}".format(_icon_alias),
    )
_PRIVATE_USE_ICON_LITERAL = re.compile(
    r"(?P<quote>['\"])(?P<value>\\u[eEfF][0-9A-Fa-f]{3}|"
    "[\uE000-\uF8FF])(?P=quote)"
)
_CATALOG_ICON_LITERAL = re.compile(
    r"(?P<quote>['\"])(?P<value>ic_fluent_[a-z0-9_]+)(?P=quote)"
)


def _semantic_icon_source(source: str) -> str:
    """Use public semantic icon constants in teaching snippets."""

    def replace_private_use(match: re.Match[str]) -> str:
        value = match.group("value")
        glyph = chr(int(value[2:], 16)) if value.startswith("\\u") else value
        catalog_name = _CATALOG_NAME_BY_GLYPH.get(glyph)
        expression = _SEMANTIC_ICON_EXPRESSION_BY_CATALOG.get(catalog_name, "")
        if not expression:
            return match.group(0)
        return expression

    def replace_catalog_name(match: re.Match[str]) -> str:
        expression = _SEMANTIC_ICON_EXPRESSION_BY_CATALOG.get(
            match.group("value"), ""
        )
        return expression or match.group(0)

    source = _PRIVATE_USE_ICON_LITERAL.sub(replace_private_use, source)
    return _CATALOG_ICON_LITERAL.sub(replace_catalog_name, source)


def _align_cpp_icon_names(route_id: str, sample_id: str, source: str) -> str:
    """Prefer the exact semantic icon names taught by the C++ card."""

    sample = SAMPLE_BY_KEY[(route_id, sample_id)]
    preferred_names = set(
        re.findall(r"Typography::Icons::([A-Za-z0-9_]+)", sample.cpp_snippet)
    )
    preferred_by_catalog: dict[str, str] = {}
    ambiguous_catalogs: set[str] = set()
    for name in preferred_names:
        catalog_name = getattr(fluentqt.Typography.Icons, name, None)
        if not isinstance(catalog_name, str):
            continue
        previous = preferred_by_catalog.get(catalog_name)
        if previous is not None and previous != name:
            ambiguous_catalogs.add(catalog_name)
        else:
            preferred_by_catalog[catalog_name] = name
    for catalog_name in ambiguous_catalogs:
        preferred_by_catalog.pop(catalog_name, None)

    pattern = re.compile(
        r"fluentqt\.Typography\.Icons\.([A-Za-z0-9_]+)"
    )

    def replace(match: re.Match[str]) -> str:
        current_name = match.group(1)
        catalog_name = getattr(
            fluentqt.Typography.Icons,
            current_name,
            None,
        )
        preferred_name = preferred_by_catalog.get(catalog_name, current_name)
        return "fluentqt.Typography.Icons.{0}".format(preferred_name)

    return pattern.sub(replace, source)


def _assigned_names(node: ast.AST) -> set[str]:
    names: set[str] = set()
    for child in ast.walk(node):
        if isinstance(child, ast.Name) and isinstance(child.ctx, ast.Store):
            names.add(child.id)
    if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)):
        names.add(node.name)
    return names


def _format_import(node: ast.Import | ast.ImportFrom) -> str:
    rendered = _stable_unparse(node)
    if len(rendered) <= 88 or not isinstance(node, ast.ImportFrom):
        return rendered
    module = "." * node.level + (node.module or "")
    names = []
    for alias in node.names:
        value = alias.name
        if alias.asname:
            value += " as " + alias.asname
        names.append("    " + value + ",")
    return "from {0} import (\n{1}\n)".format(module, "\n".join(names))


def _imported_name(alias: ast.alias, from_import: bool) -> str:
    """Return the local name introduced by one import alias."""

    if alias.asname:
        return alias.asname
    if from_import:
        return alias.name
    return alias.name.split(".", 1)[0]


def _normalize_display_imports(source: str) -> str:
    """Keep only used imports and put the FluentQt entry point first."""

    try:
        module = ast.parse(source)
    except SyntaxError:
        return source

    loaded_names = {
        node.id
        for node in ast.walk(module)
        if isinstance(node, ast.Name) and isinstance(node.ctx, ast.Load)
    }
    future_imports: list[str] = []
    regular_imports: list[str] = []
    import_lines: set[int] = set()
    for statement in module.body:
        if not isinstance(statement, (ast.Import, ast.ImportFrom)):
            continue
        import_lines.update(
            range(statement.lineno - 1, statement.end_lineno or statement.lineno)
        )
        if isinstance(statement, ast.Import):
            aliases: list[ast.alias] = []
            for alias in statement.names:
                if alias.name == "fluentqt" and alias.asname is None:
                    continue
                if _imported_name(alias, False) in loaded_names:
                    aliases.append(alias)
            if aliases:
                regular_imports.append(
                    _format_import(ast.Import(names=aliases))
                )
            continue

        aliases = [
            alias
            for alias in statement.names
            if alias.name == "*"
            or _imported_name(alias, True) in loaded_names
        ]
        if not aliases:
            continue
        rendered = _format_import(
            ast.ImportFrom(
                module=statement.module,
                names=aliases,
                level=statement.level,
            )
        )
        if statement.module == "__future__":
            future_imports.append(rendered)
        else:
            regular_imports.append(rendered)

    body_lines = [
        line
        for index, line in enumerate(source.splitlines())
        if index not in import_lines
    ]
    body = "\n".join(body_lines).strip()
    imports = list(dict.fromkeys(future_imports))
    imports.extend(sorted(dict.fromkeys(regular_imports)))
    return "\n\n".join(
        part for part in ("\n".join(imports), body) if part
    ).rstrip() + "\n"


_COMPACT_DISPLAY_STATEMENTS = (
    ast.AnnAssign,
    ast.Assign,
    ast.Expr,
    ast.Return,
)

_DISPLAY_PREFERRED_LINE_LENGTH = 84
_DISPLAY_HARD_LINE_LENGTH = 88
_CPP_ALIGNMENT_MIN_CALL_LENGTH = 68
_CPP_ALIGNMENT_IGNORED_CALLS = frozenset(("connect",))


def _display_statement_call(statement: ast.stmt) -> ast.Call | None:
    """Return the call taught by a compactable simple statement."""

    if isinstance(statement, ast.Expr) and isinstance(statement.value, ast.Call):
        return statement.value
    if isinstance(statement, (ast.Assign, ast.AnnAssign)) and isinstance(
        statement.value, ast.Call
    ):
        return statement.value
    if isinstance(statement, ast.Return) and isinstance(statement.value, ast.Call):
        return statement.value
    return None


def _same_statement(left: str, right: ast.stmt) -> bool:
    """Check that a formatting candidate preserves the statement AST."""

    try:
        parsed = ast.parse(left)
    except SyntaxError:
        return False
    return (
        len(parsed.body) == 1
        and ast.dump(parsed.body[0], include_attributes=False)
        == ast.dump(right, include_attributes=False)
    )


def _compact_statement_text(
    source: str,
    statement: ast.stmt,
    *,
    maximum_length: int = _DISPLAY_PREFERRED_LINE_LENGTH,
) -> str | None:
    """Collapse a short call without changing its authored string literals."""

    segment = ast.get_source_segment(source, statement)
    if segment is None or "#" in segment:
        return None
    if any(
        isinstance(node, ast.Constant)
        and isinstance(node.value, str)
        and "\n" in node.value
        for node in ast.walk(statement)
    ):
        return None

    joined = " ".join(line.strip() for line in segment.splitlines())
    joined = re.sub(r"([([{])\s+", r"\1", joined)
    joined = re.sub(r"\s+([)\]}])", r"\1", joined)
    without_trailing_commas = re.sub(r",([)\]}])", r"\1", joined)
    candidates = (without_trailing_commas, joined, _stable_unparse(statement))
    for candidate in dict.fromkeys(candidates):
        if "\n" in candidate:
            continue
        if statement.col_offset + len(candidate) > maximum_length:
            continue
        if _same_statement(candidate, statement):
            return " " * statement.col_offset + candidate
    return None


def _compact_expression_text(source: str, expression: ast.AST) -> str:
    """Return one semantic expression line while preserving authored quotes."""

    segment = ast.get_source_segment(source, expression)
    candidates: list[str] = []
    if segment is not None and "#" not in segment:
        joined = " ".join(line.strip() for line in segment.splitlines())
        joined = re.sub(r"([([{])\s+", r"\1", joined)
        joined = re.sub(r"\s+([)\]}])", r"\1", joined)
        candidates.extend((re.sub(r",([)\]}])", r"\1", joined), joined))
    candidates.append(_stable_unparse(expression))

    expected = ast.dump(expression, include_attributes=False)
    for candidate in dict.fromkeys(candidates):
        if "\n" in candidate:
            continue
        try:
            parsed = ast.parse(candidate, mode="eval")
        except SyntaxError:
            continue
        if ast.dump(parsed.body, include_attributes=False) == expected:
            return candidate
    return _stable_unparse(expression)


def _display_statement_prefix(statement: ast.stmt) -> str | None:
    if isinstance(statement, ast.Expr):
        return ""
    if isinstance(statement, ast.Assign):
        return " = ".join(_stable_unparse(target) for target in statement.targets) + " = "
    if isinstance(statement, ast.AnnAssign):
        prefix = "{0}: {1}".format(
            _stable_unparse(statement.target),
            _stable_unparse(statement.annotation),
        )
        return prefix + " = " if statement.value is not None else None
    if isinstance(statement, ast.Return):
        return "return "
    return None


def _display_call_name(call: ast.Call) -> str:
    if isinstance(call.func, ast.Attribute):
        return call.func.attr
    if isinstance(call.func, ast.Name):
        return call.func.id
    return ""


def _mask_cpp_non_code(source: str) -> str:
    """Blank strings/comments while retaining C++ line and column positions."""

    masked = list(source)
    index = 0
    state = "code"
    quote = ""
    while index < len(source):
        current = source[index]
        following = source[index + 1] if index + 1 < len(source) else ""
        if state == "code":
            if current == "/" and following == "/":
                masked[index] = masked[index + 1] = " "
                state = "line-comment"
                index += 2
                continue
            if current == "/" and following == "*":
                masked[index] = masked[index + 1] = " "
                state = "block-comment"
                index += 2
                continue
            if current in {'"', "'"}:
                quote = current
                masked[index] = " "
                state = "string"
            index += 1
            continue
        if state == "line-comment":
            if current == "\n":
                state = "code"
            else:
                masked[index] = " "
            index += 1
            continue
        if state == "block-comment":
            if current == "*" and following == "/":
                masked[index] = masked[index + 1] = " "
                state = "code"
                index += 2
            else:
                if current != "\n":
                    masked[index] = " "
                index += 1
            continue
        if current == "\\" and following:
            masked[index] = " "
            if following != "\n":
                masked[index + 1] = " "
            index += 2
            continue
        if current == quote:
            masked[index] = " "
            state = "code"
        elif current != "\n":
            masked[index] = " "
        index += 1
    return "".join(masked)


def _cpp_wrapped_call_names(source: str) -> frozenset[str]:
    """Return C++ calls whose canonical card intentionally spans lines."""

    masked = _mask_cpp_non_code(source)
    names: set[str] = set()
    pattern = re.compile(r"\b(?:new\s+)?([A-Za-z_]\w*)\s*\(")
    for match in pattern.finditer(masked):
        name = match.group(1)
        if name in _CPP_ALIGNMENT_IGNORED_CALLS:
            continue
        opening = masked.find("(", match.start(), match.end())
        depth = 0
        closing = -1
        for index in range(opening, len(masked)):
            current = masked[index]
            if current == "(":
                depth += 1
            elif current == ")":
                depth -= 1
                if depth == 0:
                    closing = index
                    break
        if closing >= 0 and "\n" in masked[opening:closing]:
            names.add(name)
    return frozenset(names)


def _format_display_expression(
    source: str,
    expression: ast.AST,
    *,
    indent: int,
    prefix: str = "",
    cpp_wrapped_calls: frozenset[str] = frozenset(),
) -> list[str]:
    compact = _compact_expression_text(source, expression)
    one_line = " " * indent + prefix + compact
    if len(one_line) <= _DISPLAY_PREFERRED_LINE_LENGTH:
        return [one_line]

    if isinstance(expression, ast.Call):
        return _format_display_call(
            source,
            expression,
            indent=indent,
            prefix=prefix,
            cpp_wrapped_calls=cpp_wrapped_calls,
        )
    if isinstance(expression, ast.Lambda) and isinstance(expression.body, ast.Call):
        lambda_head = compact.partition(":")[0] + ": "
        return _format_display_call(
            source,
            expression.body,
            indent=indent,
            prefix=prefix + lambda_head,
            cpp_wrapped_calls=cpp_wrapped_calls,
        )

    segment = ast.get_source_segment(source, expression)
    if segment is not None and "\n" in segment:
        authored = dedent(segment).strip().splitlines()
        return [
            " " * indent + (prefix if index == 0 else "") + line.strip()
            for index, line in enumerate(authored)
        ]
    return [one_line]


def _format_display_call(
    source: str,
    call: ast.Call,
    *,
    indent: int,
    prefix: str = "",
    cpp_wrapped_calls: frozenset[str] = frozenset(),
) -> list[str]:
    compact = _compact_expression_text(source, call)
    one_line = " " * indent + prefix + compact
    call_name = _display_call_name(call)
    align_with_cpp = (
        call_name in cpp_wrapped_calls
        and len(one_line) >= _CPP_ALIGNMENT_MIN_CALL_LENGTH
    )
    if (
        len(one_line) <= _DISPLAY_PREFERRED_LINE_LENGTH
        and not align_with_cpp
    ):
        return [one_line]

    arguments: list[tuple[str, ast.AST]] = [("", value) for value in call.args]
    arguments.extend(
        (
            "**" if keyword_node.arg is None else keyword_node.arg + "=",
            keyword_node.value,
        )
        for keyword_node in call.keywords
    )
    if not arguments:
        return [one_line]

    function = _compact_expression_text(source, call.func)
    lines = [" " * indent + prefix + function + "("]
    for index, (argument_prefix, argument) in enumerate(arguments):
        argument_lines = _format_display_expression(
            source,
            argument,
            indent=indent + 4,
            prefix=argument_prefix,
            cpp_wrapped_calls=cpp_wrapped_calls,
        )
        if index + 1 < len(arguments):
            argument_lines[-1] += ","
        lines.extend(argument_lines)
    lines.append(" " * indent + ")")
    return lines


def _format_display_statement(
    source: str,
    statement: ast.stmt,
    cpp_wrapped_calls: frozenset[str],
) -> str | None:
    call = _display_statement_call(statement)
    prefix = _display_statement_prefix(statement)
    segment = ast.get_source_segment(source, statement)
    if call is None or prefix is None or segment is None or "#" in segment:
        return None
    if any(
        isinstance(node, ast.Constant)
        and isinstance(node.value, str)
        and "\n" in node.value
        for node in ast.walk(statement)
    ):
        return None

    compact = _compact_statement_text(source, statement)
    call_name = _display_call_name(call)
    align_with_cpp = (
        call_name in cpp_wrapped_calls
        and compact is not None
        and len(compact) >= _CPP_ALIGNMENT_MIN_CALL_LENGTH
    )
    if compact is not None and not align_with_cpp:
        return compact

    lines = _format_display_call(
        source,
        call,
        indent=statement.col_offset,
        prefix=prefix,
        cpp_wrapped_calls=cpp_wrapped_calls,
    )
    formatted = "\n".join(lines)
    if max(map(len, lines), default=0) > _DISPLAY_HARD_LINE_LENGTH:
        return None
    if not _same_statement(dedent(formatted), statement):
        return None
    return formatted


def _format_display_calls(
    source: str,
    cpp_wrapped_calls: frozenset[str] = frozenset(),
) -> str:
    """Compact short calls and wrap long calls at semantic argument edges."""

    try:
        module = ast.parse(source)
    except SyntaxError:
        return source

    replacements: list[tuple[int, int, str]] = []
    for statement in ast.walk(module):
        if not isinstance(statement, _COMPACT_DISPLAY_STATEMENTS):
            continue
        if statement.end_lineno is None:
            continue
        formatted = _format_display_statement(
            source,
            statement,
            cpp_wrapped_calls,
        )
        if formatted is not None:
            replacements.append(
                (statement.lineno - 1, statement.end_lineno, formatted)
            )

    lines = source.splitlines()
    for start, end, formatted in sorted(replacements, reverse=True):
        lines[start:end] = formatted.splitlines()
    return "\n".join(lines).rstrip() + "\n"


def _call_family(statement: ast.stmt) -> str:
    if not isinstance(statement, ast.Expr) or not isinstance(statement.value, ast.Call):
        return ""
    return _stable_unparse(statement.value.func)


def _normalize_call_group_spacing(source: str) -> str:
    """Remove extraction gaps between repeated calls on the same receiver."""

    try:
        module = ast.parse(source)
    except SyntaxError:
        return source
    lines = source.splitlines()
    remove: set[int] = set()
    for parent in ast.walk(module):
        body = getattr(parent, "body", None)
        if not isinstance(body, list):
            continue
        for previous, current in zip(body, body[1:]):
            previous_family = _call_family(previous)
            if not previous_family or previous_family != _call_family(current):
                continue
            start = previous.end_lineno or previous.lineno
            end = current.lineno - 1
            if start < end and all(not lines[index].strip() for index in range(start, end)):
                remove.update(range(start, end))
    return "\n".join(
        line for index, line in enumerate(lines) if index not in remove
    ).rstrip() + "\n"


def _format_display_source(source: str, canonical_cpp: str = "") -> str:
    """Apply the shared, C++-aligned style used by Python teaching blocks."""

    normalized = _normalize_display_imports(source)
    formatted = _format_display_calls(
        normalized,
        _cpp_wrapped_call_names(canonical_cpp),
    )
    return _normalize_call_group_spacing(formatted)


def _strip_gallery_parent(source: str) -> str:
    parent = r"globals\(\)\.get\((['\"])gallery_parent\1\)"
    source = re.sub(r",\s*" + parent, "", source)
    source = re.sub(parent + r"\s*,\s*", "", source)
    return re.sub(parent, "", source)


def _snake_case(name: str) -> str:
    return re.sub(r"(?<!^)(?=[A-Z])", "_", name).lower()


def _call_receiver(call: ast.Call) -> tuple[str, str] | None:
    if not isinstance(call.func, ast.Attribute):
        return None
    method = call.func.attr
    value: ast.AST = call.func.value
    while isinstance(value, (ast.Attribute, ast.Call)):
        if isinstance(value, ast.Attribute):
            value = value.value
        elif isinstance(value.func, ast.Attribute):
            value = value.func.value
        else:
            break
    if isinstance(value, ast.Name):
        return value.id, method
    return None


def _covered_constructor_names(
    node: ast.AST, covered_types: Sequence[str]
) -> set[str]:
    covered = set(covered_types)
    names: set[str] = set()
    for child in ast.walk(node):
        if not isinstance(child, (ast.Assign, ast.AnnAssign)):
            continue
        value = child.value
        if not isinstance(value, ast.Call):
            continue
        function = value.func
        if not (
            isinstance(function, ast.Attribute)
            and isinstance(function.value, ast.Name)
            and function.value.id == "fluentqt"
            and function.attr in covered
        ):
            continue
        names.update(_assigned_names(child))
    return names


def _focused_short_function(
    node: ast.FunctionDef | ast.AsyncFunctionDef,
    covered_types: Sequence[str],
    canonical_members: set[str],
) -> ast.FunctionDef | ast.AsyncFunctionDef:
    """Keep only canonical component operations from a long popup helper."""

    covered = set(covered_types)
    local_targets: set[str] = set()
    constructor_statements: set[int] = set()
    for child in ast.walk(node):
        if not isinstance(child, (ast.Assign, ast.AnnAssign)):
            continue
        value = child.value
        if not isinstance(value, ast.Call):
            continue
        function = value.func
        if not (
            isinstance(function, ast.Attribute)
            and isinstance(function.value, ast.Name)
            and function.value.id == "fluentqt"
            and function.attr in covered
        ):
            continue
        local_targets.update(_assigned_names(child))
        constructor_statements.add(id(child))
    if not local_targets:
        return node

    kept: list[ast.stmt] = []
    seen: set[int] = set()
    for child in ast.walk(node):
        if not isinstance(
            child, (ast.Assign, ast.AnnAssign, ast.Expr, ast.Return)
        ):
            continue
        # Only the helper's own result is kept; nested returns stay nested.
        if isinstance(child, ast.Return) and (
            child.value is None or child not in node.body
        ):
            continue
        if id(child) in seen:
            continue
        names = {
            item.id
            for item in ast.walk(child)
            if isinstance(item, ast.Name)
        }
        attributes = {
            item.attr
            for item in ast.walk(child)
            if isinstance(item, ast.Attribute)
        }
        # A returned component is part of the helper's contract: callers assign it.
        returns_target = isinstance(child, ast.Return) and bool(
            names & local_targets
        )
        if (
            id(child) not in constructor_statements
            and not returns_target
            and not (names & local_targets and attributes & canonical_members)
        ):
            continue
        kept.append(child)
        seen.add(id(child))
    kept.sort(key=lambda statement: (statement.lineno, statement.col_offset))
    if not kept:
        return node
    focused = type(node)(
        name=node.name,
        args=node.args,
        body=kept,
        decorator_list=node.decorator_list,
        returns=node.returns,
        type_comment=getattr(node, "type_comment", None),
    )
    ast.copy_location(focused, node)
    if len(_stable_unparse(focused).splitlines()) >= len(
        _stable_unparse(node).splitlines()
    ):
        return node
    return focused


def _focused_canonical_function(
    node: ast.FunctionDef | ast.AsyncFunctionDef,
    canonical_members: set[str],
) -> ast.FunctionDef | ast.AsyncFunctionDef:
    """Keep the public operations represented by the matching C++ lambda."""

    selected_indexes: set[int] = set()
    definitions: dict[str, int] = {}
    loads: list[set[str]] = []
    for index, statement in enumerate(node.body):
        for name in _assigned_names(statement):
            definitions.setdefault(name, index)
        loads.append(
            {
                child.id
                for child in ast.walk(statement)
                if isinstance(child, ast.Name)
                and isinstance(child.ctx, ast.Load)
            }
        )
        attributes = {
            child.attr
            for child in ast.walk(statement)
            if isinstance(child, ast.Attribute)
        }
        if attributes & canonical_members:
            selected_indexes.add(index)
    if not selected_indexes:
        return node
    # Keep the helper's result, as the C++ lambda returns it to its caller.
    selected_indexes.update(
        index
        for index, statement in enumerate(node.body)
        if isinstance(statement, ast.Return) and statement.value is not None
    )

    changed = True
    while changed:
        changed = False
        dependencies = {
            name
            for index in selected_indexes
            for name in loads[index]
            if name in definitions
        }
        for name in dependencies:
            index = definitions[name]
            if index not in selected_indexes:
                selected_indexes.add(index)
                changed = True
    if len(selected_indexes) == len(node.body):
        return node

    focused = type(node)(
        name=node.name,
        args=node.args,
        body=[
            statement
            for index, statement in enumerate(node.body)
            if index in selected_indexes
        ],
        decorator_list=node.decorator_list,
        returns=node.returns,
        type_comment=getattr(node, "type_comment", None),
    )
    ast.copy_location(focused, node)
    return focused


def _focused_canonical_compound(
    node: ast.stmt,
    covered_types: Sequence[str],
    canonical_members: set[str],
    helper_names: set[str],
    tracked_names: set[str],
    ignored_names: set[str],
) -> ast.stmt:
    """Remove preview-only rows and layouts from a selected compound block."""

    body = getattr(node, "body", None)
    if not isinstance(body, list) or not body:
        return node

    tracked = set(tracked_names)
    if isinstance(node, (ast.For, ast.AsyncFor)):
        iterator_loads = {
            child.id
            for child in ast.walk(node.iter)
            if isinstance(child, ast.Name) and isinstance(child.ctx, ast.Load)
        }
        if iterator_loads & tracked:
            tracked.update(_assigned_names(node.target))
    for statement in body:
        tracked.update(_covered_constructor_names(statement, covered_types))

    definitions: dict[str, int] = {}
    loads: list[set[str]] = []
    calls: list[set[tuple[str, str]]] = []
    attributes: list[set[str]] = []
    helper_calls: list[set[str]] = []
    selected: set[int] = set()
    for index, statement in enumerate(body):
        for name in _assigned_names(statement):
            definitions.setdefault(name, index)
        loads.append(
            {
                child.id
                for child in ast.walk(statement)
                if isinstance(child, ast.Name)
                and isinstance(child.ctx, ast.Load)
            }
        )
        calls.append(
            {
                receiver
                for child in ast.walk(statement)
                if isinstance(child, ast.Call)
                for receiver in [_call_receiver(child)]
                if receiver is not None
            }
        )
        attributes.append(
            {
                child.attr
                for child in ast.walk(statement)
                if isinstance(child, ast.Attribute)
            }
        )
        helper_calls.append(
            {
                child.func.id
                for child in ast.walk(statement)
                if isinstance(child, ast.Call)
                and isinstance(child.func, ast.Name)
                and child.func.id in helper_names
            }
        )
        if _covered_constructor_names(statement, covered_types):
            selected.add(index)

    changed = True
    while changed:
        changed = False
        for index, statement in enumerate(body):
            receiver_match = any(
                receiver in tracked and member in canonical_members
                for receiver, member in calls[index]
            ) or bool(
                attributes[index] & canonical_members
                and loads[index] & tracked
            )
            helper_match = bool(helper_calls[index] and loads[index] & tracked)
            definition_match = bool(_assigned_names(statement) & tracked)
            compound_match = isinstance(
                statement,
                (
                    ast.FunctionDef,
                    ast.AsyncFunctionDef,
                    ast.For,
                    ast.AsyncFor,
                    ast.While,
                    ast.If,
                    ast.With,
                ),
            ) and bool(loads[index] & tracked) and any(
                member in canonical_members
                for _receiver, member in calls[index]
            )
            if (
                receiver_match
                or helper_match
                or definition_match
                or compound_match
            ) and index not in selected:
                selected.add(index)
                changed = True
        # A focused helper keeps its result: callers assign the returned value.
        if selected and isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
            for index, statement in enumerate(body):
                if (
                    index not in selected
                    and isinstance(statement, ast.Return)
                    and statement.value is not None
                ):
                    selected.add(index)
                    changed = True

        dependencies = {
            name
            for index in selected
            for name in loads[index]
            if name in definitions and name not in ignored_names
        }
        for name in dependencies:
            index = definitions[name]
            if index not in selected:
                selected.add(index)
                tracked.add(name)
                changed = True

        selected_definitions = {
            name
            for index in selected
            for name in _assigned_names(body[index])
        }
        for index, statement_calls in enumerate(calls):
            if index in selected or not (loads[index] & selected_definitions):
                continue
            if any(member == "connect" for _receiver, member in statement_calls):
                selected.add(index)
                changed = True

    if not selected or len(selected) == len(body):
        return node

    focused = copy.deepcopy(node)
    focused.body = [
        _focused_canonical_compound(
            body[index],
            covered_types,
            canonical_members,
            helper_names,
            tracked,
            ignored_names,
        )
        for index in sorted(selected)
    ]
    ast.copy_location(focused, node)
    return focused


def _calls_named_helper(statement: ast.stmt, helper_names: set[str]) -> bool:
    if not isinstance(statement, (ast.Assign, ast.AnnAssign)):
        return False
    value = statement.value
    return (
        isinstance(value, ast.Call)
        and isinstance(value.func, ast.Name)
        and value.func.id in helper_names
    )


class _PreviewParentStripper(ast.NodeTransformer):
    """Remove Gallery container parents from public component constructors."""

    def __init__(self, preview_parents: Sequence[str] = ()) -> None:
        super().__init__()
        self._preview_parents = {
            "root",
            "surface",
            "panel",
            *preview_parents,
        }

    def visit_Call(self, node: ast.Call) -> ast.AST:
        self.generic_visit(node)
        function = node.func
        if not (
            isinstance(function, ast.Attribute)
            and isinstance(function.value, ast.Name)
            and function.value.id == "fluentqt"
            and function.attr[:1].isupper()
        ):
            return node
        if function.attr == "CommandPalette":
            # The owning window is part of a same-window palette's contract,
            # even when the teaching outline omits the Gallery's container.
            node.args = [
                ast.Name(id="window", ctx=ast.Load())
                if isinstance(argument, ast.Name) and argument.id in self._preview_parents
                else argument
                for argument in node.args
            ]
            return node
        node.args = [
            argument
            for argument in node.args
            if not (
                isinstance(argument, ast.Name)
                and argument.id in self._preview_parents
            )
        ]
        return node


def _dedent_source_segment(
    segment: str,
    base_indent: int | None = None,
) -> str:
    """Remove AST context indentation while retaining relative wrapping."""

    lines = segment.strip().splitlines()
    if len(lines) <= 1:
        return lines[0].strip() if lines else ""
    if base_indent is None:
        tail = dedent("\n".join(lines[1:])).rstrip()
    else:
        tail = "\n".join(
            line[base_indent:]
            if line[:base_indent].isspace()
            else line
            for line in lines[1:]
        ).rstrip()
    return lines[0].lstrip() + "\n" + tail


def _equivalent_source_statement(source: str, node: ast.stmt) -> str | None:
    """Return the original formatting when it still represents ``node``."""

    segment = ast.get_source_segment(source, node)
    if segment is None:
        return None
    segment = _dedent_source_segment(segment, node.col_offset)
    try:
        parsed = ast.parse(segment)
    except SyntaxError:
        return None
    if len(parsed.body) != 1:
        return None
    if ast.dump(parsed.body[0], include_attributes=False) != ast.dump(
        node, include_attributes=False
    ):
        return None
    return segment


def _render_outline_statement(
    source: str,
    statement: ast.stmt,
    preview_parents: Sequence[str] = (),
) -> str:
    """Render one selected statement without flattening authored wrapping."""

    transformed = _PreviewParentStripper(preview_parents).visit(
        copy.deepcopy(statement)
    )
    ast.fix_missing_locations(transformed)
    generated = _stable_unparse(transformed)
    original = _equivalent_source_statement(source, transformed)
    if (
        original is not None
        and max(map(len, generated.splitlines()), default=0) > 88
        and max(map(len, original.splitlines()), default=0) <= 88
    ):
        return original

    if isinstance(transformed, (ast.FunctionDef, ast.AsyncFunctionDef)):
        signature = copy.deepcopy(transformed)
        signature.body = [ast.Pass()]
        ast.fix_missing_locations(signature)
        signature_lines = _stable_unparse(signature).splitlines()
        if signature_lines and signature_lines[-1].strip() == "pass":
            signature_lines.pop()
        body = "\n".join(
            "    " + line if line else line
            for child in transformed.body
            for line in _render_outline_statement(
                source, child, preview_parents
            ).splitlines()
        )
        return "\n".join(signature_lines + ([body] if body else []))

    if isinstance(transformed, (ast.For, ast.AsyncFor)):
        iterator = ast.get_source_segment(source, transformed.iter)
        if iterator is None:
            iterator = _stable_unparse(transformed.iter)
        iterator = _dedent_source_segment(iterator)
        target = ast.get_source_segment(source, transformed.target)
        if target is None:
            target = _stable_unparse(transformed.target)
        keyword = "async for" if isinstance(transformed, ast.AsyncFor) else "for"
        lines = [
            "{0} {1} in {2}:".format(
                keyword,
                target.strip(),
                iterator,
            )
        ]
        for child in transformed.body:
            lines.extend(
                "    " + line if line else line
                for line in _render_outline_statement(
                    source, child, preview_parents
                ).splitlines()
            )
        if transformed.orelse:
            lines.append("else:")
            for child in transformed.orelse:
                lines.extend(
                    "    " + line if line else line
                    for line in _render_outline_statement(
                        source, child, preview_parents
                    ).splitlines()
                )
        return "\n".join(lines)

    return generated


_PREVIEW_LAYOUT_CONSTRUCTORS = {
    "QFormLayout",
    "QGridLayout",
    "QHBoxLayout",
    "QStackedLayout",
    "QVBoxLayout",
}
_PREVIEW_LAYOUT_METHODS = {
    "addLayout",
    "addSpacing",
    "addStretch",
    "addWidget",
    "setAlignment",
    "setContentsMargins",
    "setSpacing",
    "setStretch",
}

# Python ownership facades make lifetime transfer explicit, while the C++
# Gallery generally teaches the host-owned convenience overload.  Treat both
# spellings as the same component operation when reducing executable preview
# source to the user-facing teaching snippet.
_CPP_DISPLAY_MEMBER_ALIASES = {
    "setStdMatrix": ("setMatrix",),
    "indexOf": ("index",),
    "lastIndexOf": ("rfind",),
    "addCard": ("addOwnedCard",),
    "addItem": ("addOwnedItem",),
    "addPage": ("addOwnedPage",),
    "addPane": ("addOwnedPane",),
    "insertCard": ("insertOwnedCard",),
    "insertItem": ("insertOwnedItem",),
    "insertPage": ("insertOwnedPage", "addOwnedPage"),
    "insertPane": ("insertOwnedPane",),
    "push": ("pushOwnedItem",),
    "replace": ("replaceOwnedItem",),
    "setActionWidget": ("setOwnedActionWidget",),
    "setContentWidget": ("setOwnedContentWidget",),
    "setEditor": ("setOwnedEditor",),
    "setInitialItem": ("setInitialOwnedItem",),
    "setThemeOverrides": ("set_widget_theme_overrides",),
    "effectiveTheme": ("widget_theme_tokens",),
    "effectiveThemeUsesDarkAppearance": ("theme_uses_dark_appearance",),
    "raise": ("raise_",),
    "themeColorsRef": ("widget_theme_tokens",),
    "themeFont": ("font_for_role",),
    "toQFont": ("font_for_role",),
    "setWidget": ("setOwnedContentWidget",),
}


def _canonical_outline(
    module: ast.Module,
    source: str,
    body_index: int,
    route_id: str,
    sample_id: str,
    covered_types: Sequence[str],
) -> str | None:
    """Select the Python statements matching the canonical C++ snippet."""

    sample = SAMPLE_BY_KEY.get((route_id, sample_id))
    if sample is None:
        return None
    cpp = sample.cpp_snippet
    # A supporting control explicitly constructed by the C++ teaching snippet
    # is part of that example, even when it is not the route's primary type.
    display_types = tuple(sorted(
        set(covered_types) | set(re.findall(r"\bnew\s+([A-Z][A-Za-z0-9_]*)\b", cpp))
    ))
    canonical_members = set(
        re.findall(r"(?:->|\.)([A-Za-z_][A-Za-z0-9_]*)\s*\(", cpp)
    )
    canonical_members.update(
        re.findall(r"(?:->|\.)([A-Za-z_][A-Za-z0-9_]*)\s*=", cpp)
    )
    canonical_members.update(
        re.findall(r"::([a-z][A-Za-z0-9_]*)\b", cpp)
    )
    for member in tuple(canonical_members):
        canonical_members.update(
            _CPP_DISPLAY_MEMBER_ALIASES.get(member, ())
        )
    canonical_members.update(
        _snake_case(name) for name in tuple(canonical_members)
    )
    if not canonical_members:
        return None

    cpp_has_widget = bool(re.search(r"\bQWidget\b", cpp))
    cpp_has_layout = bool(
        re.search(
            r"\bQ(?:Form|Grid|HBox|Stacked|VBox)Layout\b",
            cpp,
        )
    )
    preview_parent_names: set[str] = set()
    preview_only_names: set[str] = set()
    for statement in module.body:
        for child in ast.walk(statement):
            if not isinstance(child, (ast.Assign, ast.AnnAssign)):
                continue
            value = child.value
            if not isinstance(value, ast.Call):
                continue
            function = value.func
            if isinstance(function, ast.Name):
                if function.id == "QWidget" and not cpp_has_widget:
                    names = _assigned_names(child)
                    preview_parent_names.update(names)
                    preview_only_names.update(names)
                elif (
                    function.id in _PREVIEW_LAYOUT_CONSTRUCTORS
                    and not cpp_has_layout
                ):
                    preview_only_names.update(_assigned_names(child))
            elif (
                isinstance(function, ast.Attribute)
                and isinstance(function.value, ast.Name)
                and function.value.id == "fluentqt"
                and function.attr not in covered_types
                and not re.search(
                    r"\b{0}\b".format(re.escape(function.attr)), cpp
                )
            ):
                preview_only_names.update(_assigned_names(child))

    body = module.body[body_index:]
    helper_names = {
        name
        for statement in module.body[:body_index]
        for name in _assigned_names(statement)
        if isinstance(
            statement, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)
        )
    }
    target_names: set[str] = set()
    for statement in body:
        target_names.update(
            _covered_constructor_names(statement, display_types)
        )

    definitions: dict[str, int] = {}
    loads: list[set[str]] = []
    calls: list[set[tuple[str, str]]] = []
    attributes: list[set[str]] = []
    stored_attributes: list[set[str]] = []
    for index, statement in enumerate(body):
        for name in _assigned_names(statement):
            definitions.setdefault(name, index)
        loads.append(
            {
                node.id
                for node in ast.walk(statement)
                if isinstance(node, ast.Name) and isinstance(node.ctx, ast.Load)
            }
        )
        calls.append(
            {
                receiver
                for node in ast.walk(statement)
                if isinstance(node, ast.Call)
                for receiver in [_call_receiver(node)]
                if receiver is not None
            }
        )
        attributes.append(
            {
                node.attr
                for node in ast.walk(statement)
                if isinstance(node, ast.Attribute)
            }
        )
        stored_attributes.append(
            {
                node.attr
                for node in ast.walk(statement)
                if isinstance(node, ast.Attribute)
                and isinstance(node.ctx, ast.Store)
            }
        )

    receiver_hits: dict[str, int] = {}
    for statement_calls in calls:
        for receiver, member in statement_calls:
            if member in canonical_members and receiver in definitions:
                receiver_hits[receiver] = receiver_hits.get(receiver, 0) + 1
    target_names.update(
        receiver for receiver, count in receiver_hits.items() if count >= 2
    )
    if not target_names:
        return None

    selected: set[int] = {
        index
        for index, statement in enumerate(body)
        if _covered_constructor_names(statement, display_types)
    }
    tracked = set(target_names)
    ignored_dependencies = {
        "root",
        "surface",
        "panel",
        "controls",
        "status",
        "layout",
        *preview_only_names,
    }
    changed = True
    while changed:
        changed = False
        for index, statement in enumerate(body):
            receiver_match = any(
                receiver in tracked and member in canonical_members
                for receiver, member in calls[index]
            ) or bool(
                attributes[index] & canonical_members
                and loads[index] & tracked
            )
            compound_match = isinstance(
                statement,
                (ast.FunctionDef, ast.AsyncFunctionDef, ast.For, ast.While),
            ) and bool(loads[index] & tracked) and any(
                member in canonical_members for _receiver, member in calls[index]
            )
            definition_match = bool(_assigned_names(statement) & tracked)
            attribute_store_match = bool(
                stored_attributes[index] & canonical_members
                and loads[index] & tracked
            )
            if definition_match and _calls_named_helper(statement, helper_names):
                definition_match = False
            if (
                receiver_match
                or compound_match
                or definition_match
                or attribute_store_match
            ):
                if index not in selected:
                    selected.add(index)
                    changed = True

        dependency_names: set[str] = set()
        selected_definitions: set[str] = set()
        for index in selected:
            dependency_names.update(loads[index])
            selected_definitions.update(_assigned_names(body[index]))
        for name in dependency_names:
            lowered = name.lower()
            if name not in definitions:
                continue
            if name in ignored_dependencies or "layout" in lowered:
                continue
            if name not in tracked:
                tracked.add(name)
                changed = True
        for index, statement in enumerate(body):
            if index in selected:
                continue
            if not (loads[index] & selected_definitions):
                continue
            if any(member == "connect" for _receiver, member in calls[index]):
                selected.add(index)
                changed = True

    if not selected:
        return None
    cpp_lines = len(cpp.splitlines())
    selected_nodes: list[ast.stmt] = []
    for index in sorted(selected):
        statement = body[index]
        if isinstance(statement, (ast.FunctionDef, ast.AsyncFunctionDef)):
            if cpp_lines < 16:
                statement = _focused_short_function(
                    statement, covered_types, canonical_members
                )
            statement = _focused_canonical_function(
                statement, canonical_members
            )
        statement = _focused_canonical_compound(
            statement,
            covered_types,
            canonical_members,
            helper_names,
            tracked,
            preview_only_names,
        )
        selected_nodes.append(statement)

    used_names = {
        node.id
        for statement in selected_nodes
        for node in ast.walk(statement)
        if isinstance(node, ast.Name) and isinstance(node.ctx, ast.Load)
    }
    imports: list[str] = []
    for statement in module.body:
        if isinstance(statement, ast.Import):
            aliases = [
                alias
                for alias in statement.names
                if (alias.asname or alias.name.split(".", 1)[0]) in used_names
                or alias.name == "fluentqt"
            ]
            if aliases:
                imports.append(_format_import(ast.Import(names=aliases)))
        elif isinstance(statement, ast.ImportFrom):
            module_name = statement.module or ""
            if (
                module_name.startswith("fluentqt_gallery")
                and module_name != "fluentqt_gallery.metrics"
            ):
                continue
            aliases = [
                alias
                for alias in statement.names
                if (alias.asname or alias.name) in used_names
            ]
            if aliases:
                imports.append(
                    _format_import(
                        ast.ImportFrom(
                            module=statement.module,
                            names=aliases,
                            level=statement.level,
                        )
                    )
                )
    rendered_statements = [
        _render_outline_statement(
            source, statement, tuple(preview_parent_names)
        )
        for statement in selected_nodes
    ]
    rendered = "\n".join(rendered_statements)
    rendered = re.sub(
        r"([A-Za-z_][A-Za-z0-9_.]*)\(globals\(\)\.get\((['\"])gallery_parent\2\)\)",
        r"\1()",
        rendered,
    )
    rendered = _strip_gallery_parent(rendered)
    return "\n\n".join(
        part
        for part in (
            "\n".join(dict.fromkeys(imports)),
            rendered,
        )
        if part
    ).strip() + "\n"


def _uncanonical_preview_scaffolding_count(source: str, cpp: str) -> int:
    """Count Python preview layout calls that the C++ card does not teach."""

    try:
        module = ast.parse(source)
    except SyntaxError:
        return 0
    cpp_has_layout = bool(
        re.search(
            r"\bQ(?:Form|Grid|HBox|Stacked|VBox)Layout\b",
            cpp,
        )
    )
    cpp_has_widget = bool(re.search(r"\bQWidget\b", cpp))
    unmatched: set[str] = set()
    for node in ast.walk(module):
        if not isinstance(node, ast.Call):
            continue
        if isinstance(node.func, ast.Attribute):
            name = node.func.attr
        elif isinstance(node.func, ast.Name):
            name = node.func.id
        else:
            continue
        if name in _PREVIEW_LAYOUT_METHODS and not re.search(
            r"(?:->|\.){0}\s*\(".format(re.escape(name)), cpp
        ):
            unmatched.add(name)
        elif name in _PREVIEW_LAYOUT_CONSTRUCTORS and not cpp_has_layout:
            unmatched.add(name)
        elif name == "QWidget" and not cpp_has_widget:
            unmatched.add(name)
    return len(unmatched)


def _concise_display_source(
    source: str,
    widget_name: str,
    route_id: str,
    sample_id: str,
    covered_types: Sequence[str],
) -> str:
    """Remove app-only preview infrastructure from a teaching snippet.

    The exact executable source remains in ``PreviewResult.preview_source``.
    C++ Gallery cards likewise show the component-facing setup rather than the
    implementation of reusable sample painters, delegates, and surfaces.
    """

    try:
        module = ast.parse(source)
    except SyntaxError:
        return source

    root_index = None
    for index, statement in enumerate(module.body):
        if widget_name in _assigned_names(statement):
            root_index = index
            break
    if root_index is None:
        return source

    last_leading_helper = -1
    for index, statement in enumerate(module.body[:root_index]):
        if isinstance(
            statement, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)
        ):
            last_leading_helper = index

    if last_leading_helper >= 0:
        body_index = last_leading_helper + 1
    else:
        body_index = next(
            (
                index
                for index, statement in enumerate(module.body)
                if not isinstance(statement, (ast.Import, ast.ImportFrom))
            ),
            root_index,
        )
    while body_index < len(module.body) and isinstance(
        module.body[body_index], (ast.Import, ast.ImportFrom)
    ):
        body_index += 1
    if body_index >= len(module.body):
        return source

    body_nodes = module.body[body_index:]
    used_names = {
        node.id
        for statement in body_nodes
        for node in ast.walk(statement)
        if isinstance(node, ast.Name) and isinstance(node.ctx, ast.Load)
    }
    imports: list[str] = []
    omitted_names: set[str] = set()
    for statement in module.body:
        if isinstance(statement, ast.Import):
            aliases = [
                alias
                for alias in statement.names
                if (alias.asname or alias.name.split(".", 1)[0]) in used_names
                or alias.name == "fluentqt"
            ]
            if aliases:
                imports.append(_format_import(ast.Import(names=aliases)))
        elif isinstance(statement, ast.ImportFrom):
            module_name = statement.module or ""
            aliases = [
                alias
                for alias in statement.names
                if (alias.asname or alias.name) in used_names
            ]
            if (
                module_name.startswith("fluentqt_gallery")
                and module_name != "fluentqt_gallery.metrics"
            ):
                omitted_names.update(alias.asname or alias.name for alias in aliases)
                continue
            if aliases:
                imports.append(
                    _format_import(
                        ast.ImportFrom(
                            module=statement.module,
                            names=aliases,
                            level=statement.level,
                        )
                    )
                )

    for statement in module.body[:body_index]:
        omitted_names.update(_assigned_names(statement))

    lines = source.splitlines()
    body = "\n".join(lines[module.body[body_index].lineno - 1 :]).rstrip()
    body = re.sub(
        r"QWidget\(globals\(\)\.get\((['\"])gallery_parent\1\)\)",
        "QWidget()",
        body,
    )
    body = _strip_gallery_parent(body)
    parts = ["\n".join(dict.fromkeys(imports))]
    if omitted_names & used_names:
        parts.append(
            "# Gallery-only preview drawing/model helpers are omitted."
        )
    parts.append(body)
    concise = "\n\n".join(part for part in parts if part).strip() + "\n"
    cpp_lines = len(SAMPLE_BY_KEY[(route_id, sample_id)].cpp_snippet.splitlines())
    has_public_component = any(
        "fluentqt.{0}".format(covered) in concise
        for covered in covered_types
    )
    if not has_public_component:
        relevant_helpers = [
            index
            for index, statement in enumerate(module.body[:body_index])
            if isinstance(
                statement,
                (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef),
            )
            and _covered_constructor_names(statement, covered_types)
        ]
        if relevant_helpers:
            helper_outline = _canonical_outline(
                module,
                source,
                relevant_helpers[-1],
                route_id,
                sample_id,
                covered_types,
            )
            if helper_outline is not None:
                return helper_outline
    preview_scaffolding = _uncanonical_preview_scaffolding_count(
        concise,
        SAMPLE_BY_KEY[(route_id, sample_id)].cpp_snippet,
    )
    needs_outline = (
        len(concise.splitlines()) > max(14, int(cpp_lines * 1.6))
        or "from fluentqt_gallery" in source
        or preview_scaffolding > 0
    )
    if needs_outline:
        outline = _canonical_outline(
            module,
            source,
            body_index,
            route_id,
            sample_id,
            covered_types,
        )
        if outline is not None:
            outline_scaffolding = _uncanonical_preview_scaffolding_count(
                outline,
                SAMPLE_BY_KEY[(route_id, sample_id)].cpp_snippet,
            )
            outline_lines = len(outline.splitlines())
            concise_lines = len(concise.splitlines())
            if outline_lines < concise_lines or (
                outline_lines == concise_lines
                and outline_scaffolding < preview_scaffolding
            ):
                return outline
    return concise


_DISPLAY_LOOP_LIMIT = 8
_DISPLAY_NAME_FIELDS = (
    "text",
    "label_text",
    "caption",
    "title",
    "header",
    "name",
)


def _fixed_display_values(
    expression: ast.AST,
    sequence_definitions: Mapping[str, ast.Tuple | ast.List],
) -> list[ast.AST] | None:
    """Resolve a small, deterministic iterator used by teaching code."""

    if isinstance(expression, (ast.Tuple, ast.List)):
        return list(expression.elts)
    if isinstance(expression, ast.Name):
        definition = sequence_definitions.get(expression.id)
        return list(definition.elts) if definition is not None else None
    if not isinstance(expression, ast.Call) or not isinstance(
        expression.func, ast.Name
    ):
        return None
    if expression.func.id == "range" and not expression.keywords:
        arguments = []
        for argument in expression.args:
            if not isinstance(argument, ast.Constant) or not isinstance(
                argument.value, int
            ):
                return None
            arguments.append(argument.value)
        try:
            values = range(*arguments)
        except TypeError:
            return None
        if len(values) > _DISPLAY_LOOP_LIMIT:
            return None
        return [ast.Constant(value) for value in values]
    if expression.func.id != "enumerate" or not 1 <= len(expression.args) <= 2:
        return None
    values = _fixed_display_values(expression.args[0], sequence_definitions)
    if values is None:
        return None
    start = 0
    if len(expression.args) == 2:
        start_node = expression.args[1]
        if not isinstance(start_node, ast.Constant) or not isinstance(
            start_node.value, int
        ):
            return None
        start = start_node.value
    return [
        ast.Tuple(
            elts=[ast.Constant(start + index), copy.deepcopy(value)],
            ctx=ast.Load(),
        )
        for index, value in enumerate(values)
    ]


def _display_loop_bindings(
    target: ast.AST,
    value: ast.AST,
) -> dict[str, ast.AST] | None:
    """Pair one destructuring loop target with its fixed iteration value."""

    if isinstance(target, ast.Name):
        return {target.id: value}
    if not isinstance(target, (ast.Tuple, ast.List)) or not isinstance(
        value, (ast.Tuple, ast.List)
    ):
        return None
    if len(target.elts) != len(value.elts):
        return None
    bindings: dict[str, ast.AST] = {}
    for child_target, child_value in zip(target.elts, value.elts):
        child_bindings = _display_loop_bindings(child_target, child_value)
        if child_bindings is None:
            return None
        bindings.update(child_bindings)
    return bindings


class _DisplayLoopLocalCollector(ast.NodeVisitor):
    """Collect loop-body stores without crossing a nested Python scope."""

    def __init__(self) -> None:
        self.names: set[str] = set()

    def visit_Name(self, node: ast.Name) -> None:
        if isinstance(node.ctx, ast.Store):
            self.names.add(node.id)

    def visit_Lambda(self, _node: ast.Lambda) -> None:
        return

    def visit_FunctionDef(self, _node: ast.FunctionDef) -> None:
        return

    def visit_AsyncFunctionDef(self, _node: ast.AsyncFunctionDef) -> None:
        return

    def visit_ClassDef(self, _node: ast.ClassDef) -> None:
        return


def _display_iteration_slug(
    bindings: Mapping[str, ast.AST],
    fallback: int,
) -> str:
    """Choose a readable identifier from a fixed iteration's label."""

    value: object | None = None
    for name in _DISPLAY_NAME_FIELDS:
        candidate = bindings.get(name)
        if isinstance(candidate, ast.Constant) and isinstance(
            candidate.value, str
        ):
            value = candidate.value
            break
    if value is None:
        for candidate in bindings.values():
            if isinstance(candidate, ast.Constant) and isinstance(
                candidate.value, (str, int)
            ):
                value = candidate.value
                break
    if value is None:
        for candidate in bindings.values():
            if isinstance(candidate, ast.Attribute):
                value = candidate.attr
                break
    slug = re.sub(r"[^A-Za-z0-9]+", "_", str(value or fallback)).strip("_")
    slug = re.sub(r"(?<!^)(?=[A-Z])", "_", slug).lower()
    if not slug or slug[0].isdigit() or keyword.iskeyword(slug):
        slug = "item_{0}".format(fallback)
    return slug


def _display_local_name(base: str, slug: str) -> str:
    if base == slug or base.startswith(slug + "_"):
        return base
    if base.endswith("_layout"):
        return "{0}_{1}".format(slug, base)
    return "{0}_{1}".format(slug, base)


def _replace_display_names(
    source: str,
    bindings: Mapping[str, ast.AST],
    local_names: Mapping[str, str],
) -> str:
    """Substitute fixed loop values while retaining authored line wrapping."""

    replacements = {
        name: _stable_unparse(value) for name, value in bindings.items()
    }
    replacements.update(local_names)
    lines = source.splitlines()
    try:
        module = ast.parse(source)
    except SyntaxError:
        module = ast.Module(body=[], type_ignores=[])

    spans: dict[int, list[tuple[int, int, str]]] = {}
    covered: dict[int, list[tuple[int, int]]] = {}
    for node in ast.walk(module):
        if not isinstance(node, ast.Subscript) or not isinstance(
            node.value, ast.Name
        ):
            continue
        bound = bindings.get(node.value.id)
        index = node.slice
        if not isinstance(bound, (ast.Tuple, ast.List)) or not isinstance(
            index, ast.Constant
        ) or not isinstance(index.value, int):
            continue
        if not 0 <= index.value < len(bound.elts):
            continue
        if node.lineno != node.end_lineno:
            continue
        row = node.lineno - 1
        spans.setdefault(row, []).append(
            (
                node.col_offset,
                node.end_col_offset,
                _stable_unparse(bound.elts[index.value]),
            )
        )
        covered.setdefault(row, []).append(
            (node.col_offset, node.end_col_offset)
        )

    for node in ast.walk(module):
        if not isinstance(node, ast.Name) or node.id not in replacements:
            continue
        if node.lineno != node.end_lineno:
            continue
        row = node.lineno - 1
        if any(
            start <= node.col_offset < end
            for start, end in covered.get(row, ())
        ):
            continue
        spans.setdefault(row, []).append(
            (node.col_offset, node.end_col_offset, replacements[node.id])
        )

    for row, edits in spans.items():
        for start, end, replacement in sorted(edits, reverse=True):
            lines[row] = lines[row][:start] + replacement + lines[row][end:]
    return "\n".join(lines)


def _explicit_display_source(
    route_id: str,
    sample_id: str,
    source: str,
) -> str:
    """Expand fixed Gallery construction loops when C++ is also explicit.

    A teaching card should name a small, fixed set of controls directly.  Data
    driven examples keep their loops when the canonical C++ sample does the
    same, so long models and genuinely dynamic behavior stay concise.
    """

    override = _explicit_display_override(route_id, sample_id)
    if override is not None:
        return override
    sample = SAMPLE_BY_KEY[(route_id, sample_id)]
    if re.search(r"\bfor\s*\(", sample.cpp_snippet):
        return source
    try:
        module = ast.parse(source)
    except SyntaxError:
        return source

    sequence_definitions: dict[str, ast.Tuple | ast.List] = {}
    definition_indexes: dict[str, int] = {}
    load_counts: dict[str, int] = {}
    for node in ast.walk(module):
        if isinstance(node, ast.Name) and isinstance(node.ctx, ast.Load):
            load_counts[node.id] = load_counts.get(node.id, 0) + 1
    for index, statement in enumerate(module.body):
        if not isinstance(statement, ast.Assign) or len(statement.targets) != 1:
            continue
        target = statement.targets[0]
        if isinstance(target, ast.Name) and isinstance(
            statement.value, (ast.Tuple, ast.List)
        ):
            sequence_definitions[target.id] = statement.value
            definition_indexes[target.id] = index

    replacements: list[tuple[int, int, list[str]]] = []
    removable_indexes: set[int] = set()
    for index, statement in enumerate(module.body):
        if not isinstance(statement, ast.For) or statement.orelse:
            continue
        if any(
            isinstance(node, (ast.Break, ast.Continue, ast.Yield, ast.YieldFrom))
            for node in ast.walk(statement)
        ):
            continue
        values = _fixed_display_values(statement.iter, sequence_definitions)
        if not values or len(values) > _DISPLAY_LOOP_LIMIT:
            continue
        bindings = [
            _display_loop_bindings(statement.target, value) for value in values
        ]
        if any(binding is None for binding in bindings):
            continue

        collector = _DisplayLoopLocalCollector()
        for child in statement.body:
            collector.visit(child)
        target_names = _assigned_names(statement.target)
        local_names = collector.names - target_names
        trailing_loads = {
            node.id
            for trailing in module.body[index + 1 :]
            for node in ast.walk(trailing)
            if isinstance(node, ast.Name) and isinstance(node.ctx, ast.Load)
        }
        if local_names & trailing_loads:
            continue

        body_lines = source.splitlines()[
            statement.body[0].lineno - 1 : statement.body[-1].end_lineno
        ]
        body_source = dedent("\n".join(body_lines)).rstrip()
        expanded: list[str] = []
        used_slugs: set[str] = set()
        for ordinal, raw_binding in enumerate(bindings, 1):
            assert raw_binding is not None
            slug = _display_iteration_slug(raw_binding, ordinal)
            if slug in used_slugs:
                slug = "{0}_{1}".format(slug, ordinal)
            used_slugs.add(slug)
            renamed = {
                name: _display_local_name(name, slug)
                for name in local_names
            }
            expanded.append(
                _replace_display_names(body_source, raw_binding, renamed)
            )
        replacements.append(
            (statement.lineno - 1, statement.end_lineno, ["\n\n".join(expanded)])
        )

        if isinstance(statement.iter, ast.Name):
            iterator_name = statement.iter.id
            definition_index = definition_indexes.get(iterator_name)
            if definition_index is not None and load_counts.get(iterator_name) == 1:
                removable_indexes.add(definition_index)

    if not replacements:
        return source
    for definition_index in removable_indexes:
        statement = module.body[definition_index]
        replacements.append((statement.lineno - 1, statement.end_lineno, []))

    lines = source.splitlines()
    for start, end, replacement in sorted(replacements, reverse=True):
        lines[start:end] = replacement
    result = "\n".join(lines)
    result = re.sub(r"\n{3,}", "\n\n", result).strip() + "\n"
    return result


def _explicit_display_override(route_id: str, sample_id: str) -> str | None:
    """Load focused examples only for the requested Gallery category."""

    entry = ENTRY_BY_ROUTE_ID.get(route_id)
    if entry is None:
        return None
    category = entry.category_id
    if category in {"basic-input", "date-time", "foundation", "text-fields", "windowing"}:
        from ._teaching_controls import display_source
    elif category == "chart-tools":
        from .native_samples_charttools import display_source
    elif category == "web-bridge":
        from .native_samples_webbridge import display_source
    elif category in {"layout", "collections", "charts", "dialogs-flyouts"}:
        from ._teaching_layout import display_source
    elif category == "menus-toolbars":
        from ._teaching_commands import display_source
    elif category == "navigation":
        from ._teaching_navigation import display_source
    elif category in {"status-info", "scrolling"}:
        from ._teaching_status import display_source
    else:
        return None
    return display_source(route_id, sample_id)


def _result(
    widget: QWidget,
    source: str,
    *covered_types: str,
    source_driven: bool = False,
    display_source: str | None = None,
) -> PreviewResult:
    return PreviewResult(
        widget=widget,
        source=display_source if display_source is not None else source,
        covered_types=tuple(covered_types),
        preview_source=source,
        parity_level="native-equivalent",
        source_driven=source_driven,
    )


_DIRECT_TEXT_COLOR = re.compile(
    r"(?:^|[;{\n])\s*color\s*:",
    flags=re.IGNORECASE,
)


def _apply_preview_text_contract(widget: QWidget) -> None:
    """Keep default Fluent labels readable on the styled preview surface.

    The Gallery sample card installs QStyleSheetStyle over its subtree. Qt can
    then ignore a child Label's palette-only WindowText value, although the
    same snippet is correct in a plain application window. Give only labels
    without an explicit semantic role or caller-owned CSS color a Primary role
    while they are hosted by the Gallery. The displayed teaching source stays
    focused on the component API, and custom/semantic colors remain untouched.
    """

    labels = list(widget.findChildren(fluentqt.Label))
    if isinstance(widget, fluentqt.Label):
        labels.insert(0, widget)
    for label in labels:
        if label.textColorRole() != fluentqt.Label.TextColorRole.Default:
            continue
        if _DIRECT_TEXT_COLOR.search(label.styleSheet()):
            continue
        label.setTextColorRole(fluentqt.Label.TextColorRole.Primary)


@lru_cache(maxsize=128)
def _prepare_sample(
    route_id: str,
    sample_id: str,
    widget_name: str,
    source: str,
    covered_types: tuple[str, ...],
):
    """Cache immutable code and teaching text. Each preview gets a fresh namespace."""
    source = _apply_root_parent_contract(source, widget_name)
    source = _apply_root_layout_contract(route_id, sample_id, source, widget_name)
    code = compile(source, f"<{route_id}/{sample_id}>", "exec")
    display = _concise_display_source(source, widget_name, route_id, sample_id, covered_types)
    return source, code, display


def register_source_samples(
    route_id: str,
    covered_types: Sequence[str],
    samples: Mapping[str, SourceSpec],
) -> None:
    """Compile the full preview once and derive a concise teaching snippet from it."""

    sample_specs = dict(samples)
    covered_types = tuple(covered_types)

    @native_samples(route_id, *sample_specs)
    def build(sample_id: str, parent: QWidget | None) -> PreviewResult:
        widget_name, source = sample_specs[sample_id]
        source, code, display = _prepare_sample(
            route_id, sample_id, widget_name, source, covered_types
        )
        namespace: dict[str, object] = {
            "__name__": "fluentqt_gallery_{0}_{1}".format(
                route_id.replace("-", "_"), sample_id.replace("-", "_")
            ),
            # Source snippets may opt into the real Gallery host when an API
            # resolves behavior at construction time (for example the
            # window-scoped EditingCommandRouter). Standalone execution falls
            # back to None via globals().get("gallery_parent").
            "gallery_parent": parent,
        }
        exec(code, namespace)
        widget = namespace.get(widget_name)
        if not isinstance(widget, QWidget):
            raise TypeError(
                "Source-driven Gallery sample {0}/{1} did not create QWidget {2!r}"
                .format(route_id, sample_id, widget_name)
            )
        if parent is not None and widget.parentWidget() is not parent:
            widget.setParent(parent)
        widget._fluentqt_gallery_source_namespace = namespace
        return _result(
            widget,
            source,
            *covered_types,
            source_driven=True,
            display_source=display,
        )


def _font_icon_source(sample_id: str) -> str:
    glyph = "\ue721" if sample_id == "font-icon-optical-sizes" else "\ue72a"
    source_lines = [
        "def make_icon_cell(parent, glyph, size, caption, color=QColor(), rotation=0.0):",
        "    cell = QWidget(parent)",
        "    cell_layout = QVBoxLayout(cell)",
        "    cell_layout.setContentsMargins(8, 4, 8, 4)",
        "    cell_layout.setSpacing(8)",
        "    cell_layout.setAlignment(Qt.AlignHCenter | Qt.AlignTop)",
        "    icon = fluentqt.FontIcon(glyph, cell)",
        "    icon.setIconSize(size)",
        "    icon.setColor(color)",
        "    icon.setRotation(rotation)",
        "    icon.setAccessibleName(caption)",
        "    label = fluentqt.Label(caption, cell)",
        "    label.setFluentTypography(fluentqt.FontRole.Caption)",
        "    label.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)",
        "    label.setAlignment(Qt.AlignCenter)",
        "    cell_layout.addWidget(icon, 0, Qt.AlignHCenter)",
        "    cell_layout.addWidget(label)",
        "    return cell",
        "",
        "root = fluentqt.Card()" if sample_id == "font-icon-optical-sizes" else "root = QWidget()",
        "layout = QHBoxLayout(root)",
    ]
    if sample_id == "font-icon-optical-sizes":
        source_lines.extend(
            (
                "root.setFixedSize(420, 104)",
                "layout.setContentsMargins(18, 14, 18, 14)",
                "layout.setSpacing(22)",
            )
        )
        source_lines.extend(
            (
                "values = (",
                "    (fluentqt.Typography.IconSize.Compact, '12 px', QColor(), 0.0),",
                "    (fluentqt.Typography.IconSize.Standard, '16 px', QColor(), 0.0),",
                "    (24, '24 px', QColor(), 0.0),",
                "    (32, '32 px', QColor(), 0.0),",
                ")",
            )
        )
    else:
        source_lines.extend(
            (
                "values = (",
                "    (24, 'Inherited', QColor(), 0.0),",
                "    (24, 'Accent \\u00b7 90\\u00b0', QColor('#0F6CBD'), 90.0),",
                "    (24, 'Warning \\u00b7 180\\u00b0', QColor('#F7630C'), 180.0),",
                ")",
            )
        )
    source_lines.extend(
        (
            "for size, caption, color, rotation in values:",
            "    layout.addWidget(make_icon_cell(root, {0!r}, size, caption, color, rotation))".format(glyph),
        )
    )
    if sample_id == "font-icon-optical-sizes":
        source_lines.append("layout.addStretch(1)")
    return _source(
        *source_lines,
        imports="from PySide6.QtCore import Qt\nfrom PySide6.QtGui import QColor\nfrom PySide6.QtWidgets import QHBoxLayout, QVBoxLayout, QWidget",
    )


register_source_samples(
    "font-icon",
    ("FontIcon",),
    {
        "font-icon-custom-font": (
            "root",
            _source(
                'root = QWidget()',
                'layout = QHBoxLayout(root)',
                'layout.setContentsMargins(0, 0, 0, 0)',
                'layout.setSpacing(20)',
                'layout.setAlignment(Qt.AlignLeft | Qt.AlignVCenter)',
                '',
                'def add_icon(icon, caption):',
                '    cell = QWidget(root)',
                '    body = QVBoxLayout(cell)',
                '    body.setContentsMargins(8, 4, 8, 4)',
                '    body.setSpacing(8)',
                '    body.setAlignment(Qt.AlignHCenter | Qt.AlignTop)',
                '    icon.setAccessibleName(caption)',
                '    label = fluentqt.Label(caption, cell)',
                '    label.setFluentTypography(fluentqt.FontRole.Caption)',
                '    label.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)',
                '    label.setAlignment(Qt.AlignCenter)',
                '    body.addWidget(icon, 0, Qt.AlignHCenter)',
                '    body.addWidget(label)',
                '    layout.addWidget(cell)',
                '',
                'family = fluentqt.font_for_role(fluentqt.FontRole.Body).family()',
                'custom = fluentqt.FontIcon("F", root)',
                'custom.setFontFamily(family)',
                'custom.setIconSize(24)',
                'add_icon(custom, "UI font")',
                '',
                'rotated = fluentqt.FontIcon("F", root)',
                'rotated.setFontFamily(family)',
                'rotated.setIconSize(24)',
                'rotated.setRotation(90.0)',
                'add_icon(rotated, "Rotated · 90°")',
                '',
                'disabled = fluentqt.FontIcon("F", root)',
                'disabled.setFontFamily(family)',
                'disabled.setIconSize(24)',
                'disabled.setEnabled(False)',
                'add_icon(disabled, "Disabled")',
                imports=(
                    "from PySide6.QtCore import Qt\n"
                    "from PySide6.QtWidgets import QHBoxLayout, QVBoxLayout, QWidget"
                ),
            ),
        ),
        "font-icon-optical-sizes": ("root", _font_icon_source("font-icon-optical-sizes")),
        "font-icon-color-rotation": ("root", _font_icon_source("font-icon-color-rotation")),
    },
)


_ACCENT_PALETTE = (
    QColor(0x00, 0x78, 0xD4),
    QColor(0x03, 0x83, 0x87),
    QColor(0xCA, 0x50, 0x10),
    QColor(0x87, 0x64, 0xB8),
    QColor(0xC2, 0x39, 0xB3),
    QColor(0x49, 0x82, 0x05),
)


def _initials_avatar(name: str, background: QColor, size: int = 28) -> QPixmap:
    screen = QGuiApplication.primaryScreen()
    dpr = max(1.0, screen.devicePixelRatio() if screen is not None else 1.0)
    physical = max(1, round(size * dpr))
    pixmap = QPixmap(physical, physical)
    pixmap.setDevicePixelRatio(dpr)
    pixmap.fill(Qt.GlobalColor.transparent)
    initials = "".join(word[0].upper() for word in name.split()[:2])
    painter = QPainter(pixmap)
    painter.setRenderHint(QPainter.RenderHint.Antialiasing)
    painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
    painter.setPen(Qt.PenStyle.NoPen)
    painter.setBrush(background)
    painter.drawEllipse(QRectF(0, 0, size, size))
    font = QFont()
    font.setPixelSize(round(size * 0.42))
    font.setWeight(QFont.Weight.DemiBold)
    painter.setFont(font)
    painter.setPen(Qt.GlobalColor.white)
    painter.drawText(
        QRectF(0, 0, size, size),
        Qt.AlignmentFlag.AlignCenter,
        initials,
    )
    painter.end()
    return pixmap


def _glyph_pixmap(glyph: str, background: QColor, size: int) -> QPixmap:
    screen = QGuiApplication.primaryScreen()
    dpr = max(1.0, screen.devicePixelRatio() if screen is not None else 1.0)
    physical = max(1, round(size * dpr))
    pixmap = QPixmap(physical, physical)
    pixmap.setDevicePixelRatio(dpr)
    pixmap.fill(Qt.GlobalColor.transparent)
    painter = QPainter(pixmap)
    painter.setRenderHint(QPainter.RenderHint.Antialiasing)
    painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
    tile = QRectF(0, 0, size, size)
    painter.setPen(Qt.PenStyle.NoPen)
    painter.setBrush(background)
    painter.drawRoundedRect(tile, size / 4.0, size / 4.0)
    icon_font = QFont("FluentQt Icons")
    icon_font.setPixelSize(round(size * 0.55))
    painter.setFont(icon_font)
    painter.setPen(Qt.GlobalColor.white)
    painter.drawText(tile, Qt.AlignmentFlag.AlignCenter, glyph)
    painter.end()
    return pixmap


class _GalleryListRowDelegate(QStyledItemDelegate):
    """Python port of the C++ Gallery's ListRowDelegate."""

    def __init__(self, view: fluentqt.ListView):
        super().__init__(view)
        self._view = view

    def paint(self, painter, option, index):
        if not index.isValid():
            return
        from .foundation_pages import _theme_snapshot

        snapshot = _theme_snapshot(self)
        colors = snapshot["colors"]
        painter.save()
        painter.setRenderHint(QPainter.RenderHint.Antialiasing)
        painter.setRenderHint(QPainter.RenderHint.SmoothPixmapTransform)
        selected = bool(option.state & QStyle.StateFlag.State_Selected)
        enabled = bool(option.state & QStyle.StateFlag.State_Enabled)
        hovered = bool(option.state & QStyle.StateFlag.State_MouseOver)
        pressed = bool(option.state & QStyle.StateFlag.State_Sunken) and hovered
        background = QColor(Qt.GlobalColor.transparent)
        if enabled:
            if pressed:
                background = colors["subtleTertiary"]
            elif selected or hovered:
                background = colors["subtleSecondary"]

        background_rect = QRectF(option.rect).adjusted(2.0, 1.0, -2.0, -1.0)
        if background.alpha() > 0:
            path = QPainterPath()
            path.addRoundedRect(background_rect, 4.0, 4.0)
            painter.setPen(Qt.PenStyle.NoPen)
            painter.setBrush(background)
            painter.drawPath(path)

        cursor_x = background_rect.left() + 14.0
        extent = option.decorationSize
        if not extent.isValid() or extent.isEmpty():
            extent = self._view.iconSize()
        if not extent.isValid() or extent.isEmpty():
            extent = QSize(24, 24)
        decoration = index.data(Qt.ItemDataRole.DecorationRole)
        if isinstance(decoration, QPixmap) and not decoration.isNull():
            icon_rect = QRect(
                round(cursor_x),
                round(background_rect.center().y() - extent.height() / 2.0),
                extent.width(),
                extent.height(),
            )
            painter.drawPixmap(icon_rect, decoration)
            cursor_x = icon_rect.right() + 12.0

        text_rect = QRectF(
            cursor_x,
            background_rect.top(),
            background_rect.right() - cursor_x - 8.0,
            background_rect.height(),
        )
        if not enabled:
            text_color = colors["textDisabled"]
        else:
            text_color = colors["textPrimary"]
        painter.setPen(text_color)
        font = QFont(option.font)
        if selected:
            font.setWeight(QFont.Weight.DemiBold)
        painter.setFont(font)
        text = str(index.data(Qt.ItemDataRole.DisplayRole) or "")
        painter.drawText(
            text_rect,
            Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter,
            painter.fontMetrics().elidedText(
                text,
                Qt.TextElideMode.ElideRight,
                int(text_rect.width()),
            ),
        )
        painter.restore()

    def sizeHint(self, option, index):
        hint = super().sizeHint(option, index)
        hint.setHeight(max(hint.height(), 36))
        hint.setWidth(hint.width() + 26)
        return hint


@lru_cache(maxsize=128)
def _teaching_source(route_id: str, sample_id: str, source: str) -> str:
    source = _explicit_display_source(route_id, sample_id, source)
    source = _align_cpp_icon_names(route_id, sample_id, _semantic_icon_source(source))
    return _format_display_source(source, SAMPLE_BY_KEY[(route_id, sample_id)].cpp_snippet)


def build_native_sample(
    route_id: str,
    sample_id: str,
    parent: QWidget | None,
) -> PreviewResult | None:
    builder = _BUILDERS.get((route_id, sample_id))
    if builder is None:
        return None
    result = builder(sample_id, parent)
    _apply_preview_text_contract(result.widget)
    result.source = _teaching_source(route_id, sample_id, result.source)
    result.route_id = route_id
    result.sample_id = sample_id
    result.parity_level = ENTRY_BY_ROUTE_ID[route_id].parity_level
    return result


def ported_sample_keys() -> frozenset[tuple[str, str]]:
    return frozenset(_BUILDERS)


# Registration modules are imported only after the registry API is complete.
from . import native_samples_basic as _native_samples_basic  # noqa: E402,F401
from . import native_samples_charts as _native_samples_charts  # noqa: E402,F401
from . import native_samples_collections as _native_samples_collections  # noqa: E402,F401
from . import native_samples_dialogs as _native_samples_dialogs  # noqa: E402,F401
from . import native_samples_layout as _native_samples_layout  # noqa: E402,F401
from . import native_samples_particles as _native_samples_particles  # noqa: E402,F401
from . import native_samples_property_panel as _native_samples_property_panel  # noqa: E402,F401
from . import native_samples_navigation as _native_samples_navigation  # noqa: E402,F401
from . import native_samples_sequences as _native_samples_sequences  # noqa: E402,F401
from . import native_samples_scrolling as _native_samples_scrolling  # noqa: E402,F401
from . import native_samples_status as _native_samples_status  # noqa: E402,F401
from . import native_samples_text_window as _native_samples_text_window  # noqa: E402,F401
from . import native_samples_files as _native_samples_files  # noqa: E402,F401
from . import native_samples_datetime as _native_samples_datetime  # noqa: E402,F401
from . import native_samples_webbridge as _native_samples_webbridge  # noqa: E402,F401
from .spatial_support import SPATIAL_AVAILABLE  # noqa: E402

if SPATIAL_AVAILABLE:
    from . import native_samples_spatial as _native_samples_spatial  # noqa: E402,F401

from .catalog import CHART_TOOLS_AVAILABLE  # noqa: E402

if CHART_TOOLS_AVAILABLE:
    from . import native_samples_charttools as _native_samples_charttools  # noqa: E402,F401

from .qmlbridge_support import QML_BRIDGE_AVAILABLE  # noqa: E402

if QML_BRIDGE_AVAILABLE:
    from . import native_samples_qmlbridge as _native_samples_qmlbridge  # noqa: E402,F401


__all__ = ["build_native_sample", "ported_sample_keys", "register_source_samples"]
