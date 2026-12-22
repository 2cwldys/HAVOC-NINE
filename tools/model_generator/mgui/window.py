"""The H9 Model Generator's window: one screen, numbered steps, a big preview; the heavy work in a process of its own at
below-normal priority, so the window stays responsive.

  1  PICTURES     the pictures of the character (one sheet with several sides, or several pictures), the sides, a name
  2  PARTS        the part outlines over each view (h9modelgen parts): correct them with the brush (pick a part, paint)
  3  MAKE         the whole make (h9modelgen make --parts with your corrections); the self-repair and the checks run by
                  themselves, the failed checks shown plainly
  4  THE MODEL    the made model from six sides, and its walk, run, crouch walk and idle, played frame by frame
  5  TEXTURE      the Texture editor (the H9 Playermodel Maker's, in a process of its own); the edited picture is put in
                  the .mdl
  6  SAVE         the .mdl into the game (models\\player\\NAME\\NAME.mdl)
ASCII only.
"""
from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

import numpy as np
from PIL import Image, ImageTk

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TITLE = "H9 Model Generator"
BG, SURFACE, TEXT, MUTED, ACCENT, GOOD, BAD = "#15121b", "#1f1b27", "#e8e4ef", "#9a93a8", "#b04ad8", "#5fd38d", "#ff6b6b"
STRIPS = (("walk", "Walk"), ("run", "Run"), ("crouchwalk", "Crouch walk"), ("idle", "Idle"))


def parts_table():
    sys.path.insert(0, HERE)
    from mg import parts as PT
    return PT.PARTS[1:], PT.PART_COLOURS


def child_cmd(args):
    """The command line of a child job: this tool's own Python (its .venv) and h9modelgen.py, or the built program."""
    if getattr(sys, "frozen", False):
        return [sys.executable] + args
    return [sys.executable, os.path.join(HERE, "h9modelgen.py")] + args


def popen(args, cwd=None):
    flags = 0
    if os.name == "nt":
        flags = getattr(subprocess, "CREATE_NO_WINDOW", 0) | getattr(subprocess, "BELOW_NORMAL_PRIORITY_CLASS", 0)
    env = dict(os.environ, OMP_NUM_THREADS="4", MKL_NUM_THREADS="4", OPENBLAS_NUM_THREADS="4", PYTHONUNBUFFERED="1")
    return subprocess.Popen(args, cwd=cwd or HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8",
                            errors="replace", creationflags=flags, env=env)


class Window:
    def __init__(self, root):
        self.root = root
        root.title(TITLE)
        root.configure(bg=BG)
        root.geometry("1280x860")
        root.minsize(1000, 700)
        st = ttk.Style(root)
        try:
            st.theme_use("clam")
        except tk.TclError:
            pass
        st.configure(".", background=BG, foreground=TEXT, fieldbackground=SURFACE)
        st.configure("Head.TLabel", font=("Segoe UI", 11, "bold"), foreground=ACCENT)
        st.configure("Muted.TLabel", foreground=MUTED)
        st.configure("Accent.TButton", font=("Segoe UI", 10, "bold"))
        self.pictures = []
        self.v_views = tk.StringVar()
        self.v_name = tk.StringVar(value="mymodel")
        self.v_out = tk.StringVar(value=os.path.join(os.path.expanduser("~"), "H9 models"))
        self.v_game = tk.StringVar()
        self.v_polish = tk.StringVar(value="0")
        self.v_focus = tk.StringVar()
        self.v_agent = tk.BooleanVar(value=False)
        self.v_part = tk.StringVar()
        self.v_brush = tk.IntVar(value=8)
        self.v_view = tk.StringVar()
        self.v_show = tk.StringVar(value="parts")
        self.status = tk.StringVar(value="Add the pictures in 1, then find the parts in 2 or make the model in 3.")
        self.job = None
        self.part_names, self.part_colours = parts_table()
        self.v_part.set(self.part_names[3] if len(self.part_names) > 3 else self.part_names[0])
        self.edit = {}            # view tag -> (h, w) int8 part map being corrected
        self.base = {}            # view tag -> the view's picture (h, w, 3)
        self.anim = None
        self._build()

    # ---- paths ------------------------------------------------------------------------------------------------------
    def folder(self):
        return os.path.join(self.v_out.get(), self.name())

    def name(self):
        n = "".join(ch if ch.isalnum() or ch in "-_" else "_" for ch in self.v_name.get().strip())[:40]
        return n or "mymodel"

    def parts_dir(self):
        return os.path.join(self.folder(), "parts_edit")

    # ---- layout ---------------------------------------------------------------------------------------------------------
    def _section(self, parent, text):
        ttk.Label(parent, text=text, style="Head.TLabel").pack(anchor="w", pady=(10, 2))

    def _build(self):
        r = self.root
        left = ttk.Frame(r, width=380)
        left.pack(side="left", fill="y", padx=(10, 6), pady=8)
        left.pack_propagate(False)
        right = ttk.Frame(r)
        right.pack(side="left", fill="both", expand=True, padx=(0, 10), pady=8)

        self._section(left, "1  PICTURES")
        self.lst = tk.Listbox(left, height=4, bg=SURFACE, fg=TEXT, bd=0, highlightthickness=0)
        self.lst.pack(fill="x")
        row = ttk.Frame(left)
        row.pack(fill="x", pady=2)
        ttk.Button(row, text="Add pictures ...", command=self.add_pictures).pack(side="left")
        ttk.Button(row, text="Remove", command=self.remove_picture).pack(side="left", padx=4)
        for label, var in (("Sides", self.v_views), ("Name", self.v_name), ("Folder", self.v_out)):
            f = ttk.Frame(left)
            f.pack(fill="x", pady=1)
            ttk.Label(f, text=label, width=7).pack(side="left")
            ttk.Entry(f, textvariable=var).pack(side="left", fill="x", expand=True)
        ttk.Label(left, text="Sides in reading order, e.g. front,front-right,right,back,back-right (empty: guessed).",
                  style="Muted.TLabel", wraplength=360).pack(anchor="w")
        for label, var in (("Polish", self.v_polish), ("Focus", self.v_focus)):
            f = ttk.Frame(left)
            f.pack(fill="x", pady=1)
            ttk.Label(f, text=label, width=7).pack(side="left")
            ttk.Entry(f, textvariable=var).pack(side="left", fill="x", expand=True)
        ttk.Label(left, text="Polish: minutes of extra local mending after the make (0: none; no network, no tokens). "
                  "Focus: animations to mend for, e.g. walk,run,crouch.", style="Muted.TLabel", wraplength=360).pack(anchor="w")

        self._section(left, "2  PARTS")
        ttk.Button(left, text="Find the parts", command=self.find_parts).pack(fill="x")
        f = ttk.Frame(left)
        f.pack(fill="x", pady=2)
        ttk.Label(f, text="View", width=7).pack(side="left")
        self.cb_view = ttk.Combobox(f, textvariable=self.v_view, state="readonly")
        self.cb_view.pack(side="left", fill="x", expand=True)
        self.cb_view.bind("<<ComboboxSelected>>", lambda e: self.show_parts())
        pal = ttk.Frame(left)
        pal.pack(fill="x", pady=2)
        for i, p in enumerate(self.part_names):
            c = "#%02x%02x%02x" % self.part_colours[p]
            b = tk.Radiobutton(pal, text=p, value=p, variable=self.v_part, indicatoron=False, bg=c, selectcolor=c,
                               fg="#000000", width=8, relief="raised")
            b.grid(row=i // 4, column=i % 4, padx=1, pady=1, sticky="we")
        f = ttk.Frame(left)
        f.pack(fill="x")
        ttk.Label(f, text="Brush", width=7).pack(side="left")
        ttk.Scale(f, from_=2, to=40, variable=self.v_brush).pack(side="left", fill="x", expand=True)
        ttk.Label(left, text="Paint on the view (left button) with the part chosen; right button: no part. Your corrections are "
                             "kept and used by MAKE.", style="Muted.TLabel", wraplength=360).pack(anchor="w")

        self._section(left, "3  MAKE")
        ttk.Button(left, text="MAKE THE PLAYERMODEL", style="Accent.TButton", command=self.make).pack(fill="x")
        row = ttk.Frame(left)
        row.pack(fill="x", pady=(3, 0))
        ttk.Button(row, text="Repair it again", command=self.repair).pack(side="left")
        from mg import agent
        why = agent.status()
        self.cb_agent = ttk.Checkbutton(row, text="the small AI helper chooses the repairs", variable=self.v_agent, state="disabled" if why else "normal")
        self.cb_agent.pack(side="left", padx=6)
        if why:
            ttk.Label(left, text="Helper: " + why + ". Everything works without it.", style="Muted.TLabel", wraplength=360).pack(anchor="w")
        self.lbl_checks = tk.Label(left, text="", bg=BG, fg=MUTED, wraplength=360, justify="left", anchor="w")
        self.lbl_checks.pack(fill="x", pady=2)
        self.lbl_back = tk.Label(left, text="", bg=BG, fg=MUTED, wraplength=360, justify="left", anchor="w")
        self.lbl_back.pack(fill="x", pady=2)

        self._section(left, "4  THE MODEL   5  TEXTURE   6  SAVE")
        row = ttk.Frame(left)
        row.pack(fill="x")
        ttk.Button(row, text="Six sides", command=lambda: self.show_model("sides")).pack(side="left")
        for key, text in STRIPS:
            ttk.Button(row, text=text, command=lambda k=key: self.show_model(k)).pack(side="left", padx=1)
        ttk.Button(left, text="Texture editor ...", command=self.texture).pack(fill="x", pady=(4, 0))
        f = ttk.Frame(left)
        f.pack(fill="x", pady=(4, 0))
        ttk.Label(f, text="Game", width=7).pack(side="left")
        ttk.Entry(f, textvariable=self.v_game).pack(side="left", fill="x", expand=True)
        ttk.Button(f, text="...", width=3, command=self.pick_game).pack(side="left")
        ttk.Button(left, text="Put it in the game", command=self.install).pack(fill="x", pady=2)

        self.log = tk.Text(left, height=8, bg=SURFACE, fg=MUTED, bd=0, wrap="word", font=("Consolas", 8))
        self.log.pack(side="bottom", fill="x")
        ttk.Label(left, textvariable=self.status, style="Muted.TLabel", wraplength=360).pack(side="bottom", fill="x")

        self.canvas = tk.Canvas(right, bg="#202028", highlightthickness=0)
        self.canvas.pack(fill="both", expand=True)
        self.canvas.bind("<B1-Motion>", lambda e: self.paint(e, True))
        self.canvas.bind("<Button-1>", lambda e: self.paint(e, True))
        self.canvas.bind("<B3-Motion>", lambda e: self.paint(e, False))
        self.canvas.bind("<Button-3>", lambda e: self.paint(e, False))
        self.canvas.bind("<ButtonRelease-1>", lambda e: self.save_edit())
        self.canvas.bind("<ButtonRelease-3>", lambda e: self.save_edit())
        self.canvas.bind("<Configure>", lambda e: self.redraw())
        self._img = None
        self._scale = 1.0

    # ---- 1 ------------------------------------------------------------------------------------------------------------
    def add_pictures(self):
        for p in filedialog.askopenfilenames(title="The pictures", filetypes=[("Pictures", "*.png *.jpg *.jpeg *.webp *.bmp"),
                                                                              ("All", "*.*")]):
            self.pictures.append(p)
            self.lst.insert("end", os.path.basename(p))
            if self.v_name.get() == "mymodel":
                self.v_name.set(os.path.splitext(os.path.basename(p))[0])

    def remove_picture(self):
        for i in reversed(self.lst.curselection()):
            self.lst.delete(i)
            del self.pictures[i]

    def common(self):
        a = list(self.pictures) + ["--out", self.folder(), "--name", self.name()]
        if self.v_views.get().strip():
            a += ["--views", self.v_views.get().strip()]
        return a

    # ---- jobs ---------------------------------------------------------------------------------------------------------
    def run_job(self, args, done, pictures=True):
        if self.job is not None:
            messagebox.showinfo(TITLE, "A job is running; wait for it to finish.")
            return
        if pictures and not self.pictures:
            messagebox.showinfo(TITLE, "Add the pictures first (1).")
            return
        os.makedirs(self.folder(), exist_ok=True)
        self.log.delete("1.0", "end")
        p = popen(child_cmd(args))
        self.job = p
        lines = []

        def reader():
            for line in p.stdout:
                lines.append(line.rstrip("\n"))
                self.root.after(0, self._log_line, line)
            p.wait()
            self.root.after(0, finish)

        def finish():
            self.job = None
            done(p.returncode, lines)
        threading.Thread(target=reader, daemon=True).start()

    def _log_line(self, line):
        self.log.insert("end", line)
        self.log.see("end")
        if line.strip():
            self.status.set(line.strip()[:160])

    # ---- 2 ------------------------------------------------------------------------------------------------------------
    def find_parts(self):
        self.status.set("Finding the parts ... (a minute or two)")
        self.run_job(["parts"] + self.common(), self._parts_done)

    def _parts_done(self, code, lines):
        if code != 0:
            self.status.set("Finding the parts failed (see the log).")
            return
        self.load_parts()
        self.status.set("The parts are outlined. Correct them with the brush if they are wrong, then MAKE.")

    def load_parts(self):
        f = self.folder()
        tags = sorted(n[len(self.name()) + 7:-4] for n in os.listdir(f)
                      if n.startswith(self.name() + "_parts_") and not n.startswith(self.name() + "_parts_overlay_") and n.endswith(".png"))
        cols = np.array([self.part_colours[p] for p in ("none",) + tuple(self.part_names)], dtype=np.float64)
        for t in tags:
            edited = os.path.join(self.parts_dir(), "%s_parts_%s.png" % (self.name(), t))
            src = edited if os.path.isfile(edited) else os.path.join(f, "%s_parts_%s.png" % (self.name(), t))
            img = np.asarray(Image.open(src).convert("RGB"), dtype=np.float64)
            d = ((img[:, :, None, :] - cols[None, None]) ** 2).sum(axis=3)
            self.edit[t] = np.argmin(d, axis=2).astype(np.int8)
            vw = os.path.join(f, "%s_view_%s.png" % (self.name(), t))
            self.base[t] = np.asarray(Image.open(vw).convert("RGB")) if os.path.isfile(vw) else (img * 0).astype(np.uint8)
        self.cb_view["values"] = tags
        if tags:
            self.v_view.set(tags[0])
            self.v_show.set("parts")
            self.show_parts()

    def show_parts(self):
        self.v_show.set("parts")
        self.redraw()

    def paint(self, e, on):
        if self.v_show.get() != "parts" or self.v_view.get() not in self.edit:
            return
        lab = self.edit[self.v_view.get()]
        x, y = (e.x - self._ox) / self._scale, (e.y - self._oy) / self._scale
        r = max(1, int(self.v_brush.get()))
        h, w = lab.shape
        yy, xx = np.ogrid[:h, :w]
        m = (xx - x) ** 2 + (yy - y) ** 2 <= r * r
        k = (list(("none",) + tuple(self.part_names)).index(self.v_part.get())) if on else 0
        lab[m] = k
        self.redraw()

    def save_edit(self):
        t = self.v_view.get()
        if t not in self.edit:
            return
        os.makedirs(self.parts_dir(), exist_ok=True)
        cols = np.array([self.part_colours[p] for p in ("none",) + tuple(self.part_names)], dtype=np.uint8)
        Image.fromarray(cols[self.edit[t]]).save(os.path.join(self.parts_dir(), "%s_parts_%s.png" % (self.name(), t)))

    # ---- 3 ------------------------------------------------------------------------------------------------------------
    def make(self):
        args = ["make"] + self.common()
        if os.path.isdir(self.parts_dir()):
            args += ["--parts", self.parts_dir()]
        if self.v_game.get().strip():
            args += ["--game", self.v_game.get().strip()]
        try:
            if float(self.v_polish.get().strip() or 0) > 0:
                args += ["--polish", self.v_polish.get().strip()]
        except ValueError:
            pass
        if self.v_focus.get().strip():
            args += ["--focus", self.v_focus.get().strip()]
        if self.v_agent.get():
            args += ["--agent"]
        self.status.set("Making the playermodel ... (a few minutes)")
        self.lbl_checks.config(text="", fg=MUTED)
        self.lbl_back.config(text="", fg=MUTED)
        self.run_job(args, self._made)

    def _made(self, code, lines):
        chk = [l for l in lines if l.startswith("checks:")]
        txt = chk[-1] if chk else ("the make failed: see the log" if code else "")
        self.lbl_checks.config(text=txt, fg=GOOD if "all" in txt and "passed" in txt else BAD)
        back = ([l for l in lines if l.startswith("backdrop:")] or [""])[-1]
        guess = ([l for l in lines if l.startswith("guessed:")] or [""])[-1]
        self.lbl_back.config(text=back + ("\n" + guess if guess else ""), fg=BAD if "LEFT" in back or "NOT CHECKED" in back else MUTED if guess else GOOD)
        self._told(code, lines, "Made.")
        self.show_model("sides")

    def _told(self, code, lines, good):
        """The job's end in the status line: 0 good, 3 the model is there but something is still broken, anything else a failure."""
        loop = next((l for l in reversed(lines) if l.startswith(("STILL BROKEN", "STILL UNKNOWN", "SMAK's test:"))), "")
        self.status.set(good if code == 0 else (loop + " (the places: see the log)")[:200] if code == 3 else "It failed, or a check failed (see the log).")

    def repair(self):
        p = os.path.join(self.folder(), self.name() + ".mdl")
        if not os.path.isfile(p):
            messagebox.showinfo(TITLE, "Make the model first (3).")
            return
        self.status.set("Testing and repairing ... (a few minutes)")
        self.run_job(["repair", p] + (["--agent"] if self.v_agent.get() else []),
                     lambda code, lines: (self._told(code, lines, "Nothing is broken."), self.show_model("sides")), pictures=False)

    # ---- 4 ------------------------------------------------------------------------------------------------------------
    def show_model(self, which):
        self.anim = None
        f, n = self.folder(), self.name()
        if which == "sides":
            p = next((os.path.join(f, n + s) for s in ("_preview_after.png", "_preview.png") if os.path.isfile(os.path.join(f, n + s))),
                     None)
            if p is None:
                self.status.set("No model yet: MAKE first.")
                return
            self.v_show.set("image")
            self._picture = np.asarray(Image.open(p).convert("RGB"))
            self.redraw()
            return
        p = os.path.join(f, "%s_preview_%s.png" % (n, which))
        if not os.path.isfile(p):
            self.status.set("No %s strip yet: MAKE first." % which)
            return
        strip = np.asarray(Image.open(p).convert("RGB"))
        # the strip's lower half is the model after the self-repair, five frames across under a title bar
        h, w = strip.shape[:2]
        half = strip[h // 2:]
        body = half[int(0.08 * half.shape[0]):]
        frames = [body[:, i * w // 5:(i + 1) * w // 5] for i in range(5)]
        self.anim = (frames, 0)
        self.v_show.set("image")
        self._tick()

    def _tick(self):
        if not self.anim:
            return
        frames, i = self.anim
        self._picture = frames[i % len(frames)]
        self.anim = (frames, i + 1)
        self.redraw()
        self.root.after(180, self._tick)

    # ---- 5 ------------------------------------------------------------------------------------------------------------
    def texture(self):
        f, n = self.folder(), self.name()
        if not os.path.isfile(os.path.join(f, n + ".obj")):
            messagebox.showinfo(TITLE, "MAKE the model first (3).")
            return
        before = os.path.getmtime(os.path.join(f, n + ".png"))
        flags = getattr(subprocess, "BELOW_NORMAL_PRIORITY_CLASS", 0) if os.name == "nt" else 0
        p = subprocess.Popen([sys.executable, "-m", "mgui.texhost", f, n], cwd=HERE, creationflags=flags)

        def wait():
            p.wait()
            if os.path.getmtime(os.path.join(f, n + ".png")) != before:
                self.root.after(0, self._retexture)
        threading.Thread(target=wait, daemon=True).start()

    def _retexture(self):
        f, n = self.folder(), self.name()
        try:
            sys.path.insert(0, HERE)
            from mg import smak as SK
            rep = SK.retexture(os.path.join(f, n + ".mdl"), os.path.join(f, n + ".png"),
                               preview=os.path.join(f, n + "_preview_after.png"), log=lambda m: None)
            self.status.set("The edited texture is in the model (%s)." % ("check PASS" if rep["ok"] else "check FAILED"))
            self.show_model("sides")
        except Exception as e:  # noqa: BLE001
            messagebox.showerror(TITLE, "Could not put the texture in the model: %s" % e)

    # ---- 6 ------------------------------------------------------------------------------------------------------------
    def pick_game(self):
        d = filedialog.askdirectory(title="The game's ts folder")
        if d:
            self.v_game.set(d)

    def install(self):
        f, n = self.folder(), self.name()
        mdl = os.path.join(f, n + ".mdl")
        g = self.v_game.get().strip()
        if not os.path.isfile(mdl):
            messagebox.showinfo(TITLE, "MAKE the model first (3).")
            return
        if not g or not os.path.isdir(os.path.join(g, "models")):
            messagebox.showinfo(TITLE, "Pick the game's ts folder (the one with models\\ in it).")
            return
        dst = os.path.join(g, "models", "player", n)
        os.makedirs(dst, exist_ok=True)
        shutil.copy2(mdl, os.path.join(dst, n + ".mdl"))
        self.status.set("Put in the game: %s" % os.path.join(dst, n + ".mdl"))

    # ---- drawing ------------------------------------------------------------------------------------------------------
    def redraw(self):
        cw, ch = max(10, self.canvas.winfo_width()), max(10, self.canvas.winfo_height())
        if self.v_show.get() == "parts" and self.v_view.get() in self.edit:
            t = self.v_view.get()
            lab = self.edit[t]
            cols = np.array([self.part_colours[p] for p in ("none",) + tuple(self.part_names)], dtype=np.float32)
            base = self.base[t].astype(np.float32)
            if base.shape[:2] != lab.shape:
                base = np.zeros(lab.shape + (3,), np.float32)
            on = lab > 0
            img = base.copy()
            img[on] = base[on] * 0.55 + cols[lab[on]] * 0.45
            pic = img.clip(0, 255).astype(np.uint8)
        elif self.v_show.get() == "image" and getattr(self, "_picture", None) is not None:
            pic = self._picture
        else:
            self.canvas.delete("all")
            return
        h, w = pic.shape[:2]
        k = min(cw / float(w), ch / float(h))
        self._scale = k
        self._ox, self._oy = (cw - w * k) / 2.0, (ch - h * k) / 2.0
        im = Image.fromarray(pic).resize((max(1, int(w * k)), max(1, int(h * k))), Image.NEAREST if k > 1 else Image.LANCZOS)
        self._img = ImageTk.PhotoImage(im)
        self.canvas.delete("all")
        self.canvas.create_image(self._ox, self._oy, image=self._img, anchor="nw")


def run() -> int:
    root = tk.Tk()
    Window(root)
    root.mainloop()
    return 0
