// st_supplycrate.mdl (HAVOC 9 Strategy): what a destroyed supply lorry leaves on the ground for either side to fetch: a heap of its own
// goods (goods.mjs, each heap with a hazard-edged steel box that shows from above; a little smaller, lightly scorched) on a pallet, in a patch of ash. Bodypart 1 "heap": 0 small, 1 medium, 2 large
// (pev->body = 0..2). One skin, neutral: both sides may take it. Origin: the heap's middle, at the ground; the ash goes 14 under it, so
// that on a slope the low side shows a bank of ash and no gap. Run: node buildings/supplycrate.mjs <file.mdl> writes it there.
import { writeFileSync } from "node:fs";
import { K, propMdl, indexed } from "../build/lib.mjs";
import { S, block, bar, trisOf, tex, mix, times, fbm, step } from "./lib.mjs";
import { GOODS, BURNT, put } from "./goods.mjs";

const TOP = 5, SIZE = 0.82; // the pallet's top; the goods' scale
const DRAWN = { large: 0.9 }; // a heap drawn in as a whole, so that it stays on its pallet
/** [piece, x, y, z, yaw, tip] */
const HEAPS = {
  small: [[13, -6, -6, TOP, 5], [5, 16, -5, TOP, 0], [19, 2, 15, TOP, 5], [6, -16, 14, TOP, 30], [35, -7, -5, TOP + 16.6, 25]],
  medium: [[26, -7, -4, TOP, 0], [16, 17.5, -13, TOP, 0], [5, 18, 9, TOP, 0, 90], [6, -3, 21, TOP, 80], [35, -12, -9, TOP + 17.8, 80], [19, -3, 6, TOP + 17.8, 10]],
  large: [[24, -6, -7, TOP, 3], [13, -8, -8, TOP + 21.3, 14], [16, 19.5, -15, TOP, 0], [5, 20, 2, TOP, 90], [15, 14, 19, TOP, 40], [19, -11, 18, TOP, 4], [20, -10, 18, TOP + 7.5, 95], [6, 9, 8, TOP + 21.3, 60]],
};

export function supplycrate() {
  const ring = (r, k) => Array.from({ length: 9 }, (_, i) => { const a = (i / 9) * 2 * Math.PI, q = r * (1 + k * Math.sin(i * 2.4)); return [q * Math.cos(a), q * Math.sin(a)]; }); // prettier-ignore
  const ash = [{ place: { at: [0, 0, 0], X: [1, 0, 0], Y: [0, 1, 0], Z: [0, 0, 1] }, rings: [{ z: -14, poly: ring(35, 0.06) }, { z: 1.4, poly: ring(27, 0.06) }], mat: "dark" }];
  const w = 21;
  const wood = [block(-w, w, -w, w, 3, TOP), ...[-1, 0, 1].map((k) => block(-w, w, k * 18 - 2, k * 18 + 2, 0, 3)), bar([19, -25, 1.8], [25, 6, 5], 4, 1.2), bar([-26, -14, 1.6], [-20, 22, 6], 4, 1.2)]; // the last two: boards torn off
  // the lorry's picture, soot over it in patches
  const n = GOODS.width, soot = new Uint8Array(n * GOODS.height * 3), at = (t, i) => [0, 1, 2].map((k) => t.palette[t.pixels[i] * 3 + k]);
  for (let i = 0; i < n * GOODS.height; i++) {
    const m = 0.05 + 0.5 * step(0.48, 0.72, fbm((i % n) * 0.022, Math.floor(i / n) * 0.022, 41, 3)), a = at(GOODS, i), b = at(BURNT, i);
    for (let k = 0; k < 3; k++) soot[i * 3 + k] = Math.round(a[k] * (1 - m) + b[k] * m);
  }
  return {
    name: "st_supplycrate",
    layout: "packed",
    given: { goods: [{ ...indexed({ width: n, height: GOODS.height, rgb: soot }, "st_scrate_goods.bmp"), flags: 0 }] },
    extra: [{ name: "heap", models: Object.entries(HEAPS).map(([name, list, k = DRAWN[name] ?? 1]) => ({ name, meshes: [{ tex: "goods", tris: list.flatMap(([p, x, y, z, yaw, tip = 0]) => put(p, x * k, y * k, TOP + (z - TOP) * k, yaw, { tip, size: SIZE * k })) }] })) }],
    parts: [{ tex: "st_scrate_ash", tris: trisOf(ash) }, { tex: "st_scrate_wood", tris: trisOf(wood) }],
    textures: {
      st_scrate_ash: tex("st_scrate_ash", (axis, a, b) => mix(mix([0.2, 0.18, 0.16], [0.09, 0.08, 0.075], step(0.4, 0.65, fbm(a * 0.12, b * 0.12, 51, 3))), [0.42, 0.4, 0.37], 0.6 * step(0.62, 0.8, fbm(a * 0.5, b * 0.5, 53, 3))), 0, [""], { size: 64 }),
      st_scrate_wood: tex("st_scrate_wood", (axis, a, b) => {
        const t = ((a / 6) % 1 + 1) % 1;
        let c = times([0.56, 0.43, 0.27], 0.8 + 0.3 * K.workshop.rand(Math.floor(a / 6), 3, 57) + 0.25 * (fbm(a * 0.9, b * 0.06, 57, 3) - 0.5));
        if (axis === "z" && t < 0.16) c = times(c, 0.3);
        return mix(c, [0.08, 0.07, 0.06], 0.7 * step(0.56, 0.76, fbm(a * 0.07, b * 0.07, 59, 3)));
      }, 0, [""], { size: 128 }),
    },
  };
}

if (process.argv[1]?.endsWith("supplycrate.mjs")) {
  const p = propMdl(supplycrate());
  writeFileSync(process.argv[2], p.mdl);
  console.log(process.argv[2], p.mdl.length, "bytes", p.warnings, [0, 1, 2].map((body) => K.posed(p.mdl, { seq: 0, frame: 0, body }).tris.length));
}
