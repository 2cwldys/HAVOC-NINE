"""A small page on 127.0.0.1: ask, read the answer, and say yes to a change. It can write config files, so it answers only its own
page: the Host must be this machine's name and port, and every order needs the token that only the served page holds. ASCII only.
"""
from __future__ import annotations

import json
import secrets
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from core import configs
from core.agent import Agent
from core.service import Service

PAGE = """<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>HAVOC 9 cvar helper</title>
<style nonce="NONCE">
body{background:#14121a;color:#e8e4f0;font:15px system-ui,sans-serif;max-width:820px;margin:0 auto;padding:16px}
input{width:100%;box-sizing:border-box;padding:10px;background:#221f2b;color:inherit;border:1px solid #6a5a99;border-radius:6px}
button{margin:8px 8px 0 0;padding:8px 14px;background:#6a4bb8;color:#fff;border:0;border-radius:6px;cursor:pointer}
pre{white-space:pre-wrap;word-wrap:break-word;background:#1c1a24;padding:12px;border-radius:6px}
</style></head><body>
<h1>HAVOC 9 cvar helper</h1>
<p>Ask about a setting ("how do I turn off fall damage"), or type: set h9_realfall 0. Nothing is written without your yes.</p>
<form id="f"><input id="q" autocomplete="off" maxlength="600" autofocus><button>Ask</button>
<button type="button" id="u">Undo my last change</button></form>
<div id="ask" hidden><button id="yes">Yes, write it</button><button id="no">No</button></div>
<pre id="out"></pre>
<script nonce="NONCE">
var plan = null, $ = function (i) { return document.getElementById(i); };
function show(t) { $("out").textContent = t; }
function send(path, body) {
  return fetch(path, {method: "POST", headers: {"Content-Type": "application/json", "X-Cvar-Token": "TOKEN"}, body: JSON.stringify(body)})
    .then(function (r) { return r.json(); })
    .then(function (d) { plan = d.plan_id || null; $("ask").hidden = !plan; show(d.text); })
    .catch(function () { show("The helper did not answer. Is it still running?"); });
}
$("f").addEventListener("submit", function (e) { e.preventDefault(); show("..."); send("/api/ask", {question: $("q").value}); });
$("u").addEventListener("click", function () { send("/api/undo", {}); });
$("yes").addEventListener("click", function () { send("/api/apply", {plan_id: plan, answer: "yes"}); });
$("no").addEventListener("click", function () { plan = null; $("ask").hidden = true; show("Nothing was written."); });
</script></body></html>
"""


def make_server(port: int, service: Service, agent: Agent = None) -> ThreadingHTTPServer:
    agent = agent or Agent(service)
    token = secrets.token_urlsafe(24)
    lock = threading.Lock()

    class Handler(BaseHTTPRequestHandler):
        server_version = "cvar_agent"
        sys_version = ""

        def log_message(self, fmt, *args):      # what people ask is not written to the log
            pass

        def _own_host(self) -> bool:
            port_now = self.server.server_address[1]
            return self.headers.get("Host", "") in ("127.0.0.1:%d" % port_now, "localhost:%d" % port_now)

        def _send(self, code: int, body: bytes, kind: str, extra=()):
            self.send_response(code)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("Cache-Control", "no-store")
            for k, v in extra:
                self.send_header(k, v)
            self.end_headers()
            self.wfile.write(body)

        def _json(self, code: int, value: dict):
            self._send(code, json.dumps(value).encode("ascii"), "application/json")

        def do_GET(self):
            if not self._own_host():
                return self._json(403, {"text": "not this host"})
            if self.path == "/health":
                return self._json(200, {"ok": True, "app": "cvar_agent"})
            if self.path != "/":
                return self._json(404, {"text": "no such page"})
            nonce = secrets.token_urlsafe(12)
            page = PAGE.replace("NONCE", nonce).replace("TOKEN", token)
            csp = "default-src 'none'; script-src 'nonce-%s'; style-src 'nonce-%s'; connect-src 'self'; base-uri 'none'; " \
                  "form-action 'none'; frame-ancestors 'none'" % (nonce, nonce)
            self._send(200, page.encode("ascii"), "text/html; charset=utf-8", [("Content-Security-Policy", csp)])

        def do_POST(self):
            # the body is read first: a refusal sent while it is unread can be lost with a reset connection
            try:
                size = int(self.headers.get("Content-Length", "0"))
            except ValueError:
                return self._json(400, {"text": "not understood"})
            if not 0 <= size <= 8192:
                self.close_connection = True
                return self._json(413, {"text": "too long"})
            raw = self.rfile.read(size)
            origin = self.headers.get("Origin")
            if not self._own_host() or (origin and origin != "http://" + self.headers.get("Host", "")) \
                    or not secrets.compare_digest(self.headers.get("X-Cvar-Token", "").encode("utf-8", "replace"), token.encode()):
                return self._json(403, {"text": "refused: reload the helper's own page"})
            try:
                body = json.loads(raw.decode("utf-8", "replace") or "{}")
                if not isinstance(body, dict):
                    raise ValueError("not an object")
            except ValueError:
                return self._json(400, {"text": "not understood"})
            with lock:
                try:
                    return self._json(200, self._order(body))
                except configs.Refused as e:
                    return self._json(200, {"text": "Not done: " + e.why})
                except (OSError, ValueError):
                    return self._json(200, {"text": "Something went wrong while reading or writing the files."})

        def _order(self, body: dict) -> dict:
            if self.path == "/api/ask":
                reply = agent.ask(str(body.get("question", ""))[:600])
                if reply.plan:
                    return {"text": (reply.text + "\n\n" if reply.text else "") + reply.plan.text(), "plan_id": reply.plan.id}
                return {"text": reply.text}
            if self.path == "/api/undo":
                plan = service.plan_undo()
                return {"text": plan.text(), "plan_id": plan.id}
            if self.path == "/api/apply":
                if body.get("answer") != "yes":
                    return {"text": "Nothing was written."}
                return {"text": service.apply(str(body.get("plan_id", "")))}
            return {"text": "no such order"}

    class Server(ThreadingHTTPServer):
        daemon_threads = True
        allow_reuse_address = False              # on Windows a reused address would let a second program share the port

    server = Server(("127.0.0.1", port), Handler)
    server.token = token
    return server


def run(port: int, game=None, docs=None) -> None:
    service = Service(game, docs)
    service.refresh()
    with make_server(port, service) as server:
        print("page on http://127.0.0.1:%d/" % server.server_address[1], flush=True)
        server.serve_forever()
