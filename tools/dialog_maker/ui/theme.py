"""The H9 look: the colours of the other tools (bmp_generator/ui/theme.py), sampled there from the game's menu art. Sizes are in pixels.
Orange is for what is pressed, purple for what is selected. ASCII only."""
from __future__ import annotations

import tkinter as tk
from tkinter import ttk

BG = "#15071B"
SURFACE = "#1E0E26"
RAISED = "#2B1636"
LINE = "#3A2048"
TEXT = "#F2E8F7"
MUTED = "#9A86A8"
ACCENT = "#FF5314"
ACCENT_DIM = "#A8380E"
ACCENT2 = "#C96BFF"
ON_ACCENT = "#1A0E03"
ON_ACCENT2 = "#1A0724"
GOOD = "#5CFFA8"
WARN = "#FFC857"
BAD = "#FF5C7A"

UI = ("Segoe UI", -14)
SMALL = ("Segoe UI", -12)
BOLD = ("Segoe UI Semibold", -14)
TITLE = ("Segoe UI Semibold", -24)


def _arrow(root, colour):
    """The mark of a list that drops down: a triangle 11 wide, with room at its right."""
    img = tk.PhotoImage(master=root, width=19, height=7)
    for y in range(6):
        img.put(colour, to=(y, y, 11 - y, y + 1))
    return img


def apply(root: tk.Misc) -> None:
    style = ttk.Style(root)
    style.theme_use("clam")  # the native theme takes no colours
    root.configure(bg=BG)
    style.configure(".", background=BG, foreground=TEXT, fieldbackground=SURFACE, bordercolor=LINE, lightcolor=LINE, darkcolor=LINE, font=UI)

    style.configure("TButton", background=RAISED, foreground=TEXT, lightcolor=RAISED, darkcolor=RAISED, borderwidth=1, focuscolor=RAISED, padding=0, anchor="center")
    style.map("TButton", background=[("disabled", SURFACE), ("active", LINE)], foreground=[("disabled", MUTED)], lightcolor=[("focus", ACCENT2)], darkcolor=[("focus", ACCENT2)])
    style.configure("Small.TButton", font=SMALL)
    style.configure("Accent.TButton", background=ACCENT, foreground=ON_ACCENT, bordercolor=ACCENT, lightcolor=ACCENT, darkcolor=ACCENT, focuscolor=ACCENT, font=BOLD)
    style.map("Accent.TButton", background=[("disabled", ACCENT_DIM), ("active", "#FF7A3C")], foreground=[("disabled", "#E0B8A0")], bordercolor=[("disabled", ACCENT_DIM)],
              lightcolor=[("disabled", ACCENT_DIM), ("focus", ACCENT2)], darkcolor=[("disabled", ACCENT_DIM), ("focus", ACCENT2)])

    root.h9_arrow = _arrow(root, ACCENT)
    # the field of an entry: clam leaves out the right edge of a combobox's
    style.element_create("H9.arrow", "image", root.h9_arrow, sticky="e")
    style.layout("TCombobox", [("Entry.field", {"sticky": "nswe", "children": [
        ("H9.arrow", {"side": "right", "sticky": "e"}), ("Combobox.padding", {"expand": "1", "sticky": "nswe", "children": [("Combobox.textarea", {"sticky": "nswe"})]})]})])
    for name, ink in (("TCombobox", TEXT), ("Muted.TCombobox", MUTED)):
        style.configure(name, fieldbackground=SURFACE, foreground=ink, lightcolor=SURFACE, darkcolor=SURFACE, borderwidth=1, padding=(5, 0, 0, 0))
        style.map(name, fieldbackground=[("readonly", SURFACE)], foreground=[("readonly", ink)], selectbackground=[("readonly", SURFACE)], selectforeground=[("readonly", ink)],
                  bordercolor=[("focus", ACCENT2)], lightcolor=[("focus", SURFACE)], darkcolor=[("focus", SURFACE)])
    style.layout("Muted.TCombobox", style.layout("TCombobox"))
    for k, v in (("background", SURFACE), ("foreground", TEXT), ("selectBackground", ACCENT), ("selectForeground", ON_ACCENT), ("font", UI), ("borderWidth", 0)):
        root.option_add("*TCombobox*Listbox." + k, v)
    # the wheel scrolls the page, it does not change what a list is set to
    for wheel in ("<MouseWheel>", "<Button-4>", "<Button-5>"):
        root.unbind_class("TCombobox", wheel)

    style.configure("Vertical.TScrollbar", background=RAISED, troughcolor=BG, bordercolor=BG, lightcolor=RAISED, darkcolor=RAISED, arrowcolor=MUTED, arrowsize=11, gripcount=0)
    style.map("Vertical.TScrollbar", background=[("disabled", BG), ("active", LINE)])
