// The plan from above, before any compile: the ground's relief, coloured by what it wears and lit from the north-west, and the plan's
// places in out/layout.json. layout.py writes the names, zones, nodes and ways over it.
//   node layout.mjs [pixels]      out/layout-relief.png (1408 unless told: 16 units a pixel) and out/layout.json
//   python layout.py              out/layout.png, labelled
import { mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { K, OUT } from "./lib.mjs";
import * as P from "./plan.mjs";
mkdirSync(OUT, { recursive: true });
const W = Number(process.argv[2]) || 1408, E = P.EDGE, per = (2 * E) / W;
const COLOUR = { st_dust: [150, 128, 98], st_ash: [78, 72, 66], st_bed: [176, 156, 120], st_rock: [118, 98, 82], st_slag: [62, 52, 48], st_sludge: [112, 156, 44], st_track: [128, 114, 94], st_pad: [150, 150, 144], st_tailings: [190, 180, 152], st_rust: [128, 78, 56], st_channel: [150, 146, 138] };
const rgba = new Uint8Array(W * W * 4), sun = [-0.5, 0.5, 0.72].map((v, _, a) => v / Math.hypot(...a));
for (let py = 0; py < W; py++) for (let px = 0; px < W; px++) {
  const x = -E + (px + 0.5) * per, y = E - (py + 0.5) * per, h = per;
  const dx = (P.ground(x + h, y) - P.ground(x - h, y)) / (2 * h), dy = (P.ground(x, y + h) - P.ground(x, y - h)) / (2 * h);
  const n = [-dx, -dy, 1].map((v, _, a) => v / Math.hypot(...a)), lit = 0.45 + 0.75 * Math.max(0, n[0] * sun[0] + n[1] * sun[1] + n[2] * sun[2]);
  const z = P.ground(x, y), c = COLOUR[P.surface(x, y, n[2])] ?? [255, 0, 255], height = 0.85 + 0.25 * Math.max(-1, Math.min(1, z / 1600));
  const i = (py * W + px) * 4;
  for (let k = 0; k < 3; k++) rgba[i + k] = Math.max(0, Math.min(255, Math.round(c[k] * lit * height)));
  rgba[i + 3] = 255;
}
writeFileSync(join(OUT, "layout-relief.png"), K.png(W, W, rgba));
writeFileSync(join(OUT, "layout.json"), JSON.stringify({ pixels: W, ...P.layout() }, null, 1));
console.log(`out/layout-relief.png (${W} px, ${per} units a pixel) and out/layout.json`);
