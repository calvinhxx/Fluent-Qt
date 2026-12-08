"""Compile a Designer form with the active PySide6 uic, including Qt 6.2."""
import argparse
import ast
from itertools import accumulate
from pathlib import Path
import shutil
import subprocess
import sys
import sysconfig


def portable_uic_source(source):
    """Resolve the uic expressions whose C++ spellings differ from the Python API."""
    if (b"QStringList()" not in source and b"fluent.charts.HeatMapChart." not in source
            and b"fluent.layout.SettingCard." not in source and b"fluent.layout.Card." not in source):
        return source
    tree = ast.parse(source)
    aliases = {alias.name: alias.asname or alias.name for node in tree.body
               if isinstance(node, ast.ImportFrom) and node.module == "fluentqt_designer"
               for alias in node.names}
    enum_owners = {
        (b"fluent.charts.HeatMapChart", "CoordinateMode"): aliases.get("FluentHeatMapChart"),
        (b"fluent.charts.HeatMapChart", "ColorScale"): aliases.get("FluentHeatMapChart"),
        (b"fluent.layout.SettingCard", "LayoutMode"): aliases.get("FluentSettingCard"),
        (b"fluent.layout.Card", "Appearance"): aliases.get("FluentCard") or aliases.get("FluentSettingCard"),
    }
    offsets = list(accumulate(map(len, source.splitlines(keepends=True)), initial=0))
    replacements = []

    def span(node):
        return offsets[node.lineno - 1] + node.col_offset, offsets[node.end_lineno - 1] + node.end_col_offset

    def visit(node):
        if isinstance(node, ast.Attribute) and isinstance(node.value, ast.Attribute):
            start, end = span(node.value)
            owner = enum_owners.get((source[start:end], node.attr))
            if owner:
                replacements.append((start, end, owner.encode()))
                return
        head = node
        values = []
        while isinstance(head, ast.BinOp) and isinstance(head.op, ast.LShift):
            start, end = span(head.right)
            values.append(source[start:end])
            head = head.left
        if (isinstance(head, ast.Call) and isinstance(head.func, ast.Name)
                and head.func.id == "QStringList" and not head.args and not head.keywords):
            start, end = span(node)
            replacements.append((start, end, b"[" + b", ".join(reversed(values)) + b"]"))
            return
        for child in ast.iter_child_nodes(node):
            visit(child)

    visit(tree)
    for start, end, value in sorted(replacements, reverse=True):
        source = source[:start] + value + source[end:]
    return source


def portable_string_lists(source):
    """Compatibility entry point for callers that normalize Qt 6.2 string lists."""
    return portable_uic_source(source)


def compile_form(path):
    uic = shutil.which("pyside6-uic", path=sysconfig.get_path("scripts"))
    if not uic:
        raise RuntimeError("Install PySide6 in this Python environment to use pyside6-uic.")
    return portable_uic_source(subprocess.check_output([uic, str(path)]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("form", type=Path)
    parser.add_argument("-o", "--output", type=Path)
    args = parser.parse_args()
    code = compile_form(args.form)
    if args.output:
        args.output.write_bytes(code)
    else:
        sys.stdout.buffer.write(code)
