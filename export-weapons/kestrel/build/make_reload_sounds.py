"""The HR-3 Kestrel's handling sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md).

Each file's hits are timed on the frames of build/anims.mjs (35 frames a second). TS plays a view model's sounds (event 5004) at their
own speed, unlike its shots. A small gun of ceramic and light alloy: high, dry, short sounds, close together, with nothing loose.

  magout.wav   reload frame 7    the catch, the empty magazine flung out (8.5), and far below, its two bounces (frame 24)
  pouch.wav    reload frame 15   cloth and a small click
  magin.wav    reload frame 33   its lip (33.5), one push, home (36)
  rack.wav     reload frame 45   the handle flicked back (47.5) and let fly, the bolt home (49.8)
  handle.wav   reload frame 1, draw frame 0 (its grab on frame 8 of 30 a second)   cloth and the hand

usage: python make_reload_sounds.py <out dir>     (writes <out dir>/h9/kestrel/*.wav; needs pysdt, numpy and ffmpeg)
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "kestrel"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
FRAME = 1 / 35

# the bodies: a small alloy bolt, a spring catch, a slim magazine
R = np.random.default_rng(5610)
ALLOY = body(R, 820, 12500, 22, 0.032, 3900, 1.0)
CATCH = body(R, 2300, 14000, 12, 0.012, 5600, 0.8)
SLIM = body(R, 340, 7500, 18, 0.024, 1700, 1.1)


def n_of(s):
    return int(s * SR)


def magout():
    r, n = np.random.default_rng(5611), n_of(0.72)
    ground = 17 * FRAME
    x = 0.7 * struck(n, CATCH, [(0.002, 1.4), (0.012, 0.6)], mass=0.004, stiffness=5e7)
    x += 0.45 * scrape(n, r, 0.008, 1.6 * FRAME, 1500, 9000, grain=3400, peak=0.6)
    x += 0.6 * struck(n, SLIM, [(0.01, 0.6), (1.6 * FRAME, 1.1)], mass=0.02, stiffness=8e6)
    x += 0.4 * tick(n, r, [(0.002, 0.8), (1.6 * FRAME, 0.8)], tau=0.002)
    x += 0.16 * struck(n, SLIM, [(ground, 1.0), (ground + 0.075, 0.5), (ground + 0.115, 0.25)], mass=0.03, stiffness=2e7)
    x += recording(REC / "clink1-0.ogg", n, at=ground, gain=0.13, length=0.15, fade=0.1)
    write(out / "magout.wav", x, -1, 2.2, air=1.4, near=0.4)


def pouch():
    n = n_of(0.32)
    x = recording(REC / "cloth2.ogg", n, gain=0.8, length=0.3, fade=0.1, speed=1.2)
    x += 0.3 * struck(n, SLIM, [(0.12, 0.6)], mass=0.02, stiffness=6e6)
    write(out / "pouch.wav", x, -8, 1.4, air=0.9)


def magin():
    r, n = np.random.default_rng(5612), n_of(0.32)
    lip, home = 0.5 * FRAME, 3 * FRAME
    x = 0.3 * struck(n, SLIM, [(lip, 0.8)], mass=0.02, stiffness=1.2e7)
    x += 0.35 * scrape(n, r, lip + 0.006, home, 1300, 8000, grain=3000, peak=0.85)
    x += 0.85 * struck(n, SLIM, [(home, 2.4)], mass=0.08, stiffness=2e7)
    x += 0.6 * struck(n, ALLOY, [(home, 1.5)], mass=0.02, stiffness=3e7)
    x += 0.55 * struck(n, CATCH, [(home + 0.011, 1.5)], mass=0.004, stiffness=6e7)
    x += 0.45 * tick(n, r, [(lip, 0.3), (home, 1.0), (home + 0.011, 0.9)], tau=0.002)
    x += recording(REC / "metal-hit-01.ogg", n, at=home, gain=0.3, length=0.1, fade=0.07, speed=1.25)
    write(out / "magin.wav", x, -1, 2.5, air=1.4, near=0.4)


def rack():
    r, n = np.random.default_rng(5613), n_of(0.4)
    stop, go, home = 2.5 * FRAME, 3.3 * FRAME, 4.8 * FRAME
    x = 0.3 * scrape(n, r, 0.003, stop, 1800, 9500, grain=3400, peak=0.7)
    x += 0.55 * struck(n, ALLOY, [(stop, 1.4)], mass=0.02, stiffness=3e7)
    x += 0.2 * scrape(n, r, go, home, 2200, 10000, grain=4200, peak=0.9)
    x += 1.0 * struck(n, ALLOY, [(home, 2.8), (home + 0.014, 0.8)], mass=0.04, stiffness=5e7)
    x += 0.35 * struck(n, SLIM, [(home, 1.2)], mass=0.05, stiffness=8e6)
    x += 0.55 * tick(n, r, [(stop, 0.5), (home, 1.0), (home + 0.014, 0.4)], tau=0.0025)
    x += recording(REC / "lock-01.ogg", n, at=home, gain=0.3, length=0.12, fade=0.08, speed=1.2)
    write(out / "rack.wav", x, -1, 2.5, air=1.4, near=0.4)


def handle():
    r, n = np.random.default_rng(5614), n_of(0.42)
    grab = 8 / 30
    x = recording(REC / "cloth2.ogg", n, gain=0.7, fade=0.1, speed=1.1)
    x += 0.4 * slap(n, r, grab, tau=0.006, lo=300, hi=2200, body=170)
    x += 0.12 * struck(n, ALLOY, [(0.05, 0.4), (grab, 0.7)], mass=0.01, stiffness=9e6)
    write(out / "handle.wav", x, -8, 1.4, air=0.9)


for make in (magout, pouch, magin, rack, handle):
    make()
