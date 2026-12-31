"""The skeleton of the minigun mutants: The Specialists' player bones by their joints (its own names in TS), a gun and its barrels beside them. A pose is a turn and a place for
each bone, as the game wants it: every point belongs to one bone. At rest it stands straight, the arms hang. x forward, y left, z up; ground 0."""
import math
import numpy as np
V = lambda *a: np.array(a, float)
J = {'pelvis': (None, (0, 0, 41.2)), 'spine1': ('pelvis', (-.2, 0, 47.0)), 'spine2': ('spine1', (-.2, 0, 51.5)), 'spine3': ('spine2', (0, 0, 56.0)), 'neck': ('spine3', (.8, 0, 63.6)), 'head': ('neck', (3.0, 0, 73.4)), 'jaw': ('head', (2.3, 0, 73.4))}
for s, y in (('L', 1), ('R', -1)): J.update({'clav' + s: ('spine3', (0, 5.0 * y, 62.0)), 'uarm' + s: ('clav' + s, (0, 13.5 * y, 60.0)), 'fore' + s: ('uarm' + s, (0, 13.5 * y, 48.0)), 'hand' + s: ('fore' + s, (0, 13.5 * y, 36.5)), 'thigh' + s: ('pelvis', (0, 5.0 * y, 41.2)), 'shin' + s: ('thigh' + s, (0, 5.0 * y, 22.5)), 'foot' + s: ('shin' + s, (-.6, 5.1 * y, 4.6))})
J['gun'] = (None, (0, 0, 0)); J['rotor'] = ('gun', (0, 0, 0)); BELT, TUBE = 8, 5
J.update({f'belt{i}': (None, (0, -30 - 3.45 * i, 0)) for i in range(BELT)}); J.update({f'tube{i}': (None, (-30, 0, 2.6 * i)) for i in range(TUBE)})
PORT, FEED = V(5.6, -9.4, 50.2), V(-3.0, -7.6, -1.6)      # where the belt leaves the armour, and where the gun takes it
NAMES = list(J); PIV = {b: V(*p) for b, (_, p) in J.items()}; PAR = {b: p for b, (p, _) in J.items()}
HEAD = .87                                      # the heads are sculpted larger
GRIP_R, GRIP_L = V(-15.6, 0, .4), V(3.4, .6, 8.6); BAR = V(0, 0, -3.5)    # the bars of the gun; where a bar lies in the fist, from the wrist
nrm = lambda v: v / max(np.linalg.norm(v), 1e-9)


def E(x=0, y=0, z=0):
    x, y, z = (math.radians(a) for a in (x, y, z)); cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
    return np.array([[cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx], [sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx], [-sy, cy * sx, cy * cx]])


def frame(down, side):
    """the turn that brings a limb's own -z to `down` and its x as near as may be to `side`"""
    z = -nrm(down); x = nrm(side - z * (side @ z)); return np.stack([x, np.cross(z, x), z], 1)


class Pose:
    """turns are given in the world; a bone without one goes with its parent"""
    def __init__(s): s.R, s.P = {}, {}

    def turn(s, b): return s.R[b] if b in s.R else (s.turn(PAR[b]) if PAR[b] else np.eye(3))

    def place(s, b): return s.P[b] if b in s.P else (s.place(PAR[b]) + s.turn(PAR[b]) @ (PIV[b] - PIV[PAR[b]]) if PAR[b] else PIV[b])

    def limb(s, a, b, end, T, pole, side):
        """bones a and b so that the joint end comes to T, the middle joint towards pole"""
        A = s.place(a); la, lb = np.linalg.norm(PIV[b] - PIV[a]), np.linalg.norm(PIV[end] - PIV[b]); D = T - A; d = np.linalg.norm(D); far = d - (la + lb) * .998; d = min(d, (la + lb) * .998); u = nrm(D); c = (la * la + d * d - lb * lb) / (2 * la * d); h = la * math.sqrt(max(0, 1 - c * c)); p = nrm(pole - u * (pole @ u)); M = A + u * la * c + p * h; E_ = A + u * d
        if side is None: y = nrm(np.cross(-u, p)); turn = lambda d: np.stack([np.cross(y, -nrm(d)), y, -nrm(d)], 1); s.R[a] = turn(M - A); s.R[b] = turn(E_ - M); return max(far, 0)      # a knee: a hinge across the leg's own plane, whichever way the leg points
        s.R[a] = frame(M - A, side); s.R[b] = frame(E_ - M, side); return max(far, 0)

    def grip(s, w, gun, bar, down, thumb, pole):
        """hand w closes round a bar of the gun: down, the way the forearm points, thumb, where the thumb's side of the bar goes, both in the gun's space"""
        G, O = s.R['gun'], s.P['gun']; H = frame(G @ nrm(down), G @ nrm(thumb)); T = O + G @ bar - H @ BAR; far = s.limb('uarm' + w, 'fore' + w, 'hand' + w, T, pole, H[:, 0]); s.R['hand' + w] = H; return far

    def foot(s, w, x, y, yaw=0, pitch=0, lift=0, out=.35):
        """the sole flat at x, y; the knee goes forwards and a little out"""
        F = E(0, pitch, yaw); T = V(x, y, 0) + V(0, 0, 4.6 + lift); s.R['foot' + w] = F; k = F @ V(1, out * (1 if w == 'L' else -1), .1); A = s.place('thigh' + w); fwd = k
        far = s.limb('thigh' + w, 'shin' + w, 'foot' + w, T, k, None); return far


    def shaft(s, w, bar, thumb, pole):
        """hand w on a shaft along the gun's x at bar; thumb: +1 towards its head"""
        G, O = s.R['gun'], s.P['gun']; x = G[:, 0]; d = O + x * bar - s.place('uarm' + w); d = nrm(d - x * (d @ x)); H = frame(d, x * thumb); T = O + x * bar - H @ BAR; far = s.limb('uarm' + w, 'fore' + w, 'hand' + w, T, pole, H[:, 0]); s.R['hand' + w] = H; return far

    def arm(s, w, wrist, pole, down, thumb):
        """a free hand: where its wrist is, the way the fist points, the way its thumb (and a blade in it) points"""
        T = V(*wrist); H = frame(nrm(V(*down)), nrm(V(*thumb))); far = s.limb('uarm' + w, 'fore' + w, 'hand' + w, T, pole, H[:, 0]); s.R['hand' + w] = H; return far

    def chain(s, name, n, seg, A, da, sa, C, dc, sc, stretch=False):
        """links from A (leaving along da) to C (arriving along dc), hanging as long as they are; sa, sc: the way a link's x points at either end"""
        L = n * seg; D = np.linalg.norm(C - A); k = max(D, L) * .33; t = np.linspace(0, 1, 61)[:, None]
        def curve(h): B_, C_ = A + da * k + V(0, 0, -h), C - dc * k + V(0, 0, -h); return (1 - t) ** 3 * A + 3 * t * (1 - t) ** 2 * B_ + 3 * t * t * (1 - t) * C_ + t ** 3 * C
        lo, hi = 0., 60.; size = lambda c: np.linalg.norm(np.diff(c, axis=0), axis=1).sum()
        if stretch: lo = 0.
        else:
            for _ in range(22): m = (lo + hi) / 2; lo, hi = (m, hi) if size(curve(m)) < L else (lo, m)
        c = curve(lo); l = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(c, axis=0), axis=1))]); at = lambda x: V(*[np.interp(x, l, c[:, i]) for i in range(3)]); T = l[-1]
        for i in range(n):
            a, b = at(T * i / n), at(T * (i + 1) / n); f = (i + .5) / n; d = nrm(b - a); x = sa * (1 - f) + sc * f; x = nrm(x - d * (x @ d)); s.P[f'{name}{i}'] = a if not (name == 'belt' and getattr(s, 'fallen', 0)) else V(a[0], a[1], max(a[2], 1.2)); s.R[f'{name}{i}'] = np.stack([x, -d, np.cross(x, -d)], 1) if name == 'belt' else np.stack([x, np.cross(d, x), d], 1)
        s.long = getattr(s, 'long', {}); s.long[name] = (round(D, 1), L)

    def loose(s, belt=True, fell=0.):
        """fell: the gun lies on the ground, the belt torn off beside it"""
        S = s.turn('spine2'); at = lambda b, p: s.place(b) + s.turn(b) @ (p - PIV[b]); G = s.turn('gun')
        P0, d0 = at('spine2', PORT), S @ nrm(V(.75, -.35, -.55))
        if fell > 0: P0 = P0 * (1 - fell) + (s.P['gun'] + V(-19, -8, 0)) * fell; P0[2] = max(P0[2], 1.5); d0 = nrm(d0 * (1 - fell) + V(.8, -.3, 0) * fell)
        if belt: s.chain('belt', BELT, 3.45, P0, d0, S @ V(.45, .1, .9), s.P['gun'] + G @ FEED, G @ nrm(V(0, .92, .4)), G[:, 0])
        S3, H = s.turn('spine3'), s.turn('head'); s.chain('tube', TUBE, 2.6, at('spine3', V(1.6, -10.6, 60.6)), S3 @ nrm(V(.1, -.25, 1)), S3[:, 0], s.place('head') + H @ (V(-1.4, -5.4, -.6) * HEAD), H @ nrm(V(-.25, .85, .45)), H[:, 0], True); return s


def stance(lean=17, yaw=-14, down=5.5, gun=(17.5, -7.0, 41.5), aim=(0, 0, 0), open_=16):
    """it stands over its gun and glares: the feet wide apart, the left one before, the trunk bent over the gun, the chin down, the jaw open"""
    p = Pose(); p.P['pelvis'] = V(-3.0, 0, 41.2 - down); p.R['pelvis'] = E(0, 6, yaw - 8); p.R['spine1'] = E(0, lean * .5, yaw - 4); p.R['spine2'] = E(0, lean * .8, yaw); p.R['spine3'] = E(2, lean * 1.1, yaw + 2)
    p.R['neck'] = E(0, lean - 1, -2); p.R['head'] = E(-6, 11, 3); p.R['jaw'] = p.R['head'] @ E(0, open_, 0)
    S = p.R['spine3']; p.R['clavL'] = S @ E(-6, 0, -12); p.R['clavR'] = S @ E(8, 0, 8); p.P['gun'] = V(*gun); p.R['gun'] = E(*aim)
    far = [p.grip('R', 0, GRIP_R, V(1, .1, -.12), V(.1, 0, 1), V(-.5, -1, -.15)), p.grip('L', 0, GRIP_L, V(.62, -.25, -.75), V(-.25, -1, 0), V(-.1, 1, -.55)), p.foot('L', 9.5, 8.5, 8), p.foot('R', -11.5, -10.0, -34)]
    p.far = far; return p.loose()


def stance_h(yaw=-6, down=4.5):
    """with the hammer: held across the body, its head over the right shoulder"""
    p = Pose(); p.P['pelvis'] = V(-3.0, 0, 41.2 - down); p.R['pelvis'] = E(0, 6, yaw - 10); p.R['spine1'] = E(0, 10, yaw - 6); p.R['spine2'] = E(0, 15, yaw - 3); p.R['spine3'] = E(4, 20, yaw); p.R['neck'] = E(0, 16, 2); p.R['head'] = E(-7, 11, 6); p.R['jaw'] = p.R['head'] @ E(0, 16, 0)
    S = p.R['spine3']; p.R['clavL'] = S @ E(-6, 0, -12); p.R['clavR'] = S @ E(8, 0, 8); lay(p, (17.0, 10, 39.0), (-.12, -.95, .22), (1, 0, -.1))
    p.far = [p.shaft('R', 17, 1, V(-.4, -1, -.3)), p.shaft('L', -2, 1, V(-.1, 1, -.5)), p.foot('L', 9.5, 8.5, 8), p.foot('R', -11.5, -10.0, -34)]; return p.loose(False)


def stance_m(yaw=-10, down=6.5):
    """with machetes or nothing: crouched to spring, the right arm drawn back, the left reaching for you"""
    p = Pose(); p.P['pelvis'] = V(-2.0, 0, 41.2 - down); p.R['pelvis'] = E(0, 10, yaw + 6); p.R['spine1'] = E(0, 18, yaw); p.R['spine2'] = E(0, 25, yaw - 8); p.R['spine3'] = E(-3, 30, yaw - 14); p.R['neck'] = E(0, 25, -12); p.R['head'] = E(8, 8, 0); p.R['jaw'] = p.R['head'] @ E(0, 24, 0)
    S = p.R['spine3']; p.R['clavL'] = S @ E(0, 0, -16); p.R['clavR'] = S @ E(6, 0, 14); p.far = [p.arm('L', (28, 11, 44), V(0, 1, -.7), (.88, .1, .45), (.25, -.25, 1)), p.arm('R', (2.5, -29, 57), V(-.6, -.6, -.5), (.35, -.3, .9), (-.1, .15, 1)), p.foot('L', 13, 7.5, 6), p.foot('R', -15, -9.0, -24)]; return p.loose(False)


def lay(p, at, along, face):
    """the hammer: its shaft's end, the way to its head, the way its striking face (-z) looks"""
    x = nrm(V(*along)); z = -nrm(V(*face) - x * (V(*face) @ x)); p.P['gun'] = V(*at); p.R['gun'] = np.stack([x, np.cross(z, x), z], 1)


def move(pose, B, X, scale=1.0):
    """points X of the bones B (their numbers) at rest -> posed"""
    out = np.empty_like(X)
    for i in set(B.tolist()): m = B == i; b = NAMES[i]; out[m] = ((X[m] - PIV[b]) @ pose.turn(b).T + pose.place(b)) * scale
    return out
if __name__ == '__main__': h = stance_h(); print('hammer: too short by', [round(f, 2) for f in h.far], h.long); p = stance(); print(p.long); print('too short by', [round(f, 2) for f in p.far]); [print(b, p.place(b).round(1)) for b in NAMES]
