"""The KV-3 Jackal's handling sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md).

Each file's hits are timed on the frames of build/anims.mjs (35 frames a second). TS plays a view model's sounds (event 5004) at their
own speed, unlike its shots. Thin welded tube and pressed sheet, nothing fitted well: every contact is two or three, off beat, and
something loose goes on rattling after it.

  magout.wav   reload frame 12   the first tug, which sticks (13.5), the second (17.5), the drum free (19), its cartridges shaken
  pouch.wav    reload frame 27   cloth and the cartridges in the new drum
  magin.wav    reload frame 41   in crooked (41.5), scraping up, stopped short (45), a palm hammers it home (52)
  rack.wav     reload frame 61   the handle ripped back along its slot (63.7) and let fly (65.1), the bolt home (66.6), the rattle after
  handle.wav   reload frame 2, draw frame 1 (its grab on frame 11, both at 35 a second)   the hand, and a loose drum

usage: python make_reload_sounds.py <out dir>     (writes <out dir>/h9/jackal/*.wav; needs pysdt, numpy and ffmpeg)
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "jackal"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
FRAME = 1 / 35

# the bodies: the pressed tube (it rings longest, and sour), the drum full of cartridges, the wire stock and other loose bits
R = np.random.default_rng(5710)
TUBE = body(R, 430, 9000, 26, 0.060, 2300, 0.9)
DRUM = body(R, 190, 5200, 22, 0.034, 950, 1.1)
WIRE = body(R, 1350, 11000, 14, 0.045, 3600, 0.8)


def n_of(s):
    return int(s * SR)


def rattle(n, r, t, count, span, level):
    """Loose things after a blow: quick at first, then slower and weaker, never evenly."""
    hits, at, gap = [], t, span / count * 0.5
    for i in range(count):
        at += gap * r.uniform(0.6, 1.5)
        hits.append((at, level * r.uniform(0.5, 1.1) * 0.8 ** i))
        gap *= 1.15
    return struck(n, WIRE, hits, mass=0.006, stiffness=2e7) + 0.5 * tick(n, r, [(a, 0.6 * v) for a, v in hits], tau=0.002)


def magout():
    r, n = np.random.default_rng(5711), n_of(0.62)
    stick, tug, free = 1.5 * FRAME, 5.5 * FRAME, 7 * FRAME
    x = 0.6 * struck(n, TUBE, [(stick, 1.2), (stick + 0.019, 0.5)], mass=0.03, stiffness=1e7)
    x += 0.5 * struck(n, DRUM, [(stick, 1.4), (tug, 0.9), (free, 2.2)], mass=0.08, stiffness=6e6)
    x += 0.35 * scrape(n, r, stick + 0.03, tug, 700, 4500, grain=900, peak=0.9)
    x += 0.7 * scrape(n, r, tug, free, 900, 6500, grain=1500, peak=0.9)
    x += 0.7 * struck(n, TUBE, [(free, 1.7), (free + 0.027, 0.6)], mass=0.03, stiffness=2e7)
    x += 0.35 * rattle(n, r, free + 0.02, 5, 0.18, 0.9)
    x += 0.35 * tick(n, r, [(stick, 0.8), (free, 1.0)], tau=0.003)
    x += recording(REC / "metal-sheet-05.ogg", n, at=free, gain=0.3, length=0.25, fade=0.15)
    x += recording(REC / "chain-03.ogg", n, at=free + 0.01, gain=0.16, length=0.3, fade=0.2)
    write(out / "magout.wav", x, -1, 2.5, air=1.4, near=0.4)


def pouch():
    r, n = np.random.default_rng(5712), n_of(0.42)
    x = recording(REC / "cloth1.ogg", n, gain=0.8, length=0.4, fade=0.15)
    x += recording(REC / "chain-03.ogg", n, at=0.1, gain=0.22, length=0.28, fade=0.15)
    x += 0.35 * struck(n, DRUM, [(0.1, 0.7), (0.19, 0.4)], mass=0.05, stiffness=4e6)
    x += 0.08 * rattle(n, r, 0.12, 4, 0.16, 0.7)
    write(out / "pouch.wav", x, -7, 1.6, air=0.9)


def magin():
    r, n = np.random.default_rng(5713), n_of(0.72)
    lip, short, blow = 0.5 * FRAME, 4 * FRAME, 11 * FRAME
    x = 0.4 * struck(n, TUBE, [(lip, 0.9), (lip + 0.024, 0.5)], mass=0.02, stiffness=1e7)
    x += 0.45 * scrape(n, r, lip + 0.03, short, 700, 5200, grain=1100, peak=0.85)
    x += 0.5 * struck(n, DRUM, [(short, 1.4), (blow, 3.0)], mass=0.1, stiffness=7e6)
    x += 0.45 * struck(n, TUBE, [(short, 0.9)], mass=0.03, stiffness=1e7)
    x += 0.9 * struck(n, TUBE, [(blow, 2.4), (blow + 0.013, 1.0)], mass=0.05, stiffness=3e7)
    x += 0.6 * slap(n, r, blow - 0.004, tau=0.009, lo=250, hi=2600, body=140)
    x += 0.4 * tick(n, r, [(lip, 0.4), (short, 0.5), (blow, 1.0)], tau=0.003)
    x += 0.35 * rattle(n, r, blow + 0.03, 6, 0.2, 0.9)
    x += recording(REC / "thud3.ogg", n, at=blow, gain=0.35, length=0.2, fade=0.12)
    x += recording(REC / "clink3.ogg", n, at=blow + 0.015, gain=0.12, length=0.2, fade=0.12)
    write(out / "magin.wav", x, -1, 2.6, air=1.4, near=0.4)


def rack():
    r, n = np.random.default_rng(5714), n_of(0.62)
    stop, go, home = 2.7 * FRAME, 4.1 * FRAME, 5.6 * FRAME
    x = 0.65 * scrape(n, r, 0.004, stop, 800, 6500, grain=800, peak=0.8)
    x += 0.7 * struck(n, TUBE, [(stop, 1.6), (stop + 0.016, 0.6)], mass=0.04, stiffness=2e7)
    x += 0.3 * scrape(n, r, go, home, 1200, 7500, grain=1800, peak=0.9)
    x += 1.0 * struck(n, TUBE, [(home, 3.0), (home + 0.021, 1.1), (home + 0.05, 0.4)], mass=0.07, stiffness=4e7)
    x += 0.5 * struck(n, DRUM, [(home, 1.8)], mass=0.08, stiffness=7e6)
    x += 0.4 * rattle(n, r, home + 0.02, 8, 0.24, 1.0)
    x += 0.45 * tick(n, r, [(stop, 0.6), (home, 1.0), (home + 0.021, 0.5)], tau=0.003)
    x += recording(REC / "metal-hit-03.ogg", n, at=home, gain=0.35, length=0.2, fade=0.14)
    x += recording(REC / "chain-03.ogg", n, at=home + 0.02, gain=0.12, length=0.3, fade=0.2)
    write(out / "rack.wav", x, -1, 2.6, air=1.4, near=0.4)


def handle():
    r, n = np.random.default_rng(5715), n_of(0.5)
    grab = 10 * FRAME
    x = recording(REC / "cloth1.ogg", n, gain=0.7, fade=0.15)
    x += 0.4 * slap(n, r, grab, tau=0.008, lo=250, hi=1900, body=140)
    x += 0.2 * struck(n, DRUM, [(0.04, 0.5), (grab, 0.9)], mass=0.05, stiffness=4e6)
    x += 0.1 * rattle(n, r, grab, 4, 0.12, 0.7)
    write(out / "handle.wav", x, -8, 1.4, air=0.9)


for make in (magout, pouch, magin, rack, handle):
    make()
