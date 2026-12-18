// The geometry the Strategy set pieces share (HAVOC 9): SMAK's sweeps, turns and bends of solids, the grounding, and a seeded
// generator for the scrap. Every piece is built upright (z up, its foot on z = 0), turned as a whole where it lies on its side,
// then grounded: its lowest corner on z = 0 and its middle on x and y = 0. The writer and the layout are build/lib.mjs's.
//   sweepOf(profile, path, opts)   a 2-D profile swept along a path (SMAK's sweepTris), as [[{ p }]]
//   mapTris(tris, f)               every corner through f (a turn, a bend, a twist)
//   rollX(ang, y0, z0)             a turn about the x axis through (y0, z0), as a function of a point
//   grounded(parts)                the parts moved so the whole stands on z = 0, centred on x and y
//   boundsOf(tris)                 { lo, hi } of the corners
//   rng(seed)                      a deterministic generator in [0, 1): the same scrap every build
export { S, block, bar, trisOf, propMdl, writeProp, OUT } from "../build/lib.mjs";
import { S } from "../build/lib.mjs";

export const sweepOf = (profile, path, opts) => S.sweepTris(profile, path, opts).map((t) => t.map((c) => ({ p: c.p })));

export const mapTris = (tris, f) => tris.map((t) => t.map((c) => ({ p: f(c.p) })));

export const rollX = (ang, y0 = 0, z0 = 0) => ([x, y, z]) => {
  const c = Math.cos(ang), s = Math.sin(ang), dy = y - y0, dz = z - z0;
  return [x, y0 + dy * c - dz * s, z0 + dy * s + dz * c];
};

export function boundsOf(tris) {
  const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity];
  for (const t of tris) for (const c of t) for (let k = 0; k < 3; k++) { lo[k] = Math.min(lo[k], c.p[k]); hi[k] = Math.max(hi[k], c.p[k]); } // prettier-ignore
  return { lo, hi };
}

export function grounded(parts) {
  const { lo, hi } = boundsOf(parts.flatMap((p) => p.tris));
  const d = [-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2]];
  return parts.map((p) => ({ ...p, tris: mapTris(p.tris, ([x, y, z]) => [x + d[0], y + d[1], z + d[2]]) }));
}

export const rng = (seed) => () => ((seed = (seed * 16807) % 2147483647) / 2147483647);
