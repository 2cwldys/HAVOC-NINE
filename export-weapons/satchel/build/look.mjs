// The shapes looked at on their own, before any model: node look.mjs <out.png>
import { writeFileSync, mkdirSync } from "node:fs"; import { tmpdir } from "node:os";
import { K, pictured, count } from "./lib.mjs"; import { charge, detonator } from "./shape.mjs"; import { colourOf, lamp, counter, bars } from "./paints.mjs";
const src = new URL("../source/", import.meta.url).pathname.slice(1), shots = [], names = [];
const flat = { lamp, screen: counter, bars };
for (const [n, all, size] of [["charge", charge(), 512], ["det", detonator(), 256], ["low", charge({ low: true }), 256]]) {
  const s = pictured(all, { size, from: 14, cache: `${src}look_${n}.tmp.json`, colour: colourOf, flat, rays: 10, reach: 3 }); console.log(n, s.count, s.density.toFixed(1));
  const tris = s.keys.flatMap((k) => { const q = s.pictures[n === "low" ? 1 : 0][k], rgba = new Uint8Array(q.width * q.height * 4); for (let i = 0; i < q.width * q.height; i++) rgba.set([...q.rgb.subarray(i * 3, i * 3 + 3), 255], i * 4); const tex = { name: k, width: q.width, height: q.height, rgba, flags: k === "main" ? 0 : 4 }; return s.tris[k].flatMap((p) => p.tris.map((t) => { const nn = K.solids.unit(K.solids.cross(K.solids.sub(t[1].p, t[0].p), K.solids.sub(t[2].p, t[0].p))); return { tex, c: [t[0], t[2], t[1]].map((c) => ({ p: c.p, u: c.uv[0] * tex.width, v: c.uv[1] * tex.height, n: nn })) }; })); });
  for (const [yaw, pitch] of [[180, 8], [140, 25], [20, 15]]) { shots.push(K.render(null, { view: "orbit", yaw, pitch, tris, width: 800, height: 640, zoom: 1.3, background: [104, 100, 96] })); names.push(`${n} ${yaw}`); }
}
const t = K.tile(shots, 3, names); writeFileSync(process.argv[2], K.png(t.width, t.height, t.rgba));
