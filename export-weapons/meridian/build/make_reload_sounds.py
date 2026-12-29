"""The HR-11 Meridian's handling sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md).

Each file's hits are timed on the frames of build/anims.mjs (35 frames a second): an event starts the file, and what is heard in
it falls on what is seen. TS plays a view model's sounds (event 5004) at their own speed, unlike its shots.

  handle.wav   reload frame 1, draw frame 1 (its grab on frame 14.5)   cloth, a small firm take of the guard
  magout.wav   reload frame 13   the catch (13.3), the magazine gliding out, the bolt opening on its stop (17)
  pouch.wav    reload frame 23   cloth, the new magazine leaving its pouch
  magin.wav    reload frame 37   its lip found (38), the run up the well, and the two clicks of a close fit (42)
  bolt.wav     reload frame 44   the release (44.5), the bolt gliding home by itself and closing (48)

usage: python make_reload_sounds.py <out dir>     (writes <out dir>/h9/meridian/*.wav; needs pysdt, numpy and ffmpeg)
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "meridian"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
FRAME = 1 / 35

# the bodies: a small machined bolt, two tight latches, a light composite magazine
R = np.random.default_rng(6010)
BOLT = body(R, 1100, 13500, 22, 0.03, 4600)
CATCH = body(R, 2600, 15000, 12, 0.01, 6400, 0.9)
MAG = body(R, 500, 8500, 20, 0.018, 2100, 1.2)


def n_of(s):
    return int(s * SR)


def handle():
    r, n = np.random.default_rng(6011), n_of(0.52)
    grab = 13.5 * FRAME
    x = recording(REC / "cloth1.ogg", n, gain=0.7, fade=0.12)
    x += 0.3 * slap(n, r, grab, tau=0.007, lo=240, hi=1700, body=125)
    x += 0.12 * struck(n, BOLT, [(grab, 0.5)], mass=0.01, stiffness=8e6)
    write(out / "handle.wav", x, -8, 1.4, air=0.8)


def magout():
    r, n = np.random.default_rng(6012), n_of(0.36)
    free, back = 0.3 * FRAME, 4 * FRAME
    x = 0.5 * struck(n, CATCH, [(free, 1.4), (free + 0.011, 0.6)], mass=0.004, stiffness=6e7)
    x += 0.32 * scrape(n, r, free + 0.012, 0.15, 1500, 8500, grain=3400, peak=0.45)
    x += 0.22 * struck(n, MAG, [(free + 0.03, 0.5)], mass=0.03, stiffness=6e6)
    x += 0.2 * scrape(n, r, 2 * FRAME, back, 2600, 11000, grain=4200, peak=0.8)
    x += 0.8 * struck(n, BOLT, [(back, 1.7), (back + 0.012, 0.5)], mass=0.025, stiffness=5e7)
    x += 0.4 * tick(n, r, [(free, 0.8), (back, 0.9)], tau=0.002)
    write(out / "magout.wav", x, -1, 2.1, air=1.4, near=0.4)


def pouch():
    n = n_of(0.35)
    x = recording(REC / "cloth3.ogg", n, gain=0.8, start=0.05, length=0.3, fade=0.12)
    x += 0.22 * struck(n, MAG, [(0.09, 0.6), (0.12, 0.3)], mass=0.03, stiffness=5e6)
    write(out / "pouch.wav", x, -8, 1.4, air=0.8)


def magin():
    r, n = np.random.default_rng(6013), n_of(0.36)
    lip, home = 1 * FRAME, 5 * FRAME
    x = 0.28 * struck(n, MAG, [(lip, 0.7)], mass=0.02, stiffness=1.2e7)
    x += 0.24 * scrape(n, r, lip + 0.006, home, 1500, 8000, grain=3400, peak=0.7)
    x += 0.3 * slap(n, r, home, tau=0.007, lo=260, hi=2000, body=130)
    x += 0.6 * struck(n, MAG, [(home, 1.8)], mass=0.05, stiffness=1.8e7)
    x += 0.8 * struck(n, CATCH, [(home + 0.002, 1.6), (home + 0.042, 1.3), (home + 0.05, 0.4)], mass=0.005, stiffness=7e7)
    x += 0.55 * tick(n, r, [(lip, 0.25), (home, 0.9), (home + 0.042, 1.0)], tau=0.002)
    x += recording(REC / "metallatch.ogg", n, at=home, gain=0.22, speed=1.4)
    write(out / "magin.wav", x, -1, 2.3, air=1.5, near=0.4)


def bolt():
    r, n = np.random.default_rng(6014), n_of(0.42)
    go, home = 0.5 * FRAME, 4 * FRAME
    x = 0.35 * struck(n, CATCH, [(go, 1.1)], mass=0.004, stiffness=5e7)
    x += 0.35 * scrape(n, r, go + 0.004, home, 2200, 11000, grain=4600, peak=0.85)
    x += 1.0 * struck(n, BOLT, [(home, 2.6), (home + 0.011, 0.7)], mass=0.04, stiffness=6e7)
    x += 0.35 * struck(n, CATCH, [(home + 0.03, 0.9)], mass=0.004, stiffness=6e7)
    x += 0.25 * struck(n, MAG, [(home, 1.0)], mass=0.05, stiffness=9e6)
    x += 0.5 * tick(n, r, [(go, 0.5), (home, 1.0), (home + 0.03, 0.4)], tau=0.0022)
    x += recording(REC / "dull-metal-collision-01.ogg", n, at=home, gain=0.16, length=0.1, fade=0.07, speed=1.5)
    write(out / "bolt.wav", x, -1, 2.4, air=1.5, near=0.4)


for make in (handle, magout, pouch, magin, bolt):
    make()
