"""The Strategy frag's sounds, struck by numbers over a few CC0 recordings (../source/sound/SOURCES.md), with tools/viewanim/soundkit.py.

  pin.wav       v_frag "start" frame 3 (30 a second): the ring taken, the pin dragged out (its end at 0.17 s), the ring let hang
  lever.wav     v_frag's two throws, frame 1: the lever flying off, cloth of the arm
  bounce1..3    the body on hard ground (mp.dll, in place of TS's grenbounce, while the frag has its own model)

usage: python make_sounds.py <out dir>     (writes <out dir>/h9/frag/*.wav; needs pysdt, numpy and ffmpeg)
GPL-3.0-or-later.
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "frag"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
R = np.random.default_rng(6310)
RING = body(R, 2600, 15000, 14, 0.05, 6200, 0.9)     # a bent wire
LEVER = body(R, 1500, 12000, 14, 0.045, 4200, 0.9)   # a strip of spring steel
IRON = body(R, 480, 6500, 18, 0.022, 1500, 1.0)      # a cast body, filled: short


def n_of(s):
    return int(s * SR)


def pin():
    r, n = np.random.default_rng(6311), n_of(0.45)
    x = 0.3 * struck(n, RING, [(0.004, 0.6), (0.03, 0.3)], mass=0.003, stiffness=4e7)
    x += 0.45 * scrape(n, r, 0.05, 0.17, 2200, 11000, grain=3000, peak=0.85)
    x += 0.9 * struck(n, RING, [(0.17, 1.8), (0.205, 0.6), (0.26, 0.35)], mass=0.004, stiffness=6e7)
    x += 0.5 * tick(n, r, [(0.17, 1.0)], tau=0.002)
    x += recording(REC / "metallatch.ogg", n, at=0.165, gain=0.25, speed=1.7)
    x += recording(REC / "cloth4.ogg", n, gain=0.12, fade=0.1)
    write(out / "pin.wav", x, -2, 1.9, air=1.2, near=0.35)


def lever():
    r, n = np.random.default_rng(6312), n_of(0.5)
    x = recording(REC / "cloth4.ogg", n, gain=0.5, fade=0.15)
    x += 0.8 * struck(n, LEVER, [(0.02, 1.8), (0.033, 0.7)], mass=0.008, stiffness=5e7)
    x += 0.4 * tick(n, r, [(0.02, 1.0)], tau=0.002)
    x += recording(REC / "clink3.ogg", n, at=0.24, gain=0.12)
    write(out / "lever.wav", x, -3, 1.7, air=1.0, near=0.35)


def bounce(k):
    r, n = np.random.default_rng(6320 + k), n_of(0.4)
    hits = [[(0.003, 2.2), (0.09, 0.6)], [(0.003, 1.9), (0.06, 0.5), (0.13, 0.3)], [(0.003, 2.4)]][k - 1]
    x = 1.0 * struck(n, IRON, hits, mass=0.09, stiffness=2.2e7)
    x += 0.35 * struck(n, LEVER, [(t + 0.004, v * 0.5) for t, v in hits], mass=0.008, stiffness=4e7)
    x += 0.5 * slap(n, r, 0.003, tau=0.008, lo=180, hi=1600, body=[150, 138, 162][k - 1])
    x += recording(REC / "dull-metal-collision-04.ogg", n, at=0.002, gain=0.3, length=0.12, fade=0.08, speed=[1.2, 1.32, 1.1][k - 1])
    write(out / f"bounce{k}.wav", x, -1, 2.2, air=1.0, near=0.4, seed=k)


pin()
lever()
for i in (1, 2, 3):
    bounce(i)
