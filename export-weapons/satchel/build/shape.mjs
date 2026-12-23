// The satchel charge's shape and its detonator's, our own design: a canvas carrier with four wrapped charges strapped in it, the fuse with its
// lit counter on them, a rigid grip on the right to push it onto a wall or a tank with, and a flat steel back with four magnets.
// Units: the game's (a player is 72 tall). The charge: its flat back is the plane x = 0 and looks ahead (+x), its face with the fuse looks at
// the man who holds it (-x), +y his left, +z up. The detonator: origin the middle of its grip, +z up along it, -x towards the man.
//   charge({ low }), detonator()     [{ name, mat, tris, up }]     mat: canvas web paper steel dark black rubber side red yellow lamp screen
import { K } from "./lib.mjs";
const S = K.solids, { add, sub, mul, unit } = S;
const up = [0, 0, 1], fwd = [1, 0, 0], back = [-1, 0, 0];
export const GRIP = { at: [-2.7, -8.0, 0.1], axis: up, r: 0.72, len: 5.2 };
export const BRICK = { w: 2.5, h: 8.0, z: -0.2, x: -5.25, y: [3.9, 1.3, -1.3, -3.9] };
export const FUSE = { at: [-6.7, 1.0, -0.35], w: 5.0, h: 3.9 };
export const LAMP = [-6.95, -1.0, 1.0]; // where its lamp blinks
const SHARED = new Set(["magnet", "brick", "buckle", "dring", "boltd", "keycap"]);
const list = (low) => {
  const out = [], put = (name, mat, solids, o = {}) => out.push({ name, mat, share: SHARED.has(name) && !o.own ? name : undefined, tris: [solids].flat().flatMap((s) => (Array.isArray(s) ? [s.map((c) => c.p ?? c)] : S.trisOf(s).map((t) => t.map((c) => c.p ?? c)))), up, ...o });
  return { out, put, n: (a, b) => (low ? b : a), bv: (v) => (low ? 0 : v) };
};
const face = (p) => S.place(p, back, up); // a plate that looks at the man: its X is up, its Y ... to his right
export function charge({ low = false } = {}) {
  const { out, put, n, bv } = list(low);
  // ---- the back: a steel plate, four magnets that stand out to x = 0, a rubber pad between them
  put("backplate", "steel", S.plate(S.place([-0.95, 0, 0], fwd, up), S.rect(8.6, 11.0, 1.3), 0.55, { bevel: bv(0.18) }));
  for (const y of [-3.9, 3.9]) for (const z of [-2.75, 2.75]) put("magnet", "dark", S.cyl(S.place([-0.45, y, z], fwd, up), 1.25, 0, 0.45, { n: n(12, 8), bevel: bv(0.12) }));
  put("pad", "hazard", S.plate(S.place([-0.42, 0, 0], fwd, up), S.rect(6.6, 3.6, 0.5), 0.34, {}));
  // ---- the canvas carrier: a deep tray, a rolled edge round it, the lid over the top with its lip
  put("tray", "canvas", S.box(S.place([-0.9, 0, -0.1], back, up), 9.5, 12.1, 2.7, { foot: true, cut: bv(0.7), bevel: 0.5, bevelFoot: bv(0.3), taper: 0.93, taperY: 0.94 }));
  put("lid", "canvas", S.loft(S.place([-3.1, 0, 4.15], up, fwd), [{ z: 0, poly: S.rect(5.0, 11.6, 0.6) }, { z: 0.55, poly: S.rect(5.5, 12.2, 0.7) }, { z: 1.05, poly: S.rect(4.5, 11.0, 0.7) }, { z: 1.3, poly: S.rect(2.6, 8.6, 0.6) }]));
  put("lip", "canvas", S.loft(S.place([-5.35, 0, 3.75], back, up), [{ z: 0, poly: S.rect(2.4, 11.6, 0.5) }, { z: 0.3, poly: S.rect(2.2, 11.3, 0.5) }, { z: 0.5, poly: S.rect(1.6, 10.4, 0.4) }]));
  put("bottom", "canvas", S.box(S.place([-3.2, 0, -4.45], up, fwd), 4.7, 11.4, 0.75, { bevel: bv(0.2), bevelFoot: 0.25 }));
  // ---- four wrapped charges, a blasting cap's collar in the top of each
  for (const [i, y] of BRICK.y.entries()) put("brick", "paper", S.box(S.place([-3.4, y, BRICK.z + [0.06, -0.08, 0.1, -0.03][i]], unit([-1, [0.03, -0.02, 0.025, -0.035][i], 0.02]), unit([0, [0.02, -0.03, 0.035, -0.02][i], 1])), BRICK.h, BRICK.w, 1.85, { foot: true, bevel: bv(0.28), cut: bv(0.22) }), { y });
  // ---- two webbing straps round it all, a steel buckle on each
  for (const [z, by] of [[2.05, -3.3], [-3.0, 3.1]]) {
    put("strap", "web", S.box(S.place([-5.42, 0, z], back, up), 1.05, 10.6, 0.22, { bevel: 0 }), { z });
    for (const s of [1, -1]) put("strapside", "web", S.beam([-5.5, s * 5.2, z], [-1.5, s * 6.05, z], 1.05, 0.2, up, {}), { z });
    if (!low) put("buckle", "steel", S.box(face([-5.68, by, z]), 1.5, 1.7, 0.26, { bevel: 0.1 }), { at: [by, z] });
    if (!low) put("tongue", "web", S.box(face([-5.86, by + 0.95, z]), 0.9, 1.5, 0.14, {}), { z });
  }
  // ---- the fuse: a dark case, the side's own plate round its lit counter, keys, an arming switch under a guard, its lamp
  const [fx, fy, fz] = FUSE.at, F = (dy, dz, dx = 0) => face([fx - dx, fy + dy, fz + dz]);
  put("fuse", "dark", S.box(face([-5.2, fy, fz]), FUSE.h, FUSE.w, 1.5, { foot: true, bevel: 0.25, cut: bv(0.35) }));
  put("fuseplate", "side", S.plate(F(0, 0.0), S.rect(FUSE.h - 0.7, FUSE.w - 0.7, 0.3), 0.14, { bevel: bv(0.06) }));
  put("counterframe", "black", S.plate(F(0.45, 0.75, 0.12), S.rect(1.55, 3.0, 0.15), 0.14, {}));
  put("counter", "screen", S.plate(F(0.45, 0.75, 0.2), S.rect(1.15, 2.6), 0.1, {}), { along: [[0, -1, 0], [0, 0, -1]] });
  put("lamp", "lamp", S.box(F(-1.75, 1.05, 0.12), 0.62, 0.62, 0.42, { foot: true, bevel: bv(0.12) }));
  if (!low) {
    for (let k = 0; k < 3; k++) put("keycap", "rubber", S.box(F(1.45 - k * 0.95, -0.85, 0.12), 0.62, 0.66, 0.26, { foot: true, bevel: 0.1 }));
    put("switchbase", "black", S.plate(F(-1.55, -0.75, 0.12), S.rect(1.5, 1.1, 0.15), 0.12, {}));
    put("switch", "steel", S.tube([fx - 0.24, fy - 1.55, fz - 0.95], [fx - 0.95, fy - 1.55, fz - 0.35], 0.16, { n: 6, r1: 0.22 }));
    for (const s of [1, -1]) put("boltd", "steel", S.cyl(F(s * 2.05, -1.45, 0.12), 0.2, 0, 0.12, { n: 6 }));
  }
  // the wires: from the fuse's head over the strap into the charges
  const wire = (path, r) => { const ring = Array.from({ length: n(6, 4) }, (_, i) => { const a = (i / n(6, 4)) * 2 * Math.PI; return [Math.cos(a) * r, Math.sin(a) * r]; }); return S.sweepTris(ring, path, { up: fwd, caps: false }); };
  put("wirer", "red", wire([[-5.9, 2.2, 1.4], [-6.15, 2.5, 2.4], [-6.1, 3.3, 3.0], [-5.95, 4.0, 3.2], [-5.6, 4.1, 2.75]], 0.17));
  put("wirey", "yellow", wire([[-5.9, -0.3, 1.4], [-6.2, -0.7, 2.6], [-6.25, -1.4, 3.1], [-6.0, -2.0, 3.25], [-5.6, -2.1, 2.7]], 0.17));
  if (!low) put("wirek", "black", wire([[-5.9, 0.9, 1.4], [-6.15, 0.95, 2.4], [-6.0, 1.15, 3.1], [-5.6, 1.2, 2.8]], 0.17));
  // ---- the grip on the right: a steel bow with a rubber bar
  const g = GRIP, a = add(g.at, [0, 0, -g.len / 2]), b = add(g.at, [0, 0, g.len / 2]);
  put("bar", "rubber", S.tube(a, b, g.r, { n: n(10, 6), up: fwd }));
  for (const e of [a, b]) {
    put("arm", "steel", S.beam([-2.4, -5.6, e[2]], add(e, [0, -0.55, 0]), 0.75, 1.0, up, { bevel: bv(0.12) }));
    if (!low) put("armfoot", "steel", S.plate(S.place([-2.3, -5.9, e[2]], [0, -1, 0], up), S.rect(1.5, 1.9, 0.3), 0.25, { bevel: 0.08 }));
  }
  // ---- the shoulder strap: a loop hanging down the left side, from two steel rings
  const sx = -2.9, loop = [[sx, 5.6, 4.9], [sx, 6.5, 5.15], [sx, 7.25, 4.2], [sx - 0.15, 7.75, 1.6], [sx - 0.35, 7.9, -1.6], [sx - 0.5, 7.3, -4.9], [sx - 0.5, 5.6, -6.9], [sx - 0.4, 3.4, -7.4], [sx - 0.2, 1.6, -6.5], [sx, 0.9, -5.0]];
  const half = 0.55, th = 0.11;
  put("loop", "web", S.sweepTris([[-th, -half], [th, -half], [th, half], [-th, half]], loop.filter((_, i) => !low || i % 2 === 0 || i === loop.length - 1), { up: fwd }), { loop: true });
  if (!low) for (const p of [[sx, 5.6, 4.95], [sx, 0.9, -4.95]]) put("dring", "steel", S.box(S.place(p, up, fwd), 1.6, 0.9, 0.22, { bevel: 0.08 }));
  return out;
}
export const DET = { grip: { at: [0, 0, 0], axis: up }, button: [-0.1, -0.05, 4.1], lamp: [-1.55, -0.52, 2.87] };
export function detonator() {
  const { out, put } = list(false);
  put("dbar", "rubber", S.loft(S.place([0, 0, -2.7], up, fwd), [{ z: 0, poly: S.rect(1.7, 1.45, 0.4) }, { z: 5.0, poly: S.rect(1.85, 1.5, 0.45) }]));
  put("dfoot", "dark", S.box(S.place([0, 0, -3.1], up, fwd), 2.0, 1.7, 0.55, { bevel: 0.12, bevelFoot: 0.15, cut: 0.4 }));
  // the head, leaning to the thumb: the case, the side's plate, the lamp and the small screen that look at the man, the button on top
  put("dhead", "dark", S.box(S.place([0.1, 0, 2.2], up, fwd), 2.8, 2.1, 1.35, { foot: true, bevel: 0.3, cut: 0.35 }));
  put("dplate", "side", S.plate(S.place([-1.28, 0, 2.85], back, up), S.rect(1.0, 1.75, 0.2), 0.1, {}));
  put("dlamp", "lamp", S.box(S.place([-1.37, -0.52, 2.87], back, up), 0.42, 0.42, 0.2, { foot: true, bevel: 0.08 }));
  put("dscreen", "bars", S.plate(S.place([-1.37, 0.3, 2.87], back, up), S.rect(0.6, 0.8), 0.06, {}), { along: [[0, -1, 0], [0, 0, -1]] });
  put("dcollar", "yellow", S.cyl(S.place([-0.1, -0.05, 3.5], up, fwd), 0.86, 0, 0.22, { n: 12 }));
  put("dbutton", "red", S.cyl(S.place([-0.1, -0.05, 3.6], up, fwd), 0.6, 0, 0.5, { n: 12, bevel: 0.12 }), { moves: true });
  // the guard, turned up behind the button; the antenna
  put("dhinge", "steel", S.tube([1.2, -0.85, 3.6], [1.2, 0.85, 3.6], 0.2, { n: 6 }));
  put("dguard", "red", S.beam([1.2, 0, 3.65], [2.1, 0, 5.25], 1.5, 0.2, [0, 1, 0], { bevel: 0.06 }));
  for (const s of [1, -1]) put("dcheek", "red", S.beam([1.0, s * 0.72, 3.85], [1.85, s * 0.72, 5.3], 0.55, 0.14, fwd, {}));
  put("dantbase", "steel", S.cyl(S.place([0.6, 0.72, 3.45], up, fwd), 0.3, 0, 0.6, { n: 8 }));
  put("dant", "black", S.tube([0.6, 0.72, 4.0], [0.95, 0.95, 8.6], 0.13, { n: 4 }));
  put("dantip", "red", S.box(S.place([0.96, 0.96, 8.7], up, fwd), 0.34, 0.34, 0.4, {}));
  return out;
}
