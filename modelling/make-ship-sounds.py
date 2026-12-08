"""The ship's sounds, made here from noise (nothing to license): ship_thrust.wav, a 3 s loop (a cue chunk at 0 makes the engine
loop it; its end is blended into its start), and ship_clamp.wav, the landing clamps and a hiss of venting. 22050 Hz, 16-bit mono."""
import math, os, random, struct

RATE = 22050
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "H9XASH", "ts", "sound", "h9")
os.makedirs(OUT, exist_ok=True)
rnd = random.Random(9)


def lowpass(x, hz):
    a = 1 - math.exp(-2 * math.pi * hz / RATE)
    y, out = 0.0, []
    for v in x:
        y += a * (v - y)
        out.append(y)
    return out


def normal(x, peak):
    m = max(abs(v) for v in x) or 1
    return [v * peak / m for v in x]


def write(name, x, loop=False):
    data = b"".join(struct.pack("<h", max(-32767, min(32767, int(v * 32767)))) for v in x)
    fmt = struct.pack("<HHIIHH", 1, 1, RATE, RATE * 2, 2, 16)
    body = b"WAVE" + b"fmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data
    if loop:
        body += b"cue " + struct.pack("<I", 28) + struct.pack("<I", 1) + struct.pack("<II4sIII", 1, 0, b"data", 0, 0, 0)
    open(OUT + "/" + name, "wb").write(b"RIFF" + struct.pack("<I", len(body)) + body)
    print(name, len(body) + 8, "bytes", round(len(x) / RATE, 2), "s")


n, fade = RATE * 3, RATE // 2
white = [rnd.uniform(-1, 1) for _ in range(n + fade)]
# most of it between 200 and 2000 Hz, which small speakers play; the rumble under it is for the ones that can
low = lowpass(white, 200)
rumble = normal(lowpass(lowpass(white, 90), 90), 0.45)
roar = normal([x - y for x, y in zip(lowpass(lowpass(white, 2000), 2000), low)], 1.0)
hiss = [v * 0.08 for v in white]
raw = [a + b + c for a, b, c in zip(rumble, roar, hiss)]
loop = raw[:n]
for i in range(fade):
    k = i / fade
    loop[i] = raw[i] * math.sqrt(k) + raw[n + i] * math.sqrt(1 - k)
write("ship_thrust.wav", normal(loop, 0.9), loop=True)

m = int(RATE * 1.8)
out = [0.0] * m
for at, pitch in ((0.0, 70), (0.22, 58)):
    for i in range(int(at * RATE), m):
        t = i / RATE - at
        out[i] += math.exp(-t * 9) * (math.sin(2 * math.pi * pitch * t) + 0.5 * math.sin(2 * math.pi * pitch * 3.7 * t) + 0.35 * rnd.uniform(-1, 1) * math.exp(-t * 30))
for i in range(int(0.45 * RATE), m):
    t = i / RATE - 0.45
    out[i] += 0.16 * rnd.uniform(-1, 1) * min(1, t * 12) * math.exp(-t * 2.6)
write("ship_clamp.wav", normal(out, 0.9))
