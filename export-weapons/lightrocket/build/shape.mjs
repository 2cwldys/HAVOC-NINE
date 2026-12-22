// The light rocket launcher's shape, our own design: one disposable tube of two that slide into one another, a flared nozzle behind, folding
// sights, the firing box on top, a pistol grip under it and a second grip on the front tube, which the left hand pulls it open with.
// Units: the game's (a player is 72 tall). Origin: the tube's axis over the pistol grip; +x the muzzle, +y the left, +z up.
//   launcher({ low })   [{ name, mat, tris, up, on }]   `on`: "body" the rear tube, "front" the front tube, "sight" the front sight
import { K } from "../../satchel/build/lib.mjs";
const S = K.solids, { add, sub, mul, unit } = S;
const up = [0, 0, 1], fwd = [1, 0, 0], back = [-1, 0, 0];
export const GRIP = { right: { at: [0, 0, -4.3], axis: unit([0.24, 0, 1]) }, left: { at: [11.2, 0, -3.9], axis: unit([-0.08, 0, 1]) } };
export const MUZZLE = [19.2, 0, 0], NOZZLE = [-20.6, 0, 0], LAMP = [-2.2, 0.55, 2.95], SLIDE = 7.6, HINGE = [2.0, 0.5, 2.1], R0 = 1.95, R1 = 1.6;
const SHARED = new Set(["boltd", "clip"]);
/** `neck`: how much lower the grips hang: in a player's hands the tube must clear his shoulder. */
export function launcher({ low = false, neck = 0 } = {}) {
  const out = [], n = (a, b) => (low ? b : a), bv = (v) => (low ? 0 : v);
  const put = (name, mat, solids, o = {}) => out.push({ name, mat, share: SHARED.has(name) ? name : undefined, tris: [solids].flat().flatMap((s) => (Array.isArray(s) ? [s.map((c) => c.p ?? c)] : S.trisOf(s).map((t) => t.map((c) => c.p ?? c)))), up, on: "body", ...o });
  const ax = (x, y = 0, z = 0) => S.place([x, y, z], fwd, up), N = n(16, 10);
  // ---- the rear tube, its two pressed rings, the nozzle, the rubber bumper before it
  put("tube", "olive", S.cyl(ax(-17.4), R0, 0, 20.2, { n: N }));
  put("ring", "steel", S.cyl(ax(1.6), R0 + 0.24, 0, 1.5, { n: N, bevel: bv(0.14) }));
  put("sideband", "side", S.cyl(ax(-14.2), R0 + 0.06, 0, 1.9, { n: N }));
  put("bumper", "rubber", S.cyl(ax(-17.9), R0 + 0.45, 0, 1.7, { n: N, bevel: bv(0.3) }));
  put("nozzle", "dark", S.lathe(S.place([-17.8, 0, 0], back, up), [[1.5, 0], [1.42, 0.7], [1.75, 1.6], [2.35, 2.6], [2.42, 2.85], [2.2, 2.85], [1.2, 0.9]], { n: N }));
  // ---- the front tube, its band, the muzzle ring and the rocket's nose in it
  const F = { on: "front" };
  put("inner", "metal", S.cyl(ax(-4.6), R1, 0, 22.4, { n: N }), F);
  put("collar", "olive", S.cyl(ax(9.4), R1 + 0.3, 0, 3.6, { n: N, bevel: bv(0.16) }), F);
  put("fband", "side", S.cyl(ax(15.0), R1 + 0.06, 0, 0.9, { n: N }), F);
  put("muzzle", "rubber", S.lathe(ax(17.0), [[R1, 0], [R1 + 0.4, 0.25], [R1 + 0.45, 1.9], [R1 + 0.2, 2.15], [1.25, 2.15], [1.2, 0.6]], { n: N }), F);
  put("nose", "warhead", S.lathe(ax(16.6), [[1.2, 0], [1.16, 0.5], [0.75, 1.5], [0.3, 2.05], [0.05, 2.1]], { n: n(12, 8) }), F);
  // ---- the pistol grip, its trigger and guard; the shoulder rest
  const g = GRIP.right, grip = (q0, len, r, o = {}, k = "grip") => {
    const q = { ...q0, at: add(q0.at, [0, 0, -neck]) };
    const a = add(q.at, mul(q.axis, -len / 2)), b = add(q.at, mul(q.axis, len / 2));
    put(k, "rubber", S.loft(S.place(a, q.axis, fwd), [{ z: 0, poly: S.rect(r * 2, r * 1.75, 0.45) }, { z: len * 0.5, poly: S.rect(r * 2.1, r * 1.8, 0.5) }, { z: len, poly: S.rect(r * 2.2, r * 1.7, 0.4) }]), o);
    put(k + "foot", "dark", S.box(S.place(add(a, mul(q.axis, -0.12)), q.axis, fwd), r * 2.25, r * 2, 0.5, { bevel: bv(0.12), cut: 0.4 }), o); return [a, b];
  };
  put("saddle", "dark", S.box(S.place([0.5, 0, -2.05 - neck / 2], up, fwd), neck ? 3.6 : 6.4, neck ? 1.3 : 1.9, 1.0 + neck, { bevel: bv(0.2), cut: bv(0.35), bevelFoot: bv(0.25) }));
  grip(g, 4.6, 0.84);
  put("trigger", "steel", S.beam([1.7, 0, -2.3 - neck], [1.5, 0, -3.9 - neck], 0.42, 0.3, fwd, {}));
  if (!low) for (const [a, b] of [[[1.2, 0, -5.0], [3.1, 0, -4.7]], [[3.1, 0, -4.7], [3.4, 0, -2.3]]]) put("guard", "dark", S.beam(a, b, 0.65, 0.22, [0, 1, 0], {}));
  put("rest", "rubber", S.loft(S.place([-9.3, 0, -1.75], [0, 0, -1], fwd), [{ z: 0, poly: S.rect(5.6, 2.2, 0.4) }, { z: 0.9, poly: S.rect(5.2, 2.9, 0.5) }, { z: 1.5, poly: S.rect(4.4, 2.7, 0.5) }]));
  // ---- the second grip, on the front tube
  put("clamp", "dark", S.box(S.place([11.2, 0, -1.75 - neck / 2], up, fwd), neck ? 1.8 : 2.9, neck ? 1.2 : 1.7, 1.0 + neck, { bevel: bv(0.2), cut: 0.3 }), F);
  grip(GRIP.left, 3.9, 0.8, F, "fgrip");
  // ---- the firing box on top: a hump with the press bar, a safety lever with its yellow pin, the ready lamp
  put("box", "dark", S.loft(S.place([-1.0, 0, 1.55], up, fwd), [{ z: 0, poly: S.rect(7.0, 2.0, 0.4) }, { z: 0.75, poly: S.rect(6.6, 1.8, 0.4) }, { z: 1.15, poly: S.rect(5.6, 1.4, 0.35) }]));
  put("press", "red", S.box(S.place([0.4, 0, 2.7], up, fwd), 2.0, 0.95, 0.32, { foot: true, bevel: bv(0.1) }));
  put("lampseat", "black", S.box(S.place([LAMP[0], 0, 2.7], up, fwd), 1.0, 1.0, 0.16, { foot: true }));
  put("lamp", "lamp", S.box(S.place([LAMP[0], 0, 2.8], up, fwd), 0.55, 0.55, 0.3, { foot: true, bevel: bv(0.1) }));
  if (!low) {
    put("pin", "yellow", S.tube([-3.6, 0.6, 2.35], [-3.6, 1.75, 2.35], 0.2, { n: 6 }));
    put("pinring", "yellow", S.sweepTris([[-0.1, -0.1], [0.1, -0.1], [0.1, 0.1], [-0.1, 0.1]], Array.from({ length: 10 }, (_, i) => { const a = (i / 10) * 2 * Math.PI; return [-3.6 + Math.cos(a) * 0.62, 1.78, 1.7 + Math.sin(a) * 0.62]; }), { up: [0, 1, 0], closed: true }));
    for (const x of [-3.9, 1.9]) for (const s of [1, -1]) put("boltd", "steel", S.cyl(S.place([x, s * 0.72, 2.28], up, fwd), 0.24, 0, 0.14, { n: 6 }));
  }
  // ---- the sights: a peep behind, a frame with a post before, both offset to the eye's side; the front one folds
  const seat = (x, o = {}) => put("sightseat", "dark", S.box(S.place([x, 0.5, 1.95], up, fwd), 1.5, 1.5, 0.5, { bevel: bv(0.12) }), o);
  seat(-5.6); seat(2.2);
  put("peep", "dark", S.plate(S.place([-5.7, 0.5, 2.85], back, up), S.rect(1.5, 1.2, 0.3), 0.24, { bevel: bv(0.06) }));
  put("peephole", "black", S.plate(S.place([-5.95, 0.5, 3.1], back, up), S.rect(0.45, 0.45, 0.12), 0.03, {}));
  const Q = { on: "sight" };
  for (const s of [1, -1]) put("post", "dark", S.beam([2.1, 0.5 + s * 0.95, 2.1], [2.1, 0.5 + s * 0.95, 4.9], 0.28, 0.3, fwd, {}), Q);
  put("top", "dark", S.beam([2.1, -0.6, 4.95], [2.1, 1.6, 4.95], 0.28, 0.3, fwd, {}), Q);
  put("needle", "yellow", S.beam([2.1, 0.5, 2.1], [2.1, 0.5, 3.75], 0.2, 0.22, fwd, {}), Q);
  if (!low) put("rung", "dark", S.beam([2.1, -0.4, 2.9], [2.1, 1.4, 2.9], 0.14, 0.16, fwd, {}), Q);
  // ---- the sling, slack under the tube, from the nozzle's ring to the front ring
  const sl = [[-15.8, -0.3, -2.0], [-15.2, -0.5, -2.9], [-12.4, -0.9, -4.6], [-8.2, -1.2, -6.0], [-4.0, -1.35, -6.5], [-1.4, -1.5, -5.6], [0.8, -1.5, -3.7], [1.9, -1.0, -2.2]].filter((_, i) => !low || i % 2 === 0 || i === 7);
  put("sling", "web", S.sweepTris([[-0.42, -0.09], [0.42, -0.09], [0.42, 0.09], [-0.42, 0.09]], sl, { up }), { sling: true });
  if (!low) for (const x of [-15.9, 2.2]) put("clip", "steel", S.box(S.place([x, -0.4, -2.1], up, fwd), 0.5, 1.4, 0.7, { bevel: 0.1 }));
  return out;
}
