"""The right side of the window: the open line as the game shows it, and the story played through. Both ask dm/play.py, the dry run, and have no
rules of their own. ASCII only."""
from __future__ import annotations

import copy
import re
import tkinter as tk

from dm import fit
from dm import play as P
from dm import words as W
from ui import pick
from ui import theme as T
from ui.tree import stock
from ui.widgets import button, label

SCALE = 366 / fit.IN  # the pixels of a unit of the game's window
GAME = ("Arial", -round(fit.EM * SCALE))


def unmet(text: str, names) -> str:
    """Why a condition does not hold, in words."""
    try:
        c = W.condition(text)
    except W.Wrong as e:
        return str(e)
    k, name, n = c["is"], c.get("name", ""), c.get("count", 1)
    no, yes = {
        "canstart": ("the %s cannot start now" % name, "the %s can start" % name),
        "ready": ("the %s has no step to do here now" % name, "the %s has a step to do here" % name),
        "state": ("the %s is not %s" % (name, {"active": "running"}.get(c.get("state"), c.get("state"))), "the %s is %s" % (name, {"active": "running"}.get(c.get("state"), c.get("state")))),
        "step": ("the %s is not at %s" % (name, c.get("step")), "the %s is at %s" % (name, c.get("step"))),
        "item": ("fewer than %d x %s" % (n, names.item_name(name)), "has %d x %s" % (n, names.item_name(name))),
        "credits": ("fewer than %d credits" % n, "has %d credits" % n),
        "level": ("the level is below %d" % n, "the level is %d or more" % n),
        "skill": ("%s is below %d" % (name, n), "%s is %d or more" % (name, n)),
        "note": ("there is no note %s" % name, "there is the note %s" % name),
    }.get(k, ("the %s is not %s" % (k, name), "the %s is %s" % (k, name)))
    return yes if c["not"] else no


def shown(s: dict, names, character, npc: str, line: str) -> tuple:
    """The line's answers for the character: those shown, and (answer, why) of those not shown. The story may have errors."""
    s = dict(s, quests={i: dict(q, reward=[], steps=[dict({"item": "", "npc": "", "thing": ""}, **st) for st in q.get("steps", [])] or [{"id": "", "kind": "", "text": ""}])
                        for i, q in s["quests"].items()})
    p = P.Play(s, names, character)
    p.npc = npc
    on, off = [], []
    for a in s["npcs"][npc]["lines"][line].get("answers", []):
        why = None
        for t in a.get("when", []):
            try:
                held = p.holds(t)
            except ValueError:
                held = False
            if not held:
                why = unmet(t, names)
                break
        off.append((a["say"], why)) if why else on.append(a["say"])
    return on, off


class Stage:
    def __init__(self, app, master):
        self.app, self.play, self.old = app, None, False
        self.have = self.first_character()
        label(master, "IN THE GAME", T.BOLD, T.ACCENT).place(x=0, y=8)
        self.game = tk.Canvas(master, bg="#0B0710", highlightthickness=1, highlightbackground="#6b3f86", bd=0, yscrollincrement=12)
        self.game.turn = lambda way: self.game.yview_scroll(way * 2, "units") if self.tall > self.game.winfo_height() else None
        self.tall = 0
        self.under = tk.Frame(master, bg=T.BG)
        label(self.under, "PLAY IT THROUGH", T.BOLD, T.ACCENT).place(x=0, y=0)
        label(self.under, "Pretend character", T.SMALL, T.MUTED).place(x=0, y=27)
        self.who = button(self.under, "", self.change_character)
        self.log = tk.Text(self.under, bg=T.SURFACE, fg=T.TEXT, font=T.UI, bd=0, padx=9, pady=6, highlightthickness=1, highlightbackground=T.LINE, highlightcolor=T.LINE, wrap="word",
                           state="disabled", cursor="arrow", spacing1=1, spacing3=1, selectbackground=T.RAISED)
        self.log.turn = lambda way: None
        self.log.place(x=0, y=60, relwidth=1, relheight=1, height=-142)
        for tag, ink in (("did", T.ACCENT), ("says", T.TEXT), ("answer", T.MUTED), ("old", T.MUTED), ("good", T.GOOD), ("told", T.WARN), ("bad", T.BAD), ("quiet", T.MUTED)):
            self.log.tag_configure(tag, foreground=ink)
        for tag in ("answer", "old"):
            self.log.tag_configure(tag, lmargin1=12, lmargin2=28)
        self.log.tag_bind("answer", "<Enter>", lambda e: self.log.configure(cursor="hand2"))
        self.log.tag_bind("answer", "<Leave>", lambda e: self.log.configure(cursor="arrow"))
        x, self.buttons = 0, {}
        for text, command in (("Talk to", self.talk), ("Use", self.use), ("Kill", self.kill), ("Reach", self.reach), ("Give", self.give), ("Again", self.again)):
            b = self.buttons[text] = button(self.under, text, command)
            b.place(x=x, rely=1, y=-74, width=b.wide, height=31)
            x += b.wide + 4
        self.hint = label(self.under, "Click an answer to give it.", T.SMALL, T.MUTED)
        self.hint.place(x=0, rely=1, y=-33)
        self.name_character()

    # ---- the line as the game shows it

    def character(self):
        return self.play.c if self.play else P.Character(**self.have)

    def show(self, npc=None, line=None):
        c, y = self.game, 9
        c.delete("all")
        if npc:
            s, n = self.app.s, self.app.s["npcs"][npc]
            on, off = shown(s, self.app.desk.names, copy.deepcopy(self.character()), npc, line)
            c.create_text(15, y, text=n["name"], anchor="nw", font=T.BOLD, fill="#FFB38F")
            y = 36
            for row in fit.rows(n["lines"][line]["say"]):
                c.create_text(15, y, text=row, anchor="nw", font=GAME, fill=T.TEXT)
                y += 17
            y += 13
            for i, a in enumerate(on[:fit.ANSWERS], 1):
                c.create_rectangle(15, y, 381, y + 22, fill="#241030", outline="#4a2a5e")
                c.create_text(198, y + 11, text="%d. %s" % (i, a), font=GAME, fill=T.TEXT)
                y += 28
            y += 7
            off += [(a, "only %d fit" % fit.ANSWERS) for a in on[fit.ANSWERS:]]
            for a, why in off:
                t = c.create_text(15, y, text="Not shown now: %s (%s)" % (a, why), anchor="nw", font=T.SMALL, fill=T.MUTED, width=366)
                y = c.bbox(t)[3] + 3
            if not on:
                c.create_text(15, y, text="No answer is shown: the player can only close the window.", anchor="nw", font=T.SMALL, fill=T.MUTED, width=366)
                y += 20
        else:
            c.create_text(15, y + 2, text="Select a line of an NPC to see its window.", anchor="nw", font=T.SMALL, fill=T.MUTED)
        self.tall = y + 8
        c.configure(scrollregion=(0, 0, 397, self.tall))
        c.yview_moveto(0)
        high = max(177, min(self.tall + 2, 177 + max(0, self.app.root.winfo_height() - 760)))
        c.place(x=0, y=30, relwidth=1, height=high)
        self.under.place(x=0, y=30 + high + 13, relwidth=1, relheight=1, height=-(43 + high))

    # ---- played

    def first_character(self) -> dict:
        """On an adventure map of the story's when it has one, else on its first map."""
        maps = [a["map"] for n in self.app.s["npcs"].values() for a in n.get("at", [])] if self.app.s else []
        on = next((m for m in maps if m.startswith("adv_")), maps[0] if maps else "")
        return {"credits": 0, "map": on, "mode": "roleplay" if "tsrp" in on else "adventure"} if on else {"credits": 0}

    def name_character(self):
        h = self.have
        items = sum(h.get("items", {}).values())
        text = "%d credits, %s, %s ..." % (h.get("credits", 0), "no items" if not items else "%d item%s" % (items, "" if items == 1 else "s"), h.get("map") or "no map")
        b = button(self.under, text, self.change_character)
        self.who.destroy()
        self.who = b
        b.place(x=110, y=20, width=min(b.wide, 289), height=31)

    def reset(self):
        """For another story."""
        self.have = self.first_character()
        self.name_character()
        self.clear()

    def clear(self):
        self.play, self.old = None, False
        self.log.configure(state="normal")
        self.log.delete("1.0", "end")
        self.log.configure(state="disabled")
        self.hint.configure(text="Click an answer to give it.")

    def put(self, text, tag, answer=0):
        self.log.configure(state="normal")
        if self.log.index("end-1c") != "1.0":
            self.log.insert("end", "\n")
        start = self.log.index("end-1c")
        self.log.insert("end", text, (tag,))
        if answer:
            name = "answer%d" % answer
            self.log.tag_add(name, start, "end-1c")
            self.log.tag_bind(name, "<Button-1>", lambda e: self.do("answer %d" % answer, "%d" % answer))
        self.log.configure(state="disabled")
        self.log.see("end")

    def changed(self):
        if self.play and not self.old:
            self.old = True
            self.hint.configure(text="The story was changed since. Again plays it as it is now.")

    def begin(self) -> bool:
        if self.play:
            return True
        wrong = self.app.errors()
        if wrong:
            self.put("The story has errors, so it cannot be played: see CHECK.", "bad")
            return False
        self.play, self.old = P.Play(copy.deepcopy(self.app.s), self.app.desk.names, P.Character(**self.have)), False
        return True

    def do(self, command: str, said: str):
        """One command of the dry run, its rows in the window's words."""
        if not self.begin():
            return
        self.log.configure(state="normal")
        for i in range(1, 10):
            spans = self.log.tag_ranges("answer%d" % i)
            for a, b in zip(spans[::2], spans[1::2]):
                self.log.tag_remove("answer", a, b)
                self.log.tag_add("old", a, b)
            self.log.tag_delete("answer%d" % i)
        self.log.configure(state="disabled", cursor="arrow")
        self.put("> " + said, "did")
        for row in self.play.command(command)[1:]:
            self.say(re.sub(r"^TALK ", "", row))
        self.app.preview()

    def say(self, row: str):
        s = self.play.s
        m = re.match(r"  (\d+)\. ", row)
        if m:
            return self.put(row.strip(), "answer", int(m.group(1)))
        kind, _, rest = row.partition(": ")
        if kind.startswith("page "):
            name = next((n["name"] for n in s["npcs"].values() if row.startswith("page %s: " % n["name"])), kind[5:])
            return self.put(row[len("page %s: " % name):], "says")
        if row.startswith("  sound "):
            return self.put("(recorded: %s)" % row[8:], "quiet")
        if kind == "quest new":
            first = any(rest == "%s: %s" % (q["title"], q["steps"][0]["text"]) for q in s["quests"].values())
            text = next((st["text"] for q in s["quests"].values() for st in q["steps"] if rest == "%s: %s" % (q["title"], st["text"])), rest)
            return self.put(("New quest: " if first else "Next: ") + text, "good")
        if kind in ("quest step", "quest done"):
            return self.put(("Done: " if kind == "quest done" else "") + rest, "good")
        if kind == "quest failed":
            return self.put("Failed: " + rest, "bad")
        if kind == "told":
            return self.put(rest, "told")
        if row == "closed":
            return self.put("The conversation ends.", "quiet")
        if row.startswith("gets "):
            return self.put("Gets %s." % row[5:], "quiet")
        m = re.match(r"msscript: talk\.store \w+\.(\w+):", row)
        if m:
            items = s["stores"].get(m.group(1), {}).get("items", [])
            return self.put("The chest opens: %s. (Give puts them into the bag.)" % ", ".join(stock(t, self.app.desk.names) for t in items), "good")
        self.put(row, "quiet")

    def again(self):
        self.clear()
        self.app.preview()

    def _one(self, what, rows, empty):
        """rows: (id, name). One is taken at once, of several one is picked."""
        if not rows:
            self.app.status(empty)
            return None
        if len(rows) == 1:
            return rows[0]
        got = self.app.choose(what, ["%s  (%s)" % r for r in rows])
        return next((r for r in rows if r[0] == got), None)

    def _story(self):
        return self.play.s if self.play else self.app.s

    def talk(self):
        r = self._one("Talk to", [(i, n["name"]) for i, n in self._story()["npcs"].items() if not n.get("thing")], "There is no NPC yet.")
        if r:
            self.do("use " + r[0], "use " + r[1])

    def use(self):
        r = self._one("Use", [(i, n["name"]) for i, n in self._story()["npcs"].items() if n.get("thing")], "There is no thing to use yet.")
        if r:
            self.do("use " + r[0], "use " + r[1])

    def reach(self):
        r = self._one("Reach", [(i, p["name"]) for i, p in self._story()["places"].items()], "There is no place yet.")
        if r:
            self.do("reach " + r[0], "reach " + r[1])

    def kill(self):
        got = self.app.ask("Kill", [("monster", "Monster", "", "", self.app.picker("Pick a monster", lambda: [m for m in self.app.desk.names.list("monsters") if m.startswith("monsters/")])),
                                    ("count", "How many", "1", "", None)], lambda v: (v["monster"], self._count(v["count"])) if v["monster"] else self._need("Pick a monster."), "Kill")
        if got:
            monster = (self.app.desk.names.monsters() or {}).get(got[0], got[0])
            self.do("kill %s %d" % got, "kill %d x %s" % (got[1], monster) if got[1] > 1 else "kill " + monster)

    def give(self):
        def take(v):
            text = ("credits" if v["item"] == "credits" else v["item"]) or self._need("Pick an item.")
            return text, self._count(v["count"])
        got = self.app.ask("Give the pretend character", [("item", "Item", "", "an item, or credits", self.app.picker("Pick an item", lambda: ["credits"] + pick.offers("item", self.app.s, self.app.desk.names))),
                                                          ("count", "How many", "1", "", None)], take, "Give")
        if got and self.begin():
            item, n = got
            if item == "credits":
                self.do("credits %d" % n, "give %d credits" % n)
            else:
                self.do("give %s %d" % (item.replace(" ", "_"), n), "give %d x %s" % (n, self.app.desk.names.item_name(item)))

    @staticmethod
    def _need(text):
        raise ValueError(text)

    @staticmethod
    def _count(text):
        if not text.isdigit() or not 1 <= int(text) <= 1000:
            raise ValueError("How many is a number from 1 to 1000.")
        return int(text)

    def change_character(self):
        h, names = self.have, self.app.desk.names
        both = lambda d: "; ".join("%s %d" % (pick.quoted(k), v) for k, v in d.items())
        lists = lambda what, title: self.app.picker(title, lambda: names.list(what))

        def take(v):
            out = {k: v[k] for k in ("job", "team", "faction", "class", "map", "mode") if v[k]}
            for k in ("credits", "level"):
                if not v[k].isdigit():
                    raise ValueError("%s is a number." % k)
                out[k] = int(v[k])
            for k in ("items", "skills"):
                out[k] = dict(W.stock(t) for t in pick.split(v[k]))
            P.Character(**out)
            return out
        got = self.app.ask("The pretend character", [
            ("credits", "Credits", str(h.get("credits", 0)), "", None), ("level", "Level", str(h.get("level", 0)), "", None),
            ("items", "Items", both(h.get("items", {})), "none. Such as: health_apple 2; item_lockpick 5", self.app.adder("Pick an item", lambda: pick.offers("item", self.app.s, names))),
            ("skills", "Skills", both(h.get("skills", {})), "none. Such as: sidearms 3", self.app.adder("Pick a skill", lambda: names.list("skills"))),
            ("job", "Job", h.get("job", ""), "none", lists("jobs", "Pick a job")), ("team", "Team", h.get("team", ""), "none", lists("teams", "Pick a team")),
            ("faction", "Faction", h.get("faction", ""), "none", None), ("class", "Class", h.get("class", ""), "none", lists("classes", "Pick a class")),
            ("map", "Map", h.get("map", ""), "none", lists("maps", "Pick a map")), ("mode", "Server", h.get("mode", "adventure"), "", names.list("modes"))], take, "Begin again with it")
        if got:
            self.have = got
            self.name_character()
            self.again()
