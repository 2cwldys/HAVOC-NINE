// a hold looked at without building: node try.mjs <v_model> <out.png> <columns> '<moment>|<look>' ...   moment: hold.mjs's at(); look: K.render's
import { readFileSync, writeFileSync } from "node:fs"; import { K, A, rig } from "./lib.mjs"; import { at } from "./hold.mjs";
const [f, out, cols, ...list] = process.argv.slice(2), b = readFileSync(f), W = +(process.env.W ?? 800);
const s = list.map((a) => { const [m, l] = a.split("|"), o = l ? { background: [104, 100, 96], ...JSON.parse(l) } : { view: "first", screen: "16:9", fov: 90 }; return K.render(b, { pose: A.matricesOf(rig, at(JSON.parse(m || "{}"))), width: W, height: W * 9 / 16, ...o }); });
const t = K.tile(s, +cols, list.map((a) => a.slice(0, 40))); writeFileSync(out, K.png(t.width, t.height, t.rgba));
