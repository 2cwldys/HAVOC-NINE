// The Insurgent with red shoulder pads, an extra beside the blue ones:   node build.mjs [sheet.png]
// The helmeted one, with red shoulder pads and red lenses:                node build.mjs --helm [sheet.png]
// (from ins_prole_helm.mdl, written to ../ins_prole_helm_red; its lenses are the texture 001A6AC6.bmp)
// It is ins_proletarian.mdl byte for byte (read, never written) but for its name and the blue entries of ins_prole_pauldron.bmp's palette,
// turned red at the same brightness. A player's model is chosen by its folder's name in this mod, never by a skin number, so this is a
// model of its own: models/player/ins_proletarian_red/ins_proletarian_red.mdl.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { K } from "../../vehicles/lib/vehicle.mjs";
const HERE = dirname(fileURLToPath(import.meta.url)), HELM = process.argv.includes("--helm"), SHEET = process.argv.slice(2).find((a) => a !== "--helm");
const FROM = HELM ? "ins_prole_helm" : "ins_proletarian", NAME = `${FROM}_red`, RED = HELM ? ["ins_prole_pauldron.bmp", "001A6AC6.bmp"] : ["ins_prole_pauldron.bmp"];
const OUT = join(HERE, "..", NAME, "new", NAME);
const old = readFileSync(join(HERE, "../../../../H9XASH/ts/models/player", FROM, `${FROM}.mdl`)), b = Buffer.from(old);
const n = b.readInt32LE(180), at = b.readInt32LE(184);
let changed = 0;
for (let i = 0; i < n; i++) {
  const o = at + i * 80, name = b.toString("latin1", o, b.indexOf(0, o)), w = b.readInt32LE(o + 68), h = b.readInt32LE(o + 72), pal = b.readInt32LE(o + 76) + w * h;
  if (!RED.includes(name)) continue;
  for (let k = 0; k < 256; k++) {
    const p = pal + k * 3, [r, g, bl] = b.subarray(p, p + 3), blue = bl - Math.min(r, g);
    if (blue < 18 || bl <= r) continue;
    const v = Math.min(255, bl * 1.02), low = r / bl, mid = g / bl;       // the brightest channel becomes red, green keeps a little of the pattern
    b[p] = Math.round(v); b[p + 1] = Math.round(v * (0.04 + 0.26 * mid * mid + 0.2 * low)); b[p + 2] = Math.round(v * (0.03 + 0.14 * mid * mid + 0.2 * low));
    changed++;
  }
}
b.fill(0, 8, 72); b.write(`${NAME}.mdl`, 8, "latin1");
mkdirSync(OUT, { recursive: true });
writeFileSync(join(OUT, `${NAME}.mdl`), b);
let diff = 0; for (let i = 72; i < b.length; i++) diff += b[i] !== old[i];
console.log(`${changed} colours turned red, ${diff} bytes differ after the name, ${b.length} bytes as before`);
for (const [e, r] of Object.entries(K.check?.(b) ?? {})) if (r?.errors) console.log(e, r.errors.length ?? r.errors, "errors");
if (SHEET) {
  const s = [], L = [], q = Math.max(0, K.sequences(b).findIndex((x) => x.name === "standard_idle"));
  for (const [t, m] of [["original, blue (stays the default)", old], ["red, the extra", b]]) for (const [v, o] of [["", { yaw: 25, zoom: 1.15, pitch: 4 }], ["from behind", { yaw: 205, zoom: 1.15, pitch: 6 }], ["close", { yaw: 35, zoom: 3, pitch: 14, dz: 22 }]]) {
    const r = K.posed(m, { seq: q }), z = r.tris.flatMap((x) => x.c.map((c) => c.p[2])), mid = (Math.min(...z) + Math.max(...z)) / 2;
    s.push(K.render(m, { tris: r.tris, view: "orbit", cull: true, background: [104, 112, 122], width: 640, height: 800, target: [0, 0, mid + (o.dz ?? 0)], ...o })); L.push(`${t} ${v}`);
  }
  const t = K.tile(s, 3, L); writeFileSync(SHEET, K.png(t.width, t.height, t.rgba));
}
