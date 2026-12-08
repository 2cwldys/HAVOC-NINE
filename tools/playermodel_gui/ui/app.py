"""The window.

On the left four tabs that go in order, SOURCE, FIT, CHECK, SAVE; on the right the viewer, which is always there and always shows
something real: the Meshy model as given, the donor with its skeleton and hitboxes, the model after it was fitted onto the donor's
skeleton, the skinning drawn by bone, and the finished .mdl read back from its own bytes, animated by the donor's 171 sequences.

Nothing is written to disk until SAVE. Every job that takes more than a moment runs in a worker thread and reports through a queue,
the way the upscaler does.
ASCII only.
"""
from __future__ import annotations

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
from PIL import Image, ImageTk

from core import build as B
from core import decimate as D
from core import procjob as PJ
from core import export as X
from core import render as R
from core import skin as S
from core import stance as ST
from core import verify as V
from core.mdl_read import Mdl
from ui import theme
from ui.banner import Banner, asset
from ui.scrollframe import ScrollFrame
from ui.viewer import Scene, Viewer
from core import jobs as _jobs  # noqa: F401  (imported here so the built program carries it for the job process)
from ui import editors as ED

TITLE = "H9 PLAYERMODEL MAKER"
HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent))


def bundled_donor() -> Path | None:
    for p in (HERE / "model" / "gordon.mdl", HERE / "gordon.mdl"):
        if p.is_file():
            return p
    return None


def flat_layer(pos, faces, vcol=None, uv=None, tex=None):
    P = pos[faces]
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    ly = R.Layer(P, np.repeat(n[:, None, :], 3, axis=1))
    if uv is not None:
        ly.uv = uv[faces]
        ly.tex = np.zeros(len(faces), dtype=np.int32) if tex is None else tex
    if vcol is not None:
        ly.vcol = vcol
    return ly


def box_edges(mn, mx):
    c = [(x, y, z) for x in (mn[0], mx[0]) for y in (mn[1], mx[1]) for z in (mn[2], mx[2])]
    idx = [(0, 1), (2, 3), (4, 5), (6, 7), (0, 2), (1, 3), (4, 6), (5, 7), (0, 4), (1, 5), (2, 6), (3, 7)]
    return [(np.array(c[a]), np.array(c[b])) for a, b in idx]


def heat(v):
    """0..1 to a blue-green-yellow-red ramp, (n, 3) uint8."""
    v = np.clip(v, 0, 1)
    r = np.clip(v * 3 - 1, 0, 1)
    g = np.clip(1 - np.abs(v * 3 - 1.5) * 0.9, 0, 1)
    b = np.clip(1.4 - v * 3, 0, 1)
    return (np.stack([r, g, b], axis=-1) * 255).astype(np.uint8)


class App:
    def __init__(self, root: tk.Tk):
        self.root = root
        self.app_title = "H9 Playermodel Maker"
        root.title(self.app_title)
        root.geometry("1480x900")
        root.minsize(1100, 700)
        theme.apply(root)
        ico = asset("h9.ico")
        if ico:
            try:
                root.iconbitmap(str(ico))
            except Exception:
                pass
        self.q: queue.Queue = queue.Queue()
        self.busy = False
        self.cancel_flag = False
        self.proc = None
        # data
        self.donor: Mdl | None = None
        self.donor_raw: Mdl | None = None   # the donor as loaded, before any borrowed stance
        self.donor_geom = None
        self.donor_tex = []
        self.stage = B.Stage()
        self.src_preview = None            # (pos, uv, faces, texture rgb)
        self.res: Mdl | None = None
        self.res_geom = None
        self.res_tex = []
        self.last_check = None
        # tk variables
        self.v_src = tk.StringVar()
        self.v_tex = tk.StringVar()
        self.v_name = tk.StringVar(value="player")
        self.v_donor = tk.StringVar()
        self.v_stance = tk.StringVar()
        self.v_stance_scope = tk.StringVar(value="Whole body")
        self.v_stance_seqs = tk.StringVar(value="Standing only")
        self.v_tris = tk.IntVar(value=3600)
        self.v_texsize = tk.StringVar(value="512")
        self.v_dither = tk.BooleanVar(value=False)
        self.v_crease = tk.BooleanVar(value=False)
        self.v_crease_deg = tk.StringVar(value="55")
        self.v_repair = tk.BooleanVar(value=True)
        self.v_upscale = tk.BooleanVar(value=False)
        self.v_heal = tk.BooleanVar(value=False)
        self.v_reshape = tk.BooleanVar(value=False)
        self.v_tab = tk.StringVar(value="donor")
        self.v_mode = tk.StringVar(value="Textured")
        self.v_wire = tk.BooleanVar(value=False)
        self.v_skel = tk.BooleanVar(value=False)
        self.v_hit = tk.BooleanVar(value=False)
        self.v_stretch = tk.BooleanVar(value=False)
        self.v_ghost = tk.BooleanVar(value=False)
        self.v_sharp = tk.BooleanVar(value=False)
        self.v_seq = tk.StringVar()
        self.v_frame = tk.DoubleVar(value=0.0)
        self.v_speed = tk.StringVar(value="1x")
        self.v_bone = tk.StringVar(value="(all)")
        self.v_out = tk.StringVar(value=str(Path.home() / "H9 playermodels"))
        self.v_game = tk.StringVar()
        self.v_pathb = tk.BooleanVar(value=True)
        self.v_sources = tk.BooleanVar(value=True)
        self.v_sweep = tk.StringVar(value="Quick")
        self.fit_vars = {}
        self.playing = False
        self.last_tick = time.time()
        self.status = tk.StringVar(value="Pick a Meshy model on the SOURCE tab.")
        self._build()
        theme.autowrap(self.root)
        self.load_donor(bundled_donor())
        root.after(80, self._poll)
        root.after(40, self._tick)

    # ---- layout --------------------------------------------------------------------------------------------------
    def _build(self):
        r = self.root
        self.banner = Banner(r, asset("h9bg.jpg"), TITLE)
        self.banner.set_sub("a Meshy model in, a Specialists playermodel out")
        self.banner.pack(fill="x")
        body = ttk.Frame(r)
        body.pack(fill="both", expand=True, padx=10, pady=(4, 8))
        left = ttk.Frame(body, width=400)
        left.pack(side="left", fill="y", padx=(0, 8))
        left.pack_propagate(False)
        right = ttk.Frame(body)
        right.pack(side="left", fill="both", expand=True)
        self.nb = ttk.Notebook(left)
        self.nb.pack(fill="both", expand=True)
        self._tab_source()
        self._tab_fit()
        self._tab_check()
        self._tab_edit()
        self._tab_save()
        logf = ttk.Frame(left)
        logf.pack(fill="x", pady=(6, 0))
        self.progress = ttk.Progressbar(logf, mode="determinate")
        self.progress.pack(fill="x")
        self.log_text = tk.Text(logf, height=9, bg=theme.SURFACE, fg=theme.MUTED, font=theme.MONO, bd=0, wrap="word",
                                highlightthickness=1, highlightbackground=theme.LINE, insertbackground=theme.ACCENT)
        self.log_text.pack(fill="x", pady=(4, 0))
        self.log_text.configure(state="disabled")
        ttk.Label(left, textvariable=self.status, style="Muted.TLabel", wraplength=380).pack(fill="x", pady=(4, 0))
        # right: view bar, viewer, animation bar
        bar = ttk.Frame(right)
        bar.pack(fill="x")
        for key, text in (("input", "Meshy input"), ("donor", "Donor"), ("aligned", "Fitted"), ("skin", "Skinning"),
                          ("result", "Result"), ("compare", "Donor | Result"), ("all", "All three")):
            ttk.Radiobutton(bar, text=text, value=key, variable=self.v_tab, command=self.refresh).pack(side="left", padx=4)
        bar2 = ttk.Frame(right)
        bar2.pack(fill="x", pady=(4, 4))
        cb = ttk.Combobox(bar2, textvariable=self.v_mode, values=["Textured", "Flat", "Normals"], state="readonly", width=10)
        cb.pack(side="left")
        cb.bind("<<ComboboxSelected>>", lambda e: self.refresh())
        for var, text in ((self.v_wire, "Wireframe"), (self.v_skel, "Skeleton"), (self.v_hit, "Hitboxes"),
                          (self.v_stretch, "Stretch map"), (self.v_ghost, "Donor ghost"), (self.v_sharp, "Sharp edges")):
            ttk.Checkbutton(bar2, text=text, variable=var, command=self.refresh).pack(side="left", padx=6)
        ttk.Button(bar2, text="Reset view", command=lambda: self.viewer.reset_view()).pack(side="right")
        ttk.Button(bar2, text="View defaults", command=self.reset_view_options).pack(side="right", padx=6)
        self.v_link = tk.BooleanVar(value=False)
        ttk.Checkbutton(bar2, text="Link views", variable=self.v_link,
                        command=lambda: setattr(self.viewer, "link", bool(self.v_link.get()))).pack(side="right", padx=8)
        self.viewer = Viewer(right)
        self.viewer.pack(fill="both", expand=True)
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

    def _page(self, title):
        """A tab that scrolls when it is taller than the window; returns the frame to fill."""
        sf = ScrollFrame(self.nb)
        self.nb.add(sf, text=title)
        return sf.inner

    def _section(self, parent, title):
        ttk.Label(parent, text=title, style="Head.TLabel").pack(anchor="w", pady=(10, 2))

    def _row(self, parent, label, var, browse=None, width=30):
        f = ttk.Frame(parent)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text=label, width=9).pack(side="left")
        ttk.Entry(f, textvariable=var, width=width).pack(side="left", fill="x", expand=True)
        if browse:
            ttk.Button(f, text="...", width=3, command=browse).pack(side="left", padx=(4, 0))
        return f

    def _tab_source(self):
        t = self._page("1  SOURCE")
        self._section(t, "MODEL IN")
        self._row(t, "Model", self.v_src, self.pick_src)
        self._row(t, "Picture", self.v_tex, self.pick_tex)
        ttk.Label(t, text="A .glb, .gltf, .obj or .fbx with its picture inside or beside it. Ask Meshy for an A-pose: arms down and a little out.",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=4)
        self._section(t, "DONOR")
        self._row(t, "Donor", self.v_donor, self.pick_donor)
        ttk.Label(t, text="The skeleton, hitboxes and 171 animations come from the donor. Built in: Action Gordon by Morfeo.",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=4)
        self._section(t, "STANDING ANIMATION  (optional)")
        self._row(t, "From", self.v_stance, self.pick_stance)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Take", width=9).pack(side="left")
        cb = ttk.Combobox(f, textvariable=self.v_stance_seqs, values=["Standing only", "All animations"], state="readonly", width=15)
        cb.pack(side="left")
        cb.bind("<<ComboboxSelected>>", lambda e: self.refresh_stance())
        cb = ttk.Combobox(f, textvariable=self.v_stance_scope, values=["Whole body", "Arms only"], state="readonly", width=11)
        cb.pack(side="left", padx=6)
        cb.bind("<<ComboboxSelected>>", lambda e: self.refresh_stance())
        ttk.Button(f, text="Reset", width=6, command=self.clear_stance).pack(side="left")
        ttk.Label(t, text="Use the standing animation of another playermodel .mdl, for example RepuHeavy's hands-down stance, instead of "
                          "the donor's. Whole body copies the full pose; Arms only keeps the donor's back and legs.",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=4)
        self._section(t, "OUTPUT")
        self._row(t, "Name", self.v_name)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Triangles", width=9).pack(side="left")
        self.lbl_tris = ttk.Label(f, text="3600", width=5)
        ttk.Scale(f, from_=1200, to=4000, variable=self.v_tris,
                  command=lambda v: (self.v_tris.set(int(float(v)) // 100 * 100), self.lbl_tris.config(text=str(self.v_tris.get())))
                  ).pack(side="left", fill="x", expand=True)
        self.lbl_tris.pack(side="left")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Picture", width=9).pack(side="left")
        ttk.Combobox(f, textvariable=self.v_texsize, values=["128", "256", "512"], state="readonly", width=6).pack(side="left")
        ttk.Checkbutton(f, text="dither", variable=self.v_dither).pack(side="left", padx=10)
        ttk.Button(f, text="Defaults", width=9, command=self.reset_output).pack(side="right")
        f = ttk.Frame(t)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="Edges", width=9).pack(side="left")
        ttk.Checkbutton(f, text="hold sharp edges over", variable=self.v_crease).pack(side="left")
        ttk.Combobox(f, textvariable=self.v_crease_deg, values=["35", "45", "55", "65", "75"], state="readonly", width=4).pack(side="left", padx=4)
        ttk.Label(f, text="degrees", style="Muted.TLabel").pack(side="left")
        ttk.Label(t, text="Sharp edges: where the surface turns more than that across an edge (a cap's peak, a collar, a boot sole), the "
                          "cut-down mesh is held to the original's edge. Off by default: on the test model it cost more shape than it kept. "
                          "The viewer's Sharp edges switch shows which edges count.", style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=(2, 0))
        self.btn_make = ttk.Button(t, text="MAKE THE PLAYERMODEL", style="Accent.TButton", command=self.make)
        self.btn_make.pack(fill="x", pady=(14, 4))
        ttk.Label(t, text="Cuts the model to the triangle budget, fits it to the donor's skeleton, skins it, writes the .mdl and checks it. "
                          "The viewer shows each stage.", style="Muted.TLabel", wraplength=360).pack(anchor="w")

    def _tab_fit(self):
        t = self._page("2  FIT")
        self._section(t, "FIT ON THE DONOR")
        specs = [("scale", "Size", 0.8, 1.2, 1.0), ("turn", "Turn (x90)", 0, 3, 0)]
        self._fit_slider(t, "scale_mul", "Size", 0.8, 1.25, 1.0, 0.01)
        self._fit_slider(t, "turn", "Turn x90", 0, 3, 0, 1)
        self._section(t, "JOINT HEIGHTS  (donor units, he is 73 tall)")
        self._fit_slider(t, "z_apex", "Armpit", 40, 66, 55.9, 0.1)
        self._fit_slider(t, "clav_z", "Shoulder", 50, 70, 59.9, 0.1)
        self._fit_slider(t, "head_z", "Neck cut", 56, 70, 64.3, 0.1)
        self._fit_slider(t, "crotch_z", "Crotch", 28, 44, 36.5, 0.1)
        self._fit_slider(t, "hip_cone_deg", "Hip cone", 30, 85, 58, 1)
        self._fit_slider(t, "ankle_mix", "Ankle", 0, 1, 0.5, 0.01)
        self._fit_slider(t, "ankle_off", "Ankle +/-", -3, 3, 0, 0.1)
        self._fit_slider(t, "arm_turn", "Arm angle", 0, 1, 1, 0.05)
        f = ttk.Frame(t)
        f.pack(fill="x", pady=(10, 2))
        ttk.Button(f, text="Apply", style="Accent.TButton", command=self.apply_fit).pack(side="left")
        ttk.Button(f, text="Back to measured", command=self.reset_fit).pack(side="left", padx=8)
        self._section(t, "LOOK AT ONE BONE")
        self.bone_box = ttk.Combobox(t, textvariable=self.v_bone, state="readonly", values=["(all)"])
        self.bone_box.pack(fill="x")
        self.bone_box.bind("<<ComboboxSelected>>", lambda e: (self.v_tab.set("skin"), self.refresh()))
        ttk.Label(t, text="The values are measured from the model. Fix what looks wrong in the Skinning view, then press Apply "
                          "(a second or two).", style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=8)

    def _fit_slider(self, parent, key, label, lo, hi, default, step):
        f = ttk.Frame(parent)
        f.pack(fill="x", pady=1)
        ttk.Label(f, text=label, width=10).pack(side="left")
        var = tk.DoubleVar(value=default)
        lab = ttk.Label(f, text="%g" % default, width=6, style="Muted.TLabel")

        def moved(v, var=var, lab=lab, step=step):
            x = round(float(v) / step) * step
            var.set(x)
            lab.config(text=("%d" % x) if step >= 1 else ("%.2f" % x if step < 0.1 else "%.1f" % x))

        ttk.Scale(f, from_=lo, to=hi, variable=var, command=moved).pack(side="left", fill="x", expand=True)
        lab.pack(side="left")
        self.fit_vars[key] = (var, lab, default, step)

    def _tab_check(self):
        t = self._page("3  CHECK")
        self._section(t, "LOOK CHECK  (the made model against the original)")
        f = ttk.Frame(t)
        f.pack(fill="x")
        ttk.Button(f, text="Run the look check", command=self.look_check).pack(side="left")
        ttk.Button(f, text="Show the six views", command=self.show_look).pack(side="left", padx=6)
        self.look_text = tk.Text(t, height=6, bg=theme.SURFACE, fg=theme.TEXT, font=theme.MONO, bd=0, wrap="word",
                                 highlightthickness=1, highlightbackground=theme.LINE)
        self.look_text.pack(fill="x", pady=6)
        self.look_text.tag_configure("good", foreground=theme.GOOD)
        self.look_text.tag_configure("bad", foreground=theme.BAD)
        self.look_text.tag_configure("muted", foreground=theme.MUTED)
        ttk.Label(t, text="Both drawn from six sides, unlit, and compared pixel by pixel; the head and the body apart. Colour off: the "
                          "mean difference (0 to 255). Bad: pixels off by more than 90. Shape off: pixels only one of the two covers "
                          "(a lost cap peak, a hole).", style="Muted.TLabel", wraplength=360).pack(anchor="w")
        self._section(t, "SELF-REPAIR")
        ttk.Checkbutton(t, text="Repair by itself after making", variable=self.v_repair).pack(anchor="w", pady=1)
        ttk.Checkbutton(t, text="Make the picture bigger when it is too small (upscale)", variable=self.v_upscale).pack(anchor="w", pady=1)
        ttk.Checkbutton(t, text="Texture repair model: fill texels still wrong from around them", variable=self.v_heal).pack(anchor="w", pady=1)
        ttk.Checkbutton(t, text="Repair the shape too (slow: cuts the mesh again)", variable=self.v_reshape).pack(anchor="w", pady=1)
        ttk.Button(t, text="Repair now", command=self.repair_now).pack(anchor="w", pady=(4, 2))
        ttk.Label(t, text="Every fix is tried, scored with the look check and kept only if the model got closer to the original; "
                          "anything that makes it worse is thrown out. What you changed by hand in the editors is never redone. "
                          "Upscaling uses the H9 Upscaler's AI model when tools/upscaler_gui is installed beside this tool (all on "
                          "this computer), otherwise a plain enlargement.", style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=(2, 4))
        self._section(t, "FAST CHECK")
        ttk.Button(t, text="Run the fast check", command=self.fast_check).pack(anchor="w")
        self.check_text = tk.Text(t, height=11, bg=theme.SURFACE, fg=theme.TEXT, font=theme.MONO, bd=0, wrap="word",
                                  highlightthickness=1, highlightbackground=theme.LINE)
        self.check_text.pack(fill="x", pady=6)
        self.check_text.tag_configure("good", foreground=theme.GOOD)
        self.check_text.tag_configure("bad", foreground=theme.BAD)
        self.check_text.tag_configure("muted", foreground=theme.MUTED)
        self._section(t, "WORST POSES  (double-click to view)")
        cols = ("seq", "stretch", "frame")
        self.tree = ttk.Treeview(t, columns=cols, show="headings", height=7)
        for c, w in (("seq", 190), ("stretch", 70), ("frame", 60)):
            self.tree.heading(c, text=c)
            self.tree.column(c, width=w, anchor="w")
        self.tree.pack(fill="x")
        self.tree.bind("<Double-1>", self.jump_pose)
        self._section(t, "POSE SWEEP")
        f = ttk.Frame(t)
        f.pack(fill="x")
        ttk.Combobox(f, textvariable=self.v_sweep, state="readonly", width=20,
                     values=["Quick", "Thorough", "Everything (hours)"]).pack(side="left")
        ttk.Button(f, text="Start", command=self.sweep).pack(side="left", padx=6)
        ttk.Button(f, text="Stop", command=self.stop_job).pack(side="left")
        ttk.Label(t, text="Renders poses of the finished model from several sides and counts see-through pixels: holes in the surface, "
                          "not gaps between the legs. Quick: about 700 poses, 6 sides. Thorough: about 1,600 poses, 12 sides. "
                          "Everything: all 6,113 poses, 18 sides.", style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=6)

    def _tab_edit(self):
        t = self._page("4  EDIT")
        self._section(t, "BY HAND")
        for text, kind in (("Paint the picture ...", "paint"), ("Your own picture, or move and stretch the texture ...", "texture"),
                           ("Edit the mesh ...", "mesh"), ("Bones and skinning ...", "bones"), ("Animations ...", "anim")):
            ttk.Button(t, text=text, command=lambda k=kind: self.open_editor(k)).pack(fill="x", pady=2)
        ttk.Label(t, text="Each opens its own window. Nothing changes until its Apply button; then the model is written again. What you "
                          "change by hand is kept through a refit and the self-repair never redoes it. Making the model again from the "
                          "SOURCE tab starts over without them.", style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=4)
        self._section(t, "CHANGED BY HAND")
        self.lbl_edits = ttk.Label(t, text="nothing", style="Muted.TLabel", wraplength=360)
        self.lbl_edits.pack(anchor="w")
        ttk.Button(t, text="Drop every change made by hand", command=self.drop_edits).pack(anchor="w", pady=6)

    def edits_text(self):
        st = self.stage
        out = []
        if "texture" in st.edits:
            out.append("the picture is painted")
        if st.mesh_delta is not None:
            moved = int((np.abs(st.mesh_delta).max(axis=1) > 1e-6).sum())
            out.append("%d mesh points moved" % moved)
        if st.face_keep is not None:
            out.append("%d faces deleted" % int((~st.face_keep).sum()))
        if st.bone_moves:
            out.append("%d joints moved" % len(st.bone_moves))
        if st.skin_override:
            out.append("%d points painted to another bone" % len(st.skin_override))
        if st.anim_edits:
            out.append("%d animation edits" % len(st.anim_edits))
        return "; ".join(out) or "nothing"

    def open_editor(self, kind):
        st = self.stage
        if st.mdl_bytes is None or st.skinned is None:
            messagebox.showinfo("Edit", "Make the model first.")
            return
        if self.busy:
            messagebox.showinfo("Edit", "Wait for the job that is running.")
            return
        from ui import texedit as TE
        cls = {"paint": ED.PaintEditor, "texture": TE.TextureEditor, "mesh": ED.MeshEditor, "bones": ED.BoneEditor,
               "anim": ED.AnimEditor}[kind]
        try:
            cls(self, self.edit_data(kind))
        except Exception as e:  # noqa: BLE001
            messagebox.showerror("Edit", "The editor could not open:\n%s" % e)
            print(traceback.format_exc(), file=sys.stderr)

    def edit_data(self, kind):
        st = self.stage
        p, u, f = st.dec
        if kind in ("paint", "texture"):
            pic = st.baked if st.baked is not None else st.tex_rgb
            return {"picture": pic, "baked": st.baked_auto if st.baked_auto is not None else pic, "pos": st.aligned, "uv": u, "faces": f}
        if kind == "mesh":
            has = st.mesh_delta is not None and len(st.mesh_delta) == len(st.aligned)
            return {"pos": st.aligned, "base": st.aligned - st.mesh_delta if has else st.aligned, "faces": f, "uv": u, "tex": st.tex_rgb,
                    "keep": st.face_keep}
        if kind == "bones":
            sk = st.skinned
            return {"donor": st.donor, "moves": dict(st.bone_moves), "pos": sk.pos, "faces": sk.faces, "bone": sk.bone,
                    "override": list(st.skin_override)}
        return {"model": self.res, "donor": st.donor, "edits": list(st.anim_edits)}

    def edit_apply(self, kind, payload):
        st = self.stage
        if self.busy:
            messagebox.showinfo("Edit", "Wait for the job that is running, then press Apply again.")
            return
        opt = self.fit_options(self.options())

        def done(st2):
            self.stage = st2
            self.adopt_result()
            self.lbl_edits.config(text=self.edits_text())
            self.status.set("Written again with your changes.")
            self.refresh()

        if kind == "paint":
            st.baked = np.asarray(payload["picture"], dtype=np.uint8)
            st.edits.add("texture")
            self.run_proc("rewrite", (st, opt, ("palette",)), done)
        elif kind == "mesh":
            has = st.mesh_delta is not None and len(st.mesh_delta) == len(st.aligned)
            base = st.aligned - st.mesh_delta if has else st.aligned
            st.mesh_delta = np.asarray(payload["pos"], dtype=np.float64) - base
            st.aligned = np.asarray(payload["pos"], dtype=np.float64)
            keep = np.asarray(payload["keep"], dtype=bool)
            st.face_keep = None if keep.all() else keep
            st.edits.add("mesh")
            self.run_proc("rewrite", (st, opt, ("skin",)), done)
        elif kind == "bones":
            st.bone_moves = dict(payload["moves"])
            merged = {tuple(np.round(np.asarray(o[:3], dtype=np.float64), 4)): tuple(o) for o in st.skin_override}
            for o in payload["override"]:
                merged[tuple(np.round(np.asarray(o[:3], dtype=np.float64), 4))] = tuple(o)
            st.skin_override = list(merged.values())
            st.edits.add("bones")
            params = {k: float(getattr(st.params, k)) for k in ("z_apex", "clav_z", "head_z", "crotch_z", "hip_cone_deg", "ankle_mix",
                                                                  "ankle_off", "arm_turn") if hasattr(st.params, k)}
            self.run_proc("refit", (st, opt, params), done)
        elif kind == "anim":
            st.anim_edits = [dict(e) for e in payload["edits"]]
            if st.anim_edits:
                st.edits.add("animation")
            else:
                st.edits.discard("animation")
            self.run_proc("rewrite", (st, opt, ()), done)
        self.status.set("Writing the model again with your changes ...")

    def drop_edits(self):
        st = self.stage
        if not st.edits and st.mesh_delta is None and not st.bone_moves and not st.anim_edits and not st.skin_override:
            return
        if not messagebox.askyesno("Drop", "Drop every change made by hand (%s)?" % self.edits_text()):
            return
        painted = "texture" in st.edits
        st.edits = set()
        st.mesh_delta = None
        st.face_keep = None
        st.bone_moves = {}
        st.skin_override = []
        st.anim_edits = []
        if painted and st.baked_auto is not None:
            st.baked = st.baked_auto
        opt = self.fit_options(self.options())
        params = {k: float(getattr(st.params, k)) for k in ("z_apex", "clav_z", "head_z", "crotch_z", "hip_cone_deg", "ankle_mix",
                                                              "ankle_off", "arm_turn") if hasattr(st.params, k)}

        def done(st2):
            self.stage = st2
            if painted:
                self.run_proc("rewrite", (st2, opt, ("palette",)), finish)
                return
            finish(st2)

        def finish(st3):
            self.stage = st3
            self.adopt_result()
            self.lbl_edits.config(text=self.edits_text())
            self.status.set("Every change made by hand was dropped.")
            self.refresh()

        self.run_proc("refit", (st, opt, params), done)

    def _tab_save(self):
        t = self._page("5  SAVE")
        self._section(t, "SAVE")
        self._row(t, "Folder", self.v_out, self.pick_out)
        ttk.Checkbutton(t, text="Also build with studiomdl (a second check)", variable=self.v_pathb).pack(anchor="w", pady=2)
        ttk.Checkbutton(t, text="Keep the sources: SMD, QC, BMP", variable=self.v_sources).pack(anchor="w", pady=2)
        ttk.Button(t, text="Defaults", width=9, command=self.reset_save).pack(anchor="w", pady=2)
        ttk.Button(t, text="Save the playermodel", style="Accent.TButton", command=self.save).pack(fill="x", pady=8)
        self._section(t, "INSTALL IN THE GAME")
        self._row(t, "Game", self.v_game, self.pick_game)
        ttk.Button(t, text="Install into models\\player\\<name>\\", command=self.install).pack(fill="x", pady=4)
        ttk.Label(t, text="Pick the game's ts folder. Other players only see the model if they have the same file.",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=(8, 2))
        ttk.Label(t, text="Action Gordon (by Morfeo) may not be reproduced or modified without his permission, and the model made here "
                          "carries its skeleton and animations. See THIRD_PARTY_LICENSES.txt.",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w", pady=(2, 8))

    # ---- helpers -------------------------------------------------------------------------------------------------
    def log(self, text):
        self.log_text.configure(state="normal")
        self.log_text.insert("end", text + "\n")
        self.log_text.see("end")
        self.log_text.configure(state="disabled")

    def set_busy(self, b):
        self.busy = b
        self.btn_make.config(state="disabled" if b else "normal")
        self.root.config(cursor="watch" if b else "")

    def run_job(self, fn, done=None):
        if self.busy:
            return
        self.set_busy(True)
        self.cancel_flag = False

        def work():
            try:
                res = fn()
                self.q.put(("done", done, res))
            except Exception as e:  # noqa: BLE001
                self.q.put(("error", str(e), traceback.format_exc()))

        threading.Thread(target=work, daemon=True).start()

    def stop_job(self):
        """Stops what is running: a sweep at its next pose, a job process at once."""
        self.cancel_flag = True
        p = self.proc
        if p is not None and p.is_alive():
            p.terminate()

    def run_proc(self, name, args, done=None):
        """A heavy job (core/jobs.py) in a separate process: the window keeps drawing and answering the mouse whatever it does. Its log
        lines, its answer and its errors come back through the same queue as run_job's."""
        if self.busy:
            return
        self.set_busy(True)
        self.cancel_flag = False

        def on_message(m):
            if m[0] == "log":
                self.q.put(("log", m[1]))
            elif m[0] == "done":
                self.q.put(("done", done, m[1]))
            else:
                self.q.put(("error", m[1], m[2] if len(m) > 2 else ""))

        self.proc = PJ.start("core.jobs", name, args, on_message)

    def _poll(self):
        try:
            while True:
                m = self.q.get_nowait()
                if m[0] == "log":
                    self.log(m[1])
                elif m[0] == "progress":
                    self.progress.configure(maximum=max(1, m[2]), value=m[1])
                    if len(m) > 3:
                        self.status.set(m[3])
                elif m[0] == "done":
                    self.set_busy(False)
                    if m[1]:
                        m[1](m[2])
                elif m[0] == "error":
                    self.set_busy(False)
                    self.log("ERROR: " + m[1])
                    self.status.set("That did not work: " + m[1])
                    print(m[2], file=sys.stderr)
        except queue.Empty:
            pass
        self.root.after(80, self._poll)

    def qlog(self, text):
        self.q.put(("log", text))

    # ---- picking files ---------------------------------------------------------------------------------------------
    def pick_src(self):
        p = filedialog.askopenfilename(title="Meshy model", filetypes=[("Meshy models", "*.glb *.gltf *.obj *.fbx"), ("All files", "*.*")])
        if p:
            self.v_src.set(p)
            if self.v_name.get() in ("", "player"):
                self.v_name.set("".join(c for c in Path(p).stem.lower() if c.isalnum() or c == "_")[:24] or "player")
            self.load_source()

    def pick_tex(self):
        p = filedialog.askopenfilename(title="Base colour picture", filetypes=[("Pictures", "*.png *.jpg *.jpeg *.bmp *.tga"), ("All files", "*.*")])
        if p:
            self.v_tex.set(p)
            if self.v_src.get():
                self.load_source()

    def pick_donor(self):
        p = filedialog.askopenfilename(title="Donor model", filetypes=[("Studio models", "*.mdl")])
        if p:
            self.load_donor(Path(p))

    def pick_stance(self):
        p = filedialog.askopenfilename(title="Player model to borrow the stance from", filetypes=[("Studio models", "*.mdl")])
        if p:
            self.v_stance.set(p)
            self.refresh_stance()

    def clear_stance(self):
        self.v_stance.set("")
        self.refresh_stance()

    def refresh_stance(self):
        """The donor with the chosen stance borrowed into it (or the plain donor when none is chosen)."""
        if self.donor_raw is None:
            return
        path = self.v_stance.get().strip()
        try:
            if path:
                scope = "arms" if self.v_stance_scope.get().startswith("Arms") else "body"
                which = "all" if self.v_stance_seqs.get().startswith("All") else "idle"
                self.root.config(cursor="watch")
                self.root.update_idletasks()
                self.donor = ST.borrow(self.donor_raw, path, which, scope, self.log)
            else:
                self.donor = self.donor_raw
        except Exception as e:  # noqa: BLE001
            self.donor = self.donor_raw
            self.v_stance.set("")
            messagebox.showerror("Stance", "The stance could not be borrowed:\n%s" % e)
        finally:
            self.root.config(cursor="")
        self._donor_changed()

    def pick_out(self):
        p = filedialog.askdirectory(title="Folder to save into")
        if p:
            self.v_out.set(p)

    def pick_game(self):
        p = filedialog.askdirectory(title="The game's ts folder")
        if p:
            self.v_game.set(p)

    # ---- loading ---------------------------------------------------------------------------------------------------
    def load_donor(self, path):
        try:
            if path is None:
                raise ValueError("the built-in donor is missing: pick a donor .mdl")
            self.donor_raw = self.donor = B.load_donor(str(path))
            self.donor_geom = self.donor.geometry()
            self.donor_tex = [t.rgb() for t in self.donor.textures]
            from core import skeleton as SK
            SK.classify(self.donor)
        except Exception as e:  # noqa: BLE001
            self.donor = None
            messagebox.showerror("Donor", "This donor cannot be used:\n%s" % e)
            return
        self.v_donor.set("built in: Action Gordon" if str(path).endswith("gordon.mdl") and HERE in Path(path).parents else str(path))
        if self.v_stance.get().strip():
            self.refresh_stance()
            return
        self._donor_changed()

    def _donor_changed(self):
        labels = ["%d  %s  (%d frames)" % (i, s["label"], s["numframes"]) for i, s in enumerate(self.donor.sequences)]
        self.seq_box.configure(values=labels)
        start = 1 if len(labels) > 1 else 0
        self.v_seq.set(labels[start])
        self.v_frame.set(0)
        self.frame_scale.configure(to=max(1, self.donor.sequences[start]["numframes"] - 1))
        self.log("donor: %s, %d bones, %d sequences" % (self.v_donor.get(), self.donor.nbones, len(self.donor.sequences)))
        self.stage = B.Stage()
        self.res = None
        self.refresh(frame=True)

    def load_source(self):
        src = self.v_src.get()
        if not src or self.donor is None:
            return
        tp = self.v_tex.get() or None

        def done(r):
            self.stage, self.src_preview = r
            self.res = None
            self.status.set("Loaded. Look at it in the viewer, then press MAKE.")
            self.v_tab.set("all")
            self.refresh(frame=True)

        self.status.set("Loading %s ..." % Path(src).name)
        self.run_proc("load_source", (src, self.donor, tp), done)

    # ---- making ----------------------------------------------------------------------------------------------------
    def options(self) -> B.Options:
        o = B.Options(name=self.v_name.get() or "player", target_tris=int(self.v_tris.get()), texture_size=int(self.v_texsize.get()),
                      dither=bool(self.v_dither.get()), crease=10.0 if self.v_crease.get() else 0.0,
                      crease_deg=float(self.v_crease_deg.get() or 55), auto_repair=bool(self.v_repair.get()),
                      upscale=bool(self.v_upscale.get()), repair_model=bool(self.v_heal.get()), repair_shape=bool(self.v_reshape.get()))
        return o

    def fit_options(self, o: B.Options):
        o.scale_mul = float(self.fit_vars["scale_mul"][0].get())
        t = int(round(self.fit_vars["turn"][0].get()))
        o.turn = t if t else None
        return o

    def make(self):
        if self.donor is None:
            return
        if not self.v_src.get():
            self.pick_src()
            return
        st0 = self.stage
        if st0.edits or st0.bone_moves or st0.anim_edits or st0.mesh_delta is not None:
            if not messagebox.askyesno("Make again", "Making again starts from the original and drops what you changed by hand (%s). "
                                                     "Go ahead?" % self.edits_text()):
                return
        opt = self.options()
        self.progress.configure(maximum=1, value=0)
        tp = self.v_tex.get() or None
        src = self.v_src.get()
        self.log("---- making %s" % opt.name)

        def done(r):
            self.stage, self.src_preview = r
            self.reset_fit(sync_only=True)
            self.adopt_result()
            self.status.set("Made. Orbit it, play the animations, then CHECK.")
            self.v_tab.set("compare")
            self.refresh(frame=True)
            if self.stage.qa is not None:
                self.show_qa(self.stage.qa)
            self.fast_check()

        self.status.set("Making %s ..." % opt.name)
        self.run_proc("make", (src, self.donor, opt, tp), done)

    def apply_fit(self):
        st = self.stage
        if st.dec is None:
            messagebox.showinfo("Fit", "Make the model first.")
            return
        opt = self.fit_options(self.options())
        params = {k: float(self.fit_vars[k][0].get())
                  for k in ("z_apex", "clav_z", "head_z", "crotch_z", "hip_cone_deg", "ankle_mix", "ankle_off", "arm_turn")}

        def done(st2):
            self.stage = st2
            self.adopt_result()
            self.status.set("Refitted.")
            self.refresh()
            self.fast_check()

        self.status.set("Refitting ...")
        self.run_proc("refit", (st, opt, params), done)

    def reset_fit(self, sync_only=False):
        """Every fit slider back to what was measured from the model; Size and Turn (not measured) and every slider before a model is
        made go back to their own defaults."""
        st = self.stage
        for k, (var, lab, dflt, step) in self.fit_vars.items():
            x = float(getattr(st.params, k)) if st.params is not None and hasattr(st.params, k) else float(dflt)
            var.set(x)
            lab.config(text=("%d" % x) if step >= 1 else ("%.2f" % x if step < 0.1 else "%.1f" % x))
        if not sync_only and st.params is not None:
            self.apply_fit()

    def reset_output(self):
        """Triangles, picture size and dither back to their defaults (the name stays)."""
        self.v_tris.set(3600)
        self.lbl_tris.config(text="3600")
        self.v_texsize.set("512")
        self.v_dither.set(False)
        self.v_crease.set(False)
        self.v_crease_deg.set("55")

    def reset_view_options(self):
        """The viewer's mode, toggles, playback speed and camera back to their defaults."""
        self.v_mode.set("Textured")
        for v in (self.v_wire, self.v_skel, self.v_hit, self.v_stretch, self.v_ghost, self.v_link, self.v_sharp):
            v.set(False)
        self.viewer.link = False
        self.v_speed.set("1x")
        self.viewer.reset_view()
        self.refresh()

    def reset_save(self):
        """The save folder, the game folder and the two save options back to their defaults."""
        self.v_out.set(str(Path.home() / "H9 playermodels"))
        self.v_game.set("")
        self.v_pathb.set(True)
        self.v_sources.set(True)

    def adopt_result(self):
        st = self.stage
        if st.mdl_bytes is None:
            return
        self.res = Mdl(st.mdl_bytes)
        self.res_geom = self.res.geometry()
        self.res_tex = [t.rgb() for t in self.res.textures]
        used = sorted(set(int(b) for b in st.skinned.bone))
        self.bone_box.configure(values=["(all)"] + [self.donor.bones[b].name for b in used])

    # ---- scenes ----------------------------------------------------------------------------------------------------
    def seq_index(self):
        try:
            return int(self.v_seq.get().split()[0])
        except Exception:
            return 0

    def pick_seq(self):
        si = self.seq_index()
        nf = max(1, self.donor.sequences[si]["numframes"])
        self.frame_scale.configure(to=max(1, nf - 1))
        self.v_frame.set(0)
        self.refresh_pose()

    def refresh_pose(self):
        self.lbl_frame.config(text="frame %d" % int(self.v_frame.get()))
        self.refresh()

    def toggle_play(self):
        self.playing = not self.playing
        self.viewer.playing = self.playing
        self.btn_play.config(text="Pause" if self.playing else "Play")
        self.last_tick = time.time()
        if not self.playing:
            self.refresh()

    def _tick(self):
        if self.playing and self.donor is not None and self.v_tab.get() in ("donor", "result", "compare", "all"):
            now = time.time()
            dt = now - self.last_tick
            self.last_tick = now
            si = self.seq_index()
            s = self.donor.sequences[si]
            sp = float(self.v_speed.get().rstrip("x"))
            f = self.v_frame.get() + dt * s["fps"] * sp
            nf = max(1, s["numframes"])
            f = f % nf if nf > 1 else 0
            self.v_frame.set(f)
            self.lbl_frame.config(text="frame %d" % int(f))
            if not self.viewer._drag:
                self.refresh()
        self.root.after(33, self._tick)

    def mode(self):
        return {"Textured": "tex", "Flat": "flat", "Normals": "normal"}[self.v_mode.get()]

    def skeleton_lines(self, mdl, bw, roles_only=True):
        lines = []
        for i, b in enumerate(mdl.bones):
            if b.parent >= 0:
                lines.append((bw[b.parent][:, 3], bw[i][:, 3]))
        return lines

    def hitbox_lines(self, mdl, bw):
        lines = []
        for hb in mdl.hitboxes:
            m = bw[hb["bone"]]
            for a, b in box_edges(hb["min"], hb["max"]):
                lines.append((m[:, :3] @ a + m[:, 3], m[:, :3] @ b + m[:, 3]))
        return lines

    def scene_donor(self, ghost=False):
        d, g = self.donor, self.donor_geom
        bw = d.pose(self.seq_index(), float(self.v_frame.get()))
        ly = R.to_layer(d, g, bw)
        wv, _ = d.world_vertices(g, bw)
        sc = Scene([ly], self.donor_tex, self.mode(), self.v_wire.get(), bounds=wv, label="DONOR",
                   sublabel=d.sequences[self.seq_index()]["label"])
        if self.v_skel.get():
            sc.lines += self.skeleton_lines(d, bw)
        if self.v_hit.get():
            sc.lines += self.hitbox_lines(d, bw)
        return sc

    def stand_range(self):
        key = id(self.donor)
        if getattr(self, "_stand", (None,))[0] != key:
            d = self.donor
            wv, _ = d.world_vertices(self.donor_geom, d.pose(min(1, len(d.sequences) - 1), 0.0))
            self._stand = (key, float(wv[:, 2].min()), float(wv[:, 2].max()))
        return self._stand[1], self._stand[2]

    def scene_input(self):
        if self.src_preview is None:
            return None
        p, u, f, tex = self.src_preview
        # shown at the donor's height and standing where the posed donor stands (the animations put the origin mid hull),
        # so the two read side by side, level and the same size
        zmin, zmax = self.stand_range()
        lo, hi = p.min(axis=0), p.max(axis=0)
        k = (zmax - zmin) / max(float(hi[2] - lo[2]), 1e-6)
        p = (p - np.array([(lo[0] + hi[0]) * 0.5, (lo[1] + hi[1]) * 0.5, lo[2]])) * k + np.array([0.0, 0.0, zmin])
        ly = flat_layer(p, f, uv=u, tex=None)
        return Scene([ly], [tex], self.mode(), self.v_wire.get(), bounds=p, label="MESHY INPUT",
                     sublabel="%d triangles" % self.stage.src.tri_count)

    def scene_aligned(self):
        st = self.stage
        if st.aligned is None:
            return None
        p, u, f = st.dec
        ly = flat_layer(st.aligned, f, uv=u)
        layers = [ly]
        sc = Scene(layers, [st.tex_rgb if st.tex_rgb is not None else np.asarray(st.src.texture)], self.mode(), self.v_wire.get(),
                   bounds=st.aligned, label="FITTED ON THE DONOR", sublabel="%d triangles" % len(f))
        if self.v_ghost.get():
            gl = R.to_layer(self.donor, self.donor_geom, self.donor.rest_world())
            gl.alpha = 0.25
            sc.layers = [gl, ly]
            sc.textures = [st.tex_rgb if st.tex_rgb is not None else np.asarray(st.src.texture)]
            # the donor layer uses the donor's own textures, so draw it as a flat tint instead
            gl.uv = None
            gl.tex = None
        rest = self.donor.rest_world()
        sc.lines = self.skeleton_lines(self.donor, rest) + (self.hitbox_lines(self.donor, rest) if self.v_hit.get() else [])
        self.add_sharp(sc, st.aligned, f)
        return sc

    def add_sharp(self, sc, pos, faces):
        """The sharp edges (core/decimate.crease_edges at the chosen angle) drawn on the scene, when the switch is on."""
        if not self.v_sharp.get():
            return
        try:
            deg = float(self.v_crease_deg.get() or 55)
        except ValueError:
            deg = 55.0
        segs = D.crease_edges(pos, faces, deg)
        sc.surface_lines.append((segs, (255, 226, 40)))
        sc.sublabel = (sc.sublabel + "   " if sc.sublabel else "") + "%d sharp edges over %g degrees" % (len(segs), deg)

    def scene_skin(self):
        st = self.stage
        sk = st.skinned
        if sk is None:
            return None
        faces = sk.faces
        bone = sk.bone
        # one colour per triangle: the bone most of its corners follow
        bf = bone[faces]
        maj = np.where(bf[:, 0] == bf[:, 1], bf[:, 0], np.where(bf[:, 1] == bf[:, 2], bf[:, 1], bf[:, 0]))
        col = R.BONE_PALETTE[maj % len(R.BONE_PALETTE)].astype(np.float64)
        want = self.v_bone.get()
        if want != "(all)":
            names = [b.name for b in self.donor.bones]
            wi = names.index(want) if want in names else -1
            dim = maj != wi
            col[dim] = col[dim] * 0.18 + 25
        vc = np.repeat(col[:, None, :], 3, axis=1)
        ly = flat_layer(sk.pos, faces, vcol=vc)
        sc = Scene([ly], [], "flat", self.v_wire.get(), bounds=sk.pos, label="SKINNING",
                   sublabel="%d cut, %d holes closed" % (sk.cut_faces, sk.caps))
        sc.lines = self.skeleton_lines(self.donor, self.donor.rest_world())
        return sc

    def scene_result(self):
        if self.res is None:
            return None
        m, g = self.res, self.res_geom
        bw = m.pose(self.seq_index(), float(self.v_frame.get()))
        ly = R.to_layer(m, g, bw)
        wv, _ = m.world_vertices(g, bw)
        label = "RESULT"
        sub = self.donor.sequences[self.seq_index()]["label"]
        if self.v_stretch.get():
            e = V._edges(g)
            wv0, _ = m.world_vertices(g, m.rest_world())
            l0 = np.linalg.norm(wv0[e[:, 0]] - wv0[e[:, 1]], axis=1)
            l1 = np.linalg.norm(wv[e[:, 0]] - wv[e[:, 1]], axis=1)
            d = np.abs(l1 - l0)
            per = np.zeros(len(wv))
            np.maximum.at(per, e[:, 0], d)
            np.maximum.at(per, e[:, 1], d)
            _, _, _, _, vid = m.flat_mesh(g, bw)
            ly.vcol = heat(per[vid] / 12.0).reshape(-1, 3, 3)
            sub += "   stretch map: red = 12 units or more"
        sc = Scene([ly], self.res_tex, self.mode(), self.v_wire.get(), bounds=wv, label=label, sublabel=sub)
        if self.v_sharp.get():
            P = ly.pos.reshape(-1, 3)
            self.add_sharp(sc, P, np.arange(len(P)).reshape(-1, 3))
        if self.v_skel.get():
            sc.lines += self.skeleton_lines(m, bw)
        if self.v_hit.get():
            sc.lines += self.hitbox_lines(m, bw)
        return sc

    def refresh(self, frame=False):
        if self.donor is None:
            return
        tab = self.v_tab.get()
        pick = {"input": [self.scene_input], "donor": [self.scene_donor], "aligned": [self.scene_aligned], "skin": [self.scene_skin],
                "result": [self.scene_result], "compare": [self.scene_donor, self.scene_result],
                "all": [self.scene_input, self.scene_donor, self.scene_result]}[tab]
        scenes = [f() for f in pick]
        scenes = [s for s in scenes if s is not None]
        if not scenes:
            self.status.set({"input": "No Meshy model loaded yet.", "aligned": "Make the model first.", "skin": "Make the model first.",
                             "result": "Make the model first."}.get(tab, ""))
            scenes = [self.scene_donor()]
        self.viewer.set_scenes(scenes, frame=frame or tab != getattr(self, "_last_tab", None))
        self._last_tab = tab

    # ---- checks ----------------------------------------------------------------------------------------------------
    def fast_check(self):
        st = self.stage
        if st.mdl_bytes is None:
            messagebox.showinfo("Check", "Make the model first.")
            return
        data, donor, tris = st.mdl_bytes, (st.out_donor if st.out_donor is not None else self.donor), len(st.mesh.tris)

        def done(r):
            checks, rep, rep_d, holes = r
            t = self.check_text
            t.delete("1.0", "end")
            for ok, msg in checks:
                t.insert("end", ("OK   " if ok else "BAD  ") + msg + "\n", "good" if ok else "bad")
            t.insert("end", "\nstretch over %d poses: worst %.1f units, 99%% under %.1f\n" % (rep["poses"], rep["worst"], rep["p99"]), "good" if rep["worst"] < rep_d["worst"] else "bad")
            t.insert("end", "the donor's own mesh: worst %.1f, 99%% under %.1f\n" % (rep_d["worst"], rep_d["p99"]), "muted")
            t.insert("end", "see-through pixels: %d over %d poses (worst %d)\n" % (holes["total"], holes["poses"], holes["worst"]),
                     "good" if holes["worst"] < 150 else "bad")
            self.tree.delete(*self.tree.get_children())
            labels = {s["label"]: i for i, s in enumerate(self.donor.sequences)}
            for lab, val, fr, bones in rep["top"]:
                self.tree.insert("", "end", values=(lab, "%.1f" % val, fr), tags=(str(labels.get(lab, 0)),))
            self.last_check = r
            self.status.set("Checked: worst stretch %.1f units (the donor's own is %.1f)." % (rep["worst"], rep_d["worst"]))

        self.run_proc("check", (data, donor, tris), done)

    def look_check(self):
        st = self.stage
        if st.dec is None or st.tex_rgb is None:
            messagebox.showinfo("Look check", "Make the model first.")
            return

        def done(r):
            self.last_look = r
            self.show_qa(r)
            self.status.set("Look check done. 'Show the six views' shows where it differs.")

        self.status.set("Drawing the original and the made model from six sides ...")
        self.run_proc("look", (st,), done)

    def show_qa(self, r):
        t = self.look_text
        t.delete("1.0", "end")
        for part in ("head", "body"):
            x = r[part]
            ok = x["bad"] < 0.06 and x["silhouette"] < 0.04
            t.insert("end", "%-5s colour off %4.1f   bad %4.1f%%   shape off %4.1f%%\n" % (part, x["colour"], 100 * x["bad"], 100 * x["silhouette"]),
                     "good" if ok else "bad")
        if r.get("worst"):
            (yaw, pitch), part, bad = r["worst"]
            t.insert("end", "worst view: from %d degrees, the %s, %.1f%% bad\n" % (yaw, part, 100 * bad), "muted")
        if "score" in r:
            t.insert("end", "score %.4f (lower is closer to the original)\n" % r["score"], "muted")
        wrong = int(((r["face_bad"] > 0.08) & (r["face_px"] >= 12)).sum()) if "face_bad" in r else 0
        t.insert("end", "%d faces look wrong somewhere\n" % wrong, "muted")

    def show_look(self):
        r = getattr(self, "last_look", None)
        if not r or "images" not in r:
            self.look_check()
            return
        rows = [np.concatenate(trip, axis=1) for trip in r["images"]]
        sheet = np.concatenate(rows, axis=0)
        win = tk.Toplevel(self.root)
        win.title("Look check: original | made | where they differ (red: colour, blue: shape)")
        win.configure(bg=theme.BG)
        h = max(300, self.root.winfo_screenheight() - 160)
        k = min(1.0, h / sheet.shape[0])
        im = Image.fromarray(sheet)
        if k < 1.0:
            im = im.resize((int(sheet.shape[1] * k), int(sheet.shape[0] * k)), Image.LANCZOS)
        ph = ImageTk.PhotoImage(im)
        lab = tk.Label(win, image=ph, bg=theme.BG)
        lab.image = ph
        lab.pack()

    def repair_now(self):
        st = self.stage
        if st.mdl_bytes is None:
            messagebox.showinfo("Self-repair", "Make the model first.")
            return
        opt = self.fit_options(self.options())
        self.log("---- self-repair")

        def done(st2):
            self.stage = st2
            self.adopt_result()
            self.refresh()
            if st2.qa is not None:
                self.show_qa(st2.qa)
            self.status.set("Self-repair finished; the log says what was kept.")

        self.status.set("Repairing ...")
        self.run_proc("repair", (st, opt), done)

    def jump_pose(self, e):
        sel = self.tree.selection()
        if not sel or self.res is None:
            return
        lab, _, fr = self.tree.item(sel[0], "values")
        for i, s in enumerate(self.donor.sequences):
            if s["label"] == lab:
                self.v_seq.set("%d  %s  (%d frames)" % (i, lab, s["numframes"]))
                self.frame_scale.configure(to=max(1, s["numframes"] - 1))
                self.v_frame.set(float(fr))
                self.playing = False
                self.btn_play.config(text="Play")
                self.v_stretch.set(True)
                self.v_tab.set("result")
                self.refresh_pose()
                break

    def sweep(self):
        if self.res is None:
            messagebox.showinfo("Sweep", "Make the model first.")
            return
        preset = self.v_sweep.get()
        m = self.res
        if preset == "Quick":
            poses, angles, ppu = V.sample_poses(m, stride=16), (0, 60, 120, 180, 240, 300), 4.0
        elif preset == "Thorough":
            poses, angles, ppu = V.sample_poses(m, stride=4), tuple(range(0, 360, 30)), 6.0
        else:
            poses = [(si, f) for si, s in enumerate(m.sequences) if s["seqgroup"] == 0 for f in range(max(1, s["numframes"]))]
            angles, ppu = tuple(range(0, 360, 20)), 10.0
            if not messagebox.askyesno("Everything", "%d poses from %d sides at 10 pixels a unit takes hours. Go ahead?" % (len(poses), len(angles))):
                return
        t0 = time.time()
        self.log("---- sweep: %d poses, %d sides, %g px/unit" % (len(poses), len(angles), ppu))

        def prog(i, n):
            el = time.time() - t0
            eta = el / max(1, i) * (n - i)
            self.q.put(("progress", i, n, "sweep %d of %d poses, about %d min left" % (i, n, eta // 60)))

        def job():
            return V.hole_report(m, poses, angles, ppu, prog, lambda: self.cancel_flag, self.res_geom)

        def done(r):
            seq, fr, ang = r["worst_pose"] if r["worst_pose"] else (0, 0, 0)
            self.log("sweep done: %d poses, %d see-through pixels in all, worst %d at %s frame %d from %d deg"
                     % (r["poses"], r["total"], r["worst"], m.sequences[seq]["label"], fr, ang))
            self.status.set("Sweep finished: worst %d see-through pixels in one view." % r["worst"])

        self.run_job(job, done)

    # ---- saving ----------------------------------------------------------------------------------------------------
    def save(self):
        st = self.stage
        if st.mdl_bytes is None:
            messagebox.showinfo("Save", "Make the model first.")
            return
        out = Path(self.v_out.get())
        name = self.v_name.get() or "player"
        opt = self.options()
        pathb, sources = self.v_pathb.get(), self.v_sources.get()

        def job():
            return X.save_all(st, self.donor, out, name, pathb, sources, self.qlog)

        def done(r):
            self.status.set("Saved to %s" % r)
            self.log("saved: " + str(r))

        self.run_job(job, done)

    def install(self):
        st = self.stage
        if st.mdl_bytes is None:
            messagebox.showinfo("Install", "Make the model first.")
            return
        g = self.v_game.get()
        if not g:
            self.pick_game()
            g = self.v_game.get()
            if not g:
                return
        try:
            d = X.install(st, Path(g), self.v_name.get() or "player")
        except Exception as e:  # noqa: BLE001
            messagebox.showerror("Install", str(e))
            return
        self.log("installed: " + str(d))
        self.status.set("Installed in %s. Pick it in the game's player model menu." % d)


def run():
    sys.setswitchinterval(0.001)    # the window gets the interpreter back quickly while a job runs
    root = tk.Tk()
    App(root)
    root.mainloop()
