// How the launcher is held before the eye, and the v_ model's animations, in the order and with the frames of v_mechrocket.mdl's.
import { K, A, turnOf, after, carry, pose, rig } from "../../satchel/build/lib.mjs";
import { GRIP, SLIDE, HINGE } from "./shape.mjs";
const { add, mul } = K.solids, env = (n) => (process.env[n] ? JSON.parse(process.env[n]) : {});
export const T = { at: [11.5, -6.9, -5.4], scale: 0.84, yaw: 3.5, pitch: 2.5, roll: 4, ...env("LR_T") };
const tq = turnOf(T), toT = (p) => add(T.at, A.qturn(tq, mul(p, T.scale)));
const ARM = { right: { about: 0, trigger: true }, left: { about: 0 }, ...env("LR_ARM") };
const gripOf = (g) => ({ at: toT(g.at), axis: A.qturn(tq, g.axis) }), R = { grip: gripOf(GRIP.right), ...ARM.right }, L = { grip: gripOf(GRIP.left), ...ARM.left }, X = A.qturn(tq, [1, 0, 0]);
/** One moment: g: the carry of the whole; tube: the tube's own (when let go); l, r: the hands' own after g; slide: how far the front tube is pushed in (0..1);
 *  sight: how far the front sight is folded (0..1); lo, ro: hands open; tr: the finger off the trigger is not shown. */
export const at = ({ g = {}, tube = null, l = {}, r = {}, slide = 0, sight = 0, lo = 0, ro = 0 }) => {
  const about = [8, -8, -8], G = carry({ about, ...g }), B = tube ? carry({ about, ...tube }) : G, S = mul(X, -SLIDE * T.scale * slide);
  const lh = after(after(G, carry({ about: [16, -5, -10], ...l })), { q: [1, 0, 0, 0], p: S }), rh = after(G, carry({ about: [10, -7, -10], ...r }));
  const hinge = { q: A.qmul(tq, A.qabout([0, 1, 0], -sight * Math.PI / 2)), p: toT(HINGE) };
  return pose({ left: { ...L, then: lh, open: lo }, right: { ...R, then: rh, open: ro }, things: { mp5: after(B, { q: tq, p: T.at }), car: after(B, { q: tq, p: add(T.at, S) }), grill: after(B, hinge) } });
};
const EASE = { linear: (t) => t, smooth: (t) => t * t * (3 - 2 * t), in: (t) => t * t, out: (t) => 1 - (1 - t) * (1 - t) };
const mix = (a, b, t) => a + (b - a) * t, NONE = { move: [0, 0, 0], pitch: 0, yaw: 0, roll: 0 };
const mixC = (a, b, t) => { const P = { ...NONE, ...a }, Q = { ...NONE, ...b }; return { move: P.move.map((v, i) => mix(v, Q.move[i], t)), pitch: mix(P.pitch, Q.pitch, t), yaw: mix(P.yaw, Q.yaw, t), roll: mix(P.roll, Q.roll, t) }; };
/** Keys gone between number by number, so that the hands and the tube never part. `lag`: the left hand's own movement so many frames late. */
const seq = (frames, keys, lag = 0) => Array.from({ length: frames }, (_, f) => {
  const when = (get, join, F = f) => { let k = keys.findIndex((x) => x[0] >= F); if (k < 0) k = keys.length - 1; const b = keys[k], a = keys[Math.max(0, k - 1)], t = b[0] === a[0] || F >= b[0] ? 1 : (F - a[0]) / (b[0] - a[0]); return join(get(a[1]), get(b[1]), EASE[b[2] ?? "smooth"](Math.max(0, t))); };
  const own = keys.some((k) => k[1].tube), n = (k, F) => when((m) => m[k] ?? 0, mix, F);
  return A.valuesOf(rig, at({ g: when((m) => m.g, mixC), tube: own ? when((m) => m.tube ?? m.g, mixC) : null, l: when((m) => m.l, mixC, Math.max(0, f - lag)), r: when((m) => m.r, mixC), slide: n("slide"), sight: n("sight"), lo: n("lo"), ro: n("ro") }));
});
const DOWN = { move: [-5, -7, -26], pitch: 34, yaw: -14, roll: 10 }, C = { slide: 1, sight: 1 };
const breathe = (a) => ({ g: { move: [0.05 * Math.sin(a), 0.07 * Math.sin(a), 0.12 * Math.sin(2 * a)], pitch: 0.35 * Math.sin(2 * a), yaw: 0.3 * Math.sin(a), roll: 0.7 * Math.sin(a) } });
const shoot = (k) => seq(31, [[0, {}], [2, { g: { move: [-4.2, 0.2 * k, 1.1], pitch: 7, yaw: -1.6 * k, roll: 3 * k } }, "out"], [5, { g: { move: [-2.6, 0.1, 1.7], pitch: 9.5, yaw: -2.2 * k, roll: 4 * k } }], [13, { g: { move: [0.7, 0, -0.7], pitch: -2.4, yaw: 0.6, roll: -1.5 * k } }], [20, { g: { move: [-0.1, 0, 0.2], pitch: 0.6 } }], [30, {}]]);
const THROWN = { move: [6, 26, -22], pitch: 34, yaw: 40, roll: -70 }, GONE = { move: [-10, 40, -70], pitch: 60, yaw: 60, roll: -120 };
export const SEQ = [
  { name: "idle", fps: 30, loops: true, frames: Array.from({ length: 31 }, (_, f) => A.valuesOf(rig, at(breathe((f / 30) * 2 * Math.PI)))) },
  { name: "draw", fps: 33, frames: seq(31, [[0, { g: DOWN, sight: 1 }], [13, { g: { move: [0.4, 0.4, 1.0], pitch: -3, roll: -3 }, sight: 1 }, "out"], [18, { g: { move: [0, 0, -0.5], pitch: 1 }, sight: 1 }], [24, { g: { move: [0, 0, 0.15] }, sight: 0 }], [30, {}]]) },
  { name: "shoot", fps: 33, frames: shoot(1) },
  { name: "shoot2", fps: 33, frames: shoot(-1) },
  { name: "reload", fps: 30, frames: seq(91, [
    [0, {}], [6, { g: { move: [-0.6, -0.4, 0.8], pitch: 3, roll: -4 } }], // the empty tube is swung to the left and let go
    [13, { g: { move: [1.5, 6, -1.0], pitch: 7, yaw: 16, roll: -18 } }, "in"],
    [15, { g: { move: [2.5, 8.5, -3.2], pitch: 10, yaw: 20, roll: -24 }, tube: { move: [2.8, 9.6, -3.4], pitch: 11, yaw: 22, roll: -27 }, lo: 0.7, ro: 0.7 }, "linear"],
    [22, { g: { move: [0, 4, -12], pitch: 14, yaw: 6, roll: -8 }, tube: THROWN, lo: 0.8, ro: 0.6 }],
    [29, { g: { move: [-4, -4, -28], pitch: 30, yaw: -8, roll: 4 }, tube: GONE, lo: 0.3, ro: 0.2 }, "in"],
    [31, { g: DOWN, tube: GONE, ...C }, "linear"], [32, { g: DOWN, tube: DOWN, ...C }, "linear"], // a full one comes up, still pushed together
    [50, { g: { move: [-1.4, 1.4, 0.7], pitch: 6, yaw: 4, roll: -9 }, ...C }, "out"], [56, { g: { move: [-1.6, 1.3, 0.2], pitch: 5, yaw: 4, roll: -8 }, ...C }],
    [59, { g: { move: [-1.9, 1.3, 0.3], pitch: 5, yaw: 4, roll: -8 }, slide: 1.03, sight: 1 }], [67, { g: { move: [-0.9, 1.0, 0.1], pitch: 4, yaw: 3, roll: -6 }, slide: 0, sight: 1 }, "in"], // pulled open
    [70, { g: { move: [-0.1, 0.8, -0.2], pitch: 2.6, yaw: 2, roll: -5 }, sight: 1 }, "out"], [76, { g: { move: [-0.5, 0.5, 0.1], pitch: 2, yaw: 1, roll: -3 }, sight: 0 }, "in"], [82, { g: { move: [0.2, 0, -0.3], pitch: -1, roll: 1 } }], [90, {}]]) },
  { name: "stock", fps: 30, frames: seq(31, [[0, {}], [6, { g: { move: [-3.5, 1.5, 1.0], pitch: 10, yaw: -10, roll: 8 } }], [11, { g: { move: [7.5, 6.0, 1.6], pitch: 14, yaw: 26, roll: -14 } }, "in"], [14, { g: { move: [6.8, 6.2, 1.2], pitch: 13, yaw: 28, roll: -14 } }], [24, { g: { move: [-0.4, -0.3, -0.5], pitch: -1.5, yaw: -2, roll: 1 } }], [30, {}]]) },
];
