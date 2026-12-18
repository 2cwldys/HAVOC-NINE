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

/** Writes the model: parts as meshes of their textures, the skin families, the check, the file. */
export function propMdl({ name, parts, textures, bodypart = "body" }) {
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
