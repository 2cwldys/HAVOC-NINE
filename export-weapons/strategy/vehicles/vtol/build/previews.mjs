// The VTOL gunship's pictures from the built .mdl files, as the game will draw shape and paint (not its light):
//   previews\turntable.png   both sides' colours, eight turns round each
//   previews\sheet.png       beside players, the fans' tilt, the cockpit, the damage, the wreck
//   node build/previews.mjs [--out <folder>]
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { K, DIR, ROOT, OUT, tilted } from "./vtol.mjs";
const a = process.argv.slice(2), out = a.includes("--out") ? a[a.indexOf("--out") + 1] : join(DIR, "previews");
mkdirSync(out, { recursive: true });
const ship = readFileSync(join(OUT, "st_vtol.mdl")), wreck = readFileSync(join(OUT, "st_vtol_wreck.mdl")), BG = [128, 136, 142];

/** A model's triangles, each texture with its own pixels, so that several models are drawn in one picture. */
function own(src, o) {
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
function sheet(file, W, list) {
  const rows = list.map(([n, h, shots]) => K.tile(shots.map(([, o]) => K.render(o.tris ? null : (o.mdl ?? ship), { view: "orbit", width: W, height: h, background: BG, seq: 0, ...o })), n, shots.map(([t]) => t)));
  const total = rows.reduce((s, r) => s + r.height, 0), rgba = new Uint8Array(rows[0].width * total * 4);
  let y = 0;
  for (const r of rows) { rgba.set(r.rgba, y * r.width * 4); y += r.height; }
  writeFileSync(join(out, file), K.png(rows[0].width, total, rgba));
  console.log(join(out, file));
}
const NAMES = { 1: "Republic", 2: "Insurrection" }, mid = [-10, 0, 72];
sheet("turntable.png", 640, [1, 2].flatMap((skin) => [0, 180].map((from) => [4, 420, [0, 45, 90, 135].map((d) => [`${NAMES[skin]} ${from + d}`, { yaw: from + d, pitch: 14, skin, zoom: 1.85, target: [-28, 0, 74] }])])));
const beside = (skin, pose) => { const who = skin === 1 ? "MSR_Recon" : "merc"; return [...own(ship, { seq: 0, skin, pose }), ...player(who, [96, 84, 0]), ...player(who, [-70, 80, 0])]; };
sheet("sheet.png", 960, [
  [3, 520, [["Republic, beside players", { tris: beside(1), yaw: 38, pitch: 10, zoom: 2.2, target: mid }], ["hover", { yaw: 90, pitch: 2, skin: 1, zoom: 2.2, target: mid }], ["forward flight, the fans 80 degrees over", { yaw: 90, pitch: 2, skin: 1, zoom: 2.2, target: mid, pose: tilted(80) }]]],
  [3, 520, [["Insurrection, half way over", { yaw: 32, pitch: 16, skin: 2, zoom: 2.1, target: mid, pose: tilted(45) }], ["forward flight from behind", { yaw: 200, pitch: 16, skin: 2, zoom: 2.1, target: mid, pose: tilted(80) }], ["from below", { yaw: 30, pitch: -28, skin: 1, zoom: 2.0, target: mid }]]],
  [3, 640, [["cockpit, cannon, sight, pods", { yaw: 32, pitch: 12, skin: 1, zoom: 4.6, target: [100, 0, 58] }], ["a fan", { yaw: 60, pitch: 40, skin: 2, zoom: 5.0, target: [0, 80, 88] }], ["from above", { yaw: 40, pitch: 58, skin: 1, zoom: 1.8, target: mid }]]],
  [3, 520, [["damaged (skin 4)", { yaw: 38, pitch: 12, skin: 4, zoom: 2.2, target: mid }], ["heavily damaged (skin 8)", { yaw: 38, pitch: 12, skin: 8, zoom: 2.2, target: mid }], ["the wreck, burnt (its skin 0)", { mdl: wreck, yaw: 38, pitch: 18, zoom: 2.1, target: [-10, 0, 56] }]]],
]);
