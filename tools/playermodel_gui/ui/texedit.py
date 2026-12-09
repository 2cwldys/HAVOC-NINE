"""The texture editor: move, size, stretch, turn and flip the texture on the parts of the model, or put a picture of your own on it.

Three ways to work:
  Move it on the parts      the model's own picture, part by part. Click a part on the model (right) or on the layout (left) to
                            select it, Shift + click to add more, click an empty spot to select none. Then drag to slide the
                            texture on those parts (on the model or on the layout), the wheel to size it, Shift + wheel to stretch
                            it across, Ctrl + wheel up and down, the right button on the layout to turn it. With no part selected,
                            it works on every part.
  Your picture on layout    a picture of your own lies on the flat texture and lands wherever those texels are on the model:
                            a skin made for the layout, or a pattern (Tile repeats it).
  Your picture from a side  a picture of your own projected onto the model as seen from the front, back, left, right, top or
                            bottom, like a decal: only the parts facing that side take it.
For your picture the left view's mouse moves, sizes, stretches and turns the picture itself; selected parts limit it to them.

Turn 90 gives a quarter turn, Flip across and Flip up/down mirror, No stretch evens the stretch, Reset puts the selected parts (or
your picture) back. Undo and Redo: Ctrl+Z, Ctrl+Y. Nothing changes on the model until "Apply to the model".

data (as the Paint editor's): picture (h, w, 3) uint8, pos (n, 3), uv (n, 2) 0..1 with (0, 0) at the top left, faces (t, 3); and
facing, the way the model's front points: "-y" (a playermodel, the default) or "+x" (a weapon: the muzzle along +x, z up).
The host takes the result as host.edit_apply("paint", {"picture": ...}), so it is kept as a hand edit like painting.
ASCII only.
"""
from __future__ import annotations

import copy
import math
import tkinter as tk
from tkinter import filedialog, ttk

import numpy as np
from PIL import Image, ImageDraw, ImageTk

from ui import theme
from ui.editors import EditorBase, Picker, Scene, Viewer, flat_layer

SIDES = {   # name: (right, up) of the view for a model facing -y with z up (the playermodel maker's frame); turned for others
    "Front": ((1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
    "Back": ((-1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
    "Left": ((0.0, 1.0, 0.0), (0.0, 0.0, 1.0)),
    "Right": ((0.0, -1.0, 0.0), (0.0, 0.0, 1.0)),
    "Top": ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0)),
    "Bottom": ((1.0, 0.0, 0.0), (0.0, -1.0, 0.0)),
}
PARTS = "Move it on the parts"
LAYOUT = "Your picture on the layout"
SIDE = "Your picture from a side"


def texel_map(uv, faces, pos, H, W):
    """For every texel: the face its centre lies in (-1 for none), the point on the model there and every face's normal."""
    owner = np.full((H, W), -1, dtype=np.int64)
    P = np.zeros((H, W, 3), dtype=np.float32)
    uv = np.asarray(uv, dtype=np.float64)
    pos = np.asarray(pos, dtype=np.float64)
    faces = np.asarray(faces, dtype=np.int64)
    tri = pos[faces]
    fn = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    fn /= np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-12)
    for fi, f in enumerate(faces):
        q = uv[f] * np.array([W, H])
        x0, x1 = max(int(np.floor(q[:, 0].min())), 0), min(int(np.ceil(q[:, 0].max())), W - 1)
        y0, y1 = max(int(np.floor(q[:, 1].min())), 0), min(int(np.ceil(q[:, 1].max())), H - 1)
        if x1 < x0 or y1 < y0:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        (ax, ay), (bx, by), (cx, cy) = q
        den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(den) < 1e-12:
            continue
        a = ((by - cy) * (xs - cx) + (cx - bx) * (ys - cy)) / den
        b = ((cy - ay) * (xs - cx) + (ax - cx) * (ys - cy)) / den
        c = 1.0 - a - b
        inside = (a >= -1e-6) & (b >= -1e-6) & (c >= -1e-6)
        if not inside.any():
            continue
        yy, xx = np.nonzero(inside)
        yy, xx = yy + y0, xx + x0
        owner[yy, xx] = fi
        w = np.stack([a[inside], b[inside], c[inside]], axis=1)
        P[yy, xx] = w @ tri[fi]
    return owner, P, fn.astype(np.float32)


def islands(faces):
    """A part id per face: faces joined by a shared corner of the layout are one part."""
    faces = np.asarray(faces, dtype=np.int64)
    parent = np.arange(int(faces.max()) + 1 if len(faces) else 1)

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    for a, b, c in faces:
        ra = find(a)
        parent[find(b)] = ra
        parent[find(c)] = ra
    return np.array([find(f[0]) for f in faces], dtype=np.int64)


def new_tr():
    return {"dx": 0.0, "dy": 0.0, "S": 1.0, "sx": 1.0, "sy": 1.0, "ang": 0.0, "fx": 1.0, "fy": 1.0}


class TextureEditor(EditorBase):
    TITLE = "Texture: move it on the parts, or your own picture"

    def __init__(self, host, data):
        super().__init__(host, data)
        self.base = np.asarray(data["picture"], dtype=np.uint8).copy()
        self.H, self.W = self.base.shape[:2]
        self.pos, self.uv, self.faces = data["pos"], data["uv"], data["faces"]
        self.turn = 90.0 if data.get("facing") == "+x" else 0.0     # degrees about z from the -y frame to the model's own
        self.owner, self.P, self.fn = texel_map(self.uv, self.faces, self.pos, self.H, self.W)
        self.piece = islands(self.faces)
        self.pmap = np.where(self.owner >= 0, self.piece[np.maximum(self.owner, 0)], -1)
        ids = self.pmap[self.pmap >= 0]
        ys, xs = np.nonzero(self.pmap >= 0)
        self.centre = {}
        for pid in np.unique(ids):
            m = ids == pid
            self.centre[int(pid)] = (float(xs[m].mean()) + 0.5, float(ys[m].mean()) + 0.5)
        self.sel: set = set()
        self.ptr: dict = {}        # part id -> transform of the model's own picture on that part
        self.pic = None            # (h, w, 4) float 0..1 your picture
        self.v_mode = tk.StringVar(value=PARTS)
        self.v_side = tk.StringVar(value="Front")
        self.v_tile = tk.BooleanVar(value=False)
        self.v_opacity = tk.DoubleVar(value=1.0)
        self.t = {"cx": self.W / 2.0, "cy": -self.H / 2.0, "S": self.H * 0.5, "sx": 1.0, "sy": 1.0, "ang": 0.0, "fx": 1.0, "fy": 1.0}
        self.result = self.base.copy()
        self.picker = Picker()
        self._drag = None
        self._moved = False
        self._mdrag = None
        self._pending = None
        self._k, self._ox, self._oy = 1.0, 0.0, 0.0
        self._view_cache = {}
        self._build()
        self.after(60, self.show)

    # ---- layout --------------------------------------------------------------------------------------------------------
    def _build(self):
        self.head("WHAT TO DO")
        for m in (PARTS, LAYOUT, SIDE):
            ttk.Radiobutton(self.panel, text=m, value=m, variable=self.v_mode, command=self.mode_changed).pack(anchor="w")
        f = ttk.Frame(self.panel)
        f.pack(fill="x", pady=2)
        ttk.Button(f, text="Your picture ...", command=self.load_picture).pack(side="left")
        ttk.Label(f, text="Side", width=5).pack(side="left", padx=(8, 0))
        cb = ttk.Combobox(f, textvariable=self.v_side, values=list(SIDES), state="readonly", width=8)
        cb.pack(side="left")
        cb.bind("<<ComboboxSelected>>", lambda e: self.mode_changed())
        self.head("PARTS")
        f = ttk.Frame(self.panel)
        f.pack(fill="x")
        ttk.Button(f, text="Select all", command=self.select_all).pack(side="left")
        ttk.Button(f, text="Select none", command=self.select_none).pack(side="left", padx=4)
        self.lbl_sel = ttk.Label(self.panel, text="", style="Muted.TLabel", wraplength=290)
        self.lbl_sel.pack(anchor="w")
        self.head("TURN, FLIP, STRETCH")
        f = ttk.Frame(self.panel)
        f.pack(fill="x", pady=1)
        ttk.Button(f, text="Turn 90", command=self.turn90).pack(side="left")
        ttk.Button(f, text="Flip across", command=lambda: self.flip("fx")).pack(side="left", padx=4)
        ttk.Button(f, text="Flip up/down", command=lambda: self.flip("fy")).pack(side="left")
        f = ttk.Frame(self.panel)
        f.pack(fill="x", pady=1)
        ttk.Button(f, text="No stretch", command=self.no_stretch).pack(side="left")
        ttk.Button(f, text="Reset", command=self.reset).pack(side="left", padx=4)
        ttk.Checkbutton(self.panel, text="Tile your picture (repeat it)", variable=self.v_tile, command=self.show).pack(anchor="w")
        self.slider("Opacity", self.v_opacity, 0.05, 1.0, "%.2f", command=self.show)
        self.note("Click a part on the model or the layout to select it (Shift + click adds). Drag slides the texture on it, the "
                  "wheel sizes it, Shift + wheel stretches it across, Ctrl + wheel up and down, the right button on the layout turns "
                  "it. On the model the right button turns the view.")
        ttk.Button(self.panel, text="Export the result ...", command=self.export).pack(anchor="w", pady=(4, 0))
        pw = ttk.PanedWindow(self.area, orient="horizontal")
        pw.pack(fill="both", expand=True)
        cf = ttk.Frame(pw)
        self.canvas = tk.Canvas(cf, bg=theme.SURFACE, highlightthickness=0, cursor="hand2")
        self.canvas.pack(fill="both", expand=True)
        pw.add(cf, weight=1)
        vf = ttk.Frame(pw)
        self.viewer = Viewer(vf)
        self.viewer.pack(fill="both", expand=True)
        pw.add(vf, weight=1)
        self.layer = flat_layer(self.pos, self.faces, uv=self.uv)
        self.viewer.set_scenes([Scene([self.layer], [self.result], "tex", False, bounds=self.pos, label="THE MODEL")], frame=True)
        self.viewer.set_tool(self)
        c = self.canvas
        c.bind("<ButtonPress-1>", self.c_press)
        c.bind("<B1-Motion>", self.c_drag)
        c.bind("<ButtonRelease-1>", self.c_release)
        c.bind("<ButtonPress-3>", self.c_press_turn)
        c.bind("<B3-Motion>", self.c_drag_turn)
        c.bind("<ButtonRelease-3>", lambda e: setattr(self, "_drag", None))
        c.bind("<MouseWheel>", self.c_wheel)
        c.bind("<Configure>", lambda e: self.show())
        self._sel_text()
        self.status.set("Click a part to select it, then drag to slide its texture.")

    # ---- what the controls act on -----------------------------------------------------------------------------------
    def _parts_mode(self):
        return self.v_mode.get() == PARTS

    def _targets(self):
        """The parts the part tools act on: the selected ones, or every part."""
        return set(self.sel) if self.sel else set(self.centre)

    def _tr(self, pid):
        if pid not in self.ptr:
            self.ptr[pid] = new_tr()
        return self.ptr[pid]

    def _sel_text(self):
        n = len(self.sel)
        self.lbl_sel.config(text=("%d part%s selected" % (n, "" if n == 1 else "s")) if n else
                            "No part selected: the tools act on every part (%d)." % len(self.centre))

    def select_all(self):
        self.hist.push(self.state())
        self.sel = set(self.centre)
        self._sel_text()
        self.show()

    def select_none(self):
        self.hist.push(self.state())
        self.sel = set()
        self._sel_text()
        self.show()

    def _select_at(self, pid, add):
        self.hist.push(self.state())
        if pid is None or pid < 0:
            if not add:
                self.sel = set()
        elif add:
            self.sel ^= {pid}
        else:
            self.sel = {pid}
        self._sel_text()
        self.show()

    # ---- your picture -----------------------------------------------------------------------------------------------
    def load_picture(self):
        p = filedialog.askopenfilename(parent=self, title="Your picture",
                                       filetypes=[("Pictures", "*.png *.jpg *.jpeg *.bmp *.tga *.webp"), ("All files", "*.*")])
        if not p:
            return
        self.hist.push(self.state())
        self.pic = np.asarray(Image.open(p).convert("RGBA"), dtype=np.float32) / 255.0
        if self._parts_mode():
            self.v_mode.set(LAYOUT)
        self.fit_picture()

    def _plane_box(self):
        if self.v_mode.get() != SIDE:
            return 0.0, float(self.W), -float(self.H), 0.0
        u, v = self._project_points(self.pos)
        return float(u.min()), float(u.max()), float(v.min()), float(v.max())

    def fit_picture(self):
        if self.pic is None:
            return
        u0, u1, v0, v1 = self._plane_box()
        ih, iw = self.pic.shape[:2]
        S = min(v1 - v0, (u1 - u0) * ih / max(iw, 1)) * (1.0 if self.v_mode.get() == LAYOUT else 0.6)
        self.t = {"cx": (u0 + u1) / 2.0, "cy": (v0 + v1) / 2.0, "S": max(S, 1e-6), "sx": 1.0, "sy": 1.0, "ang": 0.0,
                  "fx": self.t.get("fx", 1.0), "fy": self.t.get("fy", 1.0)}
        self.show()

    def mode_changed(self):
        if not self._parts_mode() and self.pic is None:
            self.status.set("Load your picture with Your picture ...")
        if not self._parts_mode():
            self.fit_picture()
        self._view_cache.clear()
        self.show()

    def _axes(self):
        r, u = SIDES[self.v_side.get()]
        a = math.radians(self.turn)
        c, s = math.cos(a), math.sin(a)
        rz = np.array([[c, -s, 0.0], [s, c, 0.0], [0.0, 0.0, 1.0]])
        return rz @ np.array(r), rz @ np.array(u)

    def _project_points(self, pts):
        r, u = self._axes()
        pts = np.asarray(pts, dtype=np.float64).reshape(-1, 3)
        return pts @ r, pts @ u

    def _to_image(self, u, v):
        t = self.t
        ih, iw = self.pic.shape[:2]
        du, dv = u - t["cx"], v - t["cy"]
        a = math.radians(t["ang"])
        c, s = math.cos(a), math.sin(a)
        ru, rv = c * du + s * dv, -s * du + c * dv
        unit = t["S"] / float(ih)
        x = t["fx"] * ru / (unit * t["sx"]) + iw / 2.0
        y = -t["fy"] * rv / (unit * t["sy"]) + ih / 2.0
        return x, y

    # ---- turn, flip, stretch, reset (the parts, or your picture) -----------------------------------------------------------
    def turn90(self):
        self.hist.push(self.state())
        if self._parts_mode():
            for pid in self._targets():
                tr = self._tr(pid)
                tr["ang"] = (tr["ang"] + 90.0) % 360.0
        elif self.pic is not None:
            self.t["ang"] = (self.t["ang"] + 90.0) % 360.0
        self.show()

    def flip(self, key):
        self.hist.push(self.state())
        if self._parts_mode():
            for pid in self._targets():
                tr = self._tr(pid)
                tr[key] = -tr[key]
        elif self.pic is not None:
            self.t[key] = -self.t[key]
        self.show()

    def no_stretch(self):
        self.hist.push(self.state())
        trs = [self._tr(p) for p in self._targets()] if self._parts_mode() else ([self.t] if self.pic is not None else [])
        for tr in trs:
            s = math.sqrt(tr["sx"] * tr["sy"])
            tr["S"] *= s
            tr["sx"] = tr["sy"] = 1.0
        self.show()

    def reset(self):
        self.hist.push(self.state())
        if self._parts_mode():
            for pid in self._targets():
                self.ptr.pop(pid, None)
        else:
            self.fit_picture()
        self.show()

    # ---- the result -------------------------------------------------------------------------------------------------------
    def compose(self):
        out = self.base.astype(np.float32)
        src = self.base.astype(np.float32)
        for pid, tr in self.ptr.items():
            ys, xs = np.nonzero(self.pmap == pid)
            if not len(ys):
                continue
            cx, cy = self.centre[pid]
            px = xs + 0.5 - cx - tr["dx"]
            py = ys + 0.5 - cy - tr["dy"]
            a = math.radians(tr["ang"])
            c, s = math.cos(a), math.sin(a)
            qx, qy = c * px + s * py, -s * px + c * py           # turned back
            qx = qx / (tr["S"] * tr["sx"]) * tr["fx"]
            qy = qy / (tr["S"] * tr["sy"]) * tr["fy"]
            sx = np.mod(np.floor(cx + qx), self.W).astype(np.int64)
            sy = np.mod(np.floor(cy + qy), self.H).astype(np.int64)
            out[ys, xs] = src[sy, sx]
        if self.pic is not None and not self._parts_mode():
            on = self.owner >= 0
            if self.sel:
                on &= np.isin(self.pmap, list(self.sel))
            ys, xs = np.nonzero(on)
            if self.v_mode.get() == LAYOUT:
                u, v = xs + 0.5, -(ys + 0.5)
                keep = np.ones(len(ys), dtype=bool)
            else:
                u, v = self._project_points(self.P[ys, xs])
                r, up = self._axes()
                keep = (self.fn[self.owner[ys, xs]] @ np.cross(r, up)) > 0.2
            x, y = self._to_image(u, v)
            ih, iw = self.pic.shape[:2]
            if self.v_tile.get():
                x, y = np.mod(x, iw), np.mod(y, ih)
            inside = keep & (x >= 0) & (x < iw) & (y >= 0) & (y < ih)
            col = self.pic[np.clip(y[inside].astype(np.int64), 0, ih - 1), np.clip(x[inside].astype(np.int64), 0, iw - 1)]
            al = col[:, 3:4] * float(self.v_opacity.get())
            ty, tx = ys[inside], xs[inside]
            out[ty, tx] = out[ty, tx] * (1 - al) + col[:, :3] * 255.0 * al
        self.result = np.clip(out, 0, 255).astype(np.uint8)

    # ---- drawing ------------------------------------------------------------------------------------------------------------
    def show(self):
        if self._pending is None:
            self._pending = self.after(30, self._show)

    def _side_silhouette(self, cw, ch):
        key = (self.v_side.get(), cw, ch)
        if key in self._view_cache:
            return self._view_cache[key]
        u0, u1, v0, v1 = self._plane_box()
        k = min((cw - 20) / max(u1 - u0, 1e-6), (ch - 20) / max(v1 - v0, 1e-6))
        ox, oy = (cw - (u1 - u0) * k) / 2.0 - u0 * k, (ch - (v1 - v0) * k) / 2.0 + v1 * k
        u, v = self._project_points(self.pos)
        im = Image.new("RGB", (cw, ch), (30, 14, 38))
        d = ImageDraw.Draw(im)
        for f in np.asarray(self.faces):
            d.polygon([(ox + u[i] * k, oy - v[i] * k) for i in f], fill=(70, 62, 80))
        self._view_cache[key] = (im, k, ox, oy)
        return self._view_cache[key]

    def _show(self):
        self._pending = None
        self.compose()
        c = self.canvas
        cw, ch = max(c.winfo_width(), 50), max(c.winfo_height(), 50)
        if self.v_mode.get() == SIDE:
            sil, k, ox, oy = self._side_silhouette(cw, ch)
            bg = sil.copy()
        else:
            k = min((cw - 20) / self.W, (ch - 20) / self.H)
            shown = self.result.astype(np.float32)
            if self.sel:
                m = np.isin(self.pmap, list(self.sel))
                shown[m] = shown[m] * 0.6 + np.array([255.0, 83.0, 20.0]) * 0.4      # the selected parts tinted orange
            im = Image.fromarray(np.clip(shown, 0, 255).astype(np.uint8)).resize((max(1, int(self.W * k)), max(1, int(self.H * k))),
                                                                                 Image.NEAREST)
            bg = Image.new("RGB", (cw, ch), (30, 14, 38))
            ox, oy = (cw - im.width) // 2, (ch - im.height) // 2
            bg.paste(im, (int(ox), int(oy)))
            oy = oy                    # the layout: texel (x, y) at canvas (ox + x k, oy + y k); plane v = -y
        self._k, self._ox, self._oy = k, ox, oy
        if self.pic is not None and not self._parts_mode():
            pts = self._outline_canvas()
            ImageDraw.Draw(bg).line(pts + [pts[0]], fill=(255, 83, 20), width=2)
        self._photo = ImageTk.PhotoImage(bg)
        c.delete("all")
        c.create_image(0, 0, anchor="nw", image=self._photo)
        self.viewer.set_scenes([Scene([self.layer], [self.result], "tex", False, bounds=self.pos, label="THE MODEL")])

    def _outline_canvas(self):
        t = self.t
        ih, iw = self.pic.shape[:2]
        unit = t["S"] / float(ih)
        hw, hh = iw / 2.0 * unit * t["sx"], ih / 2.0 * unit * t["sy"]
        a = math.radians(t["ang"])
        c, s = math.cos(a), math.sin(a)
        pts = []
        for du, dv in ((-hw, hh), (hw, hh), (hw, -hh), (-hw, -hh)):
            u = t["cx"] + c * du - s * dv
            v = t["cy"] + s * du + c * dv
            pts.append((self._ox + u * self._k, self._oy - v * self._k))
        return pts

    # ---- the layout (left view) ------------------------------------------------------------------------------------------
    def _texel(self, e):
        return (e.x - self._ox) / self._k, (e.y - self._oy) / self._k

    def _part_at_texel(self, x, y):
        xi, yi = int(x), int(y)
        if 0 <= xi < self.W and 0 <= yi < self.H:
            return int(self.pmap[yi, xi])
        return -1

    def c_press(self, e):
        self._drag = (e.x, e.y)
        self._moved = False
        self._pushed = False
        if self._parts_mode():
            x, y = self._texel(e)
            pid = self._part_at_texel(x, y)
            add = bool(e.state & 0x0001)
            if add or pid not in self.sel:
                self._select_at(pid, add)
                self._drag = None if pid < 0 else self._drag
        elif e.state & 0x0004 and self.v_mode.get() == LAYOUT:        # Ctrl + click: limit your picture to that part
            x, y = self._texel(e)
            pid = self._part_at_texel(x, y)
            if pid >= 0:
                self._select_at(pid, True)
            self._drag = None

    def c_drag(self, e):
        if not self._drag:
            return
        x0, y0 = self._drag
        dx, dy = (e.x - x0) / self._k, (e.y - y0) / self._k
        if not self._pushed:
            self.hist.push(self.state())
            self._pushed = True
        if self._parts_mode():
            for pid in self._targets():
                tr = self._tr(pid)
                tr["dx"] += dx
                tr["dy"] += dy
        elif self.pic is not None:
            self.t["cx"] += dx
            self.t["cy"] -= dy
        self._drag = (e.x, e.y)
        self.show()

    def c_release(self, e):
        self._drag = None

    def c_press_turn(self, e):
        self.hist.push(self.state())
        self._drag = (e.x, e.y)

    def c_drag_turn(self, e):
        if not self._drag:
            return
        d = (e.x - self._drag[0]) * 0.4
        if self._parts_mode():
            for pid in self._targets():
                self._tr(pid)["ang"] += d
        elif self.pic is not None:
            self.t["ang"] -= d
        self._drag = (e.x, e.y)
        self.show()

    def c_wheel(self, e):
        self.hist.push(self.state())
        f = 1.06 if e.delta > 0 else 1.0 / 1.06
        key = "sx" if e.state & 0x0001 else ("sy" if e.state & 0x0004 else "S")
        trs = [self._tr(p) for p in self._targets()] if self._parts_mode() else ([self.t] if self.pic is not None else [])
        for tr in trs:
            tr[key] *= f
        self.show()

    # ---- the model (right view; the viewer calls these) ------------------------------------------------------------------
    def _hit(self, pane, x, y):
        hit = self.picker.at(self.viewer, pane, self.layer, 0, x, y)
        if hit is None:
            return None
        t, b = hit
        uv = b @ self.uv[self.faces[t]]
        return int(self.piece[t]), uv[0] * self.W, uv[1] * self.H

    def press(self, pane, x, y, e):
        h = self._hit(pane, x, y)
        add = bool(e.state & 0x0001)
        if h is None:
            self._select_at(None, add)
            self._mdrag = None
            return
        pid, tx, ty = h
        if add or pid not in self.sel:
            self._select_at(pid, add)
        if not self._parts_mode():
            self.v_mode.set(PARTS)
            self.show()
        self._mdrag = (pid, tx, ty, False)

    def drag(self, pane, x, y, e):
        if not self._mdrag:
            return
        pid, tx, ty, pushed = self._mdrag
        h = self._hit(pane, x, y)
        if h is None or h[0] != pid:
            return
        if not pushed:
            self.hist.push(self.state())
        for p in self._targets():
            tr = self._tr(p)
            tr["dx"] += h[1] - tx
            tr["dy"] += h[2] - ty
        self._mdrag = (pid, h[1], h[2], True)
        self.show()

    def release(self, pane, x, y, e):
        self._mdrag = None

    # ---- undo, export, apply ----------------------------------------------------------------------------------------------
    def state(self):
        return (copy.deepcopy(self.ptr), set(self.sel), dict(self.t), self.pic, self.v_mode.get(), self.v_side.get(),
                bool(self.v_tile.get()), float(self.v_opacity.get()))

    def restore(self, s):
        ptr, sel, t, pic, mode, side, tile, op = s
        self.ptr, self.sel, self.t, self.pic = copy.deepcopy(ptr), set(sel), dict(t), pic
        self.v_mode.set(mode)
        self.v_side.set(side)
        self.v_tile.set(tile)
        self.v_opacity.set(op)
        self._sel_text()
        self.show()

    def export(self):
        p = filedialog.asksaveasfilename(parent=self, title="Save the result", defaultextension=".png",
                                         filetypes=[("PNG", "*.png"), ("Bitmap", "*.bmp")])
        if p:
            self.compose()
            Image.fromarray(self.result).save(p)
            self.status.set("Saved %s" % p)

    def apply(self):
        self.compose()
        self.host.edit_apply("paint", {"picture": self.result})
        self.status.set("Applied: the model's picture is this now.")
