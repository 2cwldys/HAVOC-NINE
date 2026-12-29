"""The Model Context Protocol, as much of it as a server of tools needs: JSON-RPC 2.0 messages, one a line, read from stdin and
answered on stdout (the "stdio transport"). A shorter copy of tools/bmp_generator/core/mcp_protocol.py (GPLv3, this project's own),
without its long-running calls and pictures, kept here so that this folder works on its own. ASCII only.

Answered: initialize, ping, tools/list and tools/call; notifications are taken and not answered. A tool that raises is not a fault of
the protocol: its message goes back as an ordinary result marked isError.
"""
from __future__ import annotations

import contextlib
import json
import sys
import traceback

PROTOCOL_VERSIONS = ["2025-06-18", "2025-03-26", "2024-11-05"]
PARSE, INVALID_REQUEST, METHOD_NOT_FOUND, INVALID_PARAMS = -32700, -32600, -32601, -32602


class Tool:
    def __init__(self, name: str, description: str, schema: dict, call):
        self.name, self.description, self.schema, self.call = name, description, schema, call


def serve(tools: list, server_info: dict, instructions: str = "", stdin=None, stdout=None) -> None:
    """Serves `tools` until stdin ends. Each tool's call(args) returns a string."""
    stdin = stdin or sys.stdin.buffer
    stdout = stdout or sys.stdout.buffer
    by_name = {t.name: t for t in tools}

    def send(message: dict):
        stdout.write((json.dumps({"jsonrpc": "2.0", **message}, ensure_ascii=True) + "\n").encode("ascii"))
        stdout.flush()

    def send_error(mid, code, message):
        send({"id": mid, "error": {"code": code, "message": message}})

    def call_tool(params: dict) -> dict:
        tool = by_name.get(params.get("name"))
        if tool is None:
            raise ValueError("no tool %s" % params.get("name"))
        args = params.get("arguments") or {}
        try:
            missing = [k for k in tool.schema.get("required", []) if k not in args]
            if missing:
                raise ValueError("missing argument: %s" % ", ".join(missing))
            with contextlib.redirect_stdout(sys.stderr):
                made = tool.call(args)
            return {"content": [{"type": "text", "text": str(made)}]}
        except Exception as e:  # noqa: BLE001  the model that called it reads what went wrong
            if not isinstance(e, ValueError):
                sys.stderr.write(traceback.format_exc())
            return {"content": [{"type": "text", "text": str(e) or e.__class__.__name__}], "isError": True}

    def request(mid, method, params):
        if method == "initialize":
            ver = params.get("protocolVersion")
            res = {"protocolVersion": ver if ver in PROTOCOL_VERSIONS else PROTOCOL_VERSIONS[0], "capabilities": {"tools": {}},
                   "serverInfo": server_info}
            if instructions:
                res["instructions"] = instructions
            return send({"id": mid, "result": res})
        if method == "ping":
            return send({"id": mid, "result": {}})
        if method == "tools/list":
            return send({"id": mid, "result": {"tools": [{"name": t.name, "description": t.description, "inputSchema": t.schema}
                                                         for t in tools]}})
        if method == "tools/call":
            try:
                return send({"id": mid, "result": call_tool(params)})
            except ValueError as e:
                return send_error(mid, INVALID_PARAMS, str(e))
        send_error(mid, METHOD_NOT_FOUND, "no method %s" % method)

    for raw in iter(stdin.readline, b""):
        line = raw.decode("utf-8", "replace").strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except ValueError as e:
            send_error(None, PARSE, "not JSON: %s" % e)
            continue
        if not isinstance(msg, dict) or msg.get("jsonrpc") != "2.0":
            send_error(msg.get("id") if isinstance(msg, dict) else None, INVALID_REQUEST, "not a JSON-RPC 2.0 message")
            continue
        if not isinstance(msg.get("method"), str) or msg.get("id") is None:
            continue                      # a notification, or an answer to something this server never asks
        try:
            params = msg.get("params")
            request(msg["id"], msg["method"], params if isinstance(params, dict) else {})
        except Exception as e:  # noqa: BLE001
            sys.stderr.write(traceback.format_exc())
            send_error(msg["id"], INVALID_PARAMS, str(e))
