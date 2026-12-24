"""The garden of ts_duel_katanadojo: h9/dojo/chimes.wav, glass wind chimes (furin) in a light wind, made from damped sine waves alone,
no recording. 24 seconds that loop: whatever still rings at the end goes on at the start. 22050 Hz, 16 bit, mono, with the loop's cue.
python make-chime-sounds.py <folder>"""
import sys, os, struct
import numpy as np
RATE, LONG = 22050, 24.0
# a small glass bell's partials, and the notes the bells hang in: D, E flat, G, A, B flat (the old "in" scale), high up
BELL = ((1.0, 1.0, .9), (2.32, .42, 1.7), (4.25, .2, 3.0), (6.63, .09, 5.0))
NOTES = (1174.7, 1244.5, 1568.0, 1760.0, 1864.7, 2349.3)

def main(folder):
    n = int(RATE * LONG); out = np.zeros(n); r = np.random.RandomState(9)
    at = .8
    while at < LONG - .5:  # gusts: a few touches close together, then a rest
        hard = r.uniform(.35, 1)
        for _ in range(r.randint(2, 6)):
            base, vol = NOTES[r.randint(len(NOTES))] * r.uniform(.998, 1.002), hard * r.uniform(.4, 1)
            t = np.arange(int(RATE * 5)) / RATE; x = np.zeros(len(t))
            for k, v, d in BELL:
                if base * k < RATE * .46:
                    x += v * np.sin(2 * np.pi * base * k * t + r.uniform(0, 6.28)) * np.exp(-t * d) * (1 + .12 * np.sin(2 * np.pi * r.uniform(3, 6) * t))
            x *= np.minimum(t / .002, 1) * np.minimum((5 - t) / .4, 1) * vol
            np.add.at(out, (int(at * RATE) + np.arange(len(x))) % n, x)
            at += r.uniform(.09, .55)
        at += r.uniform(1.6, 4.2)
    out *= .5 / np.abs(out).max()
    data = np.round(out * 32767).astype('<i2').tobytes()
    cue = struct.pack('<I', 1) + struct.pack('<II4sIII', 1, 0, b'data', 0, 0, 0)
    body = b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 1, RATE, RATE * 2, 2, 16) + b'data' + struct.pack('<I', len(data)) + data + b'cue ' + struct.pack('<I', len(cue)) + cue
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, 'chimes.wav'), 'wb') as f: f.write(b'RIFF' + struct.pack('<I', len(body)) + body)
    print('chimes.wav: %.0f s, peak %.2f, rms %.3f' % (LONG, np.abs(out).max(), np.sqrt((out ** 2).mean())))

main(sys.argv[1])
