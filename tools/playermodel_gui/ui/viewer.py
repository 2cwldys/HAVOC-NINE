"""The built-in 3D viewer: a canvas that draws one to three panes side by side with one shared camera.

No OpenGL: every frame is drawn by core/render.py in numpy. While the mouse is dragging, frames are drawn at half size so the model
follows the hand, and a sharp one is drawn when it stops.

    left drag    orbit             wheel    zoom
    right drag   pan               double click    reset the view
Each pane has its own camera: dragging one moves only that one, unless "link" is on.
With an editor's tool set (set_tool), the left button belongs to the tool, the right button orbits and the middle button pans.
ASCII only.
"""
from __future__ import annotations

import math
import queue
import threading
import tkinter as tk
from dataclasses import dataclass, field

import numpy as np
from PIL import Image, ImageDraw, ImageTk

from core import render as R
from ui import theme


@dataclass
class Scene:
    layers: list = field(default_factory=list)       # core.render.Layer
    textures: list = field(default_factory=list)     # RGB arrays
    mode: str = "tex"                                # tex, flat, normal
    wire: bool = False
    lines: list = field(default_factory=list)        # (a, b) 3D segments
    line_color: tuple = (255, 83, 20)
    points: list = field(default_factory=list)
    point_labels: list | None = None
    label: str = ""
    sublabel: str = ""
    bounds: np.ndarray | None = None                 # points used to frame the camera
    surface_lines: list = field(default_factory=list)   # (segments (n, 2, 3), colour): lines on the surface, drawn where not hidden


class Viewer(tk.Frame):
    def __init__(self, master, **kw):
        super().__init__(master, bg=theme.BG, **kw)
        self.canvas = tk.Canvas(self, bg=theme.BG, highlightthickness=0, bd=0, cursor="fleur")
        self.canvas.pack(fill="both", expand=True)
        self.scenes: list[Scene] = []
        self.cams: list = []                                 # one camera per pane
        self._home: list = []
        self.link = False
        self._pane = 0
        self._photo = None
        self._drag = None
        self._fast = False
        self.playing = False        # while an animation plays the picture is drawn smaller and stretched, so it keeps up
        self.play_scale = 0.7
        self._after = None
        self._size = (0, 0)
        self.auto_spin = False
        self.tool = None            # an editor's tool: press / drag / release (pane, x, y, event), x and y within the pane
        # drawing happens on its own thread: the window only ever shows the newest finished picture
        self._todo = None
        self._todo_lock = threading.Lock()
        self._wake = threading.Event()
        self._done = queue.Queue()
        self._alive = True
        threading.Thread(target=self._render_loop, daemon=True).start()
        self.after(15, self._show)
        self.canvas.bind("<Configure>", self._on_size)
        self.canvas.bind("<ButtonPress-1>", lambda e: self._press(e, "orbit"))
        self.canvas.bind("<ButtonPress-3>", lambda e: self._press(e, "pan"))
        self.canvas.bind("<ButtonPress-2>", lambda e: self._press(e, "pan"))
        self.canvas.bind("<B1-Motion>", self._motion)
        self.canvas.bind("<B3-Motion>", self._motion)
        self.canvas.bind("<B2-Motion>", self._motion)
        self.canvas.bind("<ButtonRelease-1>", self._release)
        self.canvas.bind("<ButtonRelease-3>", self._release)
        self.canvas.bind("<ButtonRelease-2>", self._release)
        self.canvas.bind("<MouseWheel>", self._wheel)
        self.canvas.bind("<Button-4>", lambda e: self._zoom(0.9, e))
        self.canvas.bind("<Button-5>", lambda e: self._zoom(1.1, e))
        self.canvas.bind("<Double-Button-1>", lambda e: self.reset_view(e))

    # ---- scenes -------------------------------------------------------------------------------------------------
    def set_scenes(self, scenes, frame: bool = False):
        self.scenes = list(scenes)
        if frame or len(self.cams) != len(self.scenes):
            self.frame_scenes()
        self.redraw()

    def frame_scenes(self):
        pts = [s.bounds for s in self.scenes if s.bounds is not None and len(s.bounds)]
        if not pts:
            return
        p = np.concatenate(pts)
        yaw, pitch, fov = 25.0, 8.0, 30.0
        if self.cams:
            yaw, pitch, fov = self.cams[0].yaw, self.cams[0].pitch, self.cams[0].fov
        cam = R.fit_camera(p, yaw, pitch, fov, margin=1.18)
        # a character is tall and thin: frame the height, not the diagonal
        h = float(p[:, 2].max() - p[:, 2].min())
        cam.dist = max(h, 20.0) * 1.35 / math.tan(math.radians(fov) * 0.5) * 0.5 * (1.1 if len(self.scenes) == 1 else 1.0)
        self.cams = [R.Camera(cam.yaw, cam.pitch, cam.dist, cam.target, cam.fov) for _ in self.scenes]
        self._home = [R.Camera(c.yaw, c.pitch, c.dist, c.target, c.fov) for c in self.cams]

    def _pane_at(self, x) -> int:
        n = max(1, len(self.scenes))
        return max(0, min(n - 1, int(x * n / max(1, self._size[0]))))

    def _targets(self, pane):
        return list(range(len(self.cams))) if self.link else [pane]

    def reset_view(self, e=None):
        if not self._home:
            return
        for k in (self._targets(self._pane_at(e.x)) if e is not None else range(len(self.cams))):
            h = self._home[k]
            self.cams[k] = R.Camera(h.yaw, h.pitch, h.dist, h.target, h.fov)
        self.redraw()

    # ---- tools ----------------------------------------------------------------------------------------------------
    def set_tool(self, tool):
        self.tool = tool
        self.canvas.configure(cursor="crosshair" if tool is not None else "fleur")

    def pane_size(self):
        n = max(1, len(self.scenes))
        return max(40, self._size[0] // n), max(40, self._size[1])

    def local(self, e):
        """(pane, x, y) of an event, x and y within the pane."""
        i = self._pane_at(e.x)
        return i, e.x - i * self.pane_size()[0], e.y

    # ---- mouse --------------------------------------------------------------------------------------------------
    def _press(self, e, kind):
        self._pane = self._pane_at(e.x)
        if self.tool is not None:
            if kind == "orbit":
                kind = "tool"
            elif getattr(e, "num", 0) == 3:
                kind = "orbit"
        self._drag = (kind, e.x, e.y)
        if kind == "tool":
            self.tool.press(*self.local(e), e)
            return
        self._fast = True

    def _motion(self, e):
        if not self._drag:
            return
        kind, x0, y0 = self._drag
        dx, dy = e.x - x0, e.y - y0
        self._drag = (kind, e.x, e.y)
        if kind == "tool":
            self.tool.drag(*self.local(e), e)
            return
        for i in self._targets(self._pane):
            if i >= len(self.cams):
                continue
            cam = self.cams[i]
            if kind == "orbit":
                cam.yaw -= dx * 0.5
                cam.pitch = max(-85.0, min(85.0, cam.pitch + dy * 0.4))
            else:
                eye, f, r, u = cam.basis()
                k = cam.dist * math.tan(math.radians(cam.fov) * 0.5) * 2.0 / max(1, self._size[1])
                t = np.array(cam.target) - r * dx * k + u * dy * k
                cam.target = tuple(float(v) for v in t)
        self.redraw()

    def _release(self, e):
        was = self._drag
        self._drag = None
        self._fast = False
        if was is not None and was[0] == "tool" and self.tool is not None:
            self.tool.release(*self.local(e), e)
            return
        self.redraw()

    def _wheel(self, e):
        self._zoom(0.9 if e.delta > 0 else 1.1, e)

    def _zoom(self, k, e=None):
        pane = self._pane_at(e.x) if e is not None else 0
        for i in self._targets(pane):
            if i < len(self.cams):
                self.cams[i].dist = max(10.0, min(900.0, self.cams[i].dist * k))
        self._fast = True
        self.redraw()
        if self._after:
            self.after_cancel(self._after)
        self._after = self.after(180, self._sharpen)

    def _sharpen(self):
        self._fast = False
        self._after = None
        self.redraw()

    def _on_size(self, e):
        self._size = (e.width, e.height)
        self.redraw()

    # ---- drawing ------------------------------------------------------------------------------------------------
    def redraw(self):
        w, h = self._size
        if w < 40 or h < 40 or not self.scenes:
            with self._todo_lock:
                self._todo = None
            self.canvas.delete("all")
            return
        cams = [R.Camera(c.yaw, c.pitch, c.dist, c.target, c.fov) for c in self.cams]
        job = (list(self.scenes), cams, w, h, 0.5 if self._fast else (self.play_scale if self.playing else 1.0))
        with self._todo_lock:
            self._todo = job
        self._wake.set()

    def destroy(self):
        self._alive = False
        self._wake.set()
        super().destroy()

    def _render_loop(self):
        while self._alive:
            self._wake.wait()
            self._wake.clear()
            with self._todo_lock:
                job, self._todo = self._todo, None
            if job is None:
                continue
            try:
                self._done.put(self._draw(*job))
            except Exception:  # noqa: BLE001  a bad frame is skipped, the next one is tried
                pass

    def _draw(self, scenes, cams, w, h, scale):
        n = len(scenes)
        tw = max(40, w // n)
        rw, rh = max(20, int(tw * scale)), max(20, int(h * scale))
        tiles = []
        for sc, cam in zip(scenes, cams):
            img = R.render(sc.layers, cam, rw, rh, sc.textures, sc.mode, sc.wire)
            for segs, col in sc.surface_lines:
                img = R.draw_lines_seen(img, cam, segs, sc.layers, col)
            if sc.lines:
                img = R.draw_lines(img, cam, sc.lines, sc.line_color)
            if sc.points:
                img = R.draw_points(img, cam, sc.points, labels=sc.point_labels)
            tiles.append(img)
        row = np.concatenate(tiles, axis=1) if n > 1 else tiles[0]
        im = Image.fromarray(row)
        if scale != 1.0:
            im = im.resize((tw * n, h), Image.NEAREST if scale <= 0.5 else Image.BILINEAR)
        d = ImageDraw.Draw(im)
        for i, sc in enumerate(scenes):
            if sc.label:
                d.text((i * tw + 12, 10), sc.label, fill=theme.rgb(theme.ACCENT))
            if sc.sublabel:
                d.text((i * tw + 12, 26), sc.sublabel, fill=theme.rgb(theme.MUTED))
            if i:
                d.line([(i * tw, 0), (i * tw, h)], fill=theme.rgb(theme.LINE))
        return im

    def _show(self):
        if not self._alive:
            return
        im = None
        try:
            while True:
                im = self._done.get_nowait()
        except queue.Empty:
            pass
        if im is not None and self.scenes:
            self._photo = ImageTk.PhotoImage(im)
            self.canvas.delete("all")
            self.canvas.create_image(0, 0, image=self._photo, anchor="nw")
        self.after(15, self._show)
