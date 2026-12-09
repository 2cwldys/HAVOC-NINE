"""The Model Context Protocol, as much of it as a server of tools needs, by hand: JSON-RPC 2.0 messages, one a line, read from stdin and
answered on stdout (the "stdio transport"). Nothing here knows about stories: serve() is handed the tools and calls them. The same shape as
SMAK's cli/mcp/protocol.mjs. ASCII only.

Answered: initialize, ping, tools/list and tools/call; the notifications a client sends (notifications/initialized and others) are taken
and not answered. A tool that raises is not a fault of the protocol: its message goes back as an ordinary result marked isError, so that
the model that called it reads what went wrong. Nothing but protocol messages is ever written to stdout: a tool's own prints go to stderr.
"""
from __future__ import annotations

import base64
import contextlib
import json
import sys
import traceback

PROTOCOL_VERSIONS = ["2025-06-18", "2025-03-26", "2024-11-05"]

PARSE, INVALID_REQUEST, METHOD_NOT_FOUND, INVALID_PARAMS = -32700, -32600, -32601, -32602


def text(words) -> dict:
    """A piece of a tool's result: words."""
    return {"type": "text", "text": str(words)}


def image(png: bytes) -> dict:
    """A piece of a tool's result: a picture, from the bytes of a PNG file."""
    return {"type": "image", "data": base64.b64encode(png).decode("ascii"), "mimeType": "image/png"}


class Tool:
    def __init__(self, name: str, description: str, schema: dict, call):
        self.name, self.description, self.schema, self.call = name, description, schema, call


def serve(tools: list, server_info: dict, instructions: str = "", stdin=None, stdout=None, log=None) -> None:
    """Serves `tools` until stdin ends. Each tool's call(args) returns a list of pieces (text(), image()) or a string."""
    stdin = stdin or sys.stdin.buffer
    stdout = stdout or sys.stdout.buffer
    log = log or (lambda line: sys.stderr.write(line + "\n"))
    by_name = {t.name: t for t in tools}

    def send(message: dict):
        stdout.write((json.dumps({"jsonrpc": "2.0", **message}, ensure_ascii=True) + "\n").encode("ascii"))
        stdout.flush()

    def send_error(mid, code, message):
        send({"id": mid, "error": {"code": code, "message": message}})

    def call_tool(params: dict) -> dict:
        name = (params or {}).get("name")
        tool = by_name.get(name)
        if tool is None:
            raise ValueError("no tool %s" % name)
        try:
            with contextlib.redirect_stdout(sys.stderr):
                made = tool.call((params or {}).get("arguments") or {})
            if isinstance(made, str):
                made = [text(made)]
            return {"content": made}
        except Exception as e:  # noqa: BLE001  the model that called it reads what went wrong
            log("tool %s: %s" % (name, e if isinstance(e, ValueError) else traceback.format_exc()))
            return {"content": [text(str(e) or e.__class__.__name__)], "isError": True}

    def request(mid, method, params):
        if method == "initialize":
            ver = (params or {}).get("protocolVersion")
            res = {"protocolVersion": ver if ver in PROTOCOL_VERSIONS else PROTOCOL_VERSIONS[0], "capabilities": {"tools": {}},
                   "serverInfo": server_info}
            if instructions:
                res["instructions"] = instructions
            return send({"id": mid, "result": res})
        if method == "ping":
            return send({"id": mid, "result": {}})
        if method == "tools/list":
            return send({"id": mid, "result": {"tools": [{"name": t.name, "description": t.description, "inputSchema": t.schema} for t in tools]}})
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
        if not isinstance(msg.get("method"), str):
            continue                      # an answer to something this server never asks
        if msg.get("id") is None:
            continue                      # a notification
        try:
            request(msg["id"], msg["method"], msg.get("params"))
        except Exception as e:  # noqa: BLE001
            log("mcp: %s: %s" % (msg.get("method"), traceback.format_exc()))
            send_error(msg["id"], INVALID_PARAMS, str(e))
