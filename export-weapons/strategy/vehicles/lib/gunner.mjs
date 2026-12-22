// A picture of a player at a vehicle's gun, as the game's code puts him there from rig.json's crew_points (lib/crew.py): his hips on
// the seat's hip, his hands on the two grips, his feet on the seat's foot. To judge a hatch before anybody plays with it:
//
//   node lib/gunner.mjs <out.png> <vehicle's folder> <model.mdl> <seat> <grips' first word> [--skins 1,2] [--players repuheavy,ins_proletarian]
//                       [--views yaw:pitch:zoom:name,...] [--size 900x620] [--plain]
//   node lib/gunner.mjs a.png tank tank/new/st_tank.mdl commander commander_mg
// Shape and paint as in the game; the pose is this script's own two-bone reach, not the game's code.
import { K } from "./vehicle.mjs";
import { readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
const HERE = dirname(fileURLToPath(import.meta.url)), GAME = join(HERE, "../../../../H9XASH/ts/models/player");
const args = process.argv.slice(2), opt = (n, d) => (args.includes(n) ? args[args.indexOf(n) + 1] : d);
const [out, folder, file, seatName, gripWord] = args;
const { posed, render, tile, png, readMdl, textureOf } = K;
const sub = (a, b) => a.map((v, i) => v - b[i]), add = (a, b) => a.map((v, i) => v + b[i]), mul = (a, s) => a.map((v) => v * s);
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2], len = (a) => Math.hypot(...a), unit = (a) => mul(a, 1 / len(a));
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const turn = (from, to) => {
  const f = unit(from), t = unit(to), ax = cross(f, t), s = len(ax), c = dot(f, t);
  if (s < 1e-6) return (v) => v;
  const k = mul(ax, 1 / s);
  return (v) => add(add(mul(v, c), mul(cross(k, v), s)), mul(k, dot(k, v) * (1 - c)));
};
const rig = JSON.parse(readFileSync(join(HERE, "..", folder, "source/rig.json"), "utf8"));
const seat = rig.crew_points.seats.find((s) => s.name === seatName);
const grips = rig.crew_points.grips.filter((g) => g.name.startsWith(gripWord));

/** A model's triangles, each texture with its own pixels, so that several models are drawn in one picture. */
function own(src, o) {
  const info = readMdl(src), r = posed(src, o), seen = new Map();
  for (const t of r.tris) {
    const n = t.tex?.name;
    if (!n) continue;
    if (!seen.has(n)) {
      const i = info.textures.findIndex((x) => x.name === n), x = textureOf(src, i), rgba = new Uint8Array(x.width * x.height * 4);
      for (let k = 0; k < x.pixels.length; k++) { const c = x.pixels[k] * 3; rgba.set([x.palette[c], x.palette[c + 1], x.palette[c + 2], x.flags & 64 && x.pixels[k] === 255 ? 0 : 255], k * 4); }
      seen.set(n, { ...info.textures[i], rgba, width: x.width, height: x.height });
    }
    t.tex = seen.get(n);
  }
  return r;
}
function soldier(name) {
  const b = readFileSync(join(GAME, name, `${name}.mdl`)), seqs = K.sequences(b);
  const { tris, pose } = own(b, { seq: Math.max(0, seqs.findIndex((s) => s.name === "standard_idle")) });
  const a = (seat.face * Math.PI) / 180, face = (v) => [v[0] * Math.cos(a) - v[1] * Math.sin(a), v[0] * Math.sin(a) + v[1] * Math.cos(a), v[2]];
  const o = (i) => { const m = pose[i]; return m[0].length ? [m[0][3], m[1][3], m[2][3]] : [m[3], m[7], m[11]]; };
  const names = K.bones(b).map((x) => x.name.toLowerCase());
  const at = (...r) => names.findIndex((n) => r.some((q) => n.includes(q)));
  const arm = (s) => (s > 0 ? [at("sx braccio sup", "l upperarm"), at("sx avambraccio", "l forearm"), at("sx mano", "l hand")] : [at("dx braccio sup", "r upperarm"), at("dx avambraccio", "r forearm"), at("dx mano", "r hand")]);
  const leg = (s) => (s > 0 ? [at("sx coscia", "l thigh"), at("sx polpaccio", "l calf"), at("sx piede", "l foot")] : [at("dx coscia", "r thigh"), at("dx polpaccio", "r calf"), at("dx piede", "r foot")]);
  const base = o(at("bacino", "pelvis")), put = (q) => add(face(sub(q, base)), seat.hip), fix = new Map();
  // the arm or leg S-E-W reaches for the target, its elbow or knee toward `pole`; `hand`: which way the hand then points
  const limb = ([u, f, h], target, pole, hand) => {
    const S = put(o(u)), E = put(o(f)), W = put(o(h)), la = len(sub(E, S)), lc = len(sub(W, E));
    let d = sub(target, S);
    const L = Math.min(len(d), la + lc - 0.05); d = unit(d);
    const x = (la * la - lc * lc + L * L) / (2 * L), y = Math.sqrt(Math.max(0, la * la - x * x)), p = unit(sub(pole, mul(d, dot(pole, d))));
    const E2 = add(S, add(mul(d, x), mul(p, y))), W2 = add(S, mul(d, L));
    const r1 = turn(sub(E, S), sub(E2, S)), r2 = turn(sub(W, E), sub(W2, E2)), r3 = hand ? turn(sub(W, E), hand) : (v) => v;
    fix.set(u, (q) => add(S, r1(sub(q, S)))); fix.set(f, (q) => add(E2, r2(sub(q, E)))); fix.set(h, (q) => add(W2, r3(sub(q, W))));
    return len(sub(W2, target));
  };
  for (const s of [1, -1]) {
    const g = grips.find((q) => q.name.endsWith(s > 0 ? "left" : "right"));
    if (g) console.log(`  ${name} ${s > 0 ? "left" : "right"} hand short of its grip by ${limb(arm(s), add(g.at, face([-3.4, s * 0.9, 0])), face([-0.35, s * 0.9, -0.55]), face([1, -s * 0.2, 0.05])).toFixed(1)}`);
    limb(leg(s), add(seat.foot, face([0, s * 4.5, 3])), face([1, s * 0.12, 0]));
  }
  const res = tris.map((t) => ({ ...t, c: t.c.map((c) => { const q = put(c.p), g = fix.get(c.bone); return { ...c, p: g ? g(q) : q }; }) }));
  const head = put(o(at("testa", "head")));
  console.log(`  ${name}: head bone at ${head.map((v) => v.toFixed(0))}`);
  return res;
}
const skins = opt("--skins", "1,2").split(",").map(Number), players = opt("--players", "repuheavy,ins_proletarian").split(","), [W, H] = opt("--size", "900x620").split("x").map(Number);
const views = opt("--views", "90:6:4.2:left,215:24:4.2:behind,25:14:4.2:front").split(",").map((v) => v.split(":"));
const mdl = readFileSync(join(HERE, "..", file)), target = add(seat.hip, [8, 0, 14]), cells = [], names = [];
skins.forEach((skin, i) => {
  const tris = [...own(mdl, { seq: 0, skin }).tris, ...soldier(players[i % players.length])];
  for (const [yaw, pitch, zoom, name] of views) { cells.push(render(null, { tris, view: "orbit", yaw: +yaw, pitch: +pitch, zoom: +zoom, target, width: W, height: H, background: [92, 100, 112], cull: true })); names.push(`${players[i % players.length]}: ${name}`); }
});
const t = tile(cells, views.length, args.includes("--plain") ? undefined : names);
writeFileSync(out, png(t.width, t.height, t.rgba));
