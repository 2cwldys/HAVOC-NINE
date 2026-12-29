"""The KV-12 Mauler's handling sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md).

Sheet steel, loose and ringing, and two blows for each thing that shuts. Each file's hits are timed on the frames of build/anims.mjs
(35 frames a second): an event starts the file, and what is heard in it falls on what is seen. TS plays a view model's sounds (event
5004) at their own speed, unlike its shots.

  handle.wav   reload frame 1, draw frame 1 (its grab on frame 16)   cloth, and a heavy gun with loose sheets on it
  open.wav     reload frame 11   the catch torn up (12), the cover against its stop (17)
  belt.wav     reload frames 21 and 67   brass and links ripped over the feed's side (0.0 to 0.16 s)
  boxout.wav   reload frame 32   the catch hit (32.5), the box off its hook (35); it lands on the ground, under the picture (46)
  pouch.wav    reload frame 43   cloth and a full box
  boxin.wav    reload frame 53   the box hung on its hook (54) and hit home (60)
  close.wav    reload frame 75   the cover slammed (79) and hit with the fist (85)

usage: python make_reload_sounds.py <out dir>     (writes <out dir>/h9/mauler/*.wav; needs pysdt, numpy and ffmpeg)
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "mauler"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
FRAME = 1 / 35

# the bodies: a steel cover on a loose hinge, a bent catch, a sheet-metal box full of rounds, brass cases
R = np.random.default_rng(5910)
COVER = body(R, 260, 7800, 28, 0.06, 1500, 1.3)
CATCH = body(R, 1300, 9500, 12, 0.018, 3300, 0.9)
BOX = body(R, 150, 5200, 26, 0.05, 780, 1.4)
BRASS = body(R, 2400, 13500, 16, 0.03, 5600, 0.8)


def n_of(s):
    return int(s * SR)


def handle():
    r, n = np.random.default_rng(5911), n_of(0.66)
    grab = 15 * FRAME
    x = recording(REC / "cloth1.ogg", n, gain=0.7, fade=0.12)
    x += 0.55 * slap(n, r, grab, tau=0.012, lo=150, hi=1300, body=85)
    x += 0.2 * struck(n, COVER, [(0.09, 0.4), (0.14, 0.2), (grab, 0.9), (grab + 0.035, 0.6), (grab + 0.07, 0.3)], mass=0.03, stiffness=5e6)
    x += 0.06 * struck(n, BRASS, [(0.11, 0.5), (grab + 0.02, 0.9), (grab + 0.05, 0.6), (grab + 0.09, 0.3)], mass=0.006, stiffness=2e7)
    write(out / "handle.wav", x, -7, 1.4, air=0.6)


def cover_open():
    r, n = np.random.default_rng(5912), n_of(0.5)
    catch, stop = 1 * FRAME, 6 * FRAME
    x = 0.55 * struck(n, CATCH, [(catch, 1.8), (catch + 0.016, 1.0)], mass=0.01, stiffness=3e7)
    x += 0.3 * struck(n, COVER, [(catch + 0.004, 1.0)], mass=0.04, stiffness=8e6)
    x += recording(REC / "creak1.ogg", n, at=catch + 0.02, gain=0.2, length=0.13, fade=0.05, speed=1.1)
    x += 1.0 * struck(n, COVER, [(stop, 2.4), (stop + 0.035, 1.3), (stop + 0.065, 0.7), (stop + 0.09, 0.35)], mass=0.09, stiffness=1.6e7)
    x += recording(REC / "metal-sheet-01.ogg", n, at=stop, gain=0.2, length=0.24, fade=0.14)
    x += 0.35 * tick(n, r, [(catch, 0.8), (stop, 0.9)], tau=0.003)
    write(out / "open.wav", x, -1.5, 2.2, air=0.9, near=0.35)


def belt():
    r, n = np.random.default_rng(5913), n_of(0.34)
    at = np.sort(r.uniform(0.0, 0.16, 15))
    x = 0.5 * struck(n, BRASS, [(float(t) + 0.003, float(r.uniform(0.5, 1.6))) for t in at], mass=0.008, stiffness=2.5e7)
    x += 0.3 * scrape(n, r, 0.004, 0.16, 1500, 9500, grain=1300, peak=0.45)
    x += recording(REC / "handlecoins.ogg", n, gain=0.45, length=0.3, fade=0.15, speed=1.15)
    x += 0.45 * struck(n, COVER, [(0.16, 1.2), (0.19, 0.5)], mass=0.03, stiffness=8e6)
    write(out / "belt.wav", x, -4.5, 1.8, air=0.6, near=0.2)


def boxout():
    r, n = np.random.default_rng(5914), n_of(0.72)
    catch, free, ground = 0.5 * FRAME, 3 * FRAME, 14 * FRAME
    x = 0.4 * slap(n, r, catch, tau=0.008, lo=200, hi=1800, body=100)
    x += 0.55 * struck(n, CATCH, [(catch, 1.8), (catch + 0.02, 0.9)], mass=0.01, stiffness=3e7)
    x += 0.7 * struck(n, BOX, [(catch + 0.003, 1.0), (free, 1.6), (free + 0.03, 0.7)], mass=0.09, stiffness=8e6)
    x += 0.3 * scrape(n, r, catch + 0.02, free, 500, 4500, grain=1900, peak=0.6)
    # on the ground, a metre and a half under the ear: duller and lower than what is in the hands
    fall = 0.55 * struck(n, BOX, [(ground, 1.8), (ground + 0.075, 0.9), (ground + 0.125, 0.4)], mass=0.14, stiffness=2.5e6)
    fall += 0.3 * slap(n, r, ground, tau=0.018, lo=80, hi=700, body=70)
    fall += recording(REC / "dull-metal-collision-04.ogg", n, at=ground, gain=0.16, length=0.2, fade=0.12, speed=0.8)
    x += 0.6 * fall
    x += 0.12 * struck(n, BRASS, [(free + 0.01, 0.8), (ground + 0.01, 0.6), (ground + 0.08, 0.5)], mass=0.006, stiffness=1.5e7)
    x += 0.35 * tick(n, r, [(catch, 1.0), (free, 0.5)], tau=0.003)
    write(out / "boxout.wav", x, -2, 2.1, air=0.8, near=0.35)


def pouch():
    n = n_of(0.42)
    x = recording(REC / "clothbelt2.ogg", n, gain=0.8, start=0.06, length=0.34, fade=0.13)
    x += 0.4 * struck(n, BOX, [(0.08, 0.9), (0.14, 0.6), (0.2, 0.3)], mass=0.07, stiffness=3e6)
    x += 0.07 * struck(n, BRASS, [(0.09, 0.7), (0.15, 0.6), (0.21, 0.4)], mass=0.006, stiffness=2e7)
    write(out / "pouch.wav", x, -7, 1.4, air=0.5)


def boxin():
    r, n = np.random.default_rng(5915), n_of(0.62)
    hook, home = 1 * FRAME, 7 * FRAME
    x = 0.6 * struck(n, BOX, [(hook, 1.3), (hook + 0.028, 0.6)], mass=0.07, stiffness=8e6)
    x += 0.25 * struck(n, CATCH, [(hook, 0.8)], mass=0.01, stiffness=2e7)
    x += 0.16 * scrape(n, r, hook + 0.02, hook + 0.1, 500, 4500, grain=1700, peak=0.4)
    x += 0.55 * slap(n, r, home, tau=0.012, lo=150, hi=1700, body=80)
    x += 1.0 * struck(n, BOX, [(home, 3.0), (home + 0.022, 0.9)], mass=0.16, stiffness=1.1e7)
    x += 0.65 * struck(n, CATCH, [(home + 0.01, 2.0), (home + 0.03, 0.9)], mass=0.01, stiffness=4e7)
    x += 0.15 * struck(n, BRASS, [(hook + 0.01, 0.6), (home + 0.015, 1.0), (home + 0.05, 0.6)], mass=0.006, stiffness=2e7)
    x += 0.4 * tick(n, r, [(hook, 0.4), (home, 0.9), (home + 0.01, 0.9)], tau=0.003)
    x += recording(REC / "dull-metal-collision-01.ogg", n, at=home, gain=0.25, length=0.2, fade=0.12, speed=0.85)
    write(out / "boxin.wav", x, -1, 2.5, air=1.0, near=0.4)


def cover_close():
    r, n = np.random.default_rng(5916), n_of(0.66)
    slam, fist = 4 * FRAME, 10 * FRAME
    x = recording(REC / "creak1.ogg", n, at=0.01, gain=0.1, length=0.1, fade=0.05, speed=1.2)
    x += 0.35 * slap(n, r, slam, tau=0.009, lo=180, hi=1900, body=100)
    x += 1.0 * struck(n, COVER, [(slam, 2.6), (slam + 0.03, 1.2), (slam + 0.055, 0.6)], mass=0.1, stiffness=1.8e7)
    x += recording(REC / "metal-sheet-02.ogg", n, at=slam, gain=0.16, length=0.18, fade=0.12)
    # the fist: flesh on steel, and the catch at last
    x += 0.65 * slap(n, r, fist, tau=0.013, lo=120, hi=1300, body=75)
    x += 0.8 * struck(n, COVER, [(fist, 1.9)], mass=0.16, stiffness=5e6)
    x += 0.75 * struck(n, CATCH, [(fist + 0.007, 2.0), (fist + 0.025, 1.1)], mass=0.01, stiffness=5e7)
    x += 0.25 * struck(n, BOX, [(slam, 1.0), (fist, 0.9)], mass=0.08, stiffness=5e6)
    x += 0.1 * struck(n, BRASS, [(slam + 0.02, 0.7), (fist + 0.02, 0.7)], mass=0.006, stiffness=1.5e7)
    x += 0.45 * tick(n, r, [(slam, 1.0), (fist + 0.007, 0.9)], tau=0.003)
    write(out / "close.wav", x, -1, 2.4, air=1.0, near=0.4)


for make in (handle, cover_open, belt, boxout, pouch, boxin, cover_close):
    make()
