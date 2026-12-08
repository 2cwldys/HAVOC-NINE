"""Everything the maker does, once: the command line (cli.py), the MCP server (mcp.py) and the window call these same functions. ASCII only.

Desk(stories, game) is told at its start which folders it may write to, the story folder and one game folder, and no function takes a
path: stories, NPCs and the like are named by ids. Nothing here starts a program."""
from __future__ import annotations

import json
import os

from dm import build as B
from dm import check as C
from dm import names as N
from dm import play as P
from dm import story as S
from dm import words as W

GUIDE = """HOW A STORY IS MADE
A story is one .json source in the story folder: NPCs (model, name, voice, the places they stand at), their dialogue, places, chest stores
and quests. build turns it into the game's .script and place files, install puts those into a game folder.

The way: new_story, add the quests, the places and the NPCs with their lines, check, play it through, build, install.
Names (ids) are of small letters, digits and _. list_names lists the items, monsters, maps, jobs, models and so on that there are; an item of Apollo RP is
named "arp:NAME".

""" + S.__doc__.split("\n\n", 1)[1].rsplit("\n\n", 1)[0] + """

An NPC begins with the first entry of "start" whose "when" holds; let the last entry have no "when". An answer is shown when all of its
"when" hold. Its "do" is done whole or not at all; when it cannot be done (no room, not enough credits) the player is told why and the
conversation goes to "refused", or back to the line it was at. "to" is the next line, or "end".
A "thing" is something to use, such as a crate: an NPC with "thing": true, which needs no lines.

""" + W.__doc__.split("\n\n", 1)[1].replace("\nASCII only.", "") + """

SOUND
A line may have a recorded sound: "sound": "stories/sample/hello.wav", a mono .wav named as below the game's sound folder. It is played from the
NPC in place of the live voice. Without "sound", or when the game has no such file, the line is spoken live by text to speech. The text stands in
the window and in the event log either way. A file that lies at sound/stories/sample/hello.wav in the story folder is copied by build and install.

QUESTS
A quest is started by an answer (quest Q start). Then its steps, in order:
    talk    the NPC has an answer with quest Q advance        bring   the same; that answer takes the items
    kill    counts by itself: monsters/NAME, monsters/NAME_*, race:RACE or any
    reach   counts by itself: a place of "places"             use     counts by itself: the use key at the thing
After the last step the reward is paid. Begin the NPC's "start" with {"when": ["quest Q ready"], "line": ...} for the line that has that
answer: ready is true when the player is at the right NPC, at that step, with the items.
"at" is where the feet stand. In the game's console msscript_story here PLAYER says it for the place a player stands at.

TEXT
Plain ASCII without " % \\ or //. A line has 480 characters and 9 rows at most, an answer one row (about 60 characters), 9 answers a line.
check says what does not fit, what nobody can get to and which quest cannot be finished.

PLAYING IT THROUGH
play takes commands, one a row, and a pretend character:
""" + P.__doc__.split("\n\n", 1)[1] + """
"""


class Desk:
    def __init__(self, stories: str, game: str | None = None, names: N.Names | None = None):
        self.folder, self.game, self.names = S.Folder(stories), game, names or N.Names()
        self.names.beside = os.path.join(self.folder.path, "sound")
        self.names.plays = game or self.names.game

    # ---- what there is

    def guide(self) -> str:
        return GUIDE

    def list_names(self, what: str, contains: str = "") -> str:
        rows = self.names.list(what, contains)
        return "\n".join(rows) if rows else "none"

    def list_stories(self) -> str:
        out = []
        for i in self.folder.list():
            try:
                s = self.folder.read(i)
                out.append("%s  %s (%d npcs, %d quests)  %s" % (i, s["title"], len(s["npcs"]), len(s["quests"]), s.get("about", "")))
            except S.StoryError as e:
                out.append("%s  cannot be read: %s" % (i, e))
        return "\n".join(out) or "no stories yet"

    def read_story(self, story: str) -> str:
        return S.text(self.folder.read(story))

    def tree(self, story: str) -> str:
        """The story as a tree of text."""
        s = self.folder.read(story)
        o = ["%s: %s" % (story, s["title"])]
        more = lambda d: "".join("  [%s]" % "; ".join(d[k]) if k == "when" else "  => %s" % "; ".join(d[k]) for k in ("when", "do") if d.get(k))
        for i, n in s["npcs"].items():
            o.append("  %s %s: %s, on %s" % ("thing" if n.get("thing") else "npc", i, n["name"], ", ".join(a["map"] for a in n.get("at", [])) or "no map"))
            for e in n.get("start", []):
                o.append("    begins with %s%s" % (e["line"], more(e)))
            for li, line in n.get("lines", {}).items():
                o.append('    %s: "%s"%s' % (li, line["say"], "  (sound %s)" % line["sound"] if line.get("sound") else ""))
                for k, a in enumerate(line.get("answers", []), 1):
                    o.append('      %d. "%s" -> %s%s' % (k, a["say"], a.get("to", "?"), more(a)))
        for i, q in s["quests"].items():
            r = q.get("repeat", "once")
            o.append("  quest %s: %s (%s)" % (i, q["title"], r if isinstance(r, str) else "again after %d s" % r))
            o += ["    %s: %s, %s" % (st["id"], st["kind"], st["text"]) for st in q.get("steps", [])]
            o.append("    reward: " + (", ".join(q.get("reward", [])) or "none"))
        o += ["  place %s: %s, on %s" % (i, p["name"], ", ".join(a["map"] for a in p.get("at", [])) or "no map") for i, p in s["places"].items()]
        o += ["  store %s: %s" % (i, ", ".join(t.get("items", []))) for i, t in s["stores"].items()]
        return "\n".join(o)

    # ---- changes

    def _save(self, s: dict, said: str) -> str:
        self.folder.write(s)
        return said + "\n" + self._found(s)

    def _found(self, s: dict) -> str:
        found = C.problems(s, self.names)
        wrong = len(C.errors(found))
        return "\n".join([str(p) for p in found] + ["%d errors, %d warnings" % (wrong, len(found) - wrong)])

    def new_story(self, story: str, title: str, about: str = "") -> str:
        s = S.new(story, title, about)
        if os.path.exists(self.folder.file(story)):
            raise S.StoryError("there is a story %s already" % story)
        return self._save(s, "made %s" % story)

    def write_story(self, source) -> str:
        """The whole source at once, in place of the one there is."""
        s = S.parse(source if isinstance(source, str) else json.dumps(source))
        return self._save(s, "wrote %s" % s["story"])

    def set_part(self, kind: str, story: str, name: str, value: dict) -> str:
        if not isinstance(value, dict):
            raise S.StoryError("the value is {...}, as the guide shows it")
        return self._save(S.put(self.folder.read(story), kind, name, value), "set %s %s" % (kind, name))

    def set_npc(self, story: str, npc: str, value: dict) -> str:
        return self.set_part("npc", story, npc, value)

    def set_quest(self, story: str, quest: str, value: dict) -> str:
        return self.set_part("quest", story, quest, value)

    def set_place(self, story: str, place: str, value: dict) -> str:
        return self.set_part("place", story, place, value)

    def set_store(self, story: str, store: str, value: dict) -> str:
        return self.set_part("store", story, store, value)

    def set_line(self, story: str, npc: str, line: str, say: str, answers: list | None = None, sound: str = "") -> str:
        value = {"say": say, "answers": answers or []}
        if sound:
            value["sound"] = sound
        return self._save(S.put_line(self.folder.read(story), npc, line, value), "set line %s of %s" % (line, npc))

    def remove(self, story: str, kind: str, name: str, npc: str = "") -> str:
        s = self.folder.read(story)
        return self._save(S.put_line(s, npc, name, None) if kind == "line" else S.put(s, kind, name, None), "took out %s %s" % (kind, name))

    # ---- tried, and into a game

    def check(self, story: str) -> str:
        return self._found(self.folder.read(story))

    def play(self, story: str, commands: list, character: dict | None = None) -> str:
        s = self.sound(story)
        return "\n".join(P.run(s, commands, self.names, P.Character(**(character or {}))))

    def sound(self, story: str) -> dict:
        """The story, when it has no errors."""
        s = self.folder.read(story)
        wrong = C.errors(C.problems(s, self.names))
        if wrong:
            raise S.StoryError("%s has errors:\n%s" % (story, "\n".join(map(str, wrong))))
        return s

    def build(self, story: str, over: bool = False) -> str:
        s = self.sound(story)
        out = os.path.join(self.folder.path, "built", story)
        to = os.path.join(out, "sound")
        B.check_sounds(s, self.names.beside, to, over)
        return "\n".join(["in %s" % out] + B.write(s, out, over) + B.copy_sounds(s, self.names.beside, to))

    def _game(self) -> str:
        if not self.game:
            raise B.BuildError("no game folder was given: start the maker with --game FOLDER")
        return self.game

    def install(self, story: str, over: bool = False) -> str:
        s, game = self.sound(story), self._game()
        return "\n".join(["in %s" % B.game_msscript(game)] + B.install(s, game, over, self.names.beside) + ["the server plays it from the next map on (msscript_stories 1)"])

    def uninstall(self, story: str, over: bool = False) -> str:
        return "\n".join(B.remove(story, self._game(), over))


# ---- the same functions as a table: name, what it is for, its arguments

_T, _B, _O = {"type": "string"}, {"type": "boolean"}, {"type": "object"}


def _t(words):
    return {"type": "string", "description": words}


_STORY = _t("the story's id")
_OVER = {"type": "boolean", "description": "also write over files that were changed by hand since they were made"}
_VALUE = lambda words: {"type": "object", "description": words}

TABLE = [
    ("guide", "How a story is written: the source's form, conditions, effects, steps, the limits of text, and the commands of play. Read it first.", {}, []),
    ("list_names", "What a story may name.", {"what": dict(_t("the sort"), enum=["items", "arp items", "monsters", "maps", "jobs", "teams", "classes", "skills",
                                                                               "voices", "modes", "models", "sounds"]), "contains": _t("only names with this in them")}, ["what"]),
    ("list_stories", "The stories in the story folder.", {}, []),
    ("read_story", "A story's source.", {"story": _STORY}, ["story"]),
    ("tree", "A story as a short tree: who says what, where each answer leads, the quests.", {"story": _STORY}, ["story"]),
    ("new_story", "Begins an empty story.", {"story": _STORY, "title": _t("what people call it"), "about": _t("a note for its makers; the game does not show it")}, ["story", "title"]),
    ("write_story", "Writes a whole story's source, in place of the one there is.", {"source": _VALUE("the source, as the guide shows it")}, ["source"]),
    ("set_npc", "Adds an NPC or a thing, or changes one: what the value does not name stays as it is.",
     {"story": _STORY, "npc": _t("its id"), "value": _VALUE('{"name", "model", "voice", "at", "start", "lines", ...}')}, ["story", "npc", "value"]),
    ("set_line", "Adds a line of an NPC's dialogue with its answers, or writes over it.",
     {"story": _STORY, "npc": _t("the npc's id"), "line": _t("the line's id"), "say": _t("what the NPC says"),
      "answers": {"type": "array", "items": _O, "description": '[{"say", "when", "do", "to", "refused"}]'},
      "sound": _t("a recorded sound of the line: a .wav, named as below sound/. Left out, the line is spoken live")}, ["story", "npc", "line", "say"]),
    ("set_quest", "Adds a quest, or writes over it.", {"story": _STORY, "quest": _t("its id"), "value": _VALUE('{"title", "repeat", "steps", "reward"}')}, ["story", "quest", "value"]),
    ("set_place", "Adds a place to reach, or writes over it.", {"story": _STORY, "place": _t("its id"), "value": _VALUE('{"name", "at": [{"map", "x", "y", "z", "radius"}]}')},
     ["story", "place", "value"]),
    ("set_store", "Adds a chest store, or writes over it.", {"story": _STORY, "store": _t("its id"), "value": _VALUE('{"wait": seconds, "items": ["ITEM N", "credits N"]}')},
     ["story", "store", "value"]),
    ("remove", "Takes a part out of a story's source.", {"story": _STORY, "kind": dict(_t("the sort of part"), enum=["npc", "line", "quest", "place", "store"]), "name": _t("its id"),
                                                        "npc": _t("for a line: whose")}, ["story", "kind", "name"]),
    ("check", "What is wrong with a story: names there are none of, texts that do not fit, lines nobody can reach, quests that cannot be finished.", {"story": _STORY}, ["story"]),
    ("play", "Plays a story in text with a pretend character, by the game's rules. Nothing is kept.",
     {"story": _STORY, "commands": {"type": "array", "items": _T, "description": "such as: use clerk, answer 1, kill monsters/zombie 2, reach marker, show"},
      "character": _VALUE('{"credits": n, "level": n, "skills": {skill: n}, "items": {item: n}, "job", "team", "faction", "class", "map", "mode"}')}, ["story", "commands"]),
    ("build", "Makes the game's files in the story folder, below built/. Refused while check finds errors.", {"story": _STORY, "over": _OVER}, ["story"]),
    ("install", "Makes the game's files in the game folder the maker was started with, and adds the story to its stories.txt.", {"story": _STORY, "over": _OVER}, ["story"]),
    ("uninstall", "Takes a story's files and its line out of that game folder. The source stays.", {"story": _STORY, "over": _OVER}, ["story"]),
]


def run(desk: Desk, name: str, args: dict) -> str:
    """One of the table's functions, its arguments looked at first."""
    row = next((r for r in TABLE if r[0] == name), None)
    if not row:
        raise ValueError("there is no %s" % name)
    _, _, has, need = row
    kinds = {"string": str, "boolean": bool, "object": dict, "array": list}
    for k in need:
        if k not in args:
            raise ValueError("%s needs: %s" % (name, ", ".join(need)))
    for k, v in args.items():
        if k not in has:
            raise ValueError("%s knows no %s. It knows: %s" % (name, k, ", ".join(has) or "nothing"))
        if not isinstance(v, kinds[has[k]["type"]]):
            raise ValueError("%s is of the kind %s" % (k, has[k]["type"]))
        if "enum" in has[k] and v not in has[k]["enum"]:
            raise ValueError("%s is one of: %s" % (k, ", ".join(has[k]["enum"])))
        if has[k].get("items") and not all(isinstance(x, kinds[has[k]["items"]["type"]]) for x in v):
            raise ValueError("%s is a list, each of the kind %s" % (k, has[k]["items"]["type"]))
    return getattr(desk, name)(**args)
