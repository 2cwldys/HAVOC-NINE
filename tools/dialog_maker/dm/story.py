"""A story's source: one .json file a person can read and edit, with its keys always in the same order. The story folder holds them.

    {"story": id, "title": ..., "about": ...,
     "npcs":   {id: {"name", "model", "idle", "voice", "width", "height", "thing": true, "include": [scripts],
                     "at": [{"map", "x", "y", "z", "yaw"}],
                     "start": [{"when": [...], "line": id}],
                     "lines": {id: {"say": ..., "sound": wav file, "answers": [{"say", "when": [...], "do": [...], "to": line id or "end", "refused": line id}]}}}},
     "places": {id: {"name", "at": [{"map", "x", "y", "z", "radius"}]}},
     "stores": {id: {"wait": seconds, "items": ["ITEM N", "credits N"]}},
     "quests": {id: {"title", "repeat": "once" | "always" | seconds,
                     "steps": [{"id", "kind": "talk"|"bring"|"kill"|"reach"|"use", "npc"|"thing"|"place"|"monster", "item", "count", "text"}],
                     "reward": ["credits N", "item ITEM N", "xp SKILL|best N"]}}}

"when" and "do" are the sentences of words.py. ASCII only."""
from __future__ import annotations

import json
import os
import re

ID = re.compile(r"^[a-z0-9_]{1,32}\Z")
ORDER = {
    "": ["story", "title", "about", "npcs", "places", "stores", "quests"],
    "npc": ["name", "model", "idle", "voice", "width", "height", "thing", "include", "at", "start", "lines"],
    "line": ["say", "sound", "answers"],
    "answer": ["say", "when", "do", "to", "refused"],
    "start": ["when", "line"],
    "place": ["name", "at"],
    "store": ["wait", "items"],
    "quest": ["title", "repeat", "steps", "reward"],
    "step": ["id", "kind", "npc", "thing", "place", "monster", "item", "count", "text"],
    "spot": ["map", "x", "y", "z", "yaw", "radius"],
}


class StoryError(ValueError):
    pass


def new(story: str, title: str, about: str = "") -> dict:
    return {"story": good_id(story, "a story's name"), "title": title, "about": about, "npcs": {}, "places": {}, "stores": {}, "quests": {}}


def good_id(name, what: str) -> str:
    if not isinstance(name, str) or not ID.match(name):
        raise StoryError("%s is of small letters, digits and _ (32 at most), not %r" % (what, name))
    return name


# ---- the form: which keys there may be, and of which kind

def _need(ok, where, text):
    if not ok:
        raise StoryError("%s: %s" % (where, text))


def _keys(d, kind, where):
    _need(isinstance(d, dict), where, "this is {...}")
    odd = [k for k in d if k not in ORDER[kind]]
    _need(not odd, where, "no such key here: %s. There are: %s" % (", ".join(map(str, odd)), ", ".join(ORDER[kind])))


def _texts(d, key, where):
    v = d.get(key, [])
    _need(isinstance(v, list) and all(isinstance(t, str) for t in v), where, '"%s" is a list of sentences' % key)


def _string(d, key, where, need=False):
    _need((key not in d and not need) or isinstance(d.get(key), str), where, '"%s" is a text' % key)


def _spots(d, where, last):
    v = d.get("at", [])
    _need(isinstance(v, list), where, '"at" is a list of places')
    for s in v:
        _keys(s, "spot", where + ", at")
        _string(s, "map", where + ", at", True)
        for k in ("x", "y", "z", last):
            _need(isinstance(s.get(k, 0 if k == "yaw" else None), (int, float)) and not isinstance(s.get(k), bool), where + ", at", '"%s" is a number' % k)


def form(s: dict) -> dict:
    """Raises StoryError when the source is not built as a story is; what it says is check.py's."""
    _keys(s, "", "the story")
    good_id(s.get("story"), "a story's name")
    _string(s, "title", "the story", True)
    _string(s, "about", "the story")
    for part in ("npcs", "places", "stores", "quests"):
        _need(isinstance(s.get(part, {}), dict), part, "this is {id: {...}}")
        for i in s.get(part, {}):
            good_id(i, "a name in " + part)
    for i, n in s.get("npcs", {}).items():
        w = "npc " + i
        _keys(n, "npc", w)
        for k in ("name",):
            _string(n, k, w, True)
        for k in ("model", "idle", "voice"):
            _string(n, k, w)
        for k in ("width", "height"):
            _need(k not in n or (isinstance(n[k], int) and 1 <= n[k] <= 256), w, '"%s" is a number from 1 to 256' % k)
        _need(isinstance(n.get("thing", False), bool), w, '"thing" is true or false')
        _texts(n, "include", w)
        _spots(n, w, "yaw")
        _need(isinstance(n.get("start", []), list) and isinstance(n.get("lines", {}), dict), w, '"start" is a list, "lines" is {id: {...}}')
        for e in n.get("start", []):
            _keys(e, "start", w + ", start")
            _texts(e, "when", w + ", start")
            _string(e, "line", w + ", start", True)
        for li, line in n.get("lines", {}).items():
            good_id(li, "a line's name")
            _need(li != "end", w, 'no line is called "end"')
            lw = "%s, line %s" % (w, li)
            _keys(line, "line", lw)
            _string(line, "say", lw, True)
            _string(line, "sound", lw)
            _need(isinstance(line.get("answers", []), list), lw, '"answers" is a list')
            for a in line.get("answers", []):
                _keys(a, "answer", lw + ", answer")
                _string(a, "say", lw + ", answer", True)
                _string(a, "to", lw + ", answer")
                _string(a, "refused", lw + ", answer")
                _texts(a, "when", lw + ", answer")
                _texts(a, "do", lw + ", answer")
    for i, p in s.get("places", {}).items():
        _keys(p, "place", "place " + i)
        _string(p, "name", "place " + i, True)
        _spots(p, "place " + i, "radius")
    for i, t in s.get("stores", {}).items():
        _keys(t, "store", "store " + i)
        _texts(t, "items", "store " + i)
        _need(isinstance(t.get("wait", 86400), int) and not isinstance(t.get("wait"), bool) and t.get("wait", 86400) >= 1, "store " + i, '"wait" is seconds, 1 or more')
    for i, q in s.get("quests", {}).items():
        w = "quest " + i
        _keys(q, "quest", w)
        _string(q, "title", w, True)
        r = q.get("repeat", "once")
        _need(r in ("once", "always") or (isinstance(r, int) and not isinstance(r, bool) and r >= 1), w, '"repeat" is "once", "always" or the seconds to wait')
        _texts(q, "reward", w)
        _need(isinstance(q.get("steps", []), list), w, '"steps" is a list')
        for st in q.get("steps", []):
            sw = "%s, step %s" % (w, st.get("id") if isinstance(st, dict) else "?")
            _keys(st, "step", sw)
            good_id(st.get("id"), "a step's name")
            for k in ("kind", "text"):
                _string(st, k, sw, True)
            for k in ("npc", "thing", "place", "monster", "item"):
                _string(st, k, sw)
            _need("count" not in st or (isinstance(st["count"], int) and not isinstance(st["count"], bool)), sw, '"count" is a number')
    return s


# ---- the file

def _ordered(d: dict, kind: str) -> dict:
    return {k: d[k] for k in ORDER[kind] if k in d}


def ordered(s: dict) -> dict:
    out = _ordered(s, "")
    for part, kind in (("npcs", "npc"), ("places", "place"), ("stores", "store"), ("quests", "quest")):
        out[part] = {i: _ordered(v, kind) for i, v in s.get(part, {}).items()}
    for n in out["npcs"].values():
        if "at" in n:
            n["at"] = [_ordered(x, "spot") for x in n["at"]]
        if "start" in n:
            n["start"] = [_ordered(x, "start") for x in n["start"]]
        if "lines" in n:
            n["lines"] = {i: _ordered(x, "line") for i, x in n["lines"].items()}
            for x in n["lines"].values():
                if "answers" in x:
                    x["answers"] = [_ordered(a, "answer") for a in x["answers"]]
    for p in out["places"].values():
        if "at" in p:
            p["at"] = [_ordered(x, "spot") for x in p["at"]]
    for q in out["quests"].values():
        if "steps" in q:
            q["steps"] = [_ordered(x, "step") for x in q["steps"]]
    return out


def _write(v, deep: int) -> str:
    """JSON, with everything that fits in one row on one row."""
    flat = json.dumps(v, ensure_ascii=True)
    if not isinstance(v, (dict, list)) or not v or (deep >= 2 and len(flat) + deep * 2 <= 150 and not _has_parts(v)):
        return flat
    pad = "  " * (deep + 1)
    if isinstance(v, dict):
        rows = ["%s%s: %s" % (pad, json.dumps(k), _write(x, deep + 1)) for k, x in v.items()]
    else:
        rows = [pad + _write(x, deep + 1) for x in v]
    a, b = ("{", "}") if isinstance(v, dict) else ("[", "]")
    return "%s\n%s\n%s%s" % (a, ",\n".join(rows), "  " * deep, b)


def _has_parts(v) -> bool:
    return isinstance(v, dict) and any(k in v for k in ("lines", "answers", "steps"))


def text(s: dict) -> str:
    return _write(ordered(s), 0) + "\n"


def parse(data: str) -> dict:
    def pairs(items):
        seen = {}
        for k, v in items:
            if k in seen:
                raise StoryError('"%s" stands there twice' % k)
            seen[k] = v
        return seen
    try:
        s = json.loads(data, object_pairs_hook=pairs)
    except json.JSONDecodeError as e:
        raise StoryError("line %d: %s" % (e.lineno, e.msg))
    s = form(s)
    for part in ("npcs", "places", "stores", "quests"):
        s.setdefault(part, {})
    return s


class Folder:
    """The story folder. A story is named by its id only, never by a path."""

    def __init__(self, path: str):
        self.path = os.path.abspath(path)

    def file(self, story: str) -> str:
        return os.path.join(self.path, good_id(story, "a story's name") + ".json")

    def list(self) -> list:
        if not os.path.isdir(self.path):
            return []
        return sorted(f[:-5] for f in os.listdir(self.path) if f.endswith(".json") and ID.match(f[:-5]))

    def read(self, story: str) -> dict:
        p = self.file(story)
        if not os.path.isfile(p):
            raise StoryError("there is no story %s in %s. There are: %s" % (story, self.path, ", ".join(self.list()) or "none"))
        with open(p, "r", encoding="utf-8") as f:
            s = parse(f.read())
        if s["story"] != story:
            raise StoryError("%s.json says it is the story %s" % (story, s["story"]))
        return s

    def write(self, s: dict) -> str:
        p = self.file(form(s)["story"])
        data = text(s)
        os.makedirs(self.path, exist_ok=True)
        with open(p + ".new", "w", encoding="ascii", newline="\n") as f:
            f.write(data)
        os.replace(p + ".new", p)
        return p


# ---- changes

PARTS = {"npc": "npcs", "place": "places", "store": "stores", "quest": "quests"}


def put(s: dict, kind: str, name: str, value: dict | None) -> dict:
    """An NPC, place, store or quest set whole, or taken out (None). For an NPC that is there, what value does not name stays."""
    if kind not in PARTS:
        raise StoryError("a story has: " + ", ".join(PARTS))
    part = s.setdefault(PARTS[kind], {})
    good_id(name, "a name")
    if value is None:
        if name not in part:
            raise StoryError("there is no %s %s" % (kind, name))
        del part[name]
    elif kind == "npc" and name in part:
        part[name] = dict(part[name], **value)
    else:
        part[name] = value
    return form(s)


def put_line(s: dict, npc: str, line: str, value: dict | None) -> dict:
    if npc not in s["npcs"]:
        raise StoryError("there is no npc %s" % npc)
    lines = s["npcs"][npc].setdefault("lines", {})
    good_id(line, "a line's name")
    if value is None:
        if line not in lines:
            raise StoryError("%s has no line %s" % (npc, line))
        del lines[line]
    else:
        lines[line] = value
    return form(s)
