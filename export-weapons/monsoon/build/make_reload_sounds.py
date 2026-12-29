"""The HR-9 Monsoon's handling sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md).

Each file's hits are timed on the frames of build/anims.mjs (35 frames a second): an event starts the file, and what is heard in
it falls on what is seen. TS plays a view model's sounds (event 5004) at their own speed, unlike its shots.

  handle.wav   reload frame 1, draw frame 1 (its grab on frame 16)   cloth and a heavy gun taken
  open.wav     reload frame 12   the cover's latch (13), the cover against its stop (19)
  belt.wav     reload frames 23 and 65   brass and links drawn over the feed's side (0.0 to 0.2 s)
  boxout.wav   reload frame 34   the box's catch, its run down the rail, and free (38)
  pouch.wav    reload frame 45   cloth and a full box
  boxin.wav    reload frame 54   the box on its rail (54.5) and home on its catch (57)
  close.wav    reload frame 76   the cover swung shut (81), its latch after it

usage: python make_reload_sounds.py <out dir>     (writes <out dir>/h9/monsoon/*.wav; needs pysdt, numpy and ffmpeg)
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "monsoon"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
FRAME = 1 / 35

# the bodies: an armoured cover on its hinge, tight latches, a ceramic box full of rounds, brass cases
R = np.random.default_rng(5810)
COVER = body(R, 420, 10500, 26, 0.035, 2700, 1.2)
CATCH = body(R, 2000, 14000, 12, 0.012, 5400, 0.9)
BOX = body(R, 260, 6500, 24, 0.022, 1400, 1.3)
BRASS = body(R, 2600, 14500, 16, 0.03, 6200, 0.8)


def n_of(s):
    return int(s * SR)


def handle():
    r, n = np.random.default_rng(5811), n_of(0.6)
    grab = 15 * FRAME
    x = recording(REC / "cloth1.ogg", n, gain=0.7, fade=0.12)
    x += 0.5 * slap(n, r, grab, tau=0.01, lo=190, hi=1500, body=100)
    x += 0.2 * struck(n, COVER, [(0.1, 0.3), (grab, 0.8), (grab + 0.03, 0.4)], mass=0.03, stiffness=6e6)
    x += 0.05 * struck(n, BRASS, [(0.12, 0.5), (grab + 0.02, 0.8), (grab + 0.05, 0.5)], mass=0.006, stiffness=2e7)
    write(out / "handle.wav", x, -7, 1.4, air=0.8)


def cover_open():
    r, n = np.random.default_rng(5812), n_of(0.42)
    latch, stop = 1 * FRAME, 7 * FRAME
    x = 0.5 * struck(n, CATCH, [(latch, 1.4), (latch + 0.013, 0.7)], mass=0.006, stiffness=5e7)
    x += 0.25 * struck(n, COVER, [(latch + 0.004, 0.7)], mass=0.03, stiffness=1e7)
    x += recording(REC / "creak1.ogg", n, at=latch + 0.03, gain=0.12, length=0.14, fade=0.06, speed=1.5)
    x += 0.9 * struck(n, COVER, [(stop, 1.9), (stop + 0.03, 0.8), (stop + 0.055, 0.35)], mass=0.07, stiffness=2.5e7)
    x += 0.4 * tick(n, r, [(latch, 0.7), (stop, 0.9)], tau=0.0025)
    write(out / "open.wav", x, -2, 2.1, air=1.3, near=0.4)


def belt():
    r, n = np.random.default_rng(5813), n_of(0.36)
    at = np.sort(r.uniform(0.0, 0.2, 13))
    x = 0.5 * struck(n, BRASS, [(float(t) + 0.003, float(r.uniform(0.4, 1.3))) for t in at], mass=0.007, stiffness=3e7)
    x += 0.2 * scrape(n, r, 0.004, 0.2, 2400, 12000, grain=1700, peak=0.6)
    x += recording(REC / "handlecoins.ogg", n, gain=0.45, length=0.32, fade=0.16)
    x += 0.35 * struck(n, COVER, [(0.2, 0.9)], mass=0.02, stiffness=1e7)
    write(out / "belt.wav", x, -5, 1.6, air=0.8, near=0.2)


def boxout():
    r, n = np.random.default_rng(5814), n_of(0.36)
    free = 4 * FRAME
    x = 0.55 * struck(n, CATCH, [(0.003, 1.6), (0.017, 0.8)], mass=0.008, stiffness=5e7)
    x += 0.35 * scrape(n, r, 0.018, free, 800, 6500, grain=2600, peak=0.6)
    x += 0.7 * struck(n, BOX, [(0.006, 0.9), (free, 1.3), (free + 0.03, 0.5)], mass=0.08, stiffness=1e7)
    x += 0.2 * struck(n, BRASS, [(free + 0.01, 0.7), (free + 0.04, 0.5)], mass=0.006, stiffness=2e7)
    x += 0.4 * tick(n, r, [(0.003, 1.0), (free, 0.5)], tau=0.0025)
    write(out / "boxout.wav", x, -2, 2.1, air=1.2, near=0.4)


def pouch():
    n = n_of(0.4)
    x = recording(REC / "clothbelt2.ogg", n, gain=0.8, start=0.06, length=0.34, fade=0.13)
    x += 0.35 * struck(n, BOX, [(0.09, 0.8), (0.14, 0.4)], mass=0.06, stiffness=4e6)
    x += 0.06 * struck(n, BRASS, [(0.1, 0.6), (0.15, 0.4)], mass=0.006, stiffness=2e7)
    write(out / "pouch.wav", x, -7, 1.4, air=0.7)


def boxin():
    r, n = np.random.default_rng(5815), n_of(0.44)
    rail, home = 0.5 * FRAME, 3 * FRAME
    x = 0.45 * struck(n, BOX, [(rail, 1.0)], mass=0.05, stiffness=1e7)
    x += 0.3 * scrape(n, r, rail + 0.008, home, 800, 6000, grain=2400, peak=0.85)
    x += 0.4 * slap(n, r, home, tau=0.01, lo=180, hi=1800, body=95)
    x += 1.0 * struck(n, BOX, [(home, 2.5), (home + 0.02, 0.6)], mass=0.12, stiffness=1.6e7)
    x += 0.7 * struck(n, CATCH, [(home + 0.008, 1.8), (home + 0.024, 0.6)], mass=0.008, stiffness=6e7)
    x += 0.15 * struck(n, BRASS, [(home + 0.015, 0.9), (home + 0.05, 0.5)], mass=0.006, stiffness=2e7)
    x += 0.45 * tick(n, r, [(rail, 0.3), (home, 0.9), (home + 0.008, 1.0)], tau=0.0025)
    x += recording(REC / "dull-metal-collision-01.ogg", n, at=home, gain=0.2, length=0.14, fade=0.09)
    write(out / "boxin.wav", x, -1, 2.4, air=1.4, near=0.45)


def cover_close():
    r, n = np.random.default_rng(5816), n_of(0.46)
    shut = 5 * FRAME
    x = recording(REC / "creak1.ogg", n, at=0.02, gain=0.07, length=0.1, fade=0.05, speed=1.7)
    x += 0.4 * slap(n, r, shut, tau=0.009, lo=200, hi=2000, body=110)
    x += 1.0 * struck(n, COVER, [(shut, 2.7), (shut + 0.012, 0.8)], mass=0.09, stiffness=3e7)
    x += 0.7 * struck(n, CATCH, [(shut + 0.006, 1.7), (shut + 0.026, 1.0)], mass=0.008, stiffness=6e7)
    x += 0.25 * struck(n, BOX, [(shut, 1.0)], mass=0.08, stiffness=6e6)
    x += 0.5 * tick(n, r, [(shut, 1.0), (shut + 0.026, 0.5)], tau=0.0025)
    x += recording(REC / "metallatch.ogg", n, at=shut, gain=0.25, speed=1.2)
    write(out / "close.wav", x, -1, 2.4, air=1.4, near=0.45)


for make in (handle, cover_open, belt, boxout, pouch, boxin, cover_close):
    make()
