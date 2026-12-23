// The set pieces' paints (HAVOC 9): rust-red painted pipe, grey iron and rust, cracked concrete with soot runs, a dark ore,
// and the wear that goes with the skin families. Same contract as build/paint.mjs: (a, b, s, ...) -> rgb 0..1, where a and b are the
// layout's two world axes of the face (see build/lib.mjs), `s` is a seed, and `level` is the skin family (0 intact, 1 damaged).
import { W } from "../build/lib.mjs";
import { concrete, scorch, chips, crack, hole, rustOf, ironOf, BARE, RUSTBROWN, SOOT } from "../build/paint.mjs";

const { fbm, noise, mix, times, step } = W;

export const RUST = [0.42, 0.2, 0.11];      // a painted pipe, gone to rust
export const CONCRETE_BARE = [0.66, 0.65, 0.62]; // aggregate showing under the cement
export const ORE = [0.1, 0.09, 0.08];        // the spilled ore: a dark, lumpy stone

/** Damage: hairline cracks, chips to the bare metal or the aggregate, scorch, and (at level 1) a hole. `bare` is what shows. */
export function wear(c, a, b, s, level, bare = BARE) {
  if (level === 0) return scorch(c, a, b, s, 0.12);
  let out = times(c, crack(a, b, s, 1));
  out = mix(out, bare, chips(a, b, s + 1, 0.14) * 0.6);
  out = scorch(out, a, b, s + 3, 0.35);
  return hole(out, a, b, 4 + 2 * Math.sin(a * 0.3), 3, 1.6);
}

/** Pipe: grey iron on the ends and flanges, rust-red along the pipe, with long rust runs (they stretch along the pipe's length). */
export function pipeOf(axis, a, b, s, level) {
  if (axis === "x") return wear(ironOf(a, b, s), a, b, s, level);
  let c = times(RUST, 0.85 + 0.3 * (fbm(a * 0.5, b * 0.5, s, 3) - 0.5));
  const run = step(0.6, 0.78, fbm(a * 0.03, b * 0.9, s + 30, 3));
  c = mix(c, [0.2, 0.09, 0.05], run * 0.6);
  return wear(c, a, b, s, level);
}

/** Iron and rust: girders, rebar, wheels. `rustAmt` is how much rust blooms on it. */
export function ironRust(a, b, s, level, rustAmt = 0.5) {
  const bloom = step(0.6, 0.8, fbm(a * 2, b * 2, s + 8, 3)) * rustAmt * (0.5 + 0.5 * level);
  return wear(mix(ironOf(a, b, s), rustOf(a, b, s + 2), bloom), a, b, s, level);
}

/** Concrete: the mottle and pits of build/paint.mjs, with cracks and aggregate in the damaged skin. */
export function concreteOf(a, b, s, level) {
  return wear(concrete(a, b, s), a, b, s, level, CONCRETE_BARE);
}

/** A tower's concrete: soot runs down its face (long in z, short across), the damage as concreteOf. */
export function towerOf(a, b, s, level) {
  let c = concrete(a, b, s);
  const soot = step(0.55, 0.75, fbm(a * 0.7, b * 0.04, s + 70, 3));
  c = mix(c, SOOT, soot * 0.55);
  return wear(c, a, b, s, level, CONCRETE_BARE);
}

/** The spilled ore: a dark stone with rust flecks. */
export function oreOf(a, b, s) {
  const c = times(ORE, 0.8 + 0.4 * fbm(a * 2, b * 2, s, 3));
  const fleck = step(0.7, 0.85, noise(a * 3, b * 3, s + 5));
  return mix(c, [0.5, 0.27, 0.12], fleck * 0.7);
}

/** The ore car's body: rust-red sheet, blotched and scorched; a damaged one is burnt along its edges. */
export function carOf(a, b, s, level) {
  let c = times(RUST, 0.8 + 0.4 * fbm(a * 0.6, b * 0.6, s, 3));
  c = mix(c, RUSTBROWN, step(0.6, 0.8, fbm(a * 1.5, b * 1.5, s + 6, 3)) * 0.4);
  return wear(c, a, b, s, level);
}

