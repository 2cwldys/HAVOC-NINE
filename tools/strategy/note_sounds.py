"""Makes the Strategy notices' four soft sounds (H9's own, synthesised: no third-party material):
    python note_sounds.py <out folder>   -> note_info.wav note_good.wav note_warn.wav note_alert.wav (22050 Hz, 16-bit, mono)"""
import math, os, struct, sys, wave

RATE = 22050


def tone(freqs, dur, vol=0.5, decay=9.0, harm=0.18, square=0.0):
    n = int(RATE * dur)
    out = []
    for i in range(n):
        t = i / RATE
        env = min(1.0, t / 0.004) * math.exp(-decay * t)
        s = 0.0
        for f in freqs:
            ph = 2 * math.pi * f * t
            v = math.sin(ph) + harm * math.sin(2 * ph)
            if square:
                v += square * (1.0 if math.sin(ph) >= 0 else -1.0) * 0.35
            s += v
        out.append(vol * env * s / len(freqs))
    return out


def silence(dur):
    return [0.0] * int(RATE * dur)


def write(path, samples):
    peak = max(1e-6, max(abs(x) for x in samples))
    k = min(1.0, 0.9 / peak)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, x * k)) * 32000)) for x in samples))


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    info = tone([880], 0.07, 0.45, 30) + tone([1320], 0.16, 0.45, 18)
    good = tone([1046.5], 0.07, 0.4, 28) + tone([1318.5], 0.07, 0.4, 28) + tone([1568, 2093], 0.28, 0.42, 10)
    warn = tone([660], 0.11, 0.55, 14, 0.3) + silence(0.05) + tone([660], 0.16, 0.55, 12, 0.3)
    alert = []
    for f in (988, 880, 740):
        alert += tone([f], 0.085, 0.6, 10, 0.25, 0.4) + silence(0.035)
    alert += tone([587], 0.22, 0.55, 8, 0.25, 0.4)
    for name, s in (("note_info", info), ("note_good", good), ("note_warn", warn), ("note_alert", alert)):
        # a soft tail so nothing clicks at the end
        tail = int(RATE * 0.01)
        for i in range(tail):
            s[-1 - i] *= i / tail
        write(os.path.join(out, name + ".wav"), s)
        print(name, round(len(s) / RATE, 2), "s")


if __name__ == "__main__":
    main()
