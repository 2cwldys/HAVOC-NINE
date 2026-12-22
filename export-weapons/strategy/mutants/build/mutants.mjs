// The .mdl of one of the three new mutants from what the two steps before left in ../source:
//   blender --background --factory-startup --python ../blender/creatures.py -- hound|breaker|reaper    the shape and its picture (mesh_, tex_)
//   python ../blender/anims.py [hound|breaker|reaper]                                                  the sequences (anims_, not in git)
//   blender --background --factory-startup --python ../blender/relight.py -- hound|breaker|reaper    paints what was covered in the picture
//   node mutants.mjs hound|breaker|reaper [out folder] [picture.png]                                   ../new/rust_hound.mdl, gatecrusher.mdl, sand_reaper.mdl
import { readFileSync, writeFileSync, mkdirSync } from "node:fs"; import { join } from "node:path";
const HERE = import.meta.dirname, SRC = join(HERE, "../source");
const { K } = await import("../../vehicles/lib/vehicle.mjs");
const { heavyLock } = await import("../../../../export-map/heavy.mjs"); heavyLock("mutants: model");
const n = process.argv[2], OUT = process.argv[3] ?? join(HERE, "../new"), FILE = { hound: "rust_hound", breaker: "gatecrusher", reaper: "sand_reaper" }[n], J = (f) => JSON.parse(readFileSync(f, "utf8"));
const mesh = J(join(SRC, `mesh_${n}.json`)), anims = J(join(SRC, `anims_${n}.json`)), N = mesh.bones.map((b) => b.name), at = mesh.bones.map((b) => b.at), par = mesh.bones.map((b) => N.indexOf(b.parent));
// a bone's place in its parent, from the turns and shifts of both (3 x 4, rest space to world); the angles as GoldSrc turns them: about x, then y, then z
const local = (M, i) => {
  const R = M[i], o = [0, 1, 2].map((r) => R[r][0] * at[i][0] + R[r][1] * at[i][1] + R[r][2] * at[i][2] + R[r][3]), p = par[i];
  let L = [0, 1, 2].map((r) => [0, 1, 2].map((c) => R[r][c])), d = o;
  if (p >= 0) { const Q = M[p], q = [0, 1, 2].map((r) => Q[r][0] * at[p][0] + Q[r][1] * at[p][1] + Q[r][2] * at[p][2] + Q[r][3]), e = o.map((v, k) => v - q[k]); d = [0, 1, 2].map((c) => Q[0][c] * e[0] + Q[1][c] * e[1] + Q[2][c] * e[2]); L = [0, 1, 2].map((r) => [0, 1, 2].map((c) => Q[0][r] * R[0][c] + Q[1][r] * R[1][c] + Q[2][r] * R[2][c])); }
  return [...d, Math.atan2(L[2][1], L[2][2]), Math.asin(Math.max(-1, Math.min(1, -L[2][0]))), Math.atan2(L[1][0], L[0][0])];
};
const unwrap = (F) => { for (let f = 1; f < F.length; f++) F[f].forEach((b, i) => { for (let k = 3; k < 6; k++) { while (b[k] - F[f - 1][i][k] > Math.PI) b[k] -= 2 * Math.PI; while (b[k] - F[f - 1][i][k] < -Math.PI) b[k] += 2 * Math.PI; } }); return F; };
// a falling limb must not flip over in one frame: where a bone turns more than 55 degrees (95 in a blow) from one frame to the next, it goes the short way over six
const quat = (e) => { const [x, y, z] = e.map((v) => v / 2), [a, b, c, d, f, g] = [Math.sin(x), Math.cos(x), Math.sin(y), Math.cos(y), Math.sin(z), Math.cos(z)]; return [a * d * g - b * c * f, b * c * g + a * d * f, b * d * f - a * c * g, b * d * g + a * c * f]; };
const euler = ([x, y, z, w]) => [Math.atan2(2 * (y * z + w * x), 1 - 2 * (x * x + y * y)), Math.asin(Math.max(-1, Math.min(1, 2 * (w * y - x * z)))), Math.atan2(2 * (x * y + w * z), 1 - 2 * (y * y + z * z))];
const qdot = (a, b) => a.reduce((s, v, k) => s + v * b[k], 0), turn = (a, b) => 2 * Math.acos(Math.min(1, Math.abs(qdot(a, b)))) * 180 / Math.PI;
const slerp = (a, b, t) => { let d = qdot(a, b), s = 1; if (d < 0) { d = -d; s = -1; } if (d > .9995) return a.map((v, k) => v + (b[k] * s - v) * t); const o = Math.acos(d), n = Math.sin(o); return a.map((v, k) => (v * Math.sin((1 - t) * o) + s * b[k] * Math.sin(t * o)) / n); };
const calm = (F, name) => { let n = 0; for (let i = 0; i < N.length; i++) { if (par[i] < 0) continue; const Q = F.map((f) => quat(f[i].slice(3))); for (let r = 0; r < 12; r++) { let at = -1, w = /^die/.test(name) ? 55 : 95; for (let f = 1; f < Q.length; f++) { const d = turn(Q[f - 1], Q[f]); if (d > w) { w = d; at = f; } } if (at < 0) break; const a = Math.max(0, at - 3 - (r >> 2)), b = Math.min(Q.length - 1, at + 2 + (r >> 2)); for (let f = a + 1; f < b; f++) Q[f] = slerp(Q[a], Q[b], (f - a) / (b - a)); n++; } F.forEach((f, k) => { f[i] = [...f[i].slice(0, 3), ...euler(Q[k])]; }); } if (n) console.log(`  ${name}: ${n} flips eased`); return F; };
const ACT = { idle: 1, walk: 3, run: 4, attack1: 30, attack2: 31, leap: 32, slam: 32, burst: 32, flinch: 75, die1: 36, die2: 37 };
const sequences = anims.map((a) => ({ name: a.name, fps: a.fps, loops: a.loop, activity: ACT[a.name] ?? 0, actweight: ACT[a.name] ? 1 : 0, movement: [a.move, 0, 0], frames: unwrap((/^(die|flinch|burst|leap|slam|attack)/.test(a.name) ? calm : (f) => f)(a.M.map((M) => N.map((_, i) => local(M, i))), a.name)), events: a.ev.map(([frame, event, options]) => ({ frame, event, type: 0, options })) }));
const tris = mesh.t.map((t) => t.map(([v, u, w]) => ({ p: mesh.v[v], uv: [u, 1 - w], bone: N[mesh.b[v]] })));
// the game never draws a face from behind: every open plate (a small piece with a free edge) gets its inner side, its broad faces once more, turned round
{
  const key = (p) => p.map((v) => v.toFixed(2)).join(), up = tris.map((_, i) => i), root = (i) => { while (up[i] !== i) i = up[i] = up[up[i]]; return i; }, first = new Map(), edges = new Map();
  tris.forEach((t, i) => { for (const c of t) { const k = key(c.p); first.has(k) ? (up[root(i)] = root(first.get(k))) : first.set(k, i); } for (let e = 0; e < 3; e++) { const k = [key(t[e].p), key(t[(e + 1) % 3].p)].sort().join("|"); edges.set(k, (edges.get(k) ?? 0) + 1); } });
  const piece = new Map(); tris.forEach((_, i) => { const r = root(i); piece.has(r) ? piece.get(r).push(i) : piece.set(r, [i]); });
  const nrm = (t) => { const [a, b, c] = t.map((q) => q.p), u = b.map((v, k) => v - a[k]), w = c.map((v, k) => v - a[k]); return [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]]; }, len = (v) => Math.hypot(...v);
  let pieces = 0, more = 0;
  for (const P of piece.values()) {
    if (P.length > 150) continue; const free = P.flatMap((i) => [0, 1, 2].map((e) => [key(tris[i][e].p), key(tris[i][(e + 1) % 3].p)].sort().join("|"))).filter((k) => edges.get(k) === 1).length; if (P.length < 24 || free < 8 || tris[P[0]][0].bone === "head") continue;   // horns and fingers stand with their open end in the flesh
    const N = P.map((i) => nrm(tris[i])), A = [0, 1, 2].map((k) => N.reduce((s, v) => s + v[k], 0)), broad = P.filter((_, q) => N[q].reduce((s, v, k) => s + v * A[k], 0) > .35 * len(N[q]) * len(A)); pieces++; more += broad.length;
    if (process.env.PIECES) console.log("  open piece", P.length, "triangles, free edges", free, "bone", tris[P[0]][0].bone, "+", broad.length);
    for (const i of broad) tris.push([tris[i][0], tris[i][2], tris[i][1]]);
  }
  console.log(`  ${pieces} open plates, ${more} triangles for their inner sides`);
}
// what else shows its back in some frame (a plate's rim from within, the open end of a limb where it bends off the body) gets its inner side as well
// (the mesh's faces run the other way round than the file's; three pixels in one picture or more: at a body's outline a face turned away shows through now and then)
{
  const { VIEWS, W, H, see, frameOf } = await import("./see.mjs"), rot = ([x, y, z, w], v) => { const t = [y * v[2] - z * v[1], z * v[0] - x * v[2], x * v[1] - y * v[0]].map((q) => q * 2); return [v[0] + w * t[0] + y * t[2] - z * t[1], v[1] + w * t[1] + z * t[0] - x * t[2], v[2] + w * t[2] + x * t[1] - y * t[0]]; }, qmul = (a, b) => [a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]];
  const own = tris.map((t) => [t[0], t[2], t[1]].map((c) => { const b = N.indexOf(c.bone); return [b, c.p.map((v, k) => v - at[b][k])]; })), seen = new Map();
  for (const s of sequences) for (const F of s.frames) {
    const B = []; F.forEach((v, i) => { const q = quat(v.slice(3)), p = v.slice(0, 3); if (par[i] < 0) B.push([q, p]); else { const [Q, P] = B[par[i]]; B.push([qmul(Q, q), rot(Q, p).map((x, k) => x + P[k])]); } });
    const T = own.map((t) => t.map(([b, p]) => rot(B[b][0], p).map((x, k) => x + B[b][1][k]))), fr = frameOf(T);
    for (const v of VIEWS) { const { face, back } = see(T, fr, v), n = new Map(); for (let o = 0; o < W * H; o++) if (back[o]) n.set(face[o] - 1, (n.get(face[o] - 1) ?? 0) + 1); for (const [i, k] of n) seen.set(i, Math.max(k, seen.get(i) ?? 0)); }
  }
  const more = [...seen].filter(([, n]) => n >= +(process.env.SEEN ?? 3)).map(([i]) => i).sort((a, b) => a - b); for (const i of more) tris.push([tris[i][0], tris[i][2], tris[i][1]]); console.log(`  ${more.length} more inner sides`);
}
const g = (b) => (/head|jaw|petal|neck/.test(b) ? 1 : /chest/.test(b) ? 2 : /root|pelvis|waist|tail/.test(b) ? 3 : /arm|fore|hand|blade|dig|spade/.test(b) ? (b.endsWith("L") ? 4 : 5) : b.endsWith("L") ? 6 : 7);
const boxes = N.map((b, i) => { const P = mesh.v.filter((_, k) => mesh.b[k] === i).map((p) => p.map((v, k) => v - at[i][k])); if (!P.length || /leg\d/.test(b)) return null; return { bone: b, group: g(b), min: [0, 1, 2].map((k) => Math.min(...P.map((p) => p[k]))), max: [0, 1, 2].map((k) => Math.max(...P.map((p) => p[k]))) }; }).filter(Boolean);
const png = K.unpng(readFileSync(join(SRC, `tex_${n}.png`))), texture = K.indexed(K.rgbOf(png), `${FILE}.bmp`), H = { hound: [58, 0, 37], breaker: [56, 0, 48], reaper: [36, 0, 89] }[n], rel = (b, p) => p.map((v, k) => v - at[N.indexOf(b)][k]);
const FEET = { hound: [["mouth", "head", H], ["claw_l", "handL", [27, 14, 3]], ["claw_r", "handR", [27, -14, 3]], ["back", "chest", [6, 0, 52]]], breaker: [["mouth", "head", H], ["fist_l", "handL", [32, 40, 4]], ["fist_r", "handR", [32, -40, 4]], ["back", "chest", [-6, 0, 98]]], reaper: [["mouth", "head", H], ["blade_l", "bladeL", [52, 21, 18]], ["blade_r", "bladeR", [52, -21, 18]], ["ground", "root", [0, 0, 0]]] }[n];
const w = { hound: [18, 48], breaker: [36, 100], reaper: [24, 96] }[n];
const plain = K.buildMdl({ name: `msscript/monsters/${FILE}.mdl`, bones: N.map((name, i) => ({ name, parent: par[i], pos: par[i] < 0 ? at[i] : at[i].map((v, k) => v - at[par[i]][k]), rot: [0, 0, 0] })), bodyparts: [{ name: "body", models: [{ name: FILE, meshes: [{ texture, tris }] }] }], sequences, smooth: 58, hitboxes: boxes, attachments: FEET.map(([name, bone, p]) => ({ name, bone, pos: rel(bone, p) })), eyes: [H[0] - 14, 0, H[2] + 4], min: [-w[0], -w[0], 0], max: [w[0], w[0], w[1]], quiet: true });

// the hive's four kinds on one model, as every hive mutant has them: skin 0 plain, 1 toxic, 2 acid, 3 alpha
const { withVariantSkins } = await import("../../../../msscript/models/monsters/lib/skins.mjs"), mdl = withVariantSkins(plain);
// the glowing spots stay bright in every tint: the palette's glowing greens become that kind's light
{
  const T = (i) => mdl.readInt32LE(184) + 80 * i, pal = (i) => mdl.readInt32LE(T(i) + 76) + mdl.readInt32LE(T(i) + 68) * mdl.readInt32LE(T(i) + 72), LIGHT = [null, [150, 255, 70], [255, 240, 90], [255, 128, 40]];
  for (let c = 0; c < 256; c++) { const at = pal(0) + c * 3, [r, g, b] = [mdl[at], mdl[at + 1], mdl[at + 2]]; if (g < 95 || g < r * 1.35 || g < b * 1.35) continue; const k = Math.min(1, g / 215); for (let v = 1; v < 4; v++) for (let q = 0; q < 3; q++) mdl[pal(v) + c * 3 + q] = Math.round(LIGHT[v][q] * k); }
}
mkdirSync(OUT, { recursive: true }); writeFileSync(join(OUT, `${FILE}.mdl`), mdl); const r = K.check(mdl, "goldsrc", { name: `${FILE}.mdl` }); console.log(`${FILE}.mdl: ${tris.length} triangles, ${N.length} bones, ${sequences.length} sequences, ${(mdl.length / 1024).toFixed(0)} KB`); for (const x of r.warnings) console.log("  WARN", x); for (const x of r.errors) console.log("  ERROR", x);

for (const s of sequences) console.log(`  ${s.name}: ${s.frames.length} frames, ${s.fps} fps${s.loops ? ", loops" : ""}, activity ${s.activity}, movement ${s.movement[0].toFixed(1)}, events ${s.events.map((e) => `${e.frame}:${e.event}${e.options ? " " + e.options : ""}`).join("; ")}`);
if (process.argv[4]) { const t = K.tile([0, 1, 2, 3].map((skin) => K.render(mdl, { view: "orbit", seq: 0, frame: 0, skin, yaw: 40, pitch: 10, width: 480, height: 400, zoom: 1.25, background: [70, 66, 78] })), 4, ["0 plain", "1 toxic", "2 acid", "3 alpha"]); writeFileSync(process.argv[4], K.png(t.width, t.height, t.rgba)); }

const span = (seq, frame) => { const P = K.posed(mdl, { seq, frame }).tris.flatMap((t) => t.c ? t.c.map((c) => c.p) : t.map((c) => c.p)), f = (k) => [Math.min(...P.map((p) => p[k])), Math.max(...P.map((p) => p[k]))].map((v) => v.toFixed(0)).join(".."); return `x ${f(0)}, y ${f(1)}, z ${f(2)}`; };
sequences.forEach((s, i) => { console.log(`  span ${s.name}: frame 0 ${span(i, 0)}` + s.events.filter((e) => /frame_/.test(e.options ?? "")).map((e) => ` | ${e.options} ${e.frame}: ${span(i, e.frame)}`).join("") + ` | end ${span(i, s.frames.length - 1)}`); });
