"""HAVOC 9 Strategy vehicle sounds, synthesised by script from nothing but numpy. Writes 16 bit mono WAV at 22050 Hz (the format of the
repo's own sounds) into H9XASH/ts/sound/h9/vehicles/ unless another folder is given.

usage: python tools/make-vehicle-sounds.py [out_dir]

The files, and what each is for:
  tank_idle.wav         2.5 s loop   heavy tank diesel at idle: deep firing pulses, exhaust rumble, a slow wobble of the note
  tank_rev.wav          2.5 s loop   the same diesel driving: higher firing rate, more intake hiss and turbo whine
  tank_tracks.wav       2.0 s loop   track links clanking on the road wheels, two tracks interleaved, a sprocket whine under them
  turret_traverse.wav   2.0 s loop   turret traverse: an electric motor whine sweeping up and down, over a hydraulic hiss
  cannon_fire.wav       1.5 s        the main gun firing: a deep boom that falls in pitch, a sharp crack, the muzzle blast
  cannon_reload.wav     1.0 s        breech block slides home (clank), the lock snaps shut (thunk), a small safety click
  shell_impact.wav      1.5 s        a shell hitting: a heavy explosion with falling debris
  mg_vehicle.wav        0.2 s        one shot of the vehicle's heavy machine gun: a hard crack and a short thump
  apc_idle.wav          2.5 s loop   APC diesel at idle: lighter and higher than the tank's
  apc_rev.wav           2.5 s loop   APC diesel driving
  truck_idle.wav        2.5 s loop   truck diesel at idle: a deeper, rougher six-cylinder
  truck_rev.wav         2.5 s loop   truck diesel driving
  wheels_gravel.wav     2.0 s loop   tyres rolling on gravel: stone grains crunching under a low rumble
  vehicle_hit.wav       1.2 s        a shot ringing off armour: a metal impact clang
  vehicle_explode.wav   2.5 s        a vehicle blowing up: a blast, then a secondary rattle of falling metal and fire
  ramp_motor.wav        1.5 s        the APC's rear ramp: an electric motor runs up, the ramp locks with two clunks
  buggy_idle.wav        2.0 s loop   the buggy's small four-cylinder petrol engine at idle: a quick beat and a rasp from its open pipes
  buggy_rev.wav         2.0 s loop   the same engine driving, high-revving
  arty_idle.wav         2.5 s loop   the artillery piece's big six-wheeler diesel at idle: the deepest and slowest of them
  arty_rev.wav          2.5 s loop   the same diesel driving
  arty_fire.wav         3.2 s        the howitzer firing: a long, deep boom, the crack and blast, the report rolling away (echoes)
  arty_whistle.wav      1.6 s        a shell coming in, heard near where it will land: a falling whistle that swells, cut off at impact
  arty_impact.wav       2.6 s        a howitzer shell landing: a deep blast and roar, earth and stones raining down
  arty_deploy.wav       2.4 s        the stabilisers going down: a hydraulic pump, the rams, the spade biting in, the legs locking
  arty_reload.wav       1.6 s        the next round rammed home: the tray, the rammer's chain, the round seating, the breech closing
  engine_crank.wav      1.1 s        a starter cranking an engine that does not catch (a stalled vehicle's restart that failed)
  engine_catch.wav      1.6 s        the same, and the engine catches and roars up (a restart that worked)
  heat_warn.wav         0.5 s        the crew's heat warning: two short tones, high then low
  overheat.wav          2.0 s        a vehicle overheating: steam venting, a valve's ping, the engine cutting out
  vtol_fans.wav         2.0 s loop   the VTOL gunship's two ducted fans: a steady tone in a rush of air
  heli_rotor.wav        2.0 s loop   the helicopter's rotor and turbine: the blades' beat, their swish, a thin whine (reTS plays it by the rotor's speed)

Loops are periodic by construction: every tone is a whole number of cycles in the loop, the noise is generated on the loop's own
spectrum (so it repeats exactly), and events that run past the end of a loop wrap back to its start. The last sample therefore joins
the first with the same step a neighbouring pair of samples has; the script prints that step for each loop so you can check it.
One-shots fade in over 1 ms and out over their last 20 to 60 ms. Every file is scaled so its loudest sample is -1 dBFS (0.891);
the soft limit is not used, so nothing clips. The loudness printed is the RMS of each file.
Deterministic: each sound has its own fixed seed. No third-party material is used.
"""
import os
import sys
import struct
import wave

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'strategy'))
from gunfire_master import loudness, master, presence  # noqa: E402

SR = 22050
PEAK = 10 ** (-1 / 20)     # -1 dBFS
HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_OUT = os.path.join(HERE, '..', 'H9XASH', 'ts', 'sound', 'h9', 'vehicles')


def times(n):
    return np.arange(n) / SR


def band_noise(n, lo, hi, rng):
    """Noise with energy only between lo and hi Hz. It is made on the spectrum of an n-sample block, so it repeats every n samples:
    a loop of this is seamless. Scaled to a peak of 1."""
    f = np.fft.rfftfreq(n, 1 / SR)
    spec = (rng.standard_normal(len(f)) + 1j * rng.standard_normal(len(f))) * ((f >= lo) & (f <= hi))
    x = np.fft.irfft(spec, n)
    return x / np.max(np.abs(x))


def boom(t, f0, f1, tau_f, tau):
    """A low boom: its pitch falls from f0 to f1 over tau_f seconds, and its level dies away over tau seconds."""
    phase = 2 * np.pi * (f1 * t + (f0 - f1) * tau_f * (1 - np.exp(-t / tau_f)))
    return np.exp(-t / tau) * np.sin(phase)


def modal(freqs, amps, taus, dur, rng):
    """A struck metal body: decaying sines at its modes. The modes are not whole-number multiples of each other, so it rings like metal."""
    t = times(int(dur * SR))
    out = np.zeros(len(t))
    for f, a, tau in zip(freqs, amps, taus):
        out += a * np.exp(-t / tau) * np.sin(2 * np.pi * f * t + rng.uniform(0, 2 * np.pi))
    return out * np.minimum(1.0, t / 0.001)


def put(out, t0, sig, loop=False):
    """Add sig into out, starting at t0 seconds. In a loop, what runs past the end comes back at the start, so the loop stays seamless."""
    i = np.arange(len(sig)) + int(round(t0 * SR))
    if loop:
        i %= len(out)
    else:
        keep = i < len(out)
        i, sig = i[keep], sig[keep]
    np.add.at(out, i, sig)


def one_shot(x, release=0.02):
    """The fade in (1 ms) and out (release seconds) of a sound that is not a loop."""
    a = int(0.001 * SR)
    r = int(release * SR)
    x[:a] *= np.linspace(0, 1, a)
    x[-r:] *= np.linspace(1, 0, r)
    return x


def snap(hz, T):
    """The nearest frequency that is a whole number of cycles in a loop of T seconds."""
    return round(hz * T) / T


def diesel(T, firing_hz, rng, rumble, wobble_hz=2.0, wobble=0.08, hiss_level=0.0):
    """A four-stroke diesel. Each cylinder firing is a pulse: a sharp rise and a fall over one firing period, filled with harmonics of the
    firing rate. Alternate firings differ a little, as two banks of cylinders do. firing_hz * T is a whole number (the loop's firings come
    in whole cycles), so the loop joins without a seam."""
    n = int(round(T * SR))
    t = times(n)
    cyc = t * firing_hz
    ph = cyc % 1.0
    bank = np.floor(cyc).astype(int) % 2
    env = np.minimum(1.0, ph / 0.05) * (np.exp(-6 * ph) - np.exp(-6)) / (1 - np.exp(-6))
    body = np.zeros(n)
    for m in range(1, 13):
        body += np.sin(2 * np.pi * m * ph + 0.4 * m) / m ** 0.8
    body *= env * (1.0 + 0.12 * (1 - 2 * bank))
    lfo = 1.0 + wobble * np.sin(2 * np.pi * snap(wobble_hz, T) * t)
    x = body * lfo
    x += rumble * band_noise(n, 35, 200, rng)                     # the exhaust's rumble
    if hiss_level:
        x += hiss_level * band_noise(n, 900, 3000, rng) * (0.4 + 0.6 * env)   # intake hiss, pulsed with the firings
    return x


def tank_idle(rng):
    return diesel(2.5, 24.0, rng, rumble=0.35, wobble_hz=2.0, wobble=0.10)


def tank_rev(rng):
    return diesel(2.5, 40.0, rng, rumble=0.28, hiss_level=0.10, wobble_hz=4.0, wobble=0.06)


def apc_idle(rng):
    return diesel(2.5, 44.0, rng, rumble=0.14, hiss_level=0.03, wobble_hz=2.0, wobble=0.07)


def apc_rev(rng):
    return diesel(2.5, 64.0, rng, rumble=0.10, hiss_level=0.12, wobble_hz=4.0, wobble=0.05)


def truck_idle(rng):
    return diesel(2.5, 20.0, rng, rumble=0.42, hiss_level=0.02, wobble_hz=2.0, wobble=0.12)


def truck_rev(rng):
    return diesel(2.5, 32.0, rng, rumble=0.34, hiss_level=0.06, wobble_hz=4.0, wobble=0.07)


def tank_tracks(rng):
    T = 2.0
    n = int(T * SR)
    out = np.zeros(n)
    links = 14                                    # track links that strike the ground per track per loop
    for side, base in ((0, 1120.0), (1, 905.0)):  # the two tracks ring at slightly different pitches
        for k in range(links):
            slot = (k + 0.5 * side + rng.uniform(-0.10, 0.10)) / links
            t0 = slot * T
            amp = rng.uniform(0.6, 1.0)
            clank = modal([base, base * 2.13, base * 3.37], [1.0, 0.45, 0.2], [0.035, 0.02, 0.01], 0.12, rng)
            click = band_noise(int(0.02 * SR), 800, 5000, rng) * np.exp(-times(int(0.02 * SR)) / 0.003) * 0.6
            thud = modal([95.0], [0.5], [0.03], 0.12, rng)
            put(out, t0, amp * (clank + thud), loop=True)
            put(out, t0, click, loop=True)
    out += 0.05 * band_noise(n, 2500, 4500, rng)  # the sprocket's whine
    return out


def turret_traverse(rng):
    T = 2.0
    n = int(T * SR)
    t = times(n)
    base = snap(620.0, T)                                   # a whole number of cycles in the loop
    sweep = 120.0 * np.sin(2 * np.pi * snap(1.0, T) * t)    # the motor's speed rises and falls once per loop: about 60 Hz either way
    phi = 2 * np.pi * base * t + sweep
    motor = np.sin(phi) + 0.45 * np.sin(2 * phi + 0.3) + 0.2 * np.sin(3 * phi + 1.0)
    hyd = band_noise(n, 1500, 5000, rng) * (0.6 + 0.4 * np.sin(2 * np.pi * snap(2.5, T) * t))
    rumble = band_noise(n, 150, 900, rng)
    return 0.35 * motor + 0.12 * hyd + 0.15 * rumble


def cannon_fire(rng):
    T = 1.5
    n = int(T * SR)
    t = times(n)
    x = boom(t, 68.0, 34.0, 0.12, 0.45)                                # the deep boom
    x += 0.5 * np.exp(-t / 0.7) * np.sin(2 * np.pi * 27.0 * t)        # its sub
    x += 0.35 * np.exp(-t / 0.06) * np.sin(2 * np.pi * 140.0 * t)     # the body of the gun
    x += 0.9 * band_noise(n, 1800, 9000, rng) * np.exp(-t / 0.0045)  # the sharp crack
    x += 0.5 * band_noise(n, 60, 900, rng) * np.exp(-t / 0.22)       # the muzzle blast
    return one_shot(x, release=0.03)


def cannon_reload(rng):
    T = 1.0
    n = int(T * SR)
    t = times(n)
    x = np.zeros(n)
    # the breech block slides home
    put(x, 0.02, modal([520, 1140, 1790], [0.5, 0.4, 0.25], [0.05, 0.03, 0.02], 0.25, rng))
    put(x, 0.02, band_noise(int(0.03 * SR), 1000, 4000, rng) * np.exp(-times(int(0.03 * SR)) / 0.006) * 0.6)
    # the lock snaps shut
    put(x, 0.42, modal([190, 410, 880], [0.9, 0.5, 0.3], [0.09, 0.06, 0.03], 0.4, rng))
    put(x, 0.42, band_noise(int(0.004 * SR), 1500, 6000, rng) * 0.5)
    # a small click as the safety drops
    put(x, 0.70, modal([640, 1500], [0.4, 0.2], [0.03, 0.02], 0.15, rng))
    # the hydraulic rammer's hiss
    x += 0.05 * band_noise(n, 1500, 5000, rng) * np.exp(-np.abs(t - 0.2) / 0.1)
    return one_shot(x, release=0.03)


def shell_impact(rng):
    T = 1.5
    n = int(T * SR)
    t = times(n)
    x = boom(t, 95.0, 30.0, 0.2, 0.32)                              # the blast's thump
    x += 0.7 * band_noise(n, 80, 500, rng) * np.exp(-t / 0.45)     # its rumble
    x += 0.8 * band_noise(n, 1500, 7000, rng) * np.exp(-t / 0.02)  # the crack of the burst
    x += 0.15 * band_noise(n, 2000, 8000, rng) * np.exp(-t / 0.25) # the hiss of shrapnel
    for _ in range(36):                                             # the debris coming down
        m = int(0.02 * SR)
        g = band_noise(m, 400, 3000, rng) * np.exp(-times(m) / 0.005) * rng.uniform(0.1, 0.35)
        put(x, rng.uniform(0.03, 1.1), g)
    return one_shot(x, release=0.04)


def mg_vehicle(rng):
    n = int(0.2 * SR)
    t = times(n)
    x = band_noise(n, 500, 6000, rng) * np.exp(-t / 0.012)           # the crack
    x += 0.9 * np.exp(-t / 0.035) * np.sin(2 * np.pi * 90.0 * t)      # the thump
    x += 0.3 * band_noise(n, 150, 900, rng) * np.exp(-t / 0.05)       # the body of the shot
    return one_shot(x, release=0.02)


def ramp_motor(rng):
    T = 1.5
    n = int(T * SR)
    t = times(n)
    # the motor runs up to speed: its pitch climbs from 200 Hz to 340 Hz over about 0.4 s
    phase = 2 * np.pi * (200.0 * t + 140.0 * 0.4 * (1 - np.exp(-t / 0.4)))
    motor = np.sin(phase) + 0.5 * np.sin(2 * phase + 0.3) + 0.25 * np.sin(3 * phase + 1.1)
    env = np.minimum(1.0, t / 0.08) * np.where(t < 1.15, 1.0, np.exp(-(t - 1.15) / 0.07))
    x = 0.45 * motor * env
    x += 0.08 * band_noise(n, 1500, 3000, rng) * env                 # the gears
    put(x, 0.0, modal([150, 400], [0.8, 0.4], [0.04, 0.02], 0.12, rng))  # the ramp unlocks
    put(x, 1.22, modal([95, 240], [0.9, 0.4], [0.06, 0.03], 0.2, rng))  # the ramp locks home
    return one_shot(x, release=0.05)


def wheels_gravel(rng):
    T = 2.0
    n = int(T * SR)
    t = times(n)
    out = np.zeros(n)
    for _ in range(360):                                             # stones under the tyre
        m = int(0.006 * SR)
        g = band_noise(m, 1500, 6000, rng) * np.exp(-times(m) / 0.0015) * rng.uniform(0.2, 0.7)
        put(out, rng.uniform(0, T), g, loop=True)
    out += 0.5 * band_noise(n, 40, 420, rng) * (1.0 + 0.2 * np.sin(2 * np.pi * snap(1.0, T) * t))
    return out


def vehicle_hit(rng):
    n = int(1.2 * SR)
    t = times(n)
    x = modal([373, 912, 1431, 2298, 3307], [1.0, 0.7, 0.5, 0.35, 0.2], [0.5, 0.35, 0.22, 0.12, 0.06], 1.2, rng)
    x += 0.5 * band_noise(n, 1500, 7000, rng) * np.exp(-t / 0.0025)   # the strike
    return one_shot(x, release=0.04)


def vehicle_explode(rng):
    T = 2.5
    n = int(T * SR)
    t = times(n)
    x = boom(t, 80.0, 22.0, 0.3, 0.7)                                  # the blast
    x += 0.9 * band_noise(n, 1200, 8000, rng) * np.exp(-t / 0.03)     # its crack
    x += 0.6 * band_noise(n, 60, 600, rng) * np.exp(-t / 0.9)         # the roar
    x += 0.25 * band_noise(n, 1000, 4000, rng) * np.exp(-t / 0.5)
    for _ in range(45):                                                # the secondary rattle: metal coming apart and falling
        t0 = rng.uniform(0.8, 2.3)
        freqs = rng.uniform(500, 2600, 3)
        sig = modal(freqs, [1.0, 0.6, 0.4], [0.05, 0.08, 0.12], 0.35, rng)
        put(x, t0, sig * rng.uniform(0.15, 0.4) * np.exp(-(t0 - 0.8) / 0.7))
    for _ in range(120):                                               # the fire crackling
        m = int(0.004 * SR)
        g = band_noise(m, 2000, 7000, rng) * np.exp(-times(m) / 0.002) * rng.uniform(0.05, 0.15)
        put(x, rng.uniform(0.1, 2.4), g)
    return one_shot(x, release=0.06)


# ---- M3's later vehicles: the buggy, the artillery piece, and what heat and stalls sound like --------------------------------------

def petrol(T, firing_hz, rng, rasp, rumble, wobble_hz=3.0, wobble=0.05):
    """A small, high-revving four-cylinder petrol engine: the diesel's pulses at a higher rate, less rumble, and a rasp of exhaust
    noise pulsed with each firing (the open pipes of a buggy). firing_hz * T is whole, so the loop is seamless."""
    n = int(round(T * SR))
    t = times(n)
    ph = (t * firing_hz) % 1.0
    env = np.minimum(1.0, ph / 0.04) * np.exp(-4.5 * ph)
    x = diesel(T, firing_hz, rng, rumble=rumble, wobble_hz=wobble_hz, wobble=wobble, hiss_level=0.04)
    x += rasp * band_noise(n, 700, 4200, rng) * (0.25 + 0.75 * env)
    x += 0.10 * np.sin(2 * np.pi * snap(firing_hz * 2, T) * t)      # the second-order buzz of four cylinders
    return x


def buggy_idle(rng):
    return petrol(2.0, 31.0, rng, rasp=0.22, rumble=0.10, wobble_hz=2.0, wobble=0.09)


def buggy_rev(rng):
    return petrol(2.0, 88.0, rng, rasp=0.34, rumble=0.06, wobble_hz=4.0, wobble=0.04)


def arty_idle(rng):
    return diesel(2.5, 18.0, rng, rumble=0.46, hiss_level=0.03, wobble_hz=1.6, wobble=0.12)


def arty_rev(rng):
    return diesel(2.5, 30.0, rng, rumble=0.38, hiss_level=0.08, wobble_hz=3.2, wobble=0.07)


def arty_fire(rng):
    """The howitzer: a much bigger, longer boom than the tank's gun, a hard crack, the blast, and the report rolling away over the land."""
    T = 3.2
    n = int(T * SR)
    t = times(n)
    x = 1.1 * boom(t, 58.0, 22.0, 0.22, 0.75)                         # the boom
    x += 0.6 * np.exp(-t / 1.2) * np.sin(2 * np.pi * 19.0 * t)        # the sub
    x += 1.0 * band_noise(n, 1500, 9000, rng) * np.exp(-t / 0.006)    # the crack
    x += 0.7 * band_noise(n, 50, 800, rng) * np.exp(-t / 0.35)        # the muzzle blast
    for k, (t0, level) in enumerate(((0.45, 0.35), (0.95, 0.22), (1.6, 0.14))):   # echoes off far ground
        m = n - int(t0 * SR)
        echo = level * band_noise(m, 40, 420, rng) * np.exp(-times(m) / (0.5 + 0.2 * k))
        put(x, t0, echo)
    return one_shot(x, release=0.08)


def arty_whistle(rng):
    """A shell coming in: a falling whistle that swells as it nears, over the rush of air, cut off where it lands."""
    T = 1.6
    n = int(T * SR)
    t = times(n)
    f = 2300.0 * np.exp(-t / 1.6) + 450.0                             # the pitch falls (the shell's Doppler as it comes down)
    phase = 2 * np.pi * np.cumsum(f) / SR
    swell = (t / T) ** 1.8
    x = swell * (np.sin(phase) + 0.25 * np.sin(2 * phase + 0.4))
    x += 0.35 * swell * band_noise(n, 600, 3500, rng)                 # the air
    x *= np.minimum(1.0, (T - t) / 0.01)                              # cut off at the impact
    return x * np.minimum(1.0, t / 0.05)


def arty_impact(rng):
    """A howitzer shell landing: a deep blast, a roar, earth and stones raining down for a second and more."""
    T = 2.6
    n = int(T * SR)
    t = times(n)
    x = 1.1 * boom(t, 85.0, 20.0, 0.28, 0.6)
    x += 0.9 * band_noise(n, 1200, 8000, rng) * np.exp(-t / 0.025)
    x += 0.8 * band_noise(n, 50, 500, rng) * np.exp(-t / 0.7)
    for _ in range(90):                                                # earth and stones coming down
        m = int(0.015 * SR)
        g = band_noise(m, 300, 3500, rng) * np.exp(-times(m) / 0.004) * rng.uniform(0.08, 0.3)
        put(x, rng.uniform(0.25, 2.2), g)
    return one_shot(x, release=0.08)


def arty_deploy(rng):
    """The stabilisers going down: a hydraulic pump labouring, the rams' hiss, the spade biting into the ground and the legs locking."""
    T = 2.4
    n = int(T * SR)
    t = times(n)
    pump = snap(95.0, T)
    env = np.minimum(1.0, t / 0.15) * np.where(t < 1.9, 1.0, np.exp(-(t - 1.9) / 0.08))
    phi = 2 * np.pi * pump * t + 0.6 * np.sin(2 * np.pi * 3.0 * t)
    x = 0.35 * env * (np.sin(phi) + 0.6 * np.sin(2 * phi + 0.5) + 0.3 * np.sin(3 * phi + 1.3))
    x += 0.16 * env * band_noise(n, 1800, 6000, rng)                  # the rams
    put(x, 0.05, modal([210, 520], [0.7, 0.3], [0.05, 0.03], 0.2, rng))         # the locks let go
    put(x, 1.35, 0.9 * modal([70, 160], [1.0, 0.5], [0.12, 0.05], 0.5, rng))    # the spade bites
    put(x, 1.35, 0.4 * band_noise(int(0.3 * SR), 100, 900, rng) * np.exp(-times(int(0.3 * SR)) / 0.08))
    put(x, 1.95, modal([120, 330, 760], [0.9, 0.5, 0.25], [0.08, 0.05, 0.03], 0.35, rng))  # the legs lock
    return one_shot(x, release=0.06)


def arty_reload(rng):
    """The next round rammed home: the tray swings, the rammer's chain, the round seats, the breech block closes."""
    T = 1.6
    n = int(T * SR)
    x = np.zeros(n)
    put(x, 0.02, modal([430, 980], [0.5, 0.25], [0.04, 0.03], 0.2, rng))
    chain = band_noise(int(0.5 * SR), 900, 4000, rng) * np.sin(np.pi * np.arange(int(0.5 * SR)) / int(0.5 * SR)) * 0.22
    put(x, 0.25, chain)
    put(x, 0.78, modal([150, 360, 700], [1.0, 0.5, 0.3], [0.1, 0.06, 0.03], 0.4, rng))   # the round seats
    put(x, 1.15, modal([240, 610, 1300], [0.9, 0.45, 0.25], [0.07, 0.05, 0.03], 0.35, rng))  # the breech closes
    return one_shot(x, release=0.04)


def engine_crank(rng):
    """A starter turning an engine that will not catch: the motor's whine under the chug of each compression."""
    T = 1.1
    n = int(T * SR)
    t = times(n)
    chug = 9.0                                                         # compressions a second
    ph = (t * chug) % 1.0
    env = np.minimum(1.0, t / 0.05) * np.where(t < 0.95, 1.0, np.exp(-(t - 0.95) / 0.04))
    motor = np.sin(2 * np.pi * 380.0 * t) + 0.4 * np.sin(2 * np.pi * 760.0 * t + 0.4)
    x = 0.18 * motor * env * (0.6 + 0.4 * np.cos(2 * np.pi * ph))
    x += 0.7 * env * np.exp(-6 * ph) * np.sin(2 * np.pi * 70.0 * t)  # each compression
    x += 0.10 * env * band_noise(n, 1500, 5000, rng)
    return one_shot(x, release=0.04)


def engine_catch(rng):
    """The engine catches: two cranks, a cough, and it roars up to speed."""
    T = 1.6
    n = int(T * SR)
    t = times(n)
    x = np.zeros(n)
    crank = engine_crank(rng)[: int(0.45 * SR)]
    put(x, 0.0, crank)
    k = int(0.4 * SR)
    tt = times(n - k)
    rate = 18.0 + 30.0 * (1 - np.exp(-tt / 0.25))                     # the firings speed up as it catches
    ph = np.cumsum(rate) / SR % 1.0
    env = np.exp(-5 * ph) * np.minimum(1.0, tt / 0.03) * np.where(tt < 1.0, 1.0, np.exp(-(tt - 1.0) / 0.1))
    body = np.zeros(len(tt))
    for m in range(1, 9):
        body += np.sin(2 * np.pi * m * ph) / m
    put(x, 0.4, 0.8 * body * env + 0.3 * band_noise(len(tt), 40, 300, rng) * np.exp(-tt / 0.5))
    return one_shot(x, release=0.06)


def heat_warn(rng):
    """The crew's heat warning: two short tones, high then low."""
    T = 0.5
    n = int(T * SR)
    t = times(n)
    x = np.where(t < 0.2, np.sin(2 * np.pi * 1180.0 * t), 0.0) + np.where((t > 0.25) & (t < 0.45), np.sin(2 * np.pi * 880.0 * t), 0.0)
    x = x * 0.6 + 0.2 * np.sign(x) * np.abs(x) ** 3
    return one_shot(x, release=0.02)


def overheat(rng):
    """A vehicle overheats: a burst of steam venting, a coolant valve's ping, the engine cutting out."""
    T = 2.0
    n = int(T * SR)
    t = times(n)
    x = 0.8 * band_noise(n, 1800, 9000, rng) * np.minimum(1.0, t / 0.04) * np.exp(-t / 0.7)
    x += 0.3 * band_noise(n, 300, 1500, rng) * np.exp(-t / 0.4)
    put(x, 0.05, 0.5 * modal([1620, 3900], [1.0, 0.4], [0.25, 0.1], 0.6, rng))
    put(x, 0.1, 0.6 * boom(times(int(0.5 * SR)), 60.0, 30.0, 0.1, 0.15))
    return one_shot(x, release=0.06)


def heli_rotor(rng):
    """A helicopter from near by: each blade's pass is a low thump and a swish of air (11 passes a second: a whole number in the
    loop), over the turbine's steady whine and the gearbox's hum. reTS plays it from pitch 45 (the rotor starting) to 113."""
    T, passes = 2.0, 11.0
    n = int(round(T * SR))
    t = times(n)
    ph = (t * passes) % 1.0
    beat = np.exp(-9 * ph) * np.minimum(1.0, ph / 0.03)                 # a pass: sharp, then gone
    x = 0.9 * beat * np.sin(2 * np.pi * (2 * ph + 3 * ph * np.exp(-6 * ph)))  # the thump, falling in pitch within the pass
    x += 0.5 * band_noise(n, 60, 260, rng) * (0.35 + 0.65 * beat)        # the air it moves
    x += 0.30 * band_noise(n, 500, 2600, rng) * (0.2 + 0.8 * np.exp(-5 * ((ph + 0.5) % 1.0)))  # the swish, between the thumps
    for hz, a in ((snap(880, T), 0.05), (snap(1790, T), 0.035), (snap(132, T), 0.10)):
        x += a * np.sin(2 * np.pi * hz * t)                              # the turbine's whine and the gearbox
    x += 0.05 * band_noise(n, 3000, 7000, rng)
    return x * (1.0 + 0.05 * np.sin(2 * np.pi * snap(1.5, T) * t))


def vtol_fans(rng):
    """The VTOL's two ducted fans from near by: a steady blade tone and its overtones, the two fans a little apart so that it breathes, in a
    broad rush of air; no beat of blades. reTS plays it from pitch 45 (starting) to 113."""
    T = 2.0
    n = int(round(T * SR))
    t = times(n)
    x = np.zeros(n)
    for hz in (snap(176, T), snap(178.5, T)):
        for k, a in ((1, 0.34), (2, 0.22), (3, 0.15), (4, 0.07), (6, 0.04)):
            x += a * np.sin(2 * np.pi * hz * k * t + 0.7 * k)
    breath = 1.0 + 0.10 * np.sin(2 * np.pi * snap(2.5, T) * t)
    x += 0.55 * band_noise(n, 90, 420, rng) * breath                    # the air in the ducts
    x += 0.42 * band_noise(n, 420, 2400, rng)                            # and out of them
    x += 0.12 * band_noise(n, 2400, 7000, rng)
    for hz, a in ((snap(1330, T), 0.05), (snap(2510, T), 0.03), (snap(66, T), 0.16)):
        x += a * np.sin(2 * np.pi * hz * t)                              # the turbines and the shafts
    return x * breath


SOUNDS = (
    ('tank_idle', tank_idle, True),
    ('tank_rev', tank_rev, True),
    ('tank_tracks', tank_tracks, True),
    ('turret_traverse', turret_traverse, True),
    ('cannon_fire', cannon_fire, False),
    ('cannon_reload', cannon_reload, False),
    ('shell_impact', shell_impact, False),
    ('mg_vehicle', mg_vehicle, False),
    ('apc_idle', apc_idle, True),
    ('apc_rev', apc_rev, True),
    ('truck_idle', truck_idle, True),
    ('truck_rev', truck_rev, True),
    ('wheels_gravel', wheels_gravel, True),
    ('vehicle_hit', vehicle_hit, False),
    ('vehicle_explode', vehicle_explode, False),
    ('ramp_motor', ramp_motor, False),
    ('buggy_idle', buggy_idle, True),
    ('buggy_rev', buggy_rev, True),
    ('arty_idle', arty_idle, True),
    ('arty_rev', arty_rev, True),
    ('arty_fire', arty_fire, False),
    ('arty_whistle', arty_whistle, False),
    ('arty_impact', arty_impact, False),
    ('arty_deploy', arty_deploy, False),
    ('arty_reload', arty_reload, False),
    ('engine_crank', engine_crank, False),
    ('engine_catch', engine_catch, False),
    ('heat_warn', heat_warn, False),
    ('overheat', overheat, False),
    ('heli_rotor', heli_rotor, True),
    ('vtol_fans', vtol_fans, True),
)

SEEDS = {name: 9000 + i for i, (name, _, _) in enumerate(SOUNDS)}


# The shots and blasts, brought up beside the ten guns' (tools/strategy/gun_loudness.mjs): they peaked at full scale and still were 10 dB and
# more quieter than a rifle, nearly all of them below 200 Hz. Loudness (LUFS over the loudest 400 ms), dB more above 500 Hz.
LOUD = {'cannon_fire': (-9.0, 8), 'shell_impact': (-9.0, 4), 'mg_vehicle': (-11.0, 0), 'vehicle_explode': (-8.5, 4), 'arty_fire': (-8.5, 6),
        'arty_impact': (-8.0, 5)}


def write_wav(path, x, loop=False):
    pcm = np.round(np.clip(x, -1.0, 1.0) * 32767).astype('<i2')
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    if loop:
        add_cue(path)


def add_cue(path):
    """A loop's 'cue ' chunk: one cue point at sample 0. GoldSrc and Xash loop a sound only when its WAV has one (from that point
    to the end); without it a loop plays once and stops."""
    with open(path, 'rb') as f:
        data = bytearray(f.read())
    # 'cue ', size 28, 1 point: id 0, position 0, chunk 'data', chunk start 0, block start 0, sample offset 0
    cue = struct.pack('<4sIIII4sIII', b'cue ', 28, 1, 0, 0, b'data', 0, 0, 0)
    data += cue
    struct.pack_into('<I', data, 4, len(data) - 8)  # the RIFF size
    with open(path, 'wb') as f:
        f.write(data)


def db(v):
    return 20 * np.log10(v) if v > 0 else float('-inf')


def main(out_dir, only=()):
    os.makedirs(out_dir, exist_ok=True)
    for name, make, is_loop in SOUNDS:
        if only and name not in only:
            continue
        rng = np.random.default_rng(SEEDS[name])
        x = make(rng)
        x = x / np.max(np.abs(x)) * PEAK                  # peak at -1 dBFS
        if name in LOUD:
            x = master(presence(x, LOUD[name][1], SR), LOUD[name][0], SR)
        path = os.path.join(out_dir, name + '.wav')
        write_wav(path, x, is_loop)
        rms = np.sqrt(np.mean(x ** 2))
        line = '%-17s %6.3f s  peak %.3f (%.2f dBFS)  rms %.3f (%.1f dBFS)' % (name, len(x) / SR, np.max(np.abs(x)), db(np.max(np.abs(x))), rms, db(rms))
        if name in LOUD:
            line += '  %.1f LUFS' % loudness(x, SR)
        if is_loop:
            step = abs(x[0] - x[-1])
            typical = np.percentile(np.abs(np.diff(x)), 99)
            line += '  loop join step %.5f (99th pct sample step %.5f)' % (step, typical)
        print(line)


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else DEFAULT_OUT, sys.argv[2:])   # <folder> <names...>: those alone
