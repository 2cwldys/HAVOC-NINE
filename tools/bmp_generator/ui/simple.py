"""The window: a picture of a character in, the textures of a TS playermodel out.

Add the picture (an image generator's, the character from several sides on a flat background, or several pictures). The figures
are cut out and each is shown with the side it is taken for (front, left, back, ...): change one, or 'skip' it. MAKE THE TEXTURES
lays the figures onto the stock TS playermodel (core/stock.py: the TS skeleton every TS playermodel shares) -- each enlarged a
little first when 'upscale' is on, the model posed like the picture, each figure fitted to the model's outline and bent to it, the
head pinned (top of the head, temples, chin) -- paints its textures and checks them against the picture (the look check).

Placing by hand, per view (the bend and the pins move with it):
  on the picture      drag: move the model's outline over the figure; wheel: size; right drag: turn
  on the TS model     drag: move the texture on the model; wheel: size it; right drag: turn it;
                      Ctrl + drag: move only the spot under the mouse (a pin: the head, a hand), the rest stays
The model shows the move at once and is painted properly when you let go. REPAIR AGAIN runs the self-repair from where the views
are now; 'show what does not match' tints red the parts of the textures that differ from the picture. SAVE THE TEXTURES writes
NAME_<texture>.bmp for every texture of the model and NAME_bmpgen.mdl, the model wearing them.

Every heavy step runs in a separate process (core/procjob.py), so the window never waits. The older window with every option is
ui/app.py (h9bmpgen.py --advanced). ASCII only.
"""
from __future__ import annotations

import math
import os
import queue
import traceback
from pathlib import Path

import tkinter as tk
from tkinter import filedialog, messagebox, ttk

import numpy as np
from PIL import Image, ImageTk

from core import fit as F
from core import procjob as PJ
from core import sheet as SH
from core import stock as ST
from ui import theme

TITLE = "H9 BMP Generator"
SIDES = list(SH.ORDER) + ["skip"]
CANVAS_BG = "#120618"
BAD_SHARE = 0.4          # a texel is shown as not matching when this share of the picture pixels on it differ


def photo(arr: np.ndarray, w: int, h: int):
    """A PhotoImage of a picture fitted inside w x h, and the scale used."""
    im = Image.fromarray(np.ascontiguousarray(arr.astype(np.uint8)))
    k = min(w / float(im.width), h / float(im.height))
    if abs(k - 1.0) > 1e-3:
        im = im.resize((max(1, int(im.width * k)), max(1, int(im.height * k))), Image.LANCZOS)
    return ImageTk.PhotoImage(im), k


def sim_mats(f):
    """The fit's similarity in row form: [X Y] = [x y] @ S + t."""
    c, sn = math.cos(math.radians(f.theta)), math.sin(math.radians(f.theta))
    return f.s * np.array([[c, sn], [sn, -c]]), np.array([f.tx, f.ty], dtype=np.float64)


def transform(f, change):
    """Runs change() on the fit's similarity and moves its bend and its pins (landmarks) with it, so placing a view by hand keeps
    them: the change is the picture-space similarity q -> q @ A + t, and the bend (a thin plate spline over picture points) is
    carried through it exactly."""
    S1, t1 = sim_mats(f)
    change()
    S2, t2 = sim_mats(f)
    A = np.linalg.solve(S1, S2)
    t = t2 - t1 @ A
    if f.tps is not None:
        T = f.tps
        r = math.sqrt(abs(float(np.linalg.det(A))))
        M = A / r
        f.tps = F.TPS(T.ctrl @ M, T.a @ M, np.vstack([T.b[:1] @ M, M.T @ T.b[1:] @ M]), T.c @ A + t, T.k * r)
        f._grid = None
    f.landmarks = [tuple(float(v) for v in (np.array(lm[:2], dtype=np.float64) @ A + t)) + tuple(lm[2:]) for lm in f.landmarks]


class App:
    def __init__(self, root: tk.Tk):
        self.root = root
        root.title(TITLE)
        root.geometry("1400x900")
        root.minsize(1000, 680)
        theme.apply(root)
        self.q: queue.Queue = queue.Queue()
        self.busy = False
        self.proc = None
        self.paths: list = []
        self.figs: list = []            # [{"thumb", "label", "source"}]
        self.fig_vars: list = []
        self._thumbs: list = []
        self.sheet: dict | None = None  # the last result of `sheet`
        self.v_name = tk.StringVar(value="character")
        self.v_out = tk.StringVar(value=str(Path.home() / "H9 textures"))
        self.v_up = tk.BooleanVar(value=True)
        self.v_bad = tk.BooleanVar(value=False)
        self.sub = None                 # the stock TS model, posed like the picture
        self.pics: list = []            # [[label, rgb, matte, angle, fit]]
        self.result = None
        self.look = None
        self.cur = 0
        self.v_view = tk.StringVar(value="0")
        self.v_turn = tk.DoubleVar(value=0.0)
        self._drag = None
        self._ov_k = 1.0
        self._mv = None                 # the model view as drawn: (image, tri, bary, k)
        self._redraw_at = 0
        self._repaint_after = None
        self.status = tk.StringVar(value="Add the picture of the character." if ST.present() else
                                   "The stock TS model is missing from model\\gordon.mdl: the textures cannot be made.")
        self._build()
        root.after(80, self._poll)

    # ---- layout ---------------------------------------------------------------------------------------------------------
    def _build(self):
        r = self.root
        top = ttk.Frame(r)
        top.pack(fill="x", padx=12, pady=(10, 4))
        ttk.Label(top, text=TITLE, font=theme.TITLE).pack(side="left")
        ttk.Label(top, text="a picture of a character  ->  the textures of a TS playermodel", style="Muted.TLabel").pack(side="left", padx=16)
        body = ttk.Frame(r)
        body.pack(fill="both", expand=True, padx=12, pady=4)
        side = ttk.Frame(body, width=320)
        side.pack(side="left", fill="y")
        side.pack_propagate(False)
        main = ttk.Frame(body)
        main.pack(side="left", fill="both", expand=True, padx=(10, 0))
        bottom = ttk.Frame(r)
        bottom.pack(fill="x", padx=12, pady=(2, 4))
        self.progress = ttk.Progressbar(bottom, mode="indeterminate", length=180)
        self.progress.pack(side="left")
        ttk.Label(bottom, textvariable=self.status, style="Muted.TLabel").pack(side="left", padx=10)
        self.log_text = tk.Text(r, height=4, bg=theme.SURFACE, fg=theme.MUTED, font=theme.MONO, bd=0, highlightthickness=0)
        self.log_text.pack(fill="x", padx=12, pady=(0, 8))
        self._build_side(side)
        self._build_main(main)

    def _head(self, parent, text):
        ttk.Label(parent, text=text, style="Head.TLabel").pack(anchor="w", pady=(10, 3))

    def _note(self, parent, text):
        ttk.Label(parent, text=text, style="Muted.TLabel", wraplength=300, justify="left").pack(anchor="w", pady=2)

    def _build_side(self, s):
        self._head(s, "1  THE PICTURE")
        self._note(s, "The character from several sides on one flat background colour, or several pictures.")
        f = ttk.Frame(s)
        f.pack(fill="x", pady=4)
        ttk.Button(f, text="Add pictures ...", command=self.add_pictures).pack(side="left")
        ttk.Button(f, text="Clear", command=self.clear_pictures).pack(side="left", padx=6)
        self.lst = tk.Listbox(s, height=3, bg=theme.SURFACE, fg=theme.TEXT, bd=0, highlightthickness=1,
                              highlightbackground=theme.LINE)
        self.lst.pack(fill="x")
        self._head(s, "2  MAKE THE TEXTURES")
        for label, var in (("Name", self.v_name), ("Folder", self.v_out)):
            g = ttk.Frame(s)
            g.pack(fill="x", pady=2)
            ttk.Label(g, text=label, width=7).pack(side="left")
            ttk.Entry(g, textvariable=var).pack(side="left", fill="x", expand=True)
            if label == "Folder":
                ttk.Button(g, text="...", width=3, command=self.pick_folder).pack(side="left", padx=(4, 0))
        ttk.Checkbutton(s, text="Upscale the picture a little (sharper textures)", variable=self.v_up).pack(anchor="w", pady=(4, 0))
        ttk.Button(s, text="MAKE THE TEXTURES", style="Accent.TButton", command=self.make_textures).pack(fill="x", pady=(6, 2))
        self._head(s, "3  CHECK AND ADJUST (optional)")
        self.view_box = ttk.Frame(s)
        self.view_box.pack(fill="x")
        self._note(s, "On the TS model: drag moves the texture, the wheel sizes it, the right button turns it, Ctrl + drag moves "
                      "only the spot you grab (the head, a hand). On the picture: the same for the model's outline.")
        f = ttk.Frame(s)
        f.pack(fill="x", pady=(4, 2))
        ttk.Button(f, text="REPAIR AGAIN", style="Accent.TButton", command=self.repair_again).pack(side="left", fill="x", expand=True)
        f = ttk.Frame(s)
        f.pack(fill="x", pady=2)
        ttk.Button(f, text="Fit by itself", command=self.auto_fit).pack(side="left")
        ttk.Button(f, text="Bend to the outline", command=self.bend_fit).pack(side="left", padx=4)
        ttk.Button(f, text="Drop my pins", command=self.drop_pins).pack(side="left")
        ttk.Checkbutton(s, text="Show what does not match the picture (red)", variable=self.v_bad,
                        command=self.draw_model).pack(anchor="w", pady=(4, 0))
        self._head(s, "4  SAVE")
        ttk.Button(s, text="SAVE THE TEXTURES", style="Accent.TButton", command=self.save_textures).pack(fill="x", pady=(2, 4))
        ttk.Button(s, text="Open the folder", command=self.open_folder).pack(fill="x")
        self._note(s, "NAME_<texture>.bmp for every texture of the model (8 bit, its own sizes), and NAME_bmpgen.mdl wearing them.")

    def _build_main(self, m):
        ttk.Label(m, text="THE FIGURES: the side each one is taken for (change it, or 'skip' to leave it out)",
                  style="Head.TLabel").pack(anchor="w")
        self.fig_canvas = tk.Canvas(m, height=250, bg=CANVAS_BG, highlightthickness=0)
        self.fig_canvas.pack(fill="x", pady=(4, 8))
        self.fig_row = ttk.Frame(self.fig_canvas)
        self.fig_canvas.create_window(0, 0, window=self.fig_row, anchor="nw")
        row = ttk.Frame(m)
        row.pack(fill="both", expand=True)
        left = ttk.Frame(row)
        left.pack(side="left", fill="both", expand=True)
        right = ttk.Frame(row)
        right.pack(side="left", fill="both", expand=True, padx=(8, 0))
        ttk.Label(left, text="THE VIEW AND THE MODEL'S OUTLINE", style="Head.TLabel").pack(anchor="w")
        self.place_canvas = tk.Canvas(left, bg=CANVAS_BG, highlightthickness=0, cursor="fleur")
        self.place_canvas.pack(fill="both", expand=True)
        hr = ttk.Frame(right)
        hr.pack(fill="x")
        ttk.Label(hr, text="THE TS MODEL, PAINTED", style="Head.TLabel").pack(side="left")
        ttk.Scale(hr, from_=0, to=360, variable=self.v_turn, command=lambda v: self.draw_model()).pack(side="right", fill="x",
                                                                                                    expand=True, padx=(12, 0))
        ttk.Label(hr, text="turn", style="Muted.TLabel").pack(side="right")
        self.model_canvas = tk.Canvas(right, bg=CANVAS_BG, highlightthickness=0, cursor="hand2")
        self.model_canvas.pack(fill="both", expand=True)
        pc = self.place_canvas
        pc.bind("<ButtonPress-1>", lambda e: self._press(e, "move", "picture"))
        pc.bind("<B1-Motion>", self._motion)
        pc.bind("<ButtonRelease-1>", self._release)
        pc.bind("<ButtonPress-3>", lambda e: self._press(e, "turn", "picture"))
        pc.bind("<B3-Motion>", self._motion)
        pc.bind("<ButtonRelease-3>", self._release)
        pc.bind("<MouseWheel>", lambda e: self._wheel(e, "picture"))
        pc.bind("<Configure>", lambda e: self.draw_place())
        mc = self.model_canvas
        mc.bind("<ButtonPress-1>", lambda e: self._press(e, "move", "model"))
        mc.bind("<Control-ButtonPress-1>", lambda e: self._press(e, "pin", "model"))
        mc.bind("<B1-Motion>", self._motion)
        mc.bind("<ButtonRelease-1>", self._release)
        mc.bind("<ButtonPress-3>", lambda e: self._press(e, "turn", "model"))
        mc.bind("<B3-Motion>", self._motion)
        mc.bind("<ButtonRelease-3>", self._release)
        mc.bind("<MouseWheel>", lambda e: self._wheel(e, "model"))
        mc.bind("<Configure>", lambda e: self.draw_model())

    # ---- jobs -----------------------------------------------------------------------------------------------------------
    def log(self, text):
        self.log_text.insert("end", str(text) + "\n")
        self.log_text.see("end")

    def run(self, name, args, done, what):
        if self.busy:
            messagebox.showinfo(TITLE, "Wait for the job that is running.")
            return
        self.busy = True
        self.progress.start(12)
        self.status.set(what)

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
                elif m[0] == "done":
                    self.busy = False
                    self.progress.stop()
                    try:
                        m[1](m[2])
                    except Exception:  # noqa: BLE001
                        self.log(traceback.format_exc())
                else:
                    self.busy = False
                    self.progress.stop()
                    self.status.set("That did not work: " + m[1])
                    self.log("ERROR: %s\n%s" % (m[1], m[2]))
        except queue.Empty:
            pass
        self.root.after(80, self._poll)

    # ---- the picture ----------------------------------------------------------------------------------------------------
    def add_pictures(self):
        ps = filedialog.askopenfilenames(title="Pictures of the character",
                                         filetypes=[("Pictures", "*.png *.jpg *.jpeg *.webp *.bmp *.tga"), ("All files", "*.*")])
        if not ps:
            return
        for p in ps:
            self.paths.append(p)
            self.lst.insert("end", os.path.basename(p))
        if self.v_name.get() in ("", "character"):
            self.v_name.set(os.path.splitext(os.path.basename(ps[0]))[0])
        self.find_figures()

    def clear_pictures(self):
        self.paths, self.figs = [], []
        self.lst.delete(0, "end")
        self.show_figures()

    def find_figures(self):
        def done(figs):
            self.figs = figs
            self.show_figures()
            self.status.set("%d figures found. Check the side under each, then MAKE THE TEXTURES." % len(figs))
        self.run("figures", (list(self.paths),), done, "Finding the figures ...")

    def show_figures(self):
        for w in self.fig_row.winfo_children():
            w.destroy()
        self.fig_vars, self._thumbs = [], []
        for f in self.figs:
            box = ttk.Frame(self.fig_row)
            box.pack(side="left", padx=6, pady=6)
            ph, _ = photo(f["thumb"], 180, 190)
            self._thumbs.append(ph)
            tk.Label(box, image=ph, bg=CANVAS_BG).pack()
            v = tk.StringVar(value=f["label"].rstrip("0123456789"))
            ttk.Combobox(box, textvariable=v, values=SIDES, state="readonly", width=12).pack(pady=(4, 0))
            self.fig_vars.append(v)
        self.fig_row.update_idletasks()
        self.fig_canvas.configure(scrollregion=self.fig_canvas.bbox("all"))

    def pick_folder(self):
        d = filedialog.askdirectory(initialdir=self.v_out.get() or str(Path.home()))
        if d:
            self.v_out.set(d)

    def open_folder(self):
        d = self.v_out.get()
        if os.path.isdir(d) and hasattr(os, "startfile"):
            os.startfile(d)

    # ---- make -----------------------------------------------------------------------------------------------------------
    def _sides(self):
        views = [v.get() for v in self.fig_vars] or None
        if views:
            seen = {}
            for i, label in enumerate(views):
                if label == "skip":
                    continue
                seen[label] = seen.get(label, 0) + 1
                if seen[label] > 1:
                    views[i] = "%s%d" % (label, seen[label])
        return views

    def make_textures(self):
        if not self.paths:
            messagebox.showinfo(TITLE, "Add the picture first.")
            return
        if not ST.present():
            messagebox.showerror(TITLE, "The stock TS model is missing from model\\gordon.mdl.")
            return
        views = self._sides()

        def placed(r):
            self.sub, pics, self.result, self.look = r
            self.pics = [list(p) for p in pics]
            self.cur = 0
            self.make_view_buttons()
            self.v_turn.set(self.pics[0][3] if self.pics else 0.0)
            self.draw_place()
            self.draw_model()
            self.status.set("Done (%s). Adjust a view if it sits wrong, then SAVE THE TEXTURES." % self._look_words())

        def sheeted(r):
            self.sheet = r
            self.run("textures", (list(self.paths), views, bool(self.v_up.get())), placed,
                     "Laying the figures onto the TS model (a minute or two) ...")

        self.run("sheet", (list(self.paths), self.v_out.get(), self.v_name.get() or "character", 512, views, False, False),
                 sheeted, "Cutting out the figures ...")

    def _look_words(self):
        if not self.look:
            return "no look check"
        return "against the picture: head %.0f%% off, body %.0f%% off" % (100 * self.look["head"]["bad"], 100 * self.look["body"]["bad"])

    def make_view_buttons(self):
        for w in self.view_box.winfo_children():
            w.destroy()
        self.v_view.set("0")
        for i, p in enumerate(self.pics):
            ttk.Radiobutton(self.view_box, text=p[0], value=str(i), variable=self.v_view,
                            command=lambda i=i: self.select_view(i)).pack(anchor="w")

    def select_view(self, i):
        self.cur = i
        self.v_turn.set(self.pics[i][3])
        self.draw_place()
        self.draw_model()

    def _fit(self):
        return self.pics[self.cur][4] if self.pics else None

    # ---- drawing --------------------------------------------------------------------------------------------------------
    def draw_place(self):
        c = self.place_canvas
        c.delete("all")
        if not self.pics or self.sub is None:
            c.create_text(20, 20, anchor="nw", fill=theme.MUTED, text="Each view on the TS model's outline shows here.")
            return
        label, rgb, m, angle, f = self.pics[self.cur]
        img = F.overlay(rgb, m, self.sub.preview[0], f, max_side=720)
        ph, k = photo(img, max(50, c.winfo_width() - 10), max(50, c.winfo_height() - 10))
        oh, ow = img.shape[:2]
        H, W = m.shape
        self._ov_k = (ow / float(W)) * k   # canvas pixels per picture pixel
        self._place_photo = ph
        c.create_image(5, 5, anchor="nw", image=ph)

    def _textures(self):
        over = {t.slot: t.rgb for t in self.result.textures} if self.result is not None else None
        texs = self.sub.textures_rgb(over)
        if self.v_bad.get() and self.look:
            texs = list(texs)
            for si, (px, bad) in self.look["texels"].items():
                if si >= len(texs) or px.shape != texs[si].shape[:2]:
                    continue
                mask = (px >= 2) & (bad > BAD_SHARE * px)
                if mask.any():
                    t = texs[si].astype(np.float32)
                    t[mask] = t[mask] * 0.35 + np.array([255.0, 40.0, 40.0]) * 0.65
                    texs[si] = t.astype(np.uint8)
        return texs

    def draw_model(self):
        c = self.model_canvas
        c.delete("all")
        if self.sub is None:
            self._mv = None
            c.create_text(20, 20, anchor="nw", fill=theme.MUTED, text="The TS model wearing the textures shows here.")
            return
        w, h = max(80, c.winfo_width() - 10), max(80, c.winfo_height() - 10)
        P = self.sub.preview
        img, tri, bary, mp = F.model_view(P[0], P[1], float(self.v_turn.get()), w, h, P[2], P[3], self._textures())
        self._mv = (img, tri, bary, mp[0])
        self._show_model(img)

    def _show_model(self, img):
        c = self.model_canvas
        c.delete("all")
        ph, _ = photo(img, img.shape[1], img.shape[0])
        self._model_photo = ph
        c.create_image(5, 5, anchor="nw", image=ph)

    def _at_view(self):
        return self.pics and abs(((float(self.v_turn.get()) - self.pics[self.cur][3]) + 180.0) % 360.0 - 180.0) < 1.0

    def _live_model(self):
        """The model as drawn, with the view being placed projected straight onto it (shown while a view is moved)."""
        if self._mv is None or not self._at_view():
            return
        img, tri, bary, _ = self._mv
        label, rgb, m, angle, f = self.pics[self.cur]
        vis = tri >= 0
        if not vis.any():
            return
        Pp = np.einsum("pk,pkc->pc", bary[vis].astype(np.float64), self.sub.preview[0][tri[vis]].astype(np.float64))
        X, Y = f.forward(Pp)
        H, W = m.shape
        xi = np.round(X).astype(np.int64)
        yi = np.round(Y).astype(np.int64)
        ok = (xi >= 0) & (xi < W) & (yi >= 0) & (yi < H)
        ok[ok] = m[yi[ok], xi[ok]] > 0.5
        out = img.copy()
        part = out[vis]
        part[ok] = rgb[yi[ok], xi[ok]]
        out[vis] = part
        self._show_model(out)

    # ---- placing by hand ------------------------------------------------------------------------------------------------
    def _centre(self, f):
        cen = self.sub.preview[0].reshape(-1, 3).mean(axis=0)[None, :]
        X, Y = f.forward(cen, with_warp=False)
        return float(X[0]), float(Y[0])

    def _about_centre(self, f, change):
        def step():
            X, Y = self._centre(f)
            change()
            X2, Y2 = self._centre(f)
            f.tx += X - X2
            f.ty += Y - Y2
        transform(f, step)

    def _model_point(self, ex, ey):
        """The model point (x, y, z) under a point of the model canvas, or None."""
        if self._mv is None:
            return None
        img, tri, bary, _ = self._mv
        x, y = int(ex) - 5, int(ey) - 5
        if not (0 <= y < tri.shape[0] and 0 <= x < tri.shape[1]) or tri[y, x] < 0:
            return None
        return bary[y, x].astype(np.float64) @ self.sub.preview[0][tri[y, x]].astype(np.float64)

    def _press(self, e, mode, where):
        if not self.pics:
            return
        if where == "model" and not self._at_view():
            # the texture of a view is placed while the model is seen from that view's side
            self.v_turn.set(self.pics[self.cur][3])
            self.draw_model()
        p0 = self._model_point(e.x, e.y) if mode == "pin" else None
        if mode == "pin" and p0 is None:
            self.status.set("Ctrl + drag from a spot on the model.")
            return
        self._drag = (mode, where, e.x, e.y, e.x, e.y, p0)

    def _motion(self, e):
        if not self._drag or not self.pics:
            return
        mode, where, x0, y0, sx, sy, p0 = self._drag
        f = self._fit()
        if mode == "pin":
            self._live_model()
            self.model_canvas.create_line(sx, sy, e.x, e.y, fill=theme.ACCENT, width=2, arrow="last")
            self._drag = (mode, where, e.x, e.y, sx, sy, p0)
            return
        dx, dy = e.x - x0, e.y - y0
        if where == "picture":
            if mode == "move":
                transform(f, lambda: (setattr(f, "tx", f.tx + dx / self._ov_k), setattr(f, "ty", f.ty + dy / self._ov_k)))
            else:
                self._about_centre(f, lambda: setattr(f, "theta", f.theta + dx * 0.25))
        else:
            k = self._mv[3] if self._mv else 1.0
            if mode == "move":
                S, _ = sim_mats(f)
                d = np.array([dx / k, -dy / k]) @ S
                transform(f, lambda: (setattr(f, "tx", f.tx - d[0]), setattr(f, "ty", f.ty - d[1])))
            else:
                self._about_centre(f, lambda: setattr(f, "theta", f.theta - dx * 0.25))
        self._drag = (mode, where, e.x, e.y, sx, sy, p0)
        self._redraw_soon()

    def _wheel(self, e, where):
        if not self.pics:
            return
        f = self._fit()
        k = 1.04 if e.delta > 0 else 1.0 / 1.04
        if where == "model":
            k = 1.0 / k          # a bigger texture on the model is fewer picture pixels per model unit
        self._about_centre(f, lambda: setattr(f, "s", f.s * k))
        self._redraw_soon()
        self._repaint_soon()

    def _release(self, e):
        if not self._drag:
            return
        mode, where, x0, y0, sx, sy, p0 = self._drag
        self._drag = None
        if mode == "pin":
            self._pin(p0, e.x - sx, e.y - sy)
            return
        self.draw_place()
        self._repaint_soon()

    def _pin(self, p0, dx, dy):
        """The spot of the model at p0 shows the picture from where the drag says: a landmark, and the bend made again with it."""
        if abs(dx) + abs(dy) < 2:
            self.draw_model()
            return
        label, rgb, m, angle, f = self.pics[self.cur]
        k = self._mv[3] if self._mv else 1.0
        S, _ = sim_mats(f)
        d = np.array([dx / k, -dy / k]) @ S
        X, Y = f.forward(p0[None, :])
        near = 0.04 * float(self.sub.height or 1.0)
        lms = [lm for lm in f.landmarks if np.linalg.norm(np.array(lm[2:5]) - p0) > near]
        lms.append((float(X[0] - d[0]), float(Y[0] - d[1]), float(p0[0]), float(p0[1]), float(p0[2])))

        def done(f2):
            self.pics[self.cur][4] = f2
            self.draw_place()
            self.repaint()

        self.run("refine_bend", (self.sub.preview[0], m, f, lms), done, "Moving that spot of %s ..." % label)

    def _redraw_soon(self):
        if not self._redraw_at:
            self._redraw_at = self.root.after(50, self._redraw_now)

    def _redraw_now(self):
        self._redraw_at = 0
        self.draw_place()
        self._live_model()

    def _repaint_soon(self):
        if self._repaint_after:
            self.root.after_cancel(self._repaint_after)
        self._repaint_after = self.root.after(500, self.repaint)

    def repaint(self):
        self._repaint_after = None
        if self.sub is None or not self.pics:
            return
        if self.busy:
            self._repaint_soon()
            return

        def done(r):
            self.result, self.look = r
            self.draw_model()
            self.status.set("Painted again (%s)." % self._look_words())

        self.run("paint", (self.sub, [tuple(p) for p in self.pics]), done, "Painting the model ...")

    def repair_again(self):
        if self.sub is None or not self.pics:
            messagebox.showinfo(TITLE, "Make the textures first.")
            return

        def done(r):
            fits, self.result, self.look = r
            for p, f in zip(self.pics, fits):
                p[4] = f
            self.draw_place()
            self.draw_model()
            self.status.set("Repaired (%s)." % self._look_words())

        self.run("repair", (self.sub, [tuple(p) for p in self.pics]), done, "Repairing the fit from where the views are now ...")

    def auto_fit(self):
        if not self.pics:
            return
        label, rgb, m, angle, f = self.pics[self.cur]

        def done(fits):
            self.pics[self.cur][4] = fits[0]
            self.draw_place()
            self.repaint()

        self.run("fit_all", (self.sub.preview[0], [(m, angle, None, list(f.landmarks))], True), done, "Fitting %s ..." % label)

    def bend_fit(self):
        if not self.pics:
            return
        label, rgb, m, angle, f = self.pics[self.cur]

        def done(f2):
            self.pics[self.cur][4] = f2
            self.draw_place()
            self.repaint()

        self.run("refine_bend", (self.sub.preview[0], m, f, list(f.landmarks)), done, "Bending %s to the outline ..." % label)

    def drop_pins(self):
        if not self.pics:
            return
        label, rgb, m, angle, f = self.pics[self.cur]

        def done(f2):
            self.pics[self.cur][4] = f2
            self.draw_place()
            self.repaint()

        self.run("refine_bend", (self.sub.preview[0], m, f, []), done, "Dropping the pins of %s ..." % label)

    def save_textures(self):
        if self.result is None:
            messagebox.showinfo(TITLE, "Make the textures first.")
            return
        pics = [(p[0], p[1], p[2], p[4]) for p in self.pics]

        def done(written):
            self.status.set("Saved %d files to %s" % (len(written), self.v_out.get()))

        self.run("save", (self.sub, self.result, pics, self.v_out.get(), self.v_name.get() or None, [], True, False, False), done,
                 "Saving ...")


def run():
    root = tk.Tk()
    App(root)
    root.mainloop()
