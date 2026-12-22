// The Softsuit player model, step 2 of 2: source/mesh.json and source/tex_*.png (shape.py) on The Specialists' skeleton.
//   node model.mjs [fem] [out.mdl]        ../new/softsuit/softsuit.mdl on RepuHeavy's skeleton; fem: ../new/softsuit_fem/softsuit_fem.mdl on
//   proletarian_fem_space's, with her own animations
// From the skeleton's file come the bones, the 171 sequences with their events and blends, the hit boxes and the attachments; no triangle and
// no texture of it. Twelve bones are added after the last: tank, which lies along the back and touches it in every frame; hose1..hose9, each
// part of the way from the tank to the head (1/10 to 9/10), so that the hose between them bends and does not tear;
// hem1 and hem2 on the pelvis carry the tunic's hem between the legs.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs"; import { join, dirname } from "node:path";
const HERE = import.meta.dirname, ROOT = join(HERE, "../../.."), SRC = join(HERE, "../source"), ARGS = process.argv.slice(2), FEM = ARGS[0] === "fem" && !!ARGS.shift(), NAME = FEM ? "softsuit_fem" : "softsuit", OUT = ARGS[0] ?? join(HERE, `../new/${NAME}/${NAME}.mdl`);
const K = await import("../../../SMAK/src/index.mjs"), A = K.animate; const { heavyLock } = await import("../../../export-map/heavy.mjs"); heavyLock("softsuit model");
const S = readFileSync(join(ROOT, "H9XASH/ts/models/player", FEM ? "proletarian_fem_space/proletarian_fem_space.mdl" : "RepuHeavy/RepuHeavy.mdl")), mesh = JSON.parse(readFileSync(join(SRC, FEM ? "mesh_fem.json" : "mesh.json"), "utf8"));
const bones = K.bones(S).map(({ name, parent, pos, rot }) => ({ name, parent, pos, rot })), N = bones.length, by = (n) => bones.findIndex((b) => b.name === n), D3 = by("Bip01 Dorso3"), HEAD = by("Bip01 Testa"), parents = [...bones.map((b) => b.parent)];

const { mul34, inverse34, apply34 } = K, rest = K.boneMatrices(bones), inv = rest.map(inverse34), rotOf = (m) => m.map((r) => r.slice(0, 3)), place = (m, p) => m.map((r, i) => [r[0], r[1], r[2], p[i]]);
const matOf = ([w, x, y, z]) => [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]];
const turn = (m, v) => m.map((r) => r[0] * v[0] + r[1] * v[1] + r[2] * v[2]), sub = (a, b) => a.map((v, i) => v - b[i]), dot = (a, b) => a.reduce((s, v, i) => s + v * b[i], 0), mean = (l) => [0, 1, 2].map((i) => l.reduce((s, p) => s + p[i], 0) / l.length);
/** The motion that turns by the quaternion q and takes the point p to `to`. */
const motion = (q, p, to) => { const m = matOf(q), t = sub(to, turn(m, p)); return m.map((r, i) => [...r, t[i]]); };
// the tank and the hose: bones of the upper spine; at rest with its axes, the tank's at its middle, the hose's at the neck's joint
const HOSE = [1, 2, 3, 4, 5, 6, 7, 8, 9], PARTS = HOSE.length + 1, TANK = mesh.tank, SPINE = ["Bip01 Dorso3", "Bip01 Dorso2", "Bip01 Dorso1"].map(by), touch = TANK.touch.map((t) => ({ ...t, bone: by(t.bone) })), outward = [0, Math.cos(TANK.tilt), -Math.sin(TANK.tilt)];
const MORE = [{ name: "tank", at: TANK.at }, ...HOSE.map((k) => ({ name: `hose${k}`, at: mesh.pivot }))].map((b) => ({ ...b, rest: place(rest[D3], b.at) }));
for (const b of MORE) bones.push({ name: b.name, parent: D3, pos: apply34(inv[D3], b.at), rot: [0, 0, 0] });
// the helmet's shell as an ellipsoid and the tank's upper end; where they would meet, the tank slides down along the back (at most 3 units)
const spots = (ok) => [...new Map(mesh.tris.flatMap(([t, c]) => c.filter((q) => ok(t, q)).map((q) => [q.slice(0, 3).map((v) => v.toFixed(2)).join(), q.slice(0, 3)]))).values()];
const SHELL = spots((t) => t === "soft_helmet"), LO = [0, 1, 2].map((k) => Math.min(...SHELL.map((p) => p[k]))), HI = [0, 1, 2].map((k) => Math.max(...SHELL.map((p) => p[k])));
const END = spots((t, q) => q[5] === "tank" && q[2] > TANK.at[2] + 3), down = [0, -Math.sin(TANK.tilt), -Math.cos(TANK.tilt)], CLEAR = 1.08, SLIDE = 3;
const slideOf = (M) => {
  const W = mul34(inverse34(mul34(M[HEAD], inv[HEAD])), tankOf(M).T), free = (s) => END.every((p) => apply34(W, p.map((v, k) => v + down[k] * s)).reduce((d, v, k) => d + ((2 * v - LO[k] - HI[k]) / (HI[k] - LO[k])) ** 2, 0) > CLEAR ** 2);
  let s = 0; while (s < SLIDE && !free(s)) s += 0.05; return s;
};
/** Where the tank goes in a frame: turned as the back's three upper bones are in the middle, lying on the point of the back that stands out most. */
const tankOf = (M, slide = 0) => {
  const X = (j) => mul34(M[j], inv[j]), [a, b, c] = SPINE.map((j) => A.qofMatrix(rotOf(X(j)))), q = A.qslerp(A.qslerp(a, c, 0.5), b, 1 / 3), P = touch.map((t) => apply34(X(t.bone), t.p));
  const T = motion(q, mean(touch.map((t) => t.p)), mean(P)), n = turn(rotOf(T), outward), off = -Math.min(...touch.map((t, i) => t.gap + dot(n, sub(apply34(T, t.p), P[i]))));
  const d = turn(rotOf(T), down); return { q, T: T.map((r, i) => [r[0], r[1], r[2], r[3] + n[i] * off + d[i] * slide]) };
};
// the tunic's hem between the legs, before and behind: turns part of the way with the two thighs' middle, so that it lifts in a crouch
const HIP = by("Bip01 Bacino"), THIGHS = [by("Bip01 SX Coscia"), by("Bip01 DX Coscia")], hemAt = apply34(inverse34(rest[HIP]), mesh.hem), HEM = [0.85, 0.35];
const thighRest = THIGHS.map((t) => inverse34(mul34(inverse34(rest[HIP]), rest[t])));
HEM.forEach((_, k) => bones.push({ name: `hem${k + 1}`, parent: HIP, pos: hemAt, rot: [0, 0, 0] }));
const near = (a, last) => { while (a - last > Math.PI) a -= 2 * Math.PI; while (a - last < -Math.PI) a += 2 * Math.PI; return a; };
const slid = [];
const hosed = (frames) => {
  let last = [...MORE, ...HEM].map(() => [0, 0, 0]);
  const angles = (m, k) => (last[k] = A.anglesOf(A.qofMatrix(rotOf(m))).map((v, i) => near(v, last[k][i])));
  const poses = frames.map((f) => K.poseOfValues(f, parents)), need = poses.map(slideOf), slide = need.map((_, i) => Math.max(...need.map((s, j) => s - 0.4 * Math.abs(i - j)), 0)); // in and out softly
  if (Math.max(...slide) > 0) slid.push(Math.max(...slide));
  return frames.map((f, i) => {
    const M = poses[i], up = inverse34(M[D3]), { q, T } = tankOf(M, slide[i]), H = mul34(M[HEAD], inv[HEAD]), qh = A.qofMatrix(rotOf(H)), pa = apply34(T, mesh.pivot), pb = apply34(H, mesh.pivot);
    const more = MORE.map((b, k) => { const w = k / PARTS, m = mul34(up, mul34(k ? motion(A.qslerp(q, qh, w), mesh.pivot, pa.map((v, i) => v + (pb[i] - v) * w)) : T, b.rest)); return [...m.map((r) => r[3]), ...angles(m, k)]; });
    const [ql, qr] = THIGHS.map((t, k) => A.qofMatrix(mul34(mul34(inverse34(M[HIP]), M[t]), thighRest[k]).map((r) => r.slice(0, 3)))), mid = A.qslerp(ql, qr, 0.5);
    const hem = HEM.map((w, k) => { const e = A.anglesOf(A.qslerp([1, 0, 0, 0], mid, w)).map((v, i) => near(v, last[MORE.length + k][i])); last[MORE.length + k] = e; return [...hemAt, ...e]; });
    return [...f, ...more, ...hem];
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
// the four controllers (Dorso to Dorso3) turn the upper body apart from the legs; buildMdl writes none by itself
const names = K.readMdl(S).bones, mdl = K.setBoneControllers(K.buildMdl({ name: `${NAME}.mdl`, bones, sequences, bodyparts: [{ name: "body", models: [{ name: "softsuit", meshes }] }], hitboxes: K.hitboxes(S), attachments: K.attachments(S), smooth: 55, eyes: [0, 0, 0], min: [0, 0, 0], max: [0, 0, 0], bbmin: [0, 0, 0], bbmax: [0, 0, 0] }), K.boneControllers(S).map((c) => ({ ...c, bone: names[c.bone] })));
mkdirSync(dirname(OUT), { recursive: true }); writeFileSync(OUT, mdl);
const m = K.readMdl(mdl), q = K.sequences(mdl); console.log(OUT, mdl.length, "bytes,", m.bones.length, "bones,", q.length, "sequences,", m.bodyparts.map((b) => `${b.models[0].numverts} points, ${b.models[0].meshes.reduce((s, x) => s + x.numtris, 0)} triangles`).join("; "));
// the skeleton's motion is the file's own: the largest distance of any of its bones in any frame
let far = 0; for (let i = 0; i < q.length; i++) for (let f = 0; f < q[i].frames; f++) { const a = K.poseAt(S, i, f), b = K.poseAt(mdl, i, f); for (let j = 0; j < N; j++) for (let r = 0; r < 3; r++) far = Math.max(far, Math.abs(a[j][r][3] - b[j][r][3])); }
console.log("largest difference of a bone's place in any frame:", far.toFixed(4));
const rep = K.check(mdl, "goldsrc"); console.log(rep.errors, rep.warnings);
console.log("the tank slides down before the helmet in", slid.length, "animations, at most", Math.max(0, ...slid).toFixed(2));
