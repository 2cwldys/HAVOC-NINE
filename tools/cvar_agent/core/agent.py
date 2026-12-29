"""Answering a question: a typed order (set NAME VALUE, undo, a name alone) is done by the program, anything else is searched for, by its
words and, when the local model runs, by its meaning. The answer is what the documents say, with file and line. ASCII only.
"""
from __future__ import annotations

import re

from core import configs
from core.service import Service, short

SET_RE = re.compile(r"^\s*(?:please\s+)?(?:set|change)\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?:\s+to\s+|\s*=\s*|\s+)(.*?)\s*$", re.I)
BARE_RE = re.compile(r'^\s*([A-Za-z_][A-Za-z0-9_]*_[A-Za-z0-9_]*)\s+("[^"]*"|\S+)\s*$')   # as typed in the console: NAME VALUE


class Reply:
    def __init__(self, text: str, plan=None):
        self.text, self.plan = text, plan


class Agent:
    def __init__(self, service: Service):
        self.service = service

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
        text = self.plain_answer(hits, passages)
        if (hits or passages) and not s.by_meaning:
            text += "\n(found by its words only: the local model is not running)"
        return Reply(text)
