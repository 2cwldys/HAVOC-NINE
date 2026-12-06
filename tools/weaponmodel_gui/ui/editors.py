"""The editors: change a made model by hand, for what the automatic steps cannot get right. Four windows, opened from the EDIT tab:

  Paint       the picture: brush, eraser (back to the bake), colour picker, fill, heal (the texture repair model under the brush),
              clone and blur; on the flat picture or straight on the model.
  Mesh        the shape: select points with a brush, move them, grab, smooth, push or pull with a brush, scale, delete faces;
              mirrored across the middle if wanted.
  Bones       the skeleton: move a joint (the pivot moves, the mesh stays), and paint which bone a part of the mesh follows.
  Animation   the motion: turn or move a bone over one frame (with a smooth fall-off) or a whole sequence, as a list of edits.

Every editor has undo and redo (Ctrl+Z, Ctrl+Y) and changes nothing until "Apply to the model". What is applied is kept as data on
the stage (core/edits.py), so a refit or the self-repair puts it back rather than losing it, and the self-repair never redoes what was
changed by hand.

In the 3D views the left button is the tool, the right button orbits, the middle button pans and the wheel zooms.

The windows work on a host (the maker's App): host.root, host.edit_data(kind) gives what an editor shows, host.edit_apply(kind,
payload) takes what it applies. So the same windows can serve another maker.
ASCII only.
"""
from __future__ import annotations

import math
import tkinter as tk
from tkinter import colorchooser, filedialog, messagebox, ttk

import numpy as np
from PIL import Image, ImageTk

from core import edits as E
from core import inpaint as IP
from core import render as R
from ui import theme
from ui.edit_viewer import Scene, Viewer

SEL_COLOUR = (255, 226, 40)
BONE_COLOUR = (201, 107, 255)


def flat_layer(pos, faces, uv=None, vcol=None):
    P = pos[faces]
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    ly = R.Layer(P, np.repeat(n[:, None, :], 3, axis=1))
    if uv is not None:
        ly.uv = uv[faces]
        ly.tex = np.zeros(len(faces), dtype=np.int32)
    if vcol is not None:
        ly.vcol = vcol
    return ly


def soften(a: np.ndarray) -> np.ndarray:
    p = np.pad(a, ((1, 1), (1, 1), (0, 0)), mode="edge")
    rows = p[:-2] + 2.0 * p[1:-1] + p[2:]
    return (rows[:, :-2] + 2.0 * rows[:, 1:-1] + rows[:, 2:]) / 16.0


class History:
    def __init__(self, limit: int = 40):
        self.undo, self.redo, self.limit = [], [], limit

    def push(self, state):
        self.undo.append(state)
        del self.undo[:-self.limit]
        self.redo.clear()

    def back(self, current):
        if not self.undo:
            return None
        self.redo.append(current)
        return self.undo.pop()

    def forward(self, current):
        if not self.redo:
            return None
        self.undo.append(current)
        return self.redo.pop()


class Picker:
    """Which face, and where on it, is under a pixel of a viewer pane. The buffers are kept until the camera, the pane size or the
    geometry version change."""

    def __init__(self):
        self.key = None
        self.tri = self.bary = self.z = None

    def buffers(self, viewer, pane, layer, version):
        cam = viewer.cams[pane]
        w, h = viewer.pane_size()
        key = (cam.yaw, cam.pitch, cam.dist, tuple(cam.target), cam.fov, w, h, version)
        if key != self.key:
            sx, sy, z = cam.project(layer.pos.reshape(-1, 3), w, h)
            self.tri, self.bary, self.z = R.rasterize(sx.reshape(-1, 3), sy.reshape(-1, 3), z.reshape(-1, 3), w, h, layer.cull)
            self.key = key
        return self.tri, self.bary, self.z

    def at(self, viewer, pane, layer, version, x, y):
        tri, bary, _ = self.buffers(viewer, pane, layer, version)
        h, w = tri.shape
        xi, yi = int(x), int(y)
        if not (0 <= xi < w and 0 <= yi < h):
            return None
        t = int(tri[yi, xi])
        if t < 0:
            return None
        return t, bary[yi, xi].astype(np.float64)


class EditorBase(tk.Toplevel):
    TITLE = "Editor"

    def __init__(self, host, data):
        super().__init__(host.root)
        self.host, self.data = host, data
        self.title("%s -- %s" % (getattr(host, "app_title", "H9 Maker"), self.TITLE))
        self.configure(bg=theme.BG)
        self.geometry("1320x840")
        self.minsize(900, 600)
        self.hist = History()
        self.status = tk.StringVar(value="")
        left = ttk.Frame(self, width=310)
        left.pack(side="left", fill="y", padx=(10, 8), pady=8)
        left.pack_propagate(False)
        self.panel = left
        right = ttk.Frame(self)
        right.pack(side="left", fill="both", expand=True, padx=(0, 10), pady=8)
        self.area = right
        bar = ttk.Frame(left)
        bar.pack(side="bottom", fill="x", pady=(6, 0))
        ttk.Button(bar, text="Undo", width=6, command=self.undo).pack(side="left")
        ttk.Button(bar, text="Redo", width=6, command=self.redo).pack(side="left", padx=4)
        ttk.Button(bar, text="Apply to the model", style="Accent.TButton", command=self.apply).pack(side="right")
        ttk.Label(left, textvariable=self.status, style="Muted.TLabel", wraplength=290).pack(side="bottom", fill="x", pady=4)
        self.bind("<Control-z>", lambda e: self.undo())
        self.bind("<Control-y>", lambda e: self.redo())

    def head(self, text):
        ttk.Label(self.panel, text=text, style="Head.TLabel").pack(anchor="w", pady=(10, 2))

    def note(self, text):
        ttk.Label(self.panel, text=text, style="Muted.TLabel", wraplength=290).pack(anchor="w", pady=2)

    def slider(self, label, var, lo, hi, fmt="%.0f", command=None):
        f = ttk.Frame(self.panel)
        f.pack(fill="x", pady=1)
        ttk.Label(f, text=label, width=10).pack(side="left")
        lab = ttk.Label(f, text=fmt % var.get(), width=6, style="Muted.TLabel")

        def moved(v):
            lab.config(text=fmt % float(v))
            if command:
                command()

        ttk.Scale(f, from_=lo, to=hi, variable=var, command=moved).pack(side="left", fill="x", expand=True)
        lab.pack(side="left")
        return f

    # subclasses: state(), restore(state), apply()
    def state(self):
        return None

    def restore(self, s):
        pass

    def undo(self):
        s = self.hist.back(self.state())
        if s is not None:
            self.restore(s)

    def redo(self):
        s = self.hist.forward(self.state())
        if s is not None:
            self.restore(s)

    def apply(self):
        pass


# ======================================================================================================================================
class PaintEditor(EditorBase):
    """data: picture (h, w, 3) uint8 as it is now, baked (h, w, 3) the picture as the tool baked it (the eraser's), pos (n, 3), uv (n, 2),
    faces (t, 3) of the mesh the picture is on."""
    TITLE = "Paint"
    TOOLS = ("Brush", "Eraser", "Pick colour", "Fill", "Heal", "Clone", "Blur")

    def __init__(self, host, data):
        super().__init__(host, data)
        self.img = np.asarray(data["picture"], dtype=np.float64).copy()
        self.ref = np.asarray(data.get("baked", data["picture"]), dtype=np.float64)
        self.H, self.W = self.img.shape[:2]
        self.pos, self.uv, self.faces = data["pos"], data["uv"], data["faces"]
        from core import bake as BK
        self.owner = BK.texel_faces(self.uv, self.faces, self.W) if self.H == self.W else np.zeros((self.H, self.W), dtype=np.int64)
        self.v_tool = tk.StringVar(value="Brush")
        self.v_size = tk.DoubleVar(value=6)
        self.v_hard = tk.DoubleVar(value=0.6)
        self.v_alpha = tk.DoubleVar(value=1.0)
        self.v_tol = tk.DoubleVar(value=40)
        self.colour = np.array([200.0, 60.0, 40.0])
        self.clone_from = None
        self.clone_off = None
        self.zoom, self.ox, self.oy = 1.0, 0.0, 0.0
        self.last = None
        self.heal_mask = None
        self.snap = None
        self.picker = Picker()
        self._pending = None
        self._build()
        self.after(60, self._fit_canvas)

    # ---- layout --------------------------------------------------------------------------------------------------
    def _build(self):
        self.head("TOOL")
        g = ttk.Frame(self.panel)
        g.pack(fill="x")
        for i, t in enumerate(self.TOOLS):
            ttk.Radiobutton(g, text=t, value=t, variable=self.v_tool).grid(row=i // 2, column=i % 2, sticky="w", padx=2, pady=1)
        self.head("COLOUR")
        f = ttk.Frame(self.panel)
        f.pack(fill="x")
        self.swatch = tk.Label(f, width=6, bg="#%02x%02x%02x" % tuple(int(c) for c in self.colour), relief="flat")
        self.swatch.pack(side="left", padx=(0, 6))
        ttk.Button(f, text="Choose...", command=self.choose_colour).pack(side="left")
        self.head("BRUSH")
        self.slider("Size", self.v_size, 1, 64)
        self.slider("Hardness", self.v_hard, 0, 1, "%.2f")
        self.slider("Strength", self.v_alpha, 0.05, 1, "%.2f")
        self.slider("Fill range", self.v_tol, 4, 160)
        self.head("PICTURE")
        f = ttk.Frame(self.panel)
        f.pack(fill="x")
        ttk.Button(f, text="Import...", command=self.import_picture).pack(side="left")
        ttk.Button(f, text="Export...", command=self.export_picture).pack(side="left", padx=4)
        ttk.Button(f, text="All back to the bake", command=self.reset_all).pack(side="left")
        self.note("Paint on the flat picture (left) or on the model (right). Clone: Ctrl+click sets where to copy from. Heal fills what "
                  "you brush over from the picture around it, the texture repair model. Flat picture: right drag moves it, the wheel "
                  "zooms. Model: right drag turns it, the middle button moves it.")
        pw = ttk.PanedWindow(self.area, orient="horizontal")
        pw.pack(fill="both", expand=True)
        cf = ttk.Frame(pw)
        self.canvas = tk.Canvas(cf, bg=theme.SURFACE, highlightthickness=0, cursor="crosshair")
        self.canvas.pack(fill="both", expand=True)
        pw.add(cf, weight=1)
        vf = ttk.Frame(pw)
        self.viewer = Viewer(vf)
        self.viewer.pack(fill="both", expand=True)
        pw.add(vf, weight=1)
        self.layer = flat_layer(self.pos, self.faces, uv=self.uv)
        self.viewer.set_scenes([Scene([self.layer], [self.img_u8()], "tex", False, bounds=self.pos, label="PAINT ON THE MODEL")], frame=True)
        self.viewer.set_tool(self)
        c = self.canvas
        c.bind("<ButtonPress-1>", lambda e: self.c_press(e))
        c.bind("<B1-Motion>", lambda e: self.c_drag(e))
        c.bind("<ButtonRelease-1>", lambda e: self.c_release(e))
        c.bind("<ButtonPress-3>", lambda e: setattr(self, "_pan", (e.x, e.y)))
        c.bind("<B3-Motion>", self.c_pan)
        c.bind("<MouseWheel>", self.c_wheel)
        c.bind("<Configure>", lambda e: self.show())

    def _fit_canvas(self):
        cw, ch = max(50, self.canvas.winfo_width()), max(50, self.canvas.winfo_height())
        self.zoom = max(0.25, min(cw / self.W, ch / self.H))
        self.ox, self.oy = (cw - self.W * self.zoom) / 2, (ch - self.H * self.zoom) / 2
        self.show()

    def img_u8(self):
        return np.clip(np.round(self.img), 0, 255).astype(np.uint8)

    # ---- drawing ------------------------------------------------------------------------------------------------
    def show(self, model=True):
        """Redraws soon (several strokes in one go are drawn once)."""
        if self._pending is None:
            self._pending = self.after(25, lambda: self._show(model))

    def _show(self, model=True):
        self._pending = None
        u8 = self.img_u8()
        im = Image.fromarray(u8)
        w, h = max(1, int(self.W * self.zoom)), max(1, int(self.H * self.zoom))
        im = im.resize((w, h), Image.NEAREST if self.zoom >= 1 else Image.BILINEAR)
        self._photo = ImageTk.PhotoImage(im)
        c = self.canvas
        c.delete("all")
        c.create_image(self.ox, self.oy, image=self._photo, anchor="nw")
        if model and self.viewer.scenes:
            self.viewer.scenes[0].textures = [u8]
            self.viewer.redraw()

    # ---- the flat picture ---------------------------------------------------------------------------------------
    def to_texel(self, e):
        return (e.x - self.ox) / self.zoom, (e.y - self.oy) / self.zoom

    def c_pan(self, e):
        x0, y0 = getattr(self, "_pan", (e.x, e.y))
        self.ox += e.x - x0
        self.oy += e.y - y0
        self._pan = (e.x, e.y)
        self.show(model=False)

    def c_wheel(self, e):
        k = 1.25 if e.delta > 0 else 0.8
        tx, ty = self.to_texel(e)
        self.zoom = max(0.25, min(16.0, self.zoom * k))
        self.ox, self.oy = e.x - tx * self.zoom, e.y - ty * self.zoom
        self.show(model=False)

    def c_press(self, e):
        self.begin(*self.to_texel(e), e)

    def c_drag(self, e):
        self.stroke_to(*self.to_texel(e))

    def c_release(self, e):
        self.end()

    # ---- the model (the viewer calls these) -----------------------------------------------------------------------
    def texel_at(self, pane, x, y):
        hit = self.picker.at(self.viewer, pane, self.layer, 0, x, y)
        if hit is None:
            return None
        t, b = hit
        uv = b @ self.uv[self.faces[t]]
        return uv[0] * self.W, uv[1] * self.H

    def press(self, pane, x, y, e):
        p = self.texel_at(pane, x, y)
        if p is not None:
            self.begin(p[0], p[1], e)

    def drag(self, pane, x, y, e):
        p = self.texel_at(pane, x, y)
        if p is None:
            return
        if self.last is not None and math.hypot(p[0] - self.last[0], p[1] - self.last[1]) > 4 * self.v_size.get():
            self.last = None                      # jumped to another piece of the layout: no line across the gap
        self.stroke_to(*p)

    def release(self, pane, x, y, e):
        self.end()

    # ---- strokes ------------------------------------------------------------------------------------------------
    def begin(self, tx, ty, e):
        tool = self.v_tool.get()
        if not (0 <= tx < self.W and 0 <= ty < self.H):
            return
        if tool == "Pick colour":
            self.colour = self.img[int(ty), int(tx)].copy()
            self.swatch.configure(bg="#%02x%02x%02x" % tuple(int(c) for c in self.colour))
            return
        if tool == "Clone" and (e.state & 0x0004):
            self.clone_from = (tx, ty)
            self.clone_off = None
            self.status.set("Clone: copying from %d, %d. Now paint where it goes." % (tx, ty))
            return
        self.hist.push(self.state())
        if tool == "Fill":
            self.fill(int(tx), int(ty))
            self.show()
            return
        if tool == "Clone":
            if self.clone_from is None:
                self.status.set("Clone: Ctrl+click first, where to copy from.")
                return
            if self.clone_off is None:
                self.clone_off = (self.clone_from[0] - tx, self.clone_from[1] - ty)
        self.snap = self.img.copy()
        self.heal_mask = np.zeros((self.H, self.W), dtype=bool) if tool == "Heal" else None
        self.last = None
        self.stroke_to(tx, ty)

    def stroke_to(self, tx, ty):
        if self.snap is None:
            return
        r = max(0.5, float(self.v_size.get()))
        if self.last is None:
            pts = [(tx, ty)]
        else:
            lx, ly = self.last
            n = max(1, int(math.hypot(tx - lx, ty - ly) / max(0.5, r / 3)))
            pts = [(lx + (tx - lx) * k / n, ly + (ty - ly) * k / n) for k in range(1, n + 1)]
        for px, py in pts:
            self.dab(px, py)
        self.last = (tx, ty)
        self.show()

    def end(self):
        if self.snap is None:
            return
        if self.heal_mask is not None and self.heal_mask.any():
            hole = self.heal_mask
            near = hole.copy()
            for _ in range(int(max(8, 3 * self.v_size.get()))):
                g = np.pad(near, 1)
                near = near | g[:-2, 1:-1] | g[2:, 1:-1] | g[1:-1, :-2] | g[1:-1, 2:]
            src = near & ~hole & (self.owner >= 0)
            self.img = IP.fill(self.img_u8(), hole, src).astype(np.float64)
            self.status.set("Healed %d texels from the picture around them." % int(hole.sum()))
        self.snap = None
        self.heal_mask = None
        self.last = None
        self.show()

    def dab(self, cx, cy):
        r = max(0.5, float(self.v_size.get()))
        x0, x1 = max(0, int(cx - r - 1)), min(self.W, int(cx + r + 2))
        y0, y1 = max(0, int(cy - r - 1)), min(self.H, int(cy + r + 2))
        if x1 <= x0 or y1 <= y0:
            return
        yy, xx = np.mgrid[y0:y1, x0:x1]
        d = np.hypot(xx + 0.5 - cx, yy + 0.5 - cy) / r
        hard = float(self.v_hard.get())
        w = np.clip((1.0 - d) / max(1e-3, 1.0 - hard), 0.0, 1.0) * float(self.v_alpha.get())
        w = w[..., None]
        tool = self.v_tool.get()
        cur = self.img[y0:y1, x0:x1]
        if tool == "Brush":
            new = self.colour[None, None, :]
        elif tool == "Eraser":
            new = self.ref[y0:y1, x0:x1]
        elif tool == "Blur":
            a0, a1, b0, b1 = max(0, y0 - 1), min(self.H, y1 + 1), max(0, x0 - 1), min(self.W, x1 + 1)
            new = soften(self.img[a0:a1, b0:b1])[y0 - a0:y0 - a0 + (y1 - y0), x0 - b0:x0 - b0 + (x1 - x0)]
        elif tool == "Clone":
            ox, oy = self.clone_off
            sy = np.clip((yy + oy).astype(np.int64), 0, self.H - 1)
            sx = np.clip((xx + ox).astype(np.int64), 0, self.W - 1)
            new = self.snap[sy, sx]
        elif tool == "Heal":
            self.heal_mask[y0:y1, x0:x1] |= w[..., 0] > 0.05
            self.img[y0:y1, x0:x1] = cur * (1 - 0.35 * w) + np.array([255.0, 0.0, 255.0]) * 0.35 * w
            return
        else:
            return
        self.img[y0:y1, x0:x1] = cur * (1 - w) + new * w

    def fill(self, x, y):
        seed = self.img[y, x].copy()
        tol = float(self.v_tol.get())
        close = np.sqrt(((self.img - seed) ** 2).sum(axis=2)) <= tol
        if self.owner.max() >= 0:
            close &= self.owner >= 0
        region = np.zeros_like(close)
        region[y, x] = True
        for _ in range(4 * max(self.W, self.H)):
            g = np.pad(region, 1)
            grown = (region | g[:-2, 1:-1] | g[2:, 1:-1] | g[1:-1, :-2] | g[1:-1, 2:]) & close
            if (grown == region).all():
                break
            region = grown
        a = float(self.v_alpha.get())
        self.img[region] = self.img[region] * (1 - a) + self.colour * a
        self.status.set("Filled %d texels." % int(region.sum()))

    def choose_colour(self):
        c = colorchooser.askcolor(color="#%02x%02x%02x" % tuple(int(v) for v in self.colour), parent=self)
        if c and c[0]:
            self.colour = np.array([float(v) for v in c[0]])
            self.swatch.configure(bg=c[1])

    def import_picture(self):
        p = filedialog.askopenfilename(parent=self, title="Picture to paint from",
                                       filetypes=[("Pictures", "*.png *.bmp *.tga *.jpg *.jpeg"), ("All files", "*.*")])
        if not p:
            return
        im = Image.open(p).convert("RGB").resize((self.W, self.H), Image.LANCZOS)
        self.hist.push(self.state())
        self.img = np.asarray(im, dtype=np.float64).copy()
        self.show()

    def export_picture(self):
        p = filedialog.asksaveasfilename(parent=self, title="Save the picture", defaultextension=".png",
                                         filetypes=[("PNG", "*.png"), ("Bitmap", "*.bmp")])
        if p:
            Image.fromarray(self.img_u8()).save(p)
            self.status.set("Saved %s" % p)

    def reset_all(self):
        self.hist.push(self.state())
        self.img = self.ref.copy()
        self.show()

    def state(self):
        return self.img.copy()

    def restore(self, s):
        self.img = s.copy()
        self.show()

    def apply(self):
        self.host.edit_apply("paint", {"picture": self.img_u8()})
        self.status.set("Applied. The model is written again with this picture (256 colours).")


# ======================================================================================================================================
class MeshEditor(EditorBase):
    """data: pos (n, 3) the fitted mesh as it is now, base (n, 3) as the fit made it, faces (t, 3), uv (n, 2), tex (h, w, 3),
    keep (t,) bool or None."""
    TITLE = "Mesh"
    TOOLS = ("Select", "Move selection", "Grab", "Smooth", "Push / pull")

    def __init__(self, host, data):
        super().__init__(host, data)
        self.P = np.asarray(data["pos"], dtype=np.float64).copy()
        self.base = np.asarray(data["base"], dtype=np.float64)
        self.F = np.asarray(data["faces"], dtype=np.int64)
        self.U = data["uv"]
        self.tex = data["tex"]
        keep = data.get("keep")
        self.keep = np.ones(len(self.F), dtype=bool) if keep is None or len(keep) != len(self.F) else np.asarray(keep, dtype=bool).copy()
        # the same point twice (two picture corners) moves as one
        _, first, self.grp = np.unique(np.round(self.base / 1e-4).astype(np.int64), axis=0, return_index=True, return_inverse=True)
        self.grp = self.grp.reshape(-1)
        self.G = len(first)
        self.first = first
        self.sel = np.zeros(self.G, dtype=bool)
        gf = self.grp[self.F]
        e = np.concatenate([gf[:, [0, 1]], gf[:, [1, 2]], gf[:, [2, 0]]])
        e = np.unique(np.sort(e, axis=1), axis=0)
        self.edges = e[e[:, 0] != e[:, 1]]
        gp = self.gpos()
        mir = gp * np.array([-1.0, 1.0, 1.0])
        self.mirror = np.full(self.G, -1, dtype=np.int64)
        for a in range(0, self.G, 1024):
            d = ((mir[a:a + 1024, None, :] - gp[None, :, :]) ** 2).sum(axis=2)
            j = np.argmin(d, axis=1)
            ok = d[np.arange(len(j)), j] < 0.3 ** 2
            self.mirror[a:a + 1024][ok] = j[ok]
        self.v_tool = tk.StringVar(value="Select")
        self.v_size = tk.DoubleVar(value=30)
        self.v_strength = tk.DoubleVar(value=0.5)
        self.v_mirror = tk.BooleanVar(value=True)
        self.v_through = tk.BooleanVar(value=False)
        self.v_scale = tk.DoubleVar(value=1.0)
        self.picker = Picker()
        self.version = 0
        self.drag0 = None
        self._build()

    def gpos(self):
        return self.P[self.first]

    def set_gpos(self, gp):
        self.P = gp[self.grp]

    def _build(self):
        self.head("TOOL")
        g = ttk.Frame(self.panel)
        g.pack(fill="x")
        for i, t in enumerate(self.TOOLS):
            ttk.Radiobutton(g, text=t, value=t, variable=self.v_tool).grid(row=i // 2, column=i % 2, sticky="w", padx=2, pady=1)
        self.slider("Brush", self.v_size, 4, 160, "%.0f px")
        self.slider("Strength", self.v_strength, 0.05, 1, "%.2f")
        ttk.Checkbutton(self.panel, text="Mirrored across the middle (left = right)", variable=self.v_mirror).pack(anchor="w")
        ttk.Checkbutton(self.panel, text="Select through (the back too)", variable=self.v_through).pack(anchor="w")
        self.head("SELECTION")
        f = ttk.Frame(self.panel)
        f.pack(fill="x")
        for text, fn in (("All", lambda: self.select("all")), ("None", lambda: self.select("none")),
                         ("Invert", lambda: self.select("invert")), ("Grow", lambda: self.select("grow"))):
            ttk.Button(f, text=text, width=6, command=fn).pack(side="left", padx=1)
        self.slider("Scale", self.v_scale, 0.5, 1.5, "%.2f")
        f = ttk.Frame(self.panel)
        f.pack(fill="x", pady=2)
        ttk.Button(f, text="Scale it", command=self.scale_sel).pack(side="left")
        ttk.Button(f, text="Smooth it", command=lambda: self.smooth_sel(3)).pack(side="left", padx=4)
        f = ttk.Frame(self.panel)
        f.pack(fill="x", pady=2)
        ttk.Button(f, text="Delete its faces", command=self.delete_faces).pack(side="left")
        ttk.Button(f, text="Bring back all faces", command=self.restore_faces).pack(side="left", padx=4)
        ttk.Button(self.panel, text="Back to the fitted shape", command=self.reset_all).pack(anchor="w", pady=4)
        self.note("Select paints a selection (Ctrl takes away). Move selection drags it across the screen. Grab drags what is under the "
                  "brush, softly. Smooth evens out bumps under the brush. Push / pull moves the surface out (Shift: in).")
        self.viewer = Viewer(self.area)
        self.viewer.pack(fill="both", expand=True)
        self.viewer.set_tool(self)
        self.refresh(frame=True)

    def layer(self):
        return flat_layer(self.P, self.F[self.keep], uv=self.U)

    def refresh(self, frame=False):
        ly = self.layer()
        self._ly = ly
        sc = Scene([ly], [self.tex], "tex", True, bounds=self.P, label="MESH",
                   sublabel="%d points, %d selected, %d faces deleted" % (self.G, int(self.sel.sum()), int((~self.keep).sum())))
        idx = np.nonzero(self.sel)[0]
        if len(idx):
            if len(idx) > 1500:
                idx = idx[np.linspace(0, len(idx) - 1, 1500).astype(np.int64)]
            sc.points = list(self.gpos()[idx])
        self.viewer.set_scenes([sc], frame=frame)

    # ---- brush helpers ---------------------------------------------------------------------------------------------
    def screen(self, pane):
        cam = self.viewer.cams[pane]
        w, h = self.viewer.pane_size()
        sx, sy, z = cam.project(self.gpos(), w, h)
        return sx, sy, z, cam, w, h

    def under(self, pane, x, y, falloff=True):
        """(groups, weights) under the brush at (x, y)."""
        sx, sy, z, cam, w, h = self.screen(pane)
        r = float(self.v_size.get())
        d = np.hypot(sx - x, sy - y)
        inside = (d < r) & (z > 0.1)
        if not self.v_through.get():
            _, _, zb = self.picker.buffers(self.viewer, pane, self._ly, self.version)
            xi, yi = np.clip(sx.astype(np.int64), 0, w - 1), np.clip(sy.astype(np.int64), 0, h - 1)
            inside &= z <= zb[yi, xi] + np.maximum(0.6, 0.01 * z)
        g = np.nonzero(inside)[0]
        wt = (1.0 - d[g] / r) if falloff else np.ones(len(g))
        return g, 0.5 - 0.5 * np.cos(math.pi * np.clip(wt, 0, 1))

    def with_mirror(self, g, delta):
        """Adds the mirrored change for the mirrored points, when the mirror is on."""
        if not self.v_mirror.get() or not len(g):
            return g, delta
        m = self.mirror[g]
        ok = m >= 0
        md = delta[ok] * np.array([-1.0, 1.0, 1.0])
        return np.concatenate([g, m[ok]]), np.concatenate([delta, md])

    def plane_delta(self, pane, dx, dy, depth):
        cam = self.viewer.cams[pane]
        _, f, r, u = cam.basis()
        h = self.viewer.pane_size()[1]
        k = depth * math.tan(math.radians(cam.fov) * 0.5) * 2.0 / max(1, h) if cam.fov > 0 else 1.0 / cam.ortho_scale
        return (r * dx - u * dy) * k

    def normals(self):
        gp = self.gpos()
        gf = self.grp[self.F[self.keep]]
        n = np.cross(gp[gf[:, 1]] - gp[gf[:, 0]], gp[gf[:, 2]] - gp[gf[:, 0]])
        vn = np.zeros_like(gp)
        for k in range(3):
            np.add.at(vn, gf[:, k], n)
        return vn / np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-12)

    def laplace(self, gp):
        acc = np.zeros_like(gp)
        cnt = np.zeros(len(gp))
        a, b = self.edges[:, 0], self.edges[:, 1]
        np.add.at(acc, a, gp[b])
        np.add.at(acc, b, gp[a])
        np.add.at(cnt, a, 1.0)
        np.add.at(cnt, b, 1.0)
        return np.where(cnt[:, None] > 0, acc / np.maximum(cnt, 1.0)[:, None], gp)

    # ---- the viewer calls these ------------------------------------------------------------------------------------
    def press(self, pane, x, y, e):
        self.hist.push(self.state())
        tool = self.v_tool.get()
        self.drag0 = (pane, x, y, e.state)
        if tool == "Move selection":
            self.grab = (np.nonzero(self.sel)[0], np.ones(int(self.sel.sum())))
        elif tool == "Grab":
            self.grab = self.under(pane, x, y)
        else:
            self.grab = None
        if self.grab is not None and len(self.grab[0]):
            _, _, z, *_ = self.screen(pane)
            self.grab_depth = float(np.median(z[self.grab[0]]))
            self.grab_start = self.gpos().copy()
        self.drag(pane, x, y, e)

    def drag(self, pane, x, y, e):
        if self.drag0 is None:
            return
        tool = self.v_tool.get()
        p0, x0, y0, st0 = self.drag0
        if tool == "Select":
            g, _ = self.under(pane, x, y, falloff=False)
            self.sel[g] = not bool(e.state & 0x0004)
            if self.v_mirror.get():
                m = self.mirror[g]
                self.sel[m[m >= 0]] = not bool(e.state & 0x0004)
        elif tool in ("Move selection", "Grab"):
            g, wt = self.grab
            if not len(g):
                return
            d = self.plane_delta(pane, x - x0, y - y0, self.grab_depth)
            gp = self.grab_start.copy()
            gg, dd = self.with_mirror(g, wt[:, None] * d[None, :])
            np.add.at(gp, gg, dd)
            self.set_gpos(gp)
        elif tool == "Smooth":
            g, wt = self.under(pane, x, y)
            if len(g):
                gp = self.gpos()
                lap = self.laplace(gp)
                s = float(self.v_strength.get()) * 0.5
                delta = (lap[g] - gp[g]) * (s * wt)[:, None]
                gg, dd = self.with_mirror(g, delta)
                np.add.at(gp, gg, dd)
                self.set_gpos(gp)
        elif tool == "Push / pull":
            g, wt = self.under(pane, x, y)
            if len(g):
                gp = self.gpos()
                sign = -1.0 if (e.state & 0x0001) else 1.0
                delta = self.normals()[g] * (sign * 0.15 * float(self.v_strength.get()) * wt)[:, None]
                gg, dd = self.with_mirror(g, delta)
                np.add.at(gp, gg, dd)
                self.set_gpos(gp)
        self.refresh()

    def release(self, pane, x, y, e):
        self.drag0 = None
        self.version += 1
        self.refresh()

    # ---- buttons -----------------------------------------------------------------------------------------------------
    def select(self, how):
        self.hist.push(self.state())
        if how == "all":
            self.sel[:] = True
        elif how == "none":
            self.sel[:] = False
        elif how == "invert":
            self.sel = ~self.sel
        elif how == "grow":
            s = self.sel.copy()
            a, b = self.edges[:, 0], self.edges[:, 1]
            s[b[self.sel[a]]] = True
            s[a[self.sel[b]]] = True
            self.sel = s
        self.refresh()

    def scale_sel(self):
        g = np.nonzero(self.sel)[0]
        if not len(g):
            return
        self.hist.push(self.state())
        gp = self.gpos()
        c = gp[g].mean(axis=0)
        gp[g] = c + (gp[g] - c) * float(self.v_scale.get())
        self.set_gpos(gp)
        self.version += 1
        self.refresh()

    def smooth_sel(self, n):
        g = np.nonzero(self.sel)[0]
        if not len(g):
            return
        self.hist.push(self.state())
        gp = self.gpos()
        for _ in range(n):
            lap = self.laplace(gp)
            gp[g] = gp[g] * 0.5 + lap[g] * 0.5
        self.set_gpos(gp)
        self.version += 1
        self.refresh()

    def delete_faces(self):
        gf = self.grp[self.F]
        hit = self.sel[gf].all(axis=1) & self.keep
        if not hit.any():
            self.status.set("No face has all three corners selected.")
            return
        if hit.sum() > 0.5 * self.keep.sum():
            if not messagebox.askyesno("Delete faces", "That deletes %d faces, more than half the model. Go ahead?" % int(hit.sum()), parent=self):
                return
        self.hist.push(self.state())
        self.keep &= ~hit
        self.version += 1
        self.status.set("%d faces deleted. A hole shows in the game: delete only what is hidden or broken." % int(hit.sum()))
        self.refresh()

    def restore_faces(self):
        self.hist.push(self.state())
        self.keep[:] = True
        self.version += 1
        self.refresh()

    def reset_all(self):
        self.hist.push(self.state())
        self.P = self.base.copy()
        self.keep[:] = True
        self.version += 1
        self.refresh()

    def state(self):
        return (self.P.copy(), self.keep.copy(), self.sel.copy())

    def restore(self, s):
        self.P, self.keep, self.sel = s[0].copy(), s[1].copy(), s[2].copy()
        self.version += 1
        self.refresh()

    def apply(self):
        self.host.edit_apply("mesh", {"pos": self.P.copy(), "keep": self.keep.copy()})
        self.status.set("Applied. The model is skinned and written again with this shape.")


# ======================================================================================================================================
class BoneEditor(EditorBase):
    """data: donor (Mdl, the skeleton as the model has it now, joints moved), moves {bone: (x, y, z)} as applied so far, pos (n, 3) /
    faces (t, 3) / bone (n,) the skinned mesh, override [(x, y, z, bone)] as applied so far."""
    TITLE = "Bones"
    TOOLS = ("Pick bone", "Move joint", "Paint bone")

    def __init__(self, host, data):
        super().__init__(host, data)
        self.donor0 = data["donor"]
        self.applied = {int(k): np.asarray(v, dtype=np.float64) for k, v in data.get("moves", {}).items()}
        self.moves = {k: v.copy() for k, v in self.applied.items()}
        self.pos = np.asarray(data["pos"], dtype=np.float64)
        self.faces = np.asarray(data["faces"], dtype=np.int64)
        self.bone0 = np.asarray(data["bone"], dtype=np.int64)
        self.bone = self.bone0.copy()
        for x, y, z, b in data.get("override", []):
            d = ((self.pos - np.array([x, y, z])) ** 2).sum(axis=1)
            j = int(np.argmin(d))
            if d[j] < 1e-4:
                self.bone[j] = int(b)
        self.names = [b.name for b in self.donor0.bones]
        self.cur = int(np.bincount(self.bone).argmax()) if len(self.bone) else 0
        self.v_tool = tk.StringVar(value="Pick bone")
        self.v_size = tk.DoubleVar(value=18)
        self.v_through = tk.BooleanVar(value=False)
        self.v_x, self.v_y, self.v_z = tk.DoubleVar(value=0.0), tk.DoubleVar(value=0.0), tk.DoubleVar(value=0.0)
        self.picker = Picker()
        self.version = 0
        self.drag0 = None
        self._build()
        self.pick(self.cur)

    def preview_donor(self):
        pend = {}
        for b in set(self.moves) | set(self.applied):
            d = self.moves.get(b, np.zeros(3)) - self.applied.get(b, np.zeros(3))
            if np.any(np.abs(d) > 1e-9):
                pend[b] = d
        return E.move_bones(self.donor0, pend) if pend else self.donor0

    def _build(self):
        self.head("TOOL")
        for t in self.TOOLS:
            ttk.Radiobutton(self.panel, text=t, value=t, variable=self.v_tool).pack(anchor="w")
        self.slider("Brush", self.v_size, 4, 120, "%.0f px")
        ttk.Checkbutton(self.panel, text="Paint through (the back too)", variable=self.v_through).pack(anchor="w")
        self.head("BONE")
        tf = ttk.Frame(self.panel)
        tf.pack(fill="both", expand=False)
        self.tree = ttk.Treeview(tf, show="tree", height=12, selectmode="browse")
        self.tree.pack(side="left", fill="both", expand=True)
        sb = ttk.Scrollbar(tf, orient="vertical", command=self.tree.yview)
        sb.pack(side="left", fill="y")
        self.tree.configure(yscrollcommand=sb.set)
        for i, b in enumerate(self.donor0.bones):
            self.tree.insert(str(b.parent) if b.parent >= 0 else "", "end", iid=str(i), text=b.name, open=True)
        self.tree.bind("<<TreeviewSelect>>", lambda e: self.pick(int(self.tree.selection()[0])) if self.tree.selection() else None)
        self.head("JOINT  (moved in its parent's space, units)")
        for lab, var in (("x", self.v_x), ("y", self.v_y), ("z", self.v_z)):
            f = ttk.Frame(self.panel)
            f.pack(fill="x")
            ttk.Label(f, text=lab, width=3).pack(side="left")
            sp = ttk.Spinbox(f, from_=-30, to=30, increment=0.1, textvariable=var, width=8, command=self.typed)
            sp.pack(side="left")
            sp.bind("<Return>", lambda e: self.typed())
        ttk.Button(self.panel, text="This joint back where the fit put it", command=self.reset_joint).pack(anchor="w", pady=4)
        self.note("Pick bone: click the mesh. Move joint: drag the picked bone's joint across the screen; the mesh stays where it is, the "
                  "bone turns about the new point. Paint bone: the mesh under the brush follows the picked bone (GoldSrc: one bone a point).")
        self.viewer = Viewer(self.area)
        self.viewer.pack(fill="both", expand=True)
        self.viewer.set_tool(self)
        self.refresh(frame=True)

    def refresh(self, frame=False):
        d = self.preview_donor()
        rest = d.rest_world()
        bf = self.bone[self.faces]
        maj = np.where(bf[:, 0] == bf[:, 1], bf[:, 0], np.where(bf[:, 1] == bf[:, 2], bf[:, 1], bf[:, 0]))
        col = R.BONE_PALETTE[maj % len(R.BONE_PALETTE)].astype(np.float64)
        dim = maj != self.cur
        col[dim] = col[dim] * 0.35 + 20
        ly = flat_layer(self.pos, self.faces, vcol=np.repeat(col[:, None, :], 3, axis=1))
        self._ly = ly
        sc = Scene([ly], [], "flat", False, bounds=self.pos, label="BONES",
                   sublabel="%s   joint moved by (%.1f, %.1f, %.1f)" % ((self.names[self.cur],) + tuple(self.moves.get(self.cur, np.zeros(3)))))
        lines = []
        for i, b in enumerate(d.bones):
            if b.parent >= 0:
                lines.append((rest[b.parent][:, 3], rest[i][:, 3]))
        sc.lines = lines
        sc.points = [rest[self.cur][:, 3]]
        sc.point_labels = [self.names[self.cur]]
        self.viewer.set_scenes([sc], frame=frame)

    def pick(self, b):
        self.cur = int(b)
        v = self.moves.get(self.cur, np.zeros(3))
        self.v_x.set(round(float(v[0]), 3))
        self.v_y.set(round(float(v[1]), 3))
        self.v_z.set(round(float(v[2]), 3))
        if self.tree.selection() != (str(self.cur),):
            self.tree.selection_set(str(self.cur))
            self.tree.see(str(self.cur))
        self.refresh()

    def typed(self):
        try:
            v = np.array([float(self.v_x.get()), float(self.v_y.get()), float(self.v_z.get())])
        except (tk.TclError, ValueError):
            return
        self.hist.push(self.state())
        self.moves[self.cur] = v
        self.refresh()

    def reset_joint(self):
        self.hist.push(self.state())
        self.moves.pop(self.cur, None)
        self.pick(self.cur)

    def under(self, pane, x, y):
        cam = self.viewer.cams[pane]
        w, h = self.viewer.pane_size()
        sx, sy, z = cam.project(self.pos, w, h)
        inside = (np.hypot(sx - x, sy - y) < float(self.v_size.get())) & (z > 0.1)
        if not self.v_through.get():
            _, _, zb = self.picker.buffers(self.viewer, pane, self._ly, self.version)
            xi, yi = np.clip(sx.astype(np.int64), 0, w - 1), np.clip(sy.astype(np.int64), 0, h - 1)
            inside &= z <= zb[yi, xi] + np.maximum(0.6, 0.01 * z)
        return np.nonzero(inside)[0]

    def press(self, pane, x, y, e):
        tool = self.v_tool.get()
        if tool == "Pick bone":
            hit = self.picker.at(self.viewer, pane, self._ly, self.version, x, y)
            if hit is not None:
                t, b = hit
                corner = self.faces[t][int(np.argmax(b))]
                self.pick(int(self.bone[corner]))
            return
        self.hist.push(self.state())
        self.drag0 = (pane, x, y)
        if tool == "Move joint":
            self.start = self.moves.get(self.cur, np.zeros(3)).copy()
            d = self.preview_donor()
            rest = d.rest_world()
            cam = self.viewer.cams[pane]
            _, _, z = cam.project(rest[self.cur][:, 3][None], *self.viewer.pane_size())
            self.depth = float(z[0])
            par = d.bones[self.cur].parent
            self.prot = rest[par][:, :3] if par >= 0 else np.eye(3)
        self.drag(pane, x, y, e)

    def drag(self, pane, x, y, e):
        if self.drag0 is None:
            return
        tool = self.v_tool.get()
        if tool == "Paint bone":
            g = self.under(pane, x, y)
            self.bone[g] = self.cur
            self.refresh()
        elif tool == "Move joint":
            p0, x0, y0 = self.drag0
            cam = self.viewer.cams[pane]
            _, f, r, u = cam.basis()
            h = self.viewer.pane_size()[1]
            k = self.depth * math.tan(math.radians(cam.fov) * 0.5) * 2.0 / max(1, h)
            dw = (r * (x - x0) - u * (y - y0)) * k
            self.moves[self.cur] = self.start + self.prot.T @ dw
            v = self.moves[self.cur]
            self.v_x.set(round(float(v[0]), 3))
            self.v_y.set(round(float(v[1]), 3))
            self.v_z.set(round(float(v[2]), 3))
            self.refresh()

    def release(self, pane, x, y, e):
        self.drag0 = None
        self.version += 1

    def state(self):
        return ({k: v.copy() for k, v in self.moves.items()}, self.bone.copy())

    def restore(self, s):
        self.moves = {k: v.copy() for k, v in s[0].items()}
        self.bone = s[1].copy()
        self.pick(self.cur)

    def apply(self):
        ch = np.nonzero(self.bone != self.bone0)[0]
        override = [(float(self.pos[i, 0]), float(self.pos[i, 1]), float(self.pos[i, 2]), int(self.bone[i])) for i in ch]
        moves = {int(k): tuple(float(x) for x in v) for k, v in self.moves.items() if np.any(np.abs(v) > 1e-9)}
        self.host.edit_apply("bones", {"moves": moves, "override": override})
        self.status.set("Applied: %d joints moved, %d points painted to another bone. The model is fitted and written again." % (len(moves), len(override)))


# ======================================================================================================================================
class AnimEditor(EditorBase):
    """data: model (Mdl, the made model: its mesh), donor (Mdl, the skeleton and animations before any animation edit), edits [...]
    as applied so far."""
    TITLE = "Animation"

    def __init__(self, host, data):
        super().__init__(host, data)
        self.model = data["model"]
        self.geom = self.model.geometry()
        self.tex = [t.rgb() for t in self.model.textures]
        self.donor = data["donor"]
        self.edits = [dict(e) for e in data.get("edits", [])]
        self.names = [b.name for b in self.donor.bones]
        self.seqs = [i for i, s in enumerate(self.donor.sequences) if s["seqgroup"] == 0]
        self.v_seq = tk.StringVar()
        self.v_frame = tk.DoubleVar(value=0.0)
        self.v_spread = tk.IntVar(value=4)
        self.v_whole = tk.BooleanVar(value=False)
        self.rot = [tk.DoubleVar(value=0.0) for _ in range(3)]
        self.mov = [tk.DoubleVar(value=0.0) for _ in range(3)]
        self.cur = 0
        self.playing = False
        self._cache = {}
        self._build()
        self.after(40, self._tick)

    def _build(self):
        self.head("SEQUENCE")
        labels = ["%d  %s  (%d frames)" % (i, self.donor.sequences[i]["label"], self.donor.sequences[i]["numframes"]) for i in self.seqs]
        cb = ttk.Combobox(self.panel, textvariable=self.v_seq, values=labels, state="readonly")
        cb.pack(fill="x")
        cb.bind("<<ComboboxSelected>>", lambda e: self.pick_seq())
        self.v_seq.set(labels[1] if len(labels) > 1 else labels[0])
        f = ttk.Frame(self.panel)
        f.pack(fill="x", pady=2)
        self.btn_play = ttk.Button(f, text="Play", width=6, command=self.toggle)
        self.btn_play.pack(side="left")
        self.frame_scale = ttk.Scale(f, from_=0, to=30, variable=self.v_frame, command=lambda v: self.refresh())
        self.frame_scale.pack(side="left", fill="x", expand=True, padx=4)
        self.lbl_frame = ttk.Label(f, text="0", width=4, style="Muted.TLabel")
        self.lbl_frame.pack(side="left")
        self.head("BONE")
        tf = ttk.Frame(self.panel)
        tf.pack(fill="x")
        self.tree = ttk.Treeview(tf, show="tree", height=7, selectmode="browse")
        self.tree.pack(side="left", fill="x", expand=True)
        sb = ttk.Scrollbar(tf, orient="vertical", command=self.tree.yview)
        sb.pack(side="left", fill="y")
        self.tree.configure(yscrollcommand=sb.set)
        for i, b in enumerate(self.donor.bones):
            self.tree.insert(str(b.parent) if b.parent >= 0 else "", "end", iid=str(i), text=b.name, open=True)
        self.tree.bind("<<TreeviewSelect>>", lambda e: self.pick_bone())
        self.head("TURN AND MOVE")
        for k, lab in enumerate(("turn x", "turn y", "turn z")):
            self.slider(lab, self.rot[k], -180, 180, "%.0f", self.refresh)
        for k, lab in enumerate(("move x", "move y", "move z")):
            self.slider(lab, self.mov[k], -16, 16, "%.1f", self.refresh)
        f = ttk.Frame(self.panel)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="spread").pack(side="left")
        ttk.Spinbox(f, from_=0, to=120, textvariable=self.v_spread, width=4, command=self.refresh).pack(side="left", padx=4)
        ttk.Label(f, text="frames each side", style="Muted.TLabel").pack(side="left")
        ttk.Checkbutton(self.panel, text="The whole sequence", variable=self.v_whole, command=self.refresh).pack(anchor="w")
        f = ttk.Frame(self.panel)
        f.pack(fill="x", pady=2)
        ttk.Button(f, text="Add edit", command=self.add_edit).pack(side="left")
        ttk.Button(f, text="Delete edit", command=self.delete_edit).pack(side="left", padx=4)
        ttk.Button(f, text="Zero", command=self.zero).pack(side="left")
        self.list = ttk.Treeview(self.panel, columns=("what",), show="", height=5, selectmode="browse")
        self.list.column("what", width=280)
        self.list.pack(fill="x", pady=2)
        self.viewer = Viewer(self.area)
        self.viewer.pack(fill="both", expand=True)
        self.fill_list()
        self.pick_seq()
        self.tree.selection_set(str(self.cur))

    def seq(self):
        try:
            return int(self.v_seq.get().split()[0])
        except (ValueError, IndexError):
            return self.seqs[0]

    def pending(self):
        rot = tuple(float(v.get()) for v in self.rot)
        mov = tuple(float(v.get()) for v in self.mov)
        if not any(abs(x) > 1e-6 for x in rot + mov):
            return None
        return {"seq": self.seq(), "bone": self.cur, "frame": int(round(self.v_frame.get())),
                "spread": -1 if self.v_whole.get() else int(self.v_spread.get()), "rot": rot, "pos": mov}

    def pick_seq(self):
        s = self.donor.sequences[self.seq()]
        self.frame_scale.configure(to=max(1, s["numframes"] - 1))
        self.v_frame.set(0)
        self.refresh(frame=True)

    def pick_bone(self):
        sel = self.tree.selection()
        if sel:
            self.cur = int(sel[0])
            self.refresh()

    def toggle(self):
        self.playing = not self.playing
        self.btn_play.config(text="Pause" if self.playing else "Play")

    def _tick(self):
        if not self.winfo_exists():
            return
        if self.playing:
            s = self.donor.sequences[self.seq()]
            nf = max(1, s["numframes"])
            self.v_frame.set((self.v_frame.get() + s["fps"] * 0.04) % nf)
            self.refresh()
        self.after(40, self._tick)

    def pose(self):
        edits = list(self.edits)
        p = self.pending()
        if p is not None:
            edits.append(p)
        seq = self.seq()
        mine = [e for e in edits if int(e["seq"]) == seq]
        key = (seq, repr(mine))
        if key not in self._cache:
            self._cache = {key: E.edited_raw(self.donor, seq, mine) if mine else None}
        raw = self._cache[key]
        f = float(self.v_frame.get())
        if raw is None:
            return self.donor.pose(seq, f)
        nf = raw.shape[1]
        f0 = int(np.floor(f)) % nf
        f1 = (f0 + 1) % nf
        t = f - np.floor(f)
        from core.mdl_read import euler_to_quat
        pos = raw[0, f0, :, :3] * (1 - t) + raw[0, f1, :, :3] * t
        qa, qb = euler_to_quat(raw[0, f0, :, 3:]), euler_to_quat(raw[0, f1, :, 3:])
        sign = np.where((qa * qb).sum(-1, keepdims=True) < 0, -1.0, 1.0)
        q = qa * (1 - t) + qb * sign * t
        q /= np.linalg.norm(q, axis=-1, keepdims=True)
        return self.donor.compose(pos[None], q[None])[0]

    def refresh(self, frame=False):
        self.lbl_frame.config(text="%d" % int(self.v_frame.get()))
        bw = self.pose()
        ly = R.to_layer(self.model, self.geom, bw)
        wv, _ = self.model.world_vertices(self.geom, bw)
        sc = Scene([ly], self.tex, "tex", False, bounds=wv, label="ANIMATION",
                   sublabel="%s   %d edits" % (self.names[self.cur], len(self.edits)))
        lines = []
        for i, b in enumerate(self.donor.bones):
            if b.parent >= 0:
                lines.append((bw[b.parent][:, 3], bw[i][:, 3]))
        sc.lines = lines
        sc.points = [bw[self.cur][:, 3]]
        sc.point_labels = [self.names[self.cur]]
        self.viewer.set_scenes([sc], frame=frame)

    def fill_list(self):
        self.list.delete(*self.list.get_children())
        for k, e in enumerate(self.edits):
            where = "whole" if int(e["spread"]) < 0 else "frame %d +-%d" % (int(e["frame"]), int(e["spread"]))
            text = "%s  %s  %s  turn %s  move %s" % (self.donor.sequences[int(e["seq"])]["label"], self.names[int(e["bone"])], where,
                                                    "/".join("%.0f" % x for x in e["rot"]), "/".join("%.1f" % x for x in e["pos"]))
            self.list.insert("", "end", iid=str(k), values=(text,))

    def add_edit(self):
        p = self.pending()
        if p is None:
            self.status.set("Turn or move the bone first.")
            return
        self.hist.push(self.state())
        self.edits.append(p)
        self.zero(push=False)
        self.fill_list()
        self.refresh()

    def delete_edit(self):
        sel = self.list.selection()
        if not sel:
            return
        self.hist.push(self.state())
        del self.edits[int(sel[0])]
        self.fill_list()
        self.refresh()

    def zero(self, push=True):
        for v in self.rot + self.mov:
            v.set(0.0)
        self.refresh()

    def state(self):
        return [dict(e) for e in self.edits]

    def restore(self, s):
        self.edits = [dict(e) for e in s]
        self.fill_list()
        self.refresh()

    def apply(self):
        if self.pending() is not None and messagebox.askyesno("Animation", "The sliders hold an edit not added yet. Add it first?", parent=self):
            self.add_edit()
        self.host.edit_apply("anim", {"edits": [dict(e) for e in self.edits]})
        self.status.set("Applied: %d edits. The model is written again with them." % len(self.edits))
