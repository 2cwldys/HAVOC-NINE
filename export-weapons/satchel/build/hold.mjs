// How the charge and the detonator are held before the eye, and the v_ model's animations (models.mjs says which is which).
import { K, A, turnOf, after, carry, pose, rig } from "./lib.mjs";
import { GRIP, DET } from "./shape.mjs";
const { add, mul } = K.solids, env = (n) => (process.env[n] ? JSON.parse(process.env[n]) : {});
// the charge before the eye (its flat back ahead), the detonator before the left shoulder; the detonator's points: x + 100 while they share a picture
export const C = { at: [25.5, -3.4, -10.2], scale: 0.8, yaw: 7, pitch: 9, roll: -3, ...env("SAT_C") };
export const D = { at: [18.5, 8.2, -8.4], scale: 0.86, yaw: 30, pitch: -10, roll: 10, ...env("SAT_D") };
const cq = turnOf(C), dq = turnOf(D), toC = (p) => add(C.at, A.qturn(cq, mul(p, C.scale))), toD = (p) => add(D.at, A.qturn(dq, mul(p, D.scale)));
const ARM = { right: { about: 0 }, left: { about: -4, along: 0.55 }, ...env("SAT_ARM") };
const R = { grip: { at: toC(GRIP.at), axis: A.qturn(cq, GRIP.axis) }, ...ARM.right }, L = { grip: { at: toD(DET.grip.at), axis: A.qturn(dq, DET.grip.axis) }, thumbSide: 0, ...ARM.left };
const TH = { over: 2.6, down: 0.35, bend: [10, 10], press: [20, 5], tip: 1.0, roll: 0, ...env("SAT_THUMB") }; // the thumb over the button, and on it
/** One moment: r, l: carries of the right and the left hand with what they hold; s: the charge's own when let go; o: how far the right hand is open; t: how far the thumb is down;
 * ra: degrees the right forearm is turned round the grip. */
export const at = ({ r = {}, l = {}, s = null, o = 0, t = 0, ra = 0 }) => {
  const rc = carry({ about: [10, -10, -14], ...r }), lc = carry({ about: [10, 8, -14], ...l });
  return pose({ right: { ...R, about: (R.about ?? 0) + ra, then: rc, open: o }, left: { ...L, then: lc, thumbTo: { at: add(lc.p, A.qturn(lc.q, toD(add(DET.button, mul([-0.15, -0.1, 1], TH.over + (TH.down - TH.over) * t))))), bend: TH.bend.map((v, i) => v + (TH.press[i] - v) * t), tip: TH.tip, roll: TH.roll } },
    things: { mp5: after(s ? carry(s) : rc, { q: cq, p: C.at }), car: after(lc, { q: dq, p: D.at }) } });
};
const EASE = { linear: (t) => t, smooth: (t) => t * t * (3 - 2 * t), in: (t) => t * t, out: (t) => 1 - (1 - t) * (1 - t) };
const mix = (a, b, t) => a + (b - a) * t, NONE = { move: [0, 0, 0], pitch: 0, yaw: 0, roll: 0 };
const mixC = (a, b, t) => { const A0 = { ...NONE, ...a }, B0 = { ...NONE, ...b }; return { move: A0.move.map((v, i) => mix(v, B0.move[i], t)), pitch: mix(A0.pitch, B0.pitch, t), yaw: mix(A0.yaw, B0.yaw, t), roll: mix(A0.roll, B0.roll, t) }; };
/** The keys' moments gone between number by number, so that a hand and what it holds never part. `lag`: { l, t }: the left hand, the thumb so many frames late. */
const seq = (frames, keys, lag = {}) => {
  const when = (f, get, join) => { let k = keys.findIndex((x) => x[0] >= f); if (k < 0) k = keys.length - 1; const b = keys[k], a = keys[Math.max(0, k - 1)], t = b[0] === a[0] || f >= b[0] ? 1 : (f - a[0]) / (b[0] - a[0]); return join(get(a[1]), get(b[1]), EASE[b[2] ?? "smooth"](Math.max(0, t))); };
  return Array.from({ length: frames }, (_, f) => {
    const s = keys.some((k) => k[1].s), L = Math.max(0, f - (lag.l ?? 0));
    return A.valuesOf(rig, at({ r: when(f, (m) => m.r, mixC), l: when(L, (m) => m.l, mixC), s: s ? { about: [10, -10, -14], ...when(f, (m) => m.s ?? m.r, mixC) } : null, o: when(f, (m) => m.o ?? 0, mix), ra: when(f, (m) => m.ra ?? 0, mix), t: when(Math.max(0, f - (lag.t ?? 0)), (m) => m.t ?? 0, mix) }));
  });
};
const loop = (n, fn) => Array.from({ length: n }, (_, f) => A.valuesOf(rig, at(fn((f / (n - 1)) * 2 * Math.PI))));
const AWAY = { move: [-8, -8, -30], pitch: 20, yaw: -12 }, LAWAY = { move: [-8, 6, -38], pitch: 24, yaw: 10 };
export const breathe = (a) => ({ r: { move: [0.06 * Math.sin(a), 0.05 * Math.sin(a), 0.2 * Math.sin(a)], pitch: 0.7 * Math.sin(a), roll: 0.5 * Math.sin(a + 0.6) }, l: { move: [0, 0.04 * Math.sin(a + 1), 0.16 * Math.sin(a + 0.9)], pitch: 0.6 * Math.sin(a + 1.2), roll: 0.6 * Math.sin(a) } });
const alone = (m) => ({ ...m, r: AWAY });
const PUSH = { move: [6.5, 4.2, 3.2], pitch: -8, yaw: -2, roll: 3 }, RA = -14;
const placed = (dx, dz = 0) => ({ about: [10, -10, -14], ...PUSH, move: [PUSH.move[0] + dx, PUSH.move[1], PUSH.move[2] + dz] });
const PRESSED = [[5, { l: { move: [-4.2, -2.6, 2.2], pitch: -4, roll: -4 }, t: -0.5 }], [8, { l: { move: [-4.4, -2.7, 2.5], pitch: -5, roll: -4 }, t: -1.3 }], [10, { l: { move: [-4.4, -2.7, 1.7], pitch: -1, roll: -4 }, t: 1 }, "in"], [14, { l: { move: [-4.3, -2.6, 1.9], pitch: -2, roll: -4 }, t: 1 }]];
export const SEQ = [
  { name: "idle", fps: 22, loops: true, frames: loop(67, breathe) },
  { name: "draw", fps: 30, frames: seq(24, [[0, { r: AWAY, l: LAWAY }], [12, { r: { move: [0.6, 0.4, 1.1], pitch: -3, roll: 2 }, l: { move: [-2, 2, -9], pitch: 8 } }, "out"], [17, { r: { move: [0, 0, -0.5], pitch: 1.2 }, l: { move: [0.2, -0.2, 0.7], pitch: -2 } }], [23, breathe(0)]]) },
  { name: "holster", fps: 30, frames: seq(16, [[0, breathe(0)], [3, { r: { move: [0, 0, 0.5], pitch: -1.5 }, l: { move: [0, 0, 0.4] } }], [8, { r: { move: [-2, -2, -9], pitch: 5, yaw: -3 }, l: { move: [-0.5, 0.4, -1.5], pitch: 2 } }, "in"], [15, { r: AWAY, l: LAWAY }, "in"]], { l: 3 }) },
  { name: "place", fps: 30, frames: seq(24, [
    [0, breathe(0)], [4, { r: { move: [-3.4, 1.6, 1.4], pitch: 6, yaw: 2 }, l: { move: [-1, 1.5, -2], pitch: 5 } }],
    [9, { r: PUSH, ra: RA, l: { move: [-3, 3, -8], pitch: 10 } }, "in"], [11, { ra: RA, r: { ...PUSH, move: [7.1, 4.2, 3.1] }, l: { move: [-4, 4, -12], pitch: 14 } }],
    [13, { ra: RA, r: { ...PUSH, move: [6.0, 2.6, 2.8] }, s: placed(0.6), o: 1, l: { move: [-5, 5, -18], pitch: 18 } }],
    [14, { ra: RA, r: { ...PUSH, move: [4.6, 0.6, 1.2] }, s: placed(-90, -60), o: 1, l: { move: [-6, 5, -21], pitch: 20 } }, "linear"],
    [23, { r: { ...AWAY, move: [-6, -6, -34] }, s: placed(-90, -60), o: 0.6, l: LAWAY }]]) },
  { name: "fire", fps: 30, frames: seq(20, [[0, breathe(0)], ...PRESSED.map(([f, m, e]) => [f, { r: { move: [0, -0.4, -0.7], pitch: 1.5 }, ...m }, e]), [17, breathe(0)]], { t: 2 }) },
  { name: "idle_detonator", fps: 22, loops: true, frames: loop(67, (a) => alone(breathe(a))) },
  { name: "draw_detonator", fps: 30, frames: seq(18, [[0, { r: AWAY, l: LAWAY }], [11, alone({ l: { move: [0.2, -0.2, 0.9], pitch: -3 } }), "out"], [17, alone(breathe(0))]]) },
  { name: "fire_detonator", fps: 30, frames: seq(20, [[0, alone(breathe(0))], ...PRESSED.map(([f, m, e]) => [f, alone(m), e]), [17, alone(breathe(0))]], { t: 2 }) },
];
