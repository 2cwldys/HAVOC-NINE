"""The S-12 Breaker's handling sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md).

Each file's hits are timed on build/anims.mjs: what is heard falls on what is seen. All of them play at their own speed.

  rack.wav     the forend back on its stop (0.10 s) and home (0.19 s). The client's code plays it with the rack after a shot, for everyone
               (the weapon's pszAltSound); the reload's closing sequence plays it by its event at frame 18.
  insert.wav   one shell: its nose in the port (0.0 s), pushed in and caught (0.125 s). The client's code plays it with each insert, for everyone.
  handle.wav   draw frame 1 (its grab on frame 13 of 40 a second)

usage: python make_reload_sounds.py <out dir>     (writes <out dir>/h9/breaker/*.wav; needs pysdt, numpy and ffmpeg)
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "breaker"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"

# the bodies: a forend and its two bars on a hollow tube, the bolt they drive, a shell's plastic hull with its brass head, a spring catch
R = np.random.default_rng(6310)
BARS = body(R, 380, 9500, 26, 0.04, 2300, 1.2)
BOLT = body(R, 700, 12000, 24, 0.038, 3600)
HULL = body(R, 650, 5200, 12, 0.012, 1700, 1.0)
CATCH = body(R, 1800, 13000, 12, 0.014, 5000, 0.9)


def n_of(s):
    return int(s * SR)


def rack():
    r, n = np.random.default_rng(6311), n_of(0.46)
    back, home = 0.10, 0.19
    x = 0.3 * struck(n, CATCH, [(0.012, 1.0)], mass=0.006, stiffness=4e7)
    x += 0.42 * scrape(n, r, 0.018, back, 900, 8000, grain=2400, peak=0.8)
    x += 0.8 * struck(n, BARS, [(back, 2.1), (back + 0.013, 0.8)], mass=0.07, stiffness=2.5e7)
    x += 0.3 * struck(n, BOLT, [(back + 0.004, 1.2)], mass=0.03, stiffness=4e7)
    x += 0.38 * scrape(n, r, back + 0.014, home, 1000, 8500, grain=2600, peak=0.85)
    x += 0.7 * struck(n, BARS, [(home, 2.3), (home + 0.018, 0.6)], mass=0.08, stiffness=3e7)
    x += 0.9 * struck(n, BOLT, [(home, 2.8), (home + 0.012, 0.9)], mass=0.05, stiffness=5e7)
    x += 0.5 * tick(n, r, [(0.012, 0.3), (back, 0.9), (home, 1.0)], tau=0.0028)
    x += recording(REC / "dull-metal-collision-04.ogg", n, at=back, gain=0.2, length=0.08, fade=0.05, speed=1.2)
    x += recording(REC / "dull-metal-collision-01.ogg", n, at=home, gain=0.24, length=0.14, fade=0.09, speed=1.2)
    write(out / "rack.wav", x, -1, 2.5, air=1.3, near=0.45)


def insert():
    r, n = np.random.default_rng(6312), n_of(0.28)
    home = 0.125
    x = 0.4 * struck(n, HULL, [(0.004, 0.9), (0.02, 0.4)], mass=0.02, stiffness=6e6)
    x += 0.25 * struck(n, CATCH, [(0.004, 0.6)], mass=0.004, stiffness=3e7)
    x += 0.3 * scrape(n, r, 0.024, home, 700, 5200, grain=2200, peak=0.8)
    x += 0.4 * slap(n, r, home, tau=0.006, lo=260, hi=1900, body=140)
    x += 0.5 * struck(n, HULL, [(home, 1.4)], mass=0.03, stiffness=8e6)
    x += 0.75 * struck(n, CATCH, [(home, 1.7), (home + 0.014, 0.7)], mass=0.008, stiffness=5e7)
    x += 0.35 * struck(n, BOLT, [(home, 0.9)], mass=0.03, stiffness=1e7)
    x += 0.4 * tick(n, r, [(0.004, 0.3), (home, 1.0)], tau=0.0024)
    x += recording(REC / "metallatch.ogg", n, at=home, gain=0.2, speed=1.3)
    write(out / "insert.wav", x, -2, 2.2, air=1.1, near=0.35)


def handle():
    r, n = np.random.default_rng(6313), n_of(0.52)
    grab = 12 / 40
    x = recording(REC / "cloth2.ogg", n, gain=0.7, fade=0.12)
    x += 0.45 * slap(n, r, grab, tau=0.009, lo=220, hi=1700, body=120)
    x += 0.22 * struck(n, BARS, [(0.08, 0.3), (grab, 0.8), (grab + 0.03, 0.4)], mass=0.02, stiffness=7e6)
    write(out / "handle.wav", x, -8, 1.4, air=0.8)


for make in (rack, insert, handle):
    make()
