"""The window.

Four tabs that go in order, WEAPON, PLACE, CHECK, SAVE; on the right the viewer, always showing something real.

PLACE is the point of the program: the weapon is drawn in the donor's hands (a v_ donor's arms, or for the p_ model a player model
that carries it by the hand bone) and is dragged, turned, rolled and scaled with the mouse or the number boxes. What is exported is
exactly where it sits there: the weapon is written into the model on the donor's weapon bone at that place.

Every job that takes more than a moment runs on a worker thread and reports through a queue. ASCII only.
"""
from __future__ import annotations

import math
import os
import queue
import sys
import threading
import time
import traceback
from pathlib import Path

import tkinter as tk
from tkinter import filedialog, messagebox, ttk

import numpy as np

from core import export as X
from core import handpose as H
from core import job as J
from core import jobs as _jobs  # noqa: F401  (imported here so the built program carries it for the job process)
from core import procjob as PJ
from core import render as R
from core import verify as V
from core.build import Options, build_variant
from core.donor import Donor, bundled_families
from core.importers import EXTENSIONS
from core.mdl_read import Mdl
from core.weapon import BUDGET, TEXSIZE, Placement, Weapon, euler_from_matrix, euler_xyz, rot_axis
from ui import theme
from ui.banner import Banner, asset
from ui.scrollframe import ScrollFrame
from ui.preview import DonorView, PlayerView, WeaponView, best_player_sequence, mapped_pose
from ui.viewer import Scene, Viewer

TITLE = "H9 WEAPON MODEL MAKER"
HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))
VNAME = {"v": "v_  view model (first person, in the arms)", "p": "p_  player model (third person, in a player's hand)",
         "w": "w_  world model (dropped on the ground)"}
MODES = (("orbit", "Orbit"), ("grip", "Grip"), ("move", "Move"), ("rotate", "Turn"), ("roll", "Roll"), ("scale", "Size"))


class App:
    def __init__(self, root: tk.Tk):
        self.root = root
        self.app_title = "H9 Weapon Model Maker"
        root.title(self.app_title)
        self.tex_loaded = None              # the weapon's picture as it was loaded, before any painting (the paint editor's eraser)
        root.geometry("1500x920")
        root.minsize(1150, 720)
        theme.apply(root)
        ico = asset("h9.ico")
        if ico:
            try:
                root.iconbitmap(str(ico))
            except Exception:
                pass
        self.q: queue.Queue = queue.Queue()
        self.busy = False
        # data
        self.weapon: Weapon | None = None
        self.wview: WeaponView | None = None
        self.donors: dict = {}
        self.dviews: dict = {}
        self.fits: dict = {}
        self.pl = {k: Placement() for k in "vpw"}
        self.assign = {k: {} for k in "vpw"}
        self.results: dict = {}
        self.checks: dict = {}
        self.player: Mdl | None = None
        self.pview: PlayerView | None = None
        self.p_ref = (0, 0.0)               # the player sequence and frame the p_ weapon is placed in
        self.sel_island = None
        self.hand: dict = {}                # bone -> [x, y, z, rx, ry, rz] (units, degrees): every animation
        self.hand_anim: dict = {}           # animation -> {bone: [6]}: one animation
        self.hand_key: dict = {}            # animation -> {bone: {frame: [6]}}: keyframes
        self.hand_base = None               # the v_ donor's model as loaded, before any hand pose
        self.hand_sel = None
        self.playing = False
        self.last_tick = time.time()
        self._lock_vars = False
        # tk variables
        self.v_src = tk.StringVar()
        self.v_tex = tk.StringVar()
        self.v_name = tk.StringVar(value="weapon")
        self.v_family = tk.StringVar()
        self.v_lib = tk.StringVar()
        self.v_donor = {k: tk.StringVar() for k in "vpw"}
        self.v_player = tk.StringVar()
        self.v_variant = tk.StringVar(value="v")
        self.v_edit = tk.StringVar(value="move")
        self.v_view = tk.StringVar(value="place")
        self.v_step = tk.StringVar(value="1")
        self.v_ghost = tk.BooleanVar(value=True)
        self.v_wire = tk.BooleanVar(value=False)
        self.v_mode = tk.StringVar(value="Textured")
        self.v_link = tk.BooleanVar(value=False)
        self.fv = {n: tk.DoubleVar(value=v) for n, v in (("ox", 0.0), ("oy", 0.0), ("oz", 0.0), ("rx", 0.0), ("ry", 0.0), ("rz", 0.0), ("sc", 1.0))}
        self.v_flipb = tk.BooleanVar(value=False)
        self.v_flipu = tk.BooleanVar(value=False)
        self.v_roll = tk.IntVar(value=0)
        self.v_seq = tk.StringVar()
        self.v_frame = tk.DoubleVar(value=0.0)
        self.v_speed = tk.StringVar(value="1x")
        self.v_bone = tk.StringVar()
        self.v_bones = tk.BooleanVar(value=True)
        self.hv = [tk.DoubleVar(value=0.0) for _ in range(6)]
        self.v_hscope = tk.StringVar(value="all")
        self.v_make = {k: tk.BooleanVar(value=True) for k in "vpw"}
        self.v_tris = {k: tk.IntVar(value=BUDGET[k]) for k in "vpw"}
        self.v_texsize = {k: tk.StringVar(value=str(TEXSIZE[k])) for k in "vpw"}
        self.v_dither = tk.BooleanVar(value=False)
        self.v_bright = tk.DoubleVar(value=1.0)
        self.v_repair = tk.BooleanVar(value=True)
        self.v_upscale = tk.BooleanVar(value=False)
        self.looks: dict = {}
        self.v_out = tk.StringVar(value=str(Path.home() / "H9 weapons"))
        self.v_game = tk.StringVar()
        self.v_sub = tk.StringVar(value="h9")
        self.status = tk.StringVar(value="Pick a weapon mesh on the WEAPON tab.")
        self._build()
        theme.autowrap(self.root)
        self.fam_files = self._families()
        self.cb_family.configure(values=sorted(self.fam_files))
        self.load_player(HERE / "model" / "players" / "gordon.mdl")
        self.refresh_library()
        if self.fam_files:
            self.v_family.set(self._donor_names()[0])
            self.pick_family()
        root.after(80, self._poll)
        root.after(40, self._tick)

    # ---- layout --------------------------------------------------------------------------------------------------
    def _build(self):
        r = self.root
        self.banner = Banner(r, asset("h9bg.jpg"), TITLE)
        self.banner.set_sub("Any weapon mesh in, v_ p_ w_ Specialists models out")
        self.banner.pack(fill="x")
        body = ttk.Frame(r)
        body.pack(fill="both", expand=True, padx=10, pady=(4, 8))
        left = ttk.Frame(body, width=420)
        left.pack(side="left", fill="y", padx=(0, 8))
        left.pack_propagate(False)
        right = ttk.Frame(body)
        right.pack(side="left", fill="both", expand=True)
        self.nb = ttk.Notebook(left)
        self.nb.pack(fill="both", expand=True)
        self._tab_weapon()
        self._tab_place()
        self._tab_hands()
        self._tab_check()
        self._tab_save()
        logf = ttk.Frame(left)
        logf.pack(fill="x", pady=(6, 0))
        self.progress = ttk.Progressbar(logf, mode="indeterminate")
        self.progress.pack(fill="x")
        self.log_text = tk.Text(logf, height=8, bg=theme.SURFACE, fg=theme.MUTED, font=theme.MONO, bd=0, wrap="word",
                                highlightthickness=1, highlightbackground=theme.LINE, insertbackground=theme.ACCENT)
        self.log_text.pack(fill="x", pady=(4, 0))
        self.log_text.configure(state="disabled")
        ttk.Label(left, textvariable=self.status, style="Muted.TLabel", wraplength=380).pack(fill="x", pady=(4, 0))
        bar = ttk.Frame(right)
        bar.pack(fill="x")
        for key, text in (("place", "Place"), ("donor", "Donor | Yours"), ("result", "Result"), ("all", "All three")):
            ttk.Radiobutton(bar, text=text, value=key, variable=self.v_view, command=self.refresh).pack(side="left", padx=4)
        ttk.Label(bar, text="   drag to:", style="Muted.TLabel").pack(side="left")
        for key, text in MODES:
            ttk.Radiobutton(bar, text=text, value=key, variable=self.v_edit, command=self._edit_changed).pack(side="left", padx=3)
        bar2 = ttk.Frame(right)
        bar2.pack(fill="x", pady=(4, 4))
        cb = ttk.Combobox(bar2, textvariable=self.v_mode, values=["Textured", "Flat", "Normals"], state="readonly", width=10)
        cb.pack(side="left")
        cb.bind("<<ComboboxSelected>>", lambda e: self.refresh())
        ttk.Checkbutton(bar2, text="Wireframe", variable=self.v_wire, command=self.refresh).pack(side="left", padx=6)
        ttk.Checkbutton(bar2, text="Donor weapon ghost", variable=self.v_ghost, command=self.refresh).pack(side="left", padx=6)
        ttk.Button(bar2, text="Reset view", command=lambda: self.viewer.reset_view()).pack(side="right")
        ttk.Button(bar2, text="View defaults", command=self.reset_view_options).pack(side="right", padx=6)
        ttk.Checkbutton(bar2, text="Link views", variable=self.v_link,
                        command=lambda: setattr(self.viewer, "link", bool(self.v_link.get()))).pack(side="right", padx=8)
        self.viewer = Viewer(right)
        self.viewer.pack(fill="both", expand=True)
        self.viewer.edit = self._drag_edit
        self.viewer.edit_end = self._drag_end
        self.viewer.wheel_edit = self._wheel_edit
        self.viewer.click_edit = self._click_edit
        self.viewer.canvas.configure(takefocus=1)
        self.viewer.canvas.bind("<Enter>", lambda e: self.viewer.canvas.focus_set())
        self.viewer.canvas.bind("<Key>", self._key_edit)
        an = ttk.Frame(right)
        an.pack(fill="x", pady=(6, 0))
        self.btn_play = ttk.Button(an, text="Play", width=7, command=self.toggle_play)
        self.btn_play.pack(side="left")
        self.seq_box = ttk.Combobox(an, textvariable=self.v_seq, state="readonly", width=34)
        self.seq_box.pack(side="left", padx=6)
        self.seq_box.bind("<<ComboboxSelected>>", lambda e: self.pick_seq())
        self.frame_scale = ttk.Scale(an, from_=0, to=30, variable=self.v_frame, command=lambda v: self.refresh())
        self.frame_scale.pack(side="left", fill="x", expand=True, padx=6)
        self.lbl_frame = ttk.Label(an, text="frame 0", style="Muted.TLabel", width=12)
        self.lbl_frame.pack(side="left")
        sp = ttk.Combobox(an, textvariable=self.v_speed, values=["0.25x", "0.5x", "1x", "2x"], state="readonly", width=6)
        sp.pack(side="left", padx=(6, 0))
        self.lbl_posed = ttk.Label(right, text="", style="Muted.TLabel")
        self.lbl_posed.pack(fill="x")

    def _page(self, title):
        """A tab that scrolls when it is taller than the window; returns the frame to fill."""
        sf = ScrollFrame(self.nb)
        self.nb.add(sf, text=title)
        self._last_page = sf
        return sf.inner

    def _section(self, parent, title):
        ttk.Label(parent, text=title, style="Head.TLabel").pack(anchor="w", pady=(10, 2))

    def _row(self, parent, label, var, browse=None, width=28):
        f = ttk.Frame(parent)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text=label, width=9).pack(side="left")
        ttk.Entry(f, textvariable=var, width=width).pack(side="left", fill="x", expand=True)
        if browse:
            ttk.Button(f, text="...", width=3, command=browse).pack(side="left", padx=(4, 0))
        return f

    # ---- tab 1: weapon ------------------------------------------------------------------------------------------
    def _tab_weapon(self):
        t = self._page("1  WEAPON")
        self._section(t, "THE WEAPON")
        self._row(t, "Mesh", self.v_src, self.pick_src)
        self._row(t, "Picture", self.v_tex, self.pick_tex)
        ttk.Label(t, text="Reads " + ", ".join(EXTENSIONS) + ". A picture here replaces the one in the file.", style="Muted.TLabel",
                  wraplength=360).pack(anchor="w", pady=4)
        f0 = ttk.Frame(t)
        f0.pack(fill="x", pady=2)
        ttk.Label(f0, text="Stock", width=9).pack(side="left")
        self.v_stock = tk.StringVar()
        self.stock = self._stock_models()
        self.cb_stock = ttk.Combobox(f0, textvariable=self.v_stock, state="readonly", width=20, values=sorted(self.stock))
        self.cb_stock.pack(side="left")
        self.cb_stock.bind("<<ComboboxSelected>>", lambda e: self.pick_stock())
        ttk.Label(t, text="Or start from a stock Specialists weapon (the arms are left out).",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=2)
        self._row(t, "Name", self.v_name)
        self.btn_load = ttk.Button(t, text="LOAD THE WEAPON", style="Accent.TButton", command=self.load_weapon)
        self.btn_load.pack(fill="x", pady=(8, 2))
        self.lbl_weapon = ttk.Label(t, text="", style="Muted.TLabel", wraplength=360, justify="left")
        self.lbl_weapon.pack(anchor="w", pady=4)
        self._section(t, "DONOR  (skeleton, animations, arms)")
        f = ttk.Frame(t)
        f.pack(fill="x")
        ttk.Label(f, text="Family", width=9).pack(side="left")
        self.cb_family = ttk.Combobox(f, textvariable=self.v_family, state="readonly", width=20)
        self.cb_family.pack(side="left")
        self.cb_family.bind("<<ComboboxSelected>>", lambda e: self.pick_family())
        for k in "vpw":
            self._row(t, "%s_" % k, self.v_donor[k], lambda k=k: self.pick_donor(k))
        self._row(t, "Library", self.v_lib, self.pick_library)
        self.lbl_lib = ttk.Label(t, text="", style="Muted.TLabel", wraplength=360, justify="left")
        self.lbl_lib.pack(anchor="w")
        ttk.Label(t, text="Pick the donor held like your weapon: a pistol for a pistol, a rifle for a rifle, the katana for a sword.",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=4)
        self._section(t, "PLAYER  (holds the p_ weapon)")
        self._row(t, "Player", self.v_player, self.pick_player)
        ttk.Label(t, text="Any Specialists player .mdl. Action Gordon is built in.", style="Muted.TLabel",
                  wraplength=360).pack(anchor="w", pady=2)

    # ---- tab 2: place -------------------------------------------------------------------------------------------
    def _tab_place(self):
        t = self._page("2  PLACE")
        self._section(t, "WHICH MODEL")
        for k in "vpw":
            ttk.Radiobutton(t, text=VNAME[k], value=k, variable=self.v_variant, command=self.pick_variant).pack(anchor="w")
        self._section(t, "POSITION  (X forward, Y left, Z up)")
        g = ttk.Frame(t)
        g.pack(fill="x")
        for i, (lab, keys) in enumerate((("Move", ("ox", "oy", "oz")), ("Turn deg", ("rx", "ry", "rz")))):
            ttk.Label(g, text=lab, width=9).grid(row=i, column=0, sticky="w", pady=2)
            for j, kname in enumerate(keys):
                sp = ttk.Spinbox(g, textvariable=self.fv[kname], from_=-400, to=400, increment=0.5, width=7, command=self.from_fields)
                sp.grid(row=i, column=1 + j, padx=2)
                sp.bind("<Return>", lambda e: self.from_fields())
                sp.bind("<FocusOut>", lambda e: self.from_fields())
        ttk.Label(g, text="Size", width=9).grid(row=2, column=0, sticky="w", pady=2)
        sp = ttk.Spinbox(g, textvariable=self.fv["sc"], from_=0.2, to=5, increment=0.02, width=7, command=self.from_fields)
        sp.grid(row=2, column=1, padx=2)
        sp.bind("<Return>", lambda e: self.from_fields())
        sp.bind("<FocusOut>", lambda e: self.from_fields())
        n = ttk.Frame(t)
        n.pack(fill="x", pady=(6, 2))
        ttk.Label(n, text="Nudge by", width=9).pack(side="left")
        ttk.Combobox(n, textvariable=self.v_step, values=["0.1", "0.5", "1", "2", "5"], width=5, state="readonly").pack(side="left")
        ttk.Label(n, text="units / degrees", style="Muted.TLabel").pack(side="left", padx=4)
        ttk.Label(t, text="In the view: arrows move, PgUp / PgDn push in and out, A D W S Q E turn, + / - size. "
                          "Shift is fine, Ctrl is coarse. Ctrl + wheel sizes, Shift + wheel pushes.",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=(2, 4))
        for r_, (lab, axis) in enumerate((("fwd / back", 0), ("left / right", 1), ("up / down", 2))):
            f = ttk.Frame(t)
            f.pack(fill="x", pady=1)
            ttk.Label(f, text=lab, width=12).pack(side="left")
            ttk.Button(f, text="-", width=3, command=lambda a=axis: self.nudge_move(a, -1)).pack(side="left")
            ttk.Button(f, text="+", width=3, command=lambda a=axis: self.nudge_move(a, 1)).pack(side="left", padx=2)
            ttk.Label(f, text="   turn about " + "XYZ"[axis], width=15).pack(side="left")
            ttk.Button(f, text="-", width=3, command=lambda a=axis: self.nudge_turn(a, -1)).pack(side="left")
            ttk.Button(f, text="+", width=3, command=lambda a=axis: self.nudge_turn(a, 1)).pack(side="left", padx=2)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=1)
        ttk.Label(f, text="size", width=12).pack(side="left")
        ttk.Button(f, text="-", width=3, command=lambda: self.nudge_scale(-1)).pack(side="left")
        ttk.Button(f, text="+", width=3, command=lambda: self.nudge_scale(1)).pack(side="left", padx=2)
        self._section(t, "ORIENTATION")
        f = ttk.Frame(t)
        f.pack(fill="x")
        ttk.Checkbutton(f, text="Muzzle the other way", variable=self.v_flipb, command=self.from_fields).pack(side="left")
        ttk.Checkbutton(f, text="Upside down", variable=self.v_flipu, command=self.from_fields).pack(side="left", padx=10)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=4)
        ttk.Button(f, text="Roll 90", command=self.roll90).pack(side="left")
        ttk.Button(f, text="Auto fit again", command=self.autofit).pack(side="left", padx=6)
        ttk.Button(f, text="Same turn on all", command=self.copy_orientation).pack(side="left")
        self.btn_pose = ttk.Button(t, text="Place in the shown pose", command=self.set_placing_pose)
        self.btn_pose.pack(fill="x", pady=(4, 0))
        self.lbl_fit = ttk.Label(t, text="", style="Muted.TLabel", wraplength=360, justify="left")
        self.lbl_fit.pack(anchor="w", pady=4)
        self._section(t, "MOVING PARTS  (magazine, slide, bolt)")
        self.tree = ttk.Treeview(t, columns=("tris", "bone"), height=5, selectmode="browse")
        self.tree.heading("#0", text="piece")
        self.tree.heading("tris", text="triangles")
        self.tree.heading("bone", text="rides on")
        self.tree.column("#0", width=70)
        self.tree.column("tris", width=80)
        self.tree.column("bone", width=180)
        self.tree.pack(fill="x")
        self.tree.bind("<<TreeviewSelect>>", self.pick_island)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=3)
        self.cb_bone = ttk.Combobox(f, textvariable=self.v_bone, state="readonly", width=24)
        self.cb_bone.pack(side="left")
        ttk.Button(f, text="Set", command=self.set_island_bone).pack(side="left", padx=4)
        ttk.Button(f, text="Clear", command=lambda: self.pick_island(clear=True)).pack(side="left")

    # ---- tab 3: hands -------------------------------------------------------------------------------------------
    HAND_LABELS = ("Move X", "Move Y", "Move Z", "Turn X", "Turn Y", "Turn Z")

    def _tab_hands(self):
        t = self._page("3  HANDS")
        self.nb_tabs_hands = self._last_page
        self._section(t, "HANDS  (v_ model)")
        ttk.Label(t, text="Pick a bone, then turn or move it. Pose every animation at once, one animation, or set keys on single frames "
                          "of the animation shown below the view (keys blend between frames). The layers add up.",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=(6, 2))
        ttk.Checkbutton(f, text="Show the bones", variable=self.v_bones, command=self.refresh).pack(side="left")
        ttk.Label(f, text="  or click a joint in the view", style="Muted.TLabel").pack(side="left")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=(2, 4))
        ttk.Label(f, text="Applies to", width=9).pack(side="left")
        for val, lab in (("all", "All animations"), ("anim", "This animation"), ("frame", "This frame")):
            ttk.Radiobutton(f, text=lab, value=val, variable=self.v_hscope, command=self.hand_pick).pack(side="left", padx=4)
        self.htree = ttk.Treeview(t, columns=("set",), height=8, selectmode="browse")
        self.htree.heading("#0", text="bone")
        self.htree.heading("set", text="posed")
        self.htree.column("#0", width=250)
        self.htree.column("set", width=60, anchor="center")
        self.htree.pack(fill="x")
        self.htree.bind("<<TreeviewSelect>>", self.hand_pick)
        g = ttk.Frame(t)
        g.pack(fill="x", pady=(8, 2))
        self.hscales = []
        for j, lab in enumerate(self.HAND_LABELS):
            ttk.Label(g, text=lab, width=8).grid(row=j, column=0, sticky="w", pady=1)
            lim = 8.0 if j < 3 else 90.0
            sc = ttk.Scale(g, from_=-lim, to=lim, variable=self.hv[j], command=lambda v, j=j: self.hand_slide(j))
            sc.grid(row=j, column=1, sticky="ew", padx=4)
            ttk.Label(g, textvariable=self.hv[j], width=6).grid(row=j, column=2)
            self.hscales.append(sc)
        g.columnconfigure(1, weight=1)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=6)
        ttk.Button(f, text="Reset bone", command=self.hand_reset_bone).pack(side="left")
        ttk.Button(f, text="Reset all", command=self.hand_reset_all).pack(side="left", padx=6)
        ttk.Button(f, text="Parent", width=7, command=lambda: self.hand_walk(-1)).pack(side="left")
        ttk.Button(f, text="Child", width=7, command=lambda: self.hand_walk(1)).pack(side="left", padx=6)
        self.lbl_hand = ttk.Label(t, text="", style="Muted.TLabel", wraplength=360, justify="left")
        self.lbl_hand.pack(anchor="w", pady=4)
        self.nb.bind("<<NotebookTabChanged>>", self.tab_changed)

    def tab_changed(self, e=None):
        if self.nb.select() == str(self.nb_tabs_hands) and "v" in self.donors:
            if self.k != "v":
                self.v_variant.set("v")
                self.pick_variant()
            self.fill_hand_tree()
            self.refresh()

    def hand_bones(self):
        d = self.donors.get("v")
        if d is None:
            return []
        return [b for b in range(len(d.bones)) if b not in d.weapon_bones]

    def fill_hand_tree(self):
        d = self.donors.get("v")
        self.htree.delete(*self.htree.get_children())
        if d is None:
            self.lbl_hand.config(text="Pick a donor family on the WEAPON tab first.")
            return
        keep = set(self.hand_bones())
        for b in sorted(keep):
            par = d.bones[b][1]
            self.htree.insert(str(par) if par in keep else "", "end", iid=str(b), text=d.bones[b][0],
                              values=("*" if self._hand_has(b) else "",), open=True)
        if self.hand_sel in keep:
            self.htree.selection_set(str(self.hand_sel))
        self.lbl_hand.config(text="%d bones can be posed." % len(keep))









    def _hand_seq(self):
        return int(self.cur_seq())

    def _hand_frame(self):
        return int(round(float(self.v_frame.get())))

    def _hand_has(self, b):
        return b in self.hand or any(b in d for d in self.hand_anim.values()) or any(b in d for d in self.hand_key.values())

    def _hand_value(self, b):
        """The six numbers the sliders show for a bone in the chosen scope (for a key: the blend of the keys at this frame)."""
        sc = self.v_hscope.get()
        sq = self._hand_seq()
        if sc == "all":
            return list(self.hand.get(b, [0.0] * 6))
        if sc == "anim":
            return list(self.hand_anim.get(sq, {}).get(b, [0.0] * 6))
        keys = self.hand_key.get(sq, {}).get(b, {})
        if not keys:
            return [0.0] * 6
        fs = sorted(keys)
        arr = np.array([keys[f] for f in fs], dtype=np.float64)
        return [float(np.interp(self._hand_frame(), fs, arr[:, j])) for j in range(6)]

    def _hand_store(self, b, v):
        sc = self.v_hscope.get()
        sq = self._hand_seq()
        if sc == "all":
            self.hand[b] = v
        elif sc == "anim":
            self.hand_anim.setdefault(sq, {})[b] = v
        else:
            self.hand_key.setdefault(sq, {}).setdefault(b, {})[self._hand_frame()] = v

    def hand_sync(self):
        """Puts the sliders on the numbers of the picked bone in the chosen scope (at the shown animation and frame)."""
        if self.hand_sel is None:
            return
        self._lock_vars = True
        v = self._hand_value(self.hand_sel)
        for j in range(6):
            self.hv[j].set(round(v[j], 2))
        self._lock_vars = False
        sq = self._hand_seq()
        fr = sorted(self.hand_key.get(sq, {}).get(self.hand_sel, {}))
        d = self.donors.get("v")
        name = d.sequences[sq] if d is not None and sq < len(d.sequences) else str(sq)
        self.lbl_hand.config(text="Animation: %s, frame %d.%s" % (name, self._hand_frame(), ("  Keys on this bone: frames " + ", ".join(map(str, fr))) if fr else ""))

    def hand_pick(self, e=None):
        s = self.htree.selection()
        self.hand_sel = int(s[0]) if s else None
        self.hand_sync()
        self.refresh()

    def hand_slide(self, j):
        if self._lock_vars or self.hand_sel is None:
            return
        v = self._hand_value(self.hand_sel)
        v[j] = round(float(self.hv[j].get()), 2)
        self.hv[j].set(v[j])
        self._hand_store(self.hand_sel, v)
        self.hand_changed()

    def hand_reset_bone(self):
        b = self.hand_sel
        if b is None:
            return
        sc = self.v_hscope.get()
        sq = self._hand_seq()
        if sc == "all":
            self.hand.pop(b, None)
        elif sc == "anim":
            self.hand_anim.get(sq, {}).pop(b, None)
        else:
            self.hand_key.get(sq, {}).get(b, {}).pop(self._hand_frame(), None)
        self.hand_sync()
        self.hand_changed()

    def hand_reset_all(self):
        self.hand.clear()
        self.hand_anim.clear()
        self.hand_key.clear()
        self.hand_sync()
        self.hand_changed()

    def hand_edit(self):
        """The hand pose as a core/handpose.Edit (units and radians)."""
        def rad(v):
            a = np.asarray(v, dtype=np.float64).copy()
            a[3:] = np.radians(a[3:])
            return a

        return H.Edit({b: rad(v) for b, v in self.hand.items()},
                      {s: {b: rad(v) for b, v in d.items()} for s, d in self.hand_anim.items()},
                      {s: {b: {f: rad(v) for f, v in fr.items()} for b, fr in d.items()} for s, d in self.hand_key.items()})

    def hand_changed(self):
        d = self.donors.get("v")
        if d is None or self.hand_base is None:
            return
        edit = self.hand_edit()
        d.mdl = self.hand_base.with_hand(edit) if not edit.empty() else self.hand_base
        d.ref_world = None
        for b in self.hand_bones():
            if self.htree.exists(str(b)):
                self.htree.set(str(b), "set", "*" if self._hand_has(b) else "")
        self.results.pop("v", None)
        self.refresh()

    def build_donor(self, k):
        """The donor as it is built: for the v_ model, with the hand pose written into its animations."""
        d = self.donors[k]
        if k == "v" and self.hand_base is not None:
            edit = self.hand_edit()
            if not edit.empty():
                import copy
                e = copy.copy(d)
                e.mdl = H.apply(self.hand_base, edit, self.log)
                return e
        return d

    def hand_walk(self, step):
        d = self.donors.get("v")
        if d is None or self.hand_sel is None:
            return
        keep = set(self.hand_bones())
        if step < 0:
            n = d.bones[self.hand_sel][1]
        else:
            kids = [b for b in d.children[self.hand_sel] if b in keep]
            n = kids[0] if kids else -1
        if n in keep:
            self.htree.selection_set(str(n))
            self.htree.see(str(n))







    def bone_overlay(self, now):
        """(segments, the picked joint's points, its labels) of the arm skeleton in a pose."""
        d = self.donors["v"]
        keep = set(self.hand_bones())
        segs = [(now[d.bones[b][1]][:, 3], now[b][:, 3]) for b in keep if d.bones[b][1] in keep]
        pts, labels = [], []
        if self.hand_sel in keep:
            pts.append(now[self.hand_sel][:, 3])
            labels.append(d.bones[self.hand_sel][0])
        return segs, pts, labels

    def _click_bone(self, pane, x, y, cam, w, h):
        if self.k != "v" or "v" not in self.donors or not self.v_bones.get():
            return False
        now = self.poses("v")[0]
        keep = self.hand_bones()
        P = np.array([now[b][:, 3] for b in keep])
        sx, sy, depth = cam.project(P, w, h)
        dist = np.hypot(sx - x, sy - y)
        i = int(np.argmin(dist))
        if dist[i] > 16.0:
            return False
        self.htree.selection_set(str(keep[i]))
        self.htree.see(str(keep[i]))
        return True

    # ---- tab 4 and 5 --------------------------------------------------------------------------------------------
    def _tab_check(self):
        t = self._page("4  CHECK")
        self._section(t, "BUILD AND CHECK")
        ttk.Button(t, text="BUILD AND CHECK NOW", style="Accent.TButton", command=self.build).pack(fill="x", pady=4)
        ttk.Label(t, text="Builds the models ticked on the SAVE tab, reads each file back and checks the donor's data, the engine "
                          "limits and the weapon's size and place. The Result view shows the built file.", style="Muted.TLabel",
                  wraplength=360).pack(anchor="w", pady=4)
        self.txt_check = tk.Text(t, height=26, bg=theme.SURFACE, fg=theme.TEXT, font=theme.MONO, bd=0, wrap="word",
                                 highlightthickness=1, highlightbackground=theme.LINE)
        self.txt_check.pack(fill="both", expand=True)
        self.txt_check.tag_configure("ok", foreground=theme.GOOD)
        self.txt_check.tag_configure("warn", foreground=theme.WARN)
        self.txt_check.tag_configure("fail", foreground=theme.BAD)
        self.txt_check.tag_configure("info", foreground=theme.MUTED)
        self._section(t, "LOOK CHECK AND SELF-REPAIR")
        ttk.Checkbutton(t, text="Repair by itself after building", variable=self.v_repair).pack(anchor="w", pady=1)
        ttk.Checkbutton(t, text="Make a small source picture bigger (upscale)", variable=self.v_upscale).pack(anchor="w", pady=1)
        ttk.Button(t, text="Show the six views of the model shown", command=self.show_look).pack(anchor="w", pady=4)
        self._section(t, "BY HAND")
        f = ttk.Frame(t)
        f.pack(fill="x")
        ttk.Button(f, text="Paint the picture ...", command=self.open_paint).pack(side="left")
        ttk.Button(f, text="Back to the picture as loaded", command=self.drop_paint).pack(side="left", padx=6)
        ttk.Button(t, text="Your own picture, or move and stretch the texture ...", command=self.open_texture).pack(fill="x", pady=(4, 0))
        ttk.Label(t, text="The paint editor opens in its own window: brush, eraser (back to the picture as loaded), pick colour, fill, "
                          "heal, clone and blur, on the flat picture or on the weapon in 3D. Apply makes it the weapon's picture for "
                          "every model; build again to see it. The self-repair never paints over it.", style="Muted.TLabel",
                  wraplength=360).pack(anchor="w", pady=(2, 4))
        ttk.Label(t, text="The look check draws the weapon as it came in and as it was built, from six sides, unlit, and compares them "
                          "pixel by pixel. Colour off: the mean difference (0 to 255). Bad: pixels off by more than 90. Shape off: pixels "
                          "only one of the two covers. The self-repair builds again with more triangles, a bigger picture or dithering "
                          "and keeps a change only when the weapon looks closer to the original; the log says what was kept. Upscaling "
                          "uses the H9 Upscaler's AI model when tools/upscaler_gui is beside this tool (all on this computer), "
                          "otherwise a plain enlargement.", style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=(2, 4))

    def show_look(self):
        k = self.k
        if k not in self.results or self.weapon is None:
            messagebox.showinfo("Look check", "Build the %s_ model first." % k)
            return

        def done(r):
            from PIL import Image, ImageTk
            rows = [np.concatenate(trip, axis=1) for trip in r["images"]]
            sheet = np.concatenate(rows, axis=0)
            win = tk.Toplevel(self.root)
            win.title("%s_ look check: original | built | where they differ (red: colour, blue: shape)" % k)
            win.configure(bg=theme.BG)
            h = max(300, self.root.winfo_screenheight() - 160)
            s = min(1.0, h / sheet.shape[0])
            im = Image.fromarray(sheet)
            if s < 1.0:
                im = im.resize((int(sheet.shape[1] * s), int(sheet.shape[0] * s)), Image.LANCZOS)
            ph = ImageTk.PhotoImage(im)
            lab = tk.Label(win, image=ph, bg=theme.BG)
            lab.image = ph
            lab.pack()
            self.status.set("Look check of %s_: %s" % (k, self.look_line(r)))

        d = self.build_donor(k)
        self.run_proc("drawing the look check", "look", (self.weapon, d, self.weapon.fit(d), self.pl[k], self.results[k]), done)

    PAINT_MAX = 1024

    def _paint_size(self, img):
        s = min(1.0, self.PAINT_MAX / max(img.width, img.height))
        return (max(16, int(img.width * s)), max(16, int(img.height * s)))

    def open_texture(self):
        if self.weapon is None:
            messagebox.showinfo("Texture", "Load a weapon first.")
            return
        if self.busy:
            messagebox.showinfo("Texture", "Wait for the job that is running.")
            return
        from ui import texedit as TE
        try:
            TE.TextureEditor(self, self.edit_data("paint"))
        except Exception as e:  # noqa: BLE001
            messagebox.showerror("Texture", "The editor could not open:\n%s" % e)
            print(traceback.format_exc(), file=sys.stderr)

    def open_paint(self):
        if self.weapon is None:
            messagebox.showinfo("Paint", "Load a weapon first.")
            return
        if self.busy:
            messagebox.showinfo("Paint", "Wait for the job that is running.")
            return
        from ui import editors as ED
        try:
            ED.PaintEditor(self, self.edit_data("paint"))
        except Exception as e:  # noqa: BLE001
            messagebox.showerror("Paint", "The editor could not open:\n%s" % e)
            print(traceback.format_exc(), file=sys.stderr)

    def edit_data(self, kind):
        from PIL import Image
        img = self.weapon.src.texture.convert("RGB")
        size = self._paint_size(img)
        base = (self.tex_loaded or img).convert("RGB").resize(size, Image.LANCZOS)
        v = self.wview
        return {"picture": np.asarray(img.resize(size, Image.LANCZOS)), "baked": np.asarray(base), "pos": v.pos, "uv": v.uv,
                "faces": v.faces, "facing": "+x"}

    def edit_apply(self, kind, payload):
        from PIL import Image
        self.set_picture(Image.fromarray(np.asarray(payload["picture"], dtype=np.uint8)))
        self.status.set("The painted picture is the weapon's now: build again to see it in the models.")

    def drop_paint(self):
        if self.weapon is None or self.tex_loaded is None or self.weapon.src.texture is self.tex_loaded:
            return
        if not messagebox.askyesno("Paint", "Put back the picture as it was loaded and drop the painting?"):
            return
        self.set_picture(self.tex_loaded)
        self.status.set("The picture is back as it was loaded: build again to see it in the models.")

    def set_picture(self, img):
        from ui.preview import tex_array
        self.weapon.src.texture = img
        self.wview.tex = tex_array(img)
        self.results, self.checks, self.looks = {}, {}, {}
        self.show_checks()
        self.refresh()

    @staticmethod
    def look_line(q):
        b = q["body"]
        return "colour off %.1f, bad %.1f%%, shape off %.1f%%" % (b["colour"], 100 * b["bad"], 100 * b["silhouette"])

    def _tab_save(self):
        t = self._page("5  SAVE")
        self._section(t, "WHAT TO MAKE")
        for k in "vpw":
            f = ttk.Frame(t)
            f.pack(fill="x", pady=2)
            ttk.Checkbutton(f, text="%s_" % k, variable=self.v_make[k], width=5).pack(side="left")
            ttk.Label(f, text="triangles", style="Muted.TLabel").pack(side="left")
            ttk.Spinbox(f, textvariable=self.v_tris[k], from_=200, to=6000, increment=100, width=6).pack(side="left", padx=4)
            ttk.Label(f, text="picture", style="Muted.TLabel").pack(side="left")
            ttk.Combobox(f, textvariable=self.v_texsize[k], values=["64", "128", "256", "512"], state="readonly", width=5).pack(side="left", padx=4)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=4)
        ttk.Checkbutton(f, text="dither the picture", variable=self.v_dither).pack(side="left")
        ttk.Label(f, text="   brightness", style="Muted.TLabel").pack(side="left")
        ttk.Spinbox(f, textvariable=self.v_bright, from_=0.4, to=1.6, increment=0.05, width=5).pack(side="left", padx=4)
        ttk.Button(f, text="Defaults", width=9, command=self.reset_build_options).pack(side="right")
        ttk.Label(t, text="The engine allows 2048 vertices a model; the program lowers the triangles when the arms leave too little room. "
                          "A bright steel picture can look washed out in game: try brightness 0.8.",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w")
        self._section(t, "WHERE TO")
        self._row(t, "Folder", self.v_out, self.pick_out)
        self.btn_save = ttk.Button(t, text="BUILD AND SAVE", style="Accent.TButton", command=self.save)
        self.btn_save.pack(fill="x", pady=(8, 2))
        ttk.Label(t, text="Writes the models, their pictures, credits.txt and a .h9wm.json (redo the job with h9wm make --project) "
                          "to <folder>\\<name>.", style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=4)
        self._section(t, "INSTALL IN THE GAME")
        self._row(t, "Game", self.v_game, self.pick_game)
        self._row(t, "Folder", self.v_sub, None)
        ttk.Button(t, text="Folders to defaults", command=self.reset_locations).pack(anchor="w", pady=2)
        ttk.Button(t, text="Install the saved models", command=self.install).pack(fill="x", pady=4)
        ttk.Label(t, text="Pick the game's ts folder. The models go to models\\<folder>; the weapon table must name them.",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w")

    # ---- small helpers ------------------------------------------------------------------------------------------
    def log(self, text):
        self.log_text.configure(state="normal")
        self.log_text.insert("end", text + "\n")
        self.log_text.see("end")
        self.log_text.configure(state="disabled")

    def pick_src(self):
        p = filedialog.askopenfilename(title="Weapon mesh", filetypes=[("Models", " ".join("*" + e for e in EXTENSIONS)), ("All", "*.*")])
        if p:
            self.v_src.set(p)
            if self.v_name.get() in ("", "weapon"):
                n = "".join(c for c in Path(p).stem.lower() if c.isalnum() or c in "_-")[:24]
                self.v_name.set(n or "weapon")
            self.load_weapon()

    def _library_dirs(self):
        """The folders weapons are taken from besides the bundled ones: the chosen library, the game's models folder, and the models
        folder of the checkout this program sits in."""
        out = []
        for d in (self.v_lib.get().strip(), os.path.join(self.v_game.get().strip(), "models") if self.v_game.get().strip() else "",
                  os.path.join(self.v_game.get().strip(), "ts", "models") if self.v_game.get().strip() else "",
                  *J.library_dirs()):
            if d and os.path.isdir(d) and os.path.normcase(os.path.abspath(d)) not in [os.path.normcase(os.path.abspath(x)) for x in out]:
                out.append(d)
        return out

    def _families(self):
        """{family: {'v': path, 'p': path, 'w': path}} of the bundled weapons plus every library folder; the bundled ones win a clash."""
        fams = {}
        for folder in [str(J.model_dir())] + self._library_dirs():
            for fam, files in bundled_families(folder).items():
                for k, path in files.items():
                    fams.setdefault(fam, {}).setdefault(k, path)
        return fams

    def _donor_names(self):
        """The families that can be a donor on their own: those with a v_ model (the silenced p_-only ones stay reachable by the p_ box)."""
        return sorted(f for f, files in self.fam_files.items() if "v" in files)

    def pick_library(self):
        p = filedialog.askdirectory(title="A folder of v_, p_ and w_ weapon models (the game's ts\\models)")
        if p:
            self.v_lib.set(p)
            self.refresh_library()

    def refresh_library(self):
        self.fam_files = self._families()
        self.cb_family.configure(values=self._donor_names())
        self.stock = self._stock_models()
        self.cb_stock.configure(values=sorted(self.stock))
        n = len(self._donor_names())
        self.lbl_lib.config(text="%d donors in the list." % n)

    def _stock_models(self):
        """{label: path} of the stock weapons: every v_, p_ and w_ model of the donor folder and the library folders."""
        out = {}
        for fam, files in self._families().items():
            for k, p in files.items():
                out["%s_%s" % (k, fam)] = p
        return out

    def pick_stock(self):
        label = self.v_stock.get()
        p = self.stock.get(label)
        if p:
            self.v_src.set(p)
            self.v_name.set("".join(c for c in label.lower() if c.isalnum() or c in "_-")[:24] + "2")
            self.load_weapon()

    def pick_tex(self):
        p = filedialog.askopenfilename(title="Picture", filetypes=[("Pictures", "*.png *.jpg *.jpeg *.bmp *.tga"), ("All", "*.*")])
        if p:
            self.v_tex.set(p)
            # a weapon already loaded is loaded again, so the picture is on it at once
            if self.v_src.get().strip() and os.path.isfile(self.v_src.get().strip()):
                self.load_weapon()

    def pick_out(self):
        p = filedialog.askdirectory(title="Output folder")
        if p:
            self.v_out.set(p)

    def pick_game(self):
        p = filedialog.askdirectory(title="The game's ts folder")
        if p:
            self.v_game.set(p)
            self.refresh_library()

    def pick_donor(self, k):
        p = filedialog.askopenfilename(title="Donor .mdl", filetypes=[("Models", "*.mdl")])
        if p:
            self.v_donor[k].set(p)
            self.load_donors()

    def pick_family(self):
        files = self.fam_files.get(self.v_family.get(), {})
        for k in "vpw":
            self.v_donor[k].set(files.get(k, ""))
        self.load_donors()

    def pick_player(self):
        p = filedialog.askopenfilename(title="Player .mdl", filetypes=[("Models", "*.mdl")])
        if p:
            self.load_player(Path(p))

    # ---- loading ------------------------------------------------------------------------------------------------
    def load_player(self, path):
        try:
            if path and Path(path).is_file():
                self.player = Mdl.load(str(path))
                self.pview = PlayerView(self.player)
                self.v_player.set(str(path))
                self.attach_player()
        except Exception as e:
            self.log("player model: %s" % e)

    def attach_player(self):
        d = self.donors.get("p")
        if self.player is None or d is None:
            return
        d.attach_player(self.player, self.p_ref[0], self.p_ref[1])

    def load_donors(self):
        self.donors, self.dviews, self.fits = {}, {}, {}
        for k in "vpw":
            p = self.v_donor[k].get().strip()
            if p and os.path.isfile(p):
                try:
                    d = Donor(p)
                    self.donors[k] = d
                    self.dviews[k] = DonorView(d)
                except Exception as e:
                    self.log("%s_ donor: %s" % (k, e))
        self.hand, self.hand_anim, self.hand_key, self.hand_sel = {}, {}, {}, None
        self.hand_base = self.donors["v"].mdl if "v" in self.donors else None
        d = self.donors.get("p")
        if d is not None and self.player is not None:
            self.p_ref = (best_player_sequence(self.player, d), 0.0)
            self.attach_player()
        self.recompute_fits()
        self.pick_variant()

    def load_weapon(self):
        path = self.v_src.get().strip()
        if not path or not os.path.isfile(path):
            messagebox.showinfo("Weapon", "Pick a weapon mesh file first.")
            return
        self.run_proc("loading the weapon", "load", (path, self.v_tex.get().strip() or None, self.v_name.get().strip() or "weapon"), self._weapon_loaded)

    def _load_weapon(self, path, tex, name):
        w = Weapon(path, tex, name)
        v = WeaponView(w)
        return w, v

    def _weapon_loaded(self, res):
        self.weapon, self.wview = res
        self.tex_loaded = self.weapon.src.texture
        self.results, self.checks = {}, {}
        w = self.weapon
        self.lbl_weapon.config(text="%d triangles, %d vertices, picture %dx%d, %.1f long.  Barrel found along %s, top along %s.%s" % (
            len(w.src.faces), len(w.src.pos), w.src.texture.size[0], w.src.texture.size[1], w.length, np.round(w.barrel, 2).tolist(),
            np.round(w.up, 2).tolist(), ("  " + "; ".join(w.notes)) if w.notes else ""))
        self.recompute_fits()
        self.nb.select(1)
        self.pick_variant()
        self.status.set("Place the weapon in the hands on the PLACE tab.")

    def recompute_fits(self):
        self.fits = {}
        if self.weapon is None:
            return
        for k, d in self.donors.items():
            self.fits[k] = self.weapon.fit(d)

    # ---- placement ----------------------------------------------------------------------------------------------
    @property
    def k(self):
        return self.v_variant.get()

    def cur(self):
        return self.pl[self.k]

    def pick_variant(self):
        k = self.k
        if k not in self.donors and self.donors:
            k = sorted(self.donors)[0]
            self.v_variant.set(k)
        self.to_fields()
        self.fill_sequences()
        self.fill_islands()
        self.nb_pose_label()
        self.viewer.cams = []
        self.refresh()

    def to_fields(self):
        p = self.cur()
        self._lock_vars = True
        for n, v in zip(("ox", "oy", "oz"), p.off):
            self.fv[n].set(round(v, 3))
        for n, v in zip(("rx", "ry", "rz"), p.rot):
            self.fv[n].set(round(v, 2))
        self.fv["sc"].set(round(p.scale, 4))
        self.v_flipb.set(p.flip_barrel)
        self.v_flipu.set(p.flip_up)
        self.v_roll.set(p.roll)
        self._lock_vars = False

    def from_fields(self):
        if self._lock_vars:
            return
        p = self.cur()
        try:
            p.off = tuple(float(self.fv[n].get()) for n in ("ox", "oy", "oz"))
            p.rot = tuple(float(self.fv[n].get()) for n in ("rx", "ry", "rz"))
            p.scale = max(0.05, float(self.fv["sc"].get()))
        except (tk.TclError, ValueError):
            return
        p.flip_barrel = bool(self.v_flipb.get())
        p.flip_up = bool(self.v_flipu.get())
        self.results.pop(self.k, None)
        self.refresh()

    def step(self):
        try:
            return float(self.v_step.get())
        except ValueError:
            return 1.0

    def nudge_move(self, axis, sign):
        p = self.cur()
        o = list(p.off)
        o[axis] += sign * self.step()
        p.off = tuple(o)
        self.changed()

    def nudge_turn(self, axis, sign):
        p = self.cur()
        Rm = rot_axis([1 if i == axis else 0 for i in range(3)], sign * self.step()) @ euler_xyz(p.rot)
        p.rot = euler_from_matrix(Rm)
        self.changed()

    def nudge_scale(self, sign):
        p = self.cur()
        p.scale = max(0.05, p.scale * (1.0 + 0.02 * self.step() * sign))
        self.changed()

    def roll90(self):
        self.cur().roll = (self.cur().roll + 1) % 4
        self.changed()

    def autofit(self):
        self.pl[self.k] = Placement()
        self.changed()

    def copy_orientation(self):
        s = self.cur()
        for k in "vpw":
            if k != self.k:
                self.pl[k].flip_barrel, self.pl[k].flip_up, self.pl[k].roll = s.flip_barrel, s.flip_up, s.roll
                self.results.pop(k, None)
        self.status.set("Flips and roll copied to all models.")

    def changed(self):
        self.results.pop(self.k, None)
        self.to_fields()
        self.refresh()

    def editable(self) -> bool:
        k = self.k
        if k == "p" and self.player is not None:
            return (int(self.cur_seq()), round(self.v_frame.get(), 2)) == (self.p_ref[0], round(self.p_ref[1], 2))
        return int(self.cur_seq()) == 0 and self.v_frame.get() < 0.01

    def set_placing_pose(self):
        if self.k == "p" and self.player is not None:
            self.p_ref = (int(self.cur_seq()), float(self.v_frame.get()))
            self.attach_player()
            self.recompute_fits()
            self.pl["p"] = Placement()
            self.to_fields()
            self.refresh()
            self.status.set("p_ is placed against player sequence %d, frame %d." % (self.p_ref[0], int(self.p_ref[1])))
        else:
            self.v_frame.set(0.0)
            self.v_seq.set(self.seq_box.cget("values")[0] if self.seq_box.cget("values") else "")
            self.refresh()

    def nb_pose_label(self):
        if self.k == "p" and self.player is not None:
            self.btn_pose.config(text="Place against the shown pose")
        else:
            self.btn_pose.config(text="Back to the first frame")

    # ---- mouse editing ------------------------------------------------------------------------------------------
    def reset_build_options(self):
        """What to make, the triangle budgets, picture sizes, dither and brightness back to their defaults."""
        for k in "vpw":
            self.v_make[k].set(True)
            self.v_tris[k].set(BUDGET[k])
            self.v_texsize[k].set(str(TEXSIZE[k]))
        self.v_dither.set(False)
        self.v_bright.set(1.0)

    def reset_locations(self):
        """The save folder, the game folder and the folder under models back to their defaults."""
        self.v_out.set(str(Path.home() / "H9 weapons"))
        self.v_game.set("")
        self.v_sub.set("h9")

    def reset_view_options(self):
        """The viewer's mode, toggles, playback speed and camera back to their defaults."""
        self.v_mode.set("Textured")
        self.v_wire.set(False)
        self.v_ghost.set(True)
        self.v_bones.set(True)
        self.v_link.set(False)
        self.viewer.link = False
        self.v_speed.set("1x")
        self.viewer.reset_view()
        self.refresh()

    def _edit_changed(self):
        self.viewer.cursor = None
        self.viewer.canvas.configure(cursor="fleur" if self.v_edit.get() == "orbit" else "hand2")

    def _edit_pane(self, pane):
        n = len(self.viewer.scenes)
        mode = self.v_view.get()
        if mode == "place":
            return pane == 0
        if mode == "donor":
            return pane == 1
        if mode == "all":
            return pane == 1
        return False

    def _drag_edit(self, pane, dx, dy, cam, button):
        kind = self.v_edit.get()
        if kind in ("orbit", "grip") or self.weapon is None or not self._edit_pane(pane) or not self.editable() or self.k not in self.fits:
            return False
        eye, f, r, u = cam.basis()
        p = self.cur()
        if kind == "move":
            kpx = cam.dist * math.tan(math.radians(cam.fov) * 0.5) * 2.0 / max(1, self.viewer._size[1])
            d = r * dx * kpx - u * dy * kpx
            p.off = tuple(float(a + b) for a, b in zip(p.off, d))
        elif kind in ("rotate", "roll"):
            if kind == "rotate":
                Rd = rot_axis(u, dx * 0.4) @ rot_axis(r, dy * 0.4)
            else:
                Rd = rot_axis(f, dx * 0.4)
            p.rot = euler_from_matrix(Rd @ euler_xyz(p.rot))
        elif kind == "scale":
            p.scale = max(0.05, p.scale * math.exp(-dy * 0.004))
        self.to_fields()
        self.results.pop(self.k, None)
        self.refresh()
        return True

    def _drag_end(self):
        self.refresh()

    def _edit_cam(self):
        """The camera of the pane the weapon is edited in, or None when it cannot be edited now."""
        if self.weapon is None or not self.editable() or self.k not in self.fits:
            return None
        for i, cam in enumerate(self.viewer.cams):
            if self._edit_pane(i):
                return cam
        return None

    def _key_edit(self, e):
        """Arrow keys and letters move, turn and size the weapon as the view sees it (the same axes as the mouse drag)."""
        cam = self._edit_cam()
        if cam is None:
            return None
        key = e.keysym.lower()
        st = self.step() * (0.1 if e.state & 0x1 else 5.0 if e.state & 0x4 else 1.0)
        eye, f, r, u = cam.basis()
        move = {"left": -r, "right": r, "up": u, "down": -u, "prior": f, "next": -f}
        turn = {"a": (u, -1), "d": (u, 1), "w": (r, -1), "s": (r, 1), "q": (f, -1), "e": (f, 1)}
        p = self.cur()
        if key in move:
            p.off = tuple(float(a + b) for a, b in zip(p.off, move[key] * st))
        elif key in turn:
            axis, sign = turn[key]
            p.rot = euler_from_matrix(rot_axis(axis, sign * st) @ euler_xyz(p.rot))
        elif key in ("plus", "equal", "kp_add"):
            p.scale = max(0.05, p.scale * (1.0 + 0.02 * st))
        elif key in ("minus", "underscore", "kp_subtract"):
            p.scale = max(0.05, p.scale * (1.0 - 0.02 * st))
        else:
            return None
        self.changed()
        return "break"

    def _click_edit(self, pane, x, y, cam, w, h):
        """Grip mode: a click on the weapon moves it so that the clicked spot lands where the hand holds the donor weapon."""
        if self.nb.select() == str(self.nb_tabs_hands):
            return self._click_bone(pane, x, y, cam, w, h)
        if self.v_edit.get() != "grip" or not self._edit_pane(pane) or self._edit_cam() is None:
            return False
        d = self.donors.get(self.k)
        if d is None:
            return False
        P = self.wview.bounds(self.fits[self.k], self.cur())
        sx, sy, depth = cam.project(P, w, h)
        near = np.where((np.hypot(sx - x, sy - y) < 14.0) & (depth > 0))[0]
        if len(near) == 0:
            self.status.set("Click the part of the weapon the hand holds.")
            return True
        pick = int(near[np.argmin(depth[near])])
        p = self.cur()
        p.off = tuple(float(a + b) for a, b in zip(p.off, d.grip_point() - P[pick]))
        self.changed()
        self.status.set("That spot is now in the hand. Click another spot to move the grip.")
        return True

    def _wheel_edit(self, e):
        """Ctrl + wheel sizes the weapon, Shift + wheel pushes it along the view direction."""
        cam = self._edit_cam()
        if cam is None or not (e.state & 0x5):
            return False
        sign = 1 if e.delta > 0 else -1
        p = self.cur()
        if e.state & 0x4:
            p.scale = max(0.05, p.scale * (1.0 + 0.02 * self.step() * sign))
        else:
            eye, f, r, u = cam.basis()
            p.off = tuple(float(a + b) for a, b in zip(p.off, f * sign * self.step()))
        self.changed()
        return True

    # ---- pieces -------------------------------------------------------------------------------------------------
    def fill_islands(self):
        self.tree.delete(*self.tree.get_children())
        d = self.donors.get(self.k)
        if self.wview is None or d is None:
            return
        self.cb_bone.configure(values=[d.bones[b][0] for b in d.weapon_bones])
        self.v_bone.set(d.bones[d.weapon_bone][0])
        for i, fs in enumerate(self.wview.islands):
            b = self.assign[self.k].get(i, d.weapon_bone)
            self.tree.insert("", "end", iid=str(i), text="piece %d" % i, values=(len(fs), d.bones[b][0]))
            if i > 200:
                break

    def pick_island(self, e=None, clear=False):
        if clear:
            self.sel_island = None
            self.tree.selection_remove(self.tree.selection())
        else:
            s = self.tree.selection()
            self.sel_island = int(s[0]) if s else None
        self.refresh()

    def set_island_bone(self):
        d = self.donors.get(self.k)
        if d is None or self.sel_island is None:
            return
        name = self.v_bone.get()
        for b in d.weapon_bones:
            if d.bones[b][0] == name:
                if b == d.weapon_bone:
                    self.assign[self.k].pop(self.sel_island, None)
                else:
                    self.assign[self.k][self.sel_island] = b
        self.results.pop(self.k, None)
        self.fill_islands()
        self.tree.selection_set(str(self.sel_island))
        self.refresh()

    # ---- sequences ----------------------------------------------------------------------------------------------
    def driver(self):
        """The model whose sequences move the picture: a player for the p_ model, else the donor."""
        k = self.k
        if k == "p" and self.player is not None:
            return self.player
        d = self.donors.get(k)
        return d.mdl if d else None

    def fill_sequences(self):
        m = self.driver()
        if m is None:
            return
        labels = ["%d  %s" % (i, s["label"] or "") for i, s in enumerate(m.sequences)]
        self.seq_box.configure(values=labels)
        start = self.p_ref[0] if (self.k == "p" and self.player is not None) else 0
        self.v_seq.set(labels[start] if labels else "")
        self.v_frame.set(self.p_ref[1] if (self.k == "p" and self.player is not None) else 0.0)
        self.pick_seq(refresh=False)

    def cur_seq(self):
        try:
            return int(self.v_seq.get().split()[0])
        except (ValueError, IndexError):
            return 0

    def pick_seq(self, refresh=True):
        m = self.driver()
        if m is None:
            return
        n = max(1, m.sequences[self.cur_seq()]["numframes"])
        self.frame_scale.configure(to=max(1, n - 1))
        if refresh:
            self.v_frame.set(0.0)
            self.refresh()

    def toggle_play(self):
        self.playing = not self.playing
        self.viewer.playing = self.playing
        self.btn_play.config(text="Pause" if self.playing else "Play")
        self.last_tick = time.time()
        if not self.playing:
            self.refresh()

    def _tick(self):
        if self.playing:
            m = self.driver()
            if m is not None:
                try:
                    sp = float(self.v_speed.get().rstrip("x"))
                except ValueError:
                    sp = 1.0
                s = m.sequences[self.cur_seq()]
                n = max(1, s["numframes"])
                now = time.time()
                f = self.v_frame.get() + (now - self.last_tick) * max(1.0, s["fps"]) * sp
                self.last_tick = now
                self.v_frame.set(f % n if n > 1 else 0.0)
                self.refresh()
        self.root.after(40, self._tick)

    # ---- drawing ------------------------------------------------------------------------------------------------
    def poses(self, k):
        """(pose now, pose at the placing pose) for the donor's skeleton, and the layers of whatever carries the weapon."""
        d = self.donors[k]
        seq, fr = self.cur_seq(), float(self.v_frame.get())
        if k == "p" and self.player is not None:
            now = mapped_pose(d.mdl, self.player, self.player.pose(seq, fr))
            return now, d.rest(), self.player.pose(seq, fr)
        now = d.world(seq, fr)
        return now, d.rest(), now

    def mode_key(self):
        return {"Textured": "tex", "Flat": "flat", "Normals": "normal"}[self.v_mode.get()]

    def scene_yours(self, k, label="YOURS"):
        d = self.donors[k]
        dv = self.dviews[k]
        now, rest, carrier = self.poses(k)
        layers, textures = [], []
        if k == "p" and self.pview is not None:
            layers.append(self.pview.layer(carrier))
            textures = list(self.pview.textures)
        else:
            ly = dv.layer(now, False)
            if ly is not None:
                layers.append(ly)
            textures = list(dv.textures)
        pts, lines = [], []
        if self.wview is not None and k in self.fits:
            wl, wp = self.wview.layers(self.fits[k], self.cur(), d, now, rest, self.assign[k], self.sel_island)
            base = len(textures)
            textures.append(self.wview.tex)
            for ly in wl:
                if ly.tex is not None:
                    ly.tex = ly.tex + base
            layers += wl
            m0 = self.weapon.muzzle_world(self.fits[k], self.cur())
            mw = self.carry(now, rest, d.weapon_bone, m0)
            pts = [mw]
            lines = [(mw, mw + (self.fits[k].barrel_d * 4.0))]
        if self.v_ghost.get():
            ghost = dv.layer(now if k != "p" else d.rest(), True, 0.0)
            if k == "p":
                ghost = dv.layer(self.poses(k)[0], True, 0.0)
            if ghost is not None:
                ghost.alpha = 0.45
                ghost.vcol = np.broadcast_to(np.array([120, 200, 255.0]), ghost.pos.shape).copy()
                layers.insert(0, ghost)
        labels = None
        if k == "v" and self.v_bones.get() and self.hand_base is not None and self.nb.select() == str(self.nb_tabs_hands):
            segs, jp, jl = self.bone_overlay(now)
            labels = [""] * len(pts) + jl
            lines, pts = lines + segs, pts + jp
        sc = Scene(layers, textures, self.mode_key(), self.v_wire.get(), lines, (92, 255, 168), pts, labels, label,
                   "" if self.editable() else "preview only: editing is off")
        b = []
        for ly in layers:
            b.append(ly.pos.reshape(-1, 3))
        sc.bounds = np.concatenate(b) if b else None
        if self.wview is not None and k in self.fits:
            sc.bounds = self.wview.bounds(self.fits[k], self.cur())
            sc.bounds = np.concatenate([sc.bounds, self.donors[k].weapon_points()[0][np.unique(self.donors[k].weapon_points()[1])]])
        return sc

    @staticmethod
    def carry(now, rest, bone, pt):
        A = now[bone][:, :3] @ rest[bone][:, :3].T
        t = now[bone][:, 3] - A @ rest[bone][:, 3]
        return A @ np.asarray(pt) + t

    def scene_donor(self, k):
        d = self.donors[k]
        dv = self.dviews[k]
        now, rest, carrier = self.poses(k)
        layers, textures = [], []
        if k == "p" and self.pview is not None:
            layers.append(self.pview.layer(carrier))
            textures = list(self.pview.textures)
            base = len(textures)
            ly = dv.layer(now, True)
            if ly is not None:
                ly.tex = ly.tex + base
                layers.append(ly)
            textures += list(dv.textures)
        else:
            layers.append(R.to_layer(d.mdl, dv.g, now))
            textures = list(dv.textures)
        lines, pts, labels = [], [], None
        if k == "v" and self.v_bones.get() and self.hand_base is not None and self.nb.select() == str(self.nb_tabs_hands):
            lines, pts, labels = self.bone_overlay(now)
        sc = Scene(layers, textures, self.mode_key(), self.v_wire.get(), lines, (255, 83, 20), pts, labels, "DONOR", d.name)
        pts = d.weapon_points()
        sc.bounds = pts[0][np.unique(pts[1])]
        return sc

    def scene_result(self, k):
        r = self.results.get(k)
        if r is None:
            return None
        m = Mdl(r.data)
        g = m.geometry()
        seq, fr = self.cur_seq(), float(self.v_frame.get())
        if k == "p" and self.player is not None:
            pose = mapped_pose(m, self.player, self.player.pose(seq, fr))
            ly = R.to_layer(m, g, pose)
            layers = [self.pview.layer(self.player.pose(seq, fr)), ly]
            base = len(self.pview.textures)
            ly.tex = ly.tex + base
            textures = list(self.pview.textures) + [t.rgb() for t in m.textures]
        else:
            pose = m.pose(seq if seq < len(m.sequences) else 0, fr)
            layers = [R.to_layer(m, g, pose)]
            textures = [t.rgb() for t in m.textures]
        sc = Scene(layers, textures, self.mode_key(), self.v_wire.get(), [], (255, 83, 20), [], None, "RESULT", "read back from the file")
        wv, _ = m.world_vertices(g, m.pose(0, 0))
        sc.bounds = wv
        return sc

    def refresh(self):
        k = self.k
        self.lbl_frame.config(text="frame %d" % int(self.v_frame.get()))
        if getattr(self, "nb_tabs_hands", None) is not None and self.nb.select() == str(self.nb_tabs_hands) and self.v_hscope.get() != "all":
            self.hand_sync()
        if k not in self.donors:
            self.viewer.set_scenes([])
            return
        view = self.v_view.get()
        scenes = []
        if self.weapon is None:
            scenes = [self.scene_donor(k)]
        elif view == "place":
            scenes = [self.scene_yours(k)]
        elif view == "donor":
            scenes = [self.scene_donor(k), self.scene_yours(k)]
        elif view == "result":
            r = self.scene_result(k)
            scenes = [r] if r else [self.scene_yours(k, "YOURS (not built yet)")]
        else:
            r = self.scene_result(k)
            scenes = [self.scene_donor(k), self.scene_yours(k)] + ([r] if r else [])
        fl = self.viewer.cams == []
        self.viewer.set_scenes(scenes, frame=fl or len(self.viewer.cams) != len(scenes))
        d = self.donors[k]
        if k in self.fits and self.weapon is not None:
            f = self.fits[k]
            p = self.cur()
            self.lbl_fit.config(text="Size x%.3f of the donor's %.1f. Green dot: the muzzle, where flash and tracers start. "
                                     "Blue ghost: the donor's weapon." % (f.scale * p.scale, d.weapon_frame()[4]))
        self.lbl_posed.config(text=("placing pose" if self.editable() else "preview only: go to the placing pose to edit") +
                              ("   (carried by %s)" % d.bones[d.weapon_bone][0] if k == "p" and self.player is not None else ""))

    # ---- jobs ---------------------------------------------------------------------------------------------------
    def run_async(self, what, fn, done):
        if self.busy:
            return
        self.busy = True
        self.progress.start(12)
        self.status.set(what + "...")

        def work():
            try:
                self.q.put(("done", done, fn()))
            except Exception as e:  # noqa: BLE001
                self.q.put(("error", what, "%s\n%s" % (e, traceback.format_exc())))

        threading.Thread(target=work, daemon=True).start()

    def run_proc(self, what, name, args, done):
        """A heavy job (core/jobs.py) in a separate process: the window keeps drawing and answering the mouse whatever it does."""
        if self.busy:
            return
        self.busy = True
        self.progress.start(12)
        self.status.set(what + "...")

        def on_message(m):
            if m[0] == "log":
                self.q.put(("log", m[1], None))
            elif m[0] == "done":
                self.q.put(("done", done, m[1]))
            else:
                self.q.put(("error", what, "%s\n%s" % (m[1], m[2] if len(m) > 2 else "")))

        self.proc = PJ.start("core.jobs", name, args, on_message)

    def _poll(self):
        try:
            while True:
                kind, a, b = self.q.get_nowait()
                if kind == "log":
                    self.log(a)
                else:
                    self.busy = False
                    self.progress.stop()
                    if kind == "done":
                        a(b)
                    else:
                        self.log("error while %s:\n%s" % (a, b))
                        self.status.set("error while %s: %s" % (a, b.splitlines()[0]))
                        messagebox.showerror("Error", "%s\n\n%s" % (a, b.splitlines()[0]))
        except queue.Empty:
            pass
        self.root.after(80, self._poll)

    def make_job(self):
        variants = "".join(k for k in "vpw" if self.v_make[k].get() and k in self.donors)
        if not variants:
            raise ValueError("tick at least one model on the SAVE tab")
        job = J.Job(self.v_src.get(), "".join(c for c in self.v_name.get().lower() if c.isalnum() or c in "_-")[:24] or "weapon",
                     self.v_tex.get() or None, {k: self.donors[k].path for k in variants}, {k: self.pl[k].copy() for k in variants}, variants,
                     {k: int(self.v_tris[k].get()) for k in variants}, {k: int(self.v_texsize[k].get()) for k in variants},
                     bool(self.v_dither.get()), float(self.v_bright.get()), {k: dict(self.assign[k]) for k in variants}, {}, self.v_family.get())
        if self.hand_base is not None and not self.hand_edit().empty():
            job.hands = H.to_named(self.hand_base, self.hand_edit())
        job.repair = bool(self.v_repair.get())
        job.upscale = bool(self.v_upscale.get())
        return job

    def build(self, then=None):
        if self.weapon is None:
            messagebox.showinfo("Build", "Load a weapon first.")
            return
        try:
            job = self.make_job()
        except ValueError as e:
            messagebox.showinfo("Build", str(e))
            return
        w = self.weapon
        donors = {k: self.build_donor(k) for k in job.variants}
        hand_orig, hand_delta = self.hand_base, self.hand_edit()

        def done(out):
            res, chk, job, looks = out
            self.looks.update(looks)
            for k in res:          # what the self-repair settled on
                if job.targets.get(k) and int(job.targets[k]) != int(self.v_tris[k].get()):
                    self.v_tris[k].set(int(job.targets[k]))
                if job.texsizes.get(k) and str(job.texsizes[k]) != self.v_texsize[k].get():
                    self.v_texsize[k].set(str(job.texsizes[k]))
            self.results.update(res)
            self.checks.update(chk)
            self.show_checks()
            self.nb.select(3) if then is None else None
            self.v_view.set("result" if then is None else self.v_view.get())
            self.refresh()
            bad = [k for k, c in chk.items() if V.verdict(c) == "FAIL"]
            self.status.set(("FAILED a check in " + ", ".join(bad)) if bad else "Built and checked: every file passed.")
            if then:
                then(res, job)

        self.run_proc("building", "build", (donors, w, job, hand_orig, hand_delta), done)

    def show_checks(self):
        t = self.txt_check
        t.delete("1.0", "end")
        for k in "vpw":
            if k not in self.checks:
                continue
            r = self.results[k]
            t.insert("end", "%s_%s   %s   %d triangles, %d vertices, %d normals, picture %dx%d, %d bytes\n" % (
                k, self.v_name.get(), V.verdict(self.checks[k]), r.stats["tris"], r.stats["verts"], r.stats["norms"], r.stats["texture"][0],
                r.stats["texture"][1], r.stats["bytes"]), "info")
            for n in r.notes:
                t.insert("end", "  note: %s\n" % n, "warn")
            if k in self.looks:
                q = self.looks[k]
                t.insert("end", "  look  %s\n" % self.look_line(q), "ok" if q["body"]["bad"] < 0.06 and q["body"]["silhouette"] < 0.04 else "warn")
            for lv, text in self.checks[k]:
                t.insert("end", "  %-5s %s\n" % (lv, text), lv)
            t.insert("end", "\n")

    def save(self):
        def after(res, job):
            out = X.save_all(res, self.v_out.get(), job.name, job.weapon_path, job.family, job.donors, job.placements, self.weapon.src.name,
                             options={"tris": job.targets, "texsize": job.texsizes, "player": self.v_player.get() or None,
                                      "player_pose": list(self.p_ref),
                                      "hands": job.hands}, log=self.log)
            self._saved = out
            self.status.set("Saved %d files to %s" % (len(out), os.path.join(self.v_out.get(), job.name)))

        self.build(then=after)

    def install(self):
        paths = getattr(self, "_saved", None)
        if not paths:
            messagebox.showinfo("Install", "Save the models first.")
            return
        if not self.v_game.get().strip():
            messagebox.showinfo("Install", "Pick the game's ts folder.")
            return
        out = X.install(paths, self.v_game.get().strip(), self.v_sub.get().strip(), log=self.log)
        self.status.set("Installed %d models." % len(out))
