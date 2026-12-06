"""A canvas that shows one picture, fitted to the pane, with zoom and pan, and reports clicks in the picture's own coordinates.

    wheel          zoom about the pointer         right or middle drag    pan
    double click   back to the whole picture      left press / drag / release    handed to on_mouse(kind, x, y)

`scale` says how the shown picture relates to the coordinates the caller works in (a picture shown at half size has scale 0.5), so
clicks come back in the caller's coordinates. Points (landmarks) are drawn in those coordinates too.
ASCII only.
"""
from __future__ import annotations

import tkinter as tk

import numpy as np
from PIL import Image, ImageTk

from ui import theme


class ImagePanel(tk.Frame):
    def __init__(self, master, on_mouse=None):
        super().__init__(master, bg=theme.BG)
        self.canvas = tk.Canvas(self, bg=theme.BG, highlightthickness=0, bd=0, cursor="crosshair")
        self.canvas.pack(fill="both", expand=True)
        self.on_mouse = on_mouse
        self.img = None
        self.scale = 1.0
        self.label = ""
        self.sublabel = ""
        self.points = []            # (x, y, text, colour) in caller coordinates
        self.brush = 0.0            # radius in caller coordinates; 0 = no brush ring
        self.zoom = 1.0
        self.center = None          # shown picture coordinates at the middle of the pane
        self._photo = None
        self._drag = None
        self._ptr = None
        self._pending = None
        c = self.canvas
        c.bind("<Configure>", lambda e: self.redraw())
        c.bind("<MouseWheel>", lambda e: self._zoom(1.15 if e.delta > 0 else 1 / 1.15, e))
        c.bind("<Button-4>", lambda e: self._zoom(1.15, e))
        c.bind("<Button-5>", lambda e: self._zoom(1 / 1.15, e))
        for b in (2, 3):
            c.bind("<ButtonPress-%d>" % b, self._pan_start)
            c.bind("<B%d-Motion>" % b, self._pan)
        c.bind("<ButtonPress-1>", lambda e: self._mouse("press", e))
        c.bind("<B1-Motion>", lambda e: self._mouse("drag", e))
        c.bind("<ButtonRelease-1>", lambda e: self._mouse("release", e))
        c.bind("<Motion>", self._motion)
        c.bind("<Double-Button-1>", lambda e: self.reset())

    # ---- content ----------------------------------------------------------------------------------------------------------
    def set_image(self, img, scale: float = 1.0, keep_view: bool = True, label: str | None = None, sublabel: str | None = None):
        if isinstance(img, np.ndarray):
            img = Image.fromarray(img)
        same = self.img is not None and img is not None and self.img.size == img.size and abs(self.scale - scale) < 1e-9
        self.img = img
        self.scale = scale
        if label is not None:
            self.label = label
        if sublabel is not None:
            self.sublabel = sublabel
        if not (keep_view and same):
            self.reset(draw=False)
        self.redraw()

    def clear(self, label=""):
        self.img = None
        self.label = label
        self.sublabel = ""
        self.redraw()

    def reset(self, draw: bool = True):
        self.zoom = 1.0
        self.center = None
        if draw:
            self.redraw()

    # ---- geometry --------------------------------------------------------------------------------------------------------------
    def _fit_scale(self):
        w, h = max(1, self.canvas.winfo_width()), max(1, self.canvas.winfo_height())
        return min(w / self.img.width, h / self.img.height) * 0.98

    def _view(self):
        k = self._fit_scale() * self.zoom
        if self.center is None:
            self.center = (self.img.width * 0.5, self.img.height * 0.5)
        w, h = self.canvas.winfo_width(), self.canvas.winfo_height()
        ox = w * 0.5 - self.center[0] * k
        oy = h * 0.5 - self.center[1] * k
        return k, ox, oy

    def to_image(self, ex, ey):
        """Canvas pixel to caller coordinates."""
        if self.img is None:
            return None
        k, ox, oy = self._view()
        return ((ex - ox) / k) / self.scale, ((ey - oy) / k) / self.scale

    def _zoom(self, f, e):
        if self.img is None:
            return
        k, ox, oy = self._view()
        px, py = (e.x - ox) / k, (e.y - oy) / k
        self.zoom = max(1.0, min(40.0, self.zoom * f))
        k2 = self._fit_scale() * self.zoom
        w, h = self.canvas.winfo_width(), self.canvas.winfo_height()
        self.center = (px - (e.x - w * 0.5) / k2, py - (e.y - h * 0.5) / k2)
        self.redraw()

    def _pan_start(self, e):
        self._drag = (e.x, e.y)

    def _pan(self, e):
        if self.img is None or self._drag is None:
            return
        k, _, _ = self._view()
        dx, dy = e.x - self._drag[0], e.y - self._drag[1]
        self._drag = (e.x, e.y)
        self.center = (self.center[0] - dx / k, self.center[1] - dy / k)
        self.redraw()

    def _mouse(self, kind, e):
        if self.on_mouse is None or self.img is None:
            return
        p = self.to_image(e.x, e.y)
        if p is not None:
            self.on_mouse(kind, p[0], p[1])

    def _motion(self, e):
        self._ptr = (e.x, e.y)
        if self.brush > 0:
            self._draw_ring()

    # ---- drawing ------------------------------------------------------------------------------------------------------------------
    def redraw(self):
        if self._pending is None:
            self._pending = self.after(15, self._redraw)

    def _redraw(self):
        self._pending = None
        c = self.canvas
        c.delete("all")
        w, h = c.winfo_width(), c.winfo_height()
        if self.img is not None and w > 4 and h > 4:
            k, ox, oy = self._view()
            x0 = max(0.0, -ox / k)
            y0 = max(0.0, -oy / k)
            x1 = min(float(self.img.width), (w - ox) / k)
            y1 = min(float(self.img.height), (h - oy) / k)
            if x1 > x0 and y1 > y0:
                crop = self.img.crop((int(x0), int(y0), int(np.ceil(x1)), int(np.ceil(y1))))
                tw = max(1, int(round(crop.width * k)))
                th = max(1, int(round(crop.height * k)))
                im = crop.resize((tw, th), Image.NEAREST if k > 2.0 else Image.BILINEAR)
                self._photo = ImageTk.PhotoImage(im)
                c.create_image(int(ox + int(x0) * k), int(oy + int(y0) * k), image=self._photo, anchor="nw")
            for x, y, text, col in self.points:
                sx, sy = ox + x * self.scale * k, oy + y * self.scale * k
                c.create_oval(sx - 4, sy - 4, sx + 4, sy + 4, outline=col, width=2)
                if text:
                    c.create_text(sx + 7, sy - 7, text=text, fill=col, anchor="sw", font=theme.UI_BOLD)
        if self.label:
            c.create_text(12, 10, text=self.label, fill=theme.ACCENT, anchor="nw", font=theme.UI_BOLD)
        if self.sublabel:
            c.create_text(12, 30, text=self.sublabel, fill=theme.MUTED, anchor="nw", font=theme.UI)
        if self.img is None and not self.label:
            c.create_text(w * 0.5, h * 0.5, text="nothing to show yet", fill=theme.MUTED, font=theme.UI)
        self._draw_ring()

    def _draw_ring(self):
        c = self.canvas
        c.delete("ring")
        if self.brush <= 0 or self._ptr is None or self.img is None:
            return
        k, _, _ = self._view()
        r = self.brush * self.scale * k
        x, y = self._ptr
        c.create_oval(x - r, y - r, x + r, y + r, outline=theme.ACCENT2, tags="ring")
