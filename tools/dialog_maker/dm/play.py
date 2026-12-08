"""The dry run: a story played in text with a pretend character, by the game's own rules (msscript/src/monsters/talk.cpp and
storybook.cpp). Every row begins with TALK, and is the row msscript's harness prints for the same commands on the built files (msharness
--talk): tests/test_game.py compares the two. ASCII only.

    use NPC                    the use key at an NPC or a thing
    answer N                   1 and up, as shown
    stale N | force N          an answer of the page before, one that was not offered: nothing may come of it
    leave | walk | back        closes the window | walks away | comes back
    die | live
    give ITEM N | credits N | skill SKILL N
    arp job|team|faction NAME  what Apollo RP would say of the player
    arp ITEM N                 he has so many of an Apollo RP item
    split ITEM N               a stack of it in two
    kill MONSTER [N] | reach PLACE | map MAP
    full | roomy               no room for another item | room again
    rejoin                     leaves the server and comes back
    wait SECONDS               of real time
    show                       the quests, the items, the credits, the rows of the objective panel"""
from __future__ import annotations

from dm import names as N
from dm import words as W
from dm.build import full

STATES = ["none", "active", "reward", "done", "failed"]
COMMANDS = ["use", "answer", "stale", "force", "leave", "walk", "back", "die", "live", "give", "credits", "skill", "arp", "split", "kill", "reach", "map", "full",
            "roomy", "rejoin", "wait", "show"]


class Record:
    def __init__(self):
        self.state, self.step, self.count, self.time, self.times, self.order = "none", "", 0, 0, 0, 0

    def copy(self):
        r = Record()
        r.__dict__.update(self.__dict__)
        return r


class Character:
    HAS = ("credits", "level", "skills", "items", "job", "team", "faction", "class", "map", "mode")

    def __init__(self, **have):
        odd = [k for k in have if k not in self.HAS]
        if odd:
            raise ValueError("a character has no %s. It has: %s" % (", ".join(odd), ", ".join(self.HAS)))
        self.credits = int(have.get("credits", 0))
        self.level = int(have.get("level", 0))
        self.skills = dict(have.get("skills", {}))
        self.items = {k: int(v) for k, v in have.get("items", {}).items()}
        self.is_ = {(k, N.plain(v)) for k in ("job", "team", "faction", "class") for v in ([have[k]] if have.get(k) else [])}
        self.map, self.mode = have.get("map", "harness"), have.get("mode", "adventure")
        self.notes, self.quests = set(), {}


class Play:
    def __init__(self, story: dict, names: N.Names | None = None, character: Character | None = None):
        self.s, self.names, self.c = story, names or N.Names(), character or Character()
        self.out = []
        self.npc = self.line = None
        self.answers, self.before = [], []
        self.near = self.alive = True
        self.room, self.now = True, 1000000
        self.news, self.owed_told = [], 0
        self.named = set()
        self.belongs = {"arp:" + N.plain(v): k for k, v in self.names.belongings().items()}
        for q in story["quests"].values():
            self.named |= {st["item"] for st in q["steps"] if st["kind"] == "bring"}
            self.named |= {W.reward(r)["name"] for r in q.get("reward", []) if W.reward(r)["do"] == "give item"}

    # ---- what the character has

    def say(self, text):
        self.out.append("TALK " + text)

    def _key(self, item):
        if item in self.names.belongings():
            return "arp:" + N.plain(self.names.belongings()[item])
        return "arp:" + N.plain(item[4:]) if item.lower().startswith("arp:") else item

    def count(self, item):
        return self.c.items.get(self._key(item), 0)

    def add(self, item, n):
        k = self._key(item)
        self.c.items[k] = self.c.items.get(k, 0) + n

    def rec(self, quest):
        return self.c.quests.get(full(self.s["story"], quest), Record())

    def quest(self, name):
        story, _, q = full(self.s["story"], name).partition(".")
        return self.s["quests"].get(q) if story == self.s["story"] else None

    def step(self, name):
        q, r = self.quest(name), self.rec(name)
        return next((st for st in q["steps"] if st["id"] == r.step), q["steps"][0]) if q else None

    def can_start(self, name):
        q, r = self.quest(name), self.rec(name)
        if not q:
            return False
        repeat = q.get("repeat", "once")
        if r.state == "none" or (r.state == "failed" and isinstance(repeat, str)):
            return True
        if r.state in ("active", "reward") or repeat == "once":
            return False
        return repeat == "always" or self.now - r.time >= repeat

    def here(self, name):
        """The quest's running step when it is done at the NPC the player is with."""
        if self.rec(name).state != "active" or not self.npc:
            return None
        st = self.step(name)
        who = {"talk": st.get("npc"), "bring": st.get("npc"), "use": st.get("thing")}.get(st["kind"])
        return st if who == self.npc else None

    def ready(self, name):
        st = self.here(name)
        return bool(st) and (st["kind"] != "bring" or self.count(st["item"]) >= st.get("count", 1))

    def holds(self, text):
        c = W.condition(text)
        k, name = c["is"], c.get("name", "")
        if k == "canstart":
            v = self.can_start(name)
        elif k == "ready":
            v = self.ready(name)
        elif k == "state":
            v = self.rec(name).times >= 1 if c["state"] == "done" else self.rec(name).state == c["state"]
        elif k == "step":
            v = self.rec(name).state == "active" and self.step(name)["id"] == c["step"]
        elif k == "note":
            v = full(self.s["story"], name) in self.c.notes
        elif k == "item":
            v = self.count(name) >= c["count"]
        elif k == "credits":
            v = self.c.credits >= c["count"]
        elif k == "level":
            v = self.c.level >= c["count"]
        elif k == "skill":
            v = (max(self.c.skills.values(), default=0) if name == "best" else self.c.skills.get(name, 0)) >= c["count"]
        elif k in ("job", "team", "faction", "class"):
            v = (k, N.plain(name)) in self.c.is_
        elif k == "map":
            v = self.c.map.lower().startswith(name[:-1].lower()) if name.endswith("*") else self.c.map.lower() == name.lower()
        else:
            v = self.c.mode == name
        return v != c["not"]

    # ---- deals

    def _quest_check(self, name, do):
        q, r = self.quest(name), self.rec(name)
        if not q:
            return "There is no such quest.", []
        if do == "start":
            if self.can_start(name):
                return None, []
            return ("You are already on that." if r.state in ("active", "reward") else "You have done that already." if isinstance(q.get("repeat", "once"), str)
                    else "Not yet: come back later."), []
        if do == "paid":
            return (None if r.state == "reward" else ""), []
        if do in ("finish", "fail"):
            return (None if r.state == "active" else "You are not on that."), []
        st = self.here(name)
        if not st or (st["kind"] == "use") != (do == "used"):
            return "That is not what you have to do now.", []
        return None, [("take item", st["item"], st.get("count", 1), "")] if st["kind"] == "bring" else []

    def _next(self, name, r):
        q = self.quest(name)
        i = [st["id"] for st in q["steps"]].index(self.step(name)["id"]) + 1
        r.count = 0
        if i < len(q["steps"]):
            r.step = q["steps"][i]["id"]
            self.news.append("quest new: %s: %s" % (q["title"], q["steps"][i]["text"]))
        else:
            r.state = "reward"

    def _quest_apply(self, name, do):
        q, r = self.quest(name), self.rec(name).copy()
        if do == "start":
            r.state, r.step, r.count, r.time = "active", q["steps"][0]["id"], 0, self.now
            self.news.append("quest new: %s: %s" % (q["title"], q["steps"][0]["text"]))
        elif do in ("advance", "used"):
            self._next(name, r)
        elif do == "finish":
            r.state = "reward"
        elif do == "fail":
            r.state, r.time = "failed", self.now
            self.news.append("quest failed: " + q["title"])
        else:
            r.state, r.time, r.times = "done", self.now, r.times + 1
            paid = []
            for t in q.get("reward", []):
                e = W.reward(t)
                paid.append("%d%s" % (e["count"], {"give credits": " credits", "give xp": " experience"}.get(e["do"]) or " x " + self.names.item_name(e["name"])))
            self.news.append("quest done: " + q["title"] + (" (%s)" % ", ".join(paid) if paid else ""))
        self.c.quests[full(self.s["story"], name)] = r

    def deal(self, parts):
        """parts: (kind, name, count, quest word). -> why not, None when done"""
        if not parts:
            return None
        everything = []
        for p in parts:
            if p[0] == "quest":
                why, takes = self._quest_check(p[1], p[3])
                if why is not None:
                    return why
                everything += takes
            everything.append(p)
        credits = sum(p[2] for p in everything if p[0] == "take credits")
        if self.c.credits < credits:
            return "You need %d credits." % credits
        needs = {}
        for p in everything:
            if p[0] == "take item":
                needs[p[1]] = needs.get(p[1], 0) + p[2]
        for item, n in needs.items():
            if self.count(item) < n:
                return "You need %d x %s." % (n, self.names.item_name(item))
        gives = [p for p in everything if p[0] == "give item"]
        if gives and not self.room:
            self.news = []
            return "You have no room for %s." % self.names.item_name(gives[0][1])
        for kind, name, n, do in everything:
            if kind == "quest":
                self._quest_apply(name, do)
            elif kind == "note":
                self.c.notes.add(full(self.s["story"], name))
            elif kind == "forget":
                self.c.notes.discard(full(self.s["story"], name))
            elif kind == "take credits":
                self.c.credits -= n
            elif kind == "give credits":
                self.c.credits += n
            elif kind == "take item":
                self.add(name, -n)
            elif kind == "give item":
                self.add(name, n)
        self.commit()
        return None

    def commit(self, pay=True):
        news, self.news = self.news, []
        for n in news:
            self.say(n)
        if not pay or getattr(self, "_paying", False):
            return
        self._paying = True
        for name, q in self.s["quests"].items():
            if self.rec(name).state == "reward":
                parts = [(e["do"], e["name"], e["count"], "") for e in map(W.reward, q.get("reward", []))]
                why = self.deal(parts + [("quest", name, 1, "paid")])
                if why is not None:
                    self.say("told: %s: your reward waits. %s" % (q["title"], why))
        self._paying = False

    # ---- the conversation

    def close(self):
        shown, self.npc, self.line, self.answers = self.line is not None, None, None, []
        if shown:
            self.say("closed")

    def _offered(self, line):
        return [i for i, a in enumerate(self.s["npcs"][self.npc]["lines"][line].get("answers", [])) if all(self.holds(w) for w in a.get("when", []))]

    def open(self, line=None):
        n = self.s["npcs"][self.npc]
        if line is None:
            line = next((e["line"] for e in n.get("start", []) if all(self.holds(w) for w in e.get("when", []))), None)
        if line is None:
            return self.close()
        self.before, self.line, self.answers = self.answers, line, self._offered(line)
        self.say("page %s: %s" % (n["name"], n["lines"][line]["say"]))
        if n["lines"][line].get("sound"):
            self.say("  sound " + n["lines"][line]["sound"])
        for i, a in enumerate(self.answers, 1):
            self.say("  %d. %s" % (i, n["lines"][line]["answers"][a]["say"]))

    def answer(self, i):
        if self.line is None or not 1 <= i <= len(self.answers):
            return self.say("nothing comes of it")
        line = self.line
        if self.answers[i - 1] not in self._offered(line):
            self.open()
            return self.say("nothing comes of it")
        a = self.s["npcs"][self.npc]["lines"][line]["answers"][self.answers[i - 1]]
        effects = [W.effect(t) for t in a.get("do", [])]
        parts = [(e["do"], e["name"], e["count"], e.get("quest", "")) for e in effects if e["do"] not in ("store", "event")]
        refused = a.get("refused") or line
        why = self.deal(parts)
        if why is not None:
            if why:
                self.say("told: " + why)
            return self.open(refused)
        for e in effects:
            if e["do"] == "store":
                st = self.s["stores"][e["name"]]
                key = "store " + e["name"]
                if key in self.c.notes:
                    return self.open(refused)
                self.c.notes.add(key)
                stock = [W.stock(t) for t in st.get("items", [])]
                self.out.append("msscript: talk.store %s: credits %d%s" % (full(self.s["story"], e["name"]), sum(n for k, n in stock if k == "credits"),
                                                                        "".join(", %s x%d" % kv for kv in stock if kv[0] != "credits")))
                return self.close()
        to = a.get("to", "end")
        if to == "end":
            return self.close()
        self.open(to)

    # ---- the world

    def _world(self, kind, test):
        """Every running step of that kind the test is true for counts one up."""
        moved = False
        for name, q in self.s["quests"].items():
            r = self.rec(name)
            if r.state != "active":
                continue
            st = self.step(name)
            if st["kind"] != kind or not test(st):
                continue
            moved, r = True, r.copy()
            r.step, r.count = st["id"], r.count + 1
            if kind != "kill" or r.count >= st.get("count", 1):
                self._next(name, r)
            else:
                self.news.append("quest step: %s: %s %d/%d" % (q["title"], st["text"], r.count, st.get("count", 1)))
            self.c.quests[full(self.s["story"], name)] = r
        if moved:
            self.commit()

    def _is_monster(self, kind, monster):
        if kind == "any":
            return True
        if kind.lower().startswith("race:"):
            return self.names.race_of(monster) == kind[5:].lower()
        return monster.startswith(kind[:-1]) if kind.endswith("*") else monster == kind

    def use(self, npc):
        npc = npc.split("/")[-1]
        n = self.s["npcs"].get(npc)
        if not n:
            return self.say("nobody is called %s" % npc)
        if not self.near:
            self.near = True
        if not self.alive:
            return
        if self.npc and self.npc != npc:
            self.close()
        was, self.npc = self.line, npc
        if n.get("thing"):
            for name in self.s["quests"]:
                st = self.here(name)
                if st and st["kind"] == "use":
                    self.deal([("quest", name, 1, "used")])
        if n.get("lines"):
            self.open()
        elif was is None:
            self.npc = None

    def rows(self):
        out = []
        running = sorted(((-self.rec(n).time, i, n) for i, n in enumerate(self.s["quests"]) if self.rec(n).state in ("active", "reward")))
        size = 0
        for _, _, name in running[:5]:
            q, r = self.s["quests"][name], self.rec(name)
            if r.state == "reward":
                part = ["O%s: make room for your reward" % q["title"]]
            else:
                have, need = self.progress(name)
                part = ["O%s: %s" % (q["title"], self.step(name)["text"])] + (["C%d/%d" % (have, need)] if need > 1 else [])
            size += sum(len(p) + 1 for p in part)
            if size > 380:
                break
            out += part
        return out

    def progress(self, name):
        st, r = self.step(name), self.rec(name)
        need = st.get("count", 1) if st["kind"] in ("bring", "kill") else 1
        return min(r.count if st["kind"] == "kill" else self.count(st["item"]) if st["kind"] == "bring" else 0, need), need

    def show(self):
        for name in self.s["quests"]:
            r = self.rec(name)
            at = " at %s %d/%d" % ((self.step(name)["id"],) + self.progress(name)) if r.state == "active" else ""
            self.say("state %s %s%s, finished %d" % (full(self.s["story"], name), r.state, at, r.times))
        self.say("credits %d" % self.c.credits)
        for item in sorted(self.named):
            self.say("item %s %d" % (item, self.count(item)))
        for r in self.rows():
            self.say("row " + r)

    def command(self, text: str) -> list:
        """One command -> the rows it printed."""
        start = len(self.out)
        self.say("> " + text)
        w = text.split()
        do, a, b = w[0], w[1] if len(w) > 1 else "", w[2] if len(w) > 2 else ""
        number = lambda v, least=0: int(v) if v.lstrip("-").isdigit() else least
        if do == "use":
            self.use(a)
        elif do in ("answer", "force"):
            self.answer(number(a))
        elif do == "stale":
            self.say("nothing comes of it")
        elif do == "leave":
            self.close()
        elif do == "walk":
            self.near = False
            self.close()
        elif do == "back":
            self.near = True
        elif do == "die":
            self.alive = False
            self.close()
        elif do == "live":
            self.alive = True
        elif do == "give":
            self.named.add(a)
            self.add(a, number(b, 1) if self.room else 0)
            if not a.lower().startswith("arp:"):
                self.say("gets %d" % (number(b, 1) if self.room else 0))
        elif do == "credits":
            self.c.credits += number(a)
        elif do == "skill":
            self.c.skills[a] = number(b)
        elif do == "arp" and a in ("job", "team", "faction"):
            self.c.is_.add((a, N.plain(" ".join(w[2:]))))
        elif do == "arp":
            self.c.items["arp:" + N.plain(a)] = number(b)
        elif do == "split":
            pass  # what is carried is counted over all stacks
        elif do == "kill":
            if self.names.monsters() is not None and a not in self.names.monsters():
                self.say("no monster " + a)
            else:
                for _ in range(min(max(number(b, 1), 1), 1000)):
                    self._world("kill", lambda st: self._is_monster(st["monster"], a))
        elif do == "reach":
            place = self.s["places"].get(a.split("/")[-1], {"at": []})
            self.close()
            if any(p["map"].lower() == self.c.map.lower() for p in place.get("at", [])):
                self._world("reach", lambda st: st["place"] == a.split("/")[-1])
        elif do == "map":
            self.close()
            self.c.map = a
        elif do == "full":
            self.room = False
        elif do == "roomy":
            self.room = True
            self.close()
            if any(self.rec(n).state == "reward" for n in self.s["quests"]):
                self.commit()
        elif do == "rejoin":
            self.npc = self.line = None
            self.answers = []
            self.say("read again: the same")
        elif do == "wait":
            self.now += number(a)
            self.c.notes = {n for n in self.c.notes if not (n.startswith("store ") and self.s["stores"][n[6:]].get("wait", 86400) <= number(a))}
        elif do == "show":
            self.show()
        else:
            self.say("not understood")
        return self.out[start:]


def run(story: dict, commands: list, names: N.Names | None = None, character: Character | None = None) -> list:
    p = Play(story, names, character)
    for c in commands:
        c = c.strip()
        if c and not c.startswith("#"):
            p.command(c)
    return p.out
