// The gunship's pictures from the built .mdl files, as the game will draw shape and paint (not its light): previews\sheet.png, each 960
// wide: the two sides from four sides, three quarters before and behind beside a player, the door gun, the cockpit, the damage, the wreck.
//   node build/previews.mjs [--out <folder>]
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { K, DIR, ROOT } from "./gunship.mjs";
const a = process.argv.slice(2), out = a.includes("--out") ? a[a.indexOf("--out") + 1] : join(DIR, "previews");
mkdirSync(out, { recursive: true });
const ship = readFileSync(join(DIR, "st_gunship.mdl")), wreck = readFileSync(join(DIR, "st_gunship_wreck.mdl")), W = 960, BG = [128, 136, 142];

/** A model's triangles, each texture with its own pixels, so that several models are drawn in one picture. */
export function own(src, o) {
  const info = K.readMdl(src), r = K.posed(src, o), seen = new Map();
  for (const t of r.tris) {
    const n = t.tex?.name;
    if (!n) continue;
    if (!seen.has(n)) {
      const i = info.textures.findIndex((x) => x.name === n), x = K.textureOf(src, i), rgba = new Uint8Array(x.width * x.height * 4);
      for (let k = 0; k < x.pixels.length; k++) { const c = x.pixels[k] * 3; rgba.set([x.palette[c], x.palette[c + 1], x.palette[c + 2], 255], k * 4); }
      seen.set(n, { ...info.textures[i], rgba, width: x.width, height: x.height });
    }
    t.tex = seen.get(n);
  }
  return r.tris;
}
const shift = (tris, d) => { for (const t of tris) for (const c of t.c) c.p = c.p.map((v, k) => v + d[k]); return tris; };
const player = (name, at) => { const m = readFileSync(join(ROOT, `H9XASH/ts/models/player/${name}/${name}.mdl`)); const t = own(m, { seq: Math.max(0, K.sequences(m).findIndex((s) => s.name === "idle_twohanded")), frame: 0 }); return shift(t, [at[0], at[1], at[2] - Math.min(...t.flatMap((q) => q.c.map((c) => c.p[2])))]); };
const rows = [];
const row = (n, h, shots) => { const cells = shots.map(([, o]) => K.render(o.tris ? null : (o.mdl ?? ship), { view: "orbit", width: W, height: h, background: BG, seq: 0, ...o })); while (cells.length < n) cells.push(K.render(null, { tris: [], view: "side", width: W, height: h, background: BG })); rows.push(K.tile(cells, n, shots.map(([t]) => t))); };
const NAMES = { 1: "Republic (skin 1)", 2: "Insurrection (skin 2)" };
for (const skin of [1, 2]) {
  const who = skin === 1 ? "MSR_Recon" : "merc", all = [...own(ship, { seq: 0, skin }), ...player(who, [70, 100, 0]), ...player(who, [-60, 86, 0])];
  row(3, 500, [[`${NAMES[skin]}, beside players`, { tris: all, yaw: 38, pitch: 10, zoom: 2.3, target: [-10, 20, 72] }], ["left", { yaw: 90, pitch: 2, skin, zoom: 2.0, target: [-55, 0, 76] }], ["right", { yaw: -90, pitch: 2, skin, zoom: 2.0, target: [-55, 0, 76] }]]);
  row(3, 500, [["front", { yaw: 0, pitch: 3, skin, zoom: 2.9, target: [0, 0, 78] }], ["back", { yaw: 180, pitch: 5, skin, zoom: 2.9, target: [0, 0, 78] }], ["from behind", { yaw: 218, pitch: 22, skin, zoom: 2.0, target: [-40, 0, 76] }]]);
}
row(3, 640, [["the left door: gun, gunner's seat, passengers' bench", { yaw: 70, pitch: 12, skin: 1, zoom: 5.4, target: [8, 30, 56] }], ["the nose: see-through cockpit, chin gun, rocket pods", { yaw: 24, pitch: 10, skin: 2, zoom: 4.2, target: [110, 0, 50] }], ["from above", { yaw: 40, pitch: 55, skin: 1, zoom: 1.6, target: [-30, 0, 70] }]]);
row(3, 500, [["damaged (skin 4)", { yaw: 38, pitch: 12, skin: 4, zoom: 2.3, target: [-10, 0, 76] }], ["heavily damaged (skin 8)", { yaw: 38, pitch: 12, skin: 8, zoom: 2.3, target: [-10, 0, 76] }], ["the wreck, burnt (its skin 0)", { mdl: wreck, yaw: 38, pitch: 18, zoom: 1.9, target: [-20, 0, 66] }]]);
const total = rows.reduce((s, r) => s + r.height, 0), rgba = new Uint8Array(rows[0].width * total * 4);
let y = 0;
for (const r of rows) { rgba.set(r.rgba, y * r.width * 4); y += r.height; }
writeFileSync(join(out, "sheet.png"), K.png(rows[0].width, total, rgba));
console.log(join(out, "sheet.png"));
