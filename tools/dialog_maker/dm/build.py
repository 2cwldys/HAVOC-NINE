"""A story's source -> the files a game plays: for each NPC and thing a script in Master Sword Classic's script language, and the story's
file (who stands where, the places, the quests). Both are plain text a person can read and edit. ASCII only.

Below a game's msscript folder:
    scripts/stories/<story>/<npc>.script
    stories/<story>.txt
    stories.txt                 the stories the server plays, one a line (install adds the story's line; build does not touch it)
A recorded sound of a line that lies beside the story (sound/ in the story folder) is copied too: to the game's sound folder.

A made file's first line holds a sum of the rest: a file that was changed by hand since is not written over unless that is asked for."""
from __future__ import annotations

import hashlib
import os
import re

from dm import names as N
from dm import words as W
from dm import story as S

MARK = "//dialog_maker "
DEFAULT_IDLE = "standard_idle"


class BuildError(ValueError):
    pass


class Changed(BuildError):
    """There are files a person changed: they are written over only when that is asked for (over)."""


def full(story: str, name: str) -> str:
    """A quest's or a note's name in the game: <story>.<name>; one of another story is written so in the source too."""
    return name if "." in name else "%s.%s" % (story, name)


def _item(name: str) -> str:
    """In a $talk question: no spaces, no marks."""
    return "arp:" + N.plain(name[4:]) if name.lower().startswith("arp:") else name


def _quoted(text: str) -> str:
    return '"%s"' % text if re.search(r"[^A-Za-z0-9_./:-]", text) or not text else text


def fails(story: str, text: str) -> str:
    """The script's test that is true when the condition does not hold."""
    c = W.condition(text)
    ask = lambda what, name=None: "$talk(PARAM1,%s%s)" % (what, "," + name if name else "")
    k, no = c["is"], c["not"]
    if k == "state" and c["state"] == "done":
        return "%s %s 1" % (ask("times", full(story, c["name"])), ">=" if no else "<")
    if k == "state":
        return "%s %s %s" % (ask("state", full(story, c["name"])), "equals" if no else "isnot", c["state"])
    if k == "step":
        return "%s %s %s" % (ask("step", full(story, c["name"])), "equals" if no else "isnot", c["step"])
    if k in ("credits", "level"):
        return "%s %s %d" % (ask(k), ">=" if no else "<", c["count"])
    if k in ("item", "skill"):
        return "%s %s %d" % (ask(k, _item(c["name"])), ">=" if no else "<", c["count"])
    name = full(story, c["name"]) if k in ("canstart", "ready", "note") else N.plain(c["name"]) if k in ("job", "team", "faction") else c["name"]
    return "%s %s 1" % (ask(k, name), "==" if no else "!=")


def _when(story: str, conditions: list) -> list:
    return ["\tlocal L_OK 1"] + ["\tif ( %s ) local L_OK 0" % fails(story, c) for c in conditions]


def _register(title: str, event: str) -> list:
    return ['local reg.mitem.title "%s"' % title, "local reg.mitem.type callback", "local reg.mitem.callback " + event, "menuitem.register"]


def _do(s: dict, line: str, answer: dict) -> list:
    """The body of an answer's event."""
    story, out, after, store = s["story"], [], [], None
    refused = "line_" + (answer.get("refused") or line)
    for t in answer.get("do", []):
        e = W.effect(t)
        d = e["do"]
        if d == "quest":
            out.append("\ttalk.quest PARAM1 %s %s" % (e["quest"], full(story, e["name"])))
        elif d in ("take credits", "give credits"):
            out.append("\ttalk.%s PARAM1 credits %d" % (d[:4], e["count"]))
        elif d in ("take item", "give item"):
            out.append("\ttalk.%s PARAM1 item %s %d" % (d[:4], _quoted(e["name"]), e["count"]))
        elif d == "give xp":
            out.append("\ttalk.give PARAM1 xp %s %d" % (e["name"], e["count"]))
        elif d in ("note", "forget"):
            out.append("\ttalk.note PARAM1 %s %s" % ("set" if d == "note" else "unset", full(story, e["name"])))
        elif d == "event":
            after.append("\tcallevent %s PARAM1" % e["name"])
        else:
            store = e["name"]
    if out:
        out.append("\ttalk.deal PARAM1 %s" % refused)
    if store:
        st = s["stores"][store]
        items = []
        for t in st.get("items", []):
            item, n = W.stock(t)
            items.append("gold_pouch_%d:1" % n if item == "credits" else "%s:%d" % (item, n))
        out.append("\ttalk.store PARAM1 %s %d %s %s" % (full(story, store), st.get("wait", 86400), refused, ";".join(items)))
    to = answer.get("to", "end")
    if not store:
        out.append("\ttalk.end PARAM1" if to == "end" else "\ttalk.goto PARAM1 line_" + to)
    return out + after


def npc_script(s: dict, npc: str) -> str:
    n, story = s["npcs"][npc], s["story"]
    thing = n.get("thing", False)
    o = ["//%s: %s%s" % (s["title"], n["name"], ", a thing the use key works on" if thing else ""), "//talk.* and $talk are explained in msscript/src/monsters/talk.h", "#scope server"]
    if n.get("voice"):
        o += ["{", "\tconst TALK_VOICE %s" % n["voice"], "}"]
    o += ["#include " + i for i in n.get("include", [])]
    o += ["", "{ game_spawn", "\tname |%s" % n["name"], "\thp 100", "\tinvincible 1", "\trace beloved", "\tnopush 1", "\tgold 0",
          "\twidth %d" % n.get("width", 32), "\theight %d" % n.get("height", 32 if thing else 72)]
    if n.get("model"):
        o.append("\tsetmodel " + n["model"])
        idle = n.get("idle", "" if thing else DEFAULT_IDLE)
        if idle:
            o.append("\tsetidleanim " + idle)
    o += ["\tsetvard PLAYING_DEAD 1", "\tsetvard IMMUNE_PUSH 1", "}", "", "{ game_playerused"]
    if thing:
        o.append("\ttalk.used PARAM1")
    if n.get("lines"):
        o.append("\tmenu.open PARAM1")
    o += ["}"]
    if not n.get("lines"):
        return "\n".join(o) + "\n"

    o += ["", "//The line the conversation begins with: the first one whose conditions hold", "{ game_menu_getoptions"]
    for e in n.get("start", []):
        if e.get("when"):
            o += _when(story, e["when"]) + ["\tif ( L_OK == 1 )", "\t{", "\t\ttalk.goto PARAM1 line_" + e["line"], "\t\texitevent", "\t}"]
        else:
            o.append("\ttalk.goto PARAM1 line_" + e["line"])
            break
    o.append("}")
    for li, line in n["lines"].items():
        o += ["", "{ line_" + li]
        # a long line in parts: the language reads a line of 768 characters, a word of 512
        o += ['\ttalk.say "%s"' % part for part in _parts(line["say"])]
        if line.get("sound"):
            o.append("\ttalk.sound " + line["sound"])
        for i, a in enumerate(line.get("answers", []), 1):
            reg = _register(a["say"], "answer_%s_%d" % (li, i))
            if a.get("when"):
                o += _when(story, a["when"]) + ["\tif ( L_OK == 1 )", "\t{"] + ["\t\t" + r for r in reg] + ["\t}"]
            else:
                o += ["\t" + r for r in reg]
        o.append("}")
        for i, a in enumerate(line.get("answers", []), 1):
            o += ["{ answer_%s_%d" % (li, i)] + _do(s, li, a) + ["}"]
    return "\n".join(o) + "\n"


def _parts(text: str, most: int = 240) -> list:
    out, row = [], ""
    for word in text.split(" "):
        if row and len(row) + 1 + len(word) > most:
            out.append(row)
            row = word
        else:
            row = row + " " + word if row else word
    return out + [row]


def _f(v) -> str:
    return "%g" % round(float(v), 2)


def story_file(s: dict) -> str:
    story = s["story"]
    o = ["//What each line is: msscript/src/monsters/storybook.h", 'story %s "%s"' % (story, s["title"]), ""]
    for i, n in s["npcs"].items():
        o.append('npc %s "%s"' % (i, n["name"]))
        o += ["at %s %s %s %s %s %s" % (i, p["map"], _f(p["x"]), _f(p["y"]), _f(p["z"]), _f(p.get("yaw", 0))) for p in n.get("at", [])]
        o += ["sound %s %s" % (i, f) for f in sorted({li["sound"] for li in n.get("lines", {}).values() if li.get("sound")})]
    for i, p in s["places"].items():
        o += ['place %s %s %s %s %s %s "%s"' % (i, a["map"], _f(a["x"]), _f(a["y"]), _f(a["z"]), _f(a["radius"]), p["name"]) for a in p.get("at", [])]
    for i, q in s["quests"].items():
        r = q.get("repeat", "once")
        o += ["", 'quest %s "%s"' % (i, q["title"]), "\trepeat " + (r if isinstance(r, str) else "wait %d" % r)]
        for st in q["steps"]:
            k = st["kind"]
            what = {"talk": st.get("npc"), "bring": st.get("npc"), "kill": st.get("monster"), "reach": st.get("place"), "use": st.get("thing")}[k]
            more = " %s %d" % (_quoted(st["item"]), st.get("count", 1)) if k == "bring" else " %d" % st.get("count", 1) if k == "kill" else ""
            o.append('\tstep %s %s %s%s "%s"' % (st["id"], k, what, more, st["text"]))
        for t in q.get("reward", []):
            e = W.reward(t)
            o.append("\treward " + {"give credits": "credits %d" % e["count"], "give item": "item %s %d" % (_quoted(e["name"]), e["count"]),
                                    "give xp": "xp %s %d" % (e["name"], e["count"])}[e["do"]])
    return "\n".join(o) + "\n"


def _marked(story: str, body: str) -> str:
    return "%s%s %s: made from %s.json. Changed by hand it plays too; the maker then asks before it writes over it\n%s" % (
        MARK, story, hashlib.sha1(body.encode("ascii")).hexdigest()[:16], story, body)


def files(s: dict) -> dict:
    """Below the msscript folder: path -> text."""
    story = s["story"]
    out = {"stories/%s.txt" % story: _marked(story, story_file(s))}
    for i in s["npcs"]:
        out["scripts/stories/%s/%s.script" % (story, i)] = _marked(story, npc_script(s, i))
    return out


def state(path: str) -> str:
    """Of a file that may be there: "none", "made" (by the maker, as it made it) or "changed" (by hand, or another's)."""
    if not os.path.isfile(path):
        return "none"
    with open(path, "rb") as f:
        data = f.read().decode("latin-1").replace("\r\n", "\n")
    first, _, body = data.partition("\n")
    m = re.match(re.escape(MARK) + r"\w+ ([0-9a-f]{16}):", first)
    return "made" if m and m.group(1) == hashlib.sha1(body.encode("latin-1")).hexdigest()[:16] else "changed"


def _inside(top: str, rel: str) -> str:
    """The file's path; never one outside top, also not through a link."""
    top = os.path.realpath(top)
    p = os.path.realpath(os.path.join(top, *rel.split("/")))
    if os.path.commonpath([top, p]) != top:
        raise BuildError("%s leads out of %s" % (rel, top))
    return p


def _put(path: str, text: str):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + ".new", "w", encoding="ascii", newline="\r\n") as f:
        f.write(text)
    os.replace(path + ".new", path)


def sounds(s: dict) -> list:
    """The recorded sounds its lines name, as below sound/."""
    return sorted({li["sound"] for n in s["npcs"].values() for li in n.get("lines", {}).values() if li.get("sound")})


def _bytes(path: str) -> bytes | None:
    if not os.path.isfile(path):
        return None
    with open(path, "rb") as f:
        return f.read()


def check_sounds(s: dict, beside: str | None, to: str, over: bool):
    """Another sound of the same name is not written over."""
    other = [f for f in sounds(s) if beside and _bytes(_inside(beside, f)) is not None and _bytes(_inside(to, f)) not in (None, _bytes(_inside(beside, f)))]
    if other and not over:
        raise Changed("there is another sound of that name, so nothing was written: %s. Say over to write over it" % ", ".join(other))


def copy_sounds(s: dict, beside: str | None, to: str) -> list:
    log = []
    for f in sounds(s):
        data = _bytes(_inside(beside, f)) if beside else None
        if data is None:
            log.append("sound/%s does not lie beside the story: when the game has none its line is spoken live" % f)
        elif data != _bytes(_inside(to, f)):
            p = _inside(to, f)
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p + ".new", "wb") as out:
                out.write(data)
            os.replace(p + ".new", p)
            log.append("wrote sound/" + f)
    return log


def write(s: dict, out: str, over: bool = False) -> list:
    """The story's files into the folder `out`, laid out as a msscript folder. Files of NPCs the story no longer has go, when the maker
    made them. -> what was written, and what went."""
    made = files(s)
    paths = {rel: _inside(out, rel) for rel in made}
    old_dir = _inside(out, "scripts/stories/" + s["story"])
    gone = []
    if os.path.isdir(old_dir):
        for f in sorted(os.listdir(old_dir)):
            rel = "scripts/stories/%s/%s" % (s["story"], f)
            if f.endswith(".script") and rel not in made:
                gone.append(rel)
    changed = [rel for rel, p in paths.items() if state(p) == "changed"]
    if changed and not over:
        raise Changed("changed by hand since they were made, so nothing was written: %s. Say over to write over them" % ", ".join(changed))
    for rel, text in made.items():
        _put(paths[rel], text)
    log = ["wrote " + rel for rel in made]
    for rel in gone:
        p = _inside(out, rel)
        if state(p) == "made":
            os.remove(p)
            log.append("took out " + rel)
        else:
            log.append("left %s: the story has no such npc, but it was changed by hand" % rel)
    return log


def game_msscript(game: str) -> str:
    """The msscript folder of a game folder (the one with ts in it) or of a ts folder."""
    game = os.path.abspath(game)
    for p in (os.path.join(game, "ts", "msscript"), os.path.join(game, "msscript")):
        if os.path.isdir(p):
            return p
    raise BuildError("%s is no game folder: there is no ts/msscript in it" % game)


def game_sound(top: str) -> str:
    """The sound folder beside a game's msscript folder."""
    return os.path.join(os.path.dirname(top), "sound")


def _index(text: str) -> list:
    return [line.split("//")[0].split() for line in text.splitlines()]


def install(s: dict, game: str, over: bool = False, beside: str | None = None) -> list:
    """The files into a game, and the story's line into its stories.txt. It is played from the next map on."""
    top = game_msscript(game)
    check_sounds(s, beside, game_sound(top), over)
    log = write(s, top, over) + copy_sounds(s, beside, game_sound(top))
    p = _inside(top, "stories.txt")
    text = ""
    if os.path.isfile(p):
        with open(p, "rb") as f:
            text = f.read().decode("latin-1").replace("\r\n", "\n")
    else:
        text = "//The stories this server plays, one a line. // before a line leaves the story out\n"
    if not any(w[:1] == [s["story"]] for w in _index(text)):
        _put(p, text + ("" if text.endswith("\n") or not text else "\n") + s["story"] + "\n")
        log.append("stories.txt names " + s["story"])
    return log


def remove(story: str, game: str, over: bool = False) -> list:
    """The story out of a game: its files and its line."""
    S.good_id(story, "a story's name")
    top = game_msscript(game)
    rels = ["stories/%s.txt" % story]
    d = _inside(top, "scripts/stories/" + story)
    if os.path.isdir(d):
        rels += ["scripts/stories/%s/%s" % (story, f) for f in sorted(os.listdir(d)) if f.endswith(".script")]
    there = [r for r in rels if state(_inside(top, r)) != "none"]
    changed = [r for r in there if state(_inside(top, r)) == "changed"]
    if changed and not over:
        raise Changed("changed by hand, so nothing was taken out: %s. Say over to take them out too" % ", ".join(changed))
    for r in there:
        os.remove(_inside(top, r))
    if os.path.isdir(d) and not os.listdir(d):
        os.rmdir(d)
    log = ["took out " + r for r in there]
    p = _inside(top, "stories.txt")
    if os.path.isfile(p):
        with open(p, "rb") as f:
            rows = f.read().decode("latin-1").replace("\r\n", "\n").splitlines()
        kept = [r for r in rows if r.split("//")[0].split()[:1] != [story]]
        if kept != rows:
            _put(p, "\n".join(kept) + "\n")
            log.append("stories.txt no longer names " + story)
    return log or ["it was not there"]
