"""The S-4 Quarrel's sounds, struck and scraped by numbers over a few CC0 recordings (../source/sound/SOURCES.md), and its launch, which is
arithmetic alone. The hits are timed on the frames of build/anims.mjs (35 frames a second): an event starts the file.

  fire.wav     one rocket leaving: the charge's thump, the motor's hiss going away. A salvo lays four over one another 0.12 s apart. The
               server plays it at its own speed (dlls/ts_mechrocket.cpp), unlike TS's shots, which are stored four times slow
  handle.wav   draw frame 1, reload frame 2     cloth and a heavy thing taken
  sight.wav    draw frame 20                    the window folded up (24), its catch
  boxout.wav   reload frame 18                  the cassette's catch, its run down the well, free (23)
  pouch.wav    reload frame 38                  cloth and a full cassette
  boxin.wav    reload frame 55                  against the lip (55.5), home (61)
  strike.wav   reload frame 72                  the heel of the hand, the catch

usage: python make_sounds.py <out dir>     (writes <out dir>/h9/quarrel/*.wav; needs pysdt, numpy and ffmpeg)
GPL-3.0-or-later.
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / "tools" / "viewanim"))
from soundkit import SR, band, body, recording, scrape, slap, struck, tick, write  # noqa: E402

out = Path(sys.argv[1]) / "h9" / "quarrel"
out.mkdir(parents=True, exist_ok=True)
REC = HERE.parent / "source" / "sound"
FRAME = 1 / 35

R = np.random.default_rng(4110)
TUBE = body(R, 190, 5200, 26, 0.05, 900, 1.3)       # four long tubes in a shell
CATCH = body(R, 1900, 13000, 12, 0.013, 5000, 0.9)
BOX = body(R, 230, 5600, 24, 0.026, 1100, 1.3)      # a cassette of four rockets
FLAP = body(R, 900, 10500, 16, 0.03, 3600, 1.0)     # the sight's frame


def n_of(s):
    return int(s * SR)


def fire():
    r, n = np.random.default_rng(4111), n_of(0.95)
    t = np.arange(n) / SR
    env = lambda tau, attack: np.exp(-t / tau) * (1 - np.exp(-t / attack))  # noqa: E731
    noise = lambda lo, hi: (lambda x: x / np.sqrt(np.mean(x ** 2)))(band(r.normal(size=n), lo, hi))  # noqa: E731
    thump = np.sin(2 * np.pi * np.cumsum(48 + 135 * np.exp(-t / 0.022)) / SR) * env(0.085, 0.0008)
    crack = noise(1400, 11000) * env(0.011, 0.0002)
    chest = noise(70, 420) * env(0.10, 0.002)
    # the motor: it lights 25 ms after the charge and goes away, its bright part first
    lit = np.clip((t - 0.025) / 0.03, 0, 1)
    flutter = 1 + 0.35 * band(r.normal(size=n), 18, 60) / 0.05 * 0.05
    motor = lit * flutter * (0.8 * noise(500, 2600) * np.exp(-t / 0.24) + 0.55 * noise(2600, 9500) * np.exp(-t / 0.13) + 0.6 * noise(110, 500) * np.exp(-t / 0.33))
    ring = struck(n, TUBE, [(0.004, 2.0)], mass=0.08, stiffness=9e6)
    x = 1.5 * thump + 0.5 * crack + 0.55 * chest + 0.95 * motor + 0.35 * ring
    x[-n_of(0.25):] *= np.linspace(1, 0, n_of(0.25)) ** 1.5
    write(out / "fire.wav", x, -0.8, 3.6, near=0.1)


def handle():
    r, n = np.random.default_rng(4112), n_of(0.6)
    grab = 15 * FRAME
    x = recording(REC / "cloth1.ogg", n, gain=0.7, fade=0.12, speed=0.92)
    x += 0.5 * slap(n, r, grab, tau=0.011, lo=170, hi=1400, body=92)
    x += 0.25 * struck(n, TUBE, [(0.1, 0.3), (grab, 0.9), (grab + 0.035, 0.4)], mass=0.05, stiffness=5e6)
    write(out / "handle.wav", x, -7, 1.4, air=0.7)


def sight():
    r, n = np.random.default_rng(4113), n_of(0.34)
    up = 4 * FRAME
    x = 0.25 * scrape(n, r, 0.004, up, 1500, 8000, grain=1500, peak=0.8)
    x += 0.9 * struck(n, FLAP, [(up, 1.7), (up + 0.03, 0.5)], mass=0.02, stiffness=4e7)
    x += 0.5 * struck(n, CATCH, [(up + 0.006, 1.3)], mass=0.006, stiffness=6e7)
    x += recording(REC / "metallatch.ogg", n, at=up, gain=0.2, speed=1.5)
    write(out / "sight.wav", x, -5, 1.8, air=1.0, near=0.3)


def boxout():
    r, n = np.random.default_rng(4114), n_of(0.42)
    free = 5 * FRAME
    x = 0.6 * struck(n, CATCH, [(0.003, 1.7), (0.02, 0.8)], mass=0.009, stiffness=5e7)
    x += recording(REC / "metallatch.ogg", n, gain=0.25, speed=1.1)
    x += 0.4 * scrape(n, r, 0.02, free, 500, 5000, grain=2300, peak=0.6)
    x += 0.8 * struck(n, BOX, [(0.006, 0.9), (free, 1.4), (free + 0.035, 0.5)], mass=0.12, stiffness=8e6)
    x += 0.4 * tick(n, r, [(0.003, 1.0), (free, 0.5)], tau=0.0025)
    write(out / "boxout.wav", x, -2, 2.0, air=1.0, near=0.4)


def pouch():
    n = n_of(0.42)
    x = recording(REC / "clothbelt2.ogg", n, gain=0.8, start=0.06, length=0.36, fade=0.13, speed=0.9)
    x += 0.4 * struck(n, BOX, [(0.09, 0.8), (0.15, 0.4)], mass=0.08, stiffness=4e6)
    write(out / "pouch.wav", x, -7, 1.4, air=0.6)


def boxin():
    r, n = np.random.default_rng(4115), n_of(0.5)
    lip, home = 0.5 * FRAME, 6 * FRAME
    x = 0.5 * struck(n, BOX, [(lip, 1.1), (lip + 0.03, 0.5)], mass=0.07, stiffness=1e7)
    x += 0.35 * scrape(n, r, lip + 0.04, home, 500, 5200, grain=2300, peak=0.85)
    x += 1.0 * struck(n, BOX, [(home, 2.3), (home + 0.022, 0.6)], mass=0.16, stiffness=1.3e7)
    x += 0.3 * struck(n, TUBE, [(home, 1.2)], mass=0.12, stiffness=6e6)
    x += 0.4 * tick(n, r, [(lip, 0.4), (home, 0.9)], tau=0.0025)
    x += recording(REC / "dull-metal-collision-01.ogg", n, at=home, gain=0.25, length=0.16, fade=0.1, speed=0.9)
    write(out / "boxin.wav", x, -1, 2.3, air=1.2, near=0.45)


def strike():
    r, n = np.random.default_rng(4116), n_of(0.4)
    x = 0.8 * slap(n, r, 0.003, tau=0.012, lo=180, hi=2000, body=96)
    x += 0.8 * struck(n, BOX, [(0.004, 2.0)], mass=0.14, stiffness=9e6)
    x += 0.8 * struck(n, CATCH, [(0.02, 1.8), (0.036, 0.7)], mass=0.009, stiffness=6e7)
    x += 0.5 * tick(n, r, [(0.02, 1.0)], tau=0.0025)
    x += recording(REC / "dull-metal-collision-01.ogg", n, at=0.004, gain=0.2, length=0.12, fade=0.08, speed=1.1)
    write(out / "strike.wav", x, -1, 2.3, air=1.3, near=0.4)


for make in (fire, handle, sight, boxout, pouch, boxin, strike):
    make()
