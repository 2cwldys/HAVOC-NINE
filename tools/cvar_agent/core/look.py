"""The helper's look in a terminal: HAVOC 9's orange and purple, a banner, and a framed line to type in. Only colours and frames are added
to the text the tools give; into a file or a pipe, with NO_COLOR set, or in a terminal without colours it stays plain. ASCII only.
"""
from __future__ import annotations

import os
import re
import shutil
import sys
import textwrap

ORANGE, AMBER, PURPLE, LILAC = (255, 77, 0), (255, 138, 60), (154, 61, 255), (227, 196, 255)      # the site's own
TEXT, DIM, GOOD, BAD = (244, 233, 226), (152, 132, 143), (120, 220, 140), (255, 96, 96)
WIDEST = 110

# HAVOC 9 in solid letters: every "#" is two coloured spaces, so it looks the same in any font
BANNER = (
    "#...#  .###.  #...#  .###.  .####    .###. ",
    "#...#  #...#  #...#  #...#  #....    #...# ",
    "#####  #####  #...#  #...#  #....    .#### ",
    "#...#  #...#  .#.#.  #...#  #....    ....# ",
    "#...#  #...#  ..#..  .###.  .####    .###. ",
)

ENTRY = re.compile(r"^(\S+) (\[(?:cvar|command)[^\]]*\])(.*)$")
FULL = re.compile(r"^(\S+) (\((?:cvar|command)\))$")
LABEL = re.compile(r"^(default|who may set it|belongs to|what it does|named at|set in|from [^:\s]+:\d+|game folder|documents folder|index|note|"
                   r"runtime|model|model server|page|missing|settings): (.*)$")
CONFIG = re.compile(r"^(  (?:ts/)?\S+:\d+) = (\"[^\"]*\")(.*)$")
LINK = re.compile(r"^(.*?)(https?://\S+)$")
PASSAGE = re.compile(r"^(  \S+:\d+)(  .*)$")


def _windows_colours() -> bool:
    """Asks the console to understand colour codes (Windows 10 and later can)."""
    import ctypes
    from ctypes import wintypes
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.GetStdHandle.restype = wintypes.HANDLE
    k.GetConsoleMode.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
    k.SetConsoleMode.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    out, mode = k.GetStdHandle(-11 & 0xFFFFFFFF), wintypes.DWORD()
    return bool(k.GetConsoleMode(out, ctypes.byref(mode))) and bool(k.SetConsoleMode(out, mode.value | 0x0004))


def can_colour(stream) -> bool:
    if os.environ.get("NO_COLOR") or os.environ.get("TERM") == "dumb" or not stream.isatty():
        return False
    return _windows_colours() if os.name == "nt" else True


class Look:
    def __init__(self, colour=None, width: int = 0):
        self.on = can_colour(sys.stdout) if colour is None else colour
        self.fixed = width

    @property
    def width(self) -> int:
        return self.fixed or max(40, min(WIDEST, shutil.get_terminal_size((80, 25)).columns - 1))

    def ink(self, text: str, colour: tuple, bold: bool = False) -> str:
        return "\x1b[%s38;2;%d;%d;%dm%s\x1b[0m" % ("1;" if bold else "", *colour, text) if self.on and text else text

    @staticmethod
    def between(t: float) -> tuple:
        return tuple(round(a + (b - a) * min(1.0, t)) for a, b in zip(ORANGE, PURPLE))

    def fade(self, text: str, across: int = 0) -> str:
        """Orange at the left, purple at the right."""
        if not self.on:
            return text
        last = max(1, (across or len(text)) - 1)
        return "".join(c if c == " " else "\x1b[1;38;2;%d;%d;%dm%s" % (*self.between(i / last), c) for i, c in enumerate(text)) + "\x1b[0m"

    def rule(self, title: str = "") -> str:
        head = "+--%s" % (" %s " % title if title else "")
        return self.fade(head + "-" * max(0, self.width - len(head) - 1) + "+")

    # ------------------------------------------------------------- the answers
    def _wrap(self, text: str, indent: int, first: int = 0) -> list:
        """Lines of the window's width; first: columns already used in front of the first line."""
        room = max(20, self.width)
        got = textwrap.wrap(text.strip(), room, initial_indent=" " * max(indent, first), subsequent_indent=" " * indent,
                            break_on_hyphens=False, break_long_words=False) or [""]
        got[0] = got[0][first:]
        return got

    def _line(self, line: str) -> str:
        if not line.strip():
            return line
        for pattern, bold in ((ENTRY, True), (FULL, True)):
            m = pattern.match(line)
            if m:
                rest = m.group(3) if pattern is ENTRY else ""
                return "%s %s%s" % (self.ink(m.group(1), ORANGE, bold), self.ink(m.group(2), PURPLE), self.ink(rest, AMBER))
        m = CONFIG.match(line)
        if m:
            return self.ink(m.group(1), LILAC) + " = " + self.ink(m.group(2), AMBER, True) + self.ink(m.group(3), DIM)
        if line.startswith("    + "):
            return self.ink(line, GOOD)
        if line.startswith("    - "):
            return self.ink(line, BAD)
        m = LABEL.match(line)
        if m:
            rows = self._wrap(m.group(2), 4, len(m.group(1)) + 2)
            return self.ink(m.group(1) + ":", PURPLE, True) + " " + "\n".join(self.ink(r, TEXT) for r in rows)
        if line.startswith("    source: "):
            return self.ink(line, DIM)
        m = PASSAGE.match(line)
        if m:
            rows = self._wrap(m.group(2), 4, len(m.group(1)) + 2)
            return self.ink(m.group(1), LILAC) + "  " + "\n".join(self.ink(r, DIM) for r in rows)
        m = LINK.match(line)
        if m:
            return self.ink(m.group(1), LILAC) + self.ink(m.group(2), ORANGE, True)
        if line.startswith("("):
            return "\n".join(self.ink(r, DIM) for r in self._wrap(line, 0))
        indent = len(line) - len(line.lstrip(" "))
        head = indent == 0 and line.rstrip().endswith(":")
        return "\n".join(self.ink(r, LILAC if head else TEXT, head) for r in self._wrap(line, indent, 0))

    def paint(self, text: str) -> str:
        if not self.on:
            return text
        out = []
        for line in text.split("\n"):
            if out and out[-1] and (ENTRY.match(line) or line.startswith("A running game may")):
                out.append("")                      # room between the entries
            out.append(self._line(line))
        return "\n".join(out)

    def show(self, text: str) -> None:
        print(self.paint(text))

    # ------------------------------------------------------------- the chat's window
    def banner(self, model_runs: bool) -> None:
        if not self.on:
            print("HAVOC 9 cvar helper. Ask about a setting, or: set NAME VALUE, undo, status, report, quit.")
            print("The local model is %s." % ("running" if model_runs else "not running: search by words only"))
            return
        sys.stdout.write("\x1b]0;HAVOC 9 cvar helper\x07")
        print()
        pixel = 2 if self.width >= 2 * len(BANNER[0]) + 2 else 1
        for row in BANNER:
            cells = ("\x1b[48;2;%d;%d;%dm%s\x1b[0m" % (*self.between(i / (len(row) - 1)), " " * pixel) if c == "#" else " " * pixel
                     for i, c in enumerate(row))
            print("  " + "".join(cells))
        print("\n  " + self.ink("C V A R   H E L P E R", LILAC, True) + "\n")
        for order, what in (("ask anything", "how do I turn off fall damage"), ("set NAME VALUE", "change a setting; you say yes first"),
                            ("undo", "take back the last change"), ("status", "which game, which documents"),
                            ("report", "report an issue: opens the GitHub page"), ("quit", "close")):
            print("  %s %s" % (self.ink(order.ljust(16), AMBER, True), self.ink(what, DIM)))
        dot = self.ink("*", GOOD if model_runs else DIM, True)
        print("\n  %s %s\n" % (dot, self.ink("local model running: finds by meaning too" if model_runs
                                               else "local model not running: search by words only", TEXT if model_runs else DIM)))

    def ask(self, title: str = "ask", prompt: str = "> ") -> str:
        """One typed line, in a frame. EOFError and KeyboardInterrupt go on to the caller."""
        if not self.on:
            return input("\n> " if title == "ask" else prompt)
        side = self.fade("|", 1)
        out = sys.stdout
        # the frame first, then back up into it; what is typed is in the terminal's own hands
        out.write("\n%s\n%s %s\n%s\x1b[1A\r\x1b[%dC\x1b[38;2;%d;%d;%dm" % (self.rule(title), side, self.ink(prompt, AMBER, True), self.rule(),
                                                                        len(prompt) + 2, *TEXT))
        out.flush()
        back = ""
        try:
            typed = input()
            columns, used = shutil.get_terminal_size((80, 25)).columns, len(prompt) + 2 + len(typed)
            if used > columns and used % columns:   # a long line has run over the lower edge: what is left of that goes
                back = "\x1b[1A\r\x1b[%dC\x1b[J\n" % (used % columns)
            return typed
        finally:
            out.write("\x1b[0m%s\r\x1b[J%s\n\n" % (back, self.rule()))
            out.flush()
