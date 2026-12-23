// quick looks through the eye: node eye.mjs <v_model> <out.png> <columns> seq:frame[:skin] ...
import { readFileSync, writeFileSync } from "node:fs"; import { K } from "./lib.mjs";
const [f, out, cols, ...at] = process.argv.slice(2), b = readFileSync(f), W = +(process.env.W ?? 800);
const s = at.map((a) => { const [seq, frame, skin] = a.split(":").map(Number); return K.render(b, { view: "first", screen: "16:9", fov: 90, width: W, height: W * 9 / 16, seq, frame, skin: skin || 0 }); });
const t = K.tile(s, +cols, at); writeFileSync(out, K.png(t.width, t.height, t.rgba));
