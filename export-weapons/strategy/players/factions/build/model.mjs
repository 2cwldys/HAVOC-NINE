// The shapes and textures of build/*.py on The Specialists' skeleton:   node model.mjs hel_assault [more ...]  -> ../new/<name>/<name>.mdl  (worn.mjs makes the worn ones)
// From RepuHeavy's file come the bones, the 171 sequences with their events and blends, the hit boxes, the attachments and the four bone
// controllers; no triangle and no texture of it. Three small bones are added after the last, all children of the neck (Collo), so that the
// game's code, which knows arms, legs and spine by the skeleton's shape, finds them as before:
//   pad_l, pad_r   the shoulder plates: at the shoulder's joint, turned halfway between the collar bone and the upper arm
//   pack           what is carried on the back: turned halfway between the two bones of the upper spine, so that it lies on the back when he bends
import { readFileSync, writeFileSync, mkdirSync } from "node:fs"; import { join } from "node:path";
const HERE = import.meta.dirname, ROOT = join(HERE, "../../../../.."), SRC = join(HERE, "../source"), NEW = join(HERE, "../new");
const K = await import("../../../../../SMAK/src/index.mjs"), A = K.animate, { mul34, inverse34, apply34 } = K;
const S = readFileSync(join(ROOT, "H9XASH/ts/models/player/RepuHeavy/RepuHeavy.mdl")), bones = K.bones(S).map(({ name, parent, pos, rot }) => ({ name, parent, pos, rot })), N = bones.length, by = (n) => bones.findIndex((b) => b.name === "Bip01 " + n), parents = bones.map((b) => b.parent);
const rest = K.boneMatrices(bones), inv = rest.map(inverse34), rotOf = (m) => m.map((r) => r.slice(0, 3)), qOf = (m) => A.qofMatrix(rotOf(m)), at = (m) => m.map((r) => r[3]), NECK = by("Collo");
const matOf = ([w, x, y, z]) => [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]];
const motion = (q, p, to) => matOf(q).map((r, i) => [...r, to[i] - (r[0] * p[0] + r[1] * p[1] + r[2] * p[2])]), mean = (a, b, t = 0.5) => a.map((v, i) => v + (b[i] - v) * t);
const PACKAT = [0.23, 4.4, 53], EXTRA = [
  { name: "pad_l", p: at(rest[by("SX Braccio superiore")]), a: by("SX Clavicola"), b: by("SX Braccio superiore"), t: 0.45 },
  { name: "pad_r", p: at(rest[by("DX Braccio superiore")]), a: by("DX Clavicola"), b: by("DX Braccio superiore"), t: 0.45 },
  { name: "pack", p: PACKAT, a: by("Dorso2"), b: by("Dorso3"), t: 0.4 }];
for (const e of EXTRA) { e.rest = [[1, 0, 0, e.p[0]], [0, 1, 0, e.p[1]], [0, 0, 1, e.p[2]]]; const m = mul34(inv[NECK], e.rest); e.own = m; bones.push({ name: e.name, parent: NECK, pos: at(m), rot: A.anglesOf(A.qofMatrix(rotOf(m))) }); }
const near = (a, last) => { while (a - last > Math.PI) a -= 2 * Math.PI; while (a - last < -Math.PI) a += 2 * Math.PI; return a; };
const more = (frames) => {
  const last = EXTRA.map((_, i) => bones[N + i].rot.slice());
  return frames.map((f) => { const M = K.poseOfValues(f, parents), up = inverse34(M[NECK]); return [...f, ...EXTRA.map((e, i) => {
    const X = mul34(M[e.a], inv[e.a]), Y = mul34(M[e.b], inv[e.b]), T = motion(A.qslerp(qOf(X), qOf(Y), e.t), e.p, mean(apply34(X, e.p), apply34(Y, e.p), e.t)), m = mul34(up, mul34(T, e.rest));
    last[i] = A.anglesOf(A.qofMatrix(rotOf(m))).map((v, k) => near(v, last[i][k])); return [...at(m), ...last[i]]; })]; });
};
const sequences = K.sequences(S).map((s, i) => { const b = Array.from({ length: s.blends }, (_, k) => more(K.readSequence(S, i, k).frames)); return { name: s.name, fps: s.fps, loops: s.loops, flags: s.flags, activity: s.activity, actweight: s.actweight, movement: s.movement, motiontype: s.motiontype, bbmin: s.bbmin, bbmax: s.bbmax, blendtype: s.blendtype, blendstart: s.blendstart, blendend: s.blendend, events: K.events(S, i), frames: b[0], ...(s.blends > 1 ? { blendFrames: b.slice(1) } : {}) }; });
const names = K.readMdl(S).bones, controllers = K.boneControllers(S).map((c) => ({ ...c, bone: names[c.bone] })), MATERIAL = { hel: "plastic", vrd: "cloth" }; // the new renderer tells the material by a word in the texture's name
/** The model of source/<from>.json and .png. out: its name; without: numbers of triangles to leave out (a plate that is gone); picture: { width, height, rgb } in place of the .png */
export function build(from, { out = from, without, picture } = {}) {
  const J = JSON.parse(readFileSync(join(SRC, `${from}.json`), "utf8")), dark = new Set(J.inner), soft = new Set(J.soft), tris = J.tris.map((t, i) => t.map((c) => [...c, dark.has(i), soft.has(i)])).filter((_, i) => !without?.has(i)), p = K.unpng(readFileSync(join(SRC, `${from}.png`))), n = p.width * p.height, step = p.rgba.length / n, rgb = new Uint8Array(n * 3);
  for (let i = 0; i < n; i++) for (let k = 0; k < 3; k++) rgb[i * 3 + k] = p.rgba[i * step + k];
  const up = ([a, b, c]) => (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) > 0;
  const texture = { ...K.indexed(picture ?? { width: p.width, height: p.height, rgb }, `${from}_${MATERIAL[from.slice(0, 3)]}.bmp`), flags: 0 }, meshes = [{ texture, tris: tris.map((c) => c.map(([x, y, z, u, v, bone, inside, round]) => ({ p: [x, y, z], uv: [u, v], bone, ...(inside ? { group: 1, n: [0, 0, up(c) ? 1 : -1] } : round ? { group: 2, smooth: 100 } : {}) }))) }];    // the inside of a part: one normal upward and one downward for all of it (a submodel holds 2048)
  let mdl, smooth; for (smooth of [58, 64, 70, 78, 84]) { mdl = K.setBoneControllers(K.buildMdl({ name: `${out}.mdl`, bones, sequences, bodyparts: [{ name: "body", models: [{ name: from, meshes }] }], hitboxes: K.hitboxes(S), attachments: K.attachments(S), smooth, ownNormals: true, eyes: [0, 0, 0], min: [0, 0, 0], max: [0, 0, 0], bbmin: [0, 0, 0], bbmax: [0, 0, 0] }), controllers); if (K.readMdl(mdl).bodyparts.length === 1) break; } // a submodel holds 2048 normals: rounder edges rather than a second mesh
  return { mdl, smooth, J };
}
/** Written and looked at: sizes, the check of SMAK, and whether every bone still moves as in RepuHeavy */
export function save(name, { mdl, smooth }) {
  mkdirSync(join(NEW, name), { recursive: true }); writeFileSync(join(NEW, name, `${name}.mdl`), mdl);
  const m = K.readMdl(mdl), rep = K.check(mdl, "goldsrc"); let far = 0; for (let i = 0; i < sequences.length; i += 7) for (let f = 0; f < sequences[i].frames.length; f += 5) { const a = K.poseAt(S, i, f), b = K.poseAt(mdl, i, f); for (let j = 0; j < N; j++) for (let r = 0; r < 3; r++) far = Math.max(far, Math.abs(a[j][r][3] - b[j][r][3])); }
  console.log(name, mdl.length, "bytes,", m.bones.length, "bones,", m.bodyparts.map((b) => `${b.models[0].numverts} points, ${b.models[0].meshes.reduce((s, x) => s + x.numtris, 0)} triangles, ${b.models[0].meshes.length} mesh`).join("; "), "| smooth", smooth, "| controllers", K.boneControllers(mdl).length, "| bones off by at most", far.toFixed(4)); console.log(rep.errors, rep.warnings);
}
if (process.argv[1] === import.meta.filename) for (const name of process.argv.slice(2)) save(name, build(name));
