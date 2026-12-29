"""The KV-50 Vulture's handling sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md).

Each file's hits are timed on the frames of build/anims.mjs (35 frames a second): an event starts the file, and what is heard in
it falls on what is seen. TS plays a view model's sounds (event 5004) at their own speed, unlike its shots.

  handle.wav   reload frame 1, draw frame 1 (its grab on frame 16)   cloth, and a loose gun's rattle
  magout.wav   reload frame 9    the hand clapped on it, two frames of strain, the wrench (13.5) and the magazine torn free (15..17)
  pouch.wav    reload frame 22   cloth and a heavy magazine
  magin.wav    reload frame 32   its front hooked (33), heaved home (37)
  bolt.wav     reload frame 42, shot frame 13   the handle lifted (+2.5 frames), hauled back on its stop (+5.5), shoved home (+9.5), let down (+11)

usage: python make_reload_sounds.py <out dir>     (writes <out dir>/h9/vulture/*.wav; needs pysdt, numpy and ffmpeg)
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "vulture"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
FRAME = 1 / 35

# the bodies: a thick bolt in worn rails, sheet steel round a full magazine, the long barrel that rings with every blow
R = np.random.default_rng(6110)
BOLT = body(R, 480, 11000, 26, 0.05, 2600, 1.2)
CATCH = body(R, 1500, 12000, 14, 0.018, 4200, 1.0)
MAG = body(R, 230, 7500, 24, 0.045, 1200, 1.3)
BARREL = body(R, 170, 3800, 12, 0.12, 700, 1.1)


def n_of(s):
    return int(s * SR)


def handle():
    r, n = np.random.default_rng(6111), n_of(0.62)
    grab = 15 * FRAME
    x = recording(REC / "cloth4.ogg", n, gain=0.7, fade=0.12)
    x += 0.5 * slap(n, r, grab, tau=0.011, lo=180, hi=1500, body=105)
    x += 0.22 * struck(n, BOLT, [(0.09, 0.3), (0.13, 0.2), (grab, 0.8), (grab + 0.05, 0.35), (grab + 0.09, 0.15)], mass=0.02, stiffness=6e6)
    x += recording(REC / "creak2.ogg", n, at=0.04, gain=0.12, length=0.3, fade=0.12)
    write(out / "handle.wav", x, -7, 1.5, air=0.7)


def magout():
    r, n = np.random.default_rng(6112), n_of(0.5)
    wrench, free = 4.2 * FRAME, 6.2 * FRAME
    x = 0.35 * slap(n, r, 0.003, tau=0.009, lo=200, hi=2000, body=115)
    x += 0.2 * struck(n, MAG, [(0.003, 0.7)], mass=0.03, stiffness=6e6)
    x += recording(REC / "workshop-quiet-scrape.ogg", n, at=0.03, gain=0.3, length=0.11, fade=0.04, speed=1.2)
    x += 0.8 * struck(n, CATCH, [(wrench, 2.0), (wrench + 0.018, 0.8)], mass=0.02, stiffness=4e7)
    x += 0.7 * struck(n, MAG, [(wrench, 1.8), (free, 1.6), (free + 0.03, 0.6)], mass=0.08, stiffness=1.2e7)
    x += 0.4 * scrape(n, r, wrench + 0.01, free + 0.02, 700, 6000, grain=1600, peak=0.6)
    x += 0.4 * tick(n, r, [(wrench, 1.0), (free, 0.6)], tau=0.003)
    x += recording(REC / "metal-hit-02.ogg", n, at=free, gain=0.16, length=0.2, fade=0.12)
    write(out / "magout.wav", x, -1, 2.3, air=1.1, near=0.45)


def pouch():
    n = n_of(0.42)
    x = recording(REC / "clothbelt2.ogg", n, gain=0.8, start=0.06, length=0.36, fade=0.14)
    x += 0.4 * struck(n, MAG, [(0.1, 0.9), (0.14, 0.4), (0.2, 0.25)], mass=0.05, stiffness=4e6)
    write(out / "pouch.wav", x, -7, 1.4, air=0.7)


def magin():
    r, n = np.random.default_rng(6113), n_of(0.5)
    hook, home = 1 * FRAME, 5 * FRAME
    x = 0.45 * struck(n, MAG, [(hook, 1.3), (hook + 0.02, 0.5)], mass=0.05, stiffness=1.2e7)
    x += 0.3 * scrape(n, r, hook + 0.015, home, 650, 5500, grain=1500, peak=0.85)
    x += 0.5 * slap(n, r, home, tau=0.012, lo=170, hi=1900, body=95)
    x += 1.0 * struck(n, MAG, [(home, 2.8), (home + 0.024, 0.7)], mass=0.12, stiffness=1.8e7)
    x += 0.6 * struck(n, CATCH, [(home + 0.012, 1.8), (home + 0.03, 0.6)], mass=0.01, stiffness=5e7)
    x += 0.18 * struck(n, BARREL, [(home, 1.5)], mass=0.1, stiffness=5e6)
    x += 0.45 * tick(n, r, [(hook, 0.4), (home, 1.0), (home + 0.012, 0.8)], tau=0.003)
    x += recording(REC / "dull-metal-collision-05.ogg", n, at=home, gain=0.3, length=0.16, fade=0.1)
    write(out / "magin.wav", x, -1, 2.5, air=1.3, near=0.45)


def bolt():
    r, n = np.random.default_rng(6114), n_of(0.62)
    lift, back, home, down = 2.4 * FRAME, 5.5 * FRAME, 9.5 * FRAME, 11 * FRAME
    x = 0.45 * struck(n, CATCH, [(lift, 1.4), (lift + 0.012, 0.6)], mass=0.012, stiffness=4e7)
    x += 0.4 * scrape(n, r, lift + 0.01, back, 900, 7500, grain=1900, peak=0.8)
    x += 0.8 * struck(n, BOLT, [(back, 2.0), (back + 0.016, 0.7)], mass=0.07, stiffness=3e7)
    x += 0.38 * scrape(n, r, back + 0.03, home, 800, 7000, grain=1900, peak=0.85)
    x += 1.0 * struck(n, BOLT, [(home, 2.9), (home + 0.02, 0.8)], mass=0.09, stiffness=4e7)
    x += 0.15 * struck(n, BARREL, [(back, 0.8), (home, 1.4)], mass=0.1, stiffness=5e6)
    x += 0.5 * struck(n, CATCH, [(down, 1.5), (down + 0.014, 0.5)], mass=0.012, stiffness=5e7)
    x += 0.45 * tick(n, r, [(lift, 0.5), (back, 0.8), (home, 1.0), (down, 0.6)], tau=0.003)
    x += recording(REC / "dull-metal-collision-03.ogg", n, at=home, gain=0.22, length=0.14, fade=0.09, speed=1.15)
    write(out / "bolt.wav", x, -1, 2.4, air=1.3, near=0.45)


for make in (handle, magout, pouch, magin, bolt):
    make()
