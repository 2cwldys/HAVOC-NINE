# side 4 (green): partisans in hoods, wraps, goggles and mended gear, olive and brown with green cloth      blender: vrd.py <class> [samples] [pixels]
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import looks
A = sys.argv[sys.argv.index("--") + 1:]; CLS = A[0]; SAMPLES = int(A[1]) if len(A) > 1 else 32; SIZE = int(A[2]) if len(A) > 2 else 1024; SRC = os.path.join(HERE, "..", "source")
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
DEC = os.path.join(SRC, "dec_vrd.png"); CROSS = os.path.join(SRC, "dec_cross.png"); WHITE = (.62, .63, .60)
W = dict(heavy=1.18, breacher=1.08, engineer=1.03, officer=.97, marksman=.93, recon=.88).get(CLS, 1.0); fat = lambda rings, k=W: [(r[0], *(q * k for q in r[1:4]), *r[4:]) for r in rings]; lim = lambda r, k: tuple(q * k for q in r)   # how stout the class is
L = looks.VRD; lin = lambda c: tuple(((q + .055) / 1.055) ** 2.4 if q > .04 else q / 12.92 for q in c)
Gc, O, Br, M = lin((.262, .372, .140)), lin((.290, .285, .160)), lin((.190, .140, .092)), lin(L["mark"]); G2 = tuple(q * .55 for q in Gc); O2 = tuple(q * .42 for q in O); tan = lin((.355, .300, .205))
leather = armour("lea", lin((.165, .110, .070)), .15, .6, .5, metal=(.10, .06, .035)); dark = plain("dark", (.05, .048, .045), .5); steel = plain("steel", (.10, .098, .092), .55); rub = plain("rub", (.03, .027, .022), .85); glass = plain("glass", (.010, .016, .010), .1); skin = plain("skin", lin((.60, .42, .31)), .55); brass = plain("brass", (.36, .24, .09), .4)
jac = cloth("jac", [O, O2, Br], .20, wr=.30); tro = cloth("tro", [lin((.215, .180, .120)), lin((.130, .107, .072)), lin((.265, .258, .155))], .22, wr=.32); wrap = cloth("wrap", [tan, tuple(q * .7 for q in tan)], .5, 12, wr=.12, dirt=.7); gw = cloth("gw", [Gc, G2], .35, 12, wr=.12, dirt=.6, patchy=.35); scarf = cloth("scarf", [tuple(q * .62 for q in Gc), G2], .4, 9, wr=.25); rig = cloth("rig", [lin((.175, .125, .080)), lin((.140, .100, .066))], .5, 14, wr=.12); pat1 = cloth("pat1", [Br], .4, 13, wr=.12); pat2 = cloth("pat2", [Gc], .4, 13, wr=.12); rope = cloth("rope", [tan], 1, 24, wr=.05)
scrap = lambda n, c=(.275, .375, .155), rust=.35, dec=(): armour(n, lin(c), .8, .6, .6, metal=(.10, .097, .09), rust=rust, dec=[(DEC, M, *q) for q in dec])
man = lambda n, dec=(): cloth(n, [Gc, tuple(q * .72 for q in Gc)], .16, 8, wr=.28, st=(1.9, 1.9, .4), dec=[(DEC, M, *q) for q in dec], patchy=.32)
# ---- the trunk: a camouflaged jacket whose skirt goes with the thighs
def spine(p):
    if p.z < 36.2 and abs(p.x - CX) > 2.6: return B("SX Coscia" if p.x > CX else "DX Coscia")
    return B("Bacino") if p.z < 42.4 else B("Dorso") if p.z < 46.4 else B("Dorso1") if p.z < 50.4 else B("Dorso2") if p.z < 57.2 else B("Dorso3") if p.z < 62.4 else B("Collo")
chest = B("Dorso2"); hip = B("Bacino")
T = Tube(fat([((CX, .3, 33.8), 7.3, 5.1, 5.5), ((CX, .3, 36.8), 7.5, 5.2, 5.6), ((CX, 0, 40.8), 6.8, 4.7, 4.9), ((CX, -.2, 43.6), 6.8, 4.8, 4.9), ((CX, -.6, 49.4), 7.7, 5.3, 5.1, 2.2), ((CX, -.9, 55), 8.3, 5.4, 5.4, 2.3), ((CX, -.7, 59), 7.8, 4.6, 5.0, 2.2), ((CX, -.6, 61.4), 5.0, 3.5, 4.0), ((CX, -.8, 63.2), 3.1, 3.0, 3.1), ((CX, -1.2, 65.5), 2.8, 2.8, 2.8)]), level=True); z = T.tz
LOFT("torso", "trunk", T, jac, spine, [0, z(37), z(40.6), z(43), z(46.6), z(50), z(54.6), z(58.6), z(61.4)], 14, off=lambda t, a: .75 if z(39) < t < z(42) else .9 if z(44) < t < z(53) else .25, caps=(.4, None), hi=dict(nt=70, na=72, wob=.35, folds=.7, ws=.3, fs=.42), ext=1.7).twin = 41
def stitched(into_, n, tube, t, a, m, seed=0):
    hs = [plate(n, tube, t, a, m, .38, .16, (.06, .03, .02, .08), bev=.05, wob=.5, seed=seed)]
    for i in range(7):
        f = (i + .5) / 7
        for q, (tt, aa) in enumerate(((t[0], a[0] + (a[1] - a[0]) * f), (t[1], a[0] + (a[1] - a[0]) * f), (t[0] + (t[1] - t[0]) * f, a[0]), (t[0] + (t[1] - t[0]) * f, a[1]))):
            da, dt = (a[1] - a[0]) * .05, (t[1] - t[0]) * .07; hs.append(cyl(f"{n}s{i}{q}", tube.at(tt - (dt if q < 2 else 0), aa - (0 if q < 2 else da), .66), tube.at(tt + (dt if q < 2 else 0), aa + (0 if q < 2 else da), .66), .09, wrap, n=6, bev=0))
    into(into_, *hs)
into("torso", plate("plk", T, (z(34.2), z(59.6)), (-7, 5), jac, .25, .25, nt=40, bev=.08, wob=.3)); stitched("torso", "pj1", T, (z(34.6), z(38)), (40, 72), pat2, 3); stitched("torso", "pj2", T, (z(35.2), z(39)), (205, 238), pat1, 5)
def chest_rig(n=4):
    into("torso", plate("rg", T, (z(44.3), z(53)), (-74, 74), rig, .4, .45, (.03, .03, .08, .08), wob=.3, na=30), plate("rgb", T, (z(44.7), z(46.7)), (74, 286), leather, .35, .3, nt=4, na=40), *[pipe(f"st{s}", [T.at(z(48.8), 43 * s, .8), T.at(z(52.3), 43 * s, .85), T.at(z(54.6), 43 * s, .7), T.at(z(56.8), 43 * s, .65), T.at(z(60), 58 * s, .6)], .52, leather) for s in (-1, 1)])
    for i, a in enumerate((-46, -17, 12, 40)[:n]):
        s = pouch(f"mp{i}", "trunk", T, z(47.6), a, (3.3, 2.1, 6.0), (rig, leather if i != 2 else gw), chest, 1.8, 1.9, bev=.4, dens=1.1); p, q = on(T, z(49), a, 3.2); s.hi.append(cyl(f"mb{i}", p - q * .1, p + q * .2, .28, brass, bev=.05))
def belt():
    into("torso", plate("blt", T, (z(39.7), z(41.8)), (0, 359.9), leather, .65, .4, na=60, nt=4)); s = BOX("bk", "trunk", T.at(z(40.7), 4, .95), (2.7, .7, 2.5), brass, hip, .15, skip="f"); s.hi.append(box("bk2", T.at(z(40.7), 4, 1.3), (1.6, .4, 1.4), leather, .1))
    for i, (a, w, m) in enumerate(((58, 3.6, rig), (-60, 3.2, leather), (118, 4.0, pat1))): pouch(f"hp{i}", "trunk", T, z(38.0), a, (w, 2.3, 4.6), (m, rig), hip, 1.7, 1.9, bev=.45)
    s = CYL("can", "trunk", (CX - 7.4, 4.4, 34.6), (CX - 7.6, 4.6, 39.6), 1.75, steel, hip, n=7, bev=.4); s.hi += [cyl("canb", (CX - 7.47, 4.48, 36.4), (CX - 7.51, 4.5, 37.6), 1.82, gw, bev=.08), cyl("canc", (CX - 7.6, 4.6, 39.5), (CX - 7.65, 4.65, 40.2), .6, dark)]
def bedroll():
    s = CYL("roll", "trunk", (CX - 6.0, 6.9, 43.0), (CX + 6.0, 6.9, 43.0), 2.1, pat1, B("Dorso"), n=8, bev=.6); s.hi += [cyl(f"rl{x}", (CX + x - .35, 6.9, 43.0), (CX + x + .35, 6.9, 43.0), 2.2, leather, bev=.08) for x in (-3.6, 3.6)]
# ---- legs: baggy trousers, patches, wrapped shins; the two differ
def legs(r=(4.05, 3.8, 3.15, 2.9, 2.15), plate_=True):
    for s, n in ((1, "SX"), (-1, "DX")):
        G = leg_tube(lim(r, 1 + (W - 1) * .7), side=s); t = G.tz; N = f"leg{s}"; LOFT(N, "legs", G, tro, thigh(n), [0, t(37.6), t(32), t(26), t(22.6), t(20.2), t(15.6), t(10.2), t(7.8), t(6.2)], 10, off=lambda q, a: .2 if q < t(19) else .55 if q < t(9) else .05, seam=-90 * s, hi=dict(nt=84, na=48, wob=.35, folds=.8, seed=s * 9, fs=.40), ext=1.1)
        for i in range(8): into(N, plate(f"lw{s}{i}", G, (t(15.6 - i * 1.2), t(14.0 - i * 1.2)), (170 + 9 * i, 529.9 + 9 * i), gw if (i in (2, 3) and s == -1) or (i in (4, 5) and s == 1) else wrap, .28 + .1 * (i % 2) + .05 * noise.noise(V((i, s, 0))), .22, nt=4, na=44, bev=.08, wob=.35, seed=i))
        for a, b_ in ((15, 6.6), (6.6, 15)): into(N, pipe(f"lr{s}{a}", [G.at(t(a + (b_ - a) * f), -75 + 150 * f, .8) for f in (0, .25, .5, .75, 1)], .2, rope))
        if s == -1: stitched(N, "pk1", G, (t(24.6), t(19.4)), (-38, 40), pat2, 1); stitched(N, "pk3", G, (t(34.4), t(30.8)), (-120, -72), pat1, 4)
        else: stitched(N, "pk2", G, (t(33.4), t(29)), (6, 52), pat1, 2); into(N, *[plate(f"ks{q}", G, (t(q), t(q - .9)), (0, 359.9), rig, .2, .22, nt=3, na=40, bev=.05) for q in (24, 19.6)])
        if s == 1 and plate_:
            k = knee_tube(3.2); p = PLATE("kp", "knee", k, (.05, .95), (-54, 54), scrap("scrap2", (.19, .165, .115), .45), lambda p: B("SX Coscia") if p.z > 22.4 else B("SX Polpaccio"), (3, 3), off=.4, th=.45, cut=(.25, .25, .32, .32), cl=.35, bulge=.15, bev=.14, wob=.3); p.hi += [cyl(f"kr{a}{q}", k.at(q, a, .8), V(k.at(q, a, 1.12)), .22, steel, bev=.05) for a in (-40, 40) for q in (.3, .72)]
    BOOT("boot", leather, rub, 7.0, 2.3)
# ---- arms: sleeves, wrapped forearms (the left one, and mirrored), hands in leather
def arms(r=(3.15, 2.8, 2.45, 2.45, 1.75), band=None):
    G = arm_tube(lim(r, W)); t = G.tz; LOFT("arm", "arms", G, jac, upper, [0, t(58), t(54.6), t(49.6), t(46.4), t(42.6), t(37.2)], 8, off=lambda q, a: .2 if q < t(45) else .45, seam=-90, caps=(.45, None), hi=dict(nt=60, na=40, wob=.3, folds=.8, seed=3, fs=.45), mirror=True, ext=1.1)
    for i in range(7): into("arm", plate(f"aw{i}", G, (t(45.6 - i * 1.12), t(44.2 - i * 1.12)), (190 + 12 * i, 549.9 + 12 * i), gw if i in (1, 2) else wrap, .25 + .1 * (i % 2), .2, nt=4, na=40, bev=.07, wob=.3, seed=i + 9))
    into("arm", plate("ab", G, (t(53.4 if band else 52.4), t(49.6 if band else 50.4)), (0, 359.9), band or gw, .35, .3, nt=6, na=44, bev=.08, wob=.4)); HAND("hand", leather); return G
def pad(both=False, wide=1.0, m=None):
    S = V(SH) - V((8.6, .4, 57.2)); q = lambda x, y, w: tuple(V((x, y, w)) + S); D = Tube([*fat([(q(7.4, .3, 62.0), 1.6, 2.4), (q(8.4, .3, 61.0), 3.3, 3.8), (q(9.4, .3, 57.6), 4.2, 4.6), (q(10.0, .4, 53.4), 4.1, 4.4)], wide)], level=True); m = m or scrap("scrap", dec=[(*on(D, .42, 82, .7), 1.9, 8, .3)])
    s = PLATE("sp", "pads", D, (.05, .62), (-22, 196), m, "pad_l", (6, 3), off=.6, th=.42, cut=(.05, 0, .12, .06), hi=dict(nt=20, na=30), bev=.1, wob=.35, dens=1.1, mirror=both); PLATE("sp2", "pads", D, (.60, .97), (-6, 176), m, "pad_l", (5, 1), off=.3, th=.4, cut=(0, .03, .16, .10), hi=dict(nt=12, na=30), bev=.1, wob=.35, seed=4, mirror=both)
    for a in (0, 45, 90, 135, 170): p, n = on(D, .56, a, 1.0); s.hi.append(cyl(f"rv{a}", p, p + n * .25, .24, steel, bev=.06))
# ---- the mantle over the shoulders, its hem torn
MT = Tube([((CX, -.9, 64.4), 3.9, 3.7, 3.9), ((CX, -.6, 62.8), 7.0, 4.7, 5.0, 2.1), ((CX, -.4, 61.3), 10.8, 5.7, 6.1, 2.3), ((CX, -.4, 58.4), 13.2, 6.8, 7.1, 2.4), ((CX, -.4, 55), 13.8, 7.2, 7.6, 2.4), ((CX, -.3, 51.4), 13.4, 6.9, 7.9, 2.4), ((CX, -.2, 46.4), 13.0, 7.0, 8.3, 2.4)], level=True)
def mantle(hem_=None, dec=True, back=.90, front=.40, side=.40, n2=260, n1=46, lo=(22, 5), decs=None):
    sm = lambda q: q * q * (3 - 2 * q); wv = lambda a, s: noise.noise(V((math.cos(math.radians(a)) * s, math.sin(math.radians(a)) * s, 1)))
    def hem(a, fine=1):
        fr = abs((a + 180) % 360 - 180); h = back - front * sm(min(1, max(0, 1 - fr / 75) * 1.5)) - side * sm(min(1, max(0, 1 - abs(a - 90) / 42) * 1.6)) - .12 * max(0, 1 - abs(a - 270) / 40) - .10 * max(0, 1 - abs(abs(a - 180) - 52) / 34) + .10 * wv(a, 3); return min(1.0, max(.34, h + fine * (.05 * noise.noise(V((a * .19, 3, 0))) - .10 * max(0, noise.noise(V((a * .33, 9, 0))) - .25))))
    vs = []
    for i in range(n1 + 1):
        for k in range(n2):
            a = 360 * k / n2; t = i / n1 * hem(a); w = .75 * (i / n1) ** 1.3; o = w * (math.sin(math.radians(a) * 13 + 1.5 * math.sin(math.radians(a * 3))) * .55 + noise.noise(V((a * .05, t * 2, 7)))) + .5 * noise.noise(MT.at(t, a) * .22); vs.append(MT.at(t, a, o))
    o = obj("mantle", vs, [(i * n2 + k, i * n2 + (k + 1) % n2, (i + 1) * n2 + (k + 1) % n2, (i + 1) * n2 + k) for i in range(n1) for k in range(n2)], decs or man("man", [((CX, 6.8, 55.7), (0, 1, .1), 3.4, 0, .45)] if dec else ())); fixn(o); mod(o, "SOLIDIFY", thickness=.28); mod(o, "SUBSURF", levels=1, render_levels=1)
    def bone(p):
        x = p.x - CX
        if p.z > 62.4: return B("Collo") if p.z > 63.6 else B("Dorso3")
        if abs(x) > 7.4 and not (p.y > 2.5 and p.z < 53.5): return "pad_l" if x > 0 else "pad_r"
        if p.y > 2.5: return "pack"                                    # the back hangs from the upper spine and does not stand off when an arm hangs down
        return B("Dorso3") if p.z > 57.4 else B("Dorso2")
    s = Piece("mantle", "mantle", ext=1.5, deep=2.4); s.both = "cloth"; na, nt = lo; R = []; W = 66; ls = []; js = [0, .16, .32, .52, .76, 1][:nt] + [1]
    for i, f in enumerate(js):
        r = []
        for k in range(na): a = 180 + 360 * k / na; h = hem(a % 360, .6) - (.035 if k % 2 and i == len(js) - 1 else 0); r.append((s.add(MT.at(f * h, a, .15 + .25 * f), bone), f * h * 24))
        R.append(r)
    for i in range(len(js) - 1):
        for k in range(na): j = (k + 1) % na; s.face((R[i][k][0], R[i][j][0], R[i + 1][j][0], R[i + 1][k][0]), [(k / na * W, R[i][k][1]), ((k + 1) / na * W, R[i][j][1]), ((k + 1) / na * W, R[i + 1][j][1]), (k / na * W, R[i + 1][k][1])])
    out(s); s.chart(); s.hi.append(o)
# ---- the head: a face in the shade, scarf over the nose, goggles; the hood
DH = V((CX, -.8, .9)); up_ = lambda x, y, w: tuple(V((x, y, w)) + DH); HB = B("Testa")
def head(cap=None, goggles=True):
    cap = cap or wrap
    hd = Tube([(up_(0, -.9, 61), 2.6, 2.7, 2.6), (up_(0, -1.0, 63.2), 3.0, 3.5, 3.0), (up_(0, -.9, 65.6), 3.3, 3.8, 3.7), (up_(0, -.7, 68), 3.45, 3.7, 4.1), (up_(0, -.5, 70), 3.2, 3.2, 3.8), (up_(0, -.4, 71.6), 2.0, 2.0, 2.5), (up_(0, -.3, 72.0), .6, .6, .7)], level=True); h = lambda q: hd.tz(q + .9)
    F = Tube([(up_(0, -.2, 59.6), 5.6, 4.9, 4.4), (up_(0, -.9, 61.8), 4.6, 5.0, 4.0), (up_(0, -1.0, 63.4), 3.9, 4.6, 3.8), (up_(0, -1.0, 65.0), 3.75, 4.55, 3.9), (up_(0, -.9, 66.4), 3.6, 4.4, 4.0), (up_(0, -.8, 67.2), 3.45, 3.85, 4.0), (up_(0, -.8, 68.5), 3.5, 3.85, 4.1), (up_(0, -.7, 69.2), 3.75, 4.15, 4.3), (up_(0, -.6, 71.0), 3.2, 3.5, 3.8), (up_(0, -.2, 73.0), 1.9, 2.2, 2.4)], level=True); f = lambda q: F.tz(q + .9)
    s = lo_loft("head", "head", F, [f(60.2), f(62), f(64.8), f(66.5), f(67.3), f(68.7), f(70.4), f(72.9)], 12, lambda p: HB if p.z > 64.4 else B("Collo") if p.z > 62.2 else B("Dorso3"), .1, ext=1.0, dens=1.35); s.hi.append(loft("hd", hd, skin, 24, 36))
    into("head", loft("brw", Tube([(up_(0, -.85, 68.75), 3.42, 3.78, 4.1), (up_(0, -.75, 69.1), 3.68, 4.02, 4.3), (up_(0, -.65, 70.0), 3.62, 3.85, 4.2), (up_(0, -.55, 71.0), 3.1, 3.3, 3.7), (up_(0, -.4, 71.9), 2.1, 2.2, 2.6), (up_(0, -.3, 72.4), .6, .6, .7)], level=True), cap, 30, 60, wob=.3, folds=1.2, fs=1.1), *[plate(f"brw{i}", hd, (h(z0), h(z1)), (0, 359.9), cap if i else gw, .42 + .12 * i, .22, nt=5, na=50, bev=.08, wob=.35, seed=i + 3) for i, (z0, z1) in enumerate(((68.75, 69.75), (69.55, 70.55)))],
         loft("scf", Tube([(up_(0, .1, 58.6), 7.0, 5.7, 5.4), (up_(0, -.4, 60.3), 5.4, 5.3, 4.5), (up_(0, -.9, 61.8), 4.6, 5.0, 4.0), (up_(0, -1.0, 63.4), 3.9, 4.6, 3.8), (up_(0, -1.0, 65.0), 3.75, 4.55, 3.9), (up_(0, -.9, 66.3), 3.7, 4.5, 4.0), (up_(0, -.9, 66.7), 3.45, 4.0, 3.9)], level=True), scarf, 36, 60, wob=.25, folds=1.3, fs=.75, caps=False), plate("gs", hd, (h(66.9), h(68.3)), (40, 320), leather, .3, .3, nt=4, na=40, bev=.06), box("gb", hd.at(h(67.7), 0, .55), (1.0, .5, .5), dark, .12))
    if not goggles: return hd, h
    p, n = on(hd, h(67.6), 25, .15); GLASS.append(dict(kind="disc", part="gog", c=[*(p + n * 1.15)], n=[*n], r=1.25, mirror=True)); s = lo_cyl("gog", "head", p - n * .3, p + n * 1.15, 1.44, HB, 1.36, 8, (0, 1), mirror=True, dens=1.5); s.hi += [cyl("g", p - n * .3, p + n * .95, 1.42, dark, r2=1.3, bev=.12), cyl("gr", p + n * .75, p + n * 1.15, 1.38, brass, bev=.12), cyl("gg", p + n * .9, p + n * 1.2, 1.12, glass, bev=.1)]
    return hd, h
def hood(open_=51, nv_lo=11):
    ho = Tube([(up_(0, .2, 59.3), 7.9, 5.6, 6.3), (up_(0, 0, 60.9), 5.9, 5.6, 5.5), (up_(0, -.1, 63), 5.0, 5.9, 5.1), (up_(0, -.1, 66), 4.95, 6.3, 5.3), (up_(0, -.1, 69), 4.95, 6.3, 5.8), (up_(0, .2, 71.4), 4.4, 5.9, 5.9), (up_(0, .7, 73.2), 3.2, 4.5, 5.2), (up_(0, 1.5, 74.4), 1.7, 2.6, 3.6), (up_(0, 2.2, 74.9), .3, .4, .6)], level=True); nu, nv, vs = 90, 90, []
    def edge(t): zz = cr(ho.c, t)[2] - .9; return open_ * math.sqrt(max(0, 1 - max(0, (zz - 67.2) / 5.6) ** 2)) * (1 - .45 * min(1, max(0, (65 - zz) / 5.5)) ** 1.5), zz
    for i in range(nu + 1):
        t = i / nu; o_, zz = edge(t)
        for k in range(nv + 1):
            g = k / nv; a = o_ + (360 - 2 * o_) * g; e = min(g, 1 - g) * (360 - 2 * o_); low = max(0, (64 - zz) / 5); o = .42 * math.exp(-(e / 5) ** 2) * (1 if o_ > 3 else o_ / 3) + .5 * noise.noise(V((a * .035, zz * .10, 3))) + (.35 + .7 * low) * noise.noise(V((a * .085, zz * .13, 8))) + .5 * (abs(noise.noise(V((a * .02, zz * .42 + a * .012, 5)))) - .2); vs.append(ho.at(t, a, o * (1 if t < .85 else (1 - t) / .15)))
    w = nv + 1; o = obj("hood", vs, [(i * w + k, i * w + k + 1, (i + 1) * w + k + 1, (i + 1) * w + k) for i in range(nu) for k in range(nv)], man("hoodm")); fixn(o); mod(o, "SOLIDIFY", thickness=.34, offset=0); mod(o, "SUBSURF", levels=1, render_levels=1)
    bone = lambda p: HB if p.z > 64.8 else B("Collo") if p.z > 62.3 else B("Dorso3"); s = Piece("hood", "head", ext=1.2, deep=2.4); s.both = "cloth"; ts = [ho.tz(q + .9) for q in (60.6, 62, 65, 68.4, 70.8, 72.3, 73.4)] + [.955]; R = []; W = 32; lv = 0; ls = []
    for i, t in enumerate(ts):
        o_ = edge(t)[0]; r = [(180 + (180 - o_) * (2 * k / nv_lo - 1)) for k in range(nv_lo + 1)]; lv += 0 if i == 0 else (ho.at(t, 180) - ho.at(ts[i - 1], 180)).length; ls.append(lv); R.append([(s.add(ho.at(t, a, .25 if i < 7 else 0), bone), a / 360 * W) for a in r])
    f0 = len(s.f)
    for i in range(len(ts) - 1):
        for k in range(nv_lo): s.face((R[i][k][0], R[i][k + 1][0], R[i + 1][k + 1][0], R[i + 1][k][0]), [(R[i][k][1], ls[i]), (R[i][k + 1][1], ls[i]), (R[i + 1][k + 1][1], ls[i + 1]), (R[i + 1][k][1], ls[i + 1])])
    tip = s.add(ho.at(1, 180), bone)
    for k in range(nv_lo): s.face((R[-1][k][0], R[-1][k + 1][0], tip), [(R[-1][k][1], ls[-1]), (R[-1][k + 1][1], ls[-1]), ((R[-1][k][1] + R[-1][k + 1][1]) / 2, ls[-1] + 1)])
    f = s.f[len(s.f) // 3]; nn = (s.v[f[1]] - s.v[f[0]]).cross(s.v[f[2]] - s.v[f[0]])
    if nn.dot(s.v[f[0]] - V((CX, -.9, s.v[f[0]].z))) < 0: s.f = [q[::-1] for q in s.f]; s.uv = [q[::-1] for q in s.uv]
    s.chart(); s.hi.append(o)
    # the lining: from the hood's edge in to the face, on both sides and over the brow
    s = Piece("lining", "head", ext=.3, deep=2.0); s.open = True; m = next(i for i, t in enumerate(ts) if edge(t)[0] < .01); rim = [(i, 0) for i in range(m + 1)] + [(i, nv_lo) for i in range(m, -1, -1)]; P = []; y = 0; hv, hf = [], []
    for q, (i, k) in enumerate(rim):
        p = V(ho.at(ts[i], 180 + (180 - edge(ts[i])[0]) * (2 * k / nv_lo - 1), .25)); c = V((CX, -.6, p.z)); high = max(0, p.z - 70) / 4; b_ = c + (p - c) * .55 + V((0, 2.4, -1.9 * high)); y += (p - P[-1][2]).length if P else 0; P.append((s.add(p, bone), s.add(b_, bone), p, y)); hv += [p, b_]
    for a, b_ in zip(P, P[1:]): s.face((a[0], b_[0], b_[1], a[1]), [(0, a[3]), (0, b_[3]), (2.6, b_[3]), (2.6, a[3])]); n = 2 * P.index(a); hf.append((n, n + 2, n + 3, n + 1))
    f = s.f[2]; nn = (s.v[f[1]] - s.v[f[0]]).cross(s.v[f[2]] - s.v[f[0]])
    if nn.dot(V((CX, -4, s.v[f[0]].z)) - s.v[f[0]]) < 0: s.f = [q[::-1] for q in s.f]; s.uv = [q[::-1] for q in s.uv]; hf = [q[::-1] for q in hf]
    s.chart(); s.hi.append(obj("lin", hv, hf, scarf))
# ---- what only some classes wear
crossed = lambda n, m, *d: cloth(n, m, .4, 12, wr=.12, dec=[(CROSS, WHITE, *q, 0, .1) for q in d], patchy=.3)
green = [Gc, tuple(q * .72 for q in Gc)]; canvas = [lin((.300, .270, .190)), lin((.235, .205, .140))]; wcl = cloth("wcl", [(.50, .51, .48)], .4, 13, wr=.12); worn = scrap("worn", (.19, .175, .14), .5); shell = armour("shell", (.40, .26, .06), .3, metal=(.2, .15, .08))
def shawl(m, r=1.0, z0=58.6, z1=65.4, na=12):
    """a thick scarf wound round the neck"""
    SC = Tube([((CX, -.7, z0), 8.2 * r, 6.0 * r, 6.2 * r), ((CX, -.9, z0 + (z1 - z0) * .3), 7.6 * r, 6.4 * r, 6.0 * r), ((CX, -1.1, z0 + (z1 - z0) * .7), 6.0 * r, 6.2 * r, 5.3 * r), ((CX, -1.2, z1), 4.9 * r, 5.2 * r, 4.6 * r)], level=True); LOFT("shawl", "collar", SC, m, lambda p: B("Dorso3") if p.z < 61.4 else B("Collo"), [0, .3, .68, 1], na, off=.1, hi=dict(nt=40, na=80, wob=.5, folds=1.8, fs=.5), ext=1.5); return SC
def tail(m, a=(138, 176), z1=44, n="tail"):
    C_ = Tube([((CX, 0, 62), 7.4, 5, 6.2), ((CX, .3, 55), 7.8, 5, 7.0), ((CX, .8, 44), 8, 5, 9.2), ((CX, .8, 34), 8, 5, 11.5)], level=True); return CLOTH(n, "cape", C_, m, low, a, lambda q: C_.tz(z1), 3, 4, both=True, fine=(40, 30))
def cape(n, m, z1, span, wide=1.0, na=9, **k):
    C = Tube([((CX, -.2, 61.0), 7.2 * wide, 4.0, 5.2, 2.2), ((CX, 0, 56), 9.8 * wide, 5.6, 7.6, 2.4), ((CX, .2, 48), 10.0 * wide, 6, 8.0, 2.4), ((CX, .3, 40), 10.2 * wide, 6.4, 8.7, 2.4), ((CX, .4, 30), 10.8 * wide, 7, 9.7, 2.3), ((CX, .5, 21), 11.4 * wide, 7, 10.6, 2.3), ((CX, .5, 12), 11.8 * wide, 7, 11.4, 2.3)], level=True)
    return CLOTH(n, "cape", C, m, low, span, lambda a: C.tz(z1), na, 6, both=True, **k), C
def helmet(m, rings, name="pot", brim=None):
    H = Tube([(up_(0, y, w), *q) for y, w, *q in rings], level=True); LOFT(name, "head", H, m, HB, [0, .3, .62, .86, 1], 10, off=.05, caps=(None, .15), hi=dict(nt=30, na=48), ext=1.0, dens=1.2); return H
def apron(G):
    apr = armour("apr", lin((.36, .245, .15)), .25, .6, .6, metal=(.20, .125, .075))
    PLATE("ap", "blast", T, (z(37.6), z(56)), (-48, 48), apr, spine, (4, 5), off=1.0, th=.35, cut=(0, 0, .22, .22), cl=.35, wob=.3, ext=1.2); into("ap", plate("app", T, (z(46.6), z(50.6)), (-26, 26), rig, 1.45, .3, wob=.3), *[cyl(f"apt{i}", T.at(z(49), -16 + 11 * i, 2.1), T.at(z(53.4), -16 + 11 * i, 2.1), .32, (steel, brass, steel, dark)[i], bev=.08) for i in range(4)])
    for s, n in ((1, "SX"), (-1, "DX")): g = leg_tube((4.05, 3.8, 3.15, 2.9, 2.15), side=s); t = g.tz; PLATE(f"al{s}", "tass", g, (t(38.8), t(24.4)), (-50, 46) if s == 1 else (-46, 50), apr, B(n + " Coscia"), (3, 3), off=.75, th=.35, cut=(0, 0, .06, .06), wob=.4, seed=s)
if CLS == "assault": chest_rig(); belt(); bedroll(); legs(); arms(); pad(); mantle(); head(); hood()
if CLS == "heavy":        # a barrel of padded cloth: iron on both shoulders, a pot for a helmet, a box of belts on the back that feeds round the hip
    chest_rig(); belt(); legs(); arms(); pad(True, 1.22, scrap("scrap", (.255, .37, .135), .3, [((SH[0] + 6.6, -.3, 57.4), (1, 0, .1), 2.2, 8, .3)])); head(); shawl(cloth("sh", green, .3, 9, wr=.3, patchy=.3), 1.22, 58.2, 66.0)
    hm = scrap("pot", (.262, .372, .140), .3); helmet(hm, [(-.4, 68.9, 5.1, 5.7, 5.7), (-.4, 69.7, 4.55, 5.1, 5.1), (-.4, 71.2, 4.2, 4.7, 4.8), (-.3, 73.0, 2.9, 3.2, 3.4), (-.2, 73.9, .7, .7, .8)])
    BOX("am", "pack", (CX, 9.4, 51.6), (15.0, 6.8, 11.8), scrap("box", (.235, .225, .135), .35, [((CX, 12.8, 50.6), (0, 1, 0), 3.2, 0, .3)]), "pack", .4, skip="b"); into("am", box("aml", (CX, 9.4, 56.6), (15.4, 7.2, 1.7), scrap("lid", rust=.3), .25), *[box(f"ams{x}", (CX + x, 9.4, 51.4), (1.0, 7.2, 12.4), leather, .1) for x in (-5, 5)])
    CYL("dr", "pack", (CX - 6.0, 8.6, 60.2), (CX + 6.0, 8.6, 60.2), 2.7, cloth("rollm", green, .3, 10, wr=.3), "pack", n=8, bev=.8); into("dr", *[cyl(f"dr{x}", (CX + x - .4, 8.6, 60.2), (CX + x + .4, 8.6, 60.2), 2.8, leather, bev=.1) for x in (-3.6, 3.6)])
    pts = [(CX - 6.6, 9.4, 47.4), (CX - 10.6, 6.4, 44.4), (CX - 11.0, .5, 43.4), (CX - 8.6, -5.4, 44.0), (CX - 4.8, -7.6, 45.0)]; PIPE("feed", "feed", pts, 1.15, dark, ["pack", *[B("Dorso")] * 5], 5, 5, ext=.7); P = [np.array(p, float) for p in pts]
    into("feed", *[box(f"fd{i}", cr(P, (i + .5) / 26), (1.0, 1.0, 2.5), shell, .2, V((1, 0, 0)).rotation_difference(V(cr(P, min(1, (i + 1) / 26)) - cr(P, i / 26))).to_matrix()) for i in range(26)])
if CLS == "officer":      # a long coat, a broad peaked cap, half a cape from the left shoulder, no pack
    belt(); legs(plate_=False); arms(); head(gw); shawl(cloth("sh", green, .3, 9, wr=.3, patchy=.3), .92, 59.0, 65.0, 10)
    coat = cloth("coat", [lin((.225, .215, .130)), lin((.185, .172, .105))], .14, 9, wr=.3, patchy=.4); K_ = Tube([((CX, .2, 41.6), 7.3, 5.4, 5.5, 2.2), ((CX, .3, 36), 8.4, 6.0, 6.2, 2.2), ((CX, .4, 28), 9.2, 6.6, 7.2, 2.2), ((CX, .5, 19), 10.0, 7.2, 8.2, 2.2)], level=True)
    for s, n in ((1, "SX"), (-1, "DX")): CLOTH(f"coat{s}", f"coat{s}", K_, coat, lambda p, n=n: B("Bacino") if p.z > 38.5 else B(n + " Coscia"), (14, 178) if s == 1 else (182, 346), lambda a: K_.tz(20.5), 8, 5, both=True, fray=.02, wave=.5, seed=s)
    into("torso", *[plate(f"lap{s}", T, (z(43), z(60)), (s * 4, s * 46), coat, .45, .4, (.0, .35, 0, .0), cl=.6, wob=.25) for s in (-1, 1)], *[cyl(f"but{s}{q}", *[T.at(z(q), s * 17, o) for o in (.8, 1.25)], .38, brass, bev=.08) for s in (-1, 1) for q in (45.5, 49, 52.5)], pipe("sbelt", [T.at(z(q), a, 1.05) for q, a in ((42, 60), (47, 30), (52, 0), (57, -32), (60.4, -58))], .55, leather))
    cm = cloth("cap", green, .3, 11, wr=.12, dec=[(DEC, M, up_(0, -5.9, 71.85), (0, -1, -.5), 1.0, 0, 0)], patchy=.3); helmet(cm, [(-.6, 69.4, 4.15, 4.6, 4.7), (-.7, 70.8, 4.4, 5.0, 4.8), (-.8, 72.6, 6.0, 6.6, 5.9), (-.6, 73.6, 5.6, 6.0, 5.6), (-.4, 74.2, 1.2, 1.2, 1.2)], "cap"); into("cap", plate("capb", Tube([(up_(0, -.6, 69.4), 4.15, 4.6, 4.7), (up_(0, -.7, 70.8), 4.4, 5.0, 4.8)], level=True), (.0, .95), (0, 359.9), leather, .15, .25, nt=4, na=50))
    pk = [up_(-4.1, -3.4, 69.7), up_(-3.2, -6.6, 69.0), up_(0, -8.0, 68.7), up_(3.2, -6.6, 69.0), up_(4.1, -3.4, 69.7)]; SLAB("peak", "peak", pk, (0, 0, .5), leather, HB, .1)
    m = cloth("cape", green, .16, 8, wr=.28, dec=[(DEC, M, (CX + 5.2, 7.4, 50.5), (.35, 1, .05), 3.4, 0, .3)], patchy=.3); cape("cape", m, 31, (62, 200), 1.06, 8, fray=.03); pad(m=scrap("scrap", dec=[((SH[0] + 5.4, -.3, 57.4), (1, 0, .1), 1.9, 8, .3)]))
if CLS == "engineer":     # a leather apron, the welding mask down, tools that stand up over the shoulders, a coil of cable
    chest_rig(0); belt(); legs(); apron(None); arms(); head(gw, False); pad(m=scrap("scrap", dec=[((SH[0] + 5.4, -.3, 57.4), (1, 0, .1), 1.9, 8, .3)])); shawl(cloth("sh", green, .3, 9, wr=.3, patchy=.3), 1.1, 58.6, 64.4)
    F = Tube([(up_(0, -.9, 61.2), 3.7, 5.2, 3.4), (up_(0, -.9, 64.8), 4.9, 6.3, 4.0), (up_(0, -.8, 68.2), 5.0, 6.2, 4.2), (up_(0, -.6, 71.6), 4.7, 5.4, 4.0)], level=True); mm = scrap("mask", (.215, .205, .155), .45); PLATE("mask", "head", F, (0, 1), (-80, 80), mm, HB, (6, 3), off=.2, th=.5, cut=(.22, .22, .10, .10), cl=.35, bev=.12, ext=1.0, dens=1.2)
    GLASS.append(dict(kind="band", part="mask", c=[CX, -1.7], z=[67.8, 69.8], a=36, eye=1.4)); into("mask", plate("mwf", F, (F.tz(67.2), F.tz(70.4)), (-38, 38), dark, .72, .25, na=24), plate("mw", F, (F.tz(67.8), F.tz(69.8)), (-31, 31), plain("mglass", (.10, .30, .09), .1), .95, .12, na=24, bev=.03), plate("mst", F, (.80, .94), (-70, 70), scrap("mgr", rust=.2), .6, .2, na=40), *[cyl(f"mb{a}", F.at(.5, a, .5), F.at(.5, a, 1.0), .5, steel, bev=.08) for a in (-68, 68)])
    BOX("tp", "pack", (CX, 8.6, 51.6), (11.2, 6.0, 12.6), cloth("tpc", canvas, .3, 12, wr=.3, dec=[(DEC, M, (CX, 11.6, 50.6), (0, 1, 0), 2.8, 0, .3)]), "pack", .7, skip="b"); into("tp", box("tpl", (CX, 8.7, 57.0), (11.6, 6.4, 2.6), pat2, .4), *[box(f"tps{x}", (CX + x, 8.6, 51.6), (.9, 6.4, 12.9), leather, .1) for x in (-3.7, 3.7)])
    for s, a, b, m_ in ((-1, (CX - 3.8, 8.2, 57), (CX - 7.6, 8.8, 73.5), steel), (1, (CX + 3.2, 8.8, 57), (CX + 5.8, 9.4, 71.0), pat1)):
        CYL(f"tool{s}", "tool", a, b, .75, m_, "pack", n=5, bev=.1); d = V(b) - V(a); BOX(f"th{s}", "tool", V(b) + d.normalized() * .8, (4.6, 1.5, 2.6) if s == -1 else (6.4, 2.0, 2.4), steel if s == -1 else worn, "pack", .25, V((0, 0, 1)).rotation_difference(d).to_matrix())
    CYL("coil", "pack", (CX - 7.8, 7.6, 49.6), (CX - 5.4, 7.6, 49.6), 3.6, plain("cable", (.02, .02, .018), .5), "pack", n=8, bev=.7); into("coil", *[pipe(f"co{x}{r_}", [(CX - x, 7.6 + r_ * math.cos(k * .628), 49.6 + r_ * math.sin(k * .628)) for k in range(11)], .42, rub) for x, r_ in ((7.7, 1.6), (7.8, 2.5), (7.6, 3.3), (6.6, 3.5), (5.8, 3.4))], cyl("cow", (CX - 8.2, 7.6, 49.6), (CX - 7.4, 7.6, 49.6), .9, gw, bev=.1))
if CLS == "medic":        # white bands, a white cross on the breast and on a big round sack, a satchel
    into("torso", plate("rgb", T, (z(44.7), z(46.7)), (0, 359.9), leather, .35, .3, nt=4, na=50)); belt(); legs(); arms(band=wcl); head(); hood()
    PLATE("bib", "blast", T, (z(44.6), z(57.6)), (-44, 44), crossed("bibm", green, ((CX, -6.8, 50.2), (0, -1, 0), 4.0)), spine, (4, 3), off=1.05, th=.35, cut=(.04, .04, .05, .05), wob=.3, hi=dict(na=36, nt=24)); mantle(None, True, .78, .42, .12, decs=man("man"))
    into("hood", *[loft("hband", Tube([(up_(0, 0, 70.0), 5.32, 6.6, 6.35), (up_(0, .2, 71.6), 4.92, 6.4, 6.45)], level=True), wcl, 4, 60, caps=False)])
    BOX("mb", "pack", (CX, 9.6, 51.2), (13.0, 7.6, 14.6), crossed("sackm", canvas, ((CX, 13.4, 50.6), (0, 1, 0), 4.4)), "pack", 1.4, taper=(.86, .84), skip="b", ext=1.6); into("mb", box("mbg", (CX, 12.9, 50.6), (9.4, 1.4, 9.4), crossed("sackg", green, ((CX, 13.8, 50.6), (0, 1, 0), 3.9)), .3), *[box(f"mbs{x}", (CX + x, 9.6, 51.2), (.9, 8.1, 14.8), leather, .1) for x in (-5.4, 5.4)])
    CYL("str", "pack", (CX - 9.4, 8.6, 60.4), (CX + 9.4, 8.6, 60.4), 2.2, cloth("blan", [(.36, .37, .33), (.27, .27, .24)], .3, 10, wr=.3), "pack", n=8, bev=.7); into("str", *[cyl(f"stb{x}", (CX + x - .45, 8.6, 60.4), (CX + x + .45, 8.6, 60.4), 2.3, gw, bev=.1) for x in (-5.4, 5.4)])
if CLS == "marksman":     # slim under a torn cloak that falls to the calves; one long glass at the eye
    chest_rig(); belt(); legs(); arms(); head(goggles=False); hood(); mantle(None, False, .96, .30, .10); rag = cloth("rag", [tuple(q * .8 for q in Gc), lin((.225, .235, .110)), tuple(q * .5 for q in Gc)], .16, 8, wr=.34, patchy=.4, dec=[(DEC, M, (CX, 9.0, 37), (0, 1, .1), 3.6, 0, .4)])
    cape("cape", rag, 13.0, (84, 276), 1.02, 13, fray=.10, wave=1.0, ext=1.8)
    p = V(up_(-1.7, -3.9, 67.6)); d = V((0, -1, 0)); s = CYL("scope", "head", p, p + d * 6.4, 1.35, dark, HB, r2=1.75, n=8, bev=.15, dens=1.3); into("scope", cyl("sc1", p + d * 5.6, p + d * 6.5, 1.8, brass, bev=.12), cyl("sc2", p + d * 6.2, p + d * 6.6, 1.35, plain("lens", (.10, .42, .10), .1, 0, .5), bev=.05), cyl("sc3", p + d * 2.2, p + d * 3.2, 1.62, leather, bev=.1)); p2 = V(up_(1.6, -3.9, 67.6)); GLASS.append(dict(kind="disc", part="head", c=[*(p2 - V((0, 1.0, 0)))], n=[0, -1, 0], r=1.15)); into("head", cyl("g2", p2 + V((0, .4, 0)), p2 - V((0, .9, 0)), 1.3, dark, bev=.12), cyl("g3", p2 - V((0, .6, 0)), p2 - V((0, 1.05, 0)), 1.0, glass, bev=.1))
    CYL("rif", "pack", (CX + 6.6, 10.0, 41.0), (CX - 6.2, 8.8, 74.5), 1.35, pat1, "pack", n=6, bev=.3); q = lambda f: V((CX + 6.6, 10.0, 41.0)).lerp(V((CX - 6.2, 8.8, 74.5)), f); into("rif", *[cyl(f"rfy{i}", q(f), q(f + .05), 1.5, m_, bev=.05) for i, (f, m_) in enumerate(((.05, gw), (.34, leather), (.62, wrap), (.90, gw)))])
if CLS == "breacher":     # heavy in front: a welded plate from chin to belly, shells across it, an iron pot with a slit, a road sign on the arm
    belt(); legs(); arms(); pad(True, 1.08, scrap("scrap", dec=[((SH[0] + 5.8, -.3, 57.4), (1, 0, .1), 1.9, 8, .3)])); head(gw, False); shawl(cloth("sh", green, .3, 9, wr=.3, patchy=.3), 1.12, 58.4, 65.0)
    PLATE("bl", "blast", T, (z(43.6), z(60.2)), (-62, 62), worn, chest, (6, 4), off=2.0, th=1.0, cut=(.10, .10, .16, .16), cl=.26, bulge=.5, bev=.18, ext=1.0, wob=.2); gr = scrap("bdec", rust=.25, dec=[(*on(T, z(56.4), 0, 3.4), 2.3, 0, .3)]); into("bl", plate("blg", T, (z(53.6), z(59.4)), (-48, 48), gr, 3.05, .35, (.02, .02, .14, .14), na=40, wob=.3, bulge=.55), plate("blh", T, (z(44.4), z(47.0)), (-50, 50), stripes("hz", tuple(q * .9 for q in Gc), (.030, .026, .020), (.10, .095, .085), 1.5), 2.95, .3, na=40, nt=4), *[bolt_ for a in (-54, 54) for q in (47, 52, 57) for bolt_ in [cyl(f"bb{a}{q}", *[T.at(z(q), a, o) for o in (3.1, 3.7)], .36, steel, n=6, bev=.05)]])
    PLATE("shl", "blast", T, (z(48.0), z(52.4)), (-47, 47), leather, chest, (6, 1), off=3.2, th=1.0, hi=dict(na=40)); into("shl", *[c for i in range(12) for p, n in [on(T, z(50.2), -44 + 8 * i, 4.3)] for c in (cyl(f"sh{i}", p + V((0, 0, -1.0)), p + V((0, 0, 1.8)), .68, pat2, bev=.12), cyl(f"sb{i}", p + V((0, 0, -1.8)), p + V((0, 0, -.8)), .72, shell, bev=.08))])
    H = helmet(scrap("pot", (.262, .372, .140), .4), [(-.9, 62.6, 4.6, 5.6, 4.4), (-.8, 66.2, 5.0, 5.9, 4.9), (-.7, 69.6, 4.9, 5.6, 5.1), (-.5, 72.0, 3.9, 4.3, 4.3), (-.3, 73.6, 1.6, 1.8, 2.0)]); h = lambda q: H.tz(q + .9)
    GLASS.append(dict(kind="band", part="pot", c=[CX, -.75], z=[67.95, 69.45], a=56, eye=2.0)); into("pot", plate("slit", H, (h(67.0), h(68.6)), (-58, 58), dark, .12, .3, na=36), plate("slg", H, (h(67.4), h(68.2)), (-52, 52), plain("sg", (.16, .20, .11), .2), .3, .15, na=36, nt=2), plate("seam", H, (h(63), h(66.6)), (-4, 4), worn, .2, .35), *[plate(f"sw{s}", H, (h(63.4), h(72)), (s * 74, s * 100), worn, .12, .4, wob=.3) for s in (-1, 1)], *[plate(f"br{i}", H, (h(63.8 + i * .9), h(64.2 + i * .9)), (s * 14, s * 34), dark, .1, .12, nt=2) for i in range(3) for s in (-1, 1)])
    X = lambda w: EL[0] + (w - EL[2]) * (WR[0] - EL[0]) / (WR[2] - EL[2]) + 2.2; tilt = V((0, 0, 1)).rotation_difference(V((X(1) - X(0), 0, 1))).to_matrix(); R_ = 7.4; q = [(R_ * math.cos(math.radians(22.5 + 45 * k)), 43.6 + R_ * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]; SLAB("shield", "shield", [(X(w), y - 1.8, w) for y, w in q], (.9, 0, 0), worn, B("SX Avambraccio"), .12)
    ax = V((X(1) - X(0), 0, 1)).normalized().cross(V((0, 1, 0))).normalized(); ax = ax if ax.x > 0 else -ax; c = V((X(43.6) + .9, -1.8, 43.6)); into("shield", cyl("sg1", c, c + ax * .35, 6.2, scrap("sign", rust=.35, dec=[(tuple(c), tuple(ax), 4.4, 0, .3)]), n=8, bev=.08), *[cyl(f"sgb{k}", c + V((0, 6.0 * math.cos(k * 1.571 + .785), 6.0 * math.sin(k * 1.571 + .785))) - ax * .1, c + V((0, 6.0 * math.cos(k * 1.571 + .785), 6.0 * math.sin(k * 1.571 + .785))) + ax * .5, .4, steel, bev=.05) for k in range(4)])
if CLS == "recon":        # the lightest: no hood and no pack, a headset with a long antenna, a scarf that flies behind
    into("torso", *[pipe(f"st{s}", [T.at(z(48.8), 43 * s, .5), T.at(z(54.6), 43 * s, .5), T.at(z(60), 58 * s, .5)], .5, leather) for s in (-1, 1)], plate("rgb", T, (z(45.5), z(47.3)), (0, 359.9), leather, .3, .3, nt=4, na=50)); pouch("mp0", "trunk", T, z(48.4), 30, (3.3, 1.8, 4.6), (rig, gw), chest, 1.3, 1.9, bev=.4); belt(); legs((3.5, 3.2, 2.75, 2.6, 2.0)); G = arms((2.8, 2.5, 2.3, 2.35, 1.75)); hd, h = head(gw)
    sc = cloth("sh", green, .3, 9, wr=.3, patchy=.3); shawl(sc, .98, 58.8, 65.6, 10); tail(sc, (182, 222), 36); tail(sc, (150, 178), 45, "tail2")
    ear = V(up_(3.9, -.5, 66.8)); CYL("ear", "head", ear - V((.8, 0, 0)), ear + V((1.0, 0, 0)), 1.9, dark, HB, n=8, bev=.25, mirror=True, dens=1.2); into("ear", cyl("ear2", ear + V((.8, 0, 0)), ear + V((1.2, 0, 0)), 1.1, scrap("eg", rust=.1), bev=.1)); PIPE("hb", "head", [up_(-4.1, -.5, 68), up_(-3.7, -.5, 71), up_(0, -.5, 73.0), up_(3.7, -.5, 71), up_(4.1, -.5, 68)], .5, dark, HB, 4, 6, ext=.5); PIPE("mic", "head", [up_(-4.4, -1.6, 66.2), up_(-4.3, -4.0, 64.8), up_(-2.0, -6.0, 64.2)], .28, dark, HB, 3, 2, ext=.5)
    CYL("ant", "ant", up_(5.0, .2, 67.4), up_(6.4, 3.6, 86.5), .32, dark, HB, r2=.16, n=3, bev=0, ext=.3); BOX("tip", "ant", up_(6.4, 3.6, 86.6), (.8, .8, 1.3), gw, HB, .1); BOX("rad", "pack", (CX - 1.0, 8.1, 50.6), (5.6, 3.0, 7.4), worn, "pack", .3, skip="b"); into("rad", box("rad2", (CX - 1.0, 9.6, 52.6), (4.0, .4, 1.6), gw, .1))
bake(os.path.join(SRC, f"vrd_{CLS}.png"), SIZE, SAMPLES); write(os.path.join(SRC, f"vrd_{CLS}.json"))
