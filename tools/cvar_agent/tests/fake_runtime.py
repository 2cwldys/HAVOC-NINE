"""A stand-in for llama-server, for the tests only: takes the same options, answers /health and /v1/chat/completions from a script.

It is not a model: it shows that the program around the model does its part. What it does depends on words in the question:
"ragdoll" asks for get_cvar first and then answers; "invent" names a cvar that does not exist; "please change" proposes a change;
a long message about a roof becomes "fall damage"; anything else answers with the first cvar it was shown. ASCII only.
"""
from __future__ import annotations

import json
import os
import re
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


def call(tool: str, **args) -> dict:
    return {"role": "assistant", "content": "", "tool_calls": [
        {"id": "c1", "type": "function", "function": {"name": tool, "arguments": json.dumps(args)}}]}


def say(text: str) -> dict:
    return {"role": "assistant", "content": text}


def reply(body: dict) -> dict:
    messages = body["messages"]
    if "search phrases" in messages[0]["content"]:                 # a long message to be put in short phrases
        said = messages[-1]["content"].lower()
        return say("1. fall damage\n- realistic falling\n" if "roof" in said else "NONE")
    user = next(m["content"] for m in messages if m["role"] == "user")
    question = user.rsplit("QUESTION: ", 1)[-1].lower()
    results = [m["content"] for m in messages if m["role"] == "tool"]
    if "invent" in question:
        return say("Set h9_no_such_thing to 0.")
    if "please change" in question:
        if not results:
            return call("propose_change", name="h9_realfall", value="0")
        return say("I proposed h9_realfall 0.")
    if "ragdoll" in question:
        if not results:
            return call("get_cvar", name="cl_h9_ragdoll")
        return say("Set cl_h9_ragdoll 0 in your game.")
    found = re.search(r"^([A-Za-z_][A-Za-z0-9_]*) \[cvar", user, re.M)
    return say("Use %s." % found.group(1) if found else "I found nothing.")


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass

    def send(self, code: int, value: dict):
        data = json.dumps(value).encode("ascii")
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        self.send(200 if self.path == "/health" else 404, {"status": "ok"})

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        if self.headers.get("Authorization") != "Bearer " + os.environ.get("LLAMA_API_KEY", ""):
            return self.send(401, {"error": "no key"})
        self.send(200, {"choices": [{"message": reply(body)}]})


def main(argv: list) -> None:
    host = argv[argv.index("--host") + 1]
    port = int(argv[argv.index("--port") + 1])
    print("stand-in on %s:%d %s" % (host, port, " ".join(argv)), flush=True)
    ThreadingHTTPServer((host, port), Handler).serve_forever()


if __name__ == "__main__":
    main(sys.argv[1:])
