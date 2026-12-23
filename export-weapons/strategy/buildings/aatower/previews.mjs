// The Anti-Air Tower's pictures from the built model, as the game will draw shape and paint (not its light): previews\sheet.png, each 960 wide.
//   node previews.mjs [--out <folder>]
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { K } from "../../../sentrykit/build/bake.mjs";
const here = (p) => fileURLToPath(new URL(p, import.meta.url)), ROOT = here("../../../../"), a = process.argv.slice(2);
const out = a.includes("--out") ? a[a.indexOf("--out") + 1] : here("previews"), W = 960, BG = [128, 136, 142];
mkdirSync(out, { recursive: true });
const tower = readFileSync(here("st_aatower.mdl"));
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
const player = (name, at) => { const m = readFileSync(join(ROOT, `H9XASH/ts/models/player/${name}/${name}.mdl`)); const t = own(m, { seq: K.sequences(m).findIndex((s) => s.name === "idle_twohanded"), frame: 0 }); return shift(t, [at[0], at[1], -Math.min(...t.flatMap((q) => q.c.map((c) => c.p[2])))]); };
/** The tower with its head turned and its launchers raised, as the controllers do it. */
function aimed(yaw, lift) {
  const rest = K.posed(tower, { seq: 0, frame: 6 }).pose, R = Math.PI / 180, m = (o, r) => { const c = r; return [0, 1, 2].map((i) => [...c[i], o[i] - c[i][0] * o[0] - c[i][1] * o[1] - c[i][2] * o[2]]); };
  const cy = Math.cos(yaw * R), sy = Math.sin(yaw * R), cl = Math.cos(-lift * R), sl = Math.sin(-lift * R);
  const Y = m([0, 0, 0], [[cy, -sy, 0], [sy, cy, 0], [0, 0, 1]]), L = m([-2, 0, 66], [[cl, 0, sl], [0, 1, 0], [-sl, 0, cl]]);
  return rest.map((b, i) => (i === 0 ? b : i === 2 ? K.mul34(Y, K.mul34(L, b)) : K.mul34(Y, b)));
}
const rows = [];
const row = (h, shots) => rows.push(K.tile(shots.map(([, o]) => K.render(o.tris ? null : tower, { view: "orbit", width: W, height: h, background: BG, ...(o.tris ? {} : { seq: 0 }), ...o })), 3, shots.map(([t]) => t)));
const T = [0, 0, 54], z = 1.12;
for (const [skin, who, name] of [[3, "MSR_Recon", "Republic (skin 3)"], [6, "merc", "Insurrection (skin 6)"]]) {
  row(900, [[`${name}, aiming up, beside a player`, { tris: [...own(tower, { pose: aimed(14, 42), skin }), ...player(who, [22, 62])], yaw: 34, pitch: 9, target: [0, 18, 56], zoom: 1.05 }], ["front", { yaw: 0, pitch: 3, skin, target: T, zoom: z }], ["back", { yaw: 180, pitch: 5, skin, target: T, zoom: z }]]);
  row(900, [["left", { yaw: 90, pitch: 3, skin, target: T, zoom: z }], ["right", { yaw: -90, pitch: 3, skin, target: T, zoom: z }], ["from behind", { yaw: 215, pitch: 18, skin, target: T, zoom: z }]]);
}
row(900, [["neutral (skin 0)", { yaw: 35, pitch: 14, skin: 0, target: T, zoom: z }], ["damaged (skin 4)", { yaw: 35, pitch: 14, skin: 4, target: T, zoom: z }], ["heavily damaged, no power (skin 8, sequence 2)", { yaw: 35, pitch: 14, skin: 8, seq: 2, target: T, zoom: z }]]);
const total = rows.reduce((s, r) => s + r.height, 0), rgba = new Uint8Array(rows[0].width * total * 4);
let y = 0;
for (const r of rows) { rgba.set(r.rgba, y * r.width * 4); y += r.height; }
writeFileSync(join(out, "sheet.png"), K.png(rows[0].width, total, rgba));
