"""H9 Dialog Maker's window. It edits the same story files as the command line and the MCP server, through the same Desk (dm/ops.py), and has no rules
of its own: check.py says what is wrong, play.py plays, Desk saves, builds and installs. ASCII only."""
from __future__ import annotations

import copy
import os
import tkinter as tk
from tkinter import filedialog

from dm import build as B
from dm import check as C
from dm import ops
from dm import story as S
from ui import pick, tree
from ui import theme as T
from ui.edit import Editor
from ui.stage import Stage
from ui.widgets import Drop, Face, Rows, button, label, link, measure, shorten, wheel

HERE = os.path.dirname(os.path.abspath(__file__))
SHUT = "Build and Install stay shut while there is an error."
CHECK_AFTER = 350  # ms after the last change


class App:
    def __init__(self, root: tk.Tk, desk: ops.Desk, story: str = ""):
        self.root, self.desk, self.s, self.at, self.box, self.editor = root, desk, None, (), None, None
        self.kept, self.found, self.folds, self.bad, self.later = "", [], set(), {}, None
        root.title("H9 Dialog Maker")
        root.geometry("%dx%d" % (min(1440, root.winfo_screenwidth()), min(900, root.winfo_screenheight() - 70)))
        root.minsize(1340, 680)
        self.icon(root)
        T.apply(root)
        wheel(root)
        self.ui, self.small = Face(root=root, font=T.UI), Face(root=root, font=T.SMALL)
        self._banner()

        label(root, "STORY", T.BOLD, T.ACCENT).place(x=16, y=92)
        self.about = link(root, "title and note", lambda: self.select(()))
        self.about.place(x=417, y=94, anchor="ne")
        self.rows = []
        self.tree = Rows(root, self._tree_row, self._tree_click)
        self.tree.place(x=16, y=114, width=401, relheight=1, height=-329)
        for key, way in (("<Up>", -1), ("<Down>", 1)):
            self.tree.canvas.bind(key, lambda e, way=way: self._step(way))
        self.tree.canvas.bind("<Delete>", lambda e: self.delete())
        x, self.adders = 16, {}
        for text, command in (("+ NPC", self.add_npc), ("+ Line", self.add_line), ("+ Quest", self.add_quest), ("+ Place", self.add_place), ("+ Store", self.add_store),
                              ("Delete", self.delete)):
            b = self.adders[text] = button(root, text, command, "Small.TButton")
            b.place(x=x, rely=1, y=-208, width=b.wide, height=31)
            x += b.wide + 4

        self.middle = tk.Frame(root, bg=T.BG)
        self.middle.place(x=436, y=84, relwidth=1, width=-854, relheight=1, height=-254)
        right = tk.Frame(root, bg=T.BG)
        right.place(relx=1, x=-414, y=84, width=399, relheight=1, height=-254)
        self.stage = Stage(self, right)

        label(root, "CHECK", T.BOLD, T.ACCENT).place(x=16, rely=1, y=-164)
        self.sum = label(root, "", T.SMALL, T.MUTED)
        self.sum.place(x=80, rely=1, y=-162)
        self.checks = Rows(root, self._check_row, self._check_click)
        self.checks.place(x=16, rely=1, y=-142, relwidth=1, width=-31, height=101)
        self.foot = label(root, SHUT, T.SMALL, T.MUTED)
        self.foot.place(x=16, rely=1, y=-32)

        root.bind("<Control-s>", lambda e: self.save())
        root.bind("<FocusIn>", lambda e: self.look_again() if e.widget is root else None)
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.report_callback_exception = self._broke
        root.bind("<Configure>", lambda e: self._resized() if e.widget is root else None)
        self._size = None
        self.list_stories()
        ids = desk.folder.list()
        self.open(story or ("sample" if "sample" in ids else ids[0] if ids else ""))

    def icon(self, window):
        try:
            window.iconbitmap(os.path.join(HERE, "h9.ico"))
        except tk.TclError:  # only Windows reads .ico
            pass

    def _banner(self):
        self.art = {w: tk.PhotoImage(master=self.root, file=os.path.join(HERE, "banner_%d.png" % w)) for w in (1440, 1920, 2560)}
        c = self.banner = tk.Canvas(self.root, height=80, bg=T.BG, highlightthickness=0, bd=0)
        c.place(x=0, y=0, relwidth=1, height=80)
        picture = c.create_image(0, 0, anchor="nw", image=self.art[1440])
        c.create_text(20, 14, text="H9 DIALOG MAKER", anchor="nw", font=T.TITLE, fill=T.TEXT)
        c.create_text(22, 48, text="NPCs, dialogue, quests and missions", anchor="nw", font=T.SMALL, fill=T.MUTED)
        c.create_text(420, 30, text="Story", anchor="nw", font=T.UI, fill=T.MUTED)
        self.which_story = Drop(c, "", [], self._story_chosen)
        self.which_story.place(x=466, y=27, width=261, height=27)
        x = 740
        self.new_button, self.save_button = button(c, "New", self.new), button(c, "Save", self.save)
        for b in (self.new_button, self.save_button):
            b.place(x=x, y=25, width=b.wide, height=31)
            x += b.wide + 7
        self.build_button, self.install_button = button(c, "Build", self.build), button(c, "Install into a game...", self.install, "Accent.TButton")
        x = -320
        for b in (self.build_button, self.install_button):
            b.place(relx=1, x=x, y=25, width=b.wide, height=31)
            x += b.wide + 7
        c.bind("<Configure>", lambda e: c.itemconfigure(picture, image=self.art[next((w for w in self.art if w >= e.width), 2560)]))

    def _resized(self):
        size = (self.root.winfo_width(), self.root.winfo_height())
        if size != self._size:
            self._size = size
            self.preview()

    def _broke(self, kind, e, trace):
        """A mistake of the window's own: told, and the story stays as it is."""
        if issubclass(kind, (ValueError, OSError)):
            return self.status(str(e), T.BAD)
        import traceback
        self.last_error = "".join(traceback.format_exception(kind, e, trace))
        self.status("The window made a mistake: %s: %s" % (kind.__name__, e), T.BAD)

    def status(self, text="", ink=T.WARN):
        self.foot.configure(text=text.replace("\n", "  ") or SHUT, fg=ink if text else T.MUTED)

    # ---- questions

    def which(self, text, answers):
        return pick.Which(self, text, answers).ask()

    def ask(self, title, fields, take, yes="OK"):
        return pick.Ask(self, title, fields, take, yes).ask()

    def choose(self, title, rows, note=""):
        return pick.Choose(self, title, rows, note).ask()

    def sentences(self, title, patterns, have, parse, may_not=False):
        return pick.Sentences(self, title, patterns, have, parse, may_not).ask()

    def folder(self):
        return filedialog.askdirectory(parent=self.root, title="The game's folder: the one with ts in it", initialdir=self.desk.game or self.desk.names.game, mustexist=True)

    def picker(self, title, rows):
        """What a Pick button does: one of rows() into its field."""
        def choose(field):
            got = self.choose(title, rows())
            if got:
                field.put(got)
        return choose

    def adder(self, title, rows):
        """The same, put behind what the field has."""
        def choose(field):
            got = self.choose(title, rows())
            if got:
                field.put(pick.join(pick.split(field.value()) + [pick.quoted(got) + " 1"]))
        return choose

    # ---- which story

    def list_stories(self):
        self.titles = {}
        for i in self.desk.folder.list():
            try:
                self.titles["%s  (%s)" % (self.desk.folder.read(i)["title"], i)] = i
            except (S.StoryError, OSError, UnicodeDecodeError):
                self.titles["cannot be read  (%s)" % i] = i
        self.which_story.configure(values=list(self.titles))

    def _show_title(self):
        self.which_story.show("%s  (%s)" % (self.s["title"], self.s["story"]) if not self.none else "no story yet: New begins one")
        self.root.title("H9 Dialog Maker - %s%s" % (self.s["story"], " *" if self.dirty() else ""))

    def dirty(self) -> bool:
        return S.text(self.s) != self.kept

    def _on_disk(self) -> str:
        try:
            return S.text(self.desk.folder.read(self.s["story"]))
        except (ValueError, OSError):
            return ""

    def open(self, story: str):
        s = self.desk.folder.read(story) if story else S.new("new_story", "")
        self.s, self.kept, self.at, self.bad = s, S.text(s), (), {}
        self.none = not story
        self.folds = tree.first_folds(s)
        self.stage.reset()
        self._show_title()
        self.check()
        first = next(iter(s["npcs"]), None)
        line = next(iter(s["npcs"][first].get("lines", {})), None) if first else None
        # the last beginning is what the NPC says to somebody it has nothing to do with
        start = s["npcs"][first].get("start") if first else None
        if start and start[-1]["line"] in s["npcs"][first].get("lines", {}):
            line = start[-1]["line"]
        self.select(("npc", first, "line", line) if line else ())
        self.status()

    def settled(self) -> bool:
        """Asks about changes that are not saved. -> whether to go on"""
        if not self.dirty() and not self.bad:
            return True
        got = self.which("%s was changed and is not saved." % (self.s["title"] or self.s["story"]), ["Save", "Do not save", "Cancel"])
        return self.save() if got == "Save" else got == "Do not save"

    def _story_chosen(self, title):
        story = self.titles.get(title)
        if story and (story != self.s["story"]) and self.settled():
            try:
                self.open(story)
            except (ValueError, OSError) as e:
                self.status("%s cannot be read: %s" % (story, e), T.BAD)
        self._show_title()

    def look_again(self):
        """The command line or an AI may have written the story while the window was open."""
        if self.box or not self.s or self.none:
            return
        now = self._on_disk()
        if now and now != self.kept and not self.dirty():
            at = self.at
            self.s = S.parse(now)
            self.kept, self.bad = now, {}
            self.list_stories()
            self._show_title()
            self.check()
            self.select(at if tree.there(at, self.s) else ())
            self.stage.changed()
            self.status("The story's file was changed by another program: this is what it says now.")

    def new(self):
        if not self.settled():
            return

        def take(v):
            self.desk.new_story(v["story"], v["title"], v["about"])
            return v["story"]
        got = self.ask("A new story", [("story", "Short name", "", "small letters, digits and _", None), ("title", "Title", "", "what people call it", None),
                                       ("about", "Note", "", "for its makers; the game does not show it", None)], take, "Begin")
        if got:
            self.list_stories()
            self.open(got)

    def save(self) -> bool:
        if self.bad:
            self.status("Not saved: %s" % "; ".join("%s: %s" % (f.called, why) for f, why in self.bad.items()), T.BAD)
            return False
        if self.none:
            self.status("There is no story yet: New begins one.")
            return False
        now = self._on_disk()
        if now and now != self.kept and now != S.text(self.s):
            if self.which("The story's file was changed by another program since it was opened here.", ["Cancel", "Write over it"]) != "Write over it":
                self.status("Not saved.")
                return False
        try:
            said = self.desk.write_story(copy.deepcopy(self.s))
        except (ValueError, OSError) as e:
            self.status("Not saved: %s" % e, T.BAD)
            return False
        self.kept = S.text(self.s)
        self.list_stories()
        self._show_title()
        self.status("Saved %s. %s." % (self.desk.folder.file(self.s["story"]), said.splitlines()[-1]), T.GOOD)
        return True

    def _make(self, what):
        """Saves, then builds or installs; asks before files that a person changed are written over."""
        self.check()
        if self.errors() or not self.save():
            return
        try:
            try:
                said = what(False)
            except B.Changed as e:
                if self.which(str(e).replace(". Say over to write over", ". Write over") + "?", ["Cancel", "Write over"]) != "Write over":
                    return self.status("Nothing was written.")
                said = what(True)
        except (ValueError, OSError) as e:
            return self.status(str(e), T.BAD)
        self.status("Done: " + said.splitlines()[0], T.GOOD)
        self.which(said, ["OK"])

    def build(self):
        self._make(lambda over: self.desk.build(self.s["story"], over))

    def install(self):
        game = self.folder()
        if game:
            self.desk = ops.Desk(self.desk.folder.path, os.path.normpath(game), self.desk.names)
            self._make(lambda over: self.desk.install(self.s["story"], over))

    def close(self):
        if self.settled():
            self.root.destroy()

    # ---- changes, and the check

    def changed(self):
        """The story was changed in some part of the window."""
        self._show_title()
        self.stage.changed()
        self.draw_tree()
        self.preview()
        self.status()
        if self.later:
            self.root.after_cancel(self.later)
        self.later = self.root.after(CHECK_AFTER, self.check)

    def unread(self, field, why):
        """A field has something the source cannot hold: it is not in the story, and so nothing is saved until it is right."""
        if why:
            self.bad[field] = why
        else:
            self.bad.pop(field, None)
        self.show_check()

    def errors(self) -> list:
        return [p for p in self.found if p.level == "error"] + list(self.bad)

    def check(self):
        if self.later:
            self.root.after_cancel(self.later)
            self.later = None
        self.found = C.problems(copy.deepcopy(self.s), self.desk.names)
        self.show_check()
        self.draw_tree()

    def show_check(self):
        self.lines = [("error", "%s: %s" % (f.called, why), None) for f, why in self.bad.items()]
        self.lines += [(p.level, "%s: %s" % (tree.called(p.where, self.s), p.text), tree.about(p.where, self.s, p.text)) for p in sorted(self.found, key=lambda p: p.level != "error")]
        wrong = len(self.errors())
        warned = len(self.lines) - wrong
        self.sum.configure(text="%d error%s, %d warning%s.%s" % (wrong, "" if wrong == 1 else "s", warned, "" if warned == 1 else "s", " Click one to go there." if self.lines else ""))
        for b in (self.build_button, self.install_button):
            b.state(["disabled" if wrong else "!disabled"])
        self.checks.show(len(self.lines))

    def _check_row(self, c, i, y, wide):
        level, text, _ = self.lines[i]
        c.create_text(11, y + 1, text=level, anchor="nw", font=T.BOLD, fill=T.BAD if level == "error" else T.WARN)
        c.create_text(83, y + 2, text=shorten(text, self.ui, wide - 95), anchor="nw", font=T.UI, fill=T.TEXT)

    def _check_click(self, i, x):
        if i is None:
            return
        level, text, path = self.lines[i]
        if path is None:
            return list(self.bad)[i].focus_set()
        self.select(path if tree.there(path, self.s) else path[:2])
        if len(text) * 7 > self.checks.winfo_width() - 95:
            self.status(text)

    # ---- the tree

    def draw_tree(self):
        self.rows = tree.rows(self.s, self.desk.names, lambda p: p in self.folds)
        self.red = {tree.about(p.where, self.s, p.text) for p in self.found if p.level == "error"} - {()}
        self.tree.show(len(self.rows))

    def _tree_row(self, c, i, y, wide):
        r = self.rows[i]
        x, chosen = 9 + r.deep * 18, r.path == self.at
        red = r.path in self.red or (r.folds and r.path not in self.folds and any(p[:len(r.path)] == r.path for p in self.red))
        if chosen:
            c.create_rectangle(0, y, wide, y + 24, fill=T.ACCENT2, outline="")
        ink = T.ON_ACCENT2 if chosen else T.BAD if red else T.MUTED if r.quiet else T.TEXT
        if r.folds:
            mark = (x, y + 9, x + 10, y + 9, x + 5, y + 15) if r.path in self.folds else (x + 2, y + 6, x + 2, y + 17, x + 8, y + 11.5)
            c.create_polygon(*mark, fill=T.ON_ACCENT2 if chosen else T.ACCENT)
        side = shorten(r.side, self.small, 190) if r.side else ""
        room = wide - 9 - measure(self.small, side) - 10 - (x + 14)
        c.create_text(x + 14, y + 2, text=shorten(r.words, self.ui, room, 40), anchor="nw", font=T.UI, fill=ink)
        c.create_text(wide - 8, y + 3, text=side, anchor="ne", font=T.SMALL, fill=T.ON_ACCENT2 if chosen else T.BAD if red else T.MUTED)

    def _tree_click(self, i, x):
        if i is None:
            return self.select(())
        r = self.rows[i]
        if r.folds and x < 9 + r.deep * 18 + 14:
            self.folds ^= {r.path}
            return self.draw_tree()
        if r.folds:
            self.folds.add(r.path)
        self.select(r.path)

    def _step(self, way):
        at = next((i for i, r in enumerate(self.rows) if r.path == self.at), None)
        i = 0 if at is None else at + way
        if 0 <= i < len(self.rows):
            self.select(self.rows[i].path)
            self.tree.canvas.focus_set()

    def select(self, path: tuple):
        self.at = path
        for k in range(2, len(path)):
            self.folds.add(path[:k])
        if len(path) > 3 and path[2] == "start":
            self.folds.add(path[:3])
        if self.bad:
            self.bad = {}
            self.show_check()
        old, self.editor = self.editor, Editor(self, self.middle, path)
        self.editor.place(x=0, y=0, relwidth=1, relheight=1)
        if old:
            old.destroy()
        self.draw_tree()
        i = next((i for i, r in enumerate(self.rows) if r.path == path), None)
        if i is not None:
            self.tree.see(i)
        if self.editor.page and isinstance(path[-1], int) and path[-1] < len(self.editor.cards) and path[2] != "item":
            self.editor.page.see(self.editor.cards[path[-1]])
        self.preview()

    def preview(self):
        if len(self.at) >= 4 and self.at[2] == "line" and tree.there(self.at[:4], self.s):
            self.stage.show(self.at[1], self.at[3])
        else:
            self.stage.show()

    # ---- parts added and taken out

    def _begin(self, title, kind, fields, value, path):
        """Asks for a part's name and puts it into the story as Desk does (dm/story.py's put)."""
        def take(v):
            S.good_id(v["id"], "a short name")
            if tree.there(path(v["id"]), self.s):
                raise ValueError("There is one called %s already." % v["id"])
            s = copy.deepcopy(self.s)
            if kind == "line":
                S.put_line(s, path(v["id"])[1], v["id"], value(v))
            else:
                S.put(s, kind, v["id"], value(v))
            return s, v["id"]
        got = self.ask(title, [("id", "Short name", "", "small letters, digits and _", None)] + fields, take, "Add")
        if got:
            self.s = got[0]
            self.folds.add(path(got[1])[:2])
            self.changed()
            self.select(path(got[1]))

    def add_npc(self):
        sorts = ["an NPC to talk to", "a thing to use"]
        self._begin("A new NPC or thing", "npc", [("name", "Name", "", "what players read", None), ("thing", "It is", sorts[0], "", sorts)],
                    lambda v: dict({"name": v["name"]}, **({"thing": True} if v["thing"] == sorts[1] else {})), lambda i: ("npc", i))

    def add_line(self):
        if self.at[:1] != ("npc",):
            return self.status("Select the NPC first that says the line.")
        npc = self.at[1]
        self._begin("A new line of %s" % self.s["npcs"][npc]["name"], "line", [("say", "It says", "", "", None)], lambda v: {"say": v["say"], "answers": []}, lambda i: ("npc", npc, "line", i))

    def add_quest(self):
        self._begin("A new quest", "quest", [("title", "Title", "", "what players read", None)], lambda v: {"title": v["title"], "repeat": "once", "steps": [], "reward": []},
                    lambda i: ("quest", i))

    def add_place(self):
        self._begin("A new place to reach", "place", [("name", "Name", "", "such as: the old dock", None)], lambda v: {"name": v["name"], "at": []}, lambda i: ("place", i))

    def add_store(self):
        self._begin("A new chest store", "store", [], lambda v: {"items": []}, lambda i: ("store", i))

    def delete(self):
        p = self.at
        if not p or p[2:] == ("start",):
            return self.status("Select what to delete: an NPC, a line, an answer, a quest, a step, a place or a store.")
        what = next((r.words for r in self.rows if r.path == p), p[-1])
        if self.which("Delete %s?" % what, ["Delete", "Cancel"]) != "Delete":
            return
        s = copy.deepcopy(self.s)
        if len(p) == 2:
            S.put(s, p[0], p[1], None)
        elif len(p) == 4 and p[2] == "line":
            S.put_line(s, p[1], p[3], None)
        else:
            v = s[S.PARTS[p[0]]][p[1]]
            part = v["lines"][p[3]]["answers"] if p[2] == "line" else v[{"spot": "at", "start": "start", "step": "steps", "item": "items"}[p[2]]]
            del part[p[-1]]
        self.s = s
        up = p[:4] if len(p) == 5 else p[:2] if len(p) > 2 else ()
        self.changed()
        self.select(up)


def main(desk: ops.Desk, story: str = ""):
    root = tk.Tk()
    App(root, desk, story)
    root.mainloop()
