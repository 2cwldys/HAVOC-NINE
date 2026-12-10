"""The ship's sounds, made here from noise (nothing to license): ship_thrust.wav, a 3 s loop (a cue chunk at 0 makes the engine
loop it; its end is blended into its start), ship_clamp.wav, the landing clamps and a hiss of venting, space_ambience.wav, the
quiet air of open space aboard, an 8 s loop that swells and settles twice in it (arp_h9_ships_ambience), and ship_cutoff.wav,
the thrusters cutting out at the end of a cruise with a thump through the hull (arp_h9_ships_cruise). 22050 Hz, 16-bit mono.
Each sound has a random generator of its own, so the ones made before stay the same, byte for byte."""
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

# ---- space_ambience.wav: soft air (pink-ish noise, little above 3 kHz) and a low hum of the ship's machines, slowly swelling
amb = random.Random(31)
n, fade = RATE * 8, RATE
white = [amb.uniform(-1, 1) for _ in range(n + fade)]
air = lowpass(lowpass(white, 3000), 1200)
air = [a - b for a, b in zip(air, lowpass(air, 60))]
deep = lowpass(lowpass(white, 70), 70)
raw = []
for i in range(n + fade):
    t = i / RATE
    # two slow swells in the loop: periodic over its 8 s, so the loop point does not show
    swell = 0.78 + 0.22 * math.sin(2 * math.pi * 2 * t / 8.0)
    hum = 0.05 * math.sin(2 * math.pi * 55 * t) + 0.025 * math.sin(2 * math.pi * 110 * t + 0.7)
    raw.append(swell * air[i] + 2.4 * deep[i] + hum)
loop = raw[:n]
for i in range(fade):
    k = i / fade
    loop[i] = raw[i] * math.sqrt(k) + raw[n + i] * math.sqrt(1 - k)
write("space_ambience.wav", normal(loop, 0.8), loop=True)

# ---- ship_cutoff.wav: the roar's last breath, a thump through the hull and a clank, then the hiss of the nozzles venting
cut = random.Random(47)
m = int(RATE * 1.6)
white = [cut.uniform(-1, 1) for _ in range(m)]
low = lowpass(white, 200)
roar = [x - y for x, y in zip(lowpass(lowpass(white, 2000), 2000), low)]
out = [0.0] * m
for i in range(m):
    t = i / RATE
    out[i] += 0.9 * roar[i] / 0.35 * math.exp(-t * 7)
    out[i] += 1.1 * math.exp(-t * 11) * math.sin(2 * math.pi * 46 * t)
    if t >= 0.03:
        u = t - 0.03
        out[i] += 0.45 * math.exp(-u * 24) * (math.sin(2 * math.pi * 190 * u) + 0.6 * math.sin(2 * math.pi * 523 * u))
    if t >= 0.12:
        u = t - 0.12
        out[i] += 0.12 * white[i] * min(1, u * 10) * math.exp(-u * 3.2)
write("ship_cutoff.wav", normal(out, 0.9))
