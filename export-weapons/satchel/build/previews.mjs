// The satchel charge's pictures from the built models: previews\sheet.png, and its weapon bar icon.   node previews.mjs [--models <folder>]
import { readFileSync, writeFileSync } from "node:fs"; import { fileURLToPath } from "node:url"; import { join } from "node:path";
import { K, A, rig } from "./lib.mjs"; import { own, held, playerOf } from "./hands3.mjs"; import { icon } from "./icon.mjs"; import { at } from "./hold.mjs";
const here = (p) => fileURLToPath(new URL(p, import.meta.url)), a = process.argv.slice(2), dir = a.includes("--models") ? a[a.indexOf("--models") + 1] : here("../ts/models/h9");
const [v, p, w] = ["v", "p", "w"].map((k) => readFileSync(join(dir, `${k}_satchel.mdl`))), BG = [104, 100, 96], W = 960, H = 540, SIDE = ["neutral", "blue", "red"];
const rows = [], row = (list) => rows.push(K.tile(list.map((x) => x[1]), list.length, list.map((x) => x[0])));
const eye = (seq, frame, skin = 0, o = {}) => K.render(v, { view: "first", screen: "16:9", fov: 90, width: W, height: H, seq, frame, skin, ...o });
row([0, 1, 2].map((s) => [`in the hand: ${SIDE[s]}`, eye(0, 0, s)]));
row([["place 1: pushed ahead", eye(3, 7)], ["place 2: onto the wall", eye(3, 11)], ["place 3: let go", eye(3, 13)]]);
row([["fire 1: thumb up", eye(4, 8)], ["fire 2: pressed", eye(4, 11)], ["the last one is out: detonator alone", eye(5, 0)]]);
const close = (k, target, zoom, yaw, pitch, m = {}) => [k, K.render(v, { pose: A.matricesOf(rig, at(m)), view: "orbit", yaw, pitch, target, zoom, width: W, height: H * 1.2, background: BG })];
row([close("the charge", [23, -4, -10], 2.9, 200, 18), close("its flat back: magnets", [24, -4, -10], 2.9, 340, 16), close("the detonator", [18.5, 8, -6.5], 4.6, 200, 20, { t: -1 })]);
for (const [pl, skin] of [["RepuHeavy", 1], ["ins_proletarian_red", 2]]) { const tris = held(playerOf(pl), p, "aim_onehanded", skin); row([[40, "from the front"], [90, "from the left"], [215, "from behind"]].map(([yaw, n]) => [`${pl === "RepuHeavy" ? "Republic" : "Insurgent"}: ${n}`, K.render(null, { view: "orbit", yaw, pitch: 8, tris, width: W, height: 900, zoom: 1.35, target: [6, 0, 6], background: BG })])); }
// stuck on the tank's rear plate, on a wall, lying
{
  const tank = readFileSync(here("../../strategy/vehicles/tank/new/st_tank.mdl")), T = own(tank, { seq: 0, frame: 0, skin: 1 }).tris;
  const put = (skin, q, at) => { const t = own(w, { seq: 0, frame: 0, skin }).tris; for (const x of t) for (const c of x.c) { c.p = K.solids.add(at, A.qturn(q, c.p)); if (c.n) c.n = A.qturn(q, c.n); } return t; };
  // the rear plate: the farthest point back at that height, found on the tank itself
  const hit = (y, z) => { let best = 1e9; for (const t of T) { const [P, Q, R] = t.c.map((c) => c.p), d = (Q[1] - P[1]) * (R[2] - P[2]) - (R[1] - P[1]) * (Q[2] - P[2]); if (Math.abs(d) < 1e-6) continue; const u = ((y - P[1]) * (R[2] - P[2]) - (R[1] - P[1]) * (z - P[2])) / d, s = ((Q[1] - P[1]) * (z - P[2]) - (y - P[1]) * (Q[2] - P[2])) / d; if (u < 0 || s < 0 || u + s > 1) continue; best = Math.min(best, P[0] + u * (Q[0] - P[0]) + s * (R[0] - P[0])); } return best; };
  const spot = [14, 50], x = Math.min(...[-5, 0, 5].flatMap((i) => [-4, 0, 4].map((j) => hit(spot[0] + i, spot[1] + j)))), back = A.qabout([0, 1, 0], -Math.PI / 2);
  const all = [...T, ...put(2, back, [x, ...spot])];
  row([["stuck on a tank's rear", K.render(null, { view: "orbit", yaw: 205, pitch: 14, tris: all, width: W, height: H * 1.3, zoom: 1.3, background: BG })], ["the same, near", K.render(null, { view: "orbit", yaw: 200, pitch: 12, tris: all, width: W, height: H * 1.3, zoom: 7, target: [x, ...spot], background: BG })],
    ["lying on the ground", K.render(null, { view: "orbit", yaw: 215, pitch: 35, tris: put(1, [1, 0, 0, 0], [0, 0, 0]), width: W, height: H * 1.3, zoom: 1.1, background: BG })]]);
}
const ic = own(v, { pose: A.matricesOf(rig, at({ l: { move: [3, -3.4, -2.4], roll: -6 } })) }).tris.filter((t) => !K.HANDS.test(t.tex?.name ?? ""));
const im = icon(ic, { view: "orbit", yaw: 180, pitch: 4 }, here("../ts/sprites/weapons/satchel.spr"), here("../previews/hud_satchel.png"));
row([["weapon bar icon (4 times its size)", im]]);
const wide = Math.max(...rows.map((r) => r.width)), high = rows.reduce((s, r) => s + r.height, 0), rgba = new Uint8Array(wide * high * 4).fill(30); let y = 0;
for (const r of rows) { for (let j = 0; j < r.height; j++) rgba.set(r.rgba.subarray(j * r.width * 4, (j + 1) * r.width * 4), ((y + j) * wide) * 4); y += r.height; }
for (let i = 3; i < rgba.length; i += 4) rgba[i] = 255;
writeFileSync(here("../previews/sheet.png"), K.png(wide, high, rgba));
