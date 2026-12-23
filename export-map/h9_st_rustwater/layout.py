"""Rustwater from above, labelled: the bases, zones, refinery nodes, ways, river crossings, ridges and pools over the ground's relief.
    node layout.mjs && python layout.py [out.png]      out/layout.png unless told (needs Pillow)
It reads out/layout-relief.png and out/layout.json (layout.mjs writes both from plan.mjs)."""
import json, os, sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
L = json.load(open(os.path.join(OUT, "layout.json"), encoding="utf8"))
relief = Image.open(os.path.join(OUT, "layout-relief.png")).convert("RGB")
W, E = relief.size[0], L["edge"]
PANEL, TOP = 440, 64
img = Image.new("RGB", (W + PANEL, W + TOP), (24, 20, 18))
img.paste(relief, (0, TOP))
d = ImageDraw.Draw(img, "RGBA")


def font(size, bold=False):
    for name in (["bahnschrift.ttf"] if not bold else ["bahnschrift.ttf"]) + ["arialbd.ttf" if bold else "arial.ttf", "DejaVuSans.ttf"]:
        try:
            f = ImageFont.truetype(os.path.join("C:/Windows/Fonts", name) if os.name == "nt" else name, size)
            if bold:
                try: f.set_variation_by_name("Bold")
                except Exception: pass
            return f
        except Exception:
            continue
    return ImageFont.load_default()


F = {k: font(s, b) for k, (s, b) in {"title": (30, True), "big": (17, True), "mid": (14, True), "small": (12, False), "tiny": (11, False)}.items()}
P = lambda x, y: ((x + E) / (2 * E) * W, TOP + (E - y) / (2 * E) * W)
U = W / (2 * E)  # pixels a unit
MSR, INS, ZONE, NODE, MAIN, LINK, RAMP, RIVER = (80, 150, 255), (235, 70, 55), (255, 255, 255), (255, 160, 30), (255, 214, 120), (236, 226, 190), (255, 255, 255), (120, 200, 255)
TEAM = {1: MSR, 2: INS, 3: (255, 215, 60), 4: (90, 225, 110)}  # the third and the fourth side's: no faction is named, who plays them is the server's


def text(xy, s, f, fill=(255, 255, 255), anchor="mm", halo=(0, 0, 0, 200)):
    d.text(xy, s, font=f, fill=fill, anchor=anchor, stroke_width=3, stroke_fill=halo)


# the grid, every 2,048 units, with its numbers at the edge
for v in range(-E // 8192 * 8192, E + 1, 8192):
    x, _ = P(v, 0)
    _, y = P(0, v)
    d.line([(x, TOP), (x, TOP + W)], fill=(255, 255, 255, 28))
    d.line([(0, y), (W, y)], fill=(255, 255, 255, 28))
    text((x, TOP + W - 10), str(v), F["tiny"], (220, 220, 220))
    text((22, y), str(v), F["tiny"], (220, 220, 220))
# the walls nobody passes
c0, c1 = P(-L["clip"], L["clip"]), P(L["clip"], -L["clip"])
d.rectangle([c0, c1], outline=(255, 80, 80, 90), width=2)

# the river's middle line, faint, under everything
d.line([P(x, y) for x, y in L["river"]["line"] if abs(x) < L["rim"]["to"]], fill=RIVER + (110,), width=3, joint="curve")
# the channel's walls, concrete grey with a dark edge
for w in L["channel"]:
    d.polygon([P(x, y) for x, y in w["corners"]], fill=(205, 200, 190, 255), outline=(40, 40, 40, 255))
# the ways: the centre line over the graded road the relief already shows
for q in L["roads"]:
    pts = [P(p[0], p[1]) for p in q["at"]]
    colour = {"main": MAIN, "link": LINK, "ramp": RAMP}[q["kind"]]
    d.line(pts, fill=(0, 0, 0, 150), width=6 if q["kind"] == "main" else 5, joint="curve")
    d.line(pts, fill=colour + (230,), width=3 if q["kind"] == "main" else 2, joint="curve")
ROAD_LABEL = {"spine": (-350, -1750), "lane_w": (-6250, -4700), "lane_e": (6250, 4700)}
for q in L["roads"]:
    if q.get("name") and q["id"] in ROAD_LABEL:
        text(P(*ROAD_LABEL[q["id"]]), q["name"], F["small"], MAIN)

# the ridges and pools, named
for g in L["ridges"]:
    m = g["at"][1]
    text(P(m[0], m[1]), g["name"], F["small"], (230, 200, 170))
for p in L["pools"]:
    x, y = P(*p["at"])
    r = p["r"] * U
    d.ellipse([x - r, y - r, x + r, y + r], outline=(170, 255, 60, 220), width=2)
    text((x, y + r + 9), "toxic pool", F["tiny"], (190, 255, 90))
# the river and its crossings
lx, ly = P(-9300, L["river"]["line"][4][1])
text(P(-8000, 900), "THE RUSTWATER (dry channel)", F["mid"], RIVER)
for c in L["crossings"]:
    x, y = P(*c["at"])
    if c["kind"] == "ford":
        d.rounded_rectangle([x - 15, y - 10, x + 15, y + 10], 4, fill=(40, 110, 200, 230), outline=(255, 255, 255), width=2)
        text((x, y), "F", F["mid"])
        text((x, y + (24 if c["at"][1] <= 0 else -24)), c["name"], F["small"], RIVER)
    elif c["kind"] == "bridge":
        d.rectangle([x - 8, y - 22, x + 8, y + 22], fill=(150, 150, 150, 240), outline=(255, 255, 255), width=2)
        text((x + 4, y + 36), c["name"], F["small"], RIVER)
    else:
        d.polygon([(x, y - 9), (x - 8, y + 6), (x + 8, y + 6)], fill=(120, 200, 255, 220), outline=(0, 0, 0))

# the bases: the plateau, the first spawns, the truck
for b in L["bases"]:
    col = TEAM[b["team"]]
    r0, r1 = P(b["rect"][0], b["rect"][3]), P(b["rect"][2], b["rect"][1])
    d.rectangle([r0, r1], outline=col + (255,), width=4, fill=col + (40,))
    yx, yy = b["yard"]
    for i in range(8):
        for j in range(8):
            sx, sy = P(yx + (i - 3.5) * 128, yy + (j - 3.5) * 128)
            d.ellipse([sx - 1.5, sy - 1.5, sx + 1.5, sy + 1.5], fill=col + (255,))
    hx, hy = P(*b["hq"])
    d.regular_polygon((hx, hy, 9), 4, rotation=45, fill=(255, 255, 255), outline=col, width=3)
    text((hx + 44, hy), "HQ truck", F["tiny"])
    cx, cy = (r0[0] + r1[0]) / 2, (r0[1] + r1[1]) / 2
    up = -1 if b["team"] == 2 else 1
    text((cx, (r1[1] + 44) if b["team"] in (1, 4) else (r0[1] - 44)), f"{b['name']}  ({b['faction']})", F["big"], col)
# the zones, their links, the nodes and the mutants' nests
Z = {z["letter"]: z for z in L["zones"]}
for a_, b_ in L["links"]:
    pa, pb = P(*Z[a_]["at"]), P(*Z[b_]["at"])
    n = 18
    for k in range(n):
        if k % 2 == 0:
            d.line([(pa[0] + (pb[0] - pa[0]) * k / n, pa[1] + (pb[1] - pa[1]) * k / n), (pa[0] + (pb[0] - pa[0]) * (k + 1) / n, pa[1] + (pb[1] - pa[1]) * (k + 1) / n)], fill=(255, 255, 255, 150), width=2)
for z in L["zones"]:
    x, y = P(*z["at"])
    r = z["r"] * U
    if z["base"]:
        col = TEAM[z["base"]]
        d.ellipse([x - r, y - r, x + r, y + r], outline=col + (230,), width=3)
    else:
        d.ellipse([x - r, y - r, x + r, y + r], fill=(255, 255, 255, 34), outline=(255, 255, 255, 240), width=3)
        text((x, y - r - 11), f"{z['letter']}  {z['name']}", F["big"])
    d.ellipse([x - 13, y - 13, x + 13, y + 13], fill=(30, 30, 30, 230), outline=(255, 255, 255), width=2)
    text((x, y), z["letter"], F["mid"])
for n in L["nodes"]:
    x, y = P(*n["at"])
    col = TEAM.get(n["home"], (255, 255, 255))
    d.regular_polygon((x, y, 12), 6, fill=NODE + (255,), outline=(0, 0, 0), width=2)
    d.regular_polygon((x, y, 16), 6, outline=col + (255,), width=2)
    text((x, y), str(n["n"]), F["small"], (0, 0, 0), halo=(255, 220, 160, 0))
    text((x, y + 24), f"{n['name']}" + (f"  x{n['richness']}" if n["richness"] != 1 else ""), F["small"], NODE)
# the set pieces: every piece of debris is one of these, placed with a purpose
WRECK, PROP, RUIN = (150, 30, 20), (235, 235, 235), (200, 190, 170)
SHORT = {"convoy_ford": "burnt column", "cinderford_assault": "failed assault", "bridge_guard": "bridge hulks", "checkpoint_pumpworks": "checkpoint chicane",
         "traps_coolers": "tank traps", "fallen_stack": "fallen stack", "hall_slabs": "hall slabs", "tower_shell": "tower shell", "pipe_rack": "pipe rack down",
         "fallen_mast": "fallen mast", "derailed_cars": "derailed ore cars"}
import math
for p_ in L["setpieces"]:
    for it in p_["items"]:
        if it.get("from"):
            d.line([P(*it["from"]), P(*it["to"])], fill=RUIN + (255,), width=4)
            continue
        x, y = P(*it["at"])
        if it["kind"] in ("tank_wreck", "apc", "truck", "orecar"):
            a = math.radians(it["yaw"]); ux, uy = math.cos(a), -math.sin(a); l, w = 7, 4
            d.polygon([(x + ux * l - uy * w, y + uy * l + ux * w), (x - ux * l - uy * w, y - uy * l + ux * w), (x - ux * l + uy * w, y - uy * l - ux * w), (x + ux * l + uy * w, y + uy * l - ux * w)], fill=WRECK + (255,), outline=(0, 0, 0))
        elif it["kind"] in ("slab_a", "slab_b", "towershell", "stackcrown"):
            d.rectangle([x - 3, y - 3, x + 3, y + 3], fill=RUIN + (255,), outline=(0, 0, 0))
        else:
            d.ellipse([x - 2, y - 2, x + 2, y + 2], fill=PROP + (255,) if it["kind"] in ("barrier", "hedgehog") else (200, 180, 120, 255) if it["kind"] in ("sandbags", "scrapwall") else RUIN + (255,))
    base_id = p_["id"][:-2] if p_["id"].endswith("_n") else p_["id"]
    if base_id in SHORT:
        x, y = P(*p_["at"])
        text((x, y - 16), SHORT[base_id], F["tiny"], (255, 190, 170))
# getting there: forward spawns, landing places, helipads
for f in L["forward"]:
    x, y = P(*f["at"])
    col = MSR if f["team"] == 1 else INS
    d.polygon([(x, y - 9), (x + 9, y), (x, y + 9), (x - 9, y)], fill=col + (255,), outline=(255, 255, 255), width=2)
for l_ in L["landings"]:
    x, y = P(*l_["at"])
    d.ellipse([x - 8, y - 8, x + 8, y + 8], outline=(255, 255, 255), width=2)
    text((x, y), "H", F["tiny"])
for b in L["bases"]:
    x, y = P(*b["helipad"])
    r = 256 * U
    d.rectangle([x - r, y - r, x + r, y + r], outline=(255, 255, 255), width=2)
    text((x, y), "H", F["tiny"])
for q in L["nests"]:
    x, y = P(*q["at"])
    d.line([(x - 7, y - 7), (x + 7, y + 7)], fill=(255, 60, 60), width=3)
    d.line([(x - 7, y + 7), (x + 7, y - 7)], fill=(255, 60, 60), width=3)
    text((x, y + 15), "nest", F["tiny"], (255, 120, 120))

# the title, the scale and the legend
text((W / 2, TOP / 2), f"{L['title'].upper()}   {L['name']}   -   Strategy, terrain stage", F["title"], (255, 230, 200), halo=(0, 0, 0, 0))
sx, sy = 40, TOP + W - 40
d.rectangle([sx, sy, sx + 8192 * U, sy + 6], fill=(255, 255, 255))
text((sx + 4096 * U, sy - 12), "8,192 units", F["small"])
nx, ny = W - 40, TOP + 50
d.polygon([(nx, ny - 22), (nx - 10, ny + 6), (nx + 10, ny + 6)], fill=(255, 255, 255))
text((nx, ny + 18), "N", F["mid"])

px = W + 24
y = TOP + 10
def line(s, f=F["small"], fill=(230, 230, 230), gap=19):
    global y
    d.text((px, y), s, font=f, fill=fill)
    y += gap
line("LEGEND", F["big"], (255, 230, 200), 26)
d.rectangle([px, y + 2, px + 26, y + 16], outline=MSR, width=3, fill=MSR + (50,)); d.text((px + 36, y), "MSR plateau (team 1), z 576", font=F["small"], fill=(230, 230, 230)); y += 22
d.rectangle([px, y + 2, px + 26, y + 16], outline=INS, width=3, fill=INS + (50,)); d.text((px + 36, y), "Insurrection plateau (team 2), z 576", font=F["small"], fill=(230, 230, 230)); y += 22
for t, s in ((3, "third"), (4, "fourth")):
    d.rectangle([px, y + 2, px + 26, y + 16], outline=TEAM[t], width=3, fill=TEAM[t] + (50,)); d.text((px + 36, y), f"{s} side's plateau (team {t}), z 576", font=F["small"], fill=(230, 230, 230)); y += 22
d.text((px, y), "...", font=F["small"], fill=MSR); d.text((px + 36, y), "64 first spawns a side (8 x 8, 128 apart)", font=F["small"], fill=(230, 230, 230)); y += 22
d.ellipse([px + 4, y, px + 22, y + 18], outline=(255, 255, 255), width=3); d.text((px + 36, y), f"control zone ({len(L['zones'])}: {sum(1 for z in L['zones'] if not z['base'])} field, {len(L['bases'])} base), its reach", font=F["small"], fill=(230, 230, 230)); y += 22
d.line([(px, y + 9), (px + 26, y + 9)], fill=(255, 255, 255, 150), width=2); d.text((px + 36, y), "zone link (taken only from a linked zone)", font=F["small"], fill=(230, 230, 230)); y += 22
d.regular_polygon((px + 13, y + 9, 9), 6, fill=NODE); d.text((px + 36, y), f"refinery node ({len(L['nodes'])}); coloured rim = home node", font=F["small"], fill=(230, 230, 230)); y += 22
d.line([(px + 6, y + 3), (px + 20, y + 17)], fill=(255, 60, 60), width=3); d.line([(px + 6, y + 17), (px + 20, y + 3)], fill=(255, 60, 60), width=3); d.text((px + 36, y), "mutant nest (info_ms_hold, production)", font=F["small"], fill=(230, 230, 230)); y += 22
d.line([(px, y + 9), (px + 26, y + 9)], fill=MAIN, width=4); d.text((px + 36, y), "haul road (704 wide)", font=F["small"], fill=(230, 230, 230)); y += 22
d.line([(px, y + 9), (px + 26, y + 9)], fill=LINK, width=3); d.text((px + 36, y), "link road (512-576 wide)", font=F["small"], fill=(230, 230, 230)); y += 22
d.line([(px, y + 9), (px + 26, y + 9)], fill=RAMP, width=3); d.text((px + 36, y), "base ramp (704-768 wide, ~20 deg)", font=F["small"], fill=(230, 230, 230)); y += 22
d.rounded_rectangle([px + 2, y + 1, px + 24, y + 17], 3, fill=(40, 110, 200)); d.text((px + 36, y), "ford: tanks cross (banks under 24 deg)", font=F["small"], fill=(230, 230, 230)); y += 22
d.rectangle([px + 8, y, px + 18, y + 18], fill=(150, 150, 150)); d.text((px + 36, y), "rail bridge (deck at bank level)", font=F["small"], fill=(230, 230, 230)); y += 22
d.polygon([(px + 13, y + 1), (px + 5, y + 16), (px + 21, y + 16)], fill=(120, 200, 255)); d.text((px + 36, y), "gully: infantry climb out, tanks not", font=F["small"], fill=(230, 230, 230)); y += 22
d.line([(px, y + 9), (px + 26, y + 9)], fill=(205, 200, 190), width=4); d.text((px + 36, y), "channel wall (over the bank by 96): no way in or out", font=F["small"], fill=(230, 230, 230)); y += 22
d.ellipse([px + 4, y, px + 22, y + 18], outline=(170, 255, 60), width=2); d.text((px + 36, y), "toxic pool (liquid: production)", font=F["small"], fill=(230, 230, 230)); y += 22
d.rectangle([px + 6, y + 4, px + 20, y + 13], fill=(150, 30, 20), outline=(0, 0, 0)); d.text((px + 36, y), "set piece: wreck (tank, APC, truck)", font=F["small"], fill=(230, 230, 230)); y += 22
d.ellipse([px + 9, y + 5, px + 17, y + 13], fill=(235, 235, 235)); d.text((px + 36, y), "set piece: barrier / tank trap (props)", font=F["small"], fill=(230, 230, 230)); y += 22
d.ellipse([px + 9, y + 5, px + 17, y + 13], fill=(200, 180, 120)); d.text((px + 36, y), "set piece: fighting position (sandbags)", font=F["small"], fill=(230, 230, 230)); y += 22
d.line([(px, y + 9), (px + 26, y + 9)], fill=(200, 190, 170), width=4); d.text((px + 36, y), "set piece: fallen stack, slabs, pipes, girders", font=F["small"], fill=(230, 230, 230)); y += 22
d.polygon([(px + 13, y), (px + 22, y + 9), (px + 13, y + 18), (px + 4, y + 9)], fill=MSR, outline=(255, 255, 255)); d.text((px + 36, y), "forward spawn spot (APC, radio), by side", font=F["small"], fill=(230, 230, 230)); y += 22
d.ellipse([px + 5, y + 1, px + 21, y + 17], outline=(255, 255, 255), width=2); d.text((px + 36, y), "landing place (512 square); base helipad: square", font=F["small"], fill=(230, 230, 230)); y += 22
d.rectangle([px, y + 2, px + 26, y + 16], outline=(255, 80, 80), width=2); d.text((px + 36, y), f"player clip, +-{L['clip']}", font=F["small"], fill=(230, 230, 230)); y += 30

line("THE MAP", F["big"], (255, 230, 200), 26)
s = 2 * E
line(f"{s:,} x {s:,} units (+-{E:,}); valley floor ~49,000 across")
line(f"rim walls from ~{L['rim']['from']:,}, crest table at z {L['rim']['cap']:,}; sky at z {L['skyTop']:,}")
line(f"helicopter floor (nothing built above): z {L['airFloor']:,}")
line(f"MaxRange {L['maxRange']:,}; the first two bases ~43,300 apart, the nearest two 28,300")
line("point-symmetric: half a turn about the middle")
line(f"air: dust haze {L['haze']['near']:,} to {L['haze']['far']:,} (ts_fog); weather: {L['weather']}", gap=30)
line("ZONES  (partners A-I, B-H, C-G, D-F, J-K)", F["big"], (255, 230, 200), 24)
for z in L["zones"]:
    line(f"{z['letter']}  {z['name']}  ({z['at'][0]}, {z['at'][1]}, z {z['z']})  r {z['r']}  h {z['height']}")
    line(f"      links {','.join(z['links'])}" + (f"   base of team {z['base']}" if z["base"] else ""), F["tiny"], (190, 190, 190), 16)
y += 8
line("REFINERY NODES  (partners n and 11-n, 11-12)", F["big"], (255, 230, 200), 24)
for n in L["nodes"]:
    line(f"{n['n']:>2}  {n['name']}  ({n['at'][0]}, {n['at'][1]}, z {n['z']})  zone {n['zone']}  x{n['richness']}" + (f"  home {n['home']}" if n["home"] else ""))

out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(OUT, "layout.png")
img.save(out)
print(out)
