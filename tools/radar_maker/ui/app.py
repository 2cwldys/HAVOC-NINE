"""H9 Radar Maker's window: maps in (dropped on the window or on the exe, or browsed for), the options, the picture, Save and Install.

The work runs on a thread; its lines come back through a queue the window reads every 100 ms, so the window never stops answering.
"""
from __future__ import annotations

import os
import queue
import sys
import threading
import tkinter as tk
from pathlib import Path
from tkinter import filedialog, messagebox, ttk

from PIL import Image, ImageTk

from core import overview
from core.bspfile import find_game
from ui import theme
from ui.banner import Banner, asset
from ui.dropfiles import accept_files

HELP = ("Save next to map writes <map>.spr, <map>.txt and <map>_overview.png beside the map. Install into game puts the .spr and .txt "
        "in the game's gfx\\overviews, where the radar looks for them.")


class Item:
    def __init__(self, path):
        self.path = Path(path)
        self.result = None       # overview.build()'s, for the options it was made with
        self.files = None        # overview.save()'s
        self.made_with = None


class App(ttk.Frame):
    def __init__(self, master, files=()):
        super().__init__(master)
        self.master = master
        self.items: list[Item] = []
        self.q = queue.Queue()
        self.busy = False
        self.photo = None
        self.game = find_game(overview.PROGRAM)
        self._build()
        self.pack(fill="both", expand=True)
        self.after(100, self._drain)
        if accept_files(master, self.add):
            self.drop_note.configure(text="Drop .bsp or .map files anywhere on this window.")
        if files:
            self.after(200, self.add, list(files))
        script = os.environ.get("H9RADAR_SCRIPT")      # the build's own end-to-end check (README.txt, "Testing")
        if script:
            from ui.script import Script
            self.after(400, Script(self, script).next)

    # ---------------------------------------------------------------------------------------------------------------------- layout
    def _build(self):
        self.banner = Banner(self, asset("h9bg.jpg"), "H9 Radar Maker")
        self.banner.set_sub("The Strategy radar's map picture, from a .bsp or a .map")
        self.banner.set_right("game: %s" % (self.game or "not found: Install asks"))
        self.banner.pack(fill="x")
        body = ttk.Frame(self)
        body.pack(fill="both", expand=True, padx=12, pady=(6, 10))
        left = ttk.Frame(body, width=380)
        left.pack(side="left", fill="y")
        left.pack_propagate(False)
        right = ttk.Frame(body)
        right.pack(side="left", fill="both", expand=True, padx=(12, 0))

        ttk.Label(left, text="MAPS", style="Head.TLabel").pack(anchor="w")
        self.drop_note = ttk.Label(left, text="Press Add maps, or drop maps on H9RadarMaker.exe.", style="Muted.TLabel", wraplength=360)
        self.drop_note.pack(anchor="w", pady=(2, 4))
        self.tree = ttk.Treeview(left, columns=("state",), show="tree headings", height=6, selectmode="browse")
        self.tree.heading("#0", text="Map")
        self.tree.heading("state", text="")
        self.tree.column("#0", width=250)
        self.tree.column("state", width=100, anchor="e")
        theme.tag_colours(self.tree)
        self.tree.pack(fill="x")
        self.tree.bind("<<TreeviewSelect>>", self._selected)
        row = ttk.Frame(left)
        row.pack(fill="x", pady=6)
        ttk.Button(row, text="Add maps...", command=self.browse).pack(side="left")
        ttk.Button(row, text="Remove", command=self.remove).pack(side="left", padx=6)

        ttk.Label(left, text="PICTURE", style="Head.TLabel").pack(anchor="w", pady=(8, 2))
        grid = ttk.Frame(left)
        grid.pack(fill="x")
        self.v_size = tk.StringVar(value="1024")
        self.v_style = tk.StringVar(value="terrain")
        self.v_view = tk.StringVar(value="auto")
        self.v_floors = tk.BooleanVar(value=False)
        self.v_level = tk.StringVar(value="cutaway")
        self.v_edge = tk.StringVar(value="")
        self.v_centre = tk.StringVar(value="")
        self.v_all = tk.BooleanVar(value=False)
        self.v_light = tk.BooleanVar(value=True)
        self.v_shadows = tk.BooleanVar(value=True)
        r = 0
        ttk.Label(grid, text="Size").grid(row=r, column=0, sticky="w", pady=2)
        ttk.Combobox(grid, textvariable=self.v_size, values=[str(s) for s in overview.SIZES], state="readonly", width=8).grid(row=r, column=1, sticky="w")
        r += 1
        ttk.Label(grid, text="View").grid(row=r, column=0, sticky="w", pady=2)
        f = ttk.Frame(grid)
        f.grid(row=r, column=1, sticky="w")
        ttk.Radiobutton(f, text="Interiors", variable=self.v_view, value="auto").pack(side="left")
        ttk.Radiobutton(f, text="Roofs", variable=self.v_view, value="roofs").pack(side="left", padx=8)
        r += 1
        ttk.Label(grid, text="Style").grid(row=r, column=0, sticky="w", pady=2)
        f = ttk.Frame(grid)
        f.grid(row=r, column=1, sticky="w")
        ttk.Radiobutton(f, text="Terrain", variable=self.v_style, value="terrain").pack(side="left")
        ttk.Radiobutton(f, text="Tactical", variable=self.v_style, value="tactical").pack(side="left", padx=8)
        r += 1
        ttk.Label(grid, text="Sprite shows").grid(row=r, column=0, sticky="w", pady=2)
        self.level_box = ttk.Combobox(grid, textvariable=self.v_level, values=["cutaway"], state="readonly", width=12)
        self.level_box.grid(row=r, column=1, sticky="w")
        r += 1
        ttk.Checkbutton(grid, text="A picture per storey too (floors)", variable=self.v_floors).grid(row=r, column=0, columnspan=2, sticky="w", pady=2)
        r += 1
        ttk.Label(grid, text="Edge").grid(row=r, column=0, sticky="w", pady=2)
        f = ttk.Frame(grid)
        f.grid(row=r, column=1, sticky="w")
        ttk.Entry(f, textvariable=self.v_edge, width=9).pack(side="left")
        ttk.Label(f, text=" units, blank: the map's", style="Muted.TLabel").pack(side="left")
        r += 1
        ttk.Label(grid, text="Centre").grid(row=r, column=0, sticky="w", pady=2)
        f = ttk.Frame(grid)
        f.grid(row=r, column=1, sticky="w")
        ttk.Entry(f, textvariable=self.v_centre, width=12).pack(side="left")
        ttk.Label(f, text=" x,y or origin; blank: the map's", style="Muted.TLabel").pack(side="left")
        r += 1
        f = ttk.Frame(grid)
        f.grid(row=r, column=0, columnspan=2, sticky="w", pady=2)
        ttk.Checkbutton(f, text="Baked light", variable=self.v_light).pack(side="left")
        ttk.Checkbutton(f, text="Shadows", variable=self.v_shadows).pack(side="left", padx=8)
        ttk.Checkbutton(f, text="Keep far-off parts", variable=self.v_all).pack(side="left")
        grid.columnconfigure(1, weight=1)

        acts = ttk.Frame(left)
        acts.pack(fill="x", pady=(12, 4))
        self.b_make = ttk.Button(acts, text="Make overview", style="Accent.TButton", command=self.make)
        self.b_make.pack(fill="x")
        row = ttk.Frame(left)
        row.pack(fill="x", pady=4)
        self.b_save = ttk.Button(row, text="Save next to map", command=self.save_selected)
        self.b_save.pack(side="left", fill="x", expand=True)
        self.b_install = ttk.Button(row, text="Install into game", command=self.install_selected)
        self.b_install.pack(side="left", fill="x", expand=True, padx=(6, 0))
        row = ttk.Frame(left)
        row.pack(fill="x", pady=2)
        ttk.Button(row, text="Make and save all", command=self.do_all).pack(side="left", fill="x", expand=True)
        ttk.Button(row, text="Game folder...", command=self.pick_game).pack(side="left", padx=(6, 0))
        ttk.Label(left, text=HELP, style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=(10, 0))

        top = ttk.Frame(right)
        top.pack(fill="x")
        self.v_show = tk.StringVar(value="overview")
        ttk.Label(top, text="PREVIEW", style="Head.TLabel").pack(side="left")
        self.show_box = ttk.Combobox(top, textvariable=self.v_show, values=["overview"], state="readonly", width=14)
        self.show_box.pack(side="left", padx=10)
        self.show_box.bind("<<ComboboxSelected>>", lambda e: self._show())
        self.info = ttk.Label(top, text="", style="Muted.TLabel")
        self.info.pack(side="left", padx=6)
        self.canvas = tk.Canvas(right, bg=theme.SURFACE, highlightthickness=0, bd=0)
        self.canvas.pack(fill="both", expand=True, pady=(6, 6))
        self.canvas.bind("<Configure>", lambda e: self._show())
        self.log = tk.Text(right, height=9, bg=theme.SURFACE, fg=theme.MUTED, font=theme.MONO, bd=0, highlightthickness=0, wrap="word")
        self.log.pack(fill="x")
        self.progress = ttk.Progressbar(right, mode="indeterminate")
        self.progress.pack(fill="x", pady=(4, 0))
        self._buttons()

    # -------------------------------------------------------------------------------------------------------------------- the maps
    def add(self, paths):
        added = 0
        for p in paths:
            p = Path(p)
            if p.is_dir():
                self.add(sorted([*p.glob("*.bsp"), *p.glob("*.map")]))
                continue
            if p.suffix.lower() not in (".bsp", ".map") or not p.is_file():
                self.say("not a .bsp or .map: %s" % p)
                continue
            if any(i.path.resolve() == p.resolve() for i in self.items):
                continue
            it = Item(p)
            self.items.append(it)
            self.tree.insert("", "end", iid=str(len(self.items) - 1), text=p.name, values=("",))
            added += 1
        if added:
            last = str(len(self.items) - 1)
            self.tree.selection_set(last)
            self.tree.see(last)
            if not self.busy:
                self.make()

    def browse(self):
        start = self.game / "maps" if self.game and (self.game / "maps").is_dir() else None
        paths = filedialog.askopenfilenames(parent=self, title="Maps to make overviews of", initialdir=start,
                                            filetypes=[("Maps", "*.bsp *.map"), ("Compiled maps", "*.bsp"), (".map sources", "*.map"), ("All files", "*.*")])
        if paths:
            self.add(paths)

    def remove(self):
        it = self.current()
        if it is None or self.busy:
            return
        k = self.items.index(it)
        self.items.pop(k)
        self.tree.delete(*self.tree.get_children())
        for i, x in enumerate(self.items):
            self.tree.insert("", "end", iid=str(i), text=x.path.name, values=(self._state(x),), tags=("good",) if x.files else ())
        self.photo = None
        self.canvas.delete("all")
        self._buttons()

    def current(self):
        sel = self.tree.selection()
        return self.items[int(sel[0])] if sel else None

    def _selected(self, _e=None):
        it = self.current()
        if it and it.result is None and not self.busy:
            self.make()
        else:
            self._refresh_preview_choices()
            self._show()
        self._buttons()

    def _state(self, it):
        return "installed" if getattr(it, "installed", False) else "saved" if it.files else "made" if it.result else ""

    def _mark(self, it):
        k = str(self.items.index(it))
        if self.tree.exists(k):
            self.tree.item(k, values=(self._state(it),), tags=("good",) if it.files else ())

    # ------------------------------------------------------------------------------------------------------------------- the work
    def options(self) -> overview.Options:
        def num(v):
            v = v.strip()
            return float(v) if v else None
        edge = num(self.v_edge.get())
        if edge is not None and not 256 <= edge <= 131072:
            raise ValueError("Edge must be 256 to 131072 units, or blank")
        centre, c = None, self.v_centre.get().strip().lower()
        if c == "origin":
            centre = (0, 0)
        elif c:
            parts = [t for t in c.replace(";", ",").replace(" ", ",").split(",") if t]
            if len(parts) != 2:
                raise ValueError("Centre is x,y or origin, or blank")
            centre = (float(parts[0]), float(parts[1]))
        lv = self.v_level.get()
        return overview.Options(size=int(self.v_size.get()), style=self.v_style.get(), view=self.v_view.get(),
                                level=None if lv == "cutaway" else int(lv.split()[-1]), floors=self.v_floors.get(), edge=edge,
                                centre=centre, all_parts=self.v_all.get(), light=self.v_light.get(), shadows=self.v_shadows.get(),
                                game=str(self.game) if self.game else None)

    def make(self, then=None):
        it = self.current()
        if it is None or self.busy:
            return
        try:
            opt = self.options()
        except ValueError as e:
            messagebox.showerror("H9 Radar Maker", str(e), parent=self)
            return
        self._run(lambda: self._make_one(it, opt), then)

    def _make_one(self, it, opt):
        it.result = overview.build(it.path, opt, log=self._log)
        it.made_with, it.files = opt, None
        self.q.put(("made", it))

    def save_selected(self, then=None):
        it = self.current()
        if it is None or it.result is None or self.busy:
            return
        self._run(lambda: self._save_one(it), then)

    def _save_one(self, it):
        it.files = overview.save(it.result, log=self._log)
        self.q.put(("saved", it))

    def install_selected(self, then=None):
        it = self.current()
        if it is None or it.result is None or self.busy:
            return
        game = overview.game_for(it.path, None) if not self.game else self.game
        if game is None:
            self.pick_game()
            game = self.game
            if game is None:
                return
        if (game / "gfx" / "overviews" / (it.result["name"] + ".spr")).is_file() and not os.environ.get("H9RADAR_SCRIPT"):
            if not messagebox.askyesno("H9 Radar Maker", "%s already has an overview in %s.\nReplace it?" % (it.result["name"], game / "gfx" / "overviews"), parent=self):
                return

        def job():
            if not it.files:
                it.files = overview.save(it.result, log=self._log)
            overview.install(it.files, game, log=self._log)
            it.installed = True
            self.q.put(("saved", it))
        self._run(job, then)

    def do_all(self):
        if self.busy or not self.items:
            return
        try:
            opt = self.options()
        except ValueError as e:
            messagebox.showerror("H9 Radar Maker", str(e), parent=self)
            return
        items = list(self.items)

        def job():
            for it in items:
                try:
                    it.result = overview.build(it.path, opt, log=self._log)
                    it.made_with = opt
                    it.files = overview.save(it.result, log=self._log)
                    self.q.put(("saved", it))
                except Exception as e:
                    self._log("%s: %s" % (it.path.name, e))
        self._run(job)

    def pick_game(self):
        d = filedialog.askdirectory(parent=self, title="The game's mod folder (H9XASH\\ts), where gfx\\overviews is")
        if d:
            self.set_game(Path(d))

    def set_game(self, game):
        self.game = game
        self.banner.set_right("game: %s" % game)

    def _run(self, job, then=None):
        self.busy = True
        self._buttons()
        self.progress.start(12)

        def work():
            try:
                job()
            except Exception as e:
                self._log("error: %s" % e)
            self.q.put(("done", then))
        threading.Thread(target=work, daemon=True).start()

    def _log(self, text):
        self.q.put(("log", text))

    def say(self, text):
        self.log.insert("end", text + "\n")
        self.log.see("end")

    def _drain(self):
        try:
            while True:
                kind, val = self.q.get_nowait()
                if kind == "log":
                    self.say(val)
                elif kind in ("made", "saved"):
                    self._mark(val)
                    if val is self.current():
                        self._refresh_preview_choices()
                        self._show()
                elif kind == "done":
                    self.busy = False
                    self.progress.stop()
                    self.progress.configure(value=0)
                    self._buttons()
                    if callable(val):
                        val()
        except queue.Empty:
            pass
        self.after(100, self._drain)

    def _buttons(self):
        it = self.current()
        st = "disabled" if self.busy else "normal"
        self.b_make.configure(state=st if it else "disabled")
        self.b_save.configure(state=st if it and it.result else "disabled")
        self.b_install.configure(state=st if it and it.result else "disabled")

    # ----------------------------------------------------------------------------------------------------------------- the picture
    def _refresh_preview_choices(self):
        it = self.current()
        if it is None or it.result is None:
            return
        n = len(it.result["levels"])
        self.show_box.configure(values=["overview"] + ["storey %d" % k for k in range(n)])
        if self.v_show.get() != "overview" and int(self.v_show.get().split()[-1]) >= n:
            self.v_show.set("overview")
        self.level_box.configure(values=["cutaway"] + ["storey %d" % k for k in range(max(n, 1) if n else 0)])
        v = it.result["view"]
        self.info.configure(text="%s   edge %d, centre %d %d, %s units a pixel" % (it.path.name, v["edge"], v["cx"], v["cy"], it.result["stats"]["units_per_pixel"]))

    def _show(self):
        it = self.current()
        self.canvas.delete("all")
        if it is None or it.result is None:
            self.canvas.create_text(self.canvas.winfo_width() // 2, self.canvas.winfo_height() // 2, fill=theme.MUTED, font=theme.UI_BOLD,
                                    text="Drop a .bsp or .map here, or press Add maps" if not self.items else "Making the overview...")
            return
        im = it.result["image"]
        s = self.v_show.get()
        if s != "overview":
            im = it.result["levels"][int(s.split()[-1])]
        w, h = max(1, self.canvas.winfo_width()), max(1, self.canvas.winfo_height())
        side = max(16, min(w, h) - 8)
        self.photo = ImageTk.PhotoImage(im.resize((side, side), Image.LANCZOS))
        self.canvas.create_image(w // 2, h // 2, image=self.photo)


def _own_the_taskbar_button():
    """Windows groups taskbar buttons by application id: without one of its own the window shows Python's icon."""
    if sys.platform != "win32":
        return
    try:
        import ctypes
        ctypes.windll.shell32.SetCurrentProcessExplicitAppUserModelID("havoc9.radarmaker")
    except Exception:
        pass


def run(files=()):
    _own_the_taskbar_button()
    root = tk.Tk()
    root.title("H9 Radar Maker")
    ico = asset("h9.ico")
    if ico is not None:
        try:
            root.iconbitmap(default=str(ico))
        except tk.TclError:
            pass
    root.geometry("1220x860")
    root.minsize(1000, 700)
    theme.apply(root)
    App(root, files)
    root.mainloop()
