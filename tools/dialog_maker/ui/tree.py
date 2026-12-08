"""The story as the rows of the tree at the left, and the places the check's rows lead to. A part is named by a path:
    ()  ("npc", N)  ("npc", N, "spot", k)  ("npc", N, "start")  ("npc", N, "start", k)  ("npc", N, "line", L)  ("npc", N, "line", L, k)
    ("quest", Q)  ("quest", Q, "step", k)  ("place", P)  ("place", P, "spot", k)  ("store", S)  ("store", S, "item", k)
k counts from 0. ASCII only."""
from __future__ import annotations

import re

from dm import words as W


def maps(d: dict) -> str:
    n = len({a["map"] for a in d.get("at", [])})
    return "%s map%s" % (n or "no", "" if n == 1 else "s")


def time(seconds: int) -> str:
    for n, unit in ((86400, "d"), (3600, "h"), (60, "min")):
        if seconds % n == 0:
            return "%d %s" % (seconds // n, unit)
    return "%d s" % seconds


def stock(t: str, names) -> str:
    try:
        item, n = W.stock(t)
    except ValueError:
        return t
    if item == "credits":
        return "%d credits" % n
    word = names.item_name(item).lower()
    return "%d %s%s" % (n, word, "s" if n > 1 and not word.endswith("s") else "")


def first_folds(s: dict) -> set:
    """What is unfolded when a story is opened: its first NPC, how it begins, its first two lines, and its first quest."""
    out = set()
    for n, v in list(s["npcs"].items())[:1]:
        out |= {("npc", n), ("npc", n, "start")} | {("npc", n, "line", li) for li in list(v.get("lines", {}))[:2]}
    return out | {("quest", q) for q in list(s["quests"])[:1]}


class Row:
    def __init__(self, path, deep, words, side, folds=False, quiet=False):
        self.path, self.deep, self.words, self.side, self.folds, self.quiet = path, deep, words, side, folds, quiet


def rows(s: dict, names, is_open) -> list:
    """is_open(path) -> whether what is under it is shown"""
    out = []

    def put(path, deep, words, side="", folds=False, quiet=False):
        out.append(Row(path, deep, words, side, folds, quiet))
        return folds and is_open(path)

    for i, n in s["npcs"].items():
        p, start, lines = ("npc", i), n.get("start", []), n.get("lines", {})
        if not put(p, 0, n["name"] or i, "%s, %s" % ("thing" if n.get("thing") else "npc", maps(n)), bool(start or lines or n.get("at"))):
            continue
        if (start or lines) and put(p + ("start",), 1, "begins with", "", bool(start), True):
            for k, e in enumerate(start):
                put(p + ("start", k), 2, e["line"], "when " + "; ".join(e["when"]) if e.get("when") else "otherwise", quiet=True)
        for li, line in lines.items():
            if put(p + ("line", li), 1, '"%s"' % line["say"], li, bool(line.get("answers"))):
                for k, a in enumerate(line["answers"]):
                    to = a.get("to", "")
                    put(p + ("line", li, k), 2, "%d. %s" % (k + 1, a["say"]), "ends" if to == "end" else "> " + (to or "?"))
        if not lines:
            for k, a in enumerate(n.get("at", [])):
                put(p + ("spot", k), 1, a["map"], "%g %g %g" % (a["x"], a["y"], a["z"]))
    for i, q in s["quests"].items():
        r = q.get("repeat", "once")
        if put(("quest", i), 0, "Quest: " + (q["title"] or i), r if isinstance(r, str) else "again after " + time(r), bool(q.get("steps"))):
            for k, st in enumerate(q["steps"]):
                put(("quest", i, "step", k), 1, st["text"] or st["id"], st["kind"])
    for i, v in s["places"].items():
        if put(("place", i), 0, "Place: " + (v["name"] or i), maps(v), bool(v.get("at"))):
            for k, a in enumerate(v["at"]):
                put(("place", i, "spot", k), 1, a["map"], "%g %g %g" % (a["x"], a["y"], a["z"]))
    for i, v in s["stores"].items():
        items = v.get("items", [])
        if put(("store", i), 0, "Store: " + i, "empty" if not items else stock(items[0], names) if len(items) == 1 else "%d sorts" % len(items), bool(items)):
            for k, t in enumerate(items):
                put(("store", i, "item", k), 1, stock(t, names), "")
    return out


def about(where: str, s: dict, text: str = "") -> tuple:
    """The part a problem of check.py is about; text: what it says, which names the key that is missing."""
    w = [x.strip() for x in where.split(",")]
    kind, _, i = w[0].partition(" ")
    number = lambda text: int(re.search(r"(\d+)\Z", text).group(1)) - 1 if re.search(r"\d\Z", text) else None
    if kind == "npc" and i in s["npcs"]:
        p = ("npc", i, "start") if text.endswith("(start)") else ("npc", i)
        for x in w[1:]:
            if x.startswith("line "):
                p = ("npc", i, "line", x[5:])
            elif x.startswith("answer ") and len(p) == 4 and number(x) is not None:
                p += (number(x),)
            elif x.startswith("start"):
                p = ("npc", i, "start") + ((number(x),) if number(x) is not None else ())
        return p
    if kind == "quest" and i in s["quests"]:
        ids = [st["id"] for st in s["quests"][i].get("steps", [])]
        step = next((x[5:] for x in w[1:] if x.startswith("step ")), None)
        return ("quest", i, "step", ids.index(step)) if step in ids else ("quest", i)
    if kind in ("place", "store") and i in s[kind + "s"]:
        return (kind, i)
    if kind == "note":
        asks = lambda d: any(re.match(r"(not )?note %s\Z" % re.escape(i), t) for t in d.get("when", []))
        for n, v in s["npcs"].items():
            for k, e in enumerate(v.get("start", [])):
                if asks(e):
                    return ("npc", n, "start", k)
            for li, line in v.get("lines", {}).items():
                for k, a in enumerate(line.get("answers", [])):
                    if asks(a):
                        return ("npc", n, "line", li, k)
    return ()


def called(where: str, s: dict) -> str:
    """A problem's place with the NPC's name in place of its id."""
    m = re.match(r"npc (\w+)", where)
    return s["npcs"][m.group(1)]["name"] + where[m.end():] if m and m.group(1) in s["npcs"] and s["npcs"][m.group(1)]["name"] else where


def there(path: tuple, s: dict) -> bool:
    """Whether the story has the part."""
    if not path:
        return True
    v = s[{"npc": "npcs", "quest": "quests", "place": "places", "store": "stores"}[path[0]]].get(path[1])
    if v is None or len(path) == 2:
        return v is not None
    if path[2] == "line":
        line = v.get("lines", {}).get(path[3])
        return line is not None and (len(path) == 4 or path[4] < len(line.get("answers", [])))
    part = v.get({"spot": "at", "start": "start", "step": "steps", "item": "items"}[path[2]], [])
    return len(path) == 3 or path[3] < len(part)
