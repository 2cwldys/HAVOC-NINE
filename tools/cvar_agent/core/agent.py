"""Answering a question. A strict flow, because very small models call tools badly: the program searches first, and the model only
words an answer from what was found (it may look further with a few read-only tools, or propose a change the user is then asked about).
The answer is checked: a cvar name that no document holds throws the model's answer away. Without a model the search result is the
answer. The model is reached on 127.0.0.1 only. ASCII only.
"""
from __future__ import annotations

import http.client
import json
import re

from core import configs
from core.paths import home, read_json
from core.search import is_long
from core.service import Service, short

SYSTEM = (
    "You answer questions about the cvars and console commands of the game HAVOC 9. Use only what is under FOUND and what your tools "
    "return. Name the cvar exactly as written there, say what value answers the question, and give its source (file:line). If nothing "
    "there answers the question, say that you found nothing. Never make up a cvar, a command or a value. Call propose_change only when "
    "the user asks to change something. Answer in at most five short sentences.")

REPHRASE = (
    "You turn a player's message about the game HAVOC 9 into search phrases for its list of settings. Read the whole message and decide what "
    "the player wants changed or explained; leave the story around it out. Write one to three phrases, one on each line, of two to four plain "
    "English words each, the most likely first. No sentences, no numbering, no names of cvars. If the message is not about a video game or "
    "its settings, write NONE.\n"
    "Example message: my friends keep dying when they jump off roofs and it annoys us, can that stop\n"
    "Example answer:\nfall damage\nrealistic falling")

TOOL_SPECS = [
    ("search_cvars", "Search the cvars and commands again with other words.", {"question": "string"}),
    ("get_cvar", "The full entry of one cvar.", {"name": "string"}),
    ("read_doc", "Read lines of a document named in a result.", {"file": "string", "line": "integer"}),
    ("propose_change", "Show the user a change of a cvar; the user decides.", {"name": "string", "value": "string"}),
]
SET_RE = re.compile(r"^\s*(?:please\s+)?(?:set|change)\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?:\s+to\s+|\s*=\s*|\s+)(.*?)\s*$", re.I)
BARE_RE = re.compile(r'^\s*([A-Za-z_][A-Za-z0-9_]*_[A-Za-z0-9_]*)\s+("[^"]*"|\S+)\s*$')   # as typed in the console: NAME VALUE
NAME_IN_TEXT = re.compile(r"(?<![A-Za-z0-9_])_?[A-Za-z][A-Za-z0-9]*(?:_[A-Za-z0-9]+)+(?![A-Za-z0-9_])")


def tool_specs() -> list:
    return [{"type": "function", "function": {"name": name, "description": what, "parameters": {
        "type": "object", "properties": {k: {"type": v} for k, v in args.items()}, "required": list(args)}}}
        for name, what, args in TOOL_SPECS]


class Model:
    """The local llama.cpp server started by this tool."""

    def __init__(self, port: int, key: str):
        self.port, self.key = port, key

    def _request(self, method: str, path: str, body=None, timeout: float = 300.0):
        conn = http.client.HTTPConnection("127.0.0.1", self.port, timeout=timeout)   # no proxy, this machine only
        try:
            headers = {"Authorization": "Bearer " + self.key, "Content-Type": "application/json"}
            conn.request(method, path, None if body is None else json.dumps(body), headers)
            resp = conn.getresponse()
            data = resp.read(4 << 20)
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

    def chat(self, messages: list, tools: list) -> dict:
        body = {"messages": messages, "temperature": 0.1, "max_tokens": 400}
        if tools:
            body["tools"] = tools
        got = self._request("POST", "/v1/chat/completions", body)
        return got["choices"][0]["message"]


def running_model():
    """The model server this tool started, if it answers; else None."""
    rec = (read_json(home() / "data" / "server.json", {}) or {}).get("model")
    if not rec:
        return None
    model = Model(int(rec["port"]), str(rec.get("key", "")))
    return model if model.available() else None


class Reply:
    def __init__(self, text: str, plan=None, used_model: bool = False):
        self.text, self.plan, self.used_model = text, plan, used_model


class Agent:
    def __init__(self, service: Service, model_of=running_model):
        self.service, self.model_of = service, model_of

    # ------------------------------------------------------------- the parts that need no model
    def direct(self, q: str):
        """A typed order (set NAME VALUE, undo, a name alone): done by the program itself, or None."""
        s = self.service
        if q.strip().lower() == "undo":
            return Reply("", s.plan_undo())
        m = SET_RE.match(q) or BARE_RE.match(q)
        if m and not q.rstrip().endswith("?"):
            e = s.find(m.group(1))
            if e is not None and e.kind == "cvar":
                value = m.group(2)
                if len(value) >= 2 and value[0] == value[-1] == '"':
                    value = value[1:-1]
                # "change tsm_rounds so matches are shorter" is a question, not an order with a value
                if not (" " in value and re.match(r"^-?\d+(\.\d+)?$", e.default or "")):
                    return Reply("", s.plan_set(e.name, value))
            if SET_RE.match(q) and "_" in m.group(1):
                return Reply(s.unknown(m.group(1)))
        words = q.strip().rstrip("?").split()
        if len(words) == 1 and "_" in words[0]:
            e = s.find(words[0])
            if e is None:
                return Reply(s.unknown(words[0]))
            return Reply(s.get_text(e.name) + ("\n" + s.current_text(e.name) if e.kind == "cvar" else ""))
        return None

    def plain_answer(self, hits: list, passages: list) -> str:
        s = self.service
        if not hits and not passages:
            return "I found nothing about that in the cvar lists, command lists, configs or documents." + s.missing_note()
        out = []
        if hits:
            out.append("Closest entries (best first):")
            out += [s.brief(e) for _, _, e in hits[:4]]
            top = hits[0][2]
            if top.kind == "cvar":
                out.append("")
                out.append(s.current_text(top.name))
        else:
            out.append("No cvar or command matches. These passages may help:")
        if passages:
            out += ["  %s:%d  %s" % (label, line, short(text, 200)) for _, label, line, text in passages]
        return "\n".join(out)

    # ------------------------------------------------------------- with the model
    def context(self, hits: list, passages: list) -> str:
        s, out = self.service, []
        for i, (_, _, e) in enumerate(hits[:5]):
            out.append(s.brief(e))
            if i < 3 and e.details:
                label, line, text = e.details[0]
                out.append("    more (%s:%d): %s" % (label, line, short(text, 350)))
        out += ["passage %s:%d: %s" % (label, line, short(text, 350)) for _, label, line, text in passages]
        return "\n".join(out)[:6000]

    def run_tool(self, name: str, args: dict, state: dict) -> str:
        s = self.service
        try:
            if name == "search_cvars":
                return s.search_text(str(args.get("question", "")), 5)[:3000]
            if name == "get_cvar":
                return s.get_text(str(args.get("name", "")))[:3000]
            if name == "read_doc":
                return s.read_text(str(args.get("file", "")), int(args.get("line") or 1), 25)[:3000]
            if name == "propose_change":
                state["plan"] = s.plan_set(str(args.get("name", "")), str(args.get("value", "")))
                return "The change is now shown to the user, who says yes or no. Nothing is written yet."
            return "there is no such tool"
        except (ValueError, TypeError, OSError) as e:
            return str(e)

    def invented(self, answer: str, seen: str) -> list:
        """Names in the answer that neither the index nor anything the model was shown holds."""
        known = {n.lower().lstrip("./") for n in self.service.index.entries}
        seen = seen.lower()
        return sorted({w for w in NAME_IN_TEXT.findall(answer) if w.lower() not in known and w.lower() not in seen})

    def model_answer(self, model: Model, question: str, hits: list, passages: list) -> Reply:
        s = self.service
        found = self.context(hits, passages)
        messages = [{"role": "system", "content": SYSTEM},
                    {"role": "user", "content": "FOUND:\n%s\n\nQUESTION: %s" % (found, question)}]
        state, seen, answer = {"plan": None}, found, ""
        for turn in range(4):
            msg = model.chat(messages, tool_specs() if turn < 3 else [])
            calls = msg.get("tool_calls") or []
            if not calls:
                answer = (msg.get("content") or "").strip()
                break
            messages.append({"role": "assistant", "content": msg.get("content") or "", "tool_calls": calls})
            for call in calls[:3]:
                fn = call.get("function") or {}
                try:
                    args = json.loads(fn.get("arguments") or "{}")
                except ValueError:
                    args = {}
                args = args if isinstance(args, dict) else {}
                result = self.run_tool(fn.get("name", ""), args, state)
                held = result
                for said in (str(v) for v in args.values()):     # what the model itself wrote proves nothing
                    if len(said) >= 3:
                        held = re.sub(re.escape(said), " ", held, flags=re.I)
                seen += "\n" + held
                messages.append({"role": "tool", "tool_call_id": call.get("id", ""), "content": result})
        plan = state["plan"]
        plain = self.plain_answer(hits, passages)
        if not answer:
            return Reply(plain, plan, False)
        bad = self.invented(answer, seen)
        if bad:
            return Reply("The model named something no document holds (%s), so its answer is not shown.\n%s"
                         % (", ".join(bad[:4]), plain), plan, False)
        named = []
        for w in NAME_IN_TEXT.findall(answer):
            e = s.index.entries.get(w) or s.index.entries.get(w.lower())
            if e is not None and e not in named:
                named.append(e)
        if not named and hits:
            answer += "\n\n" + plain
        elif named:
            answer += "\n\nFrom the documents:\n" + "\n".join(s.brief(e) for e in named[:4])
        return Reply(answer.encode("ascii", "replace").decode("ascii"), plan, True)

    def phrases(self, model: Model, question: str) -> list:
        """What a long message is about, in the model's words: up to three short search phrases; empty when it is about nothing here."""
        got = (model.chat([{"role": "system", "content": REPHRASE}, {"role": "user", "content": question}], []).get("content") or "")
        out = []
        for line in got.splitlines():
            line = re.sub(r"^[\s\-*\d.)]+", "", line).strip(" \"'.")
            if line.upper() == "NONE":
                break
            if line and len(line) <= 60 and len(line.split()) <= 6 and line not in out:
                out.append(line)
        return out[:3]

    def widen(self, model: Model, question: str, hits: list, passages: list) -> tuple:
        """The hits of the question itself and of the model's phrases for it, taken in turns, each entry once."""
        lists, texts = [], list(passages)
        for phrase in self.phrases(model, question):
            lists.append(self.service.search_hits(phrase, 4))
            texts += [p for p in self.service.searcher.passages(phrase, 1) if p[1:3] not in [t[1:3] for t in texts]]
        lists.append(hits)
        out, names = [], set()
        for i in range(max(len(x) for x in lists)):
            for found in lists:
                if i < len(found) and found[i][2].name not in names:
                    names.add(found[i][2].name)
                    out.append(found[i])
        return out[:6], texts[:3]

    def ask(self, question: str) -> Reply:
        s = self.service
        question = " ".join(question.split())[:600] if not SET_RE.match(question) and not BARE_RE.match(question) else question[:600]
        s.refresh()
        try:
            done = self.direct(question)
        except configs.Refused as e:
            return Reply("Not done: " + e.why)
        if done:
            return done
        hits = s.search_hits(question, 6)
        passages = s.searcher.passages(question, 2)
        long = is_long(question)
        model = self.model_of() if (hits or passages or long) else None
        if model is not None and long:
            try:
                hits, passages = self.widen(model, question, hits, passages)
            except (OSError, ValueError, KeyError, IndexError, TypeError, http.client.HTTPException):
                pass                                # the search's own answer stands
            if not hits and not passages:
                return Reply(self.plain_answer(hits, passages))
        if model is None:
            text = self.plain_answer(hits, passages)
            if hits or passages:
                text += "\n(plain search: the local model is not running)"
            return Reply(text)
        try:
            return self.model_answer(model, question, hits, passages)
        except (OSError, ValueError, KeyError, IndexError, TypeError, http.client.HTTPException):
            return Reply(self.plain_answer(hits, passages) + "\n(the local model could not answer; see data/logs/model.log)")
