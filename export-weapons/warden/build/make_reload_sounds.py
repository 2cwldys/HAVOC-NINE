"""The S-9 Warden's handling sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md).

Each file's hits are timed on the frames of build/anims.mjs (40 frames a second): an event starts the file, and what is heard in
it falls on what is seen. TS plays a view model's sounds (event 5004) at their own speed, unlike its shots.

  handle.wav   reload frame 1, draw frame 1 (its grab on frame 12)   cloth and the gun's small rattle
  magout.wav   reload frame 3    the catch, the slide locking open (3.5), the magazine running out, and its fall on the ground
  pouch.wav    reload frame 14   cloth, the new magazine leaving its pouch
  magin.wav    reload frame 28   its lip found (28.5), the run up the grip, the palm driving it home (32)
  slide.wav    reload frame 42   the slide let go and running home (43.2)

usage: python make_reload_sounds.py <out dir>     (writes <out dir>/h9/warden/*.wav; needs pysdt, numpy and ffmpeg)
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "warden"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
FRAME = 1 / 40

# the bodies: a pistol's slide on its rails, the magazine catch, a thin steel magazine full of rounds
R = np.random.default_rng(6210)
SLIDE = body(R, 820, 12500, 24, 0.034, 3900)
CATCH = body(R, 2200, 14000, 12, 0.012, 5600, 0.9)
MAG = body(R, 420, 9000, 20, 0.03, 2000, 1.2)


def n_of(s):
    return int(s * SR)


def handle():
    r, n = np.random.default_rng(6211), n_of(0.45)
    grab = 11 * FRAME
    x = recording(REC / "cloth2.ogg", n, gain=0.7, fade=0.1)
    x += 0.35 * slap(n, r, grab, tau=0.007, lo=250, hi=1800, body=140)
    x += 0.2 * struck(n, SLIDE, [(0.06, 0.35), (grab, 0.7), (grab + 0.025, 0.25)], mass=0.012, stiffness=8e6)
    write(out / "handle.wav", x, -8, 1.4, air=0.8)


def magout():
    r, n = np.random.default_rng(6212), n_of(0.95)
    back = 0.5 * FRAME
    x = 0.45 * struck(n, CATCH, [(0.002, 1.2), (0.012, 0.5)], mass=0.004, stiffness=5e7)
    x += 0.9 * struck(n, SLIDE, [(back, 1.8), (back + 0.012, 0.8)], mass=0.03, stiffness=4e7)
    x += 0.35 * scrape(n, r, 0.025, 0.14, 1300, 8000, grain=2800, peak=0.7)
    x += 0.5 * tick(n, r, [(0.002, 0.5), (back, 1.0)], tau=0.0025)
    # it falls past his knee and lands: half a second after, under everything
    fell = 0.56
    x += 0.16 * struck(n, MAG, [(fell, 1.2), (fell + 0.09, 0.7), (fell + 0.15, 0.35), (fell + 0.185, 0.2)], mass=0.05, stiffness=6e6)
    x += recording(REC / "metal-hit-01.ogg", n, at=fell, gain=0.06)
    write(out / "magout.wav", x, -1, 2.2, air=1.4, near=0.45)


def pouch():
    n = n_of(0.35)
    x = recording(REC / "clothbelt2.ogg", n, gain=0.8, start=0.08, length=0.3, fade=0.12)
    x += 0.3 * struck(n, MAG, [(0.1, 0.7), (0.13, 0.3)], mass=0.03, stiffness=5e6)
    write(out / "pouch.wav", x, -8, 1.4, air=0.8)


def magin():
    r, n = np.random.default_rng(6213), n_of(0.4)
    lip, home = 0.5 * FRAME, 4 * FRAME
    x = 0.35 * struck(n, MAG, [(lip, 0.8)], mass=0.02, stiffness=1.2e7)
    x += 0.3 * scrape(n, r, lip + 0.008, home, 1100, 7000, grain=2600, peak=0.85)
    x += 0.5 * slap(n, r, home, tau=0.009, lo=220, hi=2200, body=135)
    x += 0.8 * struck(n, MAG, [(home, 2.4)], mass=0.07, stiffness=1.6e7)
    x += 0.5 * struck(n, CATCH, [(home + 0.008, 1.4), (home + 0.02, 0.5)], mass=0.004, stiffness=6e7)
    x += 0.5 * tick(n, r, [(lip, 0.3), (home, 0.8), (home + 0.008, 1.0)], tau=0.0025)
    x += recording(REC / "dull-metal-collision-01.ogg", n, at=home, gain=0.2, length=0.1, fade=0.07, speed=1.35)
    write(out / "magin.wav", x, -1, 2.4, air=1.5, near=0.45)


def slide():
    r, n = np.random.default_rng(6214), n_of(0.42)
    home = 1.2 * FRAME
    x = 0.35 * struck(n, CATCH, [(0.002, 1.0)], mass=0.004, stiffness=5e7)
    x += 0.25 * scrape(n, r, 0.004, home, 1800, 9000, grain=3600, peak=0.9)
    x += 1.0 * struck(n, SLIDE, [(home, 3.0), (home + 0.014, 1.0), (home + 0.036, 0.3)], mass=0.05, stiffness=5e7)
    x += 0.3 * struck(n, MAG, [(home, 1.3)], mass=0.06, stiffness=8e6)
    x += 0.6 * tick(n, r, [(home, 1.0), (home + 0.014, 0.5)], tau=0.003)
    x += recording(REC / "metallatch.ogg", n, at=home, gain=0.35, speed=1.25)
    write(out / "slide.wav", x, -1, 2.5, air=1.6, near=0.45)


for make in (handle, magout, pouch, magin, slide):
    make()
