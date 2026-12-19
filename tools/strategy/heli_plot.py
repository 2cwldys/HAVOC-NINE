"""heli_plot.py -- a picture of a helicopter flight's telemetry (docs/STRATEGY.txt 8.11).

    heli_test csv flight.csv          (reTS/dlls/tests/heli_test.cpp: the flight model alone, no game)
    python tools/strategy/heli_plot.py flight.csv flight.png ["a title" ["a line under it"]]

It also draws a flight recorded from a running server (h9_heli_state through rcon: the same columns, with a "leg" column that
names each leg and no landed or struck).

One column of small charts over the same seconds, each with one axis: the height, the speed over the ground, the pitch and the roll,
the collective and the rotor; beside them the path from above. The keys held are written over each leg. Pillow only.
"""
import csv
import sys

from PIL import Image, ImageDraw, ImageFont

SURFACE, INK, INK2, GRID = "#ffffff", "#191919", "#666666", "#e6e6e6"
BLUE, ORANGE, BAND = "#257de0", "#f47230", "#f4f4f4"
S = 2  # drawn at twice the size


def font(size, bold=False):
    for name in (("arialbd.ttf", "DejaVuSans-Bold.ttf") if bold else ("arial.ttf", "DejaVuSans.ttf")):
        try:
            return ImageFont.truetype(name, size * S)
        except OSError:
            pass
    return ImageFont.load_default()


def keys(bits, look, leg=""):
    if leg:
        return leg
    if bits < 0:
        return "nobody flying"
    names = [(8, "W"), (16, "S"), (512, "A"), (1024, "D"), (2, "jump"), (4, "duck")]
    held = "+".join(n for b, n in names if bits & b) or "no key"
    return held


def ticks(lo, hi, n=4):
    span = hi - lo
    step = 1
    for mag in (0.01, 0.1, 1, 10, 100, 1000, 10000):
        for m in (1, 2, 5):
            if span / (mag * m) <= n:
                step = mag * m
                break
        else:
            continue
        break
    first = int(lo / step) * step
    if first < lo:
        first += step
    out = []
    v = first
    while v <= hi + 1e-9:
        out.append(round(v, 6))
        v += step
    return out


def main(src, dst, title=None, under=None):
    rows = list(csv.DictReader(open(src, newline="")))
    for r in rows:  # a recorded flight: "off" is nobody flying, an empty look is none, and it has no landed or struck
        r["keys"] = "-1" if r["keys"] in ("off", "") else r["keys"]
        r["look"] = r["look"] or "-1"
        r.setdefault("landed", "0")
        r.setdefault("struck", "0")
    t = [float(r["t"]) for r in rows]
    col = lambda k: [float(r[k]) for r in rows]
    x, y, z = col("x"), col("y"), col("z")
    speed = [(float(r["vx"]) ** 2 + float(r["vy"]) ** 2) ** 0.5 for r in rows]
    # the legs: where the keys or the look change
    legs = []
    for i, r in enumerate(rows):
        k = (int(r["keys"]), r["look"], r.get("leg", ""))
        if not legs or legs[-1][2] != k:
            legs.append([i, i, k])
        legs[-1][1] = i
    W, H = 1500 * S, 980 * S
    img = Image.new("RGB", (W, H), SURFACE)
    d = ImageDraw.Draw(img)
    f_title, f_lab, f_small = font(17, True), font(12), font(11)
    d.text((40 * S, 22 * S), title or "Helicopter flight model: one scripted flight (no game: h9_heli_move.h alone)", fill=INK, font=f_title)
    d.text((40 * S, 48 * S), under if title else "Take off, dash, turn, climb, brake to a hover, come down with duck held, take off again, then nobody at the stick from height.",
        fill=INK2, font=f_lab)

    L, R, top = 90 * S, 880 * S, 120 * S
    panels = [("Height over the floor (units)", [("", z, BLUE)]), ("Speed over the ground (units a second)", [("", speed, BLUE)]),
        ("Attitude (degrees)", [("pitch (nose up +)", col("pitch"), BLUE), ("roll (left side up +)", col("roll"), ORANGE)]),
        ("Collective and rotor speed (0 to 1)", [("collective", col("collective"), BLUE), ("rotor", col("rotor"), ORANGE)])]
    ph, gap = 170 * S, 40 * S
    t0, t1 = t[0], t[-1]
    tx = lambda v: L + (v - t0) / (t1 - t0) * (R - L)
    for n, (title, series) in enumerate(panels):
        y0 = top + n * (ph + gap)
        y1 = y0 + ph
        lo = min(min(s[1]) for s in series)
        hi = max(max(s[1]) for s in series)
        if lo > 0:
            lo = 0
        pad = (hi - lo) * 0.08 or 1
        hi += pad
        lo -= pad if lo < 0 else 0
        ty = lambda v: y1 - (v - lo) / (hi - lo) * (y1 - y0)
        for i, (a, b, k) in enumerate(legs):
            if i % 2 == 0:
                d.rectangle([tx(t[a]), y0, tx(t[b]), y1], fill=BAND)
        for v in ticks(lo, hi):
            d.line([L, ty(v), R, ty(v)], fill=GRID, width=S)
            label = ("%g" % v)
            d.text((L - 8 * S - d.textlength(label, font=f_small), ty(v) - 7 * S), label, fill=INK2, font=f_small)
        d.text((L, y0 - 19 * S), title, fill=INK, font=f_lab)
        for name, values, colour in series:
            pts = [(tx(t[i]), ty(values[i])) for i in range(0, len(t), 2)]
            d.line(pts, fill=colour, width=2 * S, joint="curve")
        if len(series) > 1:  # a legend: the names in ink beside a mark of the series' colour
            lx = L + 250 * S
            for name, values, colour in series:
                d.line([lx, y0 - 11 * S, lx + 18 * S, y0 - 11 * S], fill=colour, width=2 * S)
                d.text((lx + 24 * S, y0 - 19 * S), name, fill=INK2, font=f_small)
                lx += 44 * S + d.textlength(name, font=f_small)
        if n == 0:  # the keys held, over each leg
            for i, (a, b, k) in enumerate(legs):
                label = keys(*k)
                wide = tx(t[b]) - tx(t[a])
                if d.textlength(label, font=f_small) < wide - 4 * S:
                    d.text((tx(t[a]) + 3 * S, y0 + 3 * S), label, fill=INK2, font=f_small)
        if n == len(panels) - 1:
            for v in ticks(t0, t1, 12):
                d.text((tx(v) - 6 * S, y1 + 6 * S), "%g" % v, fill=INK2, font=f_small)
            d.text(((L + R) / 2 - 30 * S, y1 + 24 * S), "seconds", fill=INK2, font=f_small)
    # the events
    for r in rows:
        if float(r["landed"]) > 30 or float(r["struck"]) > 0:
            v = max(float(r["landed"]), float(r["struck"]))
            what = "struck at" if float(r["struck"]) > float(r["landed"]) else "down at"
            xx = tx(float(r["t"]))
            d.line([xx, top, xx, top + ph], fill=INK2, width=S)
            d.text((xx + 4 * S, top + ph - 18 * S), "%s %.0f" % (what, v), fill=INK, font=f_small)

    # the path from above
    mx0, mx1, my0 = 960 * S, 1460 * S, top
    side = mx1 - mx0
    d.text((mx0, my0 - 19 * S), "The path from above (units; north is +y)", fill=INK, font=f_lab)
    xlo, xhi, ylo, yhi = min(x), max(x), min(y), max(y)
    span = max(xhi - xlo, yhi - ylo) * 1.12
    cx, cy = (xlo + xhi) / 2, (ylo + yhi) / 2
    px = lambda v: mx0 + (v - (cx - span / 2)) / span * side
    py = lambda v: my0 + side - (v - (cy - span / 2)) / span * side
    d.rectangle([mx0, my0, mx1, my0 + side], outline=GRID, width=S)
    for v in ticks(cx - span / 2, cx + span / 2, 5):
        d.line([px(v), my0, px(v), my0 + side], fill=GRID, width=S)
        d.text((px(v) - 12 * S, my0 + side + 5 * S), "%g" % v, fill=INK2, font=f_small)
    for v in ticks(cy - span / 2, cy + span / 2, 5):
        d.line([mx0, py(v), mx1, py(v)], fill=GRID, width=S)
        d.text((mx0 - 8 * S - d.textlength("%g" % v, font=f_small), py(v) - 7 * S), "%g" % v, fill=INK2, font=f_small)
    d.line([(px(x[i]), py(y[i])) for i in range(0, len(x), 2)], fill=BLUE, width=2 * S, joint="curve")
    marks = [(0, "start")] + [(a, "%.0f s: %s" % (t[a], keys(*k))) for a, b, k in legs[1:] if t[b] - t[a] >= 3]
    last = None
    for i, label in marks:
        p = (px(x[i]), py(y[i]))
        if last and abs(p[0] - last[0]) + abs(p[1] - last[1]) < 30 * S:
            continue
        last = p
        d.ellipse([p[0] - 4 * S, p[1] - 4 * S, p[0] + 4 * S, p[1] + 4 * S], fill=BLUE, outline=SURFACE, width=S)
        d.text((p[0] + 8 * S, p[1] - 7 * S), label, fill=INK, font=f_small)
    # the numbers
    ny = my0 + side + 50 * S
    lines = ["Top speed in this flight: %.0f units a second" % max(speed), "Highest: %.0f units" % max(z),
        "Steepest pitch %.1f, steepest roll %.1f degrees" % (min(col("pitch")), max(abs(v) for v in col("roll"))),
        "Grey bands: one leg of the script each (the keys held are over the first chart)."]
    for line in lines:
        d.text((mx0, ny), line, fill=INK2, font=f_lab)
        ny += 20 * S
    img = img.resize((W // S, H // S), Image.LANCZOS)
    img.save(dst)
    print("wrote", dst)


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit('usage: heli_plot.py flight.csv flight.png ["a title" ["a line under it"]]')
    main(sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None, sys.argv[4] if len(sys.argv) > 4 else "")
