"""A stand-in for llama-server, for the tests only: takes the same options, answers /health and /v1/embeddings.

It is not a model: a text's numbers say which of a few ideas its words name, so that "steps from the roof" is close to "fall damage".
ASCII only.
"""
from __future__ import annotations

import json
import os
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

IDEAS = (("fall", "roof"), ("round", "match"), ("bloom", "glow"), ("speed", "fast"), ("password", "secret"))


def vector(text: str) -> list:
    text = text.lower()
    return [1.0 if any(w in text for w in idea) else 0.0 for idea in IDEAS] + [0.3]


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
        self.send(200, {"data": [{"index": i, "embedding": vector(t)} for i, t in enumerate(body["input"])]})


def main(argv: list) -> None:
    host = argv[argv.index("--host") + 1]
    port = int(argv[argv.index("--port") + 1])
    print("stand-in on %s:%d %s" % (host, port, " ".join(argv)), flush=True)
    ThreadingHTTPServer((host, port), Handler).serve_forever()


if __name__ == "__main__":
    main(sys.argv[1:])
