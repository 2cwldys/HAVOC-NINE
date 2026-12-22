# side 4 (green): partisans in hoods, wraps, goggles and mended gear, olive and brown with green cloth      blender: vrd.py <class> [samples] [pixels]
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
import looks
A = sys.argv[sys.argv.index("--") + 1:]; CLS = A[0]; SAMPLES = int(A[1]) if len(A) > 1 else 32; SIZE = int(A[2]) if len(A) > 2 else 1024; SRC = os.path.join(HERE, "..", "source")
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
DEC = os.path.join(SRC, "dec_vrd.png"); L = looks.VRD; lin = lambda c: tuple(((q + .055) / 1.055) ** 2.4 if q > .04 else q / 12.92 for q in c)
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
T = Tube([((CX, .3, 33.8), 7.3, 5.1, 5.5), ((CX, .3, 36.8), 7.5, 5.2, 5.6), ((CX, 0, 40.8), 6.8, 4.7, 4.9), ((CX, -.2, 43.6), 6.8, 4.8, 4.9), ((CX, -.6, 49.4), 7.7, 5.3, 5.1, 2.2), ((CX, -.9, 55), 8.3, 5.4, 5.4, 2.3), ((CX, -.7, 59), 7.8, 4.6, 5.0, 2.2), ((CX, -.6, 61.4), 5.0, 3.5, 4.0), ((CX, -.8, 63.2), 3.1, 3.0, 3.1), ((CX, -1.2, 65.5), 2.8, 2.8, 2.8)], level=True); z = T.tz
LOFT("torso", "trunk", T, jac, spine, [0, z(37), z(40.6), z(43), z(46.6), z(50), z(54.6), z(58.6), z(61.4)], 14, off=lambda t, a: .75 if z(39) < t < z(42) else .9 if z(44) < t < z(53) else .25, caps=(.4, None), hi=dict(nt=70, na=72, wob=.35, folds=.7, ws=.3, fs=.42), ext=1.7)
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
    for i, a in enumerate((-46, -17, 12, 40)):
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
        G = leg_tube(r, side=s); t = G.tz; N = f"leg{s}"; LOFT(N, "legs", G, tro, thigh(n), [0, t(37.6), t(32), t(26), t(22.6), t(20.2), t(15.6), t(10.2), t(7.8), t(6.2)], 10, off=lambda q, a: .2 if q < t(19) else .55 if q < t(9) else .05, seam=-90 * s, hi=dict(nt=84, na=48, wob=.35, folds=.8, seed=s * 9, fs=.40), ext=1.1)
        for i in range(8): into(N, plate(f"lw{s}{i}", G, (t(15.6 - i * 1.2), t(14.0 - i * 1.2)), (170 + 9 * i, 529.9 + 9 * i), gw if (i in (2, 3) and s == -1) or (i in (4, 5) and s == 1) else wrap, .28 + .1 * (i % 2) + .05 * noise.noise(V((i, s, 0))), .22, nt=4, na=44, bev=.08, wob=.35, seed=i))
        for a, b_ in ((15, 6.6), (6.6, 15)): into(N, pipe(f"lr{s}{a}", [G.at(t(a + (b_ - a) * f), -75 + 150 * f, .8) for f in (0, .25, .5, .75, 1)], .2, rope))
        if s == -1: stitched(N, "pk1", G, (t(24.6), t(19.4)), (-38, 40), pat2, 1); stitched(N, "pk3", G, (t(34.4), t(30.8)), (-120, -72), pat1, 4)
        else: stitched(N, "pk2", G, (t(33.4), t(29)), (6, 52), pat1, 2); into(N, *[plate(f"ks{q}", G, (t(q), t(q - .9)), (0, 359.9), rig, .2, .22, nt=3, na=40, bev=.05) for q in (24, 19.6)])
        if s == 1 and plate_:
            k = knee_tube(3.2); p = PLATE("kp", "legs", k, (.05, .95), (-54, 54), scrap("scrap2", (.19, .165, .115), .45), lambda p: B("SX Coscia") if p.z > 22.4 else B("SX Polpaccio"), (3, 3), off=.4, th=.45, cut=(.25, .25, .32, .32), cl=.35, bulge=.15, bev=.14, wob=.3); p.hi += [cyl(f"kr{a}{q}", k.at(q, a, .8), V(k.at(q, a, 1.12)), .22, steel, bev=.05) for a in (-40, 40) for q in (.3, .72)]
    BOOT("boot", leather, rub, 7.0, 2.3)
# ---- arms: sleeves, wrapped forearms (the left one, and mirrored), hands in leather
def arms(r=(3.15, 2.8, 2.45, 2.45, 1.75)):
    G = arm_tube(r); t = G.tz; LOFT("arm", "arms", G, jac, upper, [0, t(58), t(54.6), t(49.6), t(46.4), t(42.6), t(37.2)], 8, off=lambda q, a: .2 if q < t(45) else .45, seam=-90, hi=dict(nt=60, na=40, wob=.3, folds=.8, seed=3, fs=.45), mirror=True, ext=1.1)
    for i in range(7): into("arm", plate(f"aw{i}", G, (t(45.6 - i * 1.12), t(44.2 - i * 1.12)), (190 + 12 * i, 549.9 + 12 * i), gw if i in (1, 2) else wrap, .25 + .1 * (i % 2), .2, nt=4, na=40, bev=.07, wob=.3, seed=i + 9))
    into("arm", plate("ab", G, (t(52.4), t(50.4)), (0, 359.9), gw, .35, .3, nt=6, na=44, bev=.08, wob=.4)); HAND("hand", leather); return G
def pad():
    S = V(SH) - V((8.6, .4, 57.2)); q = lambda x, y, w: tuple(V((x, y, w)) + S); D = Tube([(q(7.4, .3, 62.0), 1.6, 2.4), (q(8.4, .3, 61.0), 3.3, 3.8), (q(9.4, .3, 57.6), 4.2, 4.6), (q(10.0, .4, 53.4), 4.1, 4.4)], level=True); m = scrap("scrap", dec=[(*on(D, .42, 82, .7), 1.9, 8, .3)])
    s = PLATE("sp", "arms", D, (.05, .62), (-22, 196), m, "pad_l", (6, 3), off=.6, th=.42, cut=(.05, 0, .12, .06), hi=dict(nt=20, na=30), bev=.1, wob=.35, dens=1.1); PLATE("sp2", "arms", D, (.60, .97), (-6, 176), m, "pad_l", (5, 1), off=.3, th=.4, cut=(0, .03, .16, .10), hi=dict(nt=12, na=30), bev=.1, wob=.35, seed=4)
    for a in (0, 45, 90, 135, 170): p, n = on(D, .56, a, 1.0); s.hi.append(cyl(f"rv{a}", p, p + n * .25, .24, steel, bev=.06))
# ---- the mantle over the shoulders, its hem torn
MT = Tube([((CX, -.9, 64.4), 3.9, 3.7, 3.9), ((CX, -.6, 62.8), 7.0, 4.7, 5.0, 2.1), ((CX, -.4, 61.3), 10.8, 5.7, 6.1, 2.3), ((CX, -.4, 58.4), 13.2, 6.8, 7.1, 2.4), ((CX, -.4, 55), 13.8, 7.2, 7.6, 2.4), ((CX, -.3, 51.4), 13.4, 6.9, 7.9, 2.4), ((CX, -.2, 46.4), 13.0, 7.0, 8.3, 2.4)], level=True)
def mantle(hem_=None, dec=True, back=.90, front=.40, side=.40, n2=260, n1=46, lo=(22, 5)):
    sm = lambda q: q * q * (3 - 2 * q); wv = lambda a, s: noise.noise(V((math.cos(math.radians(a)) * s, math.sin(math.radians(a)) * s, 1)))
    def hem(a, fine=1):
        fr = abs((a + 180) % 360 - 180); h = back - front * sm(min(1, max(0, 1 - fr / 75) * 1.5)) - side * sm(min(1, max(0, 1 - abs(a - 90) / 42) * 1.6)) - .12 * max(0, 1 - abs(a - 270) / 40) - .10 * max(0, 1 - abs(abs(a - 180) - 52) / 34) + .10 * wv(a, 3); return min(1.0, max(.34, h + fine * (.05 * noise.noise(V((a * .19, 3, 0))) - .10 * max(0, noise.noise(V((a * .33, 9, 0))) - .25))))
    vs = []
    for i in range(n1 + 1):
        for k in range(n2):
            a = 360 * k / n2; t = i / n1 * hem(a); w = .75 * (i / n1) ** 1.3; o = w * (math.sin(math.radians(a) * 13 + 1.5 * math.sin(math.radians(a * 3))) * .55 + noise.noise(V((a * .05, t * 2, 7)))) + .5 * noise.noise(MT.at(t, a) * .22); vs.append(MT.at(t, a, o))
    o = obj("mantle", vs, [(i * n2 + k, i * n2 + (k + 1) % n2, (i + 1) * n2 + (k + 1) % n2, (i + 1) * n2 + k) for i in range(n1) for k in range(n2)], man("man", [((CX, 6.8, 55.7), (0, 1, .1), 3.4, 0, .45)] if dec else ())); fixn(o); mod(o, "SOLIDIFY", thickness=.28); mod(o, "SUBSURF", levels=1, render_levels=1)
    def bone(p):
        x = p.x - CX
        if p.z > 62.4: return B("Collo") if p.z > 63.6 else B("Dorso3")
        if abs(x) > 7.4 and not (p.y > 2.5 and p.z < 53.5): return "pad_l" if x > 0 else "pad_r"
        if p.y > 2.5: return "pack"                                    # the back hangs from the upper spine and does not stand off when an arm hangs down
        return B("Dorso3") if p.z > 57.4 else B("Dorso2")
    s = Piece("mantle", "mantle", ext=1.5, deep=2.4); na, nt = lo; R = []; W = 66; ls = []; js = [0, .16, .32, .52, .76, 1][:nt] + [1]
    for i, f in enumerate(js):
        r = []
        for k in range(na): a = 180 + 360 * k / na; h = hem(a % 360, .6) - (.035 if k % 2 and i == len(js) - 1 else 0); r.append((s.add(MT.at(f * h, a, .15 + .25 * f), bone), f * h * 24))
        R.append(r)
    for i in range(len(js) - 1):
        for k in range(na): j = (k + 1) % na; s.face((R[i][k][0], R[i][j][0], R[i + 1][j][0], R[i + 1][k][0]), [(k / na * W, R[i][k][1]), ((k + 1) / na * W, R[i][j][1]), ((k + 1) / na * W, R[i + 1][j][1]), (k / na * W, R[i + 1][k][1])])
    out(s); s.chart(); s.hi.append(o)
# ---- the head: a face in the shade, scarf over the nose, goggles; the hood
DH = V((CX, -.8, .9)); up_ = lambda x, y, w: tuple(V((x, y, w)) + DH); HB = B("Testa")
def head():
    hd = Tube([(up_(0, -.9, 61), 2.6, 2.7, 2.6), (up_(0, -1.0, 63.2), 3.0, 3.5, 3.0), (up_(0, -.9, 65.6), 3.3, 3.8, 3.7), (up_(0, -.7, 68), 3.45, 3.7, 4.1), (up_(0, -.5, 70), 3.2, 3.2, 3.8), (up_(0, -.4, 71.6), 2.0, 2.0, 2.5), (up_(0, -.3, 72.0), .6, .6, .7)], level=True); h = lambda q: hd.tz(q + .9)
    F = Tube([(up_(0, -.2, 59.6), 5.6, 4.9, 4.4), (up_(0, -.9, 61.8), 4.6, 5.0, 4.0), (up_(0, -1.0, 63.4), 3.9, 4.6, 3.8), (up_(0, -1.0, 65.0), 3.75, 4.55, 3.9), (up_(0, -.9, 66.4), 3.6, 4.4, 4.0), (up_(0, -.8, 67.2), 3.45, 3.85, 4.0), (up_(0, -.8, 68.5), 3.5, 3.85, 4.1), (up_(0, -.7, 69.2), 3.75, 4.15, 4.3), (up_(0, -.6, 71.0), 3.2, 3.5, 3.8), (up_(0, -.2, 73.0), 1.9, 2.2, 2.4)], level=True); f = lambda q: F.tz(q + .9)
    s = lo_loft("head", "head", F, [f(60.2), f(62), f(64.8), f(66.5), f(67.3), f(68.7), f(70.4), f(72.9)], 12, lambda p: HB if p.z > 64.4 else B("Collo") if p.z > 62.2 else B("Dorso3"), .1, ext=1.0, dens=1.35); s.hi.append(loft("hd", hd, skin, 24, 36))
    into("head", loft("brw", Tube([(up_(0, -.85, 68.75), 3.42, 3.78, 4.1), (up_(0, -.75, 69.1), 3.68, 4.02, 4.3), (up_(0, -.65, 70.0), 3.62, 3.85, 4.2), (up_(0, -.55, 71.0), 3.1, 3.3, 3.7), (up_(0, -.4, 71.9), 2.1, 2.2, 2.6), (up_(0, -.3, 72.4), .6, .6, .7)], level=True), wrap, 30, 60, wob=.3, folds=1.2, fs=1.1), *[plate(f"brw{i}", hd, (h(z0), h(z1)), (0, 359.9), wrap if i else gw, .42 + .12 * i, .22, nt=5, na=50, bev=.08, wob=.35, seed=i + 3) for i, (z0, z1) in enumerate(((68.75, 69.75), (69.55, 70.55)))],
         loft("scf", Tube([(up_(0, .1, 58.6), 7.0, 5.7, 5.4), (up_(0, -.4, 60.3), 5.4, 5.3, 4.5), (up_(0, -.9, 61.8), 4.6, 5.0, 4.0), (up_(0, -1.0, 63.4), 3.9, 4.6, 3.8), (up_(0, -1.0, 65.0), 3.75, 4.55, 3.9), (up_(0, -.9, 66.3), 3.7, 4.5, 4.0), (up_(0, -.9, 66.7), 3.45, 4.0, 3.9)], level=True), scarf, 36, 60, wob=.25, folds=1.3, fs=.75, caps=False), plate("gs", hd, (h(66.9), h(68.3)), (40, 320), leather, .3, .3, nt=4, na=40, bev=.06), box("gb", hd.at(h(67.7), 0, .55), (1.0, .5, .5), dark, .12))
    p, n = on(hd, h(67.6), 25, .15); s = lo_cyl("gog", "head", p - n * .3, p + n * 1.15, 1.44, HB, 1.36, 8, (0, 1), mirror=True, dens=1.5); s.hi += [cyl("g", p - n * .3, p + n * .95, 1.42, dark, r2=1.3, bev=.12), cyl("gr", p + n * .75, p + n * 1.15, 1.38, brass, bev=.12), cyl("gg", p + n * .9, p + n * 1.2, 1.12, glass, bev=.1)]
def hood(open_=51, nv_lo=11):
    ho = Tube([(up_(0, .2, 59.3), 7.9, 5.6, 6.3), (up_(0, 0, 60.9), 5.9, 5.6, 5.5), (up_(0, -.1, 63), 5.0, 5.9, 5.1), (up_(0, -.1, 66), 4.95, 6.3, 5.3), (up_(0, -.1, 69), 4.95, 6.3, 5.8), (up_(0, .2, 71.4), 4.4, 5.9, 5.9), (up_(0, .7, 73.2), 3.2, 4.5, 5.2), (up_(0, 1.5, 74.4), 1.7, 2.6, 3.6), (up_(0, 2.2, 74.9), .3, .4, .6)], level=True); nu, nv, vs = 90, 90, []
    def edge(t): zz = cr(ho.c, t)[2] - .9; return open_ * math.sqrt(max(0, 1 - max(0, (zz - 67.2) / 5.6) ** 2)) * (1 - .45 * min(1, max(0, (65 - zz) / 5.5)) ** 1.5), zz
    for i in range(nu + 1):
        t = i / nu; o_, zz = edge(t)
        for k in range(nv + 1):
            g = k / nv; a = o_ + (360 - 2 * o_) * g; e = min(g, 1 - g) * (360 - 2 * o_); low = max(0, (64 - zz) / 5); o = .42 * math.exp(-(e / 5) ** 2) * (1 if o_ > 3 else o_ / 3) + .5 * noise.noise(V((a * .035, zz * .10, 3))) + (.35 + .7 * low) * noise.noise(V((a * .085, zz * .13, 8))) + .5 * (abs(noise.noise(V((a * .02, zz * .42 + a * .012, 5)))) - .2); vs.append(ho.at(t, a, o * (1 if t < .85 else (1 - t) / .15)))
    w = nv + 1; o = obj("hood", vs, [(i * w + k, i * w + k + 1, (i + 1) * w + k + 1, (i + 1) * w + k) for i in range(nu) for k in range(nv)], man("hoodm")); fixn(o); mod(o, "SOLIDIFY", thickness=.34, offset=0); mod(o, "SUBSURF", levels=1, render_levels=1)
    bone = lambda p: HB if p.z > 64.8 else B("Collo") if p.z > 62.3 else B("Dorso3"); s = Piece("hood", "head", ext=1.2, deep=2.4); ts = [ho.tz(q + .9) for q in (60.6, 62, 65, 68.4, 70.8, 72.3, 73.4)] + [.955]; R = []; W = 32; lv = 0; ls = []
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
    s = Piece("lining", "head", ext=.3, deep=2.0); m = next(i for i, t in enumerate(ts) if edge(t)[0] < .01); rim = [(i, 0) for i in range(m + 1)] + [(i, nv_lo) for i in range(m, -1, -1)]; P = []; y = 0; hv, hf = [], []
    for q, (i, k) in enumerate(rim):
        p = V(ho.at(ts[i], 180 + (180 - edge(ts[i])[0]) * (2 * k / nv_lo - 1), .25)); c = V((CX, -.6, p.z)); high = max(0, p.z - 70) / 4; b_ = c + (p - c) * .55 + V((0, 2.4, -1.9 * high)); y += (p - P[-1][2]).length if P else 0; P.append((s.add(p, bone), s.add(b_, bone), p, y)); hv += [p, b_]
    for a, b_ in zip(P, P[1:]): s.face((a[0], b_[0], b_[1], a[1]), [(0, a[3]), (0, b_[3]), (2.6, b_[3]), (2.6, a[3])]); n = 2 * P.index(a); hf.append((n, n + 2, n + 3, n + 1))
    f = s.f[2]; nn = (s.v[f[1]] - s.v[f[0]]).cross(s.v[f[2]] - s.v[f[0]])
    if nn.dot(V((CX, -4, s.v[f[0]].z)) - s.v[f[0]]) < 0: s.f = [q[::-1] for q in s.f]; s.uv = [q[::-1] for q in s.uv]; hf = [q[::-1] for q in hf]
    s.chart(); s.hi.append(obj("lin", hv, hf, scarf))
if CLS == "assault": chest_rig(); belt(); bedroll(); legs(); arms(); pad(); mantle(); head(); hood()
bake(os.path.join(SRC, f"vrd_{CLS}.png"), SIZE, SAMPLES); write(os.path.join(SRC, f"vrd_{CLS}.json"))
