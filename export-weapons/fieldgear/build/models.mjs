// The Strategy maps' frag, sabre and trench knife (v_, p_, w_), on TS's M61, katana and combat knife: the donor's arms, bones and animations
// stay as they are, its mesh gives way to ours. The blades keep the donor's second body, the bloody one.
//   node export-weapons/fieldgear/build/models.mjs [--models <folder with the donors>] [--src <folder>] [--out <folder>] [name ...]
// source/run_fieldgear.py models each in the space of the donor's gun bone (x along it, z the bone's y, y the bone's -z).
// p_ and w_ carry the donor in other places: ours is laid where the donor's v_ mesh falls on its p_ or w_ mesh (fitted, scale and all).
// GPL-3.0-or-later.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { argsOf } from "../../smartpistol/build/smartgun.mjs";
import { readMdl, posed, apply34, inverse34, HANDS, setModelName, unpng, rgbOf, indexed, replaceMesh, setEvents } from "../../../SMAK/src/index.mjs";
import { meshOf } from "../../../SMAK/make/mesh.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
const GEAR = [
  { name: "frag", donor: "m61", bone: "m61", sounds: [[2, 1, "h9/frag/pin.wav"], [3, 1, "h9/frag/lever.wav"], [4, 1, "h9/frag/lever.wav"]] },
  { name: "saber", donor: "katana", bone: "katana", flat: true },   // flat: TS's w_ sword lies on its side, which the fit does not find
  { name: "trenchknife", donor: "knife", bone: "knife" },
];
const toBone = ([x, y, z]) => [x, z, -y];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const unit = (a) => a.map((v) => v / Math.hypot(...a));

/** Points spread over triangles by area, always the same ones. */
function spread(tris, n = 700) {
  const area = tris.map(([a, b, c]) => Math.hypot(...cross(b.map((v, k) => v - a[k]), c.map((v, k) => v - a[k]))) / 2);
  const all = area.reduce((s, v) => s + v, 0), out = [];
  let i = 0, sum = area[0];
  for (let k = 0; k < n; k++) {
    const at = ((k + 0.5) / n) * all;
    while (sum < at && i < tris.length - 1) sum += area[++i];
    let u = (k * 0.6180339887) % 1, v = (k * 0.7548776662) % 1;
    if (u + v > 1) { u = 1 - u; v = 1 - v; }
    const [a, b, c] = tris[i];
    out.push([0, 1, 2].map((j) => a[j] + (b[j] - a[j]) * u + (c[j] - a[j]) * v));
  }
  return out;
}
const middle = (p) => [0, 1, 2].map((k) => p.reduce((s, q) => s + q[k], 0) / p.length);
const spreadOf = (p, m) => Math.sqrt(p.reduce((s, q) => s + q.reduce((t, v, k) => t + (v - m[k]) ** 2, 0), 0) / p.length);

/** The rotation that lays centred points a on b best (Horn's quaternion, by power iteration). */
function turnOf(a, b) {
  const S = [0, 1, 2].map((i) => [0, 1, 2].map((j) => a.reduce((s, p, k) => s + p[i] * b[k][j], 0)));
  const [[xx, xy, xz], [yx, yy, yz], [zx, zy, zz]] = S;
  const N = [[xx + yy + zz, yz - zy, zx - xz, xy - yx], [yz - zy, xx - yy - zz, xy + yx, zx + xz], [zx - xz, xy + yx, -xx + yy - zz, yz + zy], [xy - yx, zx + xz, yz + zy, -xx - yy + zz]];
  const big = Math.max(...N.map((r) => r.reduce((s, v) => s + Math.abs(v), 0)));
  let q = [0.5, 0.5, 0.5, 0.5].map((v, k) => v + k * 0.01);
  for (let i = 0; i < 400; i++) { const r = N.map((row, k) => row.reduce((s, v, j) => s + v * q[j], 0) + big * q[k]), l = Math.hypot(...r); q = r.map((v) => v / l); }
  const [w, x, y, z] = q;
  return [[1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)], [2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)], [2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)]];
}

/** The turn, scale and shift that lay mesh A on mesh B, from 24 starts: either way round, twelve rolls; the error is the mean distance between them, both ways. */
function fit(A, B) {
  const a = spread(A), b = spread(B), ma = middle(a), mb = middle(b), ca = a.map((p) => p.map((v, k) => v - ma[k]));
  // the main axes of both, by the same power iteration
  const axes = (p, m) => {
    const C = [0, 1, 2].map((i) => [0, 1, 2].map((j) => p.reduce((s, q) => s + (q[i] - m[i]) * (q[j] - m[j]), 0)));
    const top = (M, not) => { let v = [0.6, 0.5, 0.62]; for (let i = 0; i < 300; i++) { v = M.map((r) => dot(r, v)); if (not) v = v.map((x, k) => x - dot(v, not) * not[k]); v = unit(v); } return v; };
    const x = top(C), y = top(C, x);
    return [x, y, cross(x, y)];
  };
  const Xa = axes(a, ma), Xb = axes(b, mb), near = (p, set) => { let d = 1e9, j = 0; set.forEach((q, k) => { const e = (p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2 + (p[2] - q[2]) ** 2; if (e < d) { d = e; j = k; } }); return [Math.sqrt(d), j]; };
  let best = null;
  for (let n = 0; n < 24; n++) {
    const w = (n % 12) * (Math.PI / 6);
    const F = [Xb[0].map((v) => (n < 12 ? v : -v)), Xb[1].map((v, k) => v * Math.cos(w) + Xb[2][k] * Math.sin(w))];
    F.push(cross(F[0], F[1]));
    let R = [0, 1, 2].map((r) => [0, 1, 2].map((c) => F.reduce((s, f, k) => s + f[r] * Xa[k][c], 0))), s = spreadOf(b, mb) / spreadOf(a, ma), t = mb;
    const at = (p) => R.map((r, k) => dot(r, p) * s + t[k]);
    for (let n = 0; n < 40; n++) {
      const now = ca.map(at), to = now.map((p) => b[near(p, b)[1]]), back = b.map((p) => ca[near(p, now)[1]]);
      const P = [...ca, ...back], Q = [...to, ...b], mp = middle(P), mq = middle(Q), p0 = P.map((p) => p.map((v, k) => v - mp[k])), q0 = Q.map((p) => p.map((v, k) => v - mq[k]));
      R = turnOf(p0, q0);
      s = p0.reduce((v, p, k) => v + dot(R.map((r) => dot(r, p)), q0[k]), 0) / p0.reduce((v, p) => v + dot(p, p), 0);
      t = mq.map((v, k) => v - dot(R[k], mp) * s);
    }
    const now = ca.map(at), err = (now.reduce((v, p) => v + near(p, b)[0], 0) + b.reduce((v, p) => v + near(p, now)[0], 0)) / (2 * b.length);
    if (!best || err < best.err) { const R1 = R, s1 = s, t1 = t; best = { err, scale: s, place: (p) => { const c = p.map((v, k) => v - ma[k]); return R1.map((r, k) => dot(r, c) * s1 + t1[k]); } }; }
  }
  return best;
}

const texture = (file, name) => indexed(rgbOf(unpng(readFileSync(`${dirs.src}/${file}`))), name);
const donorTris = (src) => posed(src, { seq: 0, frame: 0 }).tris.filter((t) => !HANDS.test(t.tex?.name ?? ""));
const only = process.argv.slice(2).filter((a) => GEAR.some((g) => g.name === a));
mkdirSync(dirs.out, { recursive: true });

for (const gear of GEAR.filter((g) => !only.length || only.includes(g.name))) {
  const facts = { name: gear.name };
  // first person
  const vSrc = readFileSync(`${dirs.models}/v_${gear.donor}.mdl`), vInfo = readMdl(vSrc), { pose } = posed(vSrc, { seq: 0, frame: 0 });
  const M = pose[vInfo.bones.indexOf(gear.bone)];
  const high = JSON.parse(readFileSync(`${dirs.src}/${gear.name}.json`, "utf8")), low = JSON.parse(readFileSync(`${dirs.src}/${gear.name}_p.json`, "utf8"));
  const corners = high.parts.flatMap((pt) => {
    const bone = vInfo.bones.indexOf(pt.bone), inv = inverse34(pose[bone]);
    return pt.tris.map((t) => t.map((c) => ({ p: apply34(inv, apply34(M, toBone(c.p))), uv: c.uv, bone, group: pt.name })));
  });
  let mdl = vSrc;
  vInfo.bodyparts[0].models.forEach((m, k) => {
    const mesh = m.meshes.findIndex((x) => !HANDS.test(x.texture.name));
    const tex = texture(k ? `${gear.name}_d.png` : `${gear.name}.png`, k ? `${gear.name}_d.bmp` : `${gear.name}.bmp`);
    const made = meshOf(null, corners, tex, vInfo.bones.indexOf(gear.bone), 40);
    mdl = replaceMesh(mdl, { bodypart: 0, model: k, mesh }, made, tex);
    facts.v = { tris: made.tris.length, verts: made.verts.length, norms: made.norms.length };
  });
  // the hands' sounds (make_sounds.py): [sequence, frame, file]
  for (const [seq, frame, options] of gear.sounds ?? []) mdl = setEvents(mdl, seq, [{ frame, event: 5004, type: 0, options }]);
  mdl = setModelName(mdl, `v_${gear.name}.mdl`);
  writeFileSync(`${dirs.out}/v_${gear.name}.mdl`, mdl);
  // in a player's hand, on the floor
  const inv = inverse34(M);
  const donor = donorTris(vSrc).map((t) => t.c.map((c) => apply34(inv, c.p)));
  for (const kind of ["p", "w"]) {
    const src = readFileSync(`${dirs.models}/${kind}_${gear.donor}.mdl`), info = readMdl(src), P = posed(src, { seq: 0, frame: 0 });
    const f = fit(donor, donorTris(src).map((t) => t.c.map((c) => c.p)));
    if (kind === "w" && gear.flat) {
      // a quarter turn about the floor model's length (its x), down to where the donor lies
      const at = f.place, all = low.parts.flatMap((pt) => pt.tris.flatMap((t) => t.map((c) => at(toBone(c.p))))), m = middle(all);
      const turned = (p) => { const [x, y, z] = at(p); return [x, m[1] - (z - m[2]), m[2] + (y - m[1])]; };
      const low0 = (ps) => Math.min(...ps.map((p) => p[2]));
      const down = low0(P.tris.flatMap((t) => t.c.map((c) => c.p))) - low0(low.parts.flatMap((pt) => pt.tris.flatMap((t) => t.map((c) => turned(toBone(c.p))))));
      f.place = (p) => { const q = turned(p); q[2] += down; return q; };
    }
    const bone = P.tris[0].c[0].bone, back = inverse34(P.pose[bone]);
    const tris = low.parts.flatMap((pt) => pt.tris.map((t) => t.map((c) => ({ p: apply34(back, f.place(toBone(c.p))), uv: c.uv, bone, group: pt.name }))));
    const tex = texture(`${gear.name}_p.png`, `${gear.name}_p.bmp`), made = meshOf(null, tris, tex, bone, 40);
    const out = setModelName(replaceMesh(src, { bodypart: 0, model: 0, mesh: 0 }, made, tex), `${kind}_${gear.name}.mdl`);
    writeFileSync(`${dirs.out}/${kind}_${gear.name}.mdl`, out);
    facts[kind] = { tris: made.tris.length, scale: +f.scale.toFixed(4), off: +f.err.toFixed(3), bytes: out.length };
  }
  facts.v.bytes = mdl.length;
  console.log(JSON.stringify(facts));
}
