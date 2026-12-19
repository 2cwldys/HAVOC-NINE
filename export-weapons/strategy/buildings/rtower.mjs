// st_rtower.mdl (HAVOC 9 Strategy): the Rocket Tower. A sandbag ring (three courses), a squat armoured octagonal pedestal braced
// to a foot plate, a turntable, and a launcher pod facing +x: a box of four tubes (2 x 2, dark mouths at the front, at about
// x 30, z 77), a seeker block on top, armour plates in the side's colour. Within x -35..35, y -35..35, 96 tall. Origin: the floor at
// the centre. Collision (st_build): 32 x 32 x 96. Not turning in the model. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, glow, wear, hazard, mix, times, stageOf, teamOf, RUSTBROWN, OLIVE, fbm, step } from "./lib.mjs";
import { ext, emblem, painted, teamPaint, mir, sandbagWall, bagPaint, PALE, DARKSTEEL } from "./lib.mjs";

const at = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
const TY = [-8, 8], TZ = [70, 84], TR = 6.5;

export function rtower() {
  const bags = [
    ...sandbagWall("x", -34, 34, -29, { deep: 10, courses: 3, h: 8, len: 16 }), ...sandbagWall("x", -34, 34, 29, { deep: 10, courses: 3, h: 8, len: 16 }),
    ...sandbagWall("y", -24, 24, 29, { deep: 10, courses: 3, h: 8, len: 16 }), ...sandbagWall("y", -24, 24, -29, { deep: 10, courses: 3, h: 8, len: 16 }),
  ];
  const foot = [block(-24, 24, -24, 24, 0, 3, { bevel: 1 })];
  const pedestal = [S.cyl(at(0, 0, 3), 19, 0, 38, { n: 8, r1: 15, bevel: 1.5 }), S.cyl(at(0, 0, 41), 21, 0, 5, { n: 12, bevel: 1 }), S.cyl(at(0, 0, 46), 15, 0, 4, { n: 12 })];
  const braces = [[1, 1], [1, -1], [-1, 1], [-1, -1]].map(([sx, sy]) => bar([sx * 22, sy * 22, 3], [sx * 14, sy * 14, 40], 3.4, 3.4));
  // the pod: a box, four tubes poking out of its front, a seeker block on top, side armour plates
  const pod = [block(-20, 28, -16, 16, 62, 92, { bevel: 1.5 }), block(-10, 24, -10, 10, 50, 62, { bevel: 1 })];
  const tubes = [];
  for (const y of TY) for (const z of TZ) tubes.push(S.tube([22, y, z], [30, y, z], TR, { n: 10 }), S.tube([-14, y, z], [-20, y, z], TR - 1, { n: 10 }));
  const seeker = [block(-6, 14, -8, 8, 92, 96, { bevel: 1 }), S.cyl(at(8, 0, 92), 4, 0, 4, { n: 8 })];
  const plates = [-1, 1].map((sy) => ext("x", [[sy * 16, 60], [sy * 19.5, 66], [sy * 19.5, 90], [sy * 16, 92]], -16, 24));
  const frontLip = [ext("y", [[24, 90], [29, 92], [29, 95], [24, 95]], -15, 15)];
  const mouths = [];

  return {
    name: "st_rtower",
    layout: "packed",
    parts: [
      { tex: "st_rtower_steel", tris: trisOf([...foot, ...pedestal, ...braces, ...pod, ...seeker]) },
      { tex: "st_rtower_tube", tris: trisOf(tubes) },
      { tex: "st_rtower_sand", tris: trisOf(bags) },
      { tex: "st_rtower_team", tris: trisOf([...plates, ...frontLip]) },
    ],
    textures: {
      st_rtower_steel: tex("st_rtower_steel", (axis, a, b, f) => {
        const s = 401, stage = stageOf(f);
        let c = painted(a, b, s, [0.26, 0.28, 0.22], 0.4);
        if (b > 10 && b < 18 && axis !== "z" && b < 40) c = hazard(a, b, s, 6, 0.3);
        if (axis === "z" && a > 0 && b > -3 && b < 3 && 0) c = DARKSTEEL;
        return wear(c, a, b, s, stage);
      }, 0, undefined, { size: 256 }),
      st_rtower_tube: tex("st_rtower_tube", (axis, a, b, f, sign) => {
        const s = 403, stage = stageOf(f);
        if (axis === "x" && sign > 0) {
          for (const y of TY) for (const z of TZ) { const d = Math.hypot(a - y, b - z); if (d < TR - 1.6) return [0.02, 0.02, 0.02]; if (d < TR - 0.6) return [0.3, 0.3, 0.28]; } // dark mouths, a bright rim
        }
        return wear(painted(a, b, s, [0.18, 0.19, 0.17], 0.45), a, b, s, Math.max(0, stage));
      }, 0, undefined, { size: 128 }),
      st_rtower_sand: tex("st_rtower_sand", (axis, a, b, f) => bagPaint(a, b, 405, stageOf(f), 8), 0, undefined, { size: 128 }),
      st_rtower_team: tex("st_rtower_team", (axis, a, b, f, sign) => {
        const s = 407, stage = stageOf(f);
        let c = teamPaint(a, b, s, f);
        if (axis === "y" && Math.abs(b - 79) < 6.5 && emblem(a, b, teamOf(f), 2, 79, 6, mir(axis, sign))) c = times(PALE, 0.92);
        if (b > 94) c = times(PALE, 0.8);
        return wear(c, a, b, s, stage);
      }, 0, undefined, { size: 64 }),
    },
  };
  void mouths; void OLIVE; void RUSTBROWN; void fbm; void step; void glow; void bar;
}
