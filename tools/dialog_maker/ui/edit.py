"""The middle of the window: the editor of the selected part. Each field writes straight into the story's source (dm/story.py's form) and tells the
window, which checks it. ASCII only."""
from __future__ import annotations

import tkinter as tk

from dm import fit
from dm import story as S
from dm import words as W
from ui import pick
from ui import theme as T
from ui.widgets import Drop, Field, Scroll, button, label, link

WHO = {"talk": "npc", "bring": "npc", "kill": "monster", "reach": "place", "use": "thing"}
KINDS = {"talk": "talk to an NPC", "bring": "bring items to an NPC", "kill": "kill monsters", "reach": "reach a place", "use": "use a thing"}


def number(text: str):
    try:
        v = float(text)
    except ValueError:
        raise ValueError("a number is needed, not %r" % text)
    if v != v or abs(v) > 1e9:
        raise ValueError("a number is needed, not %r" % text)
    return int(v) if v == int(v) else v


def whole(text: str) -> int:
    if not text.strip().isdigit():
        raise ValueError("a whole number is needed, not %r" % text)
    return int(text)


class Editor(tk.Frame):
    """The frame is 586 wide or more: the parts are 571, and a page's bar stands in the rest."""

    def __init__(self, app, master, path):
        super().__init__(master, bg=T.BG)
        self.app, self.s, self.path, self.page, self.cards, self.fields = app, app.s, path, None, [], {}
        kind = path[2] if path[2:3] in (("line",), ("start",)) else path[0] if path else "story"
        getattr(self, "edit_" + kind)()

    # ---- the pieces

    def head(self, title, side=""):
        label(self, title.upper(), T.BOLD, T.ACCENT).place(x=0, y=8)
        label(self, side, T.SMALL, T.MUTED).place(relx=1, x=-15, y=10, anchor="ne")

    def section(self, title, y):
        label(self, title, T.BOLD, T.ACCENT).place(x=0, y=y)

    def setter(self, d, key, make=str, empty=False, after=None):
        """Writes a field's text into d[key]; an empty one takes the key out (empty: keeps it). What the form does not take is not kept."""
        def put(text):
            had, old = key in d, d.get(key)
            if text.strip() or empty:
                d[key] = make(text)
            else:
                d.pop(key, None)
            try:
                S.form(self.s)
            except ValueError:
                d.pop(key, None)
                if had:
                    d[key] = old
                raise
            self.app.changed()
            if after:
                after()
        return put

    def field(self, master, name, value, put, hint=""):
        f = Field(master, value, put, hint, self.app.unread)
        f.called = name
        self.fields[name] = f
        return f

    def row(self, y, words, name, value, put, hint="", choose=None, left=90):
        """A label, a field as wide as the page, and a Pick button when there is something to pick from."""
        label(self, words, T.UI, T.MUTED).place(x=0, y=y + 3)
        f = self.field(self, name, value, put, hint)
        f.place(x=left, y=y, relwidth=1, width=-(left + 15 + (86 if choose else 0)), height=27)
        if choose:
            b = button(self, "Pick...", lambda: choose(f))
            b.place(relx=1, x=-(15 + 79), y=y - 2, width=63, height=31)
            f.pick = b
        return f

    def pages(self, y, add, command):
        """The place of the cards, and the button under it that adds one."""
        self.page = Scroll(self)
        self.page.place(x=0, y=y, relwidth=1, relheight=1, height=-(y + 40))
        self.add = button(self, add, command)
        self.add.place(x=0, rely=1, y=-36, width=self.add.wide, height=31)

    def card(self, high, k, items, base=None):
        """base: the path of its list, when its parts have an order."""
        c = tk.Frame(self.page.inner, bg=T.BG, highlightthickness=1, highlightbackground=T.LINE, highlightcolor=T.LINE, height=high)
        c.pack(fill="x", pady=(0, 5))
        label(c, str(k + 1), T.BOLD, T.ACCENT).place(x=9, y=8)

        def move(way):
            if 0 <= k + way < len(items):
                items[k], items[k + way] = items[k + way], items[k]
                self.app.changed()
                self.app.select(base + (k + way,))

        def gone():
            del items[k]
            self.app.changed()
            self.app.select(base if base and base[2] != "step" else self.path[:2])
        if base:
            c.up = link(c, "up", lambda: move(-1))
            c.up.place(relx=1, x=-75, y=9)
            c.down = link(c, "down", lambda: move(1))
            c.down.place(relx=1, x=-53, y=9)
        c.gone = link(c, "x", gone, T.UI, T.BAD)
        c.gone.place(relx=1, x=-18, y=7)
        self.cards.append(c)
        return c

    def sentences(self, c, y, words, d, key, patterns, parse, hint, title, left=111, may_not=False):
        """A field of sentences with ; between them, and Pick for writing them by pattern."""
        label(c, words, T.SMALL, T.MUTED).place(x=31, y=y + 3)
        name = "%s %d" % (key, len(self.cards))
        f = self.field(c, name, pick.join(d.get(key, [])), self.setter(d, key, pick.split), hint)
        f.place(x=left, y=y, relwidth=1, width=-(left + 85), height=27)
        f.pick = button(c, "Pick...", lambda: self.pick(f, title, patterns, parse, may_not))
        f.pick.place(relx=1, x=-78, y=y - 2, width=63, height=31)
        return f

    def pick(self, f, title, patterns, parse, may_not=False):
        got = self.app.sentences(title, patterns, pick.split(f.value()), parse, may_not)
        if got is not None:
            f.put(pick.join(got))

    # ---- a line and its answers

    def edit_line(self):
        _, npc, _, li = self.path[:4]
        n = self.s["npcs"][npc]
        line = n["lines"][li]
        self.head("%s says" % (n["name"] or npc), "line: " + li)
        self.say = t = tk.Text(self, font=T.UI, bg=T.SURFACE, fg=T.TEXT, insertbackground=T.ACCENT, selectbackground=T.ACCENT2, selectforeground=T.ON_ACCENT2, bd=0, padx=7, pady=3,
                               highlightthickness=1, highlightbackground=T.LINE, highlightcolor=T.ACCENT2, wrap="word", undo=True)
        t.turn = lambda way: None
        t.insert("1.0", line["say"])
        t.edit_reset()
        t.edit_modified(False)
        t.place(x=0, y=30, relwidth=1, width=-15, height=63)
        t.bind("<Return>", lambda e: "break")
        t.bind("<Tab>", lambda e: (t.tk_focusNext().focus_set(), "break")[1])
        t.bind("<<Modified>>", lambda e: self._said(line))
        self.count = label(self, "", T.SMALL, T.GOOD)
        self.count.place(relx=1, x=-15, y=95, anchor="ne")
        self._count(line["say"])
        label(self, "Sound", T.UI, T.MUTED).place(x=0, y=120)
        f = self.field(self, "sound", line.get("sound", ""), self.setter(line, "sound", str.strip), "none, spoken live")
        f.place(x=52, y=117, relwidth=1, width=-(52 + 15 + 86), height=27)
        f.pick = button(self, "Pick...", lambda f=f: self.pick_sound(f))
        f.pick.place(relx=1, x=-94, y=115, width=63, height=31)
        self.section("ANSWERS", 150)

        def more():
            line.setdefault("answers", []).append({"say": "", "to": "end"})
            self.app.changed()
            self.app.select(self.path[:4] + (len(line["answers"]) - 1,))
            self.app.editor.fields["say %d" % len(line["answers"])].focus_set()
        self.pages(170, "+ Answer", more)
        ids = list(n["lines"])
        for k, a in enumerate(line.get("answers", [])):
            c = self.card(139, k, line["answers"], self.path[:4])
            f = self.field(c, "say %d" % (k + 1), a["say"], self.setter(a, "say", empty=True))
            f.place(x=31, y=6, relwidth=1, width=-(31 + 85), height=27)
            self.sentences(c, 38, "shown when", a, "when", pick.CONDITIONS, W.condition, "always", "The answer is shown when all of this is so", may_not=True)
            self.sentences(c, 70, "then do", a, "do", pick.EFFECTS, W.effect, "nothing", "When the answer is given: all of it, or nothing")
            label(c, "goes to", T.SMALL, T.MUTED).place(x=31, y=105)
            self.drop(c, "to %d" % (k + 1), a.get("to", ""), ids + ["end"], self.setter(a, "to")).place(x=111, y=102, relwidth=0.5, width=-134, height=27)
            label(c, "if it cannot", T.SMALL, T.MUTED).place(relx=0.5, x=-10, y=105)
            self.drop(c, "refused %d" % (k + 1), a.get("refused", "this line"), ["this line"] + ids, lambda v, a=a: self.setter(a, "refused")("" if v == "this line" else v), "this line").place(
                relx=0.5, x=66, y=102, relwidth=0.5, width=-(66 + 85), height=27)

    def drop(self, master, name, value, values, put, muted=""):
        d = Drop(master, value, values, put, muted)
        self.fields[name] = d
        return d

    def _said(self, line):
        if not self.say.edit_modified():
            return
        self.say.edit_modified(False)
        text = self.say.get("1.0", "end-1c").replace("\n", " ")
        if text != line["say"]:
            line["say"] = text
            self._count(text)
            self.app.changed()

    def _count(self, text):
        rows = len(fit.rows(text))
        self.count.configure(text="%d of %d characters, %d of %d rows" % (len(text), fit.TEXT, rows, fit.ROWS), fg=T.BAD if len(text) > fit.TEXT or rows > fit.ROWS else T.GOOD)

    def pick_sound(self, f):
        got = self.app.choose("Pick a recorded sound", self.app.desk.names.sounds(),
                              "The .wav files (mono) beside the stories, in %s, and then those of the game. Build and Install copy a file from beside the stories. An empty Sound is spoken live." % (
                                  self.app.desk.names.beside))
        if got:
            f.put(got)

    # ---- what an NPC begins with

    def edit_start(self):
        n = self.s["npcs"][self.path[1]]
        self.head("%s begins with" % (n["name"] or self.path[1]), "npc: " + self.path[1])
        label(self, "The first one whose conditions hold is said. Let the last one have none.", T.SMALL, T.MUTED).place(x=0, y=32)
        ids = list(n.get("lines", {}))

        def more():
            if not ids:
                return self.app.status("The NPC has no line yet: + Line makes one.")
            n.setdefault("start", []).append({"line": ids[0]})
            self.app.changed()
            self.app.select(("npc", self.path[1], "start", len(n["start"]) - 1))
        self.pages(54, "+ Beginning", more)
        for k, e in enumerate(n.get("start", [])):
            c = self.card(75, k, n["start"], self.path[:3])
            label(c, "says", T.SMALL, T.MUTED).place(x=31, y=10)
            self.drop(c, "line %d" % (k + 1), e["line"], ids, self.setter(e, "line", empty=True)).place(x=111, y=6, width=240, height=27)
            self.sentences(c, 38, "when", e, "when", pick.CONDITIONS, W.condition, "always", "The NPC begins with this line when all of this is so", may_not=True)

    # ---- an NPC or a thing

    def edit_npc(self):
        i = self.path[1]
        n, names = self.s["npcs"][i], self.app.desk.names
        self.head(n["name"] or i, "npc: " + i)
        self.row(30, "Name", "name", n["name"], self.setter(n, "name", empty=True))
        self.row(64, "Model", "model", n.get("model", ""), self.setter(n, "model", str.strip), "none", self.app.picker("Pick a model", lambda: names.list("models")))
        self.row(98, "Animation", "idle", n.get("idle", ""), self.setter(n, "idle", str.strip), "the model's own way of standing",
                 self.app.picker("Pick an animation", lambda: names.sequences(n.get("model", "")) or []))
        self.row(132, "Voice", "voice", n.get("voice", ""), self.setter(n, "voice", str.strip), "none chosen", self.app.picker("Pick a voice", lambda: names.list("voices")))
        label(self, "It is", T.UI, T.MUTED).place(x=0, y=169)

        def sort(v):
            self.setter(n, "thing", lambda t: True)("x" if v == "a thing to use" else "")
            self.app.select(self.path)
        self.drop(self, "thing", "a thing to use" if n.get("thing") else "an NPC to talk to", ["an NPC to talk to", "a thing to use"], sort).place(x=90, y=166, width=170, height=27)
        for x, words, key in ((290, "Width", "width"), (420, "Height", "height")):
            label(self, words, T.UI, T.MUTED).place(x=x, y=169)
            self.field(self, key, str(n.get(key, "")), self.setter(n, key, whole), "").place(x=x + 50, y=166, width=60, height=27)
        self.row(200, "Scripts", "include", pick.join(n.get("include", [])), self.setter(n, "include", pick.split), "none of your own")
        self.spots(n, "STANDS AT", 236, "yaw", {"yaw": 0})

    def spots(self, d, title, y, last, first):
        self.section(title, y)
        label(self, "msscript_story here PLAYER on the server's console says where a player stands.", T.SMALL, T.MUTED).place(relx=1, x=-15, y=y + 2, anchor="ne")

        def more():
            got = self.app.choose("On which map", self.app.desk.names.list("maps"))
            if got:
                d.setdefault("at", []).append(dict({"map": got, "x": 0, "y": 0, "z": 0}, **first))
                self.app.changed()
                self.app.select(self.path[:2])
        self.pages(y + 20, "+ Map", more)
        for k, a in enumerate(d.get("at", [])):
            c = self.card(75, k, d["at"])
            label(c, "map", T.SMALL, T.MUTED).place(x=31, y=10)
            f = self.field(c, "map %d" % (k + 1), a["map"], self.setter(a, "map", str.strip, True))
            f.place(x=111, y=6, relwidth=1, width=-(111 + 85 + 26), height=27)
            f.pick = button(c, "Pick...", lambda f=f: self.app.picker("On which map", lambda: self.app.desk.names.list("maps"))(f))
            f.pick.place(relx=1, x=-104, y=4, width=63, height=31)
            for j, key in enumerate(("x", "y", "z", last)):
                label(c, key, T.SMALL, T.MUTED).place(x=31 + j * 125, y=42)
                self.field(c, "%s %d" % (key, k + 1), "%g" % a.get(key, 0) if abs(a.get(key, 0)) < 1e5 else str(a[key]), self.setter(a, key, number, True)).place(
                    x=(48 if j < 3 else 78) + j * 125, y=38, width=76, height=27)

    # ---- the rest

    def edit_quest(self):
        i = self.path[1]
        q, names = self.s["quests"][i], self.app.desk.names
        self.head(q["title"] or i, "quest: " + i)
        self.row(30, "Title", "title", q["title"], self.setter(q, "title", empty=True))
        label(self, "Can be done", T.UI, T.MUTED).place(x=0, y=67)
        r = q.get("repeat", "once")
        wait = self.field(self, "wait", str(r) if isinstance(r, int) else "", self.setter(q, "repeat", whole, True))

        def often(v):
            self.setter(q, "repeat", lambda t: 600 if v == "again after" else v)(v)
            self.app.select(self.path)
        self.drop(self, "repeat", r if isinstance(r, str) else "again after", ["once", "always", "again after"], often).place(x=90, y=64, width=130, height=27)
        if isinstance(r, int):
            wait.place(x=232, y=64, width=80, height=27)
            label(self, "seconds of real time", T.UI, T.MUTED).place(x=322, y=67)
        self.row(98, "Reward", "reward", pick.join(q.get("reward", [])), self.setter(q, "reward", pick.split), "none",
                 lambda f: self.pick(f, "Paid after the last step", pick.REWARDS, W.reward))
        self.section("STEPS", 134)

        def more():
            def take(v):
                if v["id"] in [st["id"] for st in q.get("steps", [])]:
                    raise ValueError("There is a step %s already." % v["id"])
                return S.good_id(v["id"], "a step's name"), v["kind"], v["text"]
            kinds = list(KINDS.values())
            got = self.app.ask("A step of the quest", [("id", "Short name", "", "small letters, digits and _", None), ("kind", "What to do", kinds[0], "", kinds),
                                                       ("text", "Text", "", "what the objective panel says", None)], take)
            if got:
                q.setdefault("steps", []).append({"id": got[0], "kind": next(k for k, v in KINDS.items() if v == got[1]), "text": got[2]})
                self.app.changed()
                self.app.select(("quest", i, "step", len(q["steps"]) - 1))
        self.pages(154, "+ Step", more)
        npcs = [k for k, n in self.s["npcs"].items() if not n.get("thing")]
        things = [k for k, n in self.s["npcs"].items() if n.get("thing")]
        for k, st in enumerate(q.get("steps", [])):
            kind = st["kind"]
            c = self.card(139 if kind == "bring" else 107, k, q["steps"], ("quest", i, "step"))
            self.field(c, "text %d" % (k + 1), st["text"], self.setter(st, "text", empty=True), "what the objective panel says").place(x=31, y=6, relwidth=1, width=-(31 + 85), height=27)
            label(c, "step: " + st["id"], T.SMALL, T.MUTED).place(relx=1, x=-85, y=41, anchor="ne")
            label(c, "what to do", T.SMALL, T.MUTED).place(x=31, y=41)

            def turn(v, st=st, k=k):
                st["kind"] = next(x for x, words in KINDS.items() if words == v)
                for key in ("npc", "thing", "place", "monster"):
                    if key != WHO[st["kind"]]:
                        st.pop(key, None)
                if st["kind"] != "bring":
                    st.pop("item", None)
                if st["kind"] not in ("bring", "kill"):
                    st.pop("count", None)
                self.app.changed()
                self.app.select(("quest", i, "step", k))
            self.drop(c, "kind %d" % (k + 1), KINDS.get(kind, kind), list(KINDS.values()), turn).place(x=111, y=38, width=190, height=27)
            who = WHO.get(kind)
            if who:
                label(c, who, T.SMALL, T.MUTED).place(x=31, y=73)
            if who == "monster":
                f = self.field(c, "who %d" % (k + 1), st.get(who, ""), self.setter(st, who, str.strip), "any, race:RACE or monsters/NAME")
                f.place(x=111, y=70, width=230, height=27)
                f.pick = button(c, "Pick...", lambda f=f: self.app.picker("Pick what to kill", lambda: names.list("monsters"))(f))
                f.pick.place(x=349, y=68, width=63, height=31)
            elif who:
                self.drop(c, "who %d" % (k + 1), st.get(who, ""), {"npc": npcs, "thing": things, "place": list(self.s["places"])}[who], self.setter(st, who)).place(x=111, y=70, width=190, height=27)
            if kind in ("bring", "kill"):
                x = 424 if kind == "kill" else 315
                label(c, "how many", T.SMALL, T.MUTED).place(x=x, y=73)
                self.field(c, "count %d" % (k + 1), str(st.get("count", "")), self.setter(st, "count", whole), "1").place(x=x + 60, y=70, width=60, height=27)
            if kind == "bring":
                label(c, "item", T.SMALL, T.MUTED).place(x=31, y=105)
                f = self.field(c, "item %d" % (k + 1), st.get("item", ""), self.setter(st, "item", str.strip))
                f.place(x=111, y=102, relwidth=1, width=-(111 + 85), height=27)
                f.pick = button(c, "Pick...", lambda f=f: self.app.picker("Pick an item", lambda: pick.offers("item", self.s, names))(f))
                f.pick.place(relx=1, x=-78, y=100, width=63, height=31)

    def edit_place(self):
        p = self.s["places"][self.path[1]]
        self.head(p["name"] or self.path[1], "place: " + self.path[1])
        self.row(30, "Name", "name", p["name"], self.setter(p, "name", empty=True))
        self.spots(p, "IS AT", 68, "radius", {"radius": 96})

    def edit_store(self):
        t = self.s["stores"][self.path[1]]
        self.head("Store " + self.path[1], "store: " + self.path[1])
        self.row(30, "Holds", "items", pick.join(t.get("items", [])), self.setter(t, "items", pick.split), "nothing", lambda f: self.pick(f, "What the chest holds", pick.STOCK, W.stock))
        label(self, "Filled again after", T.UI, T.MUTED).place(x=0, y=67)
        self.field(self, "wait", str(t.get("wait", "")), self.setter(t, "wait", whole), "86400").place(x=126, y=64, width=90, height=27)
        label(self, "seconds of real time, for each character", T.UI, T.MUTED).place(x=226, y=67)
        label(self, "An answer opens it: then do, open store %s." % self.path[1], T.SMALL, T.MUTED).place(x=0, y=100)

    def edit_story(self):
        self.head("The story", "story: " + self.s["story"])
        self.row(30, "Title", "title", self.s["title"], self.setter(self.s, "title", empty=True))
        self.row(64, "Note", "about", self.s.get("about", ""), self.setter(self.s, "about"), "for its makers; the game does not show it")
        label(self, "Click a part at the left to edit it. + NPC, + Quest, + Place and + Store begin a new one, + Line adds a line to the selected NPC.", T.SMALL, T.MUTED,
              wraplength=560).place(x=0, y=104)

