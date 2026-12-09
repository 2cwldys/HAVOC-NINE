"""The sentences of words.py as patterns with blanks, for the Pick buttons, and the window's question boxes. What a sentence may be is words.py's and
check.py's to say: a pattern only writes one. ASCII only."""
from __future__ import annotations

import re
import tkinter as tk

from dm import words as W
from ui import theme as T
from ui.widgets import Drop, Field, button, label

CONDITIONS = [
    ("a quest can be started", "quest {quest} can start"), ("a quest is running", "quest {quest} running"), ("a quest has been done", "quest {quest} done"),
    ("a quest has failed", "quest {quest} failed"), ("a quest's step can be done here and now", "quest {quest} ready"), ("a quest is at a step", "quest {quest} at {step}"),
    ("the player carries an item", "item {item} >= {count}"), ("the player has credits", "credits >= {count}"), ("the player's level", "level >= {count}"),
    ("a skill of the player's", "skill {skill} >= {count}"), ("the player's class", "class {class}"), ("the player's job", "job {job}"), ("the player's team", "team {team}"),
    ("the player's faction", "faction {faction}"), ("the map", "map {map}"), ("the sort of server", "mode {mode}"), ("a note of the story's", "note {note}"),
]
EFFECTS = [
    ("start a quest", "quest {quest} start"), ("do the quest's talk or bring step", "quest {quest} advance"), ("finish a quest at once", "quest {quest} finish"),
    ("let a quest fail", "quest {quest} fail"), ("take credits", "take credits {count}"), ("take an item", "take item {item} {count}"),
    ("give credits", "give credits {count}"), ("give an item", "give item {item} {count}"), ("give experience", "give xp {skill} {count}"), ("make a note", "note {note}"),
    ("forget a note", "forget note {note}"), ("open a chest store", "open store {store}"), ("run an event of the NPC's script", "run event {event}"),
]
REWARDS = [("credits", "credits {count}"), ("an item", "item {item} {count}"), ("experience", "xp {skill} {count}")]
STOCK = [("an item", "{adventure item} {count}"), ("credits", "credits {count}")]
BLANKS = {"item": ["items", "arp items"], "adventure item": ["items"], "skill": ["skills"], "class": ["classes"], "job": ["jobs"], "team": ["teams"], "map": ["maps"],
          "mode": ["modes"]}


def blanks(pattern: str) -> list:
    return re.findall(r"\{([a-z ]+)\}", pattern)


def offers(blank: str, s: dict, names, quest: str = "") -> list:
    """What there is for a blank: names.py's lists, or the story's own parts."""
    if blank in BLANKS:
        return [row for what in BLANKS[blank] for row in names.list(what)]
    if blank == "quest":
        return list(s["quests"])
    if blank == "step":
        return [st["id"] for st in s["quests"].get(quest, {}).get("steps", [])]
    if blank == "store":
        return list(s["stores"])
    if blank == "note":
        return notes(s)
    return []


def notes(s: dict) -> list:
    found = {}
    for n in s["npcs"].values():
        sentences = [t for e in n.get("start", []) for t in e.get("when", [])]
        sentences += [t for x in n.get("lines", {}).values() for a in x.get("answers", []) for t in a.get("when", []) + a.get("do", [])]
        for t in sentences:
            m = re.match(r"(?:not |forget )?note (\w+)\Z", t)
            if m:
                found[m.group(1)] = None
    return list(found)


def name(row: str) -> str:
    """The name in a row of names.list, which has what players read behind it."""
    return row.split("  (")[0]


def quoted(word: str) -> str:
    return word if re.match(r"^[A-Za-z0-9_.:*/-]+\Z", word) else '"%s"' % word


def fill(pattern: str, have: dict) -> str:
    return re.sub(r"\{([a-z ]+)\}", lambda m: quoted(have.get(m.group(1), "").strip()), pattern)


def split(text: str) -> list:
    """The sentences of a field: ; stands between them, but not inside quotation marks."""
    out, row, inside = [], "", False
    for c in text:
        inside ^= c == '"'
        if c == ";" and not inside:
            out.append(row)
            row = ""
        else:
            row += c
    return [r.strip() for r in out + [row] if r.strip()]


def join(sentences: list) -> str:
    return "; ".join(sentences)


# ---- the boxes

class Box(tk.Toplevel):
    """A question over the window. ask() waits for it -> result, None when it was closed."""

    def __init__(self, app, title, wide, high):
        super().__init__(app.root, bg=T.BG)
        self.withdraw()
        self.app, self.result = app, None
        self.title(title)
        app.icon(self)
        self.resizable(False, False)
        root = app.root
        self.geometry("%dx%d+%d+%d" % (wide, high, root.winfo_rootx() + max(0, (root.winfo_width() - wide) // 2), root.winfo_rooty() + max(0, (root.winfo_height() - high) // 3)))
        self.wide, self.high = wide, high
        self.bind("<Escape>", lambda e: self.destroy())

    def buttons(self, words: list):
        """(text, command, style), right to left."""
        x = self.wide - 16
        for text, command, style in words:
            b = button(self, text, command, style)
            x -= b.wide
            b.place(x=x, y=self.high - 46, width=b.wide, height=31)
            x -= 8

    def done(self, result):
        self.result = result
        self.destroy()

    def ask(self):
        under, self.app.box = self.app.box, self
        self.transient(under or self.app.root)
        self.deiconify()
        self.wait_visibility()
        self.grab_set()
        self.wait_window()
        self.app.box = under
        if under and under.winfo_exists():
            under.grab_set()
        return self.result


class Which(Box):
    """Words, and buttons under them. result: the button's text."""

    def __init__(self, app, text, answers):
        rows = sum(1 + len(r) // 88 for r in text.splitlines())
        super().__init__(app, "H9 Dialog Maker", 640, min(560, 80 + max(2, rows) * 20))
        t = tk.Text(self, bg=T.BG, fg=T.TEXT, font=T.UI, bd=0, highlightthickness=0, wrap="word")
        t.insert("1.0", text)
        t.configure(state="disabled")
        t.place(x=16, y=14, width=self.wide - 32, height=self.high - 70)
        t.turn = lambda way: None
        self.buttons([(a, lambda a=a: self.done(a), "Accent.TButton" if i == 0 else "TButton") for i, a in enumerate(answers)])
        self.bind("<Return>", lambda e: self.done(answers[0]))
        self.focus_set()


class Ask(Box):
    """Fields to fill in. fields: (key, label, value, hint, choices or None); take(values) -> result, or ValueError."""

    def __init__(self, app, title, fields, take, yes="OK"):
        super().__init__(app, title, 560, 92 + len(fields) * 34)
        self.take, self.fields = take, {}
        for i, (key, words, value, hint, choices) in enumerate(fields):
            label(self, words, T.UI, T.MUTED).place(x=16, y=20 + i * 34)
            pick = callable(choices)
            f = Drop(self, value, choices) if choices and not pick else Field(self, value, hint=hint)
            f.place(x=130, y=16 + i * 34, width=332 if pick else 414, height=27)
            if pick:
                b = button(self, "Pick...", lambda f=f, choices=choices: choices(f))
                b.place(x=470, y=14 + i * 34, width=74, height=31)
            self.fields[key] = f
        self.said = label(self, "", T.SMALL, T.BAD, wraplength=370)
        self.said.place(x=16, y=self.high - 46)
        self.buttons([(yes, self.ok, "Accent.TButton"), ("Cancel", self.destroy, "TButton")])
        self.bind("<Return>", lambda e: self.ok())
        first = next(iter(self.fields.values()))
        first.focus_set()

    def ok(self):
        try:
            self.done(self.take({k: f.get() if isinstance(f, Drop) else f.value().strip() for k, f in self.fields.items()}))
        except ValueError as e:
            self.said.configure(text=str(e))


class Choose(Box):
    """One of many, found by typing a part of it."""

    def __init__(self, app, title, rows, note=""):
        super().__init__(app, title, 560, 520)
        self.rows, self.shown = rows, []
        self.find = Field(self, "", lambda text: self.show(), hint="type a part of the name")
        self.find.place(x=16, y=16, width=528, height=27)
        self.list = tk.Listbox(self, bg=T.SURFACE, fg=T.TEXT, font=T.UI, bd=4, relief="flat", highlightthickness=1, highlightbackground=T.LINE, highlightcolor=T.ACCENT2, activestyle="none",
                               selectbackground=T.ACCENT2, selectforeground=T.ON_ACCENT2, exportselection=False)
        self.list.turn = lambda way: None
        self.list.place(x=16, y=52, width=528, height=404 if not note else 368)
        if note:
            label(self, note, T.SMALL, T.MUTED, wraplength=528).place(x=16, y=426)
        self.list.bind("<Double-Button-1>", lambda e: self.ok())
        self.bind("<Return>", lambda e: self.ok())
        self.find.entry.bind("<Down>", lambda e: self.list.focus_set())
        self.buttons([("Choose", self.ok, "Accent.TButton"), ("Cancel", self.destroy, "TButton")])
        self.show()
        self.find.focus_set()

    def show(self):
        text = self.find.value().lower()
        self.shown = [r for r in self.rows if text in r.lower()]
        self.list.delete(0, "end")
        self.list.insert("end", *self.shown)
        if self.shown:
            self.list.selection_set(0)

    def ok(self):
        at = self.list.curselection()
        if at:
            self.done(name(self.shown[at[0]]))


class Sentences(Box):
    """The sentences of a field: what there is, and patterns to add one by. result: the list."""

    def __init__(self, app, title, patterns, sentences, parse, may_not=False):
        super().__init__(app, title, 760, 610)
        self.patterns, self.have, self.parse, self.may_not = patterns, list(sentences), parse, may_not
        label(self, "THERE IS", T.BOLD, T.ACCENT).place(x=16, y=12)
        self.there = self._list(16, 34, 728, 112)
        b = button(self, "Take out", self.take_out, "Small.TButton")
        b.place(x=744 - b.wide, y=152, width=b.wide, height=27)
        label(self, "ADD", T.BOLD, T.ACCENT).place(x=16, y=164)
        self.kinds = self._list(16, 186, 320, 360)
        self.kinds.insert("end", *[p[0] for p in patterns])
        self.kinds.bind("<<ListboxSelect>>", lambda e: self.kind())
        self.form = tk.Frame(self, bg=T.BG)
        self.form.place(x=352, y=186, width=392, height=360)
        self.fields = {}
        self.buttons([("Done", self.finish, "Accent.TButton"), ("Cancel", self.destroy, "TButton")])
        self.show()
        self.choose(0)

    def _list(self, x, y, w, h):
        box = tk.Listbox(self, bg=T.SURFACE, fg=T.TEXT, font=T.UI, bd=4, relief="flat", highlightthickness=1, highlightbackground=T.LINE, highlightcolor=T.ACCENT2, activestyle="none",
                         selectbackground=T.ACCENT2, selectforeground=T.ON_ACCENT2, exportselection=False)
        box.turn = lambda way: None
        box.place(x=x, y=y, width=w, height=h)
        return box

    def show(self):
        self.there.delete(0, "end")
        self.there.insert("end", *self.have)

    def take_out(self):
        for i in self.there.curselection():
            del self.have[i]
        self.show()

    def choose(self, i):
        self.kinds.selection_clear(0, "end")
        self.kinds.selection_set(i)
        self.kind()

    def kind(self):
        at = self.kinds.curselection()
        if not at:
            return
        self.pattern, self.fields = self.patterns[at[0]][1], {}
        for w in self.form.winfo_children():
            w.destroy()
        y = 0
        if self.may_not:
            self.sense = Drop(self.form, "it is so", ["it is so", "it is not so"], lambda v: self.look())
            self.sense.place(x=0, y=0, width=150, height=27)
            y = 36
        for blank in blanks(self.pattern):
            label(self.form, "how many" if blank == "count" else blank, T.UI, T.MUTED).place(x=0, y=y + 4)
            f = Field(self.form, "1" if blank == "count" else "", lambda text: self.look(True))
            pick = blank == "step" or bool(offers(blank, self.app.s, self.app.desk.names))
            f.place(x=110, y=y, width=200 if pick else 282, height=27)
            if pick:
                b = button(self.form, "Pick...", lambda blank=blank, f=f: self.pick(blank, f))
                b.place(x=318, y=y - 2, width=74, height=31)
                f.pick = b
            self.fields[blank] = f
            y += 34
        self.line = label(self.form, "", T.UI, T.TEXT, wraplength=392)
        self.line.place(x=0, y=y + 8)
        self.said = label(self.form, "", T.SMALL, T.BAD, wraplength=392)
        self.said.place(x=0, y=y + 52)
        b = button(self.form, "Add", self.add)
        b.place(x=0, y=y + 100, width=b.wide, height=31)
        self.look()

    def finish(self):
        """A sentence that was filled in and not added yet belongs to it."""
        if not self.begun or self.add():
            self.done(self.have)

    def pick(self, blank, f):
        got = self.app.choose("Pick a " + blank, offers(blank, self.app.s, self.app.desk.names, self.fields["quest"].value() if "quest" in self.fields else ""))
        if got:
            f.put(got)

    def sentence(self, empty=""):
        text = fill(self.pattern, {k: f.value().strip() or empty for k, f in self.fields.items()})
        return ("not " if self.may_not and self.sense.get() == "it is not so" else "") + text

    def look(self, begun=False):
        self.begun = begun
        if hasattr(self, "line") and self.line.winfo_exists():
            self.line.configure(text=self.sentence("..."))
            self.said.configure(text="")

    def add(self) -> bool:
        empty = [k for k, f in self.fields.items() if not f.value().strip()]
        try:
            if empty:
                raise W.Wrong("%s is empty" % empty[0])
            self.parse(self.sentence())
        except ValueError as e:
            self.said.configure(text=str(e))
            return False
        self.have.append(self.sentence())
        self.begun = False
        self.show()
        return True
