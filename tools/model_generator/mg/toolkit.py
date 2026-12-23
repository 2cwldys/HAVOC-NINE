"""The Blender toolkit (rust-blender-mcp) driven from here: h9modelgen as a client of its server, on this PC only.

    find()                       the server's program: H9BLENDERMCP, else the user's programs folder
                                 (%LOCALAPPDATA%\\rust-blender-mcp\\bin), else beside this tool in model/toolkit, else on PATH
    with Session(blend) as s:    starts the server (stdio) and one Blender of its own, in the background, with that file open
        s.run(code)              fixed scripts of this tool only (mg/bl/touch.py), as one undo step -> what the script answered
        s.look(...)              a picture (PNG bytes)
    the end of the block         closes that Blender and the server, whatever happened; no other Blender is ever seen or touched:
                                 every call names the one started here

The server is started with its guarded script policy, without the user's add-ons, without keys for any online library. ASCII only.
"""
from __future__ import annotations

import base64
import json
import os
import queue
import shutil
import subprocess
import threading

from mg import paths

NAME = "rust-blender-mcp" + (".exe" if os.name == "nt" else "")
START = 120.0          # seconds a Blender may take to start
CALL = 120.0           # seconds a call may take


def find() -> str | None:
    root = os.environ.get("LOCALAPPDATA") or os.path.join(os.path.expanduser("~"), ".local", "share")
    for c in (os.environ.get("H9BLENDERMCP"), os.path.join(root, "rust-blender-mcp", "bin", NAME),
              str(paths.MODEL / "toolkit" / NAME), shutil.which("rust-blender-mcp")):
        if c and os.path.isfile(c):
            return c
    return None


def status() -> str:
    return find() or "not found (rust-blender-mcp, the repository's submodule; without it the same mends run in a plain background Blender)"


class Session:
    """One server and one Blender of its own (see above)."""

    def __init__(self, blend: str | None = None, blender: str | None = None, log=lambda m: None):
        self.blend, self.blender, self.log = os.path.abspath(blend) if blend else None, blender, log
        self.p = self.pid = None
        self.n = 0
        self.q: queue.Queue = queue.Queue()

    def __enter__(self):
        exe = find()
        if exe is None:
            raise RuntimeError("the Blender toolkit is " + status())
        cmd = [exe, "--exec", "guarded", "--factory-startup"] + (["--blender", self.blender] if self.blender else [])
        env = {k: v for k, v in os.environ.items() if not k.startswith(("BMCP_", "ANTHROPIC"))}
        flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) if os.name == "nt" else 0
        self.p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=env, creationflags=flags)
        threading.Thread(target=self._read, daemon=True).start()
        try:
            self._ask("initialize", {"protocolVersion": "2025-03-26", "capabilities": {}, "clientInfo": {"name": "h9modelgen", "version": "1"}}, START)
            self._send({"jsonrpc": "2.0", "method": "notifications/initialized"})
            t, _, s = self.call("session", dict({"action": "launch", "headless": True, "factory_startup": True}, **({"file": self.blend} if self.blend else {})), START)
            self.pid = _pid(s, t)
            if self.pid is None:
                raise RuntimeError("the toolkit did not say which Blender it started: %s" % t[:200])
        except BaseException:
            self.close()
            raise
        return self

    def __exit__(self, *_):
        self.close()

    def close(self):
        if self.p is None:
            return
        try:
            if self.pid is not None:
                self.call("session", {"action": "close", "pid": self.pid}, 20.0)
        except Exception:  # noqa: BLE001  (the server ends its own Blender when it ends)
            pass
        try:
            self.p.stdin.close()
            self.p.wait(15)
        except Exception:  # noqa: BLE001
            self.p.kill()
        self.p = None

    # ---- the protocol: JSON, one message a line
    def _read(self):
        for line in self.p.stdout:
            try:
                self.q.put(json.loads(line))
            except ValueError:
                pass
        self.q.put(None)

    def _send(self, m):
        self.p.stdin.write((json.dumps(m) + "\n").encode("utf-8"))
        self.p.stdin.flush()

    def _ask(self, method, params, wait):
        self.n += 1
        mine = self.n
        self._send({"jsonrpc": "2.0", "id": mine, "method": method, "params": params})
        while True:
            try:
                m = self.q.get(timeout=wait)
            except queue.Empty:
                raise RuntimeError("the Blender toolkit did not answer %s in %d s" % (method, wait))
            if m is None:
                raise RuntimeError("the Blender toolkit ended")
            if m.get("id") == mine and ("result" in m or "error" in m):
                if "error" in m:
                    raise RuntimeError("the Blender toolkit: %s" % m["error"].get("message"))
                return m["result"]

    def call(self, tool: str, args: dict, wait: float = CALL):
        """(text, [PNG or JPEG bytes], the structured result) of one tool call; an error is raised with its own words."""
        if self.pid is not None and tool != "session":
            args = dict(args, instance=self.pid)
        r = self._ask("tools/call", {"name": tool, "arguments": args}, wait)
        text = "\n".join(c.get("text", "") for c in r.get("content", []) if c.get("type") == "text")
        pics = [base64.b64decode(c["data"]) for c in r.get("content", []) if c.get("type") == "image"]
        if r.get("isError"):
            raise RuntimeError("the Blender toolkit, %s: %s" % (tool, text[:600]))
        return text, pics, r.get("structuredContent")

    def run(self, code: str, label: str = "h9modelgen"):
        """A fixed script of this tool, one undo step; what it answers after the line H9TOUCH, as JSON."""
        t, _, s = self.call("exec", {"code": code, "label": label, "max_output": 4000000})
        whole = t + "\n" + (json.dumps(s) if s else "")
        at = t.find("H9TOUCH ")
        if at < 0:
            raise RuntimeError("the script did not answer: %s" % whole[:400])
        return json.JSONDecoder().raw_decode(t[at + 8:])[0]

    def look(self, **args) -> bytes:
        _, pics, _ = self.call("look", args)
        if not pics:
            raise RuntimeError("the Blender toolkit gave no picture")
        return pics[0]

    def save(self, path: str | None = None):
        a = {"action": "save"} if path is None else {"action": "save_as", "path": os.path.abspath(path), "atomic": True}
        self.call("file", a)


def _pid(s, t):
    import re
    if isinstance(s, dict):
        for k in ("pid", "active", "instance"):
            if isinstance(s.get(k), int):
                return s[k]
            if isinstance(s.get(k), dict) and isinstance(s[k].get("pid"), int):
                return s[k]["pid"]
    m = re.search(r"pid\D{0,3}(\d+)", t or "", re.I)
    return int(m.group(1)) if m else None
