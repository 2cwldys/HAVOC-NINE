// The shared part of the Strategy mode's props (HAVOC 9): the solids SMAK makes, the planar paint layout that puts them on a
// texture, the skin families, and the writer. Every prop script (barricades.mjs, node.mjs, beacon.mjs) uses these.
//
//   propMdl({ name, parts, textures })   -> the .mdl bytes, checked for the GoldSrc engine (warnings printed)
//
// parts      [{ tex: "<texture key>", tris: [[{ p: [x, y, z] }, ...], ...] }]   the triangles, as SMAK's solids give them
// textures   { "<texture key>": { file, flags, suffixes: ["", "_dmg", ...], paint(zone, A, B, level) -> [r, g, b] 0..1 } }
//            `suffixes` gives the name of the texture in each skin family (family 0 is the one the meshes wear; a texture
//            with one suffix is the same in every family). `flags` are studio.h's (4: fullbright).
//
// The layout. Every face takes the zone of its dominant normal axis: "x" faces (ends, seen down x) are painted by (y, z), "y"
// faces (sides) by (x, z), "z" faces (tops, bottoms) by (x, y). One texel is the same size on every axis (`texel`, set so the whole
// model fits its zone), so a painted pattern keeps its real proportions. The paint is a function of the world position on the
// surface's own axes, so faces that share a zone share a paint, and a seam between two faces is not drawn.
import { existsSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
export const ROOT = join(HERE, "../../..");
export const OUT = join(HERE, "../ts/models/h9/strategy");
// SMAK: the SMAK_DIR variable, else the repository's SMAK submodule (empty until `git submodule update --init SMAK`), else the
// standalone checkout at C:\GITStorage\smak
const SMAK_DIR = [process.env.SMAK_DIR, join(ROOT, "SMAK"), "C:/GITStorage/smak"].find((p) => p && existsSync(join(p, "src/index.mjs")));
if (!SMAK_DIR) throw new Error("SMAK not found: set SMAK_DIR, or initialise the SMAK submodule");
const K = await import(pathToFileURL(join(SMAK_DIR, "src/index.mjs")).href);
export const S = K.solids;
export { K };
export const { buildMdl, indexed, check, workshop: W } = K;

export const ATLAS = 256;
const ZONE_PX = 128;
const AX = ["x", "y", "z"];
/** The two world axes a zone is painted by: [a, b] index into [x, y, z]. */
const PAIR = { x: [1, 2], y: [0, 2], z: [0, 1] };
const ZONE = {
  x: { x: 0, y: 0 },
  y: { x: ZONE_PX, y: 0 },
  z: { x: 0, y: ZONE_PX },
};

// ---- geometry: boxes and the rest, all from SMAK's solids (convex, facing out)
/** An axis-aligned block from (x0, y0, z0) to (x1, y1, z1), its bottom at z0. `bevel` cuts its top's edges. */
export const block = (x0, x1, y0, y1, z0, z1, o = {}) =>
  S.box(S.place([(x0 + x1) / 2, (y0 + y1) / 2, z0], [0, 0, 1], [1, 0, 0]), x1 - x0, y1 - y0, z1 - z0, { foot: true, ...o });
/** A box along p0 -> p1, w across and d deep (SMAK's beam). */
export const bar = (p0, p1, w, d, o = {}) => S.beam(p0, p1, w, d, [0, 0, 1], o);
/** Triangles of solids, as [[{ p }]] (uv comes later, from the layout). */
export const trisOf = (solids) => solids.flatMap((s) => S.trisOf(s)).map((t) => t.map((c) => ({ p: c.p })));

// ---- the layout of a model's paint
const dominant = (n) => {
  const a = n.map(Math.abs);
  return a[0] >= a[1] && a[0] >= a[2] ? 0 : a[1] >= a[2] ? 1 : 2;
};
const normalOf = (t) => {
  const u = [0, 1, 2].map((k) => t[1].p[k] - t[0].p[k]), v = [0, 1, 2].map((k) => t[2].p[k] - t[0].p[k]);
  return [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
};
/** The model's extents and the texel size (world units a texel) that fits its largest face pair in its zone. */
export function layoutOf(tris) {
  const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity];
  for (const t of tris) for (const c of t) for (let k = 0; k < 3; k++) { lo[k] = Math.min(lo[k], c.p[k]); hi[k] = Math.max(hi[k], c.p[k]); } // prettier-ignore
  let texel = 0;
  for (const k of [0, 1, 2]) {
    const [a, b] = PAIR[AX[k]];
    texel = Math.max(texel, (hi[a] - lo[a]) / (ZONE_PX - 4), (hi[b] - lo[b]) / (ZONE_PX - 4));
  }
  return { lo, hi, texel };
}
/** The texture coordinates of a corner: from its face's zone, in pixels over the atlas size. */
export function uvOf(L, p, n) {
  const axis = AX[dominant(n)];
  const [a, b] = PAIR[axis], z = ZONE[axis];
  return [(z.x + 2 + (p[a] - L.lo[a]) / L.texel) / ATLAS, (z.y + 2 + (p[b] - L.lo[b]) / L.texel) / ATLAS];
}
/** A triangle with its corners' texture coordinates. */
const withUV = (L, t) => {
  const n = normalOf(t);
  return t.map((c) => ({ p: c.p, uv: uvOf(L, c.p, n) }));
};

/** Paints one texture's atlas: each zone's pixels, from the world position they stand for. */
function paintAtlas(L, paint, level) {
  const rgb = new Uint8Array(ATLAS * ATLAS * 3);
  for (const axis of ["x", "y", "z"]) {
    const [a, b] = PAIR[axis], z = ZONE[axis];
    const nA = Math.min(ZONE_PX - 4, Math.ceil((L.hi[a] - L.lo[a]) / L.texel) + 4);
    const nB = Math.min(ZONE_PX - 4, Math.ceil((L.hi[b] - L.lo[b]) / L.texel) + 4);
    for (let j = 0; j < nB; j++)
      for (let i = 0; i < nA; i++) {
        const A = L.lo[a] + (i + 0.5) * L.texel, B = L.lo[b] + (j + 0.5) * L.texel;
        const c = paint(axis, A, B, level);
        const px = z.x + 2 + i, py = z.y + 2 + j, at = (py * ATLAS + px) * 3;
        for (let k = 0; k < 3; k++) rgb[at + k] = Math.max(0, Math.min(255, Math.round(c[k] * 255)));
      }
  }
  return { width: ATLAS, height: ATLAS, rgb };
}

// ---- the packed layout (layout: "packed", the buildings'): each texture laid out on its own triangles, in six zones, one for
// each way a face looks (+x, -x, +y, -y, +z, -z), packed into its atlas (`size` square, 256 by default) at the finest texel that
// fits. So a texture worn by a small part is painted finely, the front of a wall is painted apart from its back, and a roof's
// underside apart from its top. The paint is told the way as a fifth argument: paint(axis, A, B, level, sign), sign +1 or -1.
// A zone's `weights` scale its texel (the default gives the undersides, which nobody sees, a quarter of the detail).
const DIRS = [["x", 1], ["x", -1], ["y", 1], ["y", -1], ["z", 1], ["z", -1]];
const PAD = 2;
const dirOf = (n) => {
  const k = dominant(n);
  return 2 * k + (n[k] >= 0 ? 0 : 1);
};
/** Shelf-packs rectangles [w, h] (pixels, padding in) into a square of `size`: their corners, or null if they do not fit. */
function shelf(rects, size) {
  const order = rects.map((r, i) => i).filter((i) => rects[i]).sort((i, j) => rects[j][1] - rects[i][1]);
  const at = [];
  let x = 0, y = 0, row = 0;
  for (const i of order) {
    const [w, h] = rects[i];
    if (w > size) return null;
    if (x + w > size) { x = 0; y += row; row = 0; } // prettier-ignore
    if (y + h > size) return null;
    at[i] = [x, y];
    x += w;
    row = Math.max(row, h);
  }
  return at;
}
export function packedLayout(tris, size = ATLAS, weights = [1, 1, 1, 1, 1, 0.25]) {
  const lo = DIRS.map(() => [Infinity, Infinity]), hi = DIRS.map(() => [-Infinity, -Infinity]);
  for (const t of tris) {
    const d = dirOf(normalOf(t)), [a, b] = PAIR[DIRS[d][0]];
    for (const c of t) {
      lo[d][0] = Math.min(lo[d][0], c.p[a]); lo[d][1] = Math.min(lo[d][1], c.p[b]); // prettier-ignore
      hi[d][0] = Math.max(hi[d][0], c.p[a]); hi[d][1] = Math.max(hi[d][1], c.p[b]); // prettier-ignore
    }
  }
  const used = DIRS.map((_, d) => lo[d][0] <= hi[d][0]);
  const rectsAt = (texel) => DIRS.map((_, d) => used[d] ? [0, 1].map((k) => Math.ceil((hi[d][k] - lo[d][k]) / (texel / weights[d]) + 0.5) + 2 * PAD) : null); // prettier-ignore
  // the finest texel that fits: a bisection on its size
  let fine = 1e-3, coarse = 1;
  while (!shelf(rectsAt(coarse), size)) if ((coarse *= 2) > 1e7) throw new Error(`packedLayout: the zones do not fit a ${size} atlas`);
  for (let i = 0; i < 40; i++) {
    const mid = (fine + coarse) / 2;
    if (shelf(rectsAt(mid), size)) coarse = mid;
    else fine = mid;
  }
  const texel = coarse, rects = rectsAt(texel), at = shelf(rects, size);
  const zones = DIRS.map((dir, d) => used[d] ? { axis: dir[0], sign: dir[1], lo: lo[d], texel: texel / weights[d], x: at[d][0], y: at[d][1], w: rects[d][0], h: rects[d][1] } : null); // prettier-ignore
  return { size, zones, texel };
}
const packedUV = (P, p, n) => {
  const z = P.zones[dirOf(n)], [a, b] = PAIR[z.axis];
  return [(z.x + PAD + 0.5 + (p[a] - z.lo[0]) / z.texel) / P.size, (z.y + PAD + 0.5 + (p[b] - z.lo[1]) / z.texel) / P.size];
};
function paintPacked(P, paint, level) {
  const S2 = P.size, rgb = new Uint8Array(S2 * S2 * 3);
  for (const z of P.zones) {
    if (!z) continue;
    for (let j = 0; j < z.h; j++)
      for (let i = 0; i < z.w; i++) {
        // the padding repeats the zone's edge, so a filtered texel at a face's border does not take another zone's colour
        const ii = Math.min(Math.max(i - PAD, 0), z.w - 2 * PAD - 1), jj = Math.min(Math.max(j - PAD, 0), z.h - 2 * PAD - 1);
        const A = z.lo[0] + ii * z.texel, B = z.lo[1] + jj * z.texel;
        const c = paint(z.axis, A, B, level, z.sign);
        const at = ((z.y + j) * S2 + z.x + i) * 3;
        for (let k = 0; k < 3; k++) rgb[at + k] = Math.max(0, Math.min(255, Math.round(c[k] * 255)));
      }
  }
  return { width: S2, height: S2, rgb };
}

/** Writes the model: parts as meshes of their textures, the skin families, the check, the file. */
export function propMdl({ name, parts, textures, bodypart = "body", layout = "shared", given, extra }) {
  if (layout === "packed") return packedMdl({ name, parts, textures, bodypart, given, extra });
  const all = parts.flatMap((p) => p.tris);
  const L = layoutOf(all);
  const families = Math.max(...Object.values(textures).map((t) => t.suffixes.length));
  const worn = {};
  const familyTex = Array.from({ length: families }, () => ({}));
  for (const [key, t] of Object.entries(textures))
    for (let f = 0; f < families; f++) {
      if (f > 0 && t.suffixes[f] === undefined) continue; // the same in every family: no paint of its own
      const file = `${t.file}${t.suffixes[f] ?? ""}.bmp`;
      const tex = { ...indexed(paintAtlas(L, (axis, A, B) => t.paint(axis, A, B, f), f), file), flags: t.flags ?? 0 };
      if (f === 0) worn[key] = tex;
      else familyTex[f] = { ...familyTex[f], [`${t.file}.bmp`]: tex };
    }
  const meshes = Object.keys(textures).map((key) => ({
    texture: worn[key],
    tris: parts.filter((p) => p.tex === key).flatMap((p) => p.tris.map((t) => withUV(L, t))),
  }));
  const skins = families > 1 ? familyTex.slice(1) : undefined;
  const mdl = buildMdl({
    name: `${name}.mdl`,
    bodyparts: [{ name: bodypart, models: [{ name, meshes: meshes.filter((m) => m.tris.length) }] }],
    skins,
    smooth: 40,
    quiet: true,
  });
  const report = check(mdl, "goldsrc");
  const warnings = [...report.warnings, ...report.errors.map((e) => `ERROR ${e}`)];
  const size = [0, 1, 2].map((k) => L.hi[k] - L.lo[k]);
  return { mdl, size, triangles: all.length, families, warnings, report };
}

/** propMdl with the packed layout: each texture's own atlas (its `size`, 256 by default), from its own triangles. Beside those:
 *  `given` { key: [texture, ...] } finished textures by skin family (a hole in the list: the first one), and `extra`, more bodyparts
 *  [{ name, models: [{ name, meshes: [{ tex: a given key, tris with their uv }] }] }]; a part may wear a given texture too. */
function packedMdl({ name, parts, textures, bodypart, given = {}, extra = [] }) {
  const all = parts.flatMap((p) => p.tris);
  const L = layoutOf(all);
  const families = Math.max(...Object.values(textures).map((t) => t.suffixes.length));
  const worn = {}, P = {};
  const familyTex = Array.from({ length: families }, () => ({}));
  for (const [key, t] of Object.entries(textures)) {
    const tris = parts.filter((p) => p.tex === key).flatMap((p) => p.tris);
    if (!tris.length) continue;
    P[key] = packedLayout(tris, t.size ?? ATLAS, t.weights);
    for (let f = 0; f < families; f++) {
      if (f > 0 && t.suffixes[f] === undefined) continue;
      const file = `${t.file}${t.suffixes[f] ?? ""}.bmp`;
      const tex = { ...indexed(paintPacked(P[key], (axis, A, B, level, sign) => t.paint(axis, A, B, f, sign), f), file), flags: t.flags ?? 0 };
      if (f === 0) worn[key] = tex;
      else familyTex[f] = { ...familyTex[f], [`${t.file}.bmp`]: tex };
    }
  }
  const meshes = Object.keys(P).map((key) => ({
    texture: worn[key],
    tris: parts.filter((p) => p.tex === key).flatMap((p) => p.tris.map((t) => {
      const n = normalOf(t);
      return t.map((c) => ({ p: c.p, uv: packedUV(P[key], c.p, n) }));
    })),
  }));
  for (const list of Object.values(given)) list.forEach((t, f) => { if (f && t) familyTex[f] = { ...familyTex[f], [list[0].name]: t }; }); // prettier-ignore
  for (const p of parts) if (given[p.tex]) meshes.push({ texture: given[p.tex][0], tris: p.tris });
  const mdl = buildMdl({
    name: `${name}.mdl`,
    bodyparts: [{ name: bodypart, models: [{ name, meshes }] }, ...extra.map((b) => ({ name: b.name, models: b.models.map((m) => ({ name: m.name, meshes: m.meshes.map((x) => ({ texture: given[x.tex][0], tris: x.tris })) })) }))],
    skins: families > 1 ? familyTex.slice(1) : undefined,
    smooth: 40,
    quiet: true,
  });
  const report = check(mdl, "goldsrc");
  const warnings = [...report.warnings, ...report.errors.map((e) => `ERROR ${e}`)];
  const size = [0, 1, 2].map((k) => L.hi[k] - L.lo[k]);
  const textureCount = Object.keys(P).reduce((s, k) => s + 1 + Math.max(0, textures[k].suffixes.length - 1), 0);
  return { mdl, size, triangles: all.length, families, warnings, report, textureCount };
}

/** Writes the built model into the strategy folder, and prints what the check said. */
export function writeProp(prop, file) {
  mkdirSync(OUT, { recursive: true });
  const path = join(OUT, file);
  writeFileSync(path, prop.mdl);
  const sz = prop.size.map((v) => v.toFixed(1)).join(" x ");
  console.log(`${file}: ${sz} units, ${prop.triangles} triangles, ${prop.families} skin families, ${prop.mdl.length} bytes`);
  for (const w of prop.warnings) console.log(`  ${w}`);
  return path;
}
