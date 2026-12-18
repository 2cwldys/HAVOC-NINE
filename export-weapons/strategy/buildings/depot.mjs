// st_depot.mdl (HAVOC 9 Strategy): the Repair and Refit Depot. A 192-square concrete pad, 16 high, with hazard edging. Three
// fuel tanks on the west side (team band round each), a steel ammo rack with crates along the north edge, and a repair arm on
// a pillar in the east: a boom with a clamp head over the pad, where the vehicles park in front (+x). Origin: the middle of
// the pad at ground level. 192 square (x, y). About 120 tall at the arm's top. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, wear, panel, olive, sheetSteel, hazard, concrete, times, stageOf, mix, OLIVE } from "./lib.mjs";

const H = 96, SLAB = 16;

export function depot() {
  // the pad, with a hazard border round its top edge (the apron of the depot's bay)
  const pad = [block(-H, H, -H, H, 0, SLAB, { bevel: 2 })];
  // three fuel tanks (cylinders) on the west side, each on a cradle, with two braces to the pad
  const TANKS = [[-58, -52], [-58, 4], [-14, -52]];
  const tanks = TANKS.map(([x, y]) => S.tube([x, y, SLAB], [x, y, SLAB + 62], 18, { n: 10 }));
  const caps = TANKS.map(([x, y]) => S.tube([x, y, SLAB + 62], [x, y, SLAB + 66], 12, { n: 10 }));
  const cradles = TANKS.flatMap(([x, y]) => [block(x - 22, x + 22, y - 3, y + 3, SLAB, SLAB + 4), block(x - 22, x + 22, y - 3, y + 3, SLAB + 40, SLAB + 42)]);
  const pipes = [bar([-58, -52, SLAB + 50], [-14, -52, SLAB + 50], 2.6, 2.6), bar([-58, -52, SLAB + 50], [-58, 4, SLAB + 50], 2.6, 2.6)];
  // the ammo rack along the north edge: two steel uprights and three shelves, with crates on the shelves
  const RX0 = 16, RX1 = 84, RY = 76;
  const rack = [
    ...[RX0, RX1].map((x) => bar([x, RY, SLAB], [x, RY, SLAB + 48], 3, 3)),
    ...[SLAB + 4, SLAB + 26, SLAB + 46].map((z) => block(RX0, RX1, RY - 10, RY + 2, z, z + 3)),
  ];
  const crates = [
    block(RX0 + 4, RX0 + 20, RY - 8, RY, SLAB + 7, SLAB + 19), block(RX0 + 24, RX0 + 40, RY - 8, RY, SLAB + 7, SLAB + 19),
    block(RX0 + 8, RX0 + 26, RY - 8, RY - 1, SLAB + 29, SLAB + 41), block(RX0 + 50, RX0 + 66, RY - 8, RY, SLAB + 7, SLAB + 23),
    block(RX0 + 52, RX0 + 68, RY - 8, RY, SLAB + 49, SLAB + 60),
  ];
  // the repair arm: a pillar in the east, a boom out over the pad, a jointed head, and the clamp that reaches down to the vehicle
  const PX = 58, PY = -48;
  const pillar = [block(PX - 10, PX + 10, PY - 10, PY + 10, SLAB, SLAB + 96, { bevel: 2 }), block(PX - 14, PX + 14, PY - 14, PY + 14, SLAB, SLAB + 6)];
  const boom = [bar([PX, PY, SLAB + 88], [PX + 60, PY + 24, SLAB + 98], 9, 8), bar([PX + 60, PY + 24, SLAB + 98], [PX + 60, PY + 24, SLAB + 56], 7, 7)];
  const joint = [S.ball([PX, PY, SLAB + 88], 9, [0, 0, 1], { n: 8 }), S.ball([PX + 60, PY + 24, SLAB + 98], 8, [0, 0, 1], { n: 8 })];
  const clamp = [block(PX + 52, PX + 68, PY + 16, PY + 32, SLAB + 40, SLAB + 58, { bevel: 2 }), block(PX + 44, PX + 76, PY + 12, PY + 36, SLAB + 30, SLAB + 40)];
  // a light on the boom's head, fullbright
  const lamp = [block(PX + 58, PX + 66, PY + 30, PY + 36, SLAB + 58, SLAB + 62)];
  return {
    name: "st_depot",
    parts: [
      { tex: "st_depot_pad", tris: trisOf(pad) },
      { tex: "st_depot_tank", tris: trisOf([...tanks, ...caps, ...cradles, ...pipes]) },
      { tex: "st_depot_rack", tris: trisOf([...rack]) },
      { tex: "st_depot_crate", tris: trisOf(crates) },
      { tex: "st_depot_arm", tris: trisOf([...pillar, ...boom, ...joint, ...clamp]) },
      { tex: "st_depot_lamp", tris: trisOf(lamp) },
    ],
    textures: {
      st_depot_pad: tex("st_depot_pad", (axis, a, b, f) => {
        const s = 171, stage = stageOf(f);
        if (axis === "z") {
          // the bay's top: concrete, with hazard stripes along the edge (a 10-unit border)
          const edge = Math.min(Math.abs(Math.abs(a) - H), Math.abs(Math.abs(b) - H));
          if (edge < 8) return wear(hazard(a, b, s, 10, 0.25), a, b, s, stage);
          return wear(concrete(a, b, s, 1.0), a, b, s, stage);
        }
        return wear(concrete(a, b, s, 0.85), a, b, s, stage);
      }),
      st_depot_tank: tex("st_depot_tank", (axis, a, b, f) => {
        const s = 177;
        if (axis === "z") return wear(sheetSteel(a, b, s, 0.9, 0.2), a, b, s, stageOf(f));
        // the tanks' side: the team's band across the middle, the rest olive steel
        if (b > 30 && b < 44) return panel(a, b, s, f, 1.0);
        return wear(olive(a, b, s, 1, 0.55), a, b, s, stageOf(f));
      }),
      st_depot_rack: tex("st_depot_rack", (axis, a, b, f) => wear(sheetSteel(a, b, 183, 0.8, 0.5), a, b, 183, stageOf(f))),
      st_depot_crate: tex("st_depot_crate", (axis, a, b, f) => {
        const s = 187, stage = stageOf(f);
        if (axis === "z") return wear(hazard(a, b, s, 9, 0.3), a, b, s, stage);
        return wear(times(OLIVE, 1.1), a, b, s, stage, [0.45, 0.42, 0.3]);
      }),
      st_depot_arm: tex("st_depot_arm", (axis, a, b, f) => {
        const s = 191, stage = stageOf(f);
        // the pillar and boom in steel, the clamp in the team's colour (it is the part that grips the vehicle)
        if (axis === "z" && Math.abs(a) < 2) return wear(sheetSteel(a, b, s, 0.9, 0.3), a, b, s, stage);
        return wear(sheetSteel(a, b, s, 0.8, 0.35), a, b, s, stage);
      }),
      st_depot_lamp: tex("st_depot_lamp", (axis, a, b, f) => mix([1.0, 0.85, 0.5], [1, 1, 0.9], 0.2), 4),
    },
  };
}
