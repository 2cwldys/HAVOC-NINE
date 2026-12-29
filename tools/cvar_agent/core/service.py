"""The answers the tools give, as short plain text: the same words for the MCP server, the terminal chat and the page. ASCII only."""
from __future__ import annotations

from core import configs, meaning
from core.index import Index, is_secret
from core.paths import find_sources
from core.runtime import MODEL
from core.search import Searcher

MAX_PASSAGE = 80


def short(text: str, limit: int) -> str:
    text = " ".join(text.split())
    return text if len(text) <= limit else text[:limit].rsplit(" ", 1)[0] + " ..."


def plain_ascii(text: str) -> str:
    return text.encode("ascii", "replace").decode("ascii")


class Service:
    def __init__(self, game=None, docs=None, embedder_of=meaning.running_embedder):
        self.game, self.docs = game, docs
        self.index = Index(find_sources(game, docs))
        self.searcher = Searcher(self.index)
        self.meaning = meaning.Meaning(self.index, MODEL["sha256"], embedder_of)
        self.by_meaning = False                     # whether the last search used the model
        self.plans: dict = {}

    def refresh(self) -> None:
        self.index.refresh()

    def source_of(self, e) -> str:
        refs = e.refs[:1] if e.refs else [(lb, ln, "") for lb, ln, _ in e.sets[:1]]
        return ", ".join("%s:%d" % (lb, ln) for lb, ln, _ in refs)

    def brief(self, e) -> str:
        default = ""
        if e.kind == "cvar" and e.default is not None:
            default = " (default \"%s\")" % ("(hidden)" if is_secret(e.name) else e.default)
        head = "%s [%s%s]%s" % (e.name, e.kind, ", " + e.scope if e.scope else "", default)
        return "%s\n    %s\n    source: %s" % (head, short(e.summary or "(no description)", 260), self.source_of(e))

    def search_hits(self, question: str, limit: int = 6, kind: str = "") -> list:
        """By words, and by meaning too when the model runs."""
        self.refresh()
        near = self.meaning.near(question, kind=kind)
        self.by_meaning = near is not None
        if near is None:
            return self.searcher.search(question, limit, kind)
        return meaning.mix(self.searcher.search(question, meaning.POOL, kind), near, limit)

    def search_text(self, question: str, limit: int = 6, kind: str = "") -> str:
        hits = self.search_hits(question, max(1, min(int(limit), 15)), kind)
        passages = self.searcher.passages(question, 2)
        if not hits and not passages:
            return "Nothing found for that in the cvar lists, command lists, configs or documents." + self.missing_note()
        out = [self.brief(e) for _, _, e in hits]
        if not hits:
            out.append("No cvar or command matches. The documents may still say something:")
        if passages:
            out.append("Passages (read_doc file line shows more):")
            out += ["  %s:%d  %s" % (label, line, short(text, 200)) for _, label, line, text in passages]
        return "\n".join(out) + self.missing_note()

    def missing_note(self) -> str:
        return "".join("\n(missing: %s)" % m for m in self.index.missing)

    def find(self, name: str):
        self.refresh()
        name = (name or "").strip().strip('"')
        e = self.index.entries.get(name) or self.index.entries.get(name.lower())
        return e or next((x for k, x in self.index.entries.items() if k.lower() == name.lower()), None)

    def unknown(self, name: str) -> str:
        self.searcher.search("x")
        near = self.searcher.nearest_names(name)
        return "No cvar or command called %s is in any document or config here." % name[:64] + \
            (" Names that look like it: " + ", ".join(near) if near else "") + self.missing_note()

    def get_text(self, name: str) -> str:
        e = self.find(name)
        if e is None:
            return self.unknown(name or "")
        secret = is_secret(e.name)
        out = ["%s (%s)" % (e.name, e.kind)]
        if e.kind == "cvar":
            out.append("default: %s" % ("not given" if e.default is None else "(hidden)" if secret else '"%s"' % e.default))
            out.append("who may set it: " + e.who())
        out.append("belongs to: %s" % (e.owner or "not stated"))
        out.append("what it does: " + (e.summary or "(no description)"))
        out.append("named at: " + (", ".join("%s:%d" % (lb, ln) for lb, ln, _ in e.refs[:6]) or "(configs only)"))
        for label, line, text in e.details[:3]:
            out.append("from %s:%d: %s" % (label, line, short(text, 700)))
        if e.sets:
            out.append("set in: " + "; ".join("%s:%d = %s" % (lb[len("game:"):], ln, "(hidden)" if secret else '"%s"' % v)
                                                for lb, ln, v in e.sets[:8]))
        return "\n".join(out)

    def current_text(self, name: str) -> str:
        e = self.find(name)
        if e is None:
            return self.unknown(name or "")
        if e.kind != "cvar":
            return "%s is a command, not a cvar: it has no value." % e.name
        game = self.index.sources.game
        if game is None:
            return "No game folder is chosen, so no config can be read. Give --game <folder that holds ts>."
        rows = configs.current_values(self.index, e.name)
        out = ["%s in the configs of %s (%s):" % (e.name, game, self.index.sources.game_from)]
        out += ["  ts/%s:%d = \"%s\"   [%s]" % (rel, line, value, what) for rel, line, value, what in rows]
        if not rows:
            out.append("  set in no config; the game uses its default%s" %
                       ("" if e.default is None or is_secret(e.name) else ' "%s"' % e.default))
        out.append("A running game may hold another value: type the name alone in its console to see it.")
        return "\n".join(out)

    def read_text(self, file: str, line: int = 1, count: int = 30) -> str:
        """A passage of a document or config that is in the index; no other file can be read."""
        self.refresh()
        label = (file or "").replace("\\", "/")
        path = self.index.files.get(label) or self.index.files.get("docs/" + label) or self.index.files.get("game:" + label)
        if path is None:
            return "No such document here: %s. Documents are named as in search results, e.g. CVARS.md, docs/COMMANDS.txt, " \
                   "game:ts/server.cfg." % label[:120]
        lines = path.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n").split("\n")
        line = max(1, min(int(line), len(lines)))
        count = max(1, min(int(count), MAX_PASSAGE))
        out, size = [], 0
        for n in range(line, min(line + count, len(lines) + 1)):
            text = lines[n - 1]
            parts = text.split()
            if label.startswith("game:") and len(parts) >= 2:
                key = parts[1] if parts[0].lower() in ("setinfo", "set", "seta") else parts[0]
                if is_secret(key.strip('"')) or key.strip('"').lower() == "password":
                    text = "%s (hidden)" % key
            out.append("%5d  %s" % (n, text[:400]))
            size += len(out[-1])
            if size > 6000:
                out.append("  ... (cut: ask again from line %d)" % (n + 1))
                break
        return "%s\n%s" % (label, "\n".join(out))

    # ---------------------------------------------------------------- changes: always shown first, written only on a yes
    def plan_set(self, name: str, value: str, file: str = "", map_name: str = ""):
        plan = configs.plan_set(self.index, name, value, file, map_name)
        self._keep(plan)
        return plan

    def plan_undo(self):
        self.refresh()
        plan = configs.plan_undo(self.index)
        self._keep(plan)
        return plan

    def _keep(self, plan) -> None:
        self.plans[plan.id] = plan
        while len(self.plans) > 20:
            del self.plans[next(iter(self.plans))]

    def apply(self, plan_id: str) -> str:
        plan = self.plans.pop(plan_id, None)
        if plan is None:
            raise configs.Refused("there is no such preview (each can be applied once): make the change again")
        done = configs.apply(plan)
        self.refresh()
        return done

    def status_text(self) -> str:
        self.refresh()
        s = self.index.sources
        cvars = sum(1 for e in self.index.entries.values() if e.kind == "cvar")
        out = ["game folder: %s (%s)" % (s.game or "none", s.game_from), "documents folder: %s" % (s.docs or "none"),
               "index: %d cvars, %d commands, %d document passages, %d files; built again by itself when one changes"
               % (cvars, len(self.index.entries) - cvars, len(self.index.passages), len(self.index.files))]
        out += ["missing: " + m for m in self.index.missing]
        return "\n".join(out)
