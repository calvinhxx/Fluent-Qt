"""Common formatting for runnable and focused Python snippets."""

from textwrap import dedent


def _source(*lines: str, imports: str = "") -> str:
    prefix = "import fluentqt\n"
    if imports:
        prefix += imports.rstrip() + "\n"
    return prefix + "\n" + "\n".join(lines) + "\n"


def focused(body: str, imports: str = "") -> str:
    return _source(*dedent(body).strip().splitlines(), imports=imports)
