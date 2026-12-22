# The Softsuit player model, step 1 of 2: its shape and its textures, both from the owner's picture (source/softsuit_sheet.png: front, his left,
# back, his right). No donor and no base body: every part is a loft whose rings take their widths from the picture's own edges, row by row,
# set round the bones of The Specialists' skeleton at rest (front -y, his left +x, 13 pixels a unit); the texture of a loft is unrolled and
# painted from the four views. Tank, hose, straps, rings, discs, lamps, handle, wrist screen and hands are pieces of their own.
#   python shape.py            writes source/mesh.json and source/tex_*.png; then: node model.mjs
#   python shape.py fem        the woman: the same parts and textures on her own measures; writes source/mesh_fem.json; then: node model.mjs fem
import json, math, os, sys, numpy as np
from collections import Counter
from PIL import Image, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__)); SRC = os.path.join(HERE, '..', 'source')
IM = np.asarray(Image.open(os.path.join(SRC, 'softsuit_sheet.png')).convert('RGB')).astype(float); PH, PW = IM.shape[:2]
r, g, b = IM[..., 0], IM[..., 1], IM[..., 2]; FG = ~((b - g > 30) & (r - g > 8) & (b > r + 6))
FG = np.asarray(Image.fromarray((FG * 255).astype('uint8')).filter(ImageFilter.MedianFilter(3)).filter(ImageFilter.MinFilter(3))) > 0
D2 = math.pi / 180; FEM = 'fem' in sys.argv[1:]; CX = 0 if FEM else .2  # CX: the body's middle


def spread(im, ok, n=40):
    """the picture beyond the figure's edge: its nearest colours carried out, so that no purple gets into a texture"""
    im = im.copy(); ok = ok.copy()
    for _ in range(n):
        s = np.zeros_like(im); c = np.zeros(ok.shape)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)): s += np.roll(im * ok[..., None], (dy, dx), (0, 1)); c += np.roll(ok, (dy, dx), (0, 1))
        new = ~ok & (c > 0); im[new] = s[new] / c[new][:, None]; ok |= new
    return im


CLEAN = spread(IM, FG)


def sample(im, x, y):
    x = np.clip(x, 0, PW - 1.001); y = np.clip(y, 0, PH - 1.001); i = x.astype(int); j = y.astype(int); f = (x - i)[..., None]; h = (y - j)[..., None]
    return (im[j, i] * (1 - f) + im[j, i + 1] * f) * (1 - h) + (im[j + 1, i] * (1 - f) + im[j + 1, i + 1] * f) * h


# the back without the tank, its hose and valve: the black cloth of the trousers carried over, back and forth
BACK = CLEAN.copy()
for y in range(150, 432):
    sy = 588 + abs((y - 150) % 144 - 72)
    for x in range(948, 1048):
        k = min(1, max(0, (y - 176) / 12)) * (max(0, (432 - y) / 27) if y > 405 else 1); sx = 906 + int((x - 948) * .78)
        BACK[y, x] = BACK[y, x] * (1 - k) + CLEAN[sy, sx] * k

# the sleeves without the painted badges (they are pieces of their own): the cloth beside them, back and forth
SLEEVE = CLEAN.copy()
def cover(x0, x1, y0, y1, a, n):
    for y in range(y0, y1):
        for x in range(x0, x1):
            k = min(1, (x - x0 + 1) / 5, (x1 - x) / 5, (y - y0 + 1) / 5, (y1 - y) / 5); t = x - x0; SLEEVE[y, x] = SLEEVE[y, x] * (1 - k) + CLEAN[y, a + (t % n if t // n % 2 == 0 else n - 1 - t % n)] * k
cover(644, 702, 212, 276, 622, 20); cover(1312, 1376, 208, 280, 622, 20)

Z = lambda y: (977 - y) / 13
TEX = {}; TRIS = []  # a triangle: [texture, [[x, y, z, u, v, bone] * 3]]
def tex(name, w=512, h=512, fill=(24, 24, 26)): TEX[name] = np.tile(np.array(fill, float), (h, w, 1))
def tri(t, *c): TRIS.append([t, [[*map(float, q[0]), float(q[1][0]), float(q[1][1]), q[2]] for q in c]])
def dark_(t, *c): tri('soft_gear', *[(q[0], (.45, .65), q[2]) for q in c])
def flat(t, *c): tri('soft_gear', *[(q[0], ((8 + (abs(q[0][0]) - (6.8 if FEM else .8)) / 5.2 * 112) / 512, (268 + (q[0][1] + 6.2) / 10.6 * 224) / 512), q[2]) for q in c])
def quad(t, a, b, c, d): tri(t, a, b, c); tri(t, a, c, d)
B = lambda n: 'Bip01 ' + n


class Loft:
    """rows: [front y, (front lo, hi), (back lo, hi), (left lo, hi), (right lo, hi)] in pixels (None: that view does not see it); at: z -> (x, y), the
    ring's middle; half and depth: half width and half depth by row, where not from the picture; chart: (texture, x0, y0, w, h)."""
    def __init__(s, rows, at, chart, bone, n=16, sq=2.2, mid=None, half=None, depth=None, yrow=lambda y: (y, y * 1.003, y * 1.009 + 5, y * 1.009 + 5), power=5, back=None, im=None, sees=(1, 1, 1, 1), zf=Z):
        s.at, s.chart, s.bone, s.n, s.sq, s.mid, s.power, s.sees, s.yrow, s.zf = at, chart, bone, n, sq, mid, power, sees, yrow, zf; s.back = CLEAN if back is None else back; s.im = CLEAN if im is None else im
        s.y = np.array([q[0] for q in rows], float); s.e = [np.array([q[k] if q[k] else (np.nan, np.nan) for q in rows], float) for k in (1, 2, 3, 4)]
        for e in s.e:
            for c in (0, 1):
                ok = ~np.isnan(e[:, c])
                if ok.any(): e[:, c] = np.interp(s.y, s.y[ok], e[ok, c])
        f, d = s.e[0], s.e[2]
        s.hx = np.array([half(q) for q in s.y]) if half else (f[:, 1] - f[:, 0]) / 26
        s.hy = np.array([depth(q) for q in s.y]) if depth else (d[:, 1] - d[:, 0]) / 26
    def ring(s, y): return float(np.interp(y, s.y, s.hx)), float(np.interp(y, s.y, s.hy))
    def unit(s, th): k = 2 / s.sq; return np.sign(np.sin(th)) * np.abs(np.sin(th)) ** k, np.sign(np.cos(th)) * np.abs(np.cos(th)) ** k
    def point(s, th, y, out=0):
        hx, hy = s.ring(y); sx, sy = s.unit(float(th)); z = float(s.zf(y)); cx, cy = s.at(z); n = np.array([sx / max(hx, .1), -sy / max(hy, .1)]); n /= np.hypot(*n) + 1e-9
        return [cx + hx * sx + n[0] * out, cy - hy * sy + n[1] * out, z]
    def normal(s, th, y): q = np.array(s.point(th, y, 1)) - np.array(s.point(th, y)); return q / np.linalg.norm(q)
    def uv(s, th, y):
        t, x0, y0, w, h = s.chart; f = (y - s.y[0]) / (s.y[-1] - s.y[0]); H, W = TEX[t].shape[:2]
        return [(x0 + 1.5 + (th / (2 * math.pi) + .5) * (w - 3)) / W, (y0 + 1.5 + f * (h - 3)) / H]
    def corner(s, th, y, out=0): p = s.point(th, y, out); return (p, s.uv(th, y), s.bone(p))
    def build(s, cap=(None, None), skip=(), sole=False):
        T = s.chart[0]; th = [-math.pi + 2 * math.pi * i / s.n for i in range(s.n + 1)]; ys = [y for y in s.y if y not in skip]
        for a, c in zip(ys, ys[1:]):
            for i in range(s.n): quad(T, s.corner(th[i], c), s.corner(th[i + 1], c), s.corner(th[i + 1], a), s.corner(th[i], a))
        for end, y in ((0, ys[0]), (1, ys[-1])):
            if cap[end] is None: continue
            z = float(s.zf(y)); m = [*s.at(z), z + cap[end]]
            for i in range(s.n):
                A, C, M = s.corner(th[i], y), s.corner(th[i + 1], y), (m, s.uv((th[i] + th[i + 1]) / 2, y), s.bone(m)); (flat if sole else dark_ if s.n == 20 and end else tri)(T, *((A, C, M) if end == 0 else (C, A, M)))
    def paint(s):
        t, x0, y0, w, h = s.chart; u, v = np.meshgrid((np.arange(w) - 1.5) / (w - 3), (np.arange(h) - 1.5) / (h - 3)); th = (u - .5) * 2 * math.pi; y = s.y[0] + np.clip(v, 0, 1) * (s.y[-1] - s.y[0])
        sx, sy = s.unit(th); col = np.zeros((h, w, 3)); W = np.zeros((h, w)); yy = s.yrow(y)
        for k, (lat, face) in enumerate(((sx, np.cos(th)), (-sx, -np.cos(th)), (-sy, np.sin(th)), (sy, -np.sin(th)))):
            e = s.e[k]
            if not s.sees[k] or np.isnan(e).any(): continue
            lo, hi = np.interp(y, s.y, e[:, 0]), np.interp(y, s.y, e[:, 1]); m = np.full_like(lo, s.mid) if k == 0 and s.mid else (lo + hi) / 2
            lat = lat * .94; x = np.where(lat * (hi - lo) > 0, m + np.abs(lat) * (hi - m), m - np.abs(lat) * (m - lo)) if (hi >= lo).all() else m + lat * (hi - lo) / 2
            wt = np.clip(face, .02, 1) ** s.power * s.sees[k]; col += sample(s.back if k == 1 else s.im, x, np.broadcast_to(yy[k], x.shape)) * wt[..., None]; W += wt
        TEX[t][y0:y0 + h, x0:x0 + w] = col / W[..., None]


for t in ('torso', 'arms', 'legs', 'helmet', 'gear'): tex('soft_' + t)
ELBOW, WRIST = ((9.9, .05, 48.3), (12.1, -.8, 38.5)) if FEM else ((10.5, -.7, 47.9), (11.6, -2.7, 37.8))  # his left arm's joints at rest


# ---- the trunk with the tunic's skirt
def spine(p):
    z = p[2]
    if z > 56.5 and abs(p[0]) > (4.9 if FEM else 6.2): return B('SX Clavicola' if p[0] > 0 else 'DX Clavicola')
    return B('Bacino' if z < 42.5 else 'Dorso' if z < 46 else 'Dorso1' if z < 50.6 else 'Dorso2' if z < 56.2 else 'Dorso3')
def trunkbone(p): return spine(p) if p[2] >= 37 else B('SX Coscia' if p[0] > 0 else 'DX Coscia') if abs(p[0]) > 2.2 else 'hem1' if p[1] < 0 else 'hem2'
TR = [[186, (210, 299), (955, 1046), (594, 670), None], [193, (186, 326), (928, 1068), (586, 680), None], [203, (164, 347), (902, 1092), (579, 688), None], [217, (152, 359), (893, 1102), (572, 692), None],
      [236, (150, 361), (892, 1103), (567, 695), None], [262, (154, 358), (896, 1099), (564, 695), None], [300, (160, 349), (905, 1088), (565, 692), None], [340, (163, 345), (912, 1080), (566, 688), None],
      [378, (164, 346), (916, 1076), (566, 684), None], [408, (163, 347), (914, 1080), (563, 685), None], [430, (159, 352), (909, 1086), (561, 690), None], [460, (156, 357), (902, 1095), (563, 698), None],
      [490, (160, 354), (905, 1090), (567, 704), None], [520, (157, 354), (903, 1095), (564, 702), None], [550, (152, 360), (899, 1100), (567, 694), None], [574, (152, 361), (899, 1100), (577, 686), None]]
TY_ = [q[0] for q in TR]; TC = [((q[3][0] + q[3][1]) / 2 - 628) / 13 * 1.25 - .75 for q in TR]
HER = [(3.0, -3.7, 1.0), (4.1, -4.2, 1.6), (5.2, -4.7, 2.1), (5.9, -5.3, 2.5), (6.0, -6.0, 2.7), (6.0, -7.0, 2.75), (5.6, -7.2, 2.4), (5.1, -5.9, 1.85), (4.9, -5.3, 1.6), (5.1, -5.3, 1.75), (5.6, -5.5, 2.1), (6.4, -5.9, 2.9), (7.1, -6.1, 3.4), (7.8, -6.1, 3.4), (8.4, -6.0, 3.1), (8.7, -5.6, 2.8)]  # by row: half width, front, back
if FEM: TC = [(f + b_) / 2 for _, f, b_ in HER]
trunk = Loft(TR, lambda z: (CX, float(np.interp(977 - 13 * z, TY_, TC))), ('soft_torso', 0, 0, 512, 416), trunkbone, n=20, sq=2.3, back=BACK, sees=(1, 1, 0, 0), power=3, **(dict(half=lambda y: np.interp(y, TY_, [q[0] for q in HER]), depth=lambda y: np.interp(y, TY_, [(q[2] - q[1]) / 2 for q in HER])) if FEM else {}))
trunk.paint()
# the tops of the shoulders, which no view shows flat: plain green cloth from the sleeve
v, u = np.mgrid[0:416, 0:512]; ty = 186 + v / 416 * 388; m = np.clip((214 - ty) / 8, 0, 1) * np.clip((np.abs(np.sin((u / 512 - .5) * 2 * math.pi)) - .62) / .14, 0, 1); w = lambda q, n: np.abs(q % (2 * n) - n)
TEX['soft_torso'][:416] = TEX['soft_torso'][:416] * (1 - m[..., None]) + sample(CLEAN, 622 + w(u * .5, 20), 226 + w(v * .5, 26)) * .85 * m[..., None]
u2 = np.abs(np.sin((u / 512 - .5) * 2 * math.pi)); m = np.clip((ty - 212) / 10, 0, 1) * np.clip((438 - ty) / 8, 0, 1) * np.clip((u2 - .84) / .08, 0, 1)
TEX['soft_torso'][:416] = TEX['soft_torso'][:416] * (1 - m[..., None]) + sample(CLEAN, 906 + w(u * .5, 39), 588 + w(ty - 262, 72)) * m[..., None]  # under the arms, which hide it in every view
trunk.build(cap=(1.2, 3), skip=(236, 340, 408, 490, 550) if FEM else (236, 300, 378, 430, 490, 550))


# the collar: the back's left half, both ways round
class Collar(Loft):
    def paint(s):
        t, x0, y0, w, h = s.chart; u, v = np.meshgrid(np.arange(w) / w, np.arange(h) / h); a = np.abs(u - .5) * 2; TEX[t][y0:y0 + h, x0:x0 + w] = sample(CLEAN, 1000 - 44 * np.sin((1 - a) * math.pi / 2), 134 + v * 54)
collar = Collar([[y, None, (955, 1001), None, None] for y in (128, 150, 170, 190)], lambda z: (CX, (-1.45 if FEM else -.9) - (z - 60) * .06), ('soft_torso', 0, 420, 512, 90), lambda p: B('Collo') if p[2] > 61.2 else B('Dorso3'), n=12, sq=2, half=lambda y: (3.1 if FEM else 3.5) + max(0, y - 165) * .05, depth=lambda y: (3.1 if FEM else 3.5) + max(0, y - 165) * .04)
collar.paint(); collar.build()

# ---- arms
AL = [[199, (334, 352), (893, 910), (648, 676), None], [205, (330, 364), (885, 912), (638, 684), None], [216, (335, 370), (878, 906), (627, 694), None], [234, (340, 379), (867, 904), (619, 704), None], [258, (348, 386), (861, 902), (617, 706), None], [282, (352, 389), (856, 901), (622, 704), None],
      [294, (353, 391), (854, 902), (628, 703), None], [299, (353, 389), (857, 903), (636, 701), None], [325, (354, 394), (853, 905), (638, 701), None], [352, (356, 399), (846, 905), (641, 700), None], [372, (358, 402), (841, 898), (641, 699), None], [392, (361, 405), (838, 894), (640, 698), None],
      [415, (359, 407), (838, 889), (638, 694), None], [440, (363, 408), (838, 885), (636, 690), None], [470, (367, 405), (838, 881), (630, 676), None], [498, (367, 404), (838, 877), (619, 666), None], [508, (364, 408), (836, 877), (613, 664), None]]
AR = [[199, (158, 178), (1080, 1098), None, (1322, 1350)], [205, (148, 180), (1078, 1106), None, (1312, 1360)], [216, (142, 176), (1086, 1112), None, (1303, 1371)], [234, (136, 158), (1094, 1121), None, (1296, 1381)], [258, (131, 155), (1098, 1129), None, (1295, 1385)], [282, (127, 152), (1099, 1134), None, (1300, 1380)],
      [294, (126, 150), (1097, 1136), None, (1304, 1375)], [299, (127, 149), (1096, 1135), None, (1308, 1373)], [325, (124, 147), (1086, 1138), None, (1310, 1371)], [352, (117, 146), (1087, 1147), None, (1311, 1370)], [372, (111, 147), (1090, 1152), None, (1312, 1373)], [392, (107, 150), (1096, 1154), None, (1312, 1381)],
      [415, (102, 156), (1102, 1159), None, (1315, 1386)], [440, (98, 149), (1109, 1162), None, (1322, 1392)], [470, (92, 138), (1121, 1167), None, (1332, 1402)], [498, (87, 128), (1129, 1170), None, (1345, 1411)], [508, (87, 126), (1131, 1170), None, (1351, 1416)]]
AY = [q[0] for q in AL]; AX = [1.35, 2.0, 2.5, 2.75, 2.8, 2.7, 2.7, 2.25, 2.2, 2.2, 2.2, 2.15, 2.05, 1.95, 1.75, 1.6, 1.75]; AD = [1.5, 2.2, 2.8, 3.15, 3.3, 3.25, 3.15, 2.6, 2.5, 2.4, 2.3, 2.3, 2.2, 2.1, 1.95, 1.8, 1.85]
def arm(side):
    S = 'SX' if side > 0 else 'DX'; (zz, xx_, yy_, k) = ([38.5, 48.3, 59.5, 62], [11.85, 9.6, 6.0, 5.4], [-.75, .0, -1.3, -1.4], .82) if FEM else ([37.8, 47.9, 58.9, 62], [11.3, 10.0, 7.55, 7.0], [-2.5, -.8, -.7, -.8], 1)
    L = Loft(AL if side > 0 else AR, lambda z: (side * float(np.interp(z, zz, xx_)), float(np.interp(z, zz, yy_))), ('soft_arms', 0 if side > 0 else 256, 0, 256, 512),
             lambda p: B(f'{S} Braccio superiore' if p[2] > 47.6 else f'{S} Avambraccio'), n=10, sq=2.1, im=SLEEVE, half=lambda y: np.interp(y, AY, AX) * k, depth=lambda y: np.interp(y, AY, AD) * k, sees=(1, 1, 1, 0) if side > 0 else (1, 1, 0, 1))
    L.paint(); L.build(cap=(.12, -.3), skip=(299, 352, 392, 440, 498)); return L
ARM = {k: arm(k) for k in (1, -1)}
lum = TEX['soft_arms'].mean(-1, keepdims=True); TEX['soft_arms'] *= np.where(lum > 82, (82 + (lum - 82) * .35) / np.maximum(lum, 1), 1)  # the picture's rim light, which would sit there from every side

# ---- legs with the boots
LY = [565, 600, 640, 664, 684, 702, 722, 745, 770, 792, 806, 811, 850, 884, 905, 922, 938, 953, 966, 976]
FL = [(260, 357), (265, 356), (275, 356), (277, 360), (279, 362), (280, 363), (284, 365), (295, 370), (296, 377), (303, 374), (307, 372), (311, 370), (317, 367), (320, 371), (321, 372), (323, 376), (322, 384), (324, 393), (335, 397), (338, 395)]
FR = [(152, 252), (152, 247), (155, 238), (151, 236), (151, 233), (153, 231), (153, 231), (144, 232), (149, 224), (151, 226), (154, 221), (156, 218), (159, 210), (156, 209), (149, 210), (135, 213), (112, 213), (101, 210), (102, 190), (106, 165)]
BL = [(900, 992), (900, 987), (901, 977), (898, 975), (893, 974), (894, 972), (893, 970), (888, 963), (882, 963), (887, 961), (889, 959), (891, 954), (893, 947), (896, 943), (891, 940), (876, 941), (868, 942), (868, 942), (880, 941), (905, 938)]
BR = [(1005, 1099), (1010, 1099), (1018, 1099), (1022, 1098), (1024, 1103), (1026, 1103), (1029, 1104), (1036, 1109), (1036, 1114), (1034, 1109), (1038, 1109), (1044, 1108), (1051, 1107), (1057, 1104), (1059, 1108), (1059, 1124), (1059, 1137), (1058, 1137), (1058, 1125), (1060, 1100)]
SL = [(595, 690), (597, 687), (603, 688), (606, 687), (608, 693), (611, 698), (621, 704), (630, 714), (632, 717), (637, 718), (646, 719), (650, 716), (652, 712), (653, 711), (648, 712), (632, 717), (606, 719), (590, 719), (586, 718), (590, 716)]
SR = [(1318, 1412), (1317, 1408), (1317, 1405), (1317, 1403), (1315, 1404), (1311, 1405), (1304, 1401), (1299, 1392), (1292, 1382), (1290, 1379), (1292, 1373), (1294, 1363), (1296, 1359), (1298, 1362), (1296, 1373), (1294, 1392), (1293, 1416), (1293, 1433), (1294, 1436), (1296, 1433)]
LYS = [565, 602, 642, 668, 690, 704, 724, 746, 772, 794, 809, 814, 854, 886, 906, 924, 944, 958, 972, 986]; RYS = [565, 602, 642, 668, 690, 704, 724, 746, 772, 798, 818, 823, 860, 890, 908, 928, 948, 963, 978, 991]
LX = [3.75, 3.5, 3.2, 3.3, 3.25, 3.1, 3.15, 3.35, 3.4, 3.15, 2.85, 2.3, 2.0, 1.9, 2.0, 2.15, 2.2, 2.3, 2.35, 2.3]; LW = [0, 0, 0, 0, 0, .05, .1, .25, .3, .25, .15, 0, 0, 0, 0, 0, 0, 0, 0, 0]
def leg(side):
    S = 'SX' if side > 0 else 'DX'; near = SL if side > 0 else SR; ys = LYS if side > 0 else RYS; kw, kd = (.87, .89) if FEM else (1, 1); D = [(q[1] - q[0]) / 26 * kd for q in SL]; MY = [((q[0] + q[1]) / 2 - 628) / 13 - .75 for q in SL]; zf = lambda y: float(np.interp(y, [565, 976], [31.7, 0]))
    def at(z):
        y = 565 + (31.7 - z) / 31.7 * 411  # the side view's own line, less the lean of the figure in the picture against the skeleton's straight stand
        yy = float(np.interp(y, LY, MY) - np.interp(z, [0, 7, 16, 21.5, 31.7], [1.8, 1.8, 1.8, 1.0, 0]))
        if FEM: return side * float(np.interp(z, [0, 4.6, 21.7, 39.5], [9.3, 8.95, 6.3, 3.9]) + np.interp(y, LY, LW)), yy + float(np.interp(z, [0, 4.6, 21.7, 39.5], [.75, .75, -.65, -2.0]))  # her skeleton stands at rest with the legs apart
        return side * float(np.interp(z, [0, 4, 21.5, 39.5], [3.35, 3.2, 3.6, 4.0]) + np.interp(y, LY, LW)), yy
    # the inner side: the outer one's picture again
    far = [(q[1], q[0]) for q in near]; rows = [[LY[i], (FL if side > 0 else FR)[i], (BL if side > 0 else BR)[i], near[i] if side > 0 else far[i], far[i] if side > 0 else near[i]] for i in range(len(LY))]
    L = Loft(rows, at, ('soft_legs', 0 if side > 0 else 256, 0, 256, 512), lambda p: B(f'{S} Coscia' if p[2] > 21.4 else f'{S} Polpaccio' if p[2] > 5.6 else f'{S} Piede'), n=12, sq=2.15, half=lambda y: np.interp(y, LY, LX) * kw, depth=lambda y: np.interp(y, LY, D),
             yrow=lambda y: (y + (np.clip((y - 880) / 12, 0, 6) if side > 0 else 0), y, np.interp(y, LY, ys), np.interp(y, LY, ys)), power=4, zf=zf)
    L.paint(); L.build(cap=(None, -.05), skip=(640, 684, 722, 905, 953), sole=True); return L
t0 = len(TRIS); LEG = {k: leg(k) for k in (1, -1)}
if FEM:  # her feet point a little inward at rest
    for _, c in TRIS[t0:]:
        for q in c:
            if q[2] < 7: q[0] += (1 if q[0] > 0 else -1) * (q[1] - 2.5) * .125 * min(1, (7 - q[2]) / 3)

# ---- the helmet
HL = [[25, (238, 276), (978, 1012), (606, 646), (1350, 1389)], [33, (221, 291), (967, 1023), (596, 664), (1332, 1400)], [45, (210, 303), (957, 1033), (582, 680), (1316, 1414)], [59, (202, 308), (948, 1044), (569, 688), (1307, 1425)], [76, (198, 311), (943, 1049), (562, 691), (1303, 1432)], [95, (197, 313), (941, 1050), (559, 691), (1303, 1436)],
      [114, (199, 313), (941, 1051), (558, 687), (1307, 1437)], [131, (203, 305), (943, 1050), (561, 676), (1318, 1436)], [147, (208, 296), (950, 1046), (565, 656), (1339, 1433)], [160, (214, 290), None, (569, 634), (1360, 1429)], [170, (222, 284), None, (575, 618), (1376, 1423)], [178, (234, 272), None, (582, 606), (1389, 1415)]]
HY = [q[0] for q in HL]; HX = [1.45, 2.65, 3.6, 4.15, 4.4, 4.45, 4.4, 4.05, 3.45, 2.85, 2.2, 1.3]; TESTA = B('Testa')
headat = lambda z: (.2, (float(np.interp(977 - 13 * z, HY, [sum(q[3]) / 2 for q in HL])) - 628) / 13 - 1.1)
helm = Loft(HL, headat, ('soft_helmet', 0, 0, 512, 400), lambda p: TESTA, n=16, sq=2.25, mid=247, half=lambda y: np.interp(y, HY, HX), power=6)
helm.paint(); helm.build(cap=(.45, -.2))
# the visor stands out of the shell, rounded; its gloss is a second, see-through skin over it
VY = [56, 62, 78, 106, 122, 128]
def vout(q, y): e = max(abs(q / (56 * D2)), abs((y - 92) / 36)); return -.25 if e > .97 else .5 * (1 - e ** 4) + .12
def visor(t, more=0, n=8, own=False):
    ths = [(-56 + 112 * i / n) * D2 for i in range(n + 1)]
    for a, c in zip(VY, VY[1:]):
        for i in range(n):
            k = []
            for q, y in ((ths[i], c), (ths[i + 1], c), (ths[i + 1], a), (ths[i], a)): p, uv, bn = helm.corner(q, y, vout(q, y) + more); k.append((p, uv if not (more or own) else [(q / (56 * D2) + 1) / 2, (y - 56) / 72], bn))
            quad(t, *k)
tex('soft_visor', 128, 128); q = Image.fromarray(np.clip(TEX['soft_helmet'], 0, 255).astype('uint8')); a_, b_ = helm.uv(-56 * D2, 56), helm.uv(56 * D2, 128)
TEX['soft_visor'] = np.asarray(q.transform((128, 128), Image.EXTENT, (a_[0] * 512, a_[1] * 512, b_[0] * 512, b_[1] * 512), Image.BILINEAR)).astype(float)
visor('soft_visor', 0, own=True)


def strip(L, path, w, up, sink=.15, web=0, own=None):
    """a raised strip along a path [(angle, row)] on a loft, `w` wide and `up` high, wearing the loft's own paint"""
    fine = []
    for a, c in zip(path, path[1:]):  # over the round of the shoulder in shorter steps, or its middle would lie under the cloth
        d = (c[0] - a[0] + math.pi) % (2 * math.pi) - math.pi; n = 4 if max(a[1], c[1]) <= web and abs(d) > .5 else 1; fine += [(a[0] + d * k / n, a[1] + (c[1] - a[1]) * k / n) for k in range(n)]
    path = fine + [path[-1]] if web else path; X = [np.array(L.point(a, y)) for a, y in path]; rows = []
    for i, (a, y) in enumerate(path):
        d = X[min(i + 1, len(X) - 1)] - X[max(i - 1, 0)]; d /= np.linalg.norm(d) + 1e-9
        if y <= web - 14:  # on the flat of the shoulder: set by the surface's true normal
            N = np.cross(np.array(L.point(a + .02, y)) - X[i], np.array(L.point(a, y + .5)) - X[i]); N *= 1 if np.dot(N, L.normal(a, y)) + N[2] > 0 else -1; N = N / np.linalg.norm(N) + [0, 0, .5]; N -= d * np.dot(N, d); N /= np.linalg.norm(N); s = np.cross(d, N)
            rows.append([((X[i] + s * w / 2 * k + N * o).tolist(), None, L.bone(X[i])) for k, o in ((-1, -.5), (-.9, up + .1), (.9, up + .1), (1, -.5))]); continue
        s = np.cross(d, L.normal(a, y)); s /= np.linalg.norm(s) + 1e-9
        e = 1e-3; ta = (np.array(L.point(a + e, y)) - X[i]) / e; da = float(np.dot(s, ta) / max(2.0, np.dot(ta, ta))); dy = float(-s[2] * 13)
        rows.append([L.corner(a + da * w / 2 * k, float(np.clip(y + dy * w / 2 * k, L.y[0], L.y[-1])), o) for k, o in ((-1, -sink), (-.86, up), (.86, up), (1, -sink))])
    for i, (A, C) in enumerate(zip(rows, rows[1:])):
        if max(path[i][1], path[i + 1][1]) <= web:  # over the shoulder no view shows the strap flat: a piece of it cut from the chest
            W = lambda row, j, k: (row[k][0], strap(306.5 + 6.3 * k, 190 + 8 * j), row[k][2]); m = i % 2
            for k in range(3): quad('soft_gear', W(A, m, k), W(A, m, k + 1), W(C, 1 - m, k + 1), W(C, 1 - m, k))
            continue
        if own and abs(path[i][0]) < math.pi / 2 and abs(path[i + 1][0]) < math.pi / 2:
            W = lambda row, y, k: (row[k][0], rstrap(float(np.interp(y, *own)) + 5.5 * (k - 1.5), y), row[k][2])
            for k in range(3): quad('soft_gear', W(A, path[i][1], k), W(A, path[i][1], k + 1), W(C, path[i + 1][1], k + 1), W(C, path[i + 1][1], k))
            continue
        for k in range(3): quad(L.chart[0], A[k], A[k + 1], C[k + 1], C[k])


# the pale frame round the face: over the brow and down both cheeks to the chin
FACE = [(0, 50), (30, 50), (54, 54), (74, 66), (80, 84), (78, 102), (72, 120), (64, 136), (52, 152), (34, 166), (0, 173)]
strip(helm, [(a * D2, y) for a, y in FACE], 1.0, .38); strip(helm, [(-a * D2, y) for a, y in FACE], 1.0, .38)

# ---- the gear's texture: cut-outs of the picture; each gives pixel -> uv
gx, gy, gh = 260, 0, 0
def cut(x0, y0, x1, y1, k, shade=1):
    global gx, gy, gh
    w, h = int((x1 - x0) * k), int((y1 - y0) * k)
    if gx + w > 512: gx, gy, gh = 260, gy + gh + 2, 0
    if gy + h > 512: raise SystemExit('the gear texture is full')
    X, Y = np.meshgrid(x0 + (np.arange(w) + .5) / k, y0 + (np.arange(h) + .5) / k); TEX['soft_gear'][gy:gy + h, gx:gx + w] = sample(CLEAN, X, Y) * shade; X0, Y0 = gx, gy; gx += w + 2; gh = max(gh, h)
    return lambda x, y: [(X0 + min(w - 1, max(1, (x - x0) * k))) / 512, (Y0 + min(h - 1, max(1, (y - y0) * k))) / 512]
handL, handR, disc = cut(602, 504, 664, 584, 1.4), cut(1364, 508, 1428, 590, 1.4), cut(628, 66, 682, 122, 1.2)
screen, badge, lamp = cut(621, 437, 674, 508, 1.6), cut(650, 216, 698, 272, 1.4), cut(951, 42, 976, 78, 1.6)
valve, port, steel, rubber, strap = cut(978, 180, 1024, 206, 1.6), cut(254, 134, 282, 162, 1.6), cut(990, 290, 1014, 320, 1), cut(985, 258, 1015, 276, 1), cut(306, 187, 326, 210, 1.6, .45)
GEAR = 'soft_gear'
# the sole: rubber with a tread of slanted bars, a rim and a heel of its own
yy, xx = np.mgrid[0:240, 0:128].astype(float); tread = (((yy + np.abs(xx - 64) * .45) % 20) < 11) & (np.abs(xx - 64) > 4); heel = (yy > 150) & (yy < 164); rim = ~((xx > 14) & (xx < 114) & (yy > 14) & (yy < 226))
TEX[GEAR][262:502, 0:128] = np.where(heel, 20, np.where(rim, 62, np.where(tread, 70, 30)))[..., None] * np.array([1, .97, .94]) + np.random.default_rng(5).normal(0, 4, (240, 128))[..., None]
def place(x0, y0, x1, y1, k, X0, Y0):
    w, h = int((x1 - x0) * k), int((y1 - y0) * k); X, Y = np.meshgrid(x0 + (np.arange(w) + .5) / k, y0 + (np.arange(h) + .5) / k); TEX[GEAR][Y0:Y0 + h, X0:X0 + w] = sample(CLEAN, X, Y)
    return lambda x, y: [(X0 + min(w - 1, max(1, (x - x0) * k))) / 512, (Y0 + min(h - 1, max(1, (y - y0) * k))) / 512]
rstrap = place(150, 200, 192, 428, 1.05, 132, 262)


def lathe(p0, p1, prof, n, uvf, bone, side=(1, 0, 0)):
    """a turned solid: prof [(along 0..1, radius)] from p0 to p1; uvf(angle, along, radius) -> uv"""
    p0, p1 = np.array(p0, float), np.array(p1, float); d = p1 - p0; w = d / np.linalg.norm(d); u = np.array(side, float); u -= w * np.dot(u, w); u /= np.linalg.norm(u); v = np.cross(w, u)
    C = lambda i, k: ((p0 + d * prof[k][0] + (u * math.cos(2 * math.pi * i / n) + v * math.sin(2 * math.pi * i / n)) * prof[k][1]).tolist(), uvf(2 * math.pi * i / n, *prof[k]), bone)
    for k in range(len(prof) - 1):
        for i in range(n):
            a, b_, c, e = C(i, k), C(i + 1, k), C(i + 1, k + 1), C(i, k + 1)
            if prof[k + 1][1] < 1e-6: tri(GEAR, a, b_, c)
            elif prof[k][1] < 1e-6: tri(GEAR, a, c, e)
            else: quad(GEAR, a, b_, c, e)
def boxat(c, X, Y, W, hx, hy, hz, uvf, bone, t=GEAR):
    """a box about c with the right-handed axes X, Y, W and half sizes hx, hy, hz"""
    c, X, Y, W = (np.array(q, float) for q in (c, X, Y, W)); V = lambda i, j, k: ((c + X * hx * i + Y * hy * j + W * hz * k).tolist(), uvf(i, j, k), bone)
    for q in (((1, -1, -1), (1, 1, -1), (1, 1, 1), (1, -1, 1)), ((-1, 1, -1), (-1, -1, -1), (-1, -1, 1), (-1, 1, 1)), ((1, 1, -1), (-1, 1, -1), (-1, 1, 1), (1, 1, 1)), ((-1, -1, -1), (1, -1, -1), (1, -1, 1), (-1, -1, 1)), ((-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)), ((-1, 1, -1), (1, 1, -1), (1, -1, -1), (-1, -1, -1))): quad(t, *[V(*k) for k in q])
def tube(P, rad, n, uvf, bones, t=GEAR):
    P = [np.array(p, float) for p in P]; u = None; R = []
    for i, p in enumerate(P):
        d = P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)]; d /= np.linalg.norm(d)
        if u is None: u = np.cross(d, [0, 0, 1.0]) if abs(d[2]) < .9 else np.cross(d, [1.0, 0, 0])
        u = u - d * np.dot(u, d); u /= np.linalg.norm(u); v = np.cross(d, u); q = rad(i) if callable(rad) else rad
        R.append([((p + (u * math.cos(2 * math.pi * k / n) + v * math.sin(2 * math.pi * k / n)) * q).tolist(), uvf(i, k / n), bones(i) if callable(bones) else bones) for k in range(n + 1)])
    for A, C in zip(R, R[1:]):
        for k in range(n): quad(t, A[k], A[k + 1], C[k + 1], C[k])
def torus(c, X, Y, R, rr, bone, n=12, m=3):
    c, X, Y = (np.array(q, float) for q in (c, X, Y)); N = np.cross(X, Y)
    C = lambda i, k: ((c + (X * math.cos(2 * math.pi * i / n) + Y * math.sin(2 * math.pi * i / n)) * (R + rr * math.cos(2 * math.pi * k / m)) + N * rr * math.sin(2 * math.pi * k / m)).tolist(), steel(1002 + 10 * math.cos(2 * math.pi * k / m), 305 + 12 * math.sin(2 * math.pi * i / n)), bone)
    for i in range(n):
        for k in range(m): quad(GEAR, C(i, k), C(i + 1, k), C(i + 1, k + 1), C(i, k + 1))
dark = lambda an, al, *_: rubber(1000 + 11 * math.cos(an), 261 + 11 * al)
pale = lambda an, al, *_: steel(1002 + 9 * math.cos(an), 294 + 20 * al)
darkbox = lambda i, j, k: rubber(1000 + 11 * i, 267 + 6 * k + 2 * j)
valvebox = lambda i, j, k: valve(1001 + 20 * i, 193 - 11 * k)
UP = (0, 0, 1)

# ---- the helmet's pieces: side discs, lamps, handle, the mask's filter and outlet
cy = (654 - 628) / 13 - 1.1
for s in (1, -1): lathe([s * 3.9 + .2, cy, Z(95)], [s * 5.4 + .2, cy, Z(95)], [(0, 1.95), (.75, 1.9), (1, 1.6), (1, 0)], 12, (lambda s: lambda an, al, q: disc(655 + 12.4 * q * math.cos(an), 94 - 12.4 * q * math.sin(an) * s))(s), TESTA, side=(0, 1, 0))
for s in (1, -1):
    p = np.array(helm.point(s * 136 * D2, 56)); d = helm.normal(s * 136 * D2, 56) + [0, 0, .3]; d /= np.linalg.norm(d)
    lathe(p - d * .5, p + d * 1.2, [(0, 1.25), (.5, 1.2), (.85, .75), (1, 0)], 8, lambda an, al, q: lamp(963.5 + 8.8 * q * math.sin(an), 60 - 12 * q * math.cos(an)), TESTA, side=UP)
hy = headat(73.2)[1]
tube([(x, hy - .2, z) for x, z in ((-1.75, 72.6), (-1.35, 74.0), (-.6, 74.55), (.9, 74.55), (1.65, 74.0), (2.05, 72.7))], .42, 5, lambda i, k: rubber(988 + 24 * i / 5, 261 + 11 * k), TESTA)
p = np.array(helm.point(34 * D2, 147)); d = helm.normal(34 * D2, 147) - [0, 0, .15]
lathe(p - d * .4, p + d * .75, [(0, 1.05), (.8, 1.0), (1, .8), (1, 0)], 8, lambda an, al, q: port(267 + 12 * q * math.cos(an), 148 - 12 * q * math.sin(an)), TESTA)
boxat(helm.point(0, 160, .1), (1, 0, 0), (0, 1, 0), UP, .75, .75, 1.0, darkbox, TESTA)

# ---- the tank: a steel bottle lying along the back on a pad, two straps round it into the harness, its valves. It is made upright and laid
# along the back by TT; the bone 'tank' (model.mjs) follows the back in every frame, its pad too; the straps end on the body.
def onto(k, x, y):
    lo, hi = (float(np.interp(y, trunk.y, trunk.e[k][:, c])) for c in (0, 1)); s = float(np.clip((x - (lo + hi) / 2) / ((hi - lo) / 2) / .94, -.999, .999)) * (-1 if k else 1); a = math.asin(abs(s) ** (trunk.sq / 2)); return math.copysign(math.pi - a if k else a, s), y
fr = lambda x, y: onto(0, x, y)
bk = lambda x, y: onto(1, x, y)
TX, R0, PAD, LOW = CX, 1.92 if FEM else 2.1, .42, 8; T_ = 'tank'; ZT = lambda y: Z(y + LOW)  # LOW: pixels lower than in the picture, on the flat of the back
CONTACT = [(CX, float(trunk.point(math.pi, y)[1]), Z(y)) for y in (222, 240, 262, 300, 340, 378, 398)]
SLOPE = (CONTACT[1][1] - CONTACT[5][1]) / (CONTACT[1][2] - CONTACT[5][2]); BASE = max(y - SLOPE * z for _, y, z in CONTACT); GAPS = [BASE + SLOPE * z - y for _, y, z in CONTACT]  # the line along the back, over its highest points
TILT = math.atan(SLOPE); Z0 = Z(300); TY = BASE + SLOPE * Z0 + PAD + R0 / math.cos(TILT)
def UT(p): dy, dz = p[1] - TY, p[2] - Z0; return [float(p[0]), float(TY + dy * math.cos(TILT) - dz * math.sin(TILT)), float(Z0 + dz * math.cos(TILT) + dy * math.sin(TILT))]  # TT's way back
def TT(p): dy, dz = p[1] - TY, p[2] - Z0; return [float(p[0]), float(TY + dy * math.cos(TILT) + dz * math.sin(TILT)), float(Z0 + dz * math.cos(TILT) - dy * math.sin(TILT))]
u, v = np.meshgrid((np.arange(256) + .5) / 256, (np.arange(256) + .5) / 256); an = (u - .5) * 2 * math.pi; yt = 206 + v * 188
TEX[GEAR][0:256, 0:256] = sample(CLEAN, 1002.5 + np.sin(np.where(np.abs(an) > math.pi / 2, np.sign(an) * math.pi - an, an)) * np.interp(yt, [206, 216, 226, 380, 390, 394], [6, 11, 26, 26.5, 21, 14]) * .93, yt)
def bottle(prof, n=14):
    C = lambda i, y, q: ([TX - math.sin(2 * math.pi * (i / n - .5)) * q, TY + math.cos(2 * math.pi * (i / n - .5)) * q, ZT(y)], [(1 + i / n * 253) / 512, (1 + (y - 206) / 188 * 253) / 512], T_)
    for (ya, ra), (yb, rb) in zip(prof, prof[1:]):
        for i in range(n): quad(GEAR, C(i, yb, rb), C(i + 1, yb, rb), C(i + 1, ya, ra), C(i, ya, ra))
t0 = len(TRIS)
bottle([(206, .7), (210, 1.3), (216, R0 - .35), (225, R0), (378, R0), (386, R0 - .35), (391, 1.3), (394, .7)])
# the pad: a stiff plate shaped to the back in front and to the bottle behind; it goes with the bottle and is never stretched
ROW = []; DEEP = 2.0; padc = lambda x, v: [(196 + (x - 988) * 1.6) / 512, (400 + (v - 262) * 5.6) / 512]
TEX[GEAR][396:462, 192:240] = sample(CLEAN, *np.meshgrid(910 + np.arange(48) * 1.2, 590 + np.arange(66) * 1.0)) * .8  # the pad's cloth
for i, y in enumerate((212, 236, 268, 306, 346, 384, 404)):
    e = 1.1 if i in (0, 6) else 0; f = [UT(trunk.corner(*bk(1001 + s * (46 - e * 8), y), -.3)[0]) for s in (1, -1)]; f = [[q[0], max(q[1], TY - R0 - DEEP), q[2]] for q in f]; hv = 262 + 5 * (i % 3)
    rear = [([TX + s * (1.75 - e * .3), TY - R0 + .3 - (e and .25), Z(y)], T_) for s in (-1, 1)]
    ROW.append([(f[0], padc(988, hv), T_), (rear[0][0], padc(996, hv), T_), (rear[1][0], padc(1004, hv), T_), (f[1], padc(1012, hv), T_)])
for A_, C_ in zip(ROW, ROW[1:]):
    for k in range(3): quad(GEAR, A_[k + 1], C_[k + 1], C_[k], A_[k])
quad(GEAR, *ROW[0][::-1]); quad(GEAR, *ROW[-1])
# the straps: round the bottle and on both sides into a buckle on the harness
def band(y0, y1):
    yb = (y0 + y1) / 2 + LOW; ends = []; za, zb = ZT(y0), ZT(y1); q = R0 + .16; O_ = np.array([TX, TY])
    for s in (-1, 1):
        a, y = bk(1001 - s * (44 if FEM else 47), yb); p, d = np.array(trunk.point(a, y, .5)), trunk.normal(a, y); X_ = np.cross(d, UP); ends.append(((p[0], p[1] + .1), trunk.bone(p)))
        boxat(p, X_, d, np.cross(X_, d), .55, .32, 1.05, lambda i, j, k: rubber(1000 + 9 * i, 266 + 5 * k + 3 * j), trunk.bone(p))
    path = [ends[0]] + [((TX + math.sin(a * D2) * q, TY + math.cos(a * D2) * q), T_) for a in range(-96, 97, 24)] + [ends[1]]
    def C(i, z, w_, k): c, bn = path[i]; return [*(O_ + (np.array(c) - O_) * w_), z], rubber(988 + 24 * abs(math.sin(i * 1.3)), 260 + 14 * k), bn
    for i in range(len(path) - 1):
        quad(GEAR, C(i + 1, zb, 1, 1), C(i, zb, 1, 1), C(i, za, 1, 0), C(i + 1, za, 1, 0))
        quad(GEAR, C(i + 1, za, 1, 0), C(i, za, 1, 0), C(i, za, .88, .2), C(i + 1, za, .88, .2)); quad(GEAR, C(i, zb, 1, 1), C(i + 1, zb, 1, 1), C(i + 1, zb, .88, .8), C(i, zb, .88, .8))
        if i in (0, len(path) - 2): quad(GEAR, C(i, zb, .88, 1), C(i + 1, zb, .88, 1), C(i + 1, za, .88, 0), C(i, za, .88, 0))
band(254, 277); band(326, 350)
lathe([TX, TY, ZT(208)], [TX, TY, ZT(196)], [(0, .85), (1, .85)], 7, dark, T_)
boxat([TX, TY, ZT(193)], (1, 0, 0), (0, 1, 0), UP, 1.55, 1.1, .95, valvebox, T_)
lathe([TX + 1.4, TY, ZT(193)], [TX + 2.5, TY, ZT(193)], [(0, .5), (1, .5), (1, 0)], 6, dark, T_, side=UP)
lathe([TX, TY, ZT(405)], [TX, TY, ZT(391)], [(0, .6), (1, .75)], 7, pale, T_)
boxat([TX, TY, ZT(410)], (1, 0, 0), (0, 1, 0), UP, 1.0, .95, .75, valvebox, T_)
tube([(TX, TY, ZT(414)), (TX, TY - .05, ZT(425)), (TX - .05, TY - .75, ZT(433)), (TX - .1, TY - R0 + .1, ZT(429)), (TX - .1, TY - R0 - .25, ZT(410)), (TX - .1, TY - R0 - .2, ZT(394))], .46, 6, lambda i, k: rubber(988 + 24 * k, 262 + 8 * (i % 2)), T_)  # round and up into the pad
for _, c in TRIS[t0:]:
    for q in c:
        if q[5] == T_: q[:3] = TT(q[:3])

# ---- the hose: ribbed, from the mask out to his right, over the shoulder, round and down onto the tank's valve; the bones hose1..9 (model.mjs) carry its middle
PT = [(-2.0, -5.6, 63.3), (-3.3, -6.9, 62.1), (-5.4, -8.0, 61.2), (-7.7, -8.2, 61.7), (-8.9, -7.3, 63.5), (-8.6, -5.7, 65.3), (-7.6, -3.4, 65.9), (-7.1, -1.0, 65.0), (-6.8, 1.4, 63.4), (-6.8, 3.6, 62.2)]
HEADTO = lambda p: [(p[0] - .2) * .94, (p[1] + 1.5) * .94 - 1.68, (p[2] - 65.2) * .94 + 65.34]  # her head: a little smaller, on her own neck
if FEM: PT = [HEADTO(p) for p in PT]
PT += [TT((TX + x, TY + y, z - LOW / 13)) for x, y, z in ((-7.2, -1.1, 62.8), (-7.1, .3, 64.0), (-5.7, .75, 65.2), (-3.5, .55, 65.4), (-1.5, .2, 64.3), (-.35, .05, 62.7), (0, 0, 61.0))]
def spline(P, step):
    P = [np.array(p, float) for p in P]; Q = [2 * P[0] - P[1]] + P + [2 * P[-1] - P[-2]]; out = []
    for i in range(1, len(Q) - 2):
        for t in np.arange(0, 1, .02): out.append(.5 * (2 * Q[i] + (Q[i + 1] - Q[i - 1]) * t + (2 * Q[i - 1] - 5 * Q[i] + 4 * Q[i + 1] - Q[i + 2]) * t * t + (3 * Q[i] - Q[i - 1] - 3 * Q[i + 1] + Q[i + 2]) * t ** 3))
    out = np.array(out + [P[-1]]); s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(out, axis=0), axis=1))]); n = 2 * int(round(s[-1] / step / 2)); t = np.linspace(0, s[-1], n + 1); return np.stack([np.interp(t, s, out[:, k]) for k in range(3)], 1), s[-1]
HP, HLEN = spline(PT, .54); tex('soft_hose', 32, 32); yy, xx = np.mgrid[0:32, 0:32]; rib = .5 - .5 * np.cos(yy / 32 * 4 * math.pi); li = .8 + .2 * np.cos((xx / 32 - .2) * 2 * math.pi)
TEX['soft_hose'] = (np.array([98, 97, 100]) + rib[..., None] * np.array([100, 98, 100])) * li[..., None] + np.random.default_rng(3).normal(0, 5, (32, 32))[..., None]
def hosebone(i): k = int(round(np.clip((.88 - i / (len(HP) - 1)) / .74, 0, 1) * 10)); return None if k == 10 else T_ if k == 0 else f'hose{k}'  # None: the head, in its place already
tube(HP, lambda i: .84 if i % 2 else .72, 5, lambda i, k: [k * .98 + .01, (.5 if i % 2 else .0)], hosebone, t='soft_hose')
q = np.array(PT[0]); lathe(q + [.9, .9, .3], q + [-.45, -.45, -.4], [(0, 1.25), (.85, 1.2), (1, .8)], 7, dark, None)
lathe(PT[-1], TT((TX, TY, 62.3 - LOW / 13)), [(0, 1.0), (1, 1.0), (1, .7)], 7, pale, T_)


# ---- harness and belt: raised straps with the picture's own paint
strip(trunk, [bk(1068, 350), bk(1056, 315), bk(1053, 280), bk(1055, 245), bk(1060, 215), bk(1062, 199), (-math.pi / 2, 192.5), fr(190, 200), fr(184, 222), fr(181, 246), fr(178, 272), fr(175, 302), fr(173, 332), fr(173, 358), fr(173, 395), fr(172, 425)], 1.75, .42, web=222, own=([200, 222, 246, 272, 302, 332, 358, 395, 425], [190, 182, 175, 170, 170, 168, 165, 165, 163]))
strip(trunk, [bk(932, 350), bk(942, 315), bk(946, 280), bk(944, 245), bk(938, 215), bk(936, 199), (math.pi / 2, 192.5), fr(318, 200), fr(318, 222), fr(320, 248), fr(324, 280), fr(329, 310), fr(333, 340), fr(337, 372), fr(341, 402), fr(343, 428)], 1.75, .42, web=222)
strip(trunk, [fr(176, 254), fr(210, 255), fr(245, 256), fr(280, 255), fr(316, 254)], 1.5, .34)
strip(trunk, [fr(166, 486), fr(190, 507), fr(218, 530), fr(250, 546), fr(284, 524), fr(308, 494), fr(330, 458)], 1.6, .4)
strip(trunk, [((-180 + 18 * i) * D2, 444) for i in range(21)], 2.4, .5)
for x, y in ((180, 246), (321, 246)):
    a, _ = fr(x, y); d = trunk.normal(a, y); X_ = np.cross(d, UP); X_ /= np.linalg.norm(X_)
    boxat(trunk.point(a, y, .55), X_, d, np.cross(X_, d), 1.25, .3, .75, (lambda x, y, f: lambda i, j, k: trunk.uv(*fr((172 if x < 250 else x) + 15 * i * f, y - 9 * k)))(x, y, np.sign(X_[0])), B('Dorso2'), t='soft_torso')
for (a, y), R in ((fr(182, 440), 1.15), (fr(292, 449), 1.4), (bk(998, 438), 1.45)):
    d = trunk.normal(a, y); X_ = np.cross(UP, d); X_ /= np.linalg.norm(X_); torus(np.array(trunk.point(a, y, .72)) - [0, 0, .25], X_, UP, R * (.9 if FEM else 1), .24, spine([0, 0, Z(y)]))

# ---- the shoulder badges, the wrist screen on the left forearm with its two straps
O = [(652, 226), (662, 220), (682, 220), (693, 228), (688, 246), (672, 268), (657, 247)]
for s in (1, -1):
    L = ARM[s]; bp = lambda x, y, o: (lambda p: (p, badge(x, y), B(('SX' if s > 0 else 'DX') + ' Braccio superiore')))(L.point(s * math.pi / 2 + s * (x - 672) / 39, y - 6, o))
    for i in range(len(O)):
        a, c = O[i], O[(i + 1) % len(O)]; T = [bp(*a, .3), bp(*c, .3), bp(672, 240, .42)]; W = [bp(*a, -.1), bp(*c, -.1), bp(*c, .3), bp(*a, .3)]
        tri(GEAR, *(T if s < 0 else T[::-1])); quad(GEAR, *(W if s < 0 else W[::-1]))
L = ARM[1]; dn = np.array(WRIST) - np.array(ELBOW); dn /= np.linalg.norm(dn); out = np.array([1.0, 0, 0]); out -= dn * np.dot(out, dn); out /= np.linalg.norm(out); aft = np.cross(-dn, out)
CORNER = {(-1, 1): (640, 440), (1, 1): (669, 446), (1, -1): (653, 508), (-1, -1): (623, 500)}  # the screen stands a little turned in the picture; j +1 is aft
c = np.array(L.point(math.pi / 2, 468, .35)); boxat(c, out, aft, -dn, .55, 1.35, 2.45, lambda i, j, k: steel(1002 + 5 * j, 305 + 5 * k), B('SX Avambraccio'))
quad(GEAR, *[((c + out * .57 + aft * 1.35 * j - dn * 2.45 * k).tolist(), screen(*CORNER[(j, k)]), B('SX Avambraccio')) for j, k in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
for y in (452, 484): strip(L, [((-180 + 30 * i) * D2, y) for i in range(13)], .8, .22)


# ---- hands: palm, four bent fingers and a thumb, a glove at rest; palms inward
def hand(side):
    bn = B(('SX' if side > 0 else 'DX') + ' Mano'); w0 = np.array([side * 11.95, -.8, 39.0] if FEM else [side * 11.45, -2.65, 38.3]); d = np.array([side * .2, -.12, -.97] if FEM else [side * .09, -.22, -.97]); K_ = .87 if FEM else 1; d /= np.linalg.norm(d); inw = np.array([-side * 1.0, 0, 0]); inw -= d * np.dot(inw, d); inw /= np.linalg.norm(inw)
    fwd = np.array([0, -1.0, 0]); fwd -= d * np.dot(fwd, d) + inw * np.dot(fwd, inw); fwd /= np.linalg.norm(fwd); flip = np.dot(np.cross(fwd, inw), d) > 0
    huv = lambda a, f: handL(634 - f * 12.5, 508 + a * 11) if side > 0 else handR(1394 + f * 12.5, 514 + a * 11)
    def finger(secs):  # [(along, forward, inward, half its width, half its thickness, its bend)]
        R = [[((w0 + (d * (a - math.sin(ang) * ht * st) + fwd * (f + hf * sf) + inw * (i + math.cos(ang) * ht * st)) * K_).tolist(), huv(a, f + hf * sf * .9), bn) for sf, st in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for a, f, i, hf, ht, ang in secs]
        Q = lambda *c: quad(GEAR, *(c if flip else c[::-1]))
        for A, C in zip(R, R[1:]):
            for k in range(4): Q(A[k], A[(k + 1) % 4], C[(k + 1) % 4], C[k])
        Q(*R[-1]); Q(*R[0][::-1])
    finger([(-.6, 0, 0, 1.55, 1.2, 0), (.5, .05, .05, 1.5, .95, .02), (2.2, .1, .1, 1.85, .85, .08), (3.5, .1, .25, 1.8, .75, .2)])
    for f, l in ((1.45, .95), (.5, 1.05), (-.45, 1.0), (-1.32, .85)): finger([(3.2, f, .2, .46, .55, .2), (3.4 + 1.25 * l, f, .5, .45, .5, .5), (3.5 + 2.2 * l, f, 1.35, .42, .46, 1.05), (3.45 + 2.6 * l, f, 2.25, .36, .38, 1.5)])
    finger([(.6, 1.2, .5, .55, .6, .3), (1.8, 2.1, 1.1, .52, .55, .4), (3.1, 2.3, 1.7, .42, .45, .5), (3.9, 2.2, 2.0, .3, .34, .6)])
hand(1); hand(-1)

visor('soft_gloss', .06); yy, xx = np.mgrid[0:64, 0:64] / 63.0
gl = np.exp(-((xx * .8 + yy * .6 - .62) / .07) ** 2) * 80 + np.exp(-((xx * .8 + yy * .6 - .86) / .03) ** 2) * 45 + np.exp(-((yy - .1) / .16) ** 2) * 34 + 5; TEX['soft_gloss'] = gl[..., None] * np.array([.92, .97, 1.0])

for n, im in TEX.items():
    if FEM: break  # she wears the same textures
    if n not in ('soft_gloss', 'soft_hose'): im = 255 * np.clip(im / 255, 0, 1) ** .86  # the picture is dim, and the game shades it once more
    Image.fromarray(np.clip(im, 0, 255).astype('uint8')).save(os.path.join(SRC, f'tex_{n}.png'))
for _, c in TRIS:
    for q in c:
        if FEM and q[5] == TESTA: q[:3] = HEADTO(q[:3])
        q[5] = q[5] or TESTA
json.dump(dict(tris=TRIS, pivot=[0, -1.12, 63.37] if FEM else [.23, -.6, 63.36], hem=[0, -1.6, 39.5] if FEM else [0, .37, 39.5], tank=dict(at=[TX, TY, Z0], tilt=TILT, touch=[dict(p=p, gap=g, bone=spine(p)) for p, g in zip(CONTACT, GAPS)])), open(os.path.join(SRC, 'mesh_fem.json' if FEM else 'mesh.json'), 'w'))
print(len(TRIS), Counter(t for t, _ in TRIS), 'hose', round(HLEN, 1), len(HP))
