#!/usr/bin/env python3
"""MCP stdio adapter for an explicitly enabled local FluentQt preview session."""

from __future__ import annotations

import argparse
import base64
import json
from pathlib import Path
import sys

AI_TOOLS_DIR = Path(__file__).resolve().parents[1] / "ai"
if str(AI_TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(AI_TOOLS_DIR))

from fluent_qt_preview_client import PreviewClient
from fluent_qt_preview_editor.protocol import editor_tools
from mcp_stdio import ProtocolError, StdioMcpServer, VERSIONS, json_tool_result, make_tool as tool


TARGET = {"type": "string", "minLength": 1, "description": "Current inspect id or unique object_name."}
TOOLS = [
    tool("preview_inspect", "Read the real widget tree, bounds, accessible names, data and Inspector findings."),
    tool("preview_screenshot", "Capture the running preview as a PNG image."),
    tool("preview_click", "Click a visible enabled control using Qt input events.", {"target": TARGET}, ("target",)),
    tool("preview_type_text", "Send text input to a visible enabled control.", {
        "target": TARGET, "text": {"type": "string", "minLength": 1, "maxLength": 32768},
    }, ("target", "text")),
    tool("preview_key", "Send a key; modifiers may include shift, control, alt, meta or shortcut.", {
        "target": TARGET, "key": {"type": "string", "minLength": 1},
        "modifiers": {"type": "array", "items": {"type": "string"}},
    }, ("target", "key")),
    tool("preview_set_data", "Stage a scalar data/state value exposed by inspect, without recompilation.", {
        "target": TARGET, "property": {"type": "string", "minLength": 1},
        "value": {"type": ["string", "number", "boolean"]},
    }, ("target", "property", "value")),
    tool("preview_reset_data", "Restore the original values changed through preview_set_data."),
]
TOOLS.extend(editor_tools(tool))


class PreviewMcpServer(StdioMcpServer):
    def __init__(self, client):
        super().__init__(
            server_name="fluentqt-preview",
            server_version="1.0.0",
            tools=TOOLS,
            instructions="Inspect first. Node IDs expire when a preview restarts or a scene reloads.",
        )
        self.client = client

    def dispatch_tool(self, name, arguments):
        parameters = dict(arguments)
        method = name.removeprefix("preview_")
        if method in ("click", "type_text", "key"):
            parameters["action"] = method
            method = "action"
        try:
            result = self.client.request(method, parameters)
            if name == "preview_screenshot":
                return {"content": [{"type": "image", "mimeType": result["mime_type"],
                                     "data": result["data"]}]}
            if name == "preview_editor_compare":
                content = [{"type": "text", "text": json.dumps(result, ensure_ascii=False)}]
                for caption, key in (("Before", "before_image"), ("After", "after_image")):
                    with Path(result[key]).open("rb") as stream:
                        png = stream.read(20 * 1024 * 1024 + 1)
                    if len(png) > 20 * 1024 * 1024:
                        raise ValueError("Comparison image exceeds 20 MiB.")
                    content.extend([{"type": "text", "text": caption},
                                    {"type": "image", "mimeType": "image/png",
                                     "data": base64.b64encode(png).decode("ascii")}])
                return {"content": content}
            return json_tool_result(result)
        except (OSError, ValueError, RuntimeError) as error:
            return {"isError": True, "content": [{"type": "text", "text": str(error)}]}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--session-dir", type=Path, required=True)
    args = parser.parse_args(argv)
    PreviewMcpServer(PreviewClient(args.session_dir)).serve(sys.stdin, sys.stdout)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
