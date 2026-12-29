"""The HR-7 Halcyon's handling sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md).

Each file's hits are timed on the frames of build/anims.mjs (35 frames a second): an event starts the file, and what is heard in
it falls on what is seen. TS plays a view model's sounds (event 5004) at their own speed, unlike its shots.

  magout.wav   reload frame 17   the catch, the magazine sliding out, the bolt opening by itself (frame 19)
  pouch.wav    reload frame 28   cloth, and the new magazine knocking out of its pouch
  magin.wav    reload frame 50   its lip found (50.5), the slide in, seated and caught (53.5)
  bolt.wav     reload frame 70   the palm on the receiver, the bolt running home (71.2)
  handle.wav   reload frame 2, draw frame 1 (its grab on frame 11)   cloth and the gun's small rattle

usage: python make_reload_sounds.py <out dir>     (writes <out dir>/h9/halcyon/*.wav; needs pysdt, numpy and ffmpeg)
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "halcyon"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
FRAME = 1 / 35

# the bodies: a steel bolt in a receiver, a small spring catch, a polymer magazine with rounds in it
R = np.random.default_rng(5410)
STEEL = body(R, 480, 11000, 26, 0.05, 3000)
CATCH = body(R, 1800, 13000, 14, 0.016, 4800, 0.9)
SHELL = body(R, 210, 6500, 20, 0.036, 1100, 1.2)


def n_of(s):
    return int(s * SR)


def magout():
    r, n = np.random.default_rng(5411), n_of(0.42)
    opened = 2.0 * FRAME
    x = 0.55 * struck(n, CATCH, [(0.002, 1.2), (0.016, 0.5)], mass=0.006, stiffness=4e7)
    x += 0.4 * scrape(n, r, 0.012, 0.13, 900, 6500, grain=2600, peak=0.45)
    x += 0.95 * struck(n, STEEL, [(opened, 2.0), (opened + 0.017, 0.7)], mass=0.05, stiffness=3e7)
    x += 0.4 * struck(n, SHELL, [(0.03, 0.5), (0.125, 0.9)], mass=0.03, stiffness=3e6)
    x += recording(REC / "metallatch.ogg", n, at=opened, gain=0.35)
    x += 0.5 * tick(n, r, [(0.002, 0.5), (opened, 1.0), (opened + 0.017, 0.4)], tau=0.003)
    write(out / "magout.wav", x, -1, 2.4, air=1.6, near=0.5)


def pouch():
    n = n_of(0.5)
    x = recording(REC / "clothbelt2.ogg", n, gain=0.8, length=0.45, fade=0.12)
    x += recording(REC / "dropleather.ogg", n, at=0.03, gain=0.3)
    x += 0.35 * struck(n, SHELL, [(0.15, 0.8), (0.19, 0.35)], mass=0.03, stiffness=4e6)
    x += 0.10 * struck(n, CATCH, [(0.155, 0.4), (0.21, 0.3)], mass=0.004, stiffness=2e7)
    write(out / "pouch.wav", x, -7, 1.4, air=0.8)


def magin():
    r, n = np.random.default_rng(5412), n_of(0.45)
    lip, home = 0.5 * FRAME, 3.5 * FRAME
    x = 0.4 * struck(n, SHELL, [(lip, 0.9)], mass=0.03, stiffness=8e6)
    x += 0.16 * struck(n, CATCH, [(lip, 0.5)], mass=0.004, stiffness=2e7)
    x += 0.3 * scrape(n, r, lip + 0.012, home, 700, 5200, grain=2400, peak=0.8)
    x += 0.55 * tick(n, r, [(lip, 0.35), (home, 0.9), (home + 0.016, 1.0)], tau=0.003)
    x += 0.85 * struck(n, SHELL, [(home, 2.6)], mass=0.12, stiffness=1.2e7)
    x += 0.6 * struck(n, STEEL, [(home + 0.003, 1.5)], mass=0.03, stiffness=2.5e7)
    x += 0.45 * struck(n, CATCH, [(home + 0.016, 1.4), (home + 0.03, 0.4)], mass=0.006, stiffness=5e7)
    x += recording(REC / "dull-metal-collision-01.ogg", n, at=home, gain=0.3, length=0.12, fade=0.08)
    write(out / "magin.wav", x, -1, 2.6, air=1.6, near=0.5)


def bolt():
    r, n = np.random.default_rng(5413), n_of(0.5)
    home = 1.2 * FRAME
    x = 0.45 * slap(n, r, 0.002)
    x += 0.2 * scrape(n, r, 0.008, home, 1500, 8000, grain=3200, peak=0.9)
    x += 1.0 * struck(n, STEEL, [(home, 3.0), (home + 0.021, 0.9), (home + 0.05, 0.3)], mass=0.09, stiffness=4e7)
    x += 0.6 * tick(n, r, [(home, 1.0), (home + 0.021, 0.5), (home + 0.05, 0.15)], tau=0.004)
    x += 0.4 * struck(n, SHELL, [(home, 1.6)], mass=0.1, stiffness=6e6)
    x += recording(REC / "metallatch.ogg", n, at=home, gain=0.4, speed=0.9)
    write(out / "bolt.wav", x, -1, 2.6, air=1.6, near=0.5)


def handle():
    r, n = np.random.default_rng(5414), n_of(0.5)
    grab = 10 * FRAME
    x = recording(REC / "cloth3.ogg", n, gain=0.7, fade=0.1)
    x += recording(REC / "cloth1.ogg", n, at=0.12, gain=0.35, fade=0.1)
    x += 0.35 * slap(n, r, grab, tau=0.008, lo=200, hi=1500, body=120)
    x += 0.22 * struck(n, STEEL, [(0.09, 0.4), (grab, 0.8), (grab + 0.03, 0.3)], mass=0.02, stiffness=8e6)
    write(out / "handle.wav", x, -7, 1.4, air=0.8)


for make in (magout, pouch, magin, bolt, handle):
    make()
