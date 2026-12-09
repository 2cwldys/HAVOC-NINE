"""What fits in the game's window (msscript/src/plugin/dialog.cpp): the same widths and the same breaking of rows. ASCII only."""
from __future__ import annotations

IN = 330.0  # units inside the frame, of a screen 480 high
ROW, ANSWER, FRAME = 12, 14, 54
EM = 9.9
ROWS = 9
ANSWERS = 9
HEIGHT = 260  # the window's most
TEXT = 480
ANSWER_IN = IN - 22  # the key's number stands before the answer

WIDE = [278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278, 556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 278,
        278, 584, 584, 584, 556, 1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778, 667, 778, 722, 667, 611, 722,
        667, 944, 667, 667, 611, 278, 278, 278, 469, 556, 333, 556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556, 556,
        556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584]


def wide(text: str) -> float:
    return sum(WIDE[ord(c) - 32] if 32 <= ord(c) < 127 else 556 for c in text) * EM / 1000


def rows(text: str, width: float = IN) -> list:
    out, row, at, space = [], "", 0.0, wide(" ")
    for word in text.split(" "):
        w = wide(word)
        if row and (at + space + w > width or len(row) + 1 + len(word) > 126):
            out.append(row)
            row, at = "", 0.0
        if row:
            row, at = row + " ", at + space
        row, at = row + word[:126], at + w
    if row:
        out.append(row)
    return out


def height(line: str, answers: int) -> int:
    return FRAME + len(rows(line)) * ROW + max(answers, 1) * ANSWER
