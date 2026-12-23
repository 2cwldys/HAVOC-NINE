// node third.mjs <p_model> <out.png> <player:sequence:skin> ...   three views each
import { readFileSync, writeFileSync } from "node:fs"; import { K } from "./lib.mjs"; import { held, playerOf } from "./hands3.mjs";
const [f, out, ...list] = process.argv.slice(2), p = readFileSync(f), s = [], n = [];
for (const a of list) { const [pl, seq, skin] = a.split(":"), tris = held(playerOf(pl), p, seq, +(skin ?? 0)); for (const yaw of [40, 90, 320]) { s.push(K.render(null, { view: "orbit", yaw, pitch: 8, tris, width: 640, height: 800, zoom: +(process.env.Z ?? 1.05), ...(process.env.T ? { target: JSON.parse(process.env.T) } : {}), background: [104, 100, 96] })); n.push(`${pl} ${seq} ${yaw}`); } }
const t = K.tile(s, 6, n); writeFileSync(out, K.png(t.width, t.height, t.rgba));
