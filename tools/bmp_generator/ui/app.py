"""The window.

Five tabs on the left that go in order: MODEL, PICTURES, FIT, TEXTURE, SAVE. On the right what the tab is about: the model in the 3D
viewer, a picture with its matte (paint it right with the keep and remove brushes), the fit laid over the picture next to the model
seen from the same side (click a point on each for a landmark pair), and the finished texture on the model next to the picture.

Loading a model, matting, fitting, generating and saving run in a separate process (core.procjob), so the window keeps moving; Stop
ends the job at once. Nothing is written to disk until SAVE.
ASCII only.
"""
from __future__ import annotations

import math
import os
import queue
import sys
import threading
import traceback
from pathlib import Path

import tkinter as tk
from tkinter import filedialog, messagebox, ttk

import numpy as np
from PIL import Image

from core import fit as F
from core import generate as G
from core import matte as MT
from core import procjob as PJ
from core import render as R
from ui import theme
from ui.banner import Banner, asset
from ui.imagepanel import ImagePanel
from ui.scrollframe import ScrollFrame
from ui.viewer import Scene, Viewer

TITLE = "H9 BMP GENERATOR"
SIDE_CHOICES = ["front", "back", "left", "right", "angle"]
VIEW_H = 72.0          # the 3D viewer shows every model at this height


class Pic:
    def __init__(self, path, rgb, alpha, auto, how):
        self.path = path
        self.name = os.path.basename(path)
        self.rgb = rgb
        self.alpha = alpha
        self.auto = auto
        self.how = how
        self.layer = np.zeros(auto.shape, dtype=np.int8)
        self.side = "front"
        self.fit = None
        self.base = None           # the fit before the nudge sliders
        self.landmarks = []

    @property
    def angle(self):
        return F.side_angle(self.side)

    def matte(self):
        return MT.combine(self.auto, self.layer)


class App:
    def __init__(self, root: tk.Tk):
        self.root = root
        root.title("H9 BMP Generator")
        root.geometry("1500x920")
        root.minsize(1100, 700)
        theme.apply(root)
        ico = asset("h9.ico")
        if ico:
            try:
                root.iconbitmap(str(ico))
            except Exception:  # noqa: BLE001
                pass
        self.q = queue.Queue()
        self.busy = False
        self.proc = None
        self.sub = None
        self.pics = []
        self.sel = -1
        self.result = None
        self.evened = None
        self.pending_lm = None
        self.view = tk.StringVar(value="model")
        self.v_model = tk.StringVar()
        self.v_mpic = tk.StringVar()
        self.v_size = tk.StringVar(value="512")
        self.v_pose = tk.StringVar(value="auto")
        self.v_facing = tk.StringVar(value="auto")
        self.v_side = tk.StringVar(value="front")
        self.v_angle = tk.StringVar(value="45")
        self.v_brush = tk.StringVar(value="off")
        self.v_brush_r = tk.DoubleVar(value=12.0)
        self.v_pview = tk.StringVar(value="Tinted")
        self.v_bend = tk.BooleanVar(value=True)
        self.v_ghost = tk.BooleanVar(value=True)
        self.v_lm = tk.BooleanVar(value=False)
        self.nudge = {}
        self.v_fill = tk.StringVar(value="auto")
        self.v_even = tk.BooleanVar(value=True)
        self.v_slot = tk.StringVar()
        self.v_srcmap = tk.BooleanVar(value=False)
        self.v_out = tk.StringVar(value=str(Path.home() / "H9 textures"))
        self.v_name = tk.StringVar()
        self.v_mdlcopy = tk.BooleanVar(value=True)
        self.v_check = tk.BooleanVar(value=True)
        self.v_dither = tk.BooleanVar(value=False)
        self.status = tk.StringVar(value="Pick a model on the MODEL tab.")
        self._ov_job = 0
        self._paint_after = None
        self._last_paint = None
        self._build()
        theme.autowrap(self.root)
        self.log("matting: " + MT.model_status())
        root.after(80, self._poll)

    # ---- layout --------------------------------------------------------------------------------------------------------------
    def _build(self):
        r = self.root
        self.banner = Banner(r, asset("h9bg.jpg"), TITLE)
        self.banner.set_sub("pictures of a character in, its texture sheet out (or the texture of a model)")
        self.banner.pack(fill="x")
        body = ttk.Frame(r)
        body.pack(fill="both", expand=True, padx=10, pady=(4, 8))
        left = ttk.Frame(body, width=410)
        left.pack(side="left", fill="y", padx=(0, 8))
        left.pack_propagate(False)
        right = ttk.Frame(body)
        right.pack(side="left", fill="both", expand=True)
        self.nb = ttk.Notebook(left)
        self.nb.pack(fill="both", expand=True)
        self._tab_sheet()
        self._tab_model()
        self._tab_pictures()
        self._tab_fit()
        self._tab_texture()
        self._tab_save()
        self.nb.bind("<<NotebookTabChanged>>", self._tab_changed)
        logf = ttk.Frame(left)
        logf.pack(fill="x", pady=(6, 0))
        pf = ttk.Frame(logf)
        pf.pack(fill="x")
        self.progress = ttk.Progressbar(pf, mode="indeterminate")
        self.progress.pack(side="left", fill="x", expand=True)
        self.btn_stop = ttk.Button(pf, text="Stop", command=self.stop_job, state="disabled")
        self.btn_stop.pack(side="left", padx=(6, 0))
        self.log_text = tk.Text(logf, height=9, bg=theme.SURFACE, fg=theme.MUTED, font=theme.MONO, bd=0, wrap="word",
                                highlightthickness=1, highlightbackground=theme.LINE, insertbackground=theme.ACCENT)
        self.log_text.pack(fill="x", pady=(4, 0))
        self.log_text.configure(state="disabled")
        ttk.Label(left, textvariable=self.status, style="Muted.TLabel", wraplength=390).pack(fill="x", pady=(4, 0))
        bar = ttk.Frame(right)
        bar.pack(fill="x", pady=(0, 4))
        for key, text in (("sheet", "Sheet"), ("model", "Model 3D"), ("picture", "Picture and matte"), ("fit", "Fit"),
                          ("compare", "Result | picture"), ("texture", "Flat texture")):
            ttk.Radiobutton(bar, text=text, value=key, variable=self.view, command=self.refresh).pack(side="left", padx=4)
        ttk.Button(bar, text="Reset view", command=self.reset_views).pack(side="right")
        self.stage = ttk.Frame(right)
        self.stage.pack(fill="both", expand=True)
        self.viewer = Viewer(self.stage)
        self.pa = ImagePanel(self.stage, on_mouse=self._mouse_a)
        self.pb = ImagePanel(self.stage, on_mouse=self._mouse_b)

    def _page(self, title):
        sf = ScrollFrame(self.nb)
        self.nb.add(sf, text=title)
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

    def _note(self, parent, text):
        ttk.Label(parent, text=text, style="Muted.TLabel", wraplength=370).pack(anchor="w", pady=4)

    def _tab_sheet(self):
        t = self._page("SHEET")
        self.sheet_pics = []
        self.sheet_img = None
        self.v_sh_out = tk.StringVar(value=str(Path.home() / "H9 bmp sheets"))
        self.v_sh_name = tk.StringVar(value="")
        self.v_sh_size = tk.StringVar(value="512")
        self.v_sh_views = tk.StringVar(value="")
        self.v_sh_masked = tk.BooleanVar(value=False)
        self.v_sh_dither = tk.BooleanVar(value=False)
        self._section(t, "PICTURES OF THE CHARACTER")
        self._note(t, "Pictures from an image generator: one picture with the character from several sides, or several pictures. "
                      "Any pose or style; a flat background colour is taken away, specks and the background's halo with it.")
        self.lst_sheet = tk.Listbox(t, height=5, bg=theme.SURFACE, fg=theme.TEXT, highlightthickness=1, highlightbackground=theme.LINE,
                                    selectbackground=theme.ACCENT, bd=0)
        self.lst_sheet.pack(fill="x")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=4)
        ttk.Button(f, text="Add pictures ...", command=self.sheet_add).pack(side="left")
        ttk.Button(f, text="Clear", command=self.sheet_clear).pack(side="left", padx=6)
        self._section(t, "THE SHEET")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Size", width=9).pack(side="left")
        ttk.Combobox(f, textvariable=self.v_sh_size, values=["128", "256", "512", "1024"], state="readonly", width=6).pack(side="left")
        ttk.Checkbutton(f, text="transparent around", variable=self.v_sh_masked).pack(side="left", padx=8)
        ttk.Checkbutton(f, text="dither", variable=self.v_sh_dither).pack(side="left")
        self._row(t, "Views", self.v_sh_views)
        self._note(t, "Left empty, each figure's side is guessed (front, left, back, right). To say it yourself, list them left to "
                      "right over all pictures: front,left,back.")
        self._row(t, "Name", self.v_sh_name)
        self._row(t, "Folder", self.v_sh_out, browse=lambda: self._pick_dir(self.v_sh_out))
        ttk.Button(t, text="MAKE THE SHEET", style="Accent.TButton", command=self.sheet_make).pack(fill="x", pady=6)
        self.lbl_sheet = ttk.Label(t, text="", style="Muted.TLabel", wraplength=370, justify="left")
        self.lbl_sheet.pack(anchor="w")
        self._note(t, "Written: NAME_sheet.bmp (8 bit, 256 colours, for a model), NAME_sheet.png and NAME_sheet.json (where each view "
                      "sits). To paint a model with the views instead, use the MODEL tab, or the command line: "
                      "make --model X.mdl --sheet NAME_sheet.json.")

    def _pick_dir(self, var):
        d = filedialog.askdirectory(initialdir=var.get() or str(Path.home()))
        if d:
            var.set(d)

    def sheet_add(self):
        ps = filedialog.askopenfilenames(title="Pictures of the character",
                                         filetypes=[("Pictures", "*.png *.jpg *.jpeg *.webp *.bmp *.tga"), ("All files", "*.*")])
        for p in ps:
            self.sheet_pics.append(p)
            self.lst_sheet.insert("end", os.path.basename(p))
        if ps and not self.v_sh_name.get():
            self.v_sh_name.set(os.path.splitext(os.path.basename(ps[0]))[0])

    def sheet_clear(self):
        self.sheet_pics = []
        self.lst_sheet.delete(0, "end")

    def sheet_make(self):
        if not self.sheet_pics:
            messagebox.showinfo("Sheet", "Add the pictures first.")
            return
        views = [v.strip() for v in self.v_sh_views.get().split(",") if v.strip()] or None

        def done(r):
            self.sheet_img = np.asarray(Image.open(r["files"]["png"]).convert("RGBA"))
            lay = r["layout"]
            self.lbl_sheet.config(text="Views: %s\n%s" % (", ".join(r["labels"]), r["files"]["bmp"]))
            self.status.set("Sheet made: %d views, %dx%d." % (len(lay["views"]), lay["size"][0], lay["size"][1]))
            self.view.set("sheet")
            self.refresh()

        self.run_proc("sheet", (list(self.sheet_pics), self.v_sh_out.get(), self.v_sh_name.get() or "character", int(self.v_sh_size.get()),
                                views, bool(self.v_sh_masked.get()), bool(self.v_sh_dither.get())), done, "Making the sheet ...")

    def _tab_model(self):
        t = self._page("1 MODEL")
        self._section(t, "THE MODEL")
        self._row(t, "Model", self.v_model, self.pick_model)
        self._note(t, "A GoldSrc .mdl (each of its textures is made at its own size), or a .glb, .gltf, .obj or .fbx with UVs.")
        self._row(t, "Picture", self.v_mpic, self.pick_mpic)
        self._note(t, "A mesh's own base colour picture, when it is not inside or beside the file. Optional.")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Size", width=9).pack(side="left")
        ttk.Combobox(f, textvariable=self.v_size, values=["128", "256", "512", "1024"], state="readonly", width=6).pack(side="left")
        ttk.Label(f, text="  (a mesh's texture; an .mdl keeps its own sizes)", style="Muted.TLabel").pack(side="left")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Pose", width=9).pack(side="left")
        self.pose_box = ttk.Combobox(f, textvariable=self.v_pose, values=["auto", "rest"], width=30)
        self.pose_box.pack(side="left", fill="x", expand=True)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Faces", width=9).pack(side="left")
        ttk.Combobox(f, textvariable=self.v_facing, values=["auto", "-y", "+x", "+y", "-x"], state="readonly", width=6).pack(side="left")
        ttk.Label(f, text="  the way he faces in the file", style="Muted.TLabel").pack(side="left")
        self.btn_load = ttk.Button(t, text="LOAD THE MODEL", style="Accent.TButton", command=self.load_model)
        self.btn_load.pack(fill="x", pady=(12, 4))
        self._note(t, "Pose auto takes an .mdl's rest pose or its first sequence's frame 0, whichever stands straighter; type seq:N:FRAME "
                      "for another. The viewer shows the model from the front: if his face is not toward you, set Faces and load again.")
        self._section(t, "TEXTURES  (double-click to make or skip one)")
        self.tex_tree = ttk.Treeview(t, columns=("name", "size", "tris", "make"), show="headings", height=8)
        for c, w in (("name", 150), ("size", 70), ("tris", 55), ("make", 50)):
            self.tex_tree.heading(c, text=c)
            self.tex_tree.column(c, width=w, anchor="w")
        self.tex_tree.pack(fill="x")
        self.tex_tree.bind("<Double-1>", self.toggle_slot)
        self.model_info = ttk.Label(t, text="", style="Muted.TLabel", wraplength=370)
        self.model_info.pack(anchor="w", pady=6)

    def _tab_pictures(self):
        t = self._page("2 PICTURES")
        self._section(t, "PICTURES OF THE CHARACTER")
        f = ttk.Frame(t)
        f.pack(fill="x")
        ttk.Button(f, text="Add...", command=self.add_pictures).pack(side="left")
        ttk.Button(f, text="Remove", command=self.remove_picture).pack(side="left", padx=6)
        self.pic_tree = ttk.Treeview(t, columns=("file", "side", "matte"), show="headings", height=6, selectmode="browse")
        for c, w in (("file", 160), ("side", 70), ("matte", 140)):
            self.pic_tree.heading(c, text=c)
            self.pic_tree.column(c, width=w, anchor="w")
        self.pic_tree.pack(fill="x", pady=4)
        self.pic_tree.bind("<<TreeviewSelect>>", self._pic_selected)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Side", width=9).pack(side="left")
        cb = ttk.Combobox(f, textvariable=self.v_side, values=SIDE_CHOICES, state="readonly", width=8)
        cb.pack(side="left")
        cb.bind("<<ComboboxSelected>>", lambda e: self.set_side())
        ttk.Entry(f, textvariable=self.v_angle, width=6).pack(side="left", padx=6)
        ttk.Button(f, text="Set", width=5, command=self.set_side).pack(side="left")
        self._note(t, "The side the picture shows: front, back, left (his left side, his nose to the picture's left), right, or an angle in "
                      "degrees around him: 0 front, 90 his left, 180 back, 270 his right.")
        self._section(t, "MATTE  (what is the character)")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Brush", width=9).pack(side="left")
        for v, txt in (("off", "Off"), ("keep", "Keep"), ("remove", "Remove")):
            ttk.Radiobutton(f, text=txt, value=v, variable=self.v_brush, command=self._brush_changed).pack(side="left", padx=4)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Size", width=9).pack(side="left")
        ttk.Scale(f, from_=2, to=80, variable=self.v_brush_r, command=lambda v: self._brush_changed()).pack(side="left", fill="x", expand=True)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Button(f, text="Clear the brushes", command=self.clear_brushes).pack(side="left")
        ttk.Button(f, text="Matte again", command=self.rematte).pack(side="left", padx=6)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Show", width=9).pack(side="left")
        cb = ttk.Combobox(f, textvariable=self.v_pview, values=["Tinted", "Cut out", "Matte"], state="readonly", width=10)
        cb.pack(side="left")
        cb.bind("<<ComboboxSelected>>", lambda e: self.refresh())
        self._note(t, "Left drag paints with the brush. Purple is what counts as background. The matte comes from the picture's alpha when "
                      "it has one, else from a local model in model\\ when onnxruntime is installed, else from the built in method, "
                      "which wants a plain or softly graded backdrop. Wheel zooms, right drag pans.")

    def _tab_fit(self):
        t = self._page("3 FIT")
        self._section(t, "FIT THE MODEL ON THE PICTURE")
        f = ttk.Frame(t)
        f.pack(fill="x")
        self.fit_pick = ttk.Combobox(f, state="readonly", width=30)
        self.fit_pick.pack(side="left", fill="x", expand=True)
        self.fit_pick.bind("<<ComboboxSelected>>", lambda e: self.select_pic(self.fit_pick.current()))
        f = ttk.Frame(t)
        f.pack(fill="x", pady=4)
        ttk.Button(f, text="Auto fit", style="Accent.TButton", command=lambda: self.fit(False)).pack(side="left")
        ttk.Button(f, text="Fit all", command=lambda: self.fit(True)).pack(side="left", padx=6)
        ttk.Checkbutton(f, text="bend", variable=self.v_bend).pack(side="left", padx=4)
        ttk.Checkbutton(f, text="ghost", variable=self.v_ghost, command=self.refresh).pack(side="left")
        self.fit_info = ttk.Label(t, text="", style="Muted.TLabel", wraplength=370)
        self.fit_info.pack(anchor="w", pady=2)
        self._section(t, "NUDGE")
        for key, label, lo, hi in (("scale", "Scale %", -15.0, 15.0), ("x", "Left/right", -60.0, 60.0), ("y", "Up/down", -60.0, 60.0),
                                   ("roll", "Roll", -10.0, 10.0)):
            ff = ttk.Frame(t)
            ff.pack(fill="x", pady=1)
            ttk.Label(ff, text=label, width=10).pack(side="left")
            var = tk.DoubleVar(value=0.0)
            lab = ttk.Label(ff, text="0", width=6, style="Muted.TLabel")
            ttk.Scale(ff, from_=lo, to=hi, variable=var, command=lambda v, var=var, lab=lab: (lab.config(text="%.1f" % float(v)),
                                                                                              self.apply_nudge())).pack(side="left", fill="x", expand=True)
            lab.pack(side="left")
            self.nudge[key] = (var, lab)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=4)
        ttk.Button(f, text="Zero the nudge", command=self.zero_nudge).pack(side="left")
        ttk.Button(f, text="Bend again", command=self.rebend).pack(side="left", padx=6)
        self._note(t, "Left/right and up/down are in picture pixels, roll in degrees. The nudge moves the fit as it is; Bend again fits the "
                      "bend anew from it (and uses the landmark pairs).")
        self._section(t, "LANDMARK PAIRS")
        ttk.Checkbutton(t, text="Pick pairs: click a point on the picture, then the same point on the model", variable=self.v_lm,
                        command=self.refresh).pack(anchor="w")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=4)
        ttk.Button(f, text="Remove the last", command=self.lm_pop).pack(side="left")
        ttk.Button(f, text="Clear", command=self.lm_clear).pack(side="left", padx=6)
        self.lm_info = ttk.Label(t, text="", style="Muted.TLabel")
        self.lm_info.pack(anchor="w")
        self._note(t, "A pair pulls the bend hard: the chin, the belt buckle, a boot tip. Press Bend again after adding pairs.")

    def _tab_texture(self):
        t = self._page("4 TEXTURE")
        self._section(t, "MAKE THE TEXTURE")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Unseen", width=9).pack(side="left")
        ttk.Combobox(f, textvariable=self.v_fill, values=["auto", "own", "surface", "mirror"], state="readonly", width=9).pack(side="left")
        self._note(t, "What goes where no picture sees: own keeps the model's own texture there, its colours shifted toward what the pictures "
                      "show nearby; surface spreads the seen colours across the model; mirror copies the other side (x to -x) where that "
                      "was seen, then does what auto does. Auto is own when the model has a picture of its own, else surface.")
        ttk.Checkbutton(t, text="Even out the light baked into the pictures", variable=self.v_even).pack(anchor="w", pady=2)
        self.btn_gen = ttk.Button(t, text="GENERATE", style="Accent.TButton", command=self.generate)
        self.btn_gen.pack(fill="x", pady=(10, 4))
        self.gen_info = tk.Text(t, height=8, bg=theme.SURFACE, fg=theme.TEXT, font=theme.MONO, bd=0, wrap="word",
                                highlightthickness=1, highlightbackground=theme.LINE)
        self.gen_info.pack(fill="x", pady=4)
        self._section(t, "LOOK AT IT")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Texture", width=9).pack(side="left")
        self.slot_box = ttk.Combobox(f, textvariable=self.v_slot, state="readonly", width=26)
        self.slot_box.pack(side="left", fill="x", expand=True)
        self.slot_box.bind("<<ComboboxSelected>>", lambda e: self.refresh())
        ttk.Checkbutton(t, text="Where each texel came from (green seen, blue mirrored, red filled)", variable=self.v_srcmap,
                        command=self.refresh).pack(anchor="w")
        self._note(t, "Result | picture shows the textured model turned to the chosen picture's side next to that picture; Flat texture "
                      "shows the picture as the game gets it.")

    def _tab_save(self):
        t = self._page("5 SAVE")
        self._section(t, "SAVE")
        self._row(t, "Folder", self.v_out, self.pick_out)
        self._row(t, "Name", self.v_name)
        ttk.Checkbutton(t, text="Also a copy of the .mdl with the new textures in it", variable=self.v_mdlcopy).pack(anchor="w", pady=2)
        ttk.Checkbutton(t, text="Check pictures (each matte, each fit, where the texels came from)", variable=self.v_check).pack(anchor="w", pady=2)
        ttk.Checkbutton(t, text="Dither the 256 colour picture", variable=self.v_dither).pack(anchor="w", pady=2)
        ttk.Button(t, text="SAVE", style="Accent.TButton", command=self.save).pack(fill="x", pady=8)
        self._note(t, "Each texture is written as NAME_<texture>.bmp (8 bit, 256 colours) and .png (full colour; the playermodel maker's "
                      "Picture box takes it). The .mdl copy is NAME_bmpgen.mdl. The input files are never written over.")

    # ---- jobs ---------------------------------------------------------------------------------------------------------------------
    def log(self, text):
        self.log_text.configure(state="normal")
        self.log_text.insert("end", str(text) + "\n")
        self.log_text.see("end")
        self.log_text.configure(state="disabled")

    def set_busy(self, b):
        self.busy = b
        self.btn_stop.config(state="normal" if b else "disabled")
        for w in (self.btn_load, self.btn_gen):
            w.config(state="disabled" if b else "normal")
        if b:
            self.progress.start(12)
        else:
            self.progress.stop()

    def run_proc(self, name, args, done=None, what=""):
        if self.busy:
            messagebox.showinfo("Busy", "A job is running. Wait for it or press Stop.")
            return
        self.set_busy(True)
        if what:
            self.status.set(what)

        def on_message(m):
            if m[0] == "log":
                self.q.put(("log", m[1]))
            elif m[0] == "done":
                self.q.put(("done", done, m[1]))
            else:
                self.q.put(("error", m[1], m[2] if len(m) > 2 else ""))

        self.proc = PJ.start("core.jobs", name, args, on_message)

    def stop_job(self):
        p = self.proc
        if p is not None and p.is_alive():
            p.terminate()
            self.log("stopped")

    def _poll(self):
        try:
            while True:
                m = self.q.get_nowait()
                if m[0] == "log":
                    self.log(m[1])
                elif m[0] == "done":
                    self.set_busy(False)
                    if m[1]:
                        try:
                            m[1](m[2])
                        except Exception as e:  # noqa: BLE001
                            self.log("ERROR: %s" % e)
                            print(traceback.format_exc(), file=sys.stderr)
                elif m[0] == "error":
                    self.set_busy(False)
                    self.log("ERROR: " + m[1])
                    self.status.set("That did not work: " + m[1])
                    print(m[2], file=sys.stderr)
                elif m[0] == "overlay":
                    if m[1] == self._ov_job:
                        m[2]()
        except queue.Empty:
            pass
        self.root.after(60, self._poll)

    # ---- the model ------------------------------------------------------------------------------------------------------------------
    def pick_model(self):
        p = filedialog.askopenfilename(title="Model", filetypes=[("Models", "*.mdl *.glb *.gltf *.obj *.fbx"), ("All files", "*.*")])
        if p:
            self.v_model.set(p)
            self.v_pose.set("auto")
            if not self.v_name.get():
                self.v_name.set(Path(p).stem)
            self.load_model()

    def pick_mpic(self):
        p = filedialog.askopenfilename(title="The mesh's own picture", filetypes=[("Pictures", "*.png *.jpg *.jpeg *.bmp *.tga"), ("All files", "*.*")])
        if p:
            self.v_mpic.set(p)

    def load_model(self):
        path = self.v_model.get().strip()
        if not path:
            self.pick_model()
            return
        if not os.path.isfile(path):
            messagebox.showerror("Model", "No such file:\n%s" % path)
            return
        pose = self.v_pose.get().strip() or "auto"
        if pose[:1].isdigit():
            pose = "seq:%s:0" % pose.split()[0]

        def done(sub):
            self.sub = sub
            self.result = None
            for p in self.pics:
                p.fit = p.base = None
            self.v_name.set(self.v_name.get() or sub.name)
            if sub.sequences:
                self.pose_box.configure(values=["auto", "rest"] + ["seq:%d:0   %s" % (i, s.split("  ", 1)[1]) for i, s in enumerate(sub.sequences)])
            self._fill_tex_tree()
            self.model_info.config(text="%d triangles. Pose: %s. %s" % (sub.tri_count, sub.pose, " ".join(n.rstrip(".") + "." for n in sub.notes)))
            self.status.set("Loaded %s. Add pictures on the PICTURES tab." % sub.name)
            self.view.set("model")
            self.refresh(frame=True)

        pose = pose.split()[0] if pose.startswith("seq") else pose
        self.run_proc("load_model", (path, pose, self.v_facing.get(), int(self.v_size.get()), self.v_mpic.get().strip()), done,
                      "Loading %s ..." % os.path.basename(path))

    def _fill_tex_tree(self):
        t = self.tex_tree
        t.delete(*t.get_children())
        labels = []
        for i, s in enumerate(self.sub.slots):
            t.insert("", "end", iid=str(i), values=(s.name, "%dx%d" % (s.width, s.height), s.tris, "yes" if s.generate else "no"))
            labels.append("%d  %s" % (i, s.name))
        self.slot_box.configure(values=labels)
        if labels:
            first = next((i for i, s in enumerate(self.sub.slots) if s.generate), 0)
            self.v_slot.set(labels[first])

    def toggle_slot(self, e=None):
        sel = self.tex_tree.selection()
        if not sel or self.sub is None:
            return
        i = int(sel[0])
        s = self.sub.slots[i]
        if not s.tris:
            return
        s.generate = not s.generate
        self.tex_tree.item(sel[0], values=(s.name, "%dx%d" % (s.width, s.height), s.tris, "yes" if s.generate else "no"))

    # ---- pictures -----------------------------------------------------------------------------------------------------------------------
    def add_pictures(self):
        paths = filedialog.askopenfilenames(title="Pictures of the character",
                                            filetypes=[("Pictures", "*.png *.jpg *.jpeg *.bmp *.tga *.webp"), ("All files", "*.*")])
        if not paths:
            return
        paths = list(paths)

        def next_one(res=None):
            if res is not None:
                rgb, alpha, m, how = res
                p = Pic(cur[0], rgb, alpha, m, how)
                guess = Path(cur[0]).stem.lower()
                for s in ("back", "left", "right", "front"):
                    if s in guess:
                        p.side = s
                        break
                self.pics.append(p)
                self._fill_pic_tree()
                self.select_pic(len(self.pics) - 1)
            if paths:
                cur[0] = paths.pop(0)
                self.run_proc("load_picture", (cur[0],), next_one, "Reading and matting %s ..." % os.path.basename(cur[0]))
            else:
                self.status.set("Check each matte, set each picture's side, then FIT.")

        cur = [None]
        next_one()

    def remove_picture(self):
        if 0 <= self.sel < len(self.pics):
            del self.pics[self.sel]
            self.sel = min(self.sel, len(self.pics) - 1)
            self._fill_pic_tree()
            self.select_pic(self.sel)

    def _fill_pic_tree(self):
        t = self.pic_tree
        t.delete(*t.get_children())
        for i, p in enumerate(self.pics):
            t.insert("", "end", iid=str(i), values=(p.name, F.side_name(p.angle), p.how))
        self.fit_pick.configure(values=["%d  %s (%s)" % (i + 1, p.name, F.side_name(p.angle)) for i, p in enumerate(self.pics)])

    def _pic_selected(self, e=None):
        sel = self.pic_tree.selection()
        if sel:
            i = int(sel[0])
            if i != self.sel:
                self.select_pic(i)

    def select_pic(self, i):
        self.sel = i
        self.pending_lm = None
        if 0 <= i < len(self.pics):
            p = self.pics[i]
            if str(i) not in self.pic_tree.selection():
                self.pic_tree.selection_set(str(i))
            self.fit_pick.current(i)
            if isinstance(p.side, (int, float)):
                self.v_side.set("angle")
                self.v_angle.set("%g" % p.side)
            else:
                self.v_side.set(p.side)
            self._show_fit_info()
        self.refresh(frame=True)

    def cur(self):
        return self.pics[self.sel] if 0 <= self.sel < len(self.pics) else None

    def set_side(self):
        p = self.cur()
        if p is None:
            return
        v = self.v_side.get()
        if v == "angle":
            try:
                v = float(self.v_angle.get()) % 360.0
            except ValueError:
                messagebox.showerror("Side", "The angle is a number of degrees.")
                return
        if v != p.side:
            p.side = v
            p.fit = p.base = None
            p.landmarks = []
            self.result = None
        self._fill_pic_tree()
        self.select_pic(self.sel)

    def _brush_changed(self):
        self.pa.brush = float(self.v_brush_r.get()) if self.v_brush.get() != "off" and self.view.get() == "picture" else 0.0
        self.pa.redraw()

    def clear_brushes(self):
        p = self.cur()
        if p is not None:
            p.layer[:] = 0
            p.fit = p.base = None
            self.refresh()

    def rematte(self):
        p = self.cur()
        if p is None:
            return

        def done(r):
            p.auto, p.how = r
            p.fit = p.base = None
            self._fill_pic_tree()
            self.refresh()

        self.run_proc("matte", (p.rgb, p.alpha, True), done, "Matting %s ..." % p.name)

    # ---- the fit --------------------------------------------------------------------------------------------------------------------
    def fit(self, all_pics):
        if self.sub is None:
            messagebox.showinfo("Fit", "Load the model first.")
            return
        idx = list(range(len(self.pics))) if all_pics else ([self.sel] if self.cur() else [])
        if not idx:
            messagebox.showinfo("Fit", "Add a picture first.")
            return
        items = [(self.pics[i].matte(), self.pics[i].angle, None, list(self.pics[i].landmarks)) for i in idx]

        def done(fits):
            for i, f in zip(idx, fits):
                self.pics[i].fit = f
                self.pics[i].base = f
            self.zero_nudge(redraw=False)
            self.result = None
            self._show_fit_info()
            self.view.set("fit")
            self.refresh()
            self.status.set("Fitted. Judge the orange outline against the picture; nudge or add landmark pairs if it is off.")

        self.run_proc("fit_all", (self.sub.preview[0], items, bool(self.v_bend.get())), done, "Fitting ...")

    def _show_fit_info(self):
        p = self.cur()
        if p is None or p.fit is None:
            self.fit_info.config(text="Not fitted yet.")
        else:
            f = p.fit
            txt = "%.3f px a unit, roll %.1f deg. Overlap %.3f, %.3f with the bend." % (f.s, f.theta, f.iou_rigid, f.iou)
            if f.notes:
                txt += " " + " ".join(f.notes)
            self.fit_info.config(text=txt)
        self.lm_info.config(text="%d pair%s%s" % (len(p.landmarks) if p else 0, "" if p and len(p.landmarks) == 1 else "s",
                                                  ", waiting for the model point" if self.pending_lm else "") if p else "")

    def zero_nudge(self, redraw=True):
        for var, lab in self.nudge.values():
            var.set(0.0)
            lab.config(text="0")
        if redraw:
            self.apply_nudge()

    def apply_nudge(self):
        p = self.cur()
        if p is None or p.base is None:
            return
        b = p.base
        k = 1.0 + self.nudge["scale"][0].get() / 100.0
        dth = self.nudge["roll"][0].get()
        P = self.sub.preview[0].reshape(-1, 3)
        x, y, _ = F.to_view(P, b.angle)
        xc, yc = (x.min() + x.max()) * 0.5, (y.min() + y.max()) * 0.5
        cx, cy = b.sim(xc, yc)
        f = F.Fit(b.angle, b.s * k, b.theta + dth, 0.0, 0.0, b.tps, b.iou_rigid, b.iou, list(p.landmarks), list(b.notes))
        X0, Y0 = f.sim(xc, yc)
        f.tx = cx - X0 + self.nudge["x"][0].get()
        f.ty = cy - Y0 + self.nudge["y"][0].get()
        p.fit = f
        self.result = None
        self.refresh()

    def rebend(self):
        p = self.cur()
        if p is None or p.fit is None:
            messagebox.showinfo("Fit", "Fit the picture first.")
            return

        def done(f):
            p.fit = p.base = f
            self.zero_nudge(redraw=False)
            self._show_fit_info()
            self.refresh()

        self.run_proc("refine_bend", (self.sub.preview[0], p.matte(), p.fit, list(p.landmarks)), done, "Bending ...")

    def lm_pop(self):
        p = self.cur()
        if p and p.landmarks:
            p.landmarks.pop()
        self.pending_lm = None
        self._show_fit_info()
        self.refresh()

    def lm_clear(self):
        p = self.cur()
        if p:
            p.landmarks = []
        self.pending_lm = None
        self._show_fit_info()
        self.refresh()

    # ---- mouse on the panels ----------------------------------------------------------------------------------------------------
    def _mouse_a(self, kind, x, y):
        p = self.cur()
        if p is None:
            return
        mode = self.view.get()
        if mode == "picture" and self.v_brush.get() != "off":
            val = 1 if self.v_brush.get() == "keep" else 2
            r = float(self.v_brush_r.get())
            if kind == "press" or self._last_paint is None:
                MT.paint(p.layer, x, y, r, val)
            else:
                x0, y0 = self._last_paint
                n = max(1, int(math.hypot(x - x0, y - y0) / max(1.0, r * 0.4)))
                for i in range(1, n + 1):
                    MT.paint(p.layer, x0 + (x - x0) * i / n, y0 + (y - y0) * i / n, r, val)
            self._last_paint = None if kind == "release" else (x, y)
            p.fit = p.base = None
            self.result = None
            if self._paint_after is None:
                self._paint_after = self.root.after(50, self._paint_refresh)
        elif mode == "fit" and self.v_lm.get() and kind == "press":
            self.pending_lm = (x, y)
            self._show_fit_info()
            self.refresh()

    def _paint_refresh(self):
        self._paint_after = None
        self.refresh()

    def _mouse_b(self, kind, x, y):
        p = self.cur()
        if p is None or kind != "press" or self.view.get() != "fit" or not self.v_lm.get() or self.pending_lm is None:
            return
        mv = getattr(self, "_mv", None)
        if mv is None:
            return
        tri, bary = mv
        i, j = int(y), int(x)
        if not (0 <= i < tri.shape[0] and 0 <= j < tri.shape[1]) or tri[i, j] < 0:
            self.status.set("That is not on the model. Click on the model.")
            return
        P = (bary[i, j].astype(np.float64)[:, None] * self.sub.preview[0][tri[i, j]].astype(np.float64)).sum(axis=0)
        p.landmarks.append((self.pending_lm[0], self.pending_lm[1], float(P[0]), float(P[1]), float(P[2])))
        self.pending_lm = None
        self._show_fit_info()
        self.status.set("Pair %d added. Press Bend again to use it." % len(p.landmarks))
        self.refresh()

    # ---- texture -----------------------------------------------------------------------------------------------------------------
    def generate(self):
        if self.sub is None or not self.pics:
            messagebox.showinfo("Generate", "Load a model and add at least one picture first.")
            return
        if not any(s.generate for s in self.sub.slots):
            messagebox.showinfo("Generate", "No texture is set to be made (MODEL tab).")
            return
        pics = [(p.name, p.rgb, p.matte(), p.angle, p.fit, list(p.landmarks)) for p in self.pics]
        opt = G.Options(fill=self.v_fill.get(), even_light=bool(self.v_even.get()))

        def done(r):
            res, fits = r
            for p, f in zip(self.pics, fits):
                if p.fit is None:
                    p.fit = p.base = f
            self.result = res
            self.evened = res.evened
            t = self.gen_info
            t.delete("1.0", "end")
            for to in res.textures:
                s = self.sub.slots[to.slot]
                st = to.stats
                t.insert("end", "%-14s seen %5.1f%%  mirrored %4.1f%%  filled %5.1f%% (%s)\n" %
                         (s.name[:14], 100 * st["seen"], 100 * st["mirrored"], 100 * st["filled"], st["rest"]))
            for n in res.notes:
                t.insert("end", n + "\n")
            self.view.set("compare")
            self.refresh(frame=True)
            self.status.set("Made. Turn the model in the viewer; SAVE when it looks right.")

        self.run_proc("generate", (self.sub, pics, opt, bool(self.v_bend.get())), done, "Generating ...")

    def pick_out(self):
        p = filedialog.askdirectory(title="Folder to save into")
        if p:
            self.v_out.set(p)

    def save(self):
        if self.result is None:
            messagebox.showinfo("Save", "Generate the texture first (TEXTURE tab).")
            return
        pics = [(p.name, p.rgb, p.matte(), p.fit) for p in self.pics]
        ins = [p.path for p in self.pics] + ([self.v_mpic.get()] if self.v_mpic.get() else [])

        def done(paths):
            self.status.set("Saved %d files to %s" % (len(paths), self.v_out.get()))

        self.run_proc("save", (self.sub, self.result, pics, self.v_out.get(), self.v_name.get() or self.sub.name, ins,
                               bool(self.v_mdlcopy.get()), bool(self.v_dither.get()), bool(self.v_check.get())), done, "Saving ...")

    # ---- what the right side shows ------------------------------------------------------------------------------------------------
    def _tab_changed(self, e=None):
        i = self.nb.index(self.nb.select())
        want = ["sheet", "model", "picture", "fit", "compare", "compare"][i]
        if want == "compare" and self.result is None:
            want = "model"
        self.view.set(want)
        self._brush_changed()
        self.refresh(frame=True)

    def reset_views(self):
        self.viewer.reset_view()
        self.pa.reset()
        self.pb.reset()

    def _layout(self, parts):
        for w in (self.viewer, self.pa, self.pb):
            w.grid_forget()
        for c in range(3):
            self.stage.columnconfigure(c, weight=0)
        self.stage.rowconfigure(0, weight=1)
        for c, w in enumerate(parts):
            w.grid(row=0, column=c, sticky="nsew", padx=(0 if c == 0 else 4, 0))
            self.stage.columnconfigure(c, weight=1)

    def _slot_index(self):
        try:
            return int(self.v_slot.get().split()[0])
        except Exception:  # noqa: BLE001
            return 0

    def _textures(self):
        over = {}
        if self.result is not None:
            over = {t.slot: t.rgb for t in self.result.textures}
        return self.sub.textures_rgb(over)

    def _scene(self, label, sub_label):
        pos, nor, uv, tex = self.sub.preview
        k = VIEW_H / max(self.sub.height, 1e-6)
        ly = R.Layer(pos * k, nor, uv, tex)
        return Scene([ly], self._textures(), "tex", False, bounds=pos.reshape(-1, 3) * k, label=label, sublabel=sub_label)

    def refresh(self, frame=False):
        mode = self.view.get()
        if mode == "sheet":
            self._layout([self.pa])
            if self.sheet_img is None:
                self.pa.clear("Add pictures on the SHEET tab and make the sheet")
                return
            a = self.sheet_img[:, :, 3:4].astype(np.float32) / 255.0
            yy, xx = np.indices(a.shape[:2])
            chk = np.where(((yy // 16 + xx // 16) % 2) == 0, 60.0, 90.0)[:, :, None]
            img = self.sheet_img[:, :, :3] * a + chk * (1 - a)
            self.pa.points = []
            self.pa.set_image(np.clip(img, 0, 255).astype(np.uint8), 1.0, label="SHEET", sublabel="checks: transparent around the views")
            return
        self.pa.brush = float(self.v_brush_r.get()) if (mode == "picture" and self.v_brush.get() != "off") else 0.0
        if mode == "model":
            self._layout([self.viewer])
            if self.sub is None:
                self.viewer.set_scenes([])
                return
            self.viewer.set_scenes([self._scene("FRONT", "%s, %d triangles" % (self.sub.name, self.sub.tri_count))], frame=frame)
            return
        p = self.cur()
        if mode == "picture":
            self._layout([self.pa])
            if p is None:
                self.pa.clear("Add a picture on the PICTURES tab")
                return
            m = p.matte()
            rgb = p.rgb.astype(np.float32)
            v = self.v_pview.get()
            if v == "Matte":
                img = np.repeat((m * 255.0)[:, :, None], 3, axis=2)
            elif v == "Cut out":
                yy, xx = np.indices(m.shape)
                chk = np.where(((yy // 12 + xx // 12) % 2) == 0, 60.0, 90.0)[:, :, None]
                img = rgb * m[:, :, None] + chk * (1 - m[:, :, None])
            else:
                tint = np.array([120.0, 40.0, 170.0])
                img = rgb * m[:, :, None] + (rgb * 0.3 + tint * 0.5) * (1 - m[:, :, None])
            self.pa.points = []
            self.pa.set_image(np.clip(img, 0, 255).astype(np.uint8), 1.0, label=p.name.upper(), sublabel="%s, matte %s" % (F.side_name(p.angle), p.how))
            return
        if mode == "fit":
            self._layout([self.pa, self.pb])
            if p is None or self.sub is None:
                self.pa.clear("Load a model and add a picture")
                self.pb.clear("")
                return
            self._draw_model_view(p)
            if p.fit is None:
                m = p.matte()
                self.pa.points = self._lm_points(p)
                self.pa.set_image((p.rgb * (0.35 + 0.65 * m[:, :, None])).astype(np.uint8), 1.0, label=p.name.upper(),
                                  sublabel="not fitted yet: press Auto fit")
                return
            self._ov_job += 1
            job = self._ov_job
            pos, nor = self.sub.preview[0], self.sub.preview[1]
            fit, rgb, m, ghost = p.fit, p.rgb, p.matte(), bool(self.v_ghost.get())

            def work():
                try:
                    f = min(1.0, 1100.0 / max(m.shape))
                    img = F.overlay(rgb, m, pos, fit, 1100, ghost, nor)
                except Exception as e:  # noqa: BLE001
                    self.q.put(("log", "overlay failed: %s" % e))
                    return

                def show():
                    self.pa.points = self._lm_points(p)
                    self.pa.set_image(img, f, label=p.name.upper(), sublabel="orange: the fitted model, purple: the matte")
                self.q.put(("overlay", job, show))

            threading.Thread(target=work, daemon=True).start()
            return
        if mode == "compare":
            if self.sub is None:
                self._layout([self.viewer])
                return
            self._layout([self.viewer, self.pa])
            ang = p.angle if p is not None else 0.0
            self.viewer.set_scenes([self._scene("RESULT" if self.result is not None else "THE MODEL'S OWN TEXTURE", F.side_name(ang))], frame=True)
            for c in self.viewer.cams:
                c.yaw = ang
                c.pitch = 0.0
            self.viewer._home = [R.Camera(c.yaw, c.pitch, c.dist, c.target, c.fov) for c in self.viewer.cams]
            self.viewer.redraw()
            if p is not None:
                img = self.evened[self.sel] if (self.evened is not None and self.sel < len(self.evened)) else p.rgb
                self.pa.points = []
                self.pa.set_image(img, 1.0, label=p.name.upper(), sublabel="as projected" if self.evened is not None else "")
            else:
                self.pa.clear("no picture")
            return
        if mode == "texture":
            self._layout([self.pa])
            if self.sub is None:
                self.pa.clear("Load a model first")
                return
            si = self._slot_index()
            t = next((t for t in self.result.textures if t.slot == si), None) if self.result is not None else None
            if t is not None:
                from core import output as O
                img = O.source_map(t) if self.v_srcmap.get() else t.rgb
                lab = "NEW TEXTURE"
            else:
                img = self.sub.textures_rgb()[si]
                lab = "THE MODEL'S OWN TEXTURE"
            s = self.sub.slots[si]
            self.pa.points = []
            self.pa.set_image(img, 1.0, label=lab, sublabel="%s, %dx%d" % (s.name, s.width, s.height))

    def _lm_points(self, p):
        pts = [(lm[0], lm[1], str(i + 1), "#5CFFA8") for i, lm in enumerate(p.landmarks)]
        if self.pending_lm is not None:
            pts.append((self.pending_lm[0], self.pending_lm[1], "?", "#FFC857"))
        return pts

    def _draw_model_view(self, p):
        w, h = 520, 760
        img, tri, bary, mapping = F.model_view(self.sub.preview[0], self.sub.preview[1], p.angle, w, h, self.sub.preview[2],
                                               self.sub.preview[3], self._textures())
        self._mv = (tri, bary)
        k, x0, ytop = mapping
        pts = []
        r, u, d = F.view_axes(p.angle)
        for i, lm in enumerate(p.landmarks):
            P = np.array(lm[2:5])
            pts.append(((P @ r - x0) * k, (ytop - P @ u) * k, str(i + 1), "#5CFFA8"))
        self.pb.points = pts
        self.pb.set_image(img, 1.0, label="THE MODEL FROM THE %s" % F.side_name(p.angle).upper(),
                          sublabel="click here for the second point of a pair" if self.v_lm.get() else "")


def run():
    sys.setswitchinterval(0.001)
    root = tk.Tk()
    App(root)
    root.mainloop()
