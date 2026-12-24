// The teleporter kit's shape: the placed pad (modelling/make-transporter.mjs: a flat square plate with a ring and a cross of the side's
// light) made small enough to carry: a cut-cornered armoured plate, the ring in twelve lit pieces round an emitter, four folded feet, the
// power cell under it, and a rubbered grip on each side.
// Origin: the middle of the plate; +x the edge away from him, +y the left, +z out of the lit face.
//   parts({ low })   [{ name, mat, tris, up }]     mat: hull dark steel black rubber hazard lamp (../../sentrykit/build/paints.mjs)
import { K } from "../../sentrykit/build/bake.mjs";
const S = K.solids, { add, mul, unit } = S;
const up = [0, 0, 1], fwd = [1, 0, 0];

// where the hands hold it in the first person: the middle of each grip, its axis and its radius
export const GRIP = {
  right: { at: [-1.6, -15.2, -0.2], axis: [1, 0, 0], r: 1.3, len: 9 },
  left: { at: [-1.6, 15.2, -0.2], axis: [1, 0, 0], r: 1.3, len: 9 },
};
// in a player's hands (the "twohanded" poses): the right fist closes on an upright bar behind the plate, the open left hand lies under it
export const HELD = { right: { at: [-14.6, -3.2, -5.4], axis: unit([0.3, 0, 1]), r: 1.2, len: 7.2 } };
export const LOW = -4.6; // the lowest point: the power cell's foot
const HALF = 11.5;
const SHARED = new Set(["foot", "bolt", "seg", "cap", "bar", "spoke", "edgelamp", "vent"]);

export function parts({ low = false } = {}) {
  const list = [], n = (full, less) => (low ? less : full), bv = (v) => (low ? 0 : v);
  const put = (name, mat, solids, o = {}) => list.push({ name, mat, share: SHARED.has(name) ? name : undefined, tris: [solids].flat().flatMap((s) => S.trisOf(s).map((t) => t.map((c) => c.p ?? c))), up, ...o });
  const pl = (p, z = up, x = fwd) => S.place(p, z, x);

  // ---- the plate and the dark deck in it
  put("receiver", "hull", S.plate(pl([0, 0, -1.5]), S.rect(HALF * 2, HALF * 2, 3.4), 3.0, { bevel: 0.55, top: 0.985 }));
  put("deck", "dark", S.plate(pl([0, 0, 1.4]), S.rect(18.6, 18.6, 2.6), 0.55, { bevel: bv(0.25) }));

  // ---- the ring in twelve lit pieces, the emitter in the middle, the cross
  const N = n(12, 8), R = 7.0, step = (2 * Math.PI) / N;
  for (let k = 0; k < N; k++) {
    const a = (k + 0.5) * step, d = [Math.cos(a), Math.sin(a), 0];
    put("seg", "lamp", S.box(pl([d[0] * R, d[1] * R, 1.95], up, [-d[1], d[0], 0]), 2 * R * Math.tan(step / 2) * 0.86, 1.25, 0.42));
  }
  if (!low) for (let k = 0; k < 4; k++) {
    const a = (k * Math.PI) / 2, d = [Math.cos(a), Math.sin(a), 0];
    put("spoke", "lamp", S.box(pl([d[0] * 4.5, d[1] * 4.5, 1.95], up, d), 2.0, 0.55, 0.3));
  }
  put("emitter", "steel", S.cyl(pl([0, 0, 1.9]), 3.0, 0, 0.7, { n: n(16, 8), bevel: bv(0.25) }));
  put("core", "lamp", S.cyl(pl([0, 0, 2.55]), 1.7, 0, 0.35, { n: n(12, 6) }));
  if (!low) put("lip", "black", S.cyl(pl([0, 0, 2.5]), 2.15, 0, 0.25, { n: 16 }));

  // ---- a folded foot in each corner, bolted; a readout on the near edge, vents beside it
  for (const sx of [1, -1]) for (const sy of [1, -1]) {
    put("foot", "steel", S.box(pl([sx * 8.6, sy * 8.6, 1.3], up, unit([sx, -sy, 0])), 5.2, 1.9, 1.15, { foot: true, bevel: bv(0.3), cut: bv(0.4) }));
    if (!low) for (const e of [1.6, -1.6]) put("bolt", "dark", S.cyl(pl([sx * 8.6 + e * sx * 0.707, sy * 8.6 - e * sy * 0.707, 2.45]), 0.42, 0, 0.22, { n: 6 }));
  }
  if (!low) {
    put("panel", "black", S.box(pl([-9.6, 0, 1.4]), 1.7, 6.4, 0.85, { foot: true, bevel: 0.2 }));
    for (const y of [-2.1, -0.7, 0.7, 2.1]) put("spoke", "lamp", S.box(pl([-9.6, y, 2.35]), 0.55, 0.9, 0.2));
    for (const y of [-1.8, -0.6, 0.6, 1.8]) put("vent", "black", S.box(pl([9.7, y, 1.75]), 1.5, 0.6, 0.35, { bevel: 0.08 }));
  }
  // the side's light along the far and the near edge
  for (const s of [1, -1]) put("edgelamp", "lamp", S.box(pl([s * (HALF + 0.02), 0, 0], [s, 0, 0], up), 0.75, 9.5, 0.4));

  // ---- under it: the power cell with its ring, hazard plates, a cable
  put("cell", "dark", S.cyl(pl([0, 0, LOW]), 6.6, 0, 3.2, { n: n(16, 9), r1: 7.4 }));
  put("cellring", "steel", S.cyl(pl([0, 0, -3.6]), 7.5, 0, 0.8, { n: n(16, 9), bevel: bv(0.2) }));
  if (!low) for (const s of [1, -1]) put("haz", "hazard", S.box(pl([s * 8.8, 0, -1.55], [0, 0, -1], fwd), 2.2, 7.0, 0.25, {}));

  // ---- the grips: a rubbered bar between two steel arms
  const grip = (g, arms) => {
    const a = add(g.at, mul(g.axis, -g.len / 2)), b = add(g.at, mul(g.axis, g.len / 2));
    put("bar", "rubber", S.tube(a, b, g.r, { n: n(10, 6), up: Math.abs(g.axis[2]) > 0.7 ? fwd : up }));
    for (const e of [a, b]) put("cap", "steel", S.cyl(S.place(add(e, mul(g.axis, -0.35)), g.axis, Math.abs(g.axis[2]) > 0.7 ? fwd : up), g.r + 0.3, 0, 0.7, { n: n(10, 6), bevel: bv(0.15) }));
    [a, b].forEach((e, i) => put("arm", "steel", S.beam(arms[i], e, 1.5, 1.2, up, { bevel: 0 })));
  };
  if (low) grip(HELD.right, [[-10.4, -3.2, -1.2], [-10.4, -3.2, 0.9]]);
  else for (const s of [1, -1]) grip(s > 0 ? GRIP.left : GRIP.right, [[-6.1, s * 10.8, -0.2], [2.9, s * 10.8, -0.2]]);
  return list;
}
export const count = (list) => list.reduce((s, p) => s + p.tris.length, 0);
