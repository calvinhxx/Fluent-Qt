"""Keep WebBridge's embedded webview private in macOS and Linux static SDKs."""

from pathlib import Path
import re
import subprocess
import sys


def check_symbols(symbols: str) -> None:
    # Include undefined references. A consumer's earlier archive could silently
    # satisfy those even when WebBridge defines its own prefixed functions.
    leaked = re.search(r"\bwebview::|\s_?webview_\w+$", symbols, re.MULTILINE)
    if leaked:
        raise ValueError(f"Unisolated webview symbol: {leaked.group().strip()}")
    functions = re.findall(r"\bT _?fluentqt_webview_(\w+)$", symbols, re.MULTILINE)
    if len(set(functions)) != 17 or len(functions) != 17:
        raise ValueError(f"Expected 17 distinct private webview 0.12.0 functions, got {functions}")


def main(archive: Path) -> None:
    symbols = subprocess.check_output(["nm", "-g", "-C", str(archive)], text=True)
    check_symbols(symbols)
    if sys.platform == "darwin":
        # Runtime-registered classes have no Objective-C class symbols in nm.
        data = archive.read_bytes()
        for name in (b"WebviewWKScriptMessageHandler", b"WebviewWKUIDelegate"):
            if b"FluentQt" + name + b"\0" not in data:
                raise ValueError(f"Missing private Objective-C class name for {name.decode()}")
    print(f"Verified private webview symbols in {archive.name}")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
