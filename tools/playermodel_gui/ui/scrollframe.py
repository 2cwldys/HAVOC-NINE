"""A page that scrolls when its content is taller than the window (tabs of a notebook).

The scrollbar only shows when it is needed, and the mouse wheel scrolls the page while the pointer is over it. ASCII only.
"""
from __future__ import annotations

import tkinter as tk
from tkinter import ttk

from ui import theme


class ScrollFrame(ttk.Frame):
    def __init__(self, master, pad: int = 10):
        super().__init__(master)
        self.canvas = tk.Canvas(self, bg=theme.BG, highlightthickness=0, bd=0, yscrollincrement=24)
        self.bar = ttk.Scrollbar(self, orient="vertical", command=self.canvas.yview)
        self.canvas.configure(yscrollcommand=self._set)
        self.canvas.grid(row=0, column=0, sticky="nsew")
        self.bar.grid(row=0, column=1, sticky="ns")
        self.columnconfigure(0, weight=1)
        self.rowconfigure(0, weight=1)
        self.inner = ttk.Frame(self.canvas, padding=pad)
        self._win = self.canvas.create_window(0, 0, window=self.inner, anchor="nw")
        self.inner.bind("<Configure>", lambda e: self.canvas.configure(scrollregion=self.canvas.bbox("all")))
        self.canvas.bind("<Configure>", lambda e: self.canvas.itemconfigure(self._win, width=e.width))
        self.bind("<Enter>", lambda e: self.canvas.bind_all("<MouseWheel>", self._wheel))
        self.bind("<Leave>", lambda e: self.canvas.unbind_all("<MouseWheel>"))

    def _set(self, lo, hi):
        if float(lo) <= 0.0 and float(hi) >= 1.0:
            self.bar.grid_remove()
        else:
            self.bar.grid()
        self.bar.set(lo, hi)

    def _wheel(self, e):
        if self.inner.winfo_reqheight() > self.canvas.winfo_height():
            self.canvas.yview_scroll(-1 if e.delta > 0 else 1, "units")
