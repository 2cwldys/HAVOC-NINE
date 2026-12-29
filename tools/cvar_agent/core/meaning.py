"""Search by meaning: a small local embedding model turns each setting's description, and a question, into a list of numbers; close in
meaning is close in direction. It writes no words of its own, so it can make nothing up. Its order is mixed with the word search's.
The model server is reached on 127.0.0.1 only. ASCII only.
"""
from __future__ import annotations

import array
import hashlib
import http.client
import json
import math
from operator import mul

from core.paths import home, read_json, write_atomic

BATCH = 32              # descriptions sent at once
LATE = 64               # so many new or changed descriptions are read during a question; more wait for the next start
POOL = 40               # places of each order that are mixed
ALONE = 0.62            # what the words find nothing for must be at least this close in meaning, or nothing is found
FAILED = (OSError, ValueError, KeyError, IndexError, TypeError, http.client.HTTPException)


class Embedder:
    """The local llama.cpp server started by this tool."""

    def __init__(self, port: int, key: str):
        self.port, self.key = port, key

    def _request(self, method: str, path: str, body=None, timeout: float = 120.0):
        conn = http.client.HTTPConnection("127.0.0.1", self.port, timeout=timeout)   # no proxy, this machine only
        try:
            headers = {"Authorization": "Bearer " + self.key, "Content-Type": "application/json"}
            conn.request(method, path, None if body is None else json.dumps(body), headers)
            resp = conn.getresponse()
            data = resp.read(8 << 20)
            if resp.status != 200:
                raise OSError("the model server answered %d" % resp.status)
            return json.loads(data.decode("utf-8", "replace"))
        finally:
            conn.close()

    def available(self) -> bool:
        try:
            self._request("GET", "/health", timeout=2.0)
            return True
        except (OSError, ValueError, http.client.HTTPException):
            return False

    def embed(self, texts: list) -> list:
        """One vector of length 1 for each text."""
        got = sorted(self._request("POST", "/v1/embeddings", {"input": texts})["data"], key=lambda d: d["index"])
        if len(got) != len(texts):
            raise ValueError("the model server gave %d vectors for %d texts" % (len(got), len(texts)))
        out = []
        for d in got:
            v = d["embedding"]
            size = math.sqrt(sum(map(mul, v, v))) or 1.0
            out.append(array.array("f", [x / size for x in v]))
        return out


def running_embedder():
    """The model server this tool started, if it answers; else None."""
    state = read_json(home() / "data" / "server.json", {})
    rec = state.get("model") if isinstance(state, dict) else None
    if not rec:
        return None
    model = Embedder(int(rec["port"]), str(rec.get("key", "")))
    return model if model.available() else None


def described(e) -> str:
    return "search_document: %s: %s" % (e.name.replace("_", " "), " ".join(e.summary.split())[:240])


def key_of(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()[:24]


class Meaning:
    def __init__(self, index, model: str, embedder_of=running_embedder):
        """model: the model file's SHA256; vectors of another model are not used."""
        self.index, self.model, self.embedder_of = index, model, embedder_of
        self.vectors: dict = {}                     # key of a description -> its vector
        self.stamp = None

    # ------------------------------------------------------------- kept on disk: a JSON line, then the numbers
    def path(self):
        return home() / "models" / "meaning.bin"

    def load(self) -> None:
        try:
            st = self.path().stat()
            if (st.st_mtime_ns, st.st_size) == self.stamp:
                return
            head, data = self.path().read_bytes().split(b"\n", 1)
            head = json.loads(head)
            keys, dim = head["keys"], int(head["dim"])
            if head["model"] != self.model or dim < 1 or len(data) != 4 * dim * len(keys):
                return
            numbers = array.array("f")
            numbers.frombytes(data)
            self.vectors = {k: numbers[i * dim:(i + 1) * dim] for i, k in enumerate(keys)}
            self.stamp = (st.st_mtime_ns, st.st_size)
        except FAILED:                              # none yet, or damaged: made again by start
            return

    def save(self, keys) -> None:
        rows = [(k, self.vectors[k]) for k in keys if k in self.vectors]
        if not rows:
            return
        self.path().parent.mkdir(parents=True, exist_ok=True)
        head = {"model": self.model, "dim": len(rows[0][1]), "keys": [k for k, _ in rows]}
        write_atomic(self.path(), json.dumps(head).encode("ascii") + b"\n" + b"".join(v.tobytes() for _, v in rows))

    # ------------------------------------------------------------- the settings
    def documents(self) -> list:
        """[(key, text, entry)] of all that has a description; what the game sets by itself is left to the word search."""
        out = []
        for e in self.index.entries.values():
            if e.summary and not e.internal:
                text = described(e)
                out.append((key_of(text), text, e))
        return out

    def _read(self, embedder, missing: list, say=None) -> None:
        shown = 0
        for i in range(0, len(missing), BATCH):
            part = missing[i:i + BATCH]
            for (key, _), v in zip(part, embedder.embed([t for _, t in part])):
                self.vectors[key] = v
            done = (i + len(part)) * 10 // len(missing)
            if say and done > shown:
                shown = done
                say("  reading the settings  %d%%" % (done * 10))

    def prepare(self, say=print) -> bool:
        """Reads every description that is new or changed. Called by start: the first time takes a minute or two."""
        embedder = self.embedder_of()
        if embedder is None:
            return False
        self.load()
        docs = self.documents()
        missing = [(k, t) for k, t in {k: t for k, t, _ in docs}.items() if k not in self.vectors]
        many = len(missing) > LATE
        if many:
            say("settings: the model reads the new and changed descriptions (%d); this can take a few minutes" % len(missing))
        try:
            self._read(embedder, missing, say if many else None)
        except FAILED:
            say("The model server could not read the settings; see data/logs/model.log")
            return False
        if missing or not self.path().is_file():
            self.save({k: None for k, _, _ in docs})
        return True

    def near(self, question: str, limit: int = POOL, kind: str = ""):
        """[(closeness, entry)], best first; None when there is no model running or nothing was read yet."""
        embedder = self.embedder_of()
        if embedder is None:
            return None
        try:
            self.load()
            docs = [d for d in self.documents() if not kind or d[2].kind == kind]
            missing = [(k, t) for k, t, _ in docs if k not in self.vectors]
            if self.vectors and 0 < len(missing) <= LATE:
                self._read(embedder, missing)
            if not self.vectors:
                return None
            q = embedder.embed(["search_query: " + " ".join(question.split())[:600]])[0]
        except FAILED:
            return None                             # the word search's own answer stands
        scored = [(sum(map(mul, q, self.vectors[k])), e) for k, _, e in docs if k in self.vectors]
        scored.sort(key=lambda t: (-t[0], t[1].name))
        return scored[:limit]


def mix(words: list, near: list, limit: int) -> list:
    """The word search's hits [(score, coverage, entry)] and the nearest in meaning, in one order. A name typed exactly stays first."""
    exact = [t for t in words if t[0] >= 100.0]
    words = [t for t in words if t[0] < 100.0]
    if not words and not exact and (not near or near[0][0] < ALONE):
        return []
    points: dict = {}
    for weight, entries in ((1.0, [t[2] for t in words]), (0.8, [e for _, e in near])):
        for i, e in enumerate(entries):
            points[e.name] = (points.get(e.name, (0.0, e))[0] + weight / (10 + i), e)
    taken = {t[2].name for t in exact}
    rest = sorted((v for n, v in points.items() if n not in taken), key=lambda t: (-t[0], t[1].name))
    return (exact + [(p, 1.0, e) for p, e in rest])[:limit]
