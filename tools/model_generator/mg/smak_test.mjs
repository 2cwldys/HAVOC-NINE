// A made .mdl tested by SMAK, or mended by it: the last word on the written file (mg/smaktest.py runs this with Node).
//
//   node smak_test.mjs job.json
//
// job.json: { smak: "<SMAK>/src/index.mjs", mdl: "NAME.mdl", skeleton: the model whose skeleton it took, name, triangles: the budget,
//             limbs: [[the bone's number, "left forearm"], ...], texture: "NAME.bmp" or null,
//             pictures: a folder or null (the fixed poses, drawn by SMAK),
//             fix: null, or one of FIXES: that one thing is mended and the model written to `out`; nothing else in it changes }
// Prints one line of JSON: { rows: [{ test, ok, value, limit, said }], torn: [{ a, b, edges }], spiked: [{ bone, n }], warnings, pictures } or { fixed, said }.
// ASCII only.
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL } from "node:url";

const job = JSON.parse(readFileSync(process.argv[2], "utf8"));
const S = await import(pathToFileURL(job.smak).href);
const mdl = readFileSync(job.mdl);
const src = readFileSync(job.skeleton);
const POINTS = 2048; // of a submodel, and as many normals: the engine's
const TORN = 2.5; // an edge this many times as long as it stands ...
const TORN_LEAST = 2; // ... and this many units longer is torn
const SPIKE = 1.3; // a point farther from the middle of its neighbours than this many times their own distance from it ...
const SPIKE_LEAST = 2; // ... and than this many units is a spike
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);

// ---- the poses: [name, animation, how far through it, blend (the pitch of an aim: 0 down, 1 up), the camera's turn]
const POSES = [
  ["stand", [/^standard_idle$/i, /^look_idle$|idle/i], 0, null, 0],
  ["stand, back", [/^standard_idle$/i, /^look_idle$|idle/i], 0, null, 180],
  ["walk", [/^walk2?$/i, /walk/i], 0.3, null, 40],
  ["run", [/^run2?$/i, /run/i], 0.3, null, 40],
  ["aim up", [/^aim_twohanded$/i, /aim|shoot/i], 0, 1, 320],
  ["aim down", [/^aim_twohanded$/i, /aim|shoot/i], 0, 0, 40],
  ["crouch", [/^crouch_aim_twohanded$/i, /crouch|duck/i], 0, 0.5, 40],
];
const list = S.sequences(mdl);
const find = (asked) => {
  for (const r of asked) {
    const i = list.findIndex((q) => r.test(q.name) && !(r.source.includes("idle") && /crouch|duck/i.test(q.name)));
    if (i >= 0) return i;
  }
  return -1;
};
const AN = S.animate;
/** The matrices halfway between two poses of the same bones. */
function between(a, b, t) {
  const parents = S.bones(mdl).map((x) => x.parent);
  const local = (M) => M.map((m, i) => (parents[i] < 0 ? m : S.mul34(S.inverse34(M[parents[i]]), m)));
  const rot = ([w, x, y, z]) => [
    [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
    [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
    [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
  ];
  const L = local(a);
  const R = local(b);
  const out = [];
  L.forEach((m, i) => {
    const q = AN.qslerp(AN.qofMatrix(m.map((r) => r.slice(0, 3))), AN.qofMatrix(R[i].map((r) => r.slice(0, 3))), t);
    const c = rot(q).map((r, k) => [...r, m[k][3] * (1 - t) + R[i][k][3] * t]);
    out.push(parents[i] < 0 ? c : S.mul34(out[parents[i]], c));
  });
  return out;
}
function poseOf([, asked, share, blend]) {
  const i = find(asked);
  if (i < 0) return null;
  const f = Math.round(share * (list[i].frames - 1));
  if (blend === null || (list[i].blends ?? 1) < 2) return { seq: i, pose: S.poseAt(mdl, i, f, 0) };
  const [down, up] = [S.poseAt(mdl, i, f, 0), S.poseAt(mdl, i, f, 1)];
  return { seq: i, pose: blend === 0 ? down : blend === 1 ? up : between(down, up, blend) };
}

// ---- the mending: one thing, from the skeleton's own model or from the mesh itself
const triangles = (m, seq = null) => S.posed(m, { seq }).tris;
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const keyOf = (p) => p.map((v) => Math.round(v * 500)).join();
/** Which triangles are turned round (the smaller lot, or all when the solid is inside out), from the surface itself: neighbours go round
 *  a shared edge in opposite ways, and a closed body's volume says which way is out. */
function turned(tris) {
  const at = new Map();
  tris.forEach((t, i) =>
    [0, 1, 2].forEach((k) => {
      const a = keyOf(t.c[k].p);
      const b = keyOf(t.c[(k + 1) % 3].p);
      if (a === b) return;
      const e = a < b ? `${a}|${b}` : `${b}|${a}`;
      if (!at.has(e)) at.set(e, []);
      at.get(e).push([i, a < b]);
    }),
  );
  const near = tris.map(() => []);
  const meet = ([i], [j], odd) => { near[i].push([j, odd]); near[j].push([i, odd]); };
  for (const l of at.values()) {
    // (four round one edge, where two walls touch: each with one that goes the other way; only what is left over is at odds)
    const [there, back] = [l.filter((x) => x[1]), l.filter((x) => !x[1])];
    while (there.length && back.length) meet(there.pop(), back.pop(), false);
    for (const left of [there, back]) while (left.length > 1) meet(left.pop(), left.pop(), true);
  }
  const flip = tris.map(() => null);
  tris.forEach((_, s) => {
    if (flip[s] !== null) return;
    const piece = [s];
    flip[s] = false;
    for (let k = 0; k < piece.length; k++) for (const [o, odd] of near[piece[k]]) if (flip[o] === null) { flip[o] = flip[piece[k]] !== odd; piece.push(o); }
    // the compiled triangles go clockwise seen from outside (S.FRONT): an upright solid's volume has that sign
    let v = 0;
    for (const i of piece) {
      const [a, b, c] = tris[i].c.map((x) => x.p);
      v += dot(a, cross(b, c)) * (flip[i] ? -1 : 1);
    }
    if (Math.sign(v) !== S.FRONT) for (const i of piece) flip[i] = !flip[i];
  });
  return flip;
}
/** The body put on again from its own triangles: each the right way round, the normals worked out from the faces. */
function rebuilt() {
  const tris = triangles(mdl);
  const flip = turned(tris);
  const t0 = tris[0];
  const { width, height } = t0.tex;
  const own = t0.tex.name;
  const put = S.putBody(mdl, {
    body: 0,
    bodypart: t0.where.bodypart,
    texture: own,
    pose: { seq: null },
    smooth: 110,
    quiet: true,
    // (putBody takes them counter-clockwise seen from outside, the file holds them clockwise)
    tris: tris.map((t, i) => {
      const c = t.c.map((x) => ({ p: x.p, uv: [x.u / width, x.v / height], bone: x.bone }));
      return flip[i] ? c : [c[0], c[2], c[1]];
    }),
  });
  return { mdl: put.mdl, said: `the body put on again: ${flip.filter(Boolean).length} triangles turned the right way, every normal worked out from its faces` };
}
const FIXES = {
  controllers: () => ({ mdl: S.setBoneControllers(mdl, S.boneControllers(src)), said: `${S.boneControllers(src).length} bone controllers set as the skeleton's` }),
  hitboxes: () => ({ mdl: S.setHitboxes(mdl, S.hitboxes(src)), said: `${S.hitboxes(src).length} hit boxes set as the skeleton's` }),
  attachments: () => ({ mdl: S.setAttachments(mdl, S.attachments(src)), said: `${S.attachments(src).length} attachments set as the skeleton's` }),
  names: () => ({ mdl: S.setModelName(mdl, `${job.name}.mdl`.slice(0, 63)), said: `named ${job.name}.mdl` }),
  surface: rebuilt,
  texture: () => {
    if (!job.texture) throw new Error("no texture file beside the model to put in again");
    const t = triangles(mdl)[0].tex;
    return { mdl: S.replaceTexture(mdl, t.name, { ...S.textureFrom(readFileSync(job.texture), t.name), flags: 0 }, { quiet: true }), said: "the texture put in again from its .bmp" };
  },
};
if (job.fix) {
  if (!Object.hasOwn(FIXES, job.fix)) throw new Error(`no such mend: ${job.fix}; there are ${Object.keys(FIXES).join(", ")}`);
  const r = FIXES[job.fix]();
  writeFileSync(job.out, r.mdl);
  console.log(JSON.stringify({ fixed: job.fix, said: r.said }));
  process.exit(0);
}

// ---- the tests
const rows = [];
const row = (test, ok, value, limit, said) => rows.push({ test, ok: Boolean(ok), value, limit, said });
const found = S.check(mdl, "goldsrc", { source: src });
row("file", !found.errors.length, found.errors.length, 0, found.errors.length ? found.errors.slice(0, 4).join("; ") : "SMAK finds no error in the file");
const contract = S.compareContract(S.contractOf(src), S.contractOf(mdl));
// (the bodies the game asks for by number: the skeleton's own count stays)
const own = contract.faults.filter((f) => !/^attachment/.test(f));
row("skeleton", !own.length, own.length, 0, own.length ? own.slice(0, 3).join("; ") : `${S.bones(mdl).length} bones and ${list.length} animations, each at the skeleton's own number`);
const cs = S.boneControllers(mdl);
row("controllers", same(cs, S.boneControllers(src)), cs.length, S.boneControllers(src).length,
  same(cs, S.boneControllers(src)) ? "the bone controllers are the skeleton's (legs and body turn apart)" : "the bone controllers are not the skeleton's: walking sideways the whole body turns");
const hb = S.hitboxes(mdl);
row("hitboxes", same(hb, S.hitboxes(src)), hb.length, S.hitboxes(src).length, same(hb, S.hitboxes(src)) ? "the hit boxes are the skeleton's" : "the hit boxes are not the skeleton's: shots miss or hit the wrong place");
const at = S.attachments(mdl);
row("attachments", same(at, S.attachments(src)), at.length, S.attachments(src).length, same(at, S.attachments(src)) ? "the attachments are the skeleton's" : "the attachments are not the skeleton's: muzzle flashes sit wrong");
const named = S.modelName(mdl);
row("names", named === `${job.name}.mdl`.slice(0, 63), named, `${job.name}.mdl`, `the file calls itself ${named || "nothing"}`);

const stand = poseOf(POSES[0]);
const tris = S.posed(mdl, stand ? { pose: stand.pose } : { seq: null }).tris;
const info = S.readMdl(mdl);
const worn = [...new Set(tris.map((t) => t.tex))].filter(Boolean);
const pow2 = (n) => n >= 16 && n <= 512 && (n & (n - 1)) === 0;
const want = job.texture ? S.textureFrom(readFileSync(job.texture), "x") : null;
const picture = (t) => S.textureOf(mdl, t.name);
let wrong = worn.filter((t) => !pow2(t.width) || !pow2(t.height)).map((t) => `${t.name} is ${t.width}x${t.height}`);
if (want && worn.length === 1) {
  const p = picture(worn[0]);
  const differ = p && p.pixels && want.pixels.length === p.pixels.length ? !Buffer.from(p.pixels).equals(Buffer.from(want.pixels)) || !Buffer.from(p.palette).equals(Buffer.from(want.palette)) : true;
  if (differ) wrong.push("the picture in the file is not the one made for it");
}
row("texture", !wrong.length && worn.length > 0, wrong.length, 0, wrong.length ? wrong.join("; ") : `${worn.map((t) => `${t.width}x${t.height}`).join(", ")}, the picture made for it`);
row("triangles", tris.length <= job.triangles, tris.length, job.triangles, `${tris.length} triangles, the budget is ${job.triangles}`);
const most = Math.max(...info.bodyparts.flatMap((b) => b.models.map((m) => Math.max(m.numverts, m.numnorms))));
row("points", most <= POINTS, most, POINTS, `${most} points or normals in the fullest submodel, the engine holds ${POINTS}`);

const flip = turned(tris).filter(Boolean).length;
row("winding", flip === 0, flip, 0, flip ? `${flip} triangles face inward: they are seen through` : "every triangle faces outward");
let off = 0;
for (const t of tris) {
  const n = cross(sub(t.c[1].p, t.c[0].p), sub(t.c[2].p, t.c[0].p)).map((v) => v * S.FRONT);
  const l = Math.hypot(...n);
  if (l > 1e-6 && t.c.filter((c) => dot(n, c.n) / l < -0.1).length > 1) off++;
}
row("normals", off <= 0.02 * tris.length + flip, off, Math.floor(0.02 * tris.length), off ? `${off} triangles are lit from the wrong side` : "the light falls on every triangle from its own side");

const on = new Map();
const points = new Map();
for (const t of tris) for (const c of t.c) points.set(`${c.bone}:${keyOf(c.p)}`, c.bone);
for (const b of points.values()) on.set(b, (on.get(b) ?? 0) + 1);
const bare = job.limbs.filter(([b]) => (on.get(b) ?? 0) < 5).map(([, n]) => n);
row("bones", !bare.length, bare.length, 0, bare.length ? `no points follow the bone of the ${bare.join(", ")}: it does not move` : `every limb bone carries points (${job.limbs.length})`);

const edges = new Map();
tris.forEach((t) =>
  [0, 1, 2].forEach((k) => {
    const [a, b] = [keyOf(t.c[k].p), keyOf(t.c[(k + 1) % 3].p)];
    if (a !== b) { const e = a < b ? `${a}|${b}` : `${b}|${a}`; edges.set(e, (edges.get(e) ?? 0) + 1); }
  }),
);
const open = [...edges.values()].filter((n) => n === 1).length;
row("holes", open === 0, open, 0, open ? `${open} open edges: the body is seen into` : "no hole");

// points standing far out of their neighbours: farther from their middle than those are apart, and more than SPIKE_LEAST units
const ring = new Map();
const spot = new Map();
for (const t of tris)
  t.c.forEach((c, k) => {
    const a = keyOf(c.p);
    spot.set(a, c);
    if (!ring.has(a)) ring.set(a, new Map());
    for (const o of [t.c[(k + 1) % 3], t.c[(k + 2) % 3]]) if (keyOf(o.p) !== a) ring.get(a).set(keyOf(o.p), o.p);
  });
const spiked = new Map();
let spikes = 0;
for (const [a, near] of ring) {
  const l = [...near.values()];
  if (l.length < 3) continue;
  const mid = [0, 1, 2].map((i) => l.reduce((s, p) => s + p[i], 0) / l.length);
  const wide = l.reduce((s, p) => s + Math.hypot(...sub(p, mid)), 0) / l.length;
  const out = Math.hypot(...sub(spot.get(a).p, mid));
  if (out > SPIKE * wide && out > SPIKE_LEAST) {
    spikes++;
    spiked.set(spot.get(a).bone, (spiked.get(spot.get(a).bone) ?? 0) + 1);
  }
}
row("spikes", spikes <= job.spikes, spikes, job.spikes, spikes ? `${spikes} points stand far out of the surface, at most ${job.spikes}` : "no point stands far out of the surface");

// how the surface stretches in the fixed poses, against how it stands
const area = (c) => Math.hypot(...cross(sub(c[1].p, c[0].p), sub(c[2].p, c[0].p))) / 2;
const total = tris.reduce((s, t) => s + area(t.c), 0);
const pairs = new Map();
let worst = 0;
let where = "";
for (const p of POSES.slice(2)) {
  const at = poseOf(p);
  if (!at) continue;
  const now = S.posed(mdl, { pose: at.pose }).tris;
  let torn = 0;
  now.forEach((t, i) => {
    let bad = false;
    [0, 1, 2].forEach((k) => {
      const [a, b] = [t.c[k], t.c[(k + 1) % 3]];
      if (a.bone === b.bone) return;
      const l = Math.hypot(...sub(a.p, b.p));
      const was = Math.hypot(...sub(tris[i].c[k].p, tris[i].c[(k + 1) % 3].p));
      if (l > TORN * was && l - was > TORN_LEAST) {
        bad = true;
        const key = a.bone < b.bone ? `${a.bone},${b.bone}` : `${b.bone},${a.bone}`;
        pairs.set(key, (pairs.get(key) ?? 0) + 1);
      }
    });
    if (bad) torn += area(tris[i].c);
  });
  if (torn / total > worst) { worst = torn / total; where = p[0]; }
}
const share = Math.round(1e4 * worst) / 1e2;
row("torn", share <= job.torn, share, job.torn, share ? `${share}% of the surface is torn long in the worst fixed pose (${where}), at most ${job.torn}%` : "nothing is torn long in the fixed poses");

// ---- the pictures of the fixed poses
const pictures = [];
if (job.pictures) {
  mkdirSync(job.pictures, { recursive: true });
  const shots = POSES.map((p) => ({ p, at: poseOf(p) })).filter((x) => x.at);
  const pics = shots.map(({ p, at }) => {
    const r = S.render(mdl, { pose: at.pose, yaw: p[4], pitch: 6, zoom: 1.25, width: 360, height: 560, background: [78, 88, 101] });
    return S.label ? { name: p[0], r } : { name: p[0], r };
  });
  const W = pics.reduce((s, x) => s + x.r.width, 0);
  const H = pics[0].r.height;
  const all = new Uint8Array(W * H * 4);
  let x0 = 0;
  for (const { r } of pics) {
    for (let y = 0; y < H; y++) all.set(r.rgba.subarray(y * r.width * 4, (y + 1) * r.width * 4), (y * W + x0) * 4);
    x0 += r.width;
  }
  const f = join(job.pictures, `${job.name}_test_poses.png`);
  writeFileSync(f, S.png(W, H, all));
  pictures.push({ file: f, poses: pics.map((x) => x.name) });
}
console.log(JSON.stringify({ rows, torn: [...pairs].map(([k, n]) => ({ a: +k.split(",")[0], b: +k.split(",")[1], edges: n })).sort((a, b) => b.edges - a.edges), spiked: [...spiked].map(([bone, n]) => ({ bone, n })).sort((a, b) => b.n - a.n), warnings: found.warnings.filter((w) => !/^inherited/i.test(w)), pictures }));
