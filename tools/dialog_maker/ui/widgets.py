"""The parts the window is made of. ASCII only."""
from __future__ import annotations

import functools
import tkinter as tk
from tkinter import font as tkfont
from tkinter import ttk

from ui import theme as T

ROW = 24


def label(master, text, font=T.UI, ink=T.TEXT, **more):
    return tk.Label(master, text=text, font=font, fg=ink, bg=more.pop("bg", T.BG), bd=0, padx=0, pady=0, anchor=more.pop("anchor", "w"), justify="left", **more)


def link(master, text, command, font=T.SMALL, ink=T.MUTED):
    """Words that are clicked."""
    w = label(master, text, font, ink, cursor="hand2")
    w.bind("<Button-1>", lambda e: command())
    w.command = command
    return w


def button(master, text, command, style="TButton"):
    w = ttk.Button(master, text=text, command=command, style=style)
    w.wide = tkfont.Font(root=master, font=T.BOLD if style.startswith("Accent") else T.SMALL if style.startswith("Small") else T.UI).measure(text) + (19 if style.startswith("Small") else 29)
    return w


def wheel(root):
    """The wheel turns what the pointer is over: the innermost part that has turn(-1 or 1)."""
    def turned(e):
        try:
            w = root.winfo_containing(e.x_root, e.y_root)
        except KeyError:  # the list of a combobox, which tkinter does not know
            return
        while w is not None and not hasattr(w, "turn"):
            w = w.master
        if w is not None:
            w.turn(-1 if e.num == 4 or e.delta > 0 else 1)
    for name in ("<MouseWheel>", "<Button-4>", "<Button-5>"):
        root.bind_all(name, turned)


class Field(tk.Frame):
    """One row of text. Empty, it shows a hint in its place. changed(text) is called with each change; a ValueError of it marks the field, and
    wrong(field, why or None) is told."""

    def __init__(self, master, value="", changed=None, hint="", wrong=None):
        self.var = tk.StringVar(master)
        super().__init__(master, bg=T.SURFACE, highlightthickness=1, highlightbackground=T.LINE, highlightcolor=T.LINE)
        self.entry = tk.Entry(self, textvariable=self.var, font=T.UI, bg=T.SURFACE, fg=T.TEXT, insertbackground=T.ACCENT, selectbackground=T.ACCENT2,
                              selectforeground=T.ON_ACCENT2, relief="flat", bd=0, highlightthickness=0)
        self.entry.place(x=6, y=0, relwidth=1, width=-12, relheight=1)
        self.why = None
        self.hint, self.changed, self.wrong, self.hinted, self.quiet = hint, changed, wrong, False, False
        self.show(value)
        self.var.trace_add("write", self._typed)
        self.entry.bind("<FocusIn>", lambda e: (self._hint(False), self._edge(True)))
        self.entry.bind("<FocusOut>", lambda e: (self._hint(True), self._edge(False)))

    def _edge(self, focus):
        ink = T.BAD if self.why else T.ACCENT2 if focus else T.LINE
        self.configure(highlightbackground=ink, highlightcolor=ink)

    def _set(self, text):
        self.quiet = True
        self.var.set(text)
        self.quiet = False

    def _hint(self, on):
        if on and not self.hinted and not self.var.get() and self.hint:
            self.hinted = True
            self._set(self.hint)
            self.entry.configure(fg=T.MUTED)
        elif not on and self.hinted:
            self.hinted = False
            self._set("")
            self.entry.configure(fg=T.TEXT)

    def show(self, text):
        """Another text, without telling anybody."""
        self._hint(False)
        self._set(text)
        self._hint(not self.has_focus())

    def put(self, text):
        """Another text, as if it was typed."""
        self._hint(False)
        self.var.set(text)
        self._hint(not self.has_focus())

    def focus_set(self):
        self.entry.focus_set()

    def has_focus(self):
        try:
            return self.focus_get() is self.entry
        except KeyError:  # the list of a combobox, which tkinter does not know
            return False

    def value(self):
        return "" if self.hinted else self.var.get()

    def _typed(self, *_):
        if self.quiet or not self.changed:
            return
        self.why = None
        try:
            self.changed(self.value())
        except ValueError as e:
            self.why = str(e)
        self._edge(self.has_focus())
        if self.wrong:
            self.wrong(self, self.why)


class Drop(ttk.Combobox):
    """One of a list. muted: the choice that is shown as a hint."""

    def __init__(self, master, value, values, changed=None, muted=""):
        super().__init__(master, state="readonly", values=values, font=T.UI)
        self.muted, self.changed = muted, changed
        self.show(value)
        self.bind("<<ComboboxSelected>>", lambda e: self._chosen())

    def show(self, value):
        self.set(value)
        self.configure(style="Muted.TCombobox" if value == self.muted else "TCombobox")

    def _chosen(self):
        self.show(self.get())
        self.selection_clear()
        if self.changed:
            self.changed(self.get())

    def put(self, value):
        """As if it was chosen."""
        if value not in self.cget("values"):
            raise ValueError("%s is not in the list" % value)
        self.set(value)
        self._chosen()


class Scroll(tk.Frame):
    """A page that scrolls when it is taller than its place. The bar stands in the 14 pixels at the right, which are kept free for it."""

    def __init__(self, master):
        super().__init__(master, bg=T.BG)
        self.canvas = tk.Canvas(self, bg=T.BG, highlightthickness=0, bd=0, yscrollincrement=24)
        self.bar = ttk.Scrollbar(self, orient="vertical", command=self.canvas.yview)
        self.canvas.configure(yscrollcommand=self._set)
        self.canvas.place(x=0, y=0, relwidth=1, width=-15, relheight=1)
        self.inner = tk.Frame(self.canvas, bg=T.BG)
        self._win = self.canvas.create_window(0, 0, window=self.inner, anchor="nw")
        self.inner.bind("<Configure>", lambda e: self.canvas.configure(scrollregion=(0, 0, e.width, e.height)))
        self.canvas.bind("<Configure>", lambda e: self.canvas.itemconfigure(self._win, width=e.width))

    def _set(self, lo, hi):
        if float(lo) <= 0.0 and float(hi) >= 1.0:
            self.bar.place_forget()
        else:
            self.bar.place(relx=1, x=-12, y=0, width=12, relheight=1)
        self.bar.set(lo, hi)

    def turn(self, way):
        if self.inner.winfo_reqheight() > self.canvas.winfo_height():
            self.canvas.yview_scroll(way * 2, "units")

    def see(self, widget):
        self.update_idletasks()
        tall, y, h, view = self.inner.winfo_reqheight(), widget.winfo_y(), widget.winfo_height(), self.canvas.winfo_height()
        top = self.canvas.canvasy(0)
        if tall > view and (y < top or y + h > top + view):
            self.canvas.yview_moveto(max(0, min(y, y + h - view if y > top else y)) / tall)


class Rows(tk.Frame):
    """A list drawn on a canvas, rows 24 high. draw(canvas, i, y, width) draws one; click(i, x) is told."""

    def __init__(self, master, draw, click):
        super().__init__(master, bg=T.SURFACE, highlightthickness=1, highlightbackground=T.LINE, highlightcolor=T.LINE)
        self.canvas = tk.Canvas(self, bg=T.SURFACE, highlightthickness=0, bd=0, yscrollincrement=ROW)
        self.bar = ttk.Scrollbar(self, orient="vertical", command=self.canvas.yview)
        self.canvas.configure(yscrollcommand=self._set)
        self.canvas.place(x=0, y=0, relwidth=1, relheight=1)
        self.draw_row, self.click, self.count, self.top = draw, click, 0, 5
        self.canvas.bind("<Button-1>", self._click)
        self.canvas.bind("<Configure>", lambda e: self.draw())

    def turn(self, way):
        if self._tall() > self.canvas.winfo_height():
            self.canvas.yview_scroll(way * 2, "units")

    def _tall(self):
        return self.top * 2 + self.count * ROW

    def _set(self, lo, hi):
        if float(lo) <= 0.0 and float(hi) >= 1.0:
            self.bar.place_forget()
        else:
            self.bar.place(relx=1, x=-12, y=0, width=12, relheight=1)
        self.bar.set(lo, hi)

    def show(self, count):
        self.count = count
        self.draw()

    def draw(self):
        c = self.canvas
        c.delete("all")
        wide, high = c.winfo_width(), c.winfo_height()
        over = self._tall() > high
        c.configure(scrollregion=(0, 0, wide, max(self._tall(), high)))
        for i in range(self.count):
            self.draw_row(c, i, self.top + i * ROW, wide - (12 if over else 0))

    def _click(self, e):
        i = int((self.canvas.canvasy(e.y) - self.top) // ROW)
        self.canvas.focus_set()
        self.click(i if 0 <= i < self.count else None, e.x)

    def see(self, i):
        y, top, high = self.top + i * ROW, self.canvas.canvasy(0), self.canvas.winfo_height()
        if self._tall() > high > 1 and (y < top or y + ROW > top + high):
            self.canvas.yview_moveto(max(0, y - high // 2) / self._tall())


class Face(tkfont.Font):
    """A font that can be a key of the two caches below."""
    __hash__, __eq__ = object.__hash__, object.__eq__


@functools.lru_cache(4096)
def measure(font, text):
    """font.measure, which takes Tk half a millisecond each time."""
    return font.measure(text)


@functools.lru_cache(4096)
def shorten(text, font, wide, most=999):
    """The text cut at a space, with ... behind it, when it is wider than that or has more characters."""
    if measure(font, text) <= wide and len(text) <= most:
        return text
    end = '..."' if text.endswith('"') else "..."
    words = text[:most].split(" ")
    while len(words) > 1:
        words.pop()
        short = " ".join(words).rstrip(",") + end
        if font.measure(short) <= wide:
            return short
    short = text
    while short and font.measure(short + end) > wide:
        short = short[:-1]
    return short + end
