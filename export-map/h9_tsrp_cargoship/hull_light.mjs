// The outside of a ship: lights all round it for the compile, and a check that no part of the hull is left black.
// Both work from the ship's own shape, so every ship gets them without numbers of its own.
import { fileURLToPath, pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { readFileSync } from "node:fs";
const SMAK = process.env.SMAK ? pathToFileURL(resolve(process.env.SMAK) + "/").href : new URL("../../SMAK/", import.meta.url).href;
const HERE = fileURLToPath(new URL("./", import.meta.url));
const M = SMAK;
const { readBsp, faceLightmap, contentsAt } = await import(M + "core/maps/bsp.mjs");
const { traceSolid } = await import(M + "check/maps/skygaps.mjs");

/** The places of the lights: on a box `away` units outside the ship's, about `step` apart. */
export function hullLightPlaces(min, max, { away = 260, step = 420 } = {}) {
  const lo = min.map((v) => v - away), hi = max.map((v) => v + away), n = lo.map((v, i) => Math.max(1, Math.round((hi[i] - v) / step)));
  const at = (i, k) => Math.round(lo[i] + ((hi[i] - lo[i]) * k) / n[i]), out = [];
  for (let x = 0; x <= n[0]; x++) for (let y = 0; y <= n[1]; y++) for (let z = 0; z <= n[2]; z++)
    if ([x, y, z].some((v, i) => v === 0 || v === n[i])) out.push([at(0, x), at(1, y), at(2, z)]);
  return out;
}

/** The outside faces of the ship with their light: [{ model, face, area, light, at, normal }]. */
export function hullFaces(bsp, only = null) {
  const out = [], head = bsp.models[0].headNodes[0], G = Math.PI * (3 - Math.sqrt(5));
  const rays = Array.from({ length: 48 }, (_, i) => { const z = 1 - (2 * i + 1) / 48, r = Math.sqrt(1 - z * z); return [r * Math.cos(i * G), r * Math.sin(i * G), z]; });
  bsp.models.forEach((m, model) => {
    for (let f = m.firstFace; f < m.firstFace + m.faceCount; f++) {
      const face = bsp.faces[f], p = bsp.planes[face.plane], normal = p.normal.map((v) => (face.side ? -v : v)), pts = [];
      for (let e = 0; e < face.edgeCount; e++) { const s = bsp.surfedges[face.firstEdge + e], d = bsp.edges[Math.abs(s)]; pts.push(bsp.vertices[Array.isArray(d) ? d[s < 0 ? 1 : 0] : s < 0 ? (d.b ?? d.end) : (d.a ?? d.start)]); }
      const c = [0, 1, 2].map((k) => pts.reduce((a, q) => a + q[k], 0) / pts.length), from = c.map((v, k) => v + normal[k] * 2);
      if (contentsAt(bsp, from) === -2) continue;
      // outside: some way out of the ship, and more than a look through a window
      const free = rays.filter((r) => r[0] * normal[0] + r[1] * normal[1] + r[2] * normal[2] > 0.1 && !traceSolid(bsp, head, from, from.map((v, k) => v + r[k] * 6000))).length;
      if (free < 5) continue;
      let area = 0;
      for (let i = 2; i < pts.length; i++) { const a = pts[i - 1].map((v, k) => v - pts[0][k]), b = pts[i].map((v, k) => v - pts[0][k]); area += Math.hypot(a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]) / 2; }
      const lm = faceLightmap(bsp, f), rgb = lm?.styles.find((s) => s.style === 0)?.rgb;
      const light = rgb ? rgb.reduce((a, v) => a + v, 0) / rgb.length : 0;
      out.push({ model, face: f, area, light, at: c.map(Math.round), normal: normal.map((v) => +v.toFixed(1)) });
    }
  });
  return out;
}

/** A line on the hull's light and the dark parts; `dark`: the light (0-255) under which a face counts as black. */
export function hullLightReport(bsp, dark = 20) {
  const all = hullFaces(bsp), sum = all.reduce((a, f) => a + f.area, 0), low = all.filter((f) => f.light < dark && f.area > 64).sort((a, b) => b.area - a.area);
  const mean = all.reduce((a, f) => a + f.light * f.area, 0) / sum;
  return { faces: all.length, mean, darkShare: low.reduce((a, f) => a + f.area, 0) / sum, low, all };
}
if (process.argv[1]?.endsWith("hull_light.mjs")) {
  const r = hullLightReport(readBsp(readFileSync(process.argv[2])));
  const v = r.all.map((f) => f.light).sort((a, b) => a - b);
  console.log("outside faces", r.faces, "mean light", r.mean.toFixed(1), "black share", (r.darkShare * 100).toFixed(1) + "%", "quartiles", [0.1, 0.25, 0.5, 0.75, 0.9].map((q) => v[Math.floor(q * v.length)].toFixed(0)).join(" "));
  for (const f of r.low.slice(0, 14)) console.log(" model", f.model, "area", Math.round(f.area), "light", f.light.toFixed(1), "at", f.at.join(" "), "facing", f.normal.join(" "));
}
