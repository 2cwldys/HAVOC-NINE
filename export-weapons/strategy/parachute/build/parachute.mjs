// The parachute of Strategy mode (a ram-air canopy of nine cells) from numbers, with SMAK, painted by paint.py:
//
//   node build/parachute.mjs          (from the parachute folder; build/run.mjs runs it after the paints)
//
// Writes the 8-bit BMPs into ../source and ../st_parachute.mdl (never into the game).
// Space: +x forward, +y left, +z up; the origin lies ON the player's back between the shoulder blades, where the pack sits.
import { readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
export const DIR = join(HERE, ".."), ROOT = join(DIR, "../../..");
export const K = await import(pathToFileURL(join(process.env.SMAK_DIR ?? join(ROOT, "SMAK"), "src/index.mjs")).href);
const { buildMdl, indexed, unpng, rgbOf, bmp, check } = K;
const RAD = Math.PI / 180, NAME = "st_parachute";
const add = (a, b) => a.map((v, k) => v + b[k]), sub = (a, b) => a.map((v, k) => v - b[k]), mul = (a, s) => a.map((v) => v * s);
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const unit = (a) => { const l = Math.hypot(...a) || 1; return mul(a, 1 / l); };
const lerp = (a, b, t) => a + (b - a) * t, clamp = (t) => Math.min(1, Math.max(0, t)), ease = (t) => { t = clamp(t); return t * t * (3 - 2 * t); };

// ---- textures: the cloth, the side's cloth (the only one a colour changes), the gear
const tex = (png, name) => indexed(rgbOf(unpng(readFileSync(join(DIR, "work", png)))), name);
const cloth = tex("cloth.png", "st_para_cloth.bmp"), gear = tex("gear.png", "st_para_gear.bmp");
const side = [tex("side_neutral.png", "st_para_side.bmp"), tex("side_msr.png", "st_para_side_msr.bmp"), tex("side_ins.png", "st_para_side_ins.bmp")];
for (const t of [cloth, gear, ...side]) writeFileSync(join(DIR, "source", t.name), bmp(t));

// ---- the canopy's shape: an arc over the jumper, nine cells, each rounded between its two ribs
const CELLS = 9, COLS = CELLS * 2, HALF = 46 * RAD, R = 138, ZC = 22, CHORD = 84, NOSE = 38, TRIM = 5 * RAD, HINGE = 0.45;
const SIDE_CELLS = new Set([0, 1, 4, 7, 8]);                    // the cells in the side's colour
const TOP = [0, 0.09, 0.26, 0.5, 0.76, 1], LOW = [0.03, 0.36, 0.7, 1];
const upper = (s) => 14.5 * (1.6 * Math.sqrt(s) - 0.92 * s - 0.9 * s * s + 0.22 * s ** 3) * (1 - s * 0.02) + 0.4;  // the wing's back
const lower = (s) => -1.6 * Math.sin(Math.PI * clamp(s * 1.1));
const angle = (c) => (c / COLS * 2 - 1) * HALF;                   // column c (even: a rib, odd: the middle of a cell); 0 is the right tip
const taper = (c) => 1 - 0.13 * Math.abs(c / COLS * 2 - 1) ** 3;   // the tips' chord is a little shorter
/** The canopy's point at column c, chord s (0 nose, 1 tail), on its upper or lower skin, open and at rest. */
const skin = (c, s, up) => {
  const mid = c % 2, a = angle(c), k = taper(c);
  let h = up ? upper(s) + mid * 3.4 * Math.sin(Math.PI * clamp(0.18 + s * 0.8)) : lower(s) - mid * 1.5 * Math.sin(Math.PI * clamp(0.15 + s * 0.8));
  let x = NOSE - s * CHORD * k - (1 - k) * CHORD * 0.35 - mid * (s < 0.05 ? 1.6 : 0) + (up && s === 0 ? -2.5 : 0);
  const z = h * Math.cos(TRIM) + (x - 0) * -Math.sin(TRIM);
  x = x * Math.cos(TRIM) + h * Math.sin(TRIM);
  return [x, (R + z) * Math.sin(a), ZC + (R + z) * Math.cos(a)];
};
const hingeAt = (c) => { const a = angle(c), x = NOSE - HINGE * CHORD; return [x, (R + 5) * Math.sin(a), ZC + (R + 5) * Math.cos(a)]; };

// ---- bones: the harness (still), the risers and the canopy that sway, and for every column a front and a rear half that fold
const SWAY = [4, 0, 14];
const BONES = [{ name: "harness", parent: -1, at: [0, 0, 0] }, { name: "sway", parent: 0, at: SWAY }, { name: "links", parent: 1, at: [4, 0, 41] }, { name: "slider", parent: 1, at: [4, 0, 58] }];
const FIRST = BONES.length;                                        // front0, rear0, front1 ...
for (let c = 0; c <= COLS; c++) { BONES.push({ name: `front${c}`, parent: 1, at: hingeAt(c) }); BONES.push({ name: `rear${c}`, parent: FIRST + 2 * c, at: hingeAt(c) }); }
const boneOf = (c, s) => (s <= HINGE ? `front${c}` : `rear${c}`);
const bones = BONES.map((b) => ({ name: b.name, parent: b.parent, pos: b.parent < 0 ? b.at : sub(b.at, BONES[b.parent].at), rot: [0, 0, 0] }));

// ---- triangles
const out = { cloth: [], side: [], gear: [] };
/** A quad a b c d (counterclockwise seen from outside), corners { p, uv, bone, n }. */
const quad = (to, a, b, c, d) => { out[to].push([a, b, c], [a, c, d]); };
const px = (u, v) => [u / 256, v / 256];
const skinN = (cell, c, s, up) => {                                // the cloth's own normal inside its cell, so the ribs stay creases
  const e = 0.02, dc = c === cell * 2 ? 0.5 : c === cell * 2 + 2 ? -0.5 : 0, at = (cc, ss) => { const lo = skin(cell * 2, ss, up), m = skin(cell * 2 + 1, ss, up), hi = skin(cell * 2 + 2, ss, up), t = (cc - cell * 2) / 2; return lo.map((v, k) => v * (2 * t - 1) * (t - 1) + m[k] * 4 * t * (1 - t) + hi[k] * t * (2 * t - 1)); };
  const s0 = Math.max(0.001, s - e), s1 = Math.min(1, s + e), n = unit(cross(sub(at(c, s1), at(c, s0)), sub(at(c + dc * 0.2 - 0.05, s), at(c + dc * 0.2 + 0.05, s))));
  return (n[2] > 0) === up ? n : mul(n, -1);
};
for (let cell = 0; cell < CELLS; cell++) {
  const to = SIDE_CELLS.has(cell) ? "side" : "cloth";
  for (const half of [0, 1]) {
    const c0 = cell * 2 + half, c1 = c0 + 1;
    for (const [up, list, u0] of [[true, TOP, 0], [false, LOW, 128]])
      for (let i = 0; i + 1 < list.length; i++) {
        const v = (c, s) => ({ p: skin(c, s, up), uv: px(u0 + 1 + (c - cell * 2) * 63, 1 + s * 254), bone: boneOf(c, s), n: skinN(cell, c, s, up) });
        const a = v(c0, list[i]), b = v(c1, list[i]), c = v(c1, list[i + 1]), d = v(c0, list[i + 1]);
        if (up) quad(to, a, b, c, d); else quad(to, a, d, c, b);
      }
    // the open mouth between the two skins
    const m = (c, up) => ({ p: skin(c, up ? 0 : LOW[0], up), uv: px(2 + (c - cell * 2) * 62, up ? 65 : 127), bone: boneOf(c, 0), n: unit([1, 0, -0.2]) });
    quad("gear", m(c0, false), m(c1, false), m(c1, true), m(c0, true));
    // the trailing edge is where the two skins meet: close the small step
    const e = (c, up) => ({ p: skin(c, 1, up), uv: px(1 + (c - cell * 2) * 63, up ? 250 : 254), bone: boneOf(c, 1), n: [-1, 0, 0] });
    quad(to, e(c0, true), e(c1, true), e(c1, false), e(c0, false));
  }
}
// the end ribs, in the side's colour, and under each a stabiliser: a flap that hangs down
for (const c of [0, COLS]) {
  const s1 = c ? 1 : -1, n = unit([0, s1 * Math.cos(HALF), Math.sin(HALF) * -0.2 + 0.2]);
  const pt = (s, up) => ({ p: skin(c, s, up), uv: px(8 + s * 112, 40 + (up ? 0 : 22)), bone: boneOf(c, s), n });
  const ring = [...TOP.map((s) => pt(s, true)), ...[...LOW].reverse().map((s) => pt(s, false))];
  // a strip between the two skins
  const lo = LOW.map((s) => pt(s, false)), hi = TOP.map((s) => pt(s, true));
  let i = 0, j = 0;
  while (i + 1 < hi.length || j + 1 < lo.length) {
    const goTop = j + 1 >= lo.length || (i + 1 < hi.length && TOP[i + 1] <= LOW[j + 1]);
    const t = goTop ? [hi[i], hi[i + 1], lo[j]] : [hi[i], lo[j + 1], lo[j]];
    out.side.push(s1 > 0 ? t.reverse() : t);
    if (goTop) i++; else j++;
  }
  const flap = [[0.05, 0], [0.42, 11], [0.76, 8], [1, 0]].map(([s, h]) => { const p = skin(c, s, false); return { up: { ...pt(s, false), p }, dn: { p: add(p, [0, s1 * h * 0.35, -h]), uv: px(8 + s * 112, 62 + h * 3), bone: boneOf(c, s), n } }; });
  for (let k = 0; k < 3; k++) {
    const [a, b] = [flap[k], flap[k + 1]], back = (v) => ({ ...v, n: mul(n, -1) });
    const tris = k === 0 ? [[a.up, b.up, b.dn]] : k === 2 ? [[a.up, b.up, a.dn]] : [[a.up, b.up, b.dn], [a.up, b.dn, a.dn]];
    for (const t of tris) { const f = s1 > 0 ? [t[2], t[1], t[0]] : t; out.side.push(f, [back(f[2]), back(f[1]), back(f[0])]); }
  }
}
/** A strap or a line from a to b: a prism of `sides`, w wide and th thick (its width towards `wide`). */
const strap = (a, b, w, th, wide, uv, { ba = "harness", bb = ba, sides = 4, ends = false } = {}) => {
  const f = unit(sub(b, a)), r = unit(sub(wide, mul(f, wide[0] * f[0] + wide[1] * f[1] + wide[2] * f[2]))), u = cross(f, r);
  const ring = Array.from({ length: sides }, (_, i) => { const t = (i + 0.5) / sides * 2 * Math.PI, m = sides === 4 ? Math.SQRT1_2 * 2 : 1; return add(mul(r, Math.cos(t) * w / 2 * m), mul(u, Math.sin(t) * th / 2 * m)); });
  const [x0, y0, x1, y1] = uv;
  for (let i = 0; i < sides; i++) {
    const j = (i + 1) % sides, n = unit(add(ring[i], ring[j])), wideFace = sides === 3 || i % 2 === 0;
    const U = wideFace ? [x0, x1] : [x0, x0 + 3], v = (p, bone, q, V) => ({ p: add(p, ring[q]), bone, uv: px(U[q === i ? 0 : 1], V), n });
    quad("gear", v(a, ba, i, y0), v(a, ba, j, y0), v(b, bb, j, y1), v(b, bb, i, y1));
  }
  if (ends) for (const [p, bone, s] of [[a, ba, -1], [b, bb, 1]]) { const q = ring.map((o, i) => ({ p: add(p, o), bone, uv: px(i === 0 || i === 3 ? x0 : x1, i < 2 ? y0 : y1), n: mul(f, s) })); s > 0 ? quad("gear", ...q) : quad("gear", ...q.reverse()); }
};
const WEB = [1, 2, 62, 62], LINE = [200, 72, 248, 120], STEEL = [194, 2, 254, 60];

// ---- the harness: a slim pack on the back, webbing over the shoulders, four risers up to the links
{
  const B = "harness", x0 = -4.6, x1 = 1.5, w0 = 5.2, w1 = 6.8, z0 = -11, z1 = 6.5;            // the pack, its outer face smaller than its back
  const P = { a: [x0, -w0, z0 + 2.5], b: [x0, w0, z0 + 2.5], c: [x0, w0, z1 - 2], d: [x0, -w0, z1 - 2], e: [x1, -w1, z0], f: [x1, w1, z0], g: [x1, w1, z1], h: [x1, -w1, z1] };
  const face = (l, uv, n) => quad("gear", ...l.map((k, i) => ({ p: P[k], bone: B, uv: px(...[[uv[0], uv[3]], [uv[2], uv[3]], [uv[2], uv[1]], [uv[0], uv[1]]][i]), n: unit(n) })));
  face(["b", "a", "d", "c"], [66, 2, 126, 62], [-1, 0, 0]); face(["f", "b", "c", "g"], [130, 2, 190, 62], [-0.3, 1, 0]); face(["a", "e", "h", "d"], [130, 2, 190, 62], [-0.3, -1, 0]);
  face(["d", "h", "g", "c"], [10, 140, 110, 180], [-0.3, 0, 1]); face(["f", "e", "a", "b"], [10, 140, 110, 180], [-0.3, 0, -1]);
}
export const LINKS = [[10, 1], [10, -1], [1, 1], [1, -1]].map(([x, s]) => [x, s * 9.5, 41]);
for (const s of [1, -1]) {
  const sh = [6, s * 7.2, 12.5];
  strap([-1, s * 5, 4], sh, 3, 0.9, [0, 1, 0], WEB); strap(sh, [12.5, s * 5.6, 5.5], 3, 0.9, [0, 1, 0], WEB);      // over the shoulder, into the chest
  for (const x of [10, 1]) {
    const link = [x, s * 9.5, 41];
    strap([6 + (x - 5) * 0.2, s * 7.4, 12], link, 2.4, 0.7, [0, 1, 0], WEB, { bb: "links" });
    strap(add(link, [0, 0, -0.6]), add(link, [0, 0, 1.8]), 2.6, 1.3, [0, 1, 0], STEEL, { ba: "links", ends: true });
  }
  // the steering toggle, stowed on the rear riser's outer side
  strap([1.9, s * 9.8, 30.5], [1.4, s * 10.2, 35.5], 2.0, 1.0, [1, 0, 0], [2, 130, 60, 190], { ba: "links", ends: true });
}
export const TOGGLES = [[1.6, 10, 33], [1.6, -10, 33]];
// ---- the lines: from the four links to the ribs, three rows, and the brakes from the toggles to the trailing edge
const RIBS = Array.from({ length: CELLS + 1 }, (_, i) => i * 2);
for (const c of RIBS) {
  const s1 = c > COLS / 2 ? 1 : -1;
  const line = (from, s, w = 0.75) => strap(from, add(skin(c, s, false), [0, 0, 0.4]), w, w, [1, 0, 0], LINE, { ba: "links", bb: boneOf(c, s), sides: 3 });
  line([10, s1 * 9.5, 42.5], 0.05); line([10, s1 * 9.5, 42.5], 0.36); line([1, s1 * 9.5, 42.5], 0.7);
  if (c === 0 || c === 4 || c === COLS - 4 || c === COLS) strap([1.4, s1 * 10.2, 35.5], skin(c, 0.99, false), 0.6, 0.6, [1, 0, 0], LINE, { ba: "links", bb: boneOf(c, 1), sides: 3 });
}
// the slider: the small square of cloth that has come down the lines and holds them together above the links
{
  const z = 58, q = [[16, 16], [16, -16], [-7, -16], [-7, 16]].map(([x, y], i) => ({ p: [x, y * 0.84, z + (x > 0 ? 1 : 0)], bone: "slider", uv: px(...[[130, 66], [190, 66], [190, 126], [130, 126]][i]), n: [0, 0, 1] }));
  quad("gear", q[3], q[2], q[1], q[0]); quad("gear", ...q.map((v) => ({ ...v, n: [0, 0, -1] })));
}
const tris = out.cloth.length + out.side.length + out.gear.length;

// ---- the movement. A pose: q how far the arc is spread (0 a bundle, 1 open), lift how far the lines are out (0 at the pack),
// nose the canopy's pitch (-90 its nose straight up: it streams), fold the rear half folded back on the front half, dx its way back
const REST = bones.map((b) => [...b.pos, 0, 0, 0]);
const pose = ({ q = 1, lift = 1, nose = 0, fold = 0, dx = 0, roll = 0, pitch = 0, yaw = 0, breathe = 0, t = 0, flutter = 1 }) => {
  const f = REST.map((v) => [...v]);
  f[1] = [...bones[1].pos, roll * RAD, pitch * RAD, yaw * RAD];
  // the risers stand up as the lines pull; the slider starts under the canopy and comes down the lines as the arc spreads
  const top = lerp(8, ZC, clamp(lift)) + R * lift, up = ease(lift * 3);
  f[2] = [bones[2].pos[0] - 5 * (1 - up), 0, lerp(3, bones[2].pos[2], up), 0, 0, 0];
  f[3] = [bones[3].pos[0] + lerp(-10, 0, up) + dx * 0.5, 0, lerp(Math.max(20, top - 34), 58, ease(q * 1.1)) - SWAY[2], 0, 0, 0];
  for (let c = 0; c <= COLS; c++) {
    const a0 = angle(c), qq = q * (1 + breathe), a = a0 * qq, r = (R + 5) * lift, back = lerp(-6, 0, ease(lift));
    const thin = (1 - clamp(q)) * (c - COLS / 2) * 0.28;           // a bundle still has its layers side by side
    const at = [NOSE - HINGE * CHORD + dx + back, r * Math.sin(a) + thin, lerp(8, ZC, clamp(lift)) + r * Math.cos(a)];
    f[FIRST + 2 * c] = [...sub(at, SWAY), -(a - a0), nose * RAD, 0];
    const wave = flutter * (2.2 * Math.sin(2 * Math.PI * (2 * t) + c * 1.7) + 1.3 * Math.sin(2 * Math.PI * (3 * t) + c * 2.9));
    f[FIRST + 1 + 2 * c] = [0, 0, 0, 0, (fold + wave) * RAD, 0];
  }
  return f;
};
const FPS = 30, OPEN = 16, CLOSE = 13, IDLE = 48;
const open = Array.from({ length: OPEN }, (_, i) => {
  const t = i / (OPEN - 1), l = ease(t / 0.42), s = clamp((t - 0.26) / 0.74), q = s < 0.72 ? 1.07 * ease(s / 0.72) : lerp(1.07, 1, ease((s - 0.72) / 0.28));
  return pose({ q: Math.max(0.015, q), lift: lerp(0.04, 1, l), nose: -92 * (1 - ease((t - 0.2) / 0.6)), fold: 172 * (1 - ease((t - 0.08) / 0.42)), dx: -16 * (1 - ease(t / 0.8)), pitch: -7 * Math.sin(Math.PI * clamp(t)) , flutter: ease(t) });
});
const idle = Array.from({ length: IDLE + 1 }, (_, i) => {
  const t = i / IDLE, w = 2 * Math.PI * t;
  return pose({ roll: 2.6 * Math.sin(w), pitch: 1.3 * Math.sin(2 * w), yaw: 1.6 * Math.sin(w), breathe: 0.012 * Math.sin(3 * w), t });
});
const close = Array.from({ length: CLOSE }, (_, i) => {
  const t = i / (CLOSE - 1);
  return pose({ q: Math.max(0.03, 1 - ease(t / 0.75)), lift: lerp(1, 0.05, ease((t - 0.12) / 0.88)), nose: -78 * ease(t / 0.7), fold: 168 * ease((t - 0.3) / 0.7), dx: -44 * Math.sin(Math.PI * clamp(t)) * 0.8 - 14 * t, flutter: 1 + 2 * Math.sin(Math.PI * t) });
});
const SEQS = [
  { name: "open", fps: FPS, loops: false, frames: open },
  { name: "idle", fps: 12, loops: true, activity: 1, actweight: 1, frames: idle },
  { name: "close", fps: FPS, loops: false, frames: close },
];
const mdl = buildMdl({
  name: `${NAME}.mdl`, bones, ownNormals: true, sequences: SEQS, quiet: true,
  hitboxes: [{ bone: "harness", group: 0, min: [-9, -8, -13], max: [2, 8, 8] }],
  attachments: [{ name: "toggle_l", bone: "links", pos: sub(TOGGLES[0], [4, 0, 41]) }, { name: "toggle_r", bone: "links", pos: sub(TOGGLES[1], [4, 0, 41]) }],
  bodyparts: [{ name: "parachute", models: [{ name: NAME, meshes: [{ texture: cloth, tris: out.cloth }, { texture: side[0], tris: out.side }, { texture: gear, tris: out.gear }] }] }],
  skins: [{ [side[0].name]: side[1] }, { [side[0].name]: side[2] }],
});
writeFileSync(join(DIR, `${NAME}.mdl`), mdl);
const P = [...out.cloth, ...out.side].flat().map((c) => c.p), span = [0, 1, 2].map((k) => [Math.min(...P.map((p) => p[k])), Math.max(...P.map((p) => p[k]))].map((v) => +v.toFixed(1)));
console.log(`${NAME}.mdl: ${tris} triangles (cloth ${out.cloth.length}, side ${out.side.length}, gear ${out.gear.length}), ${bones.length} bones, ${mdl.length} bytes; canopy x ${span[0]} y ${span[1]} z ${span[2]}`);
for (const e of ["goldsrc", "xash"]) {
  const r = check(mdl, e, { name: `${NAME}.mdl`, kind: "props" });
  console.log(`  ${e}: ${r.errors.length} errors, ${r.warnings.length} warnings`);
  for (const l of [...r.errors, ...r.warnings]) console.log(`    ${l}`);
  if (r.errors.length) process.exitCode = 1;
}
