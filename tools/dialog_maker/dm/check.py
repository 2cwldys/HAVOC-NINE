"""What is wrong with a story, before its files are written: names there are none of, texts that do not fit, lines nobody can get to,
answers that lead nowhere, quests that cannot be finished. ASCII only.

problems(story, names) -> [Problem]: an "error" keeps the story from being built, a "warning" does not.

Whether a line can be reached and a quest finished is found by playing: every order of conversations, kills, places and things is
followed over the quests' states and the notes. What the story does not decide (items, credits, levels, jobs, the map) may be one way or
the other at any time."""
from __future__ import annotations

import re
import wave
from collections import deque

from dm import fit
from dm import names as N
from dm import words as W
from dm.build import full

NAME = re.compile(r"^[A-Za-z0-9_./-]{1,64}\Z")
MOST_STATES = 40000  # of the play: a story with more is checked as far as that, and a warning says so


class Problem:
    def __init__(self, level, where, text):
        self.level, self.where, self.text = level, where, text

    def __str__(self):
        return "%s: %s: %s" % (self.level, self.where, self.text)


class Checker:
    def __init__(self, s, names):
        self.s, self.n, self.out = s, names, []

    def error(self, where, text):
        self.out.append(Problem("error", where, text))

    def warn(self, where, text):
        self.out.append(Problem("warning", where, text))

    # ---- texts and names

    def text(self, where, text, most, empty=False):
        """What the script language and the window take."""
        if not text.strip() and not empty:
            self.error(where, "the text is empty")
        odd = sorted({c for c in text if not 32 <= ord(c) < 127})
        if odd:
            self.error(where, "only plain letters, digits and marks (ASCII) are shown, not: " + " ".join("U+%04X" % ord(c) for c in odd))
        for mark in ('"', "%", "\\"):
            if mark in text:
                self.error(where, "no %s in a text" % mark)
        if "//" in text:
            self.error(where, "no // in a text: the script ends there")
        if re.match(r"^(\$|!|game\.|const\.|PARAM\d)", text) or re.match(r"^[A-Z][A-Z0-9]*_[A-Z0-9_]*\Z", text):
            self.error(where, "the script would read this text as a command or a variable: begin it with another word")
        if text != text.strip() or "  " in text:
            self.error(where, "spaces at an end, or two in a row")
        if len(text) > most:
            self.error(where, "%d characters, %d at most" % (len(text), most))

    def known(self, where, what, name, there):
        if what not in ("job", "team") and not NAME.match(name):  # it goes into the script as it stands
            return self.error(where, "not a name of a %s: %r" % (what, name))
        if there is None:
            self.warn(where, "%s %s is not checked: the list of them was not found" % (what, name))
        elif name not in there:
            near = [t for t in there if name.lower() in t.lower() or t.lower() in name.lower()][:4]
            self.error(where, "there is no %s %s%s" % (what, name, " (%s?)" % ", ".join(near) if near else ""))

    def item(self, where, name):
        if name.lower().startswith("arp:"):
            there = self.n.arp_items()
            if there is None:
                self.warn(where, "item %s is not checked: Apollo RP's items were not found" % name)
            elif N.plain(name[4:]) not in {N.plain(i) for i in there}:
                self.error(where, "Apollo RP has no item %s" % name[4:])
            if not re.match(r"^arp:[ -~]{1,32}\Z", name) or '"' in name:
                self.error(where, "not an item's name: %s" % name)
        else:
            self.known(where, "item", name, self.n.items())

    def skill(self, where, name):
        if name != "best" and name not in N.SKILLS:
            self.error(where, "there is no skill %s. There are: %s" % (name, ", ".join(N.SKILLS + ["best"])))

    def quest(self, where, name):
        story, _, q = full(self.s["story"], name).partition(".")
        if not re.match(r"^[a-z0-9_]+\Z", q) or not re.match(r"^[a-z0-9_]+\Z", story):
            self.error(where, "not a quest's name: " + name)
        elif story != self.s["story"]:
            self.warn(where, "quest %s is another story's: it is not checked here" % name)
        elif q not in self.s["quests"]:
            self.error(where, "there is no quest " + q)
        else:
            return self.s["quests"][q]
        return None

    def spots(self, where, at, what):
        if not at:
            self.warn(where, "stands on no map yet (at): it is in no game before it does" if what == "npc" else "has no place on any map yet (at)")
        for p in at:
            self.known(where, "map", p["map"], self.n.maps())
            if not all(abs(p[k]) <= 131072 for k in "xyz") or not abs(p.get("yaw", 0)) <= 360:
                self.error(where, "no map is that big, and a yaw is -360 to 360")
            if what == "place" and not 16 <= p["radius"] <= 4096:
                self.error(where, "a radius is 16 to 4096 units")

    def sound(self, where, name):
        if not N.SOUND.match(name):
            return self.error(where, "a sound is a .wav named as below sound/, of letters, digits, _ and -, in 58 characters at most: %r is not" % name)
        p = self.n.sound(name)
        if not p:
            return self.warn(where, "there is no sound/%s in the game folder or beside the story: the line will be spoken live (text to speech)" % name)
        try:
            with wave.open(p, "rb") as w:
                good = w.getnchannels() == 1 and w.getsampwidth() in (1, 2) and w.getframerate() in (11025, 22050, 44100)
        except (wave.Error, EOFError):
            good = False
        if not good:
            self.warn(where, "sound/%s is not mono PCM of 8 or 16 bits at 11025, 22050 or 44100 Hz: the game may not play it from the NPC" % name)

    def condition(self, where, text):
        try:
            c = W.condition(text)
        except W.Wrong as e:
            return self.error(where, str(e))
        k, name = c["is"], c.get("name", "")
        if k in ("canstart", "state", "step", "ready"):
            q = self.quest(where, name)
            if q and k == "step" and c["step"] not in [st["id"] for st in q["steps"]]:
                self.error(where, "quest %s has no step %s" % (name, c["step"]))
        elif k == "item":
            self.item(where, name)
        elif k == "skill":
            self.skill(where, name)
        elif k in ("job", "team"):
            there = self.n.jobs() if k == "job" else self.n.teams()
            if there is not None and N.plain(name) in {N.plain(t) for t in there}:
                return
            self.known(where, k, name, there)
        elif k == "faction":
            self.warn(where, "faction %s is the players' own: whether it is there cannot be checked" % name)
        elif k == "class":
            self.known(where, "class", name, self.n.classes())
        elif k == "map" and name.endswith("*"):
            if not NAME.match(name[:-1]) or (self.n.maps() is not None and not any(m.lower().startswith(name[:-1].lower()) for m in self.n.maps())):
                self.error(where, "no map's name begins with " + name[:-1])
        elif k == "map":
            self.known(where, "map", name, self.n.maps())
        elif k == "mode" and name not in N.MODES:
            self.error(where, "there is no mode %s. There are: %s" % (name, ", ".join(N.MODES)))
        elif k == "note":
            self.note(where, name)

    def note(self, where, name):
        if not re.match(r"^[a-z0-9_]{1,32}(\.[a-z0-9_]{1,32})?\Z", name):
            self.error(where, "a note's name is of small letters, digits and _, not " + name)

    def effects(self, where, answer, includes):
        try:
            effects = [W.effect(t) for t in answer.get("do", [])]
        except W.Wrong as e:
            return self.error(where, str(e))
        seen = set()
        for i, e in enumerate(effects):
            d = e["do"]
            if d == "quest":
                self.quest(where, e["name"])
                if e["name"] in seen:
                    self.error(where, "one answer changes quest %s twice" % e["name"])
                seen.add(e["name"])
            elif d in ("take item", "give item"):
                self.item(where, e["name"])
            elif d == "give xp":
                self.skill(where, e["name"])
            elif d in ("note", "forget"):
                self.note(where, e["name"])
            elif d == "event":
                if not re.match(r"^[A-Za-z0-9_]{1,48}\Z", e["name"]):
                    self.error(where, "not an event's name: " + e["name"])
                elif not includes:
                    self.error(where, "event %s: the npc includes no script of yours that could have it (include)" % e["name"])
            elif d == "store":
                if e["name"] not in self.s["stores"]:
                    self.error(where, "there is no store " + e["name"])
                if any(x["do"] == "store" for x in effects[i + 1:]) or (answer.get("to", "end") != "end"):
                    self.error(where, "a store's window takes the conversation's place: one a time, and to is end")
        gives = [e for e in effects if e["do"].startswith("give ")]
        guarded = any(e["do"] in ("quest", "note", "take item", "take credits") for e in effects)
        if gives and not guarded:
            self.warn(where, "gives something each time it is said: nothing is taken, no quest and no note ends it")

    def static(self):
        s = self.s
        self.text("the story, title", s["title"], 60)
        if len(s["story"]) > 24:
            self.error("the story", "its name has 24 characters at most")
        for i, n in s["npcs"].items():
            w = "npc " + i
            thing = n.get("thing", False)
            self.text(w + ", name", n["name"], 31)
            if "|" in n["name"]:
                self.error(w + ", name", "no | in a name")
            if n.get("idle") and not re.match(r"^[A-Za-z0-9_]{1,32}\Z", n["idle"]):
                self.error(w, "not an animation's name: %r" % n["idle"])
            if n.get("model"):
                m = n["model"]
                if not re.match(r"^[A-Za-z0-9_./ +-]+\.mdl\Z", m) or ".." in m or m.startswith("/") or " " in m:
                    self.error(w, "a model is named as below models/, without spaces: player/gordon/gordon.mdl")
                elif not self.n.have_models():
                    self.warn(w, "model %s is not checked: there is no game folder here" % m)
                elif not self.n.model(m):
                    self.error(w, "there is no model " + m)
                else:
                    seq = self.n.sequences(m)
                    idle = n.get("idle", "" if thing else "standard_idle")
                    if seq is not None and idle and idle not in seq:
                        self.error(w, "the model has no animation %s. It has: %s" % (idle, ", ".join(seq[:12])))
            elif not thing:
                self.error(w, "has no model: nobody would see it")
            if n.get("voice") and not (re.match(r"^[a-z_]+(:\d{1,2}(:-?\d{1,2})?)?\Z", n["voice"]) and n["voice"].split(":")[0] in N.VOICES):
                self.error(w, "no voice is called %s. There are: %s, with :variant:depth behind it if wanted" % (n["voice"], ", ".join(N.VOICES)))
            for inc in n.get("include", []):
                if not re.match(r"^[a-z0-9_]+(/[a-z0-9_]+)*\Z", inc):
                    self.error(w, "an included script is named as below scripts/, without .script: %s is not" % inc)
            self.spots(w, n.get("at", []), "npc")
            if not n.get("lines") and not thing:
                self.error(w, "has nothing to say (lines)")
            if n.get("lines") and not n.get("start"):
                self.error(w, "which line it begins with is not said (start)")
            for k, e in enumerate(n.get("start", [])):
                for t in e.get("when", []):
                    self.condition("%s, start %d" % (w, k + 1), t)
                if e["line"] not in n.get("lines", {}):
                    self.error("%s, start %d" % (w, k + 1), "there is no line " + e["line"])
                if not e.get("when") and k + 1 < len(n["start"]):
                    self.error("%s, start %d" % (w, k + 1), "has no condition, so what stands after it never comes")
            if n.get("start") and n["start"][-1].get("when"):
                self.warn(w, "when none of its start lines' conditions holds it says nothing")
            for li, line in n.get("lines", {}).items():
                lw = "%s, line %s" % (w, li)
                self.text(lw, line["say"], fit.TEXT)
                if line.get("sound"):
                    self.sound(lw, line["sound"])
                answers = line.get("answers", [])
                if len(answers) > fit.ANSWERS and sum(not a.get("when") for a in answers) > fit.ANSWERS:
                    self.error(lw, "more than %d answers: the keys are 1 to 9" % fit.ANSWERS)
                elif len(answers) > fit.ANSWERS:
                    self.warn(lw, "more than %d answers: only the first %d that hold are shown" % (fit.ANSWERS, fit.ANSWERS))
                rows = len(fit.rows(line["say"]))
                if rows > fit.ROWS or fit.height(line["say"], min(len(answers), fit.ANSWERS)) > fit.HEIGHT:
                    self.error(lw, "does not fit the window: %d rows of text and %d answers. Say it in two lines" % (rows, len(answers)))
                seen = set()
                for k, a in enumerate(answers):
                    aw = "%s, answer %d" % (lw, k + 1)
                    self.text(aw, a["say"], 100)
                    if fit.wide(a["say"]) > fit.ANSWER_IN:
                        self.error(aw, "is wider than the window: about %d characters fit" % (len(a["say"]) * fit.ANSWER_IN / fit.wide(a["say"])))
                    if a["say"] in seen and not a.get("when"):
                        self.warn(aw, "the same words twice in one line")
                    seen.add(a["say"])
                    for t in a.get("when", []):
                        self.condition(aw, t)
                    self.effects(aw, a, n.get("include"))
                    to = a.get("to")
                    if to is None:
                        self.error(aw, "leads nowhere: say to which line it goes (to), or end")
                    elif to != "end" and to not in n["lines"]:
                        self.error(aw, "leads to %s: there is no such line" % to)
                    if a.get("refused") and a["refused"] not in n["lines"]:
                        self.error(aw, "refused: there is no line " + a["refused"])
        for i, p in s["places"].items():
            self.text("place %s, name" % i, p["name"], 40)
            self.spots("place " + i, p.get("at", []), "place")
        for i, st in s["stores"].items():
            if not st.get("items"):
                self.error("store " + i, "is empty")
            total = 0
            for t in st.get("items", []):
                total += len(t) + 2
                try:
                    item, _ = W.stock(t)
                except W.Wrong as e:
                    self.error("store " + i, str(e))
                    continue
                if item.startswith("arp:"):
                    self.error("store " + i, "a chest holds the adventure's items, not Apollo RP's own: " + item)
                elif item != "credits":
                    self.known("store " + i, "item", item, self.n.items())
            if total > 450:
                self.error("store " + i, "holds too many sorts of things")
        for i, q in s["quests"].items():
            self.static_quest(i, q)

    def static_quest(self, i, q):
        s, w = self.s, "quest " + i
        self.text(w + ", title", q["title"], 40)
        if not q.get("steps"):
            self.error(w, "has no steps")
        ids = set()
        for st in q.get("steps", []):
            sw = "%s, step %s" % (w, st["id"])
            if st["id"] in ids:
                self.error(sw, "two steps are called that")
            ids.add(st["id"])
            self.text(sw, st["text"], 90)
            k = st["kind"]
            keys = {"talk": ["npc"], "bring": ["npc", "item"], "kill": ["monster"], "reach": ["place"], "use": ["thing"]}.get(k)
            if keys is None:
                self.error(sw, "no step is called %s. There are: talk, bring, kill, reach, use" % k)
                continue
            missing = [x for x in keys if not st.get(x)]
            if missing:
                self.error(sw, "a %s step needs: %s" % (k, ", ".join(missing)))
                continue
            if not 1 <= st.get("count", 1) <= 1000:
                self.error(sw, "a count is 1 to 1000")
            if k in ("talk", "bring"):
                if st["npc"] not in s["npcs"]:
                    self.error(sw, "there is no npc " + st["npc"])
            if k == "bring":
                self.item(sw, st["item"])
            if k == "use" and not s["npcs"].get(st["thing"], {}).get("thing"):
                self.error(sw, 'there is no thing %s (an npc with "thing": true)' % st["thing"])
            if k == "reach" and st["place"] not in s["places"]:
                self.error(sw, "there is no place " + st["place"])
            if k == "kill":
                m = st["monster"]
                if m.startswith("race:"):
                    self.known(sw, "race", m[5:], self.n.races())
                elif m.endswith("*"):
                    if not NAME.match(m[:-1]):
                        self.error(sw, "not a monster's name: %r" % m)
                    elif self.n.monsters() is not None and not any(x.startswith(m[:-1]) for x in self.n.monsters()):
                        self.error(sw, "no monster's name begins with " + m[:-1])
                elif m != "any":
                    self.known(sw, "monster", m, self.n.monsters())
        for t in q.get("reward", []):
            try:
                e = W.reward(t)
            except W.Wrong as x:
                self.error(w + ", reward", str(x))
                continue
            if e["do"] == "give item":
                self.item(w + ", reward", e["name"])
            elif e["do"] == "give xp":
                self.skill(w + ", reward", e["name"])

    # ---- played

    def played(self):
        """Follows every state of the quests and notes. A quest's: its state, its step, and whether it was ever finished."""
        s = self.s
        quests = list(s["quests"])
        notes = sorted({W.effect(t)["name"] for n in s["npcs"].values() for li in n.get("lines", {}).values() for a in li.get("answers", []) for t in a.get("do", [])
                        if W.effect(t)["do"] in ("note", "forget")})
        at_q = {q: i for i, q in enumerate(quests)}
        at_n = {n: len(quests) + i for i, n in enumerate(notes)}
        own = lambda name: name.split(".", 1)[1] if name.startswith(s["story"] + ".") else name
        lines_seen, answers_seen = set(), set()
        asked = [(W.condition(t)) for n in s["npcs"].values() for li in n.get("lines", {}).values() for a in li.get("answers", []) for t in a.get("when", [])]
        asked += [W.condition(t) for n in s["npcs"].values() for e in n.get("start", []) for t in e.get("when", [])]
        for c in asked:
            if c["is"] == "note" and own(c["name"]) not in at_n and not c["not"] and "." not in own(c["name"]):
                self.error("note " + c["name"], "is asked for, and nothing makes it")

        def can_start(q, st):
            r = s["quests"][q].get("repeat", "once")
            state, _, _ = st
            if state in ("none", "failed"):
                return {True} if state == "none" or isinstance(r, str) else {True, False}
            if state == "active" or r == "once":
                return {False}
            return {True} if r == "always" else {True, False}

        def step_here(q, st, npc):
            if st[0] != "active":
                return None
            step = s["quests"][q]["steps"][st[1]]
            who = {"talk": step.get("npc"), "bring": step.get("npc"), "use": step.get("thing")}.get(step["kind"])
            return step if who == npc else None

        def may(text, now, npc):
            """The ways a condition can be: {True}, {False} or both."""
            c = W.condition(text)
            k, name = c["is"], own(c.get("name", ""))
            v = {True, False}
            if name in at_q and k in ("canstart", "state", "step", "ready"):
                st = now[at_q[name]]
                if k == "canstart":
                    v = can_start(name, st)
                elif k == "state":
                    v = {st[2]} if c["state"] == "done" else {st[0] == c["state"]}
                elif k == "step":
                    v = {st[0] == "active" and s["quests"][name]["steps"][st[1]]["id"] == c["step"]}
                else:
                    step = step_here(name, st, npc)
                    v = {False} if not step else {True, False} if step["kind"] == "bring" else {True}
            elif k == "note" and name in at_n:
                v = {now[at_n[name]]}
            elif k == "map" and s["npcs"][npc].get("at"):
                like = lambda m: m.lower().startswith(name[:-1].lower()) if name.endswith("*") else m.lower() == name.lower()
                v = {like(p["map"]) for p in s["npcs"][npc]["at"]}
            return {not x for x in v} if c["not"] else v

        def all_may(conditions, now, npc):
            ways = [may(t, now, npc) for t in conditions]
            return {True, False} if all(True in w for w in ways) and any(False in w for w in ways) else {True} if all(w == {True} for w in ways) else {False}

        def after(q, st, do, npc):
            """The quest's state once the word is done, None when it cannot be."""
            state, at, ever = st
            steps = s["quests"][q]["steps"]
            if do == "start":
                return ("active", 0, ever) if True in can_start(q, st) else None
            if state != "active":
                return None
            if do == "fail":
                return ("failed", 0, ever)
            if do == "finish":
                return ("done", 0, True)
            if do == "advance":
                step = step_here(q, st, npc)
                if not step or step["kind"] == "use":
                    return None
            return ("active", at + 1, ever) if at + 1 < len(steps) else ("done", 0, True)

        first = tuple([("none", 0, False)] * len(quests) + [False] * len(notes))
        seen, queue, leads = {first}, deque([first]), {}
        whole = True
        while queue:
            now = queue.popleft()
            nexts = set()
            for i, q in enumerate(quests):  # the world: a kill, a place, a thing
                if now[i][0] == "active":
                    step = s["quests"][q]["steps"][now[i][1]]
                    there = {"reach": s["places"], "use": s["npcs"]}.get(step["kind"])
                    if step["kind"] == "kill" or (there is not None and there[step.get("place") or step.get("thing")].get("at")):
                        nexts.add(now[:i] + (after(q, now[i], "world", None),) + now[i + 1:])
            for npc, n in s["npcs"].items():
                lines = n.get("lines", {})
                if not n.get("at"):
                    continue
                todo, done = [], set()
                for e in n.get("start", []):
                    ways = all_may(e.get("when", []), now, npc)
                    if True in ways:
                        todo.append((e["line"], now))
                    if ways == {True}:
                        break
                while todo:
                    li, here = todo.pop()
                    if (li, here) in done:
                        continue
                    done.add((li, here))
                    if here != now:  # it goes on from there when that state's turn comes; the line is seen in it
                        nexts.add(here)
                    lines_seen.add((npc, li))
                    for k, a in enumerate(lines[li].get("answers", [])):
                        if True not in all_may(a.get("when", []), here, npc):
                            continue
                        state, refused, fits = list(here), False, True
                        for t in a.get("do", []):
                            e = W.effect(t)
                            name = own(e["name"])
                            if e["do"] == "quest" and name in at_q:
                                v = after(name, here[at_q[name]], e["quest"], npc)
                                if v is None:
                                    fits = False
                                else:
                                    state[at_q[name]] = v
                                    step = step_here(name, here[at_q[name]], npc) if e["quest"] == "advance" else None
                                    refused |= bool(step and step["kind"] == "bring") or (e["quest"] == "start" and False in can_start(name, here[at_q[name]]))
                            elif e["do"] in ("note", "forget") and name in at_n:
                                state[at_n[name]] = e["do"] == "note"
                            else:
                                refused |= e["do"] in ("take item", "take credits", "give item", "store")
                        if not fits or refused:
                            todo.append((a.get("refused") or li, here))
                        if fits:
                            answers_seen.add((npc, li, k))
                            if a["to"] != "end":
                                todo.append((a["to"], tuple(state)))
                            else:
                                nexts.add(tuple(state))
            leads[now] = nexts
            for x in nexts:
                if x not in seen:
                    if len(seen) >= MOST_STATES:
                        whole = False
                        continue
                    seen.add(x)
                    queue.append(x)
        if not whole:
            self.warn("the story", "has more states than are played through here (%d): what cannot be reached is not told" % MOST_STATES)
            return

        for npc, n in s["npcs"].items():
            if not n.get("at"):
                continue
            for li, line in n.get("lines", {}).items():
                w = "npc %s, line %s" % (npc, li)
                if (npc, li) not in lines_seen:
                    self.error(w, "nobody can get to it")
                    continue
                for k, a in enumerate(line.get("answers", [])):
                    if (npc, li, k) not in answers_seen:
                        self.error("%s, answer %d" % (w, k + 1), "can never be given: its conditions, or the quests it changes, are never so")
        back = {}
        for a, nexts in leads.items():
            for b in nexts:
                back.setdefault(b, set()).add(a)
        for i, q in enumerate(quests):
            w = "quest " + q
            if not any(x[i][0] == "active" for x in seen):
                self.error(w, "nothing starts it (an answer with: quest %s start)" % q)
                continue
            good = {x for x in seen if x[i][0] == "done"}
            if not good:
                far = max(x[i][1] for x in seen if x[i][0] == "active")
                self.error(w, "cannot be finished: step %s is as far as it goes. %s" % (s["quests"][q]["steps"][far]["id"], self.how(q, far)))
                continue
            ends = good | {x for x in seen if x[i][0] == "failed"}
            todo = list(ends)
            while todo:
                for p in back.get(todo.pop(), ()):
                    if p not in ends:
                        ends.add(p)
                        todo.append(p)
            stuck = {x[i][1] for x in seen if x[i][0] == "active" and x not in ends}
            for at in sorted(stuck):
                self.error(w, "a player can be left at step %s with no way on. %s" % (s["quests"][q]["steps"][at]["id"], self.how(q, at)))

    def how(self, q, at):
        st = self.s["quests"][q]["steps"][at]
        if st["kind"] in ("talk", "bring"):
            return "It needs an answer of %s's with: quest %s advance" % (st["npc"], q)
        if st["kind"] == "kill":
            return "The kills are counted by themselves"
        return "%s must stand on a map (at)" % (st.get("place") or st.get("thing"))


def problems(s: dict, names: N.Names | None = None) -> list:
    c = Checker(s, names or N.Names())
    c.static()
    if not any(p.level == "error" for p in c.out):
        c.played()
    seen, out = set(), []
    for p in c.out:
        if str(p) not in seen:
            seen.add(str(p))
            out.append(p)
    return sorted(out, key=lambda p: p.level != "error")


def errors(found: list) -> list:
    return [p for p in found if p.level == "error"]
