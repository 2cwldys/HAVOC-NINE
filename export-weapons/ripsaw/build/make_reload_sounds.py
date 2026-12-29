"""The KV-7 Ripsaw's handling sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md).

Each file's hits are timed on the frames of build/anims.mjs (35 frames a second). TS plays a view model's sounds (event 5004) at their
own speed, unlike its shots. This gun is thick steel, loosely put together: low bodies, long scrapes, and things that rattle after a hit.

  magout.wav   reload frame 15   the hand's grip, the magazine wrenched round (15.5 to 18.5) and off its hook (20)
  pouch.wav    reload frame 27   cloth, and the heavy new one knocking against the others
  magin.wav    reload frame 43   hooked (43.5), rocked home (48.5)
  rack.wav     reload frame 61   the handle dragged back to its stop (64.3), let go (65.8), the bolt slammed (67.3)
  handle.wav   reload frame 2, draw frame 1 (its grab on frame 13)   cloth and the gun's loose parts

usage: python make_reload_sounds.py <out dir>     (writes <out dir>/h9/ripsaw/*.wav; needs pysdt, numpy and ffmpeg)
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "ripsaw"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
FRAME = 1 / 35

# the bodies: a thick steel bolt in a stamped box, a sheet-metal magazine full of rounds, loose rivets and plates
R = np.random.default_rng(5510)
BLOCK = body(R, 260, 8500, 30, 0.075, 1900, 1.3)
BOX = body(R, 150, 5200, 24, 0.055, 800, 1.3)
LOOSE = body(R, 1300, 10500, 16, 0.02, 3400, 1.0)


def n_of(s):
    return int(s * SR)


def rattle(n, rng, at, gain=1.0):
    """Loose parts settling after a hit: a few small knocks, each weaker, at uneven times."""
    t, hits = at, []
    for k in range(5):
        t += rng.uniform(0.012, 0.03)
        hits.append((t, gain * 0.6 ** k))
    return struck(n, LOOSE, hits, mass=0.006, stiffness=2e7)


def magout():
    r, n = np.random.default_rng(5511), n_of(0.5)
    free = 5 * FRAME
    x = 0.35 * slap(n, r, 0.001, tau=0.007, lo=250, hi=1800, body=130)
    x += 0.5 * scrape(n, r, 0.015, 3.5 * FRAME, 500, 4200, grain=1500, peak=0.75)
    x += 0.8 * struck(n, BLOCK, [(3.4 * FRAME, 1.6), (free, 0.8)], mass=0.08, stiffness=2e7)
    x += 0.6 * struck(n, BOX, [(3.5 * FRAME, 1.2), (free, 1.4)], mass=0.1, stiffness=6e6)
    x += 0.4 * tick(n, r, [(3.4 * FRAME, 1.0), (free, 0.6)], tau=0.004, lo=1800)
    x += recording(REC / "metal-sheet-01.ogg", n, at=3.4 * FRAME, gain=0.35, length=0.2, fade=0.12)
    x += 0.25 * rattle(n, r, free)
    write(out / "magout.wav", x, -1, 2.5, air=1.3, near=0.5)


def pouch():
    n = n_of(0.5)
    r = np.random.default_rng(5512)
    x = recording(REC / "cloth4.ogg", n, gain=0.8, fade=0.1, speed=0.85)
    x += recording(REC / "dropleather.ogg", n, at=0.05, gain=0.4, speed=0.8)
    x += 0.45 * struck(n, BOX, [(0.17, 1.0), (0.225, 0.5)], mass=0.08, stiffness=5e6)
    x += 0.08 * rattle(n, r, 0.17)
    write(out / "pouch.wav", x, -6, 1.5, air=0.7)


def magin():
    r, n = np.random.default_rng(5513), n_of(0.55)
    hook, home = 0.5 * FRAME, 5.5 * FRAME
    x = 0.45 * struck(n, BOX, [(hook, 1.1)], mass=0.06, stiffness=1e7)
    x += 0.3 * tick(n, r, [(hook, 0.6), (home, 1.0), (home + 0.012, 0.6)], tau=0.004, lo=1800)
    x += 0.35 * scrape(n, r, hook + 0.03, home, 450, 3800, grain=1400, peak=0.85)
    x += 1.0 * struck(n, BOX, [(home, 3.2)], mass=0.25, stiffness=1.2e7)
    x += 0.85 * struck(n, BLOCK, [(home, 2.0), (home + 0.012, 1.1)], mass=0.08, stiffness=3e7)
    x += recording(REC / "dull-metal-collision-05.ogg", n, at=home, gain=0.45, length=0.22, fade=0.14, speed=0.85)
    x += 0.22 * rattle(n, r, home + 0.01)
    write(out / "magin.wav", x, -1, 2.7, air=1.3, near=0.5)


def rack():
    r, n = np.random.default_rng(5514), n_of(0.6)
    stop, go, home = 3.3 * FRAME, 4.8 * FRAME, 6.3 * FRAME
    x = 0.45 * scrape(n, r, 0.004, stop, 700, 6000, grain=1900, peak=0.7)
    x += 0.65 * struck(n, BLOCK, [(0.003, 0.5), (stop, 1.8), (stop + 0.02, 0.5)], mass=0.07, stiffness=2.5e7)
    x += 0.3 * scrape(n, r, go, home, 900, 7000, grain=3000, peak=0.92)
    x += 1.15 * struck(n, BLOCK, [(home, 3.6), (home + 0.024, 1.1), (home + 0.06, 0.4)], mass=0.16, stiffness=3.5e7)
    x += 0.6 * struck(n, BOX, [(home, 2.4)], mass=0.2, stiffness=6e6)
    x += 0.55 * tick(n, r, [(stop, 0.6), (home, 1.0), (home + 0.024, 0.4)], tau=0.005, lo=1800)
    x += recording(REC / "lock-03.ogg", n, at=0.0, gain=0.25, length=0.12, fade=0.05)
    x += recording(REC / "bfh1-metal-hit-02.ogg", n, at=home, gain=0.45, fade=0.12, speed=0.9)
    x += 0.25 * rattle(n, r, home + 0.02)
    write(out / "rack.wav", x, -1, 2.8, air=1.3, near=0.55)


def handle():
    r, n = np.random.default_rng(5515), n_of(0.6)
    grab = 12 * FRAME
    x = recording(REC / "cloth4.ogg", n, gain=0.6, fade=0.1, speed=0.9)
    x += 0.5 * slap(n, r, grab, tau=0.01, lo=180, hi=1300, body=105)
    x += 0.2 * rattle(n, r, 0.05) + 0.3 * rattle(n, r, grab)
    x += 0.35 * struck(n, BLOCK, [(0.07, 0.5), (grab, 1.0)], mass=0.03, stiffness=6e6)
    write(out / "handle.wav", x, -6, 1.5, air=0.8)


for make in (magout, pouch, magin, rack, handle):
    make()
