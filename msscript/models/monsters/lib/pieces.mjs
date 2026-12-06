// Our own armour pieces on a model's bones: rings joined into closed prisms in a bone's space (a Biped bone's x runs down
// its length), all in one mesh with one picture, each corner on its own bone so every animation keeps them attached.
import { smak, ramp, GUN, DARK, STEEL, HAZ, stripe, hash, seam, scratch, bake, clamp } from "./base.mjs";

const ID = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0]];
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];

/** A ring of `sides` points of an ellipse (ry, rz) about (cy, cz); `box`: a chamfered rectangle instead (8 points). */
export function ring(ry, rz, { cy = 0, cz = 0, sides = 8, box = 0 } = {}) {
  if (box) { const k = box; return [[ry, rz - k], [ry - k, rz], [-ry + k, rz], [-ry, rz - k], [-ry, -rz + k], [-ry + k, -rz], [ry - k, -rz], [ry, -rz + k]].map(([y, z]) => [y + cy, z + cz]); }
  return Array.from({ length: sides }, (_, i) => { const a = (i / sides) * Math.PI * 2 + Math.PI / sides; return [cy + ry * Math.cos(a), cz + rz * Math.sin(a)]; });
}
/**
 * A closed prism along the bone's x through `rings` ([{ x, pts }], the same number of points each): triangles
 * { p, uv, bone } facing outwards. The picture: u across the sides, v along the length from `v0` to `v1`; the caps take `cap` [u, v].
 */
export function prism(bone, rings, { v0 = 0, v1 = 1, cap = [0.5, 0.97] } = {}) {
  const tris = [], n = rings[0].pts.length;
  const mid = [0, 0, 0];
  for (const r of rings) for (const [y, z] of r.pts) { mid[0] += r.x; mid[1] += y; mid[2] += z; }
  const cnt = rings.length * n; mid[0] /= cnt; mid[1] /= cnt; mid[2] /= cnt;
  const put = (a, b, c) => {
    const nrm = cross(sub(b.p, a.p), sub(c.p, a.p)), cen = [0, 1, 2].map((i) => (a.p[i] + b.p[i] + c.p[i]) / 3);
    const t = dot(nrm, sub(cen, mid)) >= 0 ? [a, b, c] : [a, c, b];
    tris.push(t.map((q) => ({ ...q, bone, to: ID })));
  };
  const V = (r, i, ri) => ({ p: [rings[r].x, ...rings[r].pts[i % n]], uv: [(i % (n + 1)) / n, v0 + (v1 - v0) * (ri / (rings.length - 1))] });
  for (let r = 0; r < rings.length - 1; r++) for (let i = 0; i < n; i++) { put(V(r, i, r), V(r, i + 1, r), V(r + 1, i, r + 1)); put(V(r, i + 1, r), V(r + 1, i + 1, r + 1), V(r + 1, i, r + 1)); }
  for (const r of [0, rings.length - 1]) {
    const c = { p: [rings[r].x, ...rings[r].pts.reduce((s, q) => [s[0] + q[0] / n, s[1] + q[1] / n], [0, 0])], uv: cap };
    for (let i = 0; i < n; i++) put(c, { p: [rings[r].x, ...rings[r].pts[i]], uv: cap }, { p: [rings[r].x, ...rings[r].pts[(i + 1) % n]], uv: cap });
  }
  return tris;
}
/** The armour's picture (64x64): gunmetal plates with seams and worn edges, a hazard band near the top (v 0.08 to 0.22), a dark cap spot. */
export function armourTexture(name = "rarmor.bmp", seed = 3) {
  const W = 64, H = 64, rgb = new Uint8Array(W * H * 3);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const side = 1, shade = 0.3 + 0.25 * Math.sin((x / 8) * Math.PI) ** 2 * 0 + 0.12 * ((x % 8) / 8);
    let c = ramp(GUN, clamp(0.25 + shade * 0.7 + 0.06 * ((y * 7 + x * 3) % 5 === 0 ? 1 : 0), 0, 1));
    if (!side) c = ramp(DARK, 0.3);
    else {
      if (x % 8 === 0) c = ramp(GUN, 0.12);                    // panel seams down the length
      if (y % 24 === 20) c = ramp(GUN, 0.1);                   // a ring seam
      if (y >= 5 && y < 14) c = stripe(x, y, 5) ? ramp(HAZ, 0.55) : ramp(DARK, 0.3); // the hazard band
      if (y >= 5 && y < 14 && (y === 5 || y === 13)) c = ramp(DARK, 0.2);
      if ((x % 8 === 3 || x % 8 === 4) && (y === 30 || y === 50)) c = ramp(STEEL, 0.6); // rivets
      if (hash(x >> 1, y >> 1, seed) > 0.95) c = ramp(STEEL, 0.4);                        // chips
      if (y > 58) c = ramp(STEEL, 0.25);                                                   // worn rim
    }
    rgb.set(c.map((v) => Math.round(v * 255)), (y * W + x) * 3);
  }
  return smak.indexed({ width: W, height: H, rgb }, name);
}
/** Adds one mesh of `tris` (wearing `texture`) to a submodel. */
export function addPieces(mdl, { bodypart = 0, model }, tris, texture) {
  // the winding is read off a mesh the submodel already has (as swapMesh does)
  const names = smak.readMdl(mdl).bones;
  tris = tris.map((t) => t.map((c) => ({ ...c, bone: typeof c.bone === "string" ? names.indexOf(c.bone) : c.bone })));
  const m0 = smak.readMdl(mdl).bodyparts[bodypart].models[model];
  const original = smak.readMesh(mdl, m0, m0.meshes.find((m) => m.numtris > 100));
  let out = smak.addMesh(mdl, { bodypart, model });
  const mesh = smak.readMdl(out).bodyparts[bodypart].models[model].meshes.length - 1;
  return smak.replaceMesh(out, { bodypart, model, mesh }, smak.meshOf(original, tris, texture, tris[0][0].bone), texture);
}
