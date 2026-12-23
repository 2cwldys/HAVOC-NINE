"""The Model Context Protocol, as much of it as a server of tools needs, by hand: JSON-RPC 2.0 messages, one a line, read from stdin and
answered on stdout (the "stdio transport"). Nothing here knows about models: serve() is handed the tools and calls them. The same shape as
SMAK's cli/mcp/protocol.mjs. ASCII only.

Answered: initialize, ping, tools/list and tools/call; the notifications a client sends (notifications/initialized and others) are taken
and not answered. A tool marked long runs beside the reading: while it runs a client may ping, call a short tool, read how far it is
(notifications/progress, when the call carried a progressToken) and take it back (notifications/cancelled); a second long one is refused until
the first has ended. A tool that raises is not a fault of the protocol: its message goes back as an ordinary result marked isError, so that
the model that called it reads what went wrong. Nothing but protocol messages is ever written to stdout: a tool's own prints go to stderr.
"""
from __future__ import annotations

import base64
import contextlib
import json
import sys
import threading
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
    """call(args) -> pieces or a string. long: call(args, job) instead, run beside the reading (see Job)."""

    def __init__(self, name: str, description: str, schema: dict, call, long: bool = False):
        self.name, self.description, self.schema, self.call, self.long = name, description, schema, call, long


class Job:
    """A long call: say(words) tells the client how far it is; cancelled is set when the client took the call back."""

    def __init__(self, tell):
        self._tell, self.cancelled, self.n = tell, threading.Event(), 0

    def say(self, words):
        self.n += 1
        self._tell(self.n, str(words))


def serve(tools: list, server_info: dict, instructions: str = "", stdin=None, stdout=None, log=None) -> None:
    """Serves `tools` until stdin ends. Each tool's call(args) returns a list of pieces (text(), image()) or a string."""
    stdin = stdin or sys.stdin.buffer
    stdout = stdout or sys.stdout.buffer
    log = log or (lambda line: sys.stderr.write(line + "\n"))
    by_name = {t.name: t for t in tools}
    lock = threading.Lock()
    running: dict = {}                    # the id of the long call that runs: (its Job, its thread)
    ended: list = []                      # the thread of the last long call: done, maybe still sending its answer

    def send(message: dict):
        with lock:
            stdout.write((json.dumps({"jsonrpc": "2.0", **message}, ensure_ascii=True) + "\n").encode("ascii"))
            stdout.flush()

    def send_error(mid, code, message):
        send({"id": mid, "error": {"code": code, "message": message}})

    def call_long(mid, params: dict):
        token = ((params or {}).get("_meta") or {}).get("progressToken")

        def tell(n, words):
            if token is not None and not job.cancelled.is_set():
                send({"method": "notifications/progress", "params": {"progressToken": token, "progress": n, "message": words[:500]}})
        job = Job(tell)

        def work():
            try:
                res = call_tool(params, job)
                ended[:] = [threading.current_thread()]
                running.pop(mid, None)                # before the answer: a client that asks again at once is not told that this one still runs
                if not job.cancelled.is_set():        # (the protocol: a call taken back is not answered)
                    send({"id": mid, "result": res})
            finally:
                running.pop(mid, None)
        t = threading.Thread(target=work, daemon=True)
        running[mid] = (job, t)
        t.start()

    def call_tool(params: dict, job=None) -> dict:
        name = (params or {}).get("name")
        tool = by_name.get(name)
        if tool is None:
            raise ValueError("no tool %s" % name)
        try:
            with contextlib.redirect_stdout(sys.stderr):
                args = (params or {}).get("arguments") or {}
                made = tool.call(args, job) if tool.long else tool.call(args)
            if isinstance(made, str):
                made = [text(made)]
            return {"content": made}
        except BaseException as e:  # noqa: BLE001  the model that called it reads what went wrong
            if not isinstance(e, Exception) and not (job is not None and job.cancelled.is_set()):
                raise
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
            tool = by_name.get((params or {}).get("name"))
            if tool is not None and tool.long:
                if running:
                    return send({"id": mid, "result": {"content": [text("another long job is running: wait for its answer, or cancel it")], "isError": True}})
                return call_long(mid, params)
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
        if msg.get("id") is None:         # a notification
            if msg["method"] == "notifications/cancelled":
                got = running.get((msg.get("params") or {}).get("requestId"))
                if got:
                    got[0].cancelled.set()
            continue
        try:
            request(msg["id"], msg["method"], msg.get("params"))
        except Exception as e:  # noqa: BLE001
            log("mcp: %s: %s" % (msg.get("method"), traceback.format_exc()))
            send_error(msg["id"], INVALID_PARAMS, str(e))
    for t in [t for _, t in list(running.values())] + list(ended):
        t.join()                          # the client sends no more: what runs is ended and answered first
