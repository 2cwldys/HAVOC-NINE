// The Softsuit player model, step 2 of 2: source/mesh.json and source/tex_*.png (shape.py) on The Specialists' skeleton.
//   node model.mjs [out.mdl] [skeleton.mdl]        default ../new/softsuit/softsuit.mdl, the skeleton of RepuHeavy
// From the skeleton's file come the bones, the 171 sequences with their events and blends, the hit boxes and the attachments; no triangle and
// no texture of it. Eleven bones are added after the last, hose1..hose9 on the upper spine: in every frame each turns part of the way with
// the head (1/10 to 9/10), so that the hose between mask and tank bends and does not tear;
// hem1 and hem2 on the pelvis carry the tunic's hem between the legs.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs"; import { join, dirname } from "node:path";
const HERE = import.meta.dirname, ROOT = join(HERE, "../../.."), SRC = join(HERE, "../source"), OUT = process.argv[2] ?? join(HERE, "../new/softsuit/softsuit.mdl");
const K = await import("../../../SMAK/src/index.mjs"), A = K.animate; const { heavyLock } = await import("../../../export-map/heavy.mjs"); heavyLock("softsuit model");
const S = readFileSync(process.argv[3] ?? join(ROOT, "H9XASH/ts/models/player/RepuHeavy/RepuHeavy.mdl")), mesh = JSON.parse(readFileSync(join(SRC, "mesh.json"), "utf8"));
const bones = K.bones(S).map(({ name, parent, pos, rot }) => ({ name, parent, pos, rot })), N = bones.length, by = (n) => bones.findIndex((b) => b.name === n), D3 = by("Bip01 Dorso3"), HEAD = by("Bip01 Testa"), parents = [...bones.map((b) => b.parent)];

// the hose's bones: at rest with the upper spine's axes, at the neck's joint
const { mul34, inverse34, apply34 } = K, rest = K.boneMatrices(bones), pivot = apply34(inverse34(rest[D3]), mesh.pivot), relRest = mul34(inverse34(rest[D3]), rest[HEAD]), back = inverse34(relRest);
const HOSE = [1, 2, 3, 4, 5, 6, 7, 8, 9], PARTS = HOSE.length + 1;
for (const k of HOSE) bones.push({ name: `hose${k}`, parent: D3, pos: pivot, rot: [0, 0, 0] });
// the tunic's hem between the legs, before and behind: turns part of the way with the two thighs' middle, so that it lifts in a crouch
const HIP = by("Bip01 Bacino"), THIGHS = [by("Bip01 SX Coscia"), by("Bip01 DX Coscia")], hemAt = apply34(inverse34(rest[HIP]), mesh.hem), HEM = [0.85, 0.35];
const thighRest = THIGHS.map((t) => inverse34(mul34(inverse34(rest[HIP]), rest[t])));
HEM.forEach((_, k) => bones.push({ name: `hem${k + 1}`, parent: HIP, pos: hemAt, rot: [0, 0, 0] }));
const near = (a, last) => { while (a - last > Math.PI) a -= 2 * Math.PI; while (a - last < -Math.PI) a += 2 * Math.PI; return a; };
const hosed = (frames) => {
  let last = [...HOSE, ...HEM].map(() => [0, 0, 0]);
  return frames.map((f) => {
    const M = K.poseOfValues(f, parents), moved = mul34(mul34(inverse34(M[D3]), M[HEAD]), back); // what the head does to a point of the spine's space
    const q = A.qofMatrix(moved.map((r) => r.slice(0, 3))), at = apply34(moved, pivot);
    const [ql, qr] = THIGHS.map((t, k) => A.qofMatrix(mul34(mul34(inverse34(M[HIP]), M[t]), thighRest[k]).map((r) => r.slice(0, 3)))), mid = A.qslerp(ql, qr, 0.5);
    const hem = HEM.map((w, k) => { const e = A.anglesOf(A.qslerp([1, 0, 0, 0], mid, w)).map((v, i) => near(v, last[HOSE.length + k][i])); last[HOSE.length + k] = e; return [...hemAt, ...e]; });
    return [...f, ...HOSE.map((k) => { const e = A.anglesOf(A.qslerp([1, 0, 0, 0], q, k / PARTS)).map((v, i) => near(v, last[k - 1][i])); last[k - 1] = e; return [...pivot.map((v, i) => v + ((at[i] - v) * k) / PARTS), ...e]; }), ...hem];
  });
};
const sequences = K.sequences(S).map((s, i) => {
  const blends = Array.from({ length: s.blends }, (_, b) => hosed(K.readSequence(S, i, b).frames));
  return { name: s.name, fps: s.fps, loops: s.loops, flags: s.flags, activity: s.activity, actweight: s.actweight, movement: s.movement, motiontype: s.motiontype, bbmin: s.bbmin, bbmax: s.bbmax, blendtype: s.blendtype, blendstart: s.blendstart, blendend: s.blendend, events: K.events(S, i), frames: blends[0], ...(s.blends > 1 ? { blendFrames: blends.slice(1) } : {}) };
});

const FLAGS = { soft_gloss: 2 | 4 | 32 }, meshes = [];
for (const [t] of new Map(mesh.tris.map(([n]) => [n, 1]))) {
  const p = K.unpng(readFileSync(join(SRC, `tex_${t}.png`))), rgb = new Uint8Array(p.width * p.height * 3), step = p.rgba.length / (p.width * p.height);
  for (let i = 0; i < p.width * p.height; i++) for (let k = 0; k < 3; k++) rgb[i * 3 + k] = p.rgba[i * step + k];
  meshes.push({ texture: { ...K.indexed({ width: p.width, height: p.height, rgb }, `${t}.bmp`), flags: FLAGS[t] ?? 0 }, tris: mesh.tris.filter(([n]) => n === t).map(([, c]) => c.map(([x, y, z, u, v, bone]) => ({ p: [x, y, z], uv: [u, v], bone }))) });
}
const mdl = K.buildMdl({ name: "softsuit.mdl", bones, sequences, bodyparts: [{ name: "body", models: [{ name: "softsuit", meshes }] }], hitboxes: K.hitboxes(S), attachments: K.attachments(S), smooth: 55, eyes: [0, 0, 0], min: [0, 0, 0], max: [0, 0, 0], bbmin: [0, 0, 0], bbmax: [0, 0, 0] });
mkdirSync(dirname(OUT), { recursive: true }); writeFileSync(OUT, mdl);
const m = K.readMdl(mdl), q = K.sequences(mdl); console.log(OUT, mdl.length, "bytes,", m.bones.length, "bones,", q.length, "sequences,", m.bodyparts.map((b) => `${b.models[0].numverts} points, ${b.models[0].meshes.reduce((s, x) => s + x.numtris, 0)} triangles`).join("; "));
// the skeleton's motion is the file's own: the largest distance of any of its bones in any frame
let far = 0; for (let i = 0; i < q.length; i++) for (let f = 0; f < q[i].frames; f++) { const a = K.poseAt(S, i, f), b = K.poseAt(mdl, i, f); for (let j = 0; j < N; j++) for (let r = 0; r < 3; r++) far = Math.max(far, Math.abs(a[j][r][3] - b[j][r][3])); }
console.log("largest difference of a bone's place in any frame:", far.toFixed(4));
const rep = K.check(mdl, "goldsrc"); console.log(rep.errors, rep.warnings);
