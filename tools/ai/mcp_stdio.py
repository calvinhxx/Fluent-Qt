#!/usr/bin/env python3
"""Shared JSON-RPC 2.0 MCP stdio protocol base for FluentQt tooling."""

from __future__ import annotations

import json
import math
import sys
from typing import Any, Iterable, TextIO


VERSIONS = ("2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05")
MAX_MESSAGE_BYTES = 1024 * 1024
READ_ONLY_ANNOTATIONS: dict[str, bool] = {
    "readOnlyHint": True,
    "destructiveHint": False,
    "idempotentHint": True,
    "openWorldHint": False,
}


class ProtocolError(Exception):
    """JSON-RPC / MCP validation or dispatch error."""

    def __init__(self, code: int, message: str) -> None:
        super().__init__(message)
        self.code = code


def make_tool(
    name: str,
    description: str,
    properties: dict[str, Any] | None = None,
    required: Iterable[str] = (),
    annotations: dict[str, Any] | None = None,
) -> dict[str, Any]:
    """Construct an MCP tool definition dict with strict additionalProperties=False."""
    definition: dict[str, Any] = {
        "name": name,
        "description": description,
        "inputSchema": {
            "type": "object",
            "properties": properties or {},
            "required": list(required),
            "additionalProperties": False,
        },
    }
    if annotations is not None:
        definition["annotations"] = dict(annotations)
    return definition


def _validate_scalar_union(key: str, value: Any, allowed_types: list[str]) -> None:
    if value is None:
        if "null" in allowed_types:
            return
        raise ProtocolError(-32602, f"Expected non-null scalar value: {key}")
    if isinstance(value, bool):
        if "boolean" in allowed_types:
            return
        raise ProtocolError(-32602, f"Unexpected boolean value for {key}")
    if isinstance(value, int):
        if "integer" in allowed_types or "number" in allowed_types:
            return
        raise ProtocolError(-32602, f"Unexpected integer value for {key}")
    if isinstance(value, float):
        if not math.isfinite(value):
            raise ProtocolError(-32602, f"Data value must be finite: {key}")
        if "number" in allowed_types:
            return
        raise ProtocolError(-32602, f"Unexpected number value for {key}")
    if isinstance(value, str):
        if "string" in allowed_types:
            return
        raise ProtocolError(-32602, f"Unexpected string value for {key}")
    raise ProtocolError(-32602, f"Expected a scalar value for {key}")


def _validate_value(key: str, value: Any, prop_schema: dict[str, Any]) -> None:
    kind = prop_schema.get("type")
    if isinstance(kind, list):
        _validate_scalar_union(key, value, kind)
        return
    if kind == "string":
        min_length = prop_schema.get("minLength", 0)
        max_length = prop_schema.get("maxLength", 32768)
        if not isinstance(value, str) or len(value) < min_length or len(value) > max_length:
            raise ProtocolError(-32602, f"Expected a bounded string: {key}")
        enum_values = prop_schema.get("enum")
        if enum_values is not None and value not in enum_values:
            raise ProtocolError(-32602, f"Unsupported enum value for {key}: {value!r}")
        return
    if kind == "boolean":
        if not isinstance(value, bool):
            raise ProtocolError(-32602, f"Expected a boolean value: {key}")
        return
    if kind == "integer":
        if not isinstance(value, int) or isinstance(value, bool):
            raise ProtocolError(-32602, f"Expected an integer value: {key}")
        minimum = prop_schema.get("minimum")
        maximum = prop_schema.get("maximum")
        if (minimum is not None and value < minimum) or (maximum is not None and value > maximum):
            raise ProtocolError(-32602, f"Integer out of range for {key}: {value}")
        return
    if kind == "number":
        if not isinstance(value, (int, float)) or isinstance(value, bool) or not math.isfinite(value):
            raise ProtocolError(-32602, f"Expected a finite number value: {key}")
        minimum = prop_schema.get("minimum")
        maximum = prop_schema.get("maximum")
        if (minimum is not None and value < minimum) or (maximum is not None and value > maximum):
            raise ProtocolError(-32602, f"Number out of range for {key}: {value}")
        return
    if kind == "array":
        if not isinstance(value, list):
            raise ProtocolError(-32602, f"Expected an array: {key}")
        min_items = prop_schema.get("minItems")
        max_items = prop_schema.get("maxItems")
        if (min_items is not None and len(value) < min_items) or (max_items is not None and len(value) > max_items):
            raise ProtocolError(-32602, f"Array length out of range for {key}")
        item_schema = prop_schema.get("items")
        if isinstance(item_schema, dict):
            for idx, item in enumerate(value):
                _validate_value(f"{key}[{idx}]", item, item_schema)
        return
    if kind == "object":
        if not isinstance(value, dict):
            raise ProtocolError(-32602, f"Expected an object: {key}")
        min_props = prop_schema.get("minProperties")
        max_props = prop_schema.get("maxProperties")
        if (min_props is not None and len(value) < min_props) or (max_props is not None and len(value) > max_props):
            raise ProtocolError(-32602, f"Object property count out of range for {key}")
        additional = prop_schema.get("additionalProperties")
        for sub_key, sub_val in value.items():
            if not isinstance(sub_key, str) or not sub_key:
                raise ProtocolError(-32602, f"Expected non-empty string keys in {key}")
            if isinstance(additional, dict):
                _validate_value(f"{key}.{sub_key}", sub_val, additional)
        return
    raise ProtocolError(-32602, f"Unsupported schema type for {key}: {kind!r}")


def validate_arguments(schema: dict[str, Any], arguments: Any) -> None:
    """Validate MCP tool call arguments against a JSON Schema subset."""
    if not isinstance(arguments, dict):
        raise ProtocolError(-32602, "Tool arguments must be an object.")
    properties = schema.get("properties", {})
    required = schema.get("required", ())
    if set(arguments) - set(properties) or set(required) - set(arguments):
        raise ProtocolError(-32602, "Missing or unsupported tool arguments.")
    for key, value in arguments.items():
        _validate_value(key, value, properties[key])


def json_tool_result(payload: Any, *, is_error: bool = False) -> dict[str, Any]:
    """Wrap a JSON-serializable payload as MCP text content (finite values only)."""
    result: dict[str, Any] = {
        "content": [
            {
                "type": "text",
                "text": json.dumps(payload, ensure_ascii=False, allow_nan=False),
            }
        ]
    }
    if is_error:
        result["isError"] = True
    return result


class StdioMcpServer:
    """Line-delimited JSON-RPC 2.0 MCP server over stdio."""

    def __init__(
        self,
        *,
        server_name: str,
        server_version: str,
        tools: list[dict[str, Any]],
        instructions: str = "",
    ) -> None:
        self.server_name = server_name
        self.server_version = server_version
        self.tools = tools
        self.instructions = instructions
        self.initialized = False
        self.negotiated = False

    def tool_definition(self, name: Any) -> dict[str, Any]:
        definition = next((item for item in self.tools if item["name"] == name), None)
        if definition is None:
            raise ProtocolError(-32602, "Unknown tool: " + str(name))
        return definition

    def dispatch_tool(self, name: str, arguments: dict[str, Any]) -> dict[str, Any]:
        raise NotImplementedError

    def call_tool(self, name: Any, arguments: Any) -> dict[str, Any]:
        definition = self.tool_definition(name)
        validate_arguments(definition["inputSchema"], arguments)
        return self.dispatch_tool(definition["name"], dict(arguments))

    def handle(self, request: Any) -> dict[str, Any] | None:
        if not isinstance(request, dict) or request.get("jsonrpc") != "2.0" or not isinstance(request.get("method"), str):
            return {"jsonrpc": "2.0", "id": None, "error": {"code": -32600, "message": "Invalid request."}}
        identity = request.get("id")
        if "id" in request and type(identity) not in (int, str):
            return {"jsonrpc": "2.0", "id": None, "error": {"code": -32600, "message": "Invalid request id."}}
        method = request["method"]
        if "id" not in request:
            if method == "notifications/initialized" and self.negotiated:
                self.initialized = True
            return None
        try:
            parameters = request.get("params", {})
            if not isinstance(parameters, dict):
                raise ProtocolError(-32602, "Parameters must be an object.")
            if method == "initialize":
                version = parameters.get("protocolVersion")
                self.negotiated = True
                result: dict[str, Any] = {
                    "protocolVersion": version if version in VERSIONS else VERSIONS[0],
                    "capabilities": {"tools": {"listChanged": False}},
                    "serverInfo": {"name": self.server_name, "version": self.server_version},
                }
                if self.instructions:
                    result["instructions"] = self.instructions
            elif method == "ping":
                result = {}
            elif not self.initialized:
                raise ProtocolError(-32002, "Initialize the MCP session first.")
            elif method == "tools/list":
                result = {"tools": self.tools}
            elif method == "tools/call":
                result = self.call_tool(parameters.get("name"), parameters.get("arguments", {}))
            else:
                raise ProtocolError(-32601, "Method not found.")
            return {"jsonrpc": "2.0", "id": identity, "result": result}
        except ProtocolError as error:
            return {
                "jsonrpc": "2.0",
                "id": identity,
                "error": {"code": error.code, "message": str(error)},
            }

    def serve_stdio(self) -> None:
        """Use the MCP wire encoding even when the host redirects pipes in a legacy code page."""
        sys.stdin.reconfigure(encoding="utf-8")
        sys.stdout.reconfigure(encoding="utf-8", newline="\n")
        self.serve(sys.stdin, sys.stdout)

    def serve(self, incoming: Iterable[str], outgoing: TextIO) -> None:
        for line in incoming:
            try:
                if len(line.encode("utf-8")) > MAX_MESSAGE_BYTES:
                    raise ValueError("Message is too large")
                reply = self.handle(json.loads(line))
            except (ValueError, TypeError):
                reply = {
                    "jsonrpc": "2.0",
                    "id": None,
                    "error": {"code": -32700, "message": "Invalid JSON message."},
                }
            if reply is not None:
                outgoing.write(json.dumps(reply, ensure_ascii=False, allow_nan=False) + "\n")
                outgoing.flush()
