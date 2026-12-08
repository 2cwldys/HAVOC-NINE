"""The small language of a story's conditions ("when") and effects ("do"): one short sentence each, as a person writes it.

Conditions (each may begin with "not"; all of a list must hold):
    quest Q can start | running | done | failed | at STEP | ready     ready: its running step can be done here and now
    item ITEM [>= N]      carried and not equipped        credits >= N        level >= N        skill SKILL >= N
    class C               job "J"         team "T"        faction "F"         map M (may end in *)   mode roleplay|adventure|survival
    note N                a note the story made about the character

Effects (all of an answer's together, or none):
    quest Q start | advance | finish | fail
    take credits N | take item ITEM [N]
    give credits N | give item ITEM [N] | give xp SKILL|best N
    note N | forget note N
    open store S          a chest of the story's; last, and the conversation ends with it
    run event E           an event of the NPC's script (an "include" of the NPC's has it)
ASCII only."""
from __future__ import annotations

import shlex


class Wrong(ValueError):
    pass


def _split(text: str) -> list:
    if not isinstance(text, str):
        raise Wrong("this is a sentence, not %r" % (text,))
    try:
        return shlex.split(text, posix=True)
    except ValueError:
        raise Wrong("a quotation mark is missing in: %s" % text)


def _number(word: str, text: str, least: int = 1) -> int:
    if not word.isdigit() or int(word) < least or int(word) > 1000000:
        raise Wrong("a number from %d to 1000000 is needed in: %s" % (least, text))
    return int(word)


def condition(text: str) -> dict:
    """-> {"is": kind, "name": ..., "count": n, "not": bool, ...}. Kinds: canstart, state (with "state"), step (with "step"), ready,
    item, credits, level, skill, class, job, team, faction, map, mode, note"""
    w = _split(text)
    out = {"not": False, "text": text}
    if w and w[0] == "not":
        out["not"], w = True, w[1:]
    if not w:
        raise Wrong("an empty condition")
    k, r = w[0], w[1:]
    if k == "quest" and len(r) >= 2:
        out["name"] = r[0]
        rest = " ".join(r[1:])
        states = {"running": "active", "done": "done", "failed": "failed"}
        if rest == "can start":
            out["is"] = "canstart"
        elif rest == "ready":
            out["is"] = "ready"
        elif rest in states:
            out["is"], out["state"] = "state", states[rest]
        elif r[1] == "at" and len(r) == 3:
            out["is"], out["step"] = "step", r[2]
        else:
            raise Wrong("a quest is: can start, running, done, failed, ready or at STEP, not: %s" % rest)
        return out
    if k in ("credits", "level") and len(r) == 2 and r[0] == ">=":
        return dict(out, **{"is": k, "name": "", "count": _number(r[1], text)})
    if k == "skill" and len(r) == 3 and r[1] == ">=":
        return dict(out, **{"is": k, "name": r[0], "count": _number(r[2], text)})
    if k == "item" and (len(r) == 1 or (len(r) == 3 and r[1] == ">=")):
        return dict(out, **{"is": k, "name": r[0], "count": _number(r[2], text) if len(r) == 3 else 1})
    if k in ("class", "job", "team", "faction", "map", "mode", "note") and len(r) == 1:
        return dict(out, **{"is": k, "name": r[0]})
    raise Wrong("not a condition: %s" % text)


def effect(text: str) -> dict:
    """-> {"do": kind, "name": ..., "count": n}. Kinds: quest (with "quest": start...), take credits, take item, give credits, give item,
    give xp, note, forget, store, event"""
    w = _split(text)
    out = {"text": text, "name": "", "count": 1}
    if not w:
        raise Wrong("an empty effect")
    if w[0] == "quest" and len(w) == 3 and w[2] in ("start", "advance", "finish", "fail"):
        return dict(out, do="quest", name=w[1], quest=w[2])
    if w[0] in ("take", "give") and len(w) == 3 and w[1] == "credits":
        return dict(out, do=w[0] + " credits", count=_number(w[2], text))
    if w[0] in ("take", "give") and len(w) in (3, 4) and w[1] == "item":
        return dict(out, do=w[0] + " item", name=w[2], count=_number(w[3], text) if len(w) == 4 else 1)
    if w[0] == "give" and len(w) == 4 and w[1] == "xp":
        return dict(out, do="give xp", name=w[2], count=_number(w[3], text))
    if w[0] == "note" and len(w) == 2:
        return dict(out, do="note", name=w[1])
    if w[:2] == ["forget", "note"] and len(w) == 3:
        return dict(out, do="forget", name=w[2])
    if w[:2] == ["open", "store"] and len(w) == 3:
        return dict(out, do="store", name=w[2])
    if w[:2] == ["run", "event"] and len(w) == 3:
        return dict(out, do="event", name=w[2])
    raise Wrong("not an effect: %s" % text)


def reward(text: str) -> dict:
    """credits N | item ITEM [N] | xp SKILL|best N"""
    e = effect("give " + text)
    if not e["do"].startswith("give "):
        raise Wrong("not a reward: %s" % text)
    return dict(e, text=text)


def stock(text: str) -> tuple:
    """A store's entry: ITEM [N] or credits N -> (item, n); credits as the item "credits" """
    w = _split(text)
    if len(w) not in (1, 2):
        raise Wrong("not a store's item: %s" % text)
    return w[0], _number(w[1], text) if len(w) == 2 else 1
