// The shape looked at on its own, before any model: node look.mjs <out.png>
import { writeFileSync } from "node:fs"; import { fileURLToPath } from "node:url";
import { K, pictured } from "../../satchel/build/lib.mjs"; import { launcher } from "./shape.mjs"; import { colourOf, lamp } from "./paints.mjs";
const src = fileURLToPath(new URL("../source/", import.meta.url)), shots = [], names = [];
for (const [n, size, side] of [["full", 512, 0], ["low", 384, 1]]) {
  const s = pictured(launcher({ low: n === "low" }), { size, from: 12, cache: `${src}layout_${n}.json`, colour: colourOf, flat: { lamp }, rays: 10, reach: 3 }); console.log(n, s.count, s.density.toFixed(1));
  const tris = s.keys.flatMap((k) => { const q = s.pictures[side][k], rgba = new Uint8Array(q.width * q.height * 4); for (let i = 0; i < q.width * q.height; i++) rgba.set([...q.rgb.subarray(i * 3, i * 3 + 3), 255], i * 4); const tex = { name: k, width: q.width, height: q.height, rgba, flags: k === "main" ? 0 : 4 }; return s.tris[k].flatMap((p) => p.tris.map((t) => { const nn = K.solids.unit(K.solids.cross(K.solids.sub(t[1].p, t[0].p), K.solids.sub(t[2].p, t[0].p))); return { tex, c: [t[0], t[2], t[1]].map((c) => ({ p: c.p, u: c.uv[0] * tex.width, v: c.uv[1] * tex.height, n: nn })) }; })); });
  for (const [yaw, pitch] of [[90, 5], [140, 25], [40, 12], [250, 20]]) { shots.push(K.render(null, { view: "orbit", yaw, pitch, tris, width: 1300, height: 620, zoom: 1.4, background: [104, 100, 96] })); names.push(`${n} ${yaw}`); }
}
const t = K.tile(shots, 2, names); writeFileSync(process.argv[2], K.png(t.width, t.height, t.rgba));
