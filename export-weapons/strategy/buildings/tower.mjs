// st_tower.mdl (HAVOC 9 Strategy): the MG Tower, a short gun post. A ring of sandbags (three courses) round a steel foot plate, four
// legs splayed out at the foot and braced in X on each face, a platform with a sloped armour skirt and a rail, and the gun on top:
// a pedestal, a cradle, the machine gun (a ribbed cooling jacket, a muzzle, an ammo box and its belt) behind an angled shield in the
// side's colour with its badge. 64 by 60 (x -30..34 with the barrel, y -30..30), 78 tall. Origin: the floor at the centre. The gun
// does not turn in the model (no bone controllers). Collision (st_build 5): 32 x 30 x 78. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, wear, hazard, mix, times, stageOf, teamOf, RUSTBROWN, OLIVE, fbm, step } from "./lib.mjs";
import { ext, emblem, painted, teamPaint, mir, sandbagWall, bagPaint, PALE } from "./lib.mjs";

const P = 50; // the platform's top

export function tower() {
  const at = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
  // the sandbag ring, three courses, a gap at the back (-x) to climb in
  const bags = [
    ...sandbagWall("x", -30, 30, -25, { deep: 10, courses: 3, h: 8, len: 16 }), ...sandbagWall("x", -30, 30, 25, { deep: 10, courses: 3, h: 8, len: 16 }),
    ...sandbagWall("y", -20, 20, 25, { deep: 10, courses: 3, h: 8, len: 16 }),
    ...sandbagWall("y", -20, -8, -25, { deep: 10, courses: 3, h: 8, len: 12 }), ...sandbagWall("y", 8, 20, -25, { deep: 10, courses: 3, h: 8, len: 12 }),
  ];
  const foot = [block(-19, 19, -19, 19, 0, 3, { bevel: 1 })];
  // the legs: splayed (from 17 out at the foot to 13 at the platform), X braces on each face, a ladder at the back
  const legs = [[1, 1], [1, -1], [-1, 1], [-1, -1]].map(([sx, sy]) => bar([sx * 17, sy * 17, 3], [sx * 13, sy * 13, P - 4], 3.4, 3.4));
  const braces = [];
  const L = (sx, sy, z) => [sx * (17 - 4 * (z - 3) / (P - 7)), sy * (17 - 4 * (z - 3) / (P - 7)), z];
  for (const [a, b] of [[[1, 1], [1, -1]], [[-1, 1], [-1, -1]], [[1, 1], [-1, 1]], [[1, -1], [-1, -1]]]) {
    braces.push(bar(L(...a, 8), L(...b, 40), 1.6, 1.6), bar(L(...b, 8), L(...a, 40), 1.6, 1.6), bar(L(...a, 40), L(...b, 40), 1.8, 1.8));
  }
  const ladder = [bar([-17, -4, 3], [-15, -4, P], 1.1, 1.1), bar([-17, 4, 3], [-15, 4, P], 1.1, 1.1)];
  for (let z = 9; z < P; z += 7) ladder.push(bar([-17 + 2 * (z / P), -4, z], [-17 + 2 * (z / P), 4, z], 0.8, 0.8));
  // the platform, its skirt of sloped plates, the rail
  const platform = [block(-20, 20, -20, 20, P - 4, P, { bevel: 1 })];
  const skirt = [
    ext("y", [[20, P - 12], [22, P - 12], [25, P + 4], [20, P + 4]], -20, 20), ext("y", [[-20, P - 12], [-22, P - 12], [-25, P + 4], [-20, P + 4]], -20, 8),
    ext("x", [[20, P - 12], [22, P - 12], [25, P + 4], [20, P + 4]], -20, 20), ext("x", [[-20, P - 12], [-22, P - 12], [-25, P + 4], [-20, P + 4]], -20, 20),
  ];
  const rail = [];
  for (const [x, y] of [[-21, -21], [-21, 21], [21, -21], [21, 21]]) rail.push(bar([x, y, P + 4], [x, y, P + 14], 1.6, 1.6));
  for (const k of [-21, 21]) rail.push(bar([-21, k, P + 14], [21, k, P + 14], 1.4, 1.4), bar([k, -21, P + 14], [k, 21, P + 14], 1.4, 1.4));
  // the gun: pedestal, cradle, receiver, jacket (ribbed), muzzle, ammo box and its belt; the shield ahead of it, angled
  const pedestal = [S.cyl(at(0, 0, P), 6, 0, 8, { n: 10, bevel: 1 }), block(-4, 6, -5, 5, P + 8, P + 12)];
  const gun = [
    block(-8, 8, -3.5, 3.5, P + 12, P + 19, { bevel: 1 }), // the receiver
    S.tube([8, 0, P + 15.5], [26, 0, P + 15.5], 2.8, { n: 10 }), // the jacket
    S.tube([26, 0, P + 15.5], [34, 0, P + 15.5], 1.2, { n: 8 }), S.tube([32, 0, P + 15.5], [34, 0, P + 15.5], 1.9, { n: 8 }), // barrel, muzzle
    block(-14, -8, -2.5, 2.5, P + 12, P + 18, { bevel: 1 }), // the stock
    bar([-6, 0, P + 19], [-12, 0, P + 22], 1, 1), // the grips
  ];
  const fins = [];
  for (let x = 10; x < 25; x += 3) fins.push(S.tube([x, 0, P + 15.5], [x + 1, 0, P + 15.5], 3.4, { n: 10 }));
  const ammo = [block(-4, 4, 4, 11, P + 10, P + 18, { bevel: 0.8 }), bar([0, 5, P + 17], [0, 2, P + 18], 3, 1)];
  const shield = [ext("y", [[12, P + 6], [14.5, P + 6], [19, P + 28], [16.5, P + 28]], -16, 16)]; // the front plate, leaning back, the barrel through it
  const wings = [ext("y", [[12, P + 6], [14.5, P + 6], [12, P + 28], [9.5, P + 28]], -19, -16), ext("y", [[12, P + 6], [14.5, P + 6], [12, P + 28], [9.5, P + 28]], 16, 19)];

  return {
    name: "st_tower",
    layout: "packed",
    parts: [
      { tex: "st_tower_steel", tris: trisOf([...foot, ...legs, ...braces, ...ladder, ...platform, ...rail, ...pedestal]) },
      { tex: "st_tower_plate", tris: trisOf(skirt) },
      { tex: "st_tower_gun", tris: trisOf([...gun, ...fins, ...ammo]) },
      { tex: "st_tower_sand", tris: trisOf(bags) },
      { tex: "st_tower_team", tris: trisOf([...shield, ...wings]) },
    ],
    textures: {
      st_tower_steel: tex("st_tower_steel", (axis, a, b, f) => wear(painted(a, b, 113, [0.24, 0.26, 0.21], 0.4), a, b, 113, stageOf(f)), 0, undefined, { size: 128 }),
      st_tower_plate: tex("st_tower_plate", (axis, a, b, f) => {
        const s = 117, stage = stageOf(f);
        let c = painted(a, b, s, times(OLIVE, 0.8), 0.45);
        if (b < P - 8) c = hazard(a, b, s, 5, 0.3);
        return wear(mix(c, RUSTBROWN, 0.4 * step(0.6, 0.8, fbm(a * 0.4, b * 0.4, s, 3))), a, b, s, stage);
      }, 0, undefined, { size: 128 }),
      st_tower_gun: tex("st_tower_gun", (axis, a, b, f) => wear(times(painted(a, b, 121, [0.16, 0.16, 0.15], 0.5), 1), a, b, 121, Math.max(0, stageOf(f) - 1)), 0, undefined, { size: 64 }),
      st_tower_sand: tex("st_tower_sand", (axis, a, b, f) => bagPaint(a, b, 119, stageOf(f), 8), 0, undefined, { size: 128 }),
      st_tower_team: tex("st_tower_team", (axis, a, b, f, sign) => {
        const s = 127, stage = stageOf(f);
        // the shield in the side's colour, its badge on the front plate, a pale rim, strikes
        let c = teamPaint(a, b, s, f);
        if (axis === "x" && sign > 0 && Math.abs(a) < 7 && emblem(a, b, teamOf(f), 0, P + 22, 5.5, mir(axis, sign))) c = times(PALE, 0.92);
        if (b > P + 26.5) c = times(PALE, 0.8);
        return wear(c, a, b, s, stage);
      }, 0, undefined, { size: 64 }),
    },
  };
}
