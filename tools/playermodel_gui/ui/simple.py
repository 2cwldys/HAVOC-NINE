"""The window, straight to the point: a model in, a TS playermodel out.

  1  YOUR MODEL     the .glb / .gltf / .obj / .fbx (and its picture when it is not inside or beside it)
  2  ANIMATIONS     optional: another playermodel .mdl to take the skeleton and animations from (built in: the stock TS one)
  3  MAKE           cuts, fits, skins and writes the playermodel; the self-repair and the checks run by themselves
  4  SAVE           to a folder, or straight into the game

The viewer shows your model, the result, or both side by side, and plays the animations. Every other setting of the older
window (the fit sliders, the checks, the editors, the save options) is still here behind ALL OPTIONS, unchanged: this class
only lays the same window out differently (ui/app.py does the work). h9playermodel.py --advanced opens the older layout.
ASCII only.
"""
from __future__ import annotations

import sys
import tkinter as tk
from tkinter import ttk

from ui import theme
from ui.app import TITLE, App
from ui.banner import Banner, asset
from ui.viewer import Viewer


class SimpleApp(App):
    def __init__(self, root):
        super().__init__(root)
        self.status.set("Pick your model in 1, then MAKE THE PLAYERMODEL.")

    def _build(self):
        r = self.root
        self.banner = Banner(r, asset("h9bg.jpg"), TITLE)
        self.banner.set_sub("a model in, a Specialists playermodel out")
        self.banner.pack(fill="x")
        body = ttk.Frame(r)
        body.pack(fill="both", expand=True, padx=10, pady=(4, 8))
        left = ttk.Frame(body, width=400)
        left.pack(side="left", fill="y", padx=(0, 8))
        left.pack_propagate(False)
        right = ttk.Frame(body)
        right.pack(side="left", fill="both", expand=True)

        s = ttk.Frame(left)
        s.pack(fill="x")
        self._steps = s
        self._section(s, "1  YOUR MODEL")
        self._row(s, "Model", self.v_src, self.pick_src)
        self._row(s, "Picture", self.v_tex, self.pick_tex)
        ttk.Label(s, text="A .glb, .gltf, .obj or .fbx. The picture is found inside or beside it; give it only when it is not.",
                  style="Muted.TLabel", wraplength=370).pack(anchor="w")
        self._section(s, "2  ANIMATIONS FROM  (optional)")
        self._row(s, "Model", self.v_donor, self.pick_donor)
        ttk.Label(s, text="Another playermodel .mdl whose skeleton and animations it should use. Leave it for the stock TS ones.",
                  style="Muted.TLabel", wraplength=370).pack(anchor="w")
        self._section(s, "3  MAKE")
        self._row(s, "Name", self.v_name)
        btn = ttk.Button(s, text="MAKE THE PLAYERMODEL", style="Accent.TButton", command=self.make)
        btn.pack(fill="x", pady=(6, 2))
        ttk.Label(s, text="The self-repair and the checks run by themselves.", style="Muted.TLabel").pack(anchor="w")
        ttk.Button(s, text="Texture: your own picture, move or stretch it ...",
                   command=lambda: self.open_editor("texture")).pack(fill="x", pady=(4, 0))
        self._section(s, "4  SAVE")
        self._row(s, "Folder", self.v_out, self.pick_out)
        ttk.Button(s, text="SAVE", style="Accent.TButton", command=self.save).pack(fill="x", pady=(4, 2))
        self._row(s, "Game", self.v_game, self.pick_game)
        ttk.Button(s, text="Put it in the game", command=self.install).pack(fill="x", pady=(4, 2))

        self.btn_more = ttk.Button(left, text="All options  >", command=self.toggle_more)
        self.btn_more.pack(fill="x", pady=(10, 0))
        # every page of the older window, built as before and shown only on request
        self.nb = ttk.Notebook(left)
        self._tab_source()
        self._tab_fit()
        self._tab_check()
        self._tab_edit()
        self._tab_save()
        self._btn_make_page = self.btn_make
        self.btn_make = btn

        logf = ttk.Frame(left)
        logf.pack(side="bottom", fill="x", pady=(6, 0))
        self.progress = ttk.Progressbar(logf, mode="determinate")
        self.progress.pack(fill="x")
        self.log_text = tk.Text(logf, height=6, bg=theme.SURFACE, fg=theme.MUTED, font=theme.MONO, bd=0, wrap="word",
                                highlightthickness=1, highlightbackground=theme.LINE, insertbackground=theme.ACCENT)
        self.log_text.pack(fill="x", pady=(4, 0))
        self.log_text.configure(state="disabled")
        ttk.Label(logf, textvariable=self.status, style="Muted.TLabel", wraplength=380).pack(fill="x", pady=(4, 0))

        bar = ttk.Frame(right)
        bar.pack(fill="x")
        for key, text in (("input", "Your model"), ("result", "The playermodel"), ("compare", "Side by side")):
            ttk.Radiobutton(bar, text=text, value=key, variable=self.v_tab, command=self.refresh).pack(side="left", padx=4)
        ttk.Button(bar, text="Reset view", command=lambda: self.viewer.reset_view()).pack(side="right")
        # the viewer's other switches, shown with ALL OPTIONS
        self.bar2 = ttk.Frame(right)
        for key, text in (("donor", "Animations model"), ("aligned", "Fitted"), ("skin", "Skinning"), ("all", "All three")):
            ttk.Radiobutton(self.bar2, text=text, value=key, variable=self.v_tab, command=self.refresh).pack(side="left", padx=4)
        cb = ttk.Combobox(self.bar2, textvariable=self.v_mode, values=["Textured", "Flat", "Normals"], state="readonly", width=10)
        cb.pack(side="left", padx=6)
        cb.bind("<<ComboboxSelected>>", lambda e: self.refresh())
        for var, text in ((self.v_wire, "Wireframe"), (self.v_skel, "Skeleton"), (self.v_hit, "Hitboxes"),
                          (self.v_stretch, "Stretch map"), (self.v_ghost, "Donor ghost"), (self.v_sharp, "Sharp edges")):
            ttk.Checkbutton(self.bar2, text=text, variable=var, command=self.refresh).pack(side="left", padx=4)
        ttk.Button(self.bar2, text="View defaults", command=self.reset_view_options).pack(side="right", padx=4)
        self.v_link = tk.BooleanVar(value=False)
        ttk.Checkbutton(self.bar2, text="Link views", variable=self.v_link,
                        command=lambda: setattr(self.viewer, "link", bool(self.v_link.get()))).pack(side="right", padx=4)
        self.viewer = Viewer(right)
        self.viewer.pack(fill="both", expand=True, pady=(4, 0))
        an = ttk.Frame(right)
        an.pack(fill="x", pady=(6, 0))
        self.btn_play = ttk.Button(an, text="Play", width=7, command=self.toggle_play)
        self.btn_play.pack(side="left")
        self.seq_box = ttk.Combobox(an, textvariable=self.v_seq, state="readonly", width=34)
        self.seq_box.pack(side="left", padx=6)
        self.seq_box.bind("<<ComboboxSelected>>", lambda e: self.pick_seq())
        self.frame_scale = ttk.Scale(an, from_=0, to=30, variable=self.v_frame, command=lambda v: self.refresh_pose())
        self.frame_scale.pack(side="left", fill="x", expand=True, padx=6)
        self.lbl_frame = ttk.Label(an, text="frame 0", style="Muted.TLabel", width=12)
        self.lbl_frame.pack(side="left")
        sp = ttk.Combobox(an, textvariable=self.v_speed, values=["0.25x", "0.5x", "1x", "2x"], state="readonly", width=6)
        sp.pack(side="left", padx=(6, 0))
        self._more = False
        self.v_tab.set("input")
        self.status.set("Pick your model in 1, then MAKE THE PLAYERMODEL.")

    def toggle_more(self):
        self._more = not self._more
        if self._more:
            # the full pages take the four steps' place (they scroll inside the window), not a place below them
            self._steps.pack_forget()
            self.nb.pack(fill="both", expand=True, pady=(6, 0), after=self.btn_more)
            self.bar2.pack(fill="x", pady=(4, 0), after=self.viewer.master.winfo_children()[0])
            self.btn_more.config(text="Back to the four steps  <")
        else:
            self.nb.pack_forget()
            self._steps.pack(fill="x", before=self.btn_more)
            self.bar2.pack_forget()
            self.btn_more.config(text="All options  >")

    def set_busy(self, b):
        super().set_busy(b)
        self._btn_make_page.config(state="disabled" if b else "normal")


def run():
    sys.setswitchinterval(0.001)
    root = tk.Tk()
    SimpleApp(root)
    root.mainloop()
