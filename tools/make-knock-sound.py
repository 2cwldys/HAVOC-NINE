"""The knock on a property's door (ARP_H9Ctx, the menu of the use key on a door): three raps of the knuckles on a wooden door.
Made from decaying sine waves (the door's panel and frame ringing) and a short burst of filtered noise (the knuckle) alone: no outside material,
so the file is HAVOC 9's own. 22050 Hz, 16 bit, mono; the standard library only.
usage: python tools/make-knock-sound.py <outfile.wav>    (the game's file: H9XASH/ts/sound/h9/ctx/knock.wav)"""
import math
import random
import struct
import sys
import wave

SR = 22050
rng = random.Random(9)

# the door's modes: frequency (Hz), loudness, how fast it dies away (seconds); a hollow panel rings low and short
MODES = ((96.0, 0.55, 0.060), (182.0, 1.00, 0.045), (311.0, 0.70, 0.032), (486.0, 0.42, 0.022), (742.0, 0.25, 0.014), (1130.0, 0.12, 0.008))

# the raps: when (seconds), how hard, and a small change of pitch each (a hand never strikes the same spot twice)
RAPS = ((0.02, 1.00, 1.000), (0.21, 0.86, 1.012), (0.40, 0.93, 0.994))

n = int(SR * 0.80)
out = [0.0] * n

for at, hard, bend in RAPS:
    start = int(at * SR)

    # the panel and the frame, each mode from a phase of its own
    for hz, amp, tau in MODES:
        phase = rng.random() * 2 * math.pi
        f = hz * bend
        for i in range(int(tau * 7 * SR)):
            if start + i >= n:
                break
            t = i / SR
            # a millisecond of attack, so the start does not click
            attack = min(1.0, t / 0.001)
            out[start + i] += hard * amp * attack * math.exp(-t / tau) * math.sin(2 * math.pi * f * t + phase)

    # the knuckle: noise of a few milliseconds through a one-pole low pass
    s = 0.0
    a = 1.0 - math.exp(-2 * math.pi * 2600 / SR)
    for i in range(int(0.012 * SR)):
        if start + i >= n:
            break
        s += a * (rng.uniform(-1, 1) - s)
        out[start + i] += hard * 0.9 * s * math.exp(-i / SR / 0.0025)

# a gentle compressor on each tap: a soft clip (tanh) that lifts the ringing after each rap towards its start, so the knock is heard
# clearly and not only its first millisecond; then the whole is brought to a peak of PEAK. DRIVE is how hard the soft clip works.
PEAK = 0.966   # -0.30 dBFS: as loud as it goes without touching full scale
DRIVE = 2.7
peak = max(abs(v) for v in out)
out = [math.tanh(DRIVE * v / peak) / math.tanh(DRIVE) for v in out]
gain = PEAK / max(abs(v) for v in out)

# the last 20 milliseconds fade to nothing
fade = int(0.02 * SR)
for i in range(fade):
    out[n - 1 - i] *= i / fade

pcm = b''.join(struct.pack('<h', int(max(-1.0, min(1.0, v * gain)) * 32767)) for v in out)

with wave.open(sys.argv[1], 'wb') as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(SR)
    w.writeframes(pcm)

rms = math.sqrt(sum((v * gain) ** 2 for v in out) / n)
print('knock %.2f s, peak %.2f (%.2f dBFS), rms %.3f (%.1f dBFS)' % (n / SR, PEAK, 20 * math.log10(PEAK), rms, 20 * math.log10(rms)))
