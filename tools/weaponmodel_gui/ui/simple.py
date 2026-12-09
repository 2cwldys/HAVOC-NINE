"""The window, straight to the point: a weapon in, its Specialists models (v_ in your hands, p_ for players, w_ on the floor) out.

  1  YOUR WEAPON    a mesh (or a stock Specialists weapon to start from)
  2  HELD LIKE      the weapon whose hands, animations and skeleton it borrows (a pistol for a pistol, a rifle for a rifle)
  3  PLACE IT       it is fitted by itself; drag it in the view to set it right (Move, Turn, Size above the view)
  4  SAVE           builds the models, to a folder or straight into the game

Every other setting of the older window (exact numbers, moving parts, the hand poses, the checks, the build options) is still
here behind ALL OPTIONS, unchanged: this class only lays the same window out differently (ui/app.py does the work).
h9weaponmodel.py --advanced opens the older layout. ASCII only.
"""
from __future__ import annotations

import tkinter as tk
from tkinter import ttk

from ui import theme
from core.weapon import euler_from_matrix, euler_xyz, rot_axis
from ui.app import MODES, TITLE, VNAME, App
from ui.banner import Banner, asset
from ui.viewer import Viewer


class SimpleApp(App):
    def __init__(self, root):
        super().__init__(root)
        self.status.set("Pick your weapon in 1 and what it is held like in 2, then LOAD THE WEAPON.")

    def _build(self):
        r = self.root
        self.banner = Banner(r, asset("h9bg.jpg"), TITLE)
        self.banner.set_sub("a weapon in, its Specialists models out")
        self.banner.pack(fill="x")
        body = ttk.Frame(r)
        body.pack(fill="both", expand=True, padx=10, pady=(4, 8))
        left = ttk.Frame(body, width=420)
        left.pack(side="left", fill="y", padx=(0, 8))
        left.pack_propagate(False)
        right = ttk.Frame(body)
        right.pack(side="left", fill="both", expand=True)

        # every page of the older window, built as before and shown only on request
        self.nb = ttk.Notebook(left)
        self._tab_weapon()
        self._tab_place()
        self._tab_hands()
        self._tab_check()
        self._tab_save()

        s = ttk.Frame(left)
        s.pack(fill="x")
        self._steps = s
        self._section(s, "1  YOUR WEAPON")
        self._row(s, "Mesh", self.v_src, self.pick_src)
        self._row(s, "Picture", self.v_tex, self.pick_tex)
        f = ttk.Frame(s)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="or stock", width=9).pack(side="left")
        cb = ttk.Combobox(f, textvariable=self.v_stock, state="readonly", width=24,
                          postcommand=lambda: cb.configure(values=self.cb_stock.cget("values")))
        cb.pack(side="left")
        cb.bind("<<ComboboxSelected>>", lambda e: self.pick_stock())
        self._section(s, "2  HELD LIKE")
        f = ttk.Frame(s)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Weapon", width=9).pack(side="left")
        fam = ttk.Combobox(f, textvariable=self.v_family, state="readonly", width=24,
                           postcommand=lambda: fam.configure(values=self.cb_family.cget("values")))
        fam.pack(side="left")
        fam.bind("<<ComboboxSelected>>", lambda e: self.pick_family())
        ttk.Label(s, text="A pistol for a pistol, a rifle for a rifle, the katana for a sword: its hands and animations are used.",
                  style="Muted.TLabel", wraplength=390).pack(anchor="w")
        self._row(s, "Name", self.v_name)
        ttk.Button(s, text="LOAD THE WEAPON", style="Accent.TButton", command=self.load_weapon).pack(fill="x", pady=(6, 2))
        self._section(s, "3  PLACE IT")
        f = ttk.Frame(s)
        f.pack(fill="x")
        for k in "vpw":
            ttk.Radiobutton(f, text=VNAME[k], value=k, variable=self.v_variant, command=self.pick_variant).pack(anchor="w")
        ttk.Label(s, text="It is fitted by itself. To set it right, drag it in the view (pick Move, Turn or Size above the view).",
                  style="Muted.TLabel", wraplength=390).pack(anchor="w")
        f = ttk.Frame(s)
        f.pack(fill="x", pady=2)
        ttk.Button(f, text="Fit by itself again", command=self.autofit).pack(side="left")
        f = ttk.Frame(s)
        f.pack(fill="x", pady=2)
        ttk.Button(f, text="Roll 90", command=self.roll90).pack(side="left")
        ttk.Button(f, text="Turn 90", command=lambda: self.quarter(2)).pack(side="left", padx=4)
        ttk.Button(f, text="Tilt 90", command=lambda: self.quarter(1)).pack(side="left")
        f = ttk.Frame(s)
        f.pack(fill="x", pady=2)
        ttk.Button(f, text="Flip end to end", command=lambda: self.flip_weapon("flip_barrel")).pack(side="left")
        ttk.Button(f, text="Flip upside down", command=lambda: self.flip_weapon("flip_up")).pack(side="left", padx=4)
        ttk.Label(s, text="Roll: about the barrel. Turn: left / right. Tilt: nose up / down. Each press is a quarter turn of the model "
                          "shown (v_, p_ or w_).", style="Muted.TLabel", wraplength=390).pack(anchor="w")
        ttk.Button(s, text="Texture: your own picture, move or stretch it ...", command=self.open_texture).pack(fill="x", pady=(4, 0))
        self._section(s, "4  SAVE")
        self._row(s, "Folder", self.v_out, self.pick_out)
        ttk.Button(s, text="BUILD AND SAVE", style="Accent.TButton", command=self.save).pack(fill="x", pady=(4, 2))
        self._row(s, "Game", self.v_game, self.pick_game)
        ttk.Button(s, text="Put them in the game", command=self.install).pack(fill="x", pady=(4, 2))

        self.btn_more = ttk.Button(left, text="All options  >", command=self.toggle_more)
        self.btn_more.pack(fill="x", pady=(10, 0))

        logf = ttk.Frame(left)
        logf.pack(side="bottom", fill="x", pady=(6, 0))
        self.progress = ttk.Progressbar(logf, mode="indeterminate")
        self.progress.pack(fill="x")
        self.log_text = tk.Text(logf, height=6, bg=theme.SURFACE, fg=theme.MUTED, font=theme.MONO, bd=0, wrap="word",
                                highlightthickness=1, highlightbackground=theme.LINE, insertbackground=theme.ACCENT)
        self.log_text.pack(fill="x", pady=(4, 0))
        self.log_text.configure(state="disabled")
        ttk.Label(logf, textvariable=self.status, style="Muted.TLabel", wraplength=390).pack(fill="x", pady=(4, 0))

        bar = ttk.Frame(right)
        bar.pack(fill="x")
        for key, text in (("place", "Place"), ("result", "Result")):
            ttk.Radiobutton(bar, text=text, value=key, variable=self.v_view, command=self.refresh).pack(side="left", padx=4)
        ttk.Label(bar, text="   drag to:", style="Muted.TLabel").pack(side="left")
        for key, text in MODES:
            ttk.Radiobutton(bar, text=text, value=key, variable=self.v_edit, command=self._edit_changed).pack(side="left", padx=3)
        ttk.Button(bar, text="Reset view", command=lambda: self.viewer.reset_view()).pack(side="right")
        # the viewer's other switches, shown with ALL OPTIONS
        self.bar2 = ttk.Frame(right)
        for key, text in (("donor", "Donor | Yours"), ("all", "All three")):
            ttk.Radiobutton(self.bar2, text=text, value=key, variable=self.v_view, command=self.refresh).pack(side="left", padx=4)
        cb2 = ttk.Combobox(self.bar2, textvariable=self.v_mode, values=["Textured", "Flat", "Normals"], state="readonly", width=10)
        cb2.pack(side="left", padx=6)
        cb2.bind("<<ComboboxSelected>>", lambda e: self.refresh())
        ttk.Checkbutton(self.bar2, text="Wireframe", variable=self.v_wire, command=self.refresh).pack(side="left", padx=6)
        ttk.Checkbutton(self.bar2, text="Donor weapon ghost", variable=self.v_ghost, command=self.refresh).pack(side="left", padx=6)
        ttk.Button(self.bar2, text="View defaults", command=self.reset_view_options).pack(side="right", padx=6)
        ttk.Checkbutton(self.bar2, text="Link views", variable=self.v_link,
                        command=lambda: setattr(self.viewer, "link", bool(self.v_link.get()))).pack(side="right", padx=8)
        self._bar = bar
        self.viewer = Viewer(right)
        self.viewer.pack(fill="both", expand=True, pady=(4, 0))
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
        self._more = False

    def quarter(self, axis):
        """A quarter turn of the shown model's weapon about one of its axes (0 x along the barrel, 1 y across, 2 z up)."""
        if self.weapon is None:
            return
        p = self.cur()
        p.rot = euler_from_matrix(rot_axis([1 if i == axis else 0 for i in range(3)], 90.0) @ euler_xyz(p.rot))
        self.to_fields()
        self.changed()

    def flip_weapon(self, key):
        if self.weapon is None:
            return
        p = self.cur()
        setattr(p, key, not getattr(p, key))
        self.to_fields()
        self.changed()

    def toggle_more(self):
        self._more = not self._more
        if self._more:
            # the full pages take the four steps' place (they scroll inside the window), not a place below them
            self._steps.pack_forget()
            self.nb.pack(fill="both", expand=True, pady=(6, 0), after=self.btn_more)
            self.bar2.pack(fill="x", pady=(4, 0), after=self._bar)
            self.btn_more.config(text="Back to the four steps  <")
        else:
            self.nb.pack_forget()
            self._steps.pack(fill="x", before=self.btn_more)
            self.bar2.pack_forget()
            self.btn_more.config(text="All options  >")


def run():
    root = tk.Tk()
    SimpleApp(root)
    root.mainloop()
