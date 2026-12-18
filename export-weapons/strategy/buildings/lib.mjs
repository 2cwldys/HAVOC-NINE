// The Strategy buildings (HAVOC 9): what the six models share. Each building is a spec { name, parts, textures } that
// build/lib.mjs's propMdl writes; this file holds the skin scheme, the team panels, the wear and the scene for the previews.
//
// THE SKINS. A building has nine skin families, and the family is  skin = 3 * team + stage:
//   team   0 neutral grey, 1 MSR blue, 2 Insurrection red (the side number st_build uses: 1 MSR, 2 Insurrection; st_beacon
//          uses the same 0, 1, 2)
//   stage  0 intact; 1 damaged (cracks, chipped paint, soot); 2 heavily damaged (heavy scorch, holes, rust)
// st_build (include\st_field.inc, St_StageSkin) shows only the stage: skin 0 at 75% health and up, skin 1 from 75 down to
// 25%, skin 2 under 25% (and the wreck). So skins 0, 1, 2 are the neutral family that st_build uses now; the team families
// (3 to 8) need st_build to add 3 * side to its skin. See README.txt.
import { S, block, bar, trisOf, propMdl, writeProp, W } from "../build/lib.mjs";
import { concrete, canvas, olive, sheetSteel, hazard, scorch, chips, crack, hole, BLACK, SOOT, RUSTBROWN, OLIVE, rustOf } from "../build/paint.mjs";
const { fbm, mix, times, step } = W;
export { S, block, bar, trisOf, propMdl, writeProp, W, concrete, canvas, olive, sheetSteel, hazard, scorch, BLACK, SOOT, RUSTBROWN, OLIVE, rustOf, fbm, mix, times, step };

export const SUFFIX = ["", "_dmg", "_wreck", "_msr", "_msr_dmg", "_msr_wreck", "_ins", "_ins_dmg", "_ins_wreck"];
export const TEAM = [[0.4, 0.4, 0.38], [0.13, 0.3, 0.62], [0.62, 0.13, 0.1]];
export const teamOf = (f) => Math.floor(f / 3);
export const stageOf = (f) => f % 3;

/** A texture of a building in the nine families. paint(axis, a, b, f) gives [r, g, b] 0..1 (f the family, a and b the zone's axes). */
export const tex = (file, paint, flags = 0, suffixes = SUFFIX) => ({ file, suffixes, flags, paint });
export const inRect = (a, b, a0, a1, b0, b1) => a >= a0 && a <= a1 && b >= b0 && b <= b1;

/** Wear by stage (0 intact, 1 damaged, 2 heavily damaged): cracks, chips to the base, soot, and holes at the worst. */
export function wear(c, a, b, s, stage, base = [0.6, 0.6, 0.57]) {
  if (stage <= 0) return c;
  let out = times(c, crack(a, b, s, stage));
  const chip = chips(a, b, s + stage, 0.12 * stage);
  out = mix(out, base, chip * 0.7);
  out = mix(out, RUSTBROWN, chip * step(0.55, 0.8, fbm(a * 3, b * 3, s + 5, 2)) * (stage - 0.5) * 0.9);
  out = scorch(out, a, b, s + 3, 0.22 * stage);
  if (stage >= 2) out = hole(out, a, b, 6 + 3 * Math.sin(b), 6, 2.4);
  return out;
}

/** A team panel: the side's colour, worn by the family's stage. */
export function panel(a, b, s, f, light = 1) {
  const c = times(TEAM[teamOf(f)], light * (0.9 + 0.2 * (fbm(a * 0.5, b * 0.5, s, 3) - 0.5)));
  return wear(c, a, b, s, stageOf(f), [0.55, 0.55, 0.52]);
}

/** The scene for the previews only: the building beside a 72-unit player (a box 32 square, 72 tall), not a deliverable. */
export function sceneOf(spec) {
  let maxX = -Infinity;
  for (const p of spec.parts) for (const t of p.tris) for (const c of t) maxX = Math.max(maxX, c.p[0]);
  const man = trisOf([block(maxX + 40, maxX + 72, -16, 16, 0, 72, { bevel: 2 })]);
  const ref = tex("st_ref", (axis, a, b, f) => wear([0.66, 0.65, 0.62], a, b, 91, stageOf(f)));
  return { name: `${spec.name}_scene`, parts: [...spec.parts, { tex: "st_ref", tris: man }], textures: { ...spec.textures, st_ref: ref } };
}
