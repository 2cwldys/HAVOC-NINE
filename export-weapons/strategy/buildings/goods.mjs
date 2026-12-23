// The supply lorry's load (vehicles/supply/new/st_supply.mdl, bodypart "load"), taken apart into its crates, barrels, sacks, cans and tyre, so
// that the same goods can stand elsewhere (the Supply Depot). Each piece stands square, its middle over the origin, its foot at 0.
import { readFileSync } from "node:fs"; import { join } from "node:path";
import { K, ROOT } from "../build/lib.mjs";
const MDL = readFileSync(join(ROOT, "export-weapons/strategy/vehicles/supply/new/st_supply.mdl")), SRC = join(ROOT, "export-weapons/strategy/vehicles/supply/source");
const pic = (file) => { const t = K.unbmp(readFileSync(join(SRC, file))); return { name: file, width: t.width, height: t.height, pixels: t.pixels, palette: t.palette, flags: 0 }; }; // prettier-ignore
export const GOODS = pic("st_supply_load.bmp"), BURNT = pic("st_supply_loadb.bmp");

const tris = K.posed(MDL, { seq: 0, frame: 0, body: 3 }).tris.filter((t) => t.tex.name === GOODS.name);
const key = (c) => c.p.map((v) => v.toFixed(1)).join(), up = tris.map((_, i) => i), root = (i) => { while (up[i] !== i) i = up[i]; return i; }, first = new Map(); // prettier-ignore
tris.forEach((t, i) => t.c.forEach((c) => { const k = key(c); first.has(k) ? (up[root(i)] = root(first.get(k))) : first.set(k, i); })); // prettier-ignore
const groups = new Map();
tris.forEach((t, i) => { const r = root(i); (groups.get(r) ?? groups.set(r, []).get(r)).push(t); }); // prettier-ignore

function squared(list) {
  let T = list.map((t) => t.c.map((c) => ({ p: [...c.p], uv: [c.u / GOODS.width, c.v / GOODS.height] })));
  if (list.length === 10) { // a crate: its lid's edge along x
    const top = T.map((t) => [t, Math.min(...t.map((c) => c.p[2]))]).sort((a, b) => b[1] - a[1])[0][0], e = [0, 1, 2].map((k) => [0, 1].map((x) => top[(k + 1) % 3].p[x] - top[k].p[x])).sort((a, b) => Math.hypot(...a) - Math.hypot(...b))[1]; // prettier-ignore
    let r = Math.atan2(e[1], e[0]); r -= Math.round(r / (Math.PI / 2)) * (Math.PI / 2); // the least turn
    T = turned(T, -r);
  }
  const P = T.flat().map((c) => c.p), lo = [0, 1, 2].map((k) => Math.min(...P.map((p) => p[k]))), hi = [0, 1, 2].map((k) => Math.max(...P.map((p) => p[k])));
  return { tris: T.map((t) => [...t].reverse().map((c) => ({ ...c, p: [c.p[0] - (lo[0] + hi[0]) / 2, c.p[1] - (lo[1] + hi[1]) / 2, c.p[2] - lo[2]] }))), size: hi.map((v, k) => v - lo[k]) };
}
const turned = (T, r) => { const c = Math.cos(r), s = Math.sin(r); return T.map((t) => t.map((q) => ({ ...q, p: [q.p[0] * c - q.p[1] * s, q.p[0] * s + q.p[1] * c, q.p[2]] }))); }; // prettier-ignore
export const PIECES = [...groups.values()].map(squared);
/** Piece n with its foot's middle at (x, y, z), turned `yaw` degrees; `tip` lays it over about x first (90: on its side), `size` scales it. */
export function put(n, x, y, z = 0, yaw = 0, { tip = 0, size = 1 } = {}) {
  let T = PIECES[n].tris;
  if (tip) {
    const h = PIECES[n].size[2]; // laid over, its underside shows, which the lorry's load leaves out: its lid again, the other way round
    T = [...T, ...T.filter((t) => t.every((q) => q.p[2] > h - 1.5)).map((t) => [...t].reverse().map((q) => ({ ...q, p: [q.p[0], q.p[1], h - q.p[2]] })))];
    const c = Math.cos((tip * Math.PI) / 180), s = Math.sin((tip * Math.PI) / 180);
    T = T.map((t) => t.map((q) => ({ ...q, p: [q.p[0], q.p[1] * c - q.p[2] * s, q.p[1] * s + q.p[2] * c] })));
    const P = T.flat().map((q) => q.p), low = Math.min(...P.map((p) => p[2])), mid = (Math.min(...P.map((p) => p[1])) + Math.max(...P.map((p) => p[1]))) / 2;
    T = T.map((t) => t.map((q) => ({ ...q, p: [q.p[0], q.p[1] - mid, q.p[2] - low] })));
  }
  return turned(T, (yaw * Math.PI) / 180).map((t) => t.map((q) => ({ ...q, p: [q.p[0] * size + x, q.p[1] * size + y, q.p[2] * size + z] })));
}
