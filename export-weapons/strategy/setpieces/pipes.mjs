// The industrial pipe (HAVOC 9's Rustwater set pieces): a rust-red pipe 64 across (32 radius), lying on the ground, with a flanged end
// and a flange in the middle, and a broken far end (its last rings cut to a jagged, irregular break, so the bore is open).
//   st_pipe.mdl          straight: 256 long, the flange 80 across, the broken end at +x
//   st_pipe_broken.mdl   bent and broken: the same pipe, a bend of about 40 degrees in plan, the broken end at the bend's far end
// Two skins: 0 intact (soot on the ends, rust runs), 1 damaged (cracked, chipped to the iron, a hole).
import { S, sweepOf, grounded, propMdl, rng } from "./lib.mjs";
import { pipeOf, ironRust } from "./paint.mjs";

const R = 32, SIDES = 12, FLANGE = 40;

/** The pipe's section at path point i of `count`: a circle of R, its corners pulled in on the last two rings for the broken end.
 *  (SMAK calls a profile as (i, u, s, totalLength); the path's point count is ours.) */
function section(broken, seed, count) {
  const r = rng(seed);
  const scale = Array.from({ length: SIDES }, () => 0.45 + 0.55 * r());
  const near = Array.from({ length: SIDES }, () => 0.8 + 0.2 * r());
  return (i) => {
    const last = i === count - 1;
    const k = last ? scale : i === count - 2 ? near : null;
    return Array.from({ length: SIDES }, (_, c) => {
      const t = (2 * Math.PI * c) / SIDES;
      const f = broken && k ? k[c] : 1;
      return [R * f * Math.cos(t), R * f * Math.sin(t)];
    });
  };
}

/** A flange: a disc of FLANGE, `t` thick, along x from x0 (at height R). */
const flange = (x0, t) => S.cyl(S.place([x0, 0, R], [1, 0, 0]), FLANGE, 0, t, { n: SIDES });

function pipe({ name, path, broken, flanges, seed }) {
  const body = sweepOf(section(broken, seed, path.length), path, {});
  const parts = [{ tex: name, tris: body }];
  for (const [x0, t] of flanges) parts.push({ tex: name, tris: trisOfSolid(flange(x0, t)) });
  return grounded(parts);
}

/** The triangles of one solid, as [[{ p }]]. */
const trisOfSolid = (solid) => S.trisOf(solid).map((t) => t.map((c) => ({ p: c.p })));

const SKINS = ["", "_dmg"];

export function pipes() {
  const straight = pipe({
    name: "st_pipe",
    path: [[-128, 0, R], [-80, 0, R], [-32, 0, R], [32, 0, R], [80, 0, R], [128, 0, R]],
    broken: true,
    flanges: [[-128, 10], [-6, 12]],
    seed: 17,
  });
  const bent = pipe({
    name: "st_pipe_broken",
    path: [[-128, 0, R], [-72, 0, R], [-24, 4, R], [12, 18, R], [44, 42, R], [62, 72, R]],
    broken: true,
    flanges: [[-128, 10]],
    seed: 29,
  });
  const make = (name, parts) => propMdl({
    name,
    parts,
    textures: {
      [name]: {
        file: name,
        suffixes: SKINS,
        paint: (axis, a, b, level) => pipeOf(axis, a, b, 61, level),
      },
    },
  });
  return [
    { prop: make("st_pipe", straight), file: "st_pipe.mdl" },
    { prop: make("st_pipe_broken", bent), file: "st_pipe_broken.mdl" },
  ];
}
