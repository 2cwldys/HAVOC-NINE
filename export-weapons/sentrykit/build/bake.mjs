// The painter of the sentry kit's picture (and of the placed turret's neutral one): solids laid out on one picture and painted texel by
// texel from where each texel is on the shape, with the shade its neighbours throw on it and the wear on its edges baked in.
//   const layout = lay(pieces, { size })            pieces: [{ name, mat, tris: [[p, p, p]] or [[{ p }x3]], up }]
//   const texels = sample(pieces, layout, { ao })   for each texel worn: its place, normal, piece, shade, distance to an outer edge
//   const rgb = paint(texels, (t) => [r, g, b])     the picture, its colours run out over the gaps between the islands
import { pathToFileURL, fileURLToPath } from "node:url";
export const K = await import(pathToFileURL(fileURLToPath(new URL("../../../SMAK/src/index.mjs", import.meta.url))).href);
const { sub, add, mul, dot, cross, unit } = K.solids;
const P = (c) => c.p ?? c;

/** The pieces' islands packed on a square picture, as many texels a unit as fit. */
export function lay(pieces, { size = 512, from = 16, margin = 2, fold = 70 } = {}) {
  let last;
  for (let density = from; density > 0.5; density *= 0.96) {
    try {
      const l = K.unwrap(pieces, { density, width: size, rows: size, margin, fold, pow2: false });
      if (l.height <= size) return { ...l, height: size, size };
    } catch (e) { last = e; /* it did not fit: thinner */ }
  }
  throw new Error(`lay: the pieces do not fit (${last?.message})`);
}

// ---- a value noise in space, and its sum over octaves
const hash = (x, y, z, s) => {
  let h = Math.imul(x, 73856093) ^ Math.imul(y, 19349663) ^ Math.imul(z, 83492791) ^ Math.imul(s, 1640531527);
  h = Math.imul(h ^ (h >>> 13), 1274126177);
  return ((h ^ (h >>> 16)) >>> 0) / 4294967296;
};
export function noise3(p, k = 1, s = 0) {
  const x = p[0] * k, y = p[1] * k, z = p[2] * k;
  const i = Math.floor(x), j = Math.floor(y), l = Math.floor(z);
  const f = (t) => t * t * (3 - 2 * t);
  const u = f(x - i), v = f(y - j), w = f(z - l);
  let out = 0;
  for (let a = 0; a < 2; a++) for (let b = 0; b < 2; b++) for (let c = 0; c < 2; c++)
    out += (a ? u : 1 - u) * (b ? v : 1 - v) * (c ? w : 1 - w) * hash(i + a, j + b, l + c, s);
  return out;
}
export function fbm3(p, k = 1, s = 0, oct = 3) {
  let out = 0, amp = 1, tot = 0;
  for (let o = 0; o < oct; o++) { out += amp * noise3(p, k, s + o * 17); tot += amp; amp *= 0.5; k *= 2.07; }
  return out / tot;
}
export const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * Math.min(1, Math.max(0, t)));
export const times = (a, k) => a.map((v) => v * k);
export const ramp = (a, b, x) => { const t = Math.min(1, Math.max(0, (x - a) / (b - a))); return t * t * (3 - 2 * t); };

// ---- rays against the triangles, for the shade
function tree(tris) {
  const boxOf = (list) => {
    const mn = [Infinity, Infinity, Infinity], mx = [-Infinity, -Infinity, -Infinity];
    for (const t of list) for (const p of t) for (let a = 0; a < 3; a++) { if (p[a] < mn[a]) mn[a] = p[a]; if (p[a] > mx[a]) mx[a] = p[a]; }
    return { mn, mx };
  };
  const make = (list) => {
    const b = boxOf(list);
    if (list.length <= 4) return { ...b, list: list.map((t) => ({ a: t[0], u: sub(t[1], t[0]), v: sub(t[2], t[0]) })) };
    const ext = [0, 1, 2].map((a) => b.mx[a] - b.mn[a]), ax = ext.indexOf(Math.max(...ext));
    const sorted = [...list].sort((p, q) => p[0][ax] + p[1][ax] + p[2][ax] - q[0][ax] - q[1][ax] - q[2][ax]);
    const m = sorted.length >> 1;
    return { ...b, l: make(sorted.slice(0, m)), r: make(sorted.slice(m)) };
  };
  return make(tris);
}
function near(node, o, d, far) {
  const stack = [node];
  let best = far;
  while (stack.length) {
    const n = stack.pop();
    let t0 = 0, t1 = best;
    for (let a = 0; a < 3; a++) {
      const inv = 1 / (d[a] || 1e-12);
      let x = (n.mn[a] - o[a]) * inv, y = (n.mx[a] - o[a]) * inv;
      if (x > y) { const z = x; x = y; y = z; }
      if (x > t0) t0 = x;
      if (y < t1) t1 = y;
    }
    if (t0 > t1) continue;
    if (!n.list) { stack.push(n.l, n.r); continue; }
    for (const { a, u, v } of n.list) {
      const px = d[1] * v[2] - d[2] * v[1], py = d[2] * v[0] - d[0] * v[2], pz = d[0] * v[1] - d[1] * v[0];
      const det = u[0] * px + u[1] * py + u[2] * pz;
      if (Math.abs(det) < 1e-10) continue;
      const k = 1 / det, sx = o[0] - a[0], sy = o[1] - a[1], sz = o[2] - a[2];
      const g = (sx * px + sy * py + sz * pz) * k;
      if (g < 0 || g > 1) continue;
      const qx = sy * u[2] - sz * u[1], qy = sz * u[0] - sx * u[2], qz = sx * u[1] - sy * u[0];
      const h = (d[0] * qx + d[1] * qy + d[2] * qz) * k;
      if (h < 0 || g + h > 1) continue;
      const t = (v[0] * qx + v[1] * qy + v[2] * qz) * k;
      if (t > 0 && t < best) best = t;
    }
  }
  return best;
}

/** Each triangle's outer (convex) edges, folded more than `least` degrees: where paint wears off first. */
function outerEdges(tris, least = 28) {
  const key = (p) => p.map((v) => Math.round(v * 200)).join(",");
  const at = new Map();
  const n = tris.map((t) => unit(cross(sub(t[1], t[0]), sub(t[2], t[0]))));
  tris.forEach((t, i) => { for (let e = 0; e < 3; e++) { const a = key(t[e]), b = key(t[(e + 1) % 3]), k = a < b ? a + "|" + b : b + "|" + a; if (!at.has(k)) at.set(k, []); at.get(k).push([i, e]); } });
  const out = tris.map(() => []);
  for (const list of at.values()) {
    for (const [i, e] of list) {
      const other = list.find(([j]) => j !== i);
      const t = tris[i];
      if (!other) { out[i].push([t[e], t[(e + 1) % 3]]); continue; }
      const j = other[0];
      if (dot(n[i], n[j]) > Math.cos((least * Math.PI) / 180)) continue;
      const far = tris[j].find((p) => Math.abs(dot(sub(p, t[0]), n[i])) > 1e-3);
      if (far && dot(sub(far, t[0]), n[i]) < 0) out[i].push([t[e], t[(e + 1) % 3]]);
    }
  }
  return { out, n };
}
const toLine = (p, [a, b]) => { const d = sub(b, a), t = Math.min(1, Math.max(0, dot(sub(p, a), d) / (dot(d, d) || 1))); return Math.hypot(...sub(p, add(a, mul(d, t)))); };

/** The texels the pieces wear. `reach`: how far (units) a neighbour's shade falls; `rays` a texel; `solid`: more triangles that shade. */
export function sample(pieces, layout, { reach = 5, rays = 20, solid = [] } = {}) {
  const { size } = layout;
  const lists = pieces.map((q) => q.tris.map((t) => t.map(P)));
  const bvh = rays ? tree([...lists.flat(), ...solid]) : null;
  const golden = Math.PI * (3 - Math.sqrt(5));
  const texels = [];
  const owner = new Int32Array(size * size).fill(-1);
  pieces.forEach((piece, k) => {
    if (!layout.pieces[k].primary) return;
    const { out: edges, n: normals } = outerEdges(lists[k]);
    const flat = lists[k].flat();
    const box = { mn: [0, 1, 2].map((a) => Math.min(...flat.map((p) => p[a]))), mx: [0, 1, 2].map((a) => Math.max(...flat.map((p) => p[a]))) };
    lists[k].forEach((t, i) => {
      const [A, B, C] = layout.pieces[k].uv[i];
      const den = (B[1] - C[1]) * (A[0] - C[0]) + (C[0] - B[0]) * (A[1] - C[1]);
      if (Math.abs(den) < 1e-9) return;
      const x0 = Math.max(0, Math.floor(Math.min(A[0], B[0], C[0])) - 1), x1 = Math.min(size - 1, Math.ceil(Math.max(A[0], B[0], C[0])));
      const y0 = Math.max(0, Math.floor(Math.min(A[1], B[1], C[1])) - 1), y1 = Math.min(size - 1, Math.ceil(Math.max(A[1], B[1], C[1])));
      for (let y = y0; y <= y1; y++) for (let x = x0; x <= x1; x++) {
        const gx = x + 0.5, gy = y + 0.5;
        const w0 = ((B[1] - C[1]) * (gx - C[0]) + (C[0] - B[0]) * (gy - C[1])) / den;
        const w1 = ((C[1] - A[1]) * (gx - C[0]) + (A[0] - C[0]) * (gy - C[1])) / den;
        const w2 = 1 - w0 - w1;
        if (w0 < -1e-3 || w1 < -1e-3 || w2 < -1e-3) continue;
        const at = y * size + x;
        if (owner[at] >= 0) continue;
        owner[at] = texels.length;
        const p = [0, 1, 2].map((a) => w0 * t[0][a] + w1 * t[1][a] + w2 * t[2][a]);
        texels.push({ at, x, y, p, n: normals[i], piece, k, box, edge: Math.min(9, ...edges[i].map((l) => toLine(p, l))), ao: 1 });
      }
    });
  });
  if (rays) {
    for (const t of texels) {
      const n = t.n, h = Math.abs(n[2]) < 0.9 ? [0, 0, 1] : [1, 0, 0], u = unit(cross(n, h)), v = cross(n, u);
      const o = add(t.p, mul(n, 0.03));
      const turn = hash(t.x, t.y, 0, 5) * 6.283;
      let open = 0;
      for (let r = 0; r < rays; r++) {
        const q = (r + 0.5) / rays, s = Math.sqrt(q), c = Math.sqrt(1 - q), a = r * golden + turn;
        const d = add(add(mul(u, s * Math.cos(a)), mul(v, s * Math.sin(a))), mul(n, c));
        const hit = near(bvh, o, d, reach);
        open += hit >= reach ? 1 : (hit / reach) ** 0.7;
      }
      t.ao = open / rays;
    }
    // the shade smoothed over its own neighbours
    const soft = texels.map((t) => {
      let s = 0, w = 0;
      for (let dy = -2; dy <= 2; dy++) for (let dx = -2; dx <= 2; dx++) {
        const X = t.x + dx, Y = t.y + dy;
        if (X < 0 || Y < 0 || X >= size || Y >= size) continue;
        const o = texels[owner[Y * size + X]];
        if (!o || o.k !== t.k || dot(o.n, t.n) < 0.8) continue;
        s += o.ao; w++;
      }
      return s / w;
    });
    texels.forEach((t, i) => { t.ao = soft[i]; });
  }
  return { size, texels };
}

/** The picture: `fn(texel)` gives a colour 0 to 1; the gaps between the islands take their neighbours' colours. */
export function paint({ size, texels }, fn) {
  const col = new Float32Array(size * size * 3), full = new Uint8Array(size * size);
  for (const t of texels) { const c = fn(t); for (let a = 0; a < 3; a++) col[t.at * 3 + a] = Math.min(1, Math.max(0, c[a])); full[t.at] = 1; }
  for (let step = 0; step < 6; step++) {
    const more = [];
    for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
      if (full[y * size + x]) continue;
      let n = 0; const s = [0, 0, 0];
      for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
        const X = x + dx, Y = y + dy;
        if (X < 0 || Y < 0 || X >= size || Y >= size || !full[Y * size + X]) continue;
        n++; for (let a = 0; a < 3; a++) s[a] += col[(Y * size + X) * 3 + a];
      }
      if (n) more.push([y * size + x, s.map((v) => v / n)]);
    }
    for (const [i, s] of more) { full[i] = 1; col.set(s, i * 3); }
  }
  const rgb = new Uint8Array(size * size * 3);
  for (let i = 0; i < col.length; i++) rgb[i] = Math.round(col[i] * 255);
  return { width: size, height: size, rgb };
}
