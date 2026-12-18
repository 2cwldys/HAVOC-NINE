// st_barracks.mdl (HAVOC 9 Strategy): the fortified bunkhouse. Corrugated olive steel on a block of walls under a gable roof,
// a sandbagged entrance at its -x end (two berms of three courses, a gap for the door) and a team flag on a pole.
// 384 long (x), 256 wide (y), 160 tall with the flag. Origin: the floor, at the centre. The roof is the team's colour: it
// reads from above. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, wear, panel, olive, sheetSteel, canvas, hazard, OLIVE, mix, times, stageOf } from "./lib.mjs";

const X0 = -176, X1 = 192, HW = 120; // the body: from -176 to 192 (368 long), 240 wide; the berms and flag take the model to 384 by 256

export function barracks() {
  // the corrugation: ribs up the long walls, every 24 units
  const ribs = [];
  for (let x = X0 + 12; x < X1; x += 24) for (const y of [-HW - 2, HW + 2]) ribs.push(bar([x, y, 3], [x, y, 97], 5, 3));
  // the walls, the roof (a gable on eaves, its slopes team-coloured), the flag pole and flag over the entrance
  const roof = S.prism(S.place([X0, 0, 0], [1, 0, 0], [0, 1, 0]), [[-128, 100], [128, 100], [128, 106], [0, 150], [-128, 106]], 0, X1 - X0);
  const pole = S.tube([-184, 60, 36], [-184, 60, 160], 1.8, { n: 6 });
  const flag = block(-186, -184, 62, 96, 124, 156);
  // the door, its frame, and the sandbag berms (three courses, two bags deep, each side of the doorway)
  const door = [block(X0 - 2, X0 + 1, -20, 20, 0, 62), block(X0 - 4, X0, -24, -20, 0, 66), block(X0 - 4, X0, 20, 24, 0, 66), block(X0 - 4, X0, -24, 24, 62, 66)];
  const bags = [];
  for (let c = 0; c < 3; c++) {
    const z0 = c * 12, off = c % 2 ? 11 : 0;
    for (const x1 of [X0])
      for (const [y0, y1] of [[-96, -26], [26, 96]])
        for (let y = y0 - off; y < y1; y += 22) {
          const a = Math.max(y0, y), b = Math.min(y1, y + 22);
          if (b - a > 4) bags.push(block(x1 - 16, x1, a, b, z0, z0 + 12, { bevel: 2 }));
        }
  }
  const WIN = [-120, -40, 40, 120];
  return {
    name: "st_barracks",
    parts: [
      { tex: "st_barracks", tris: trisOf([block(X0, X1, -HW, HW, 0, 100, { bevel: 2 }), ...ribs, pole]) },
      { tex: "st_barracks_roof", tris: trisOf([roof]) },
      { tex: "st_barracks_trim", tris: trisOf(door) },
      { tex: "st_barracks_sand", tris: trisOf(bags) },
      { tex: "st_barracks_flag", tris: trisOf([flag]) },
    ],
    textures: {
      st_barracks: tex("st_barracks", (axis, a, b, f) => {
        const s = 31, stage = stageOf(f);
        if (axis === "y") {
          if (b > 30 && b < 42) return panel(a, b, s, f); // a team band along each side
          if (b > 56 && b < 76 && WIN.some((c) => Math.abs(a - c) < 12)) return [0.06, 0.07, 0.08]; // the windows, dark glass
        }
        return wear(olive(a, b, s, 1, 0.45), a, b, s, stage);
      }),
      st_barracks_roof: tex("st_barracks_roof", (axis, a, b, f) => {
        const s = 37;
        return axis === "z" ? panel(a, b, s, f) : wear(sheetSteel(a, b, s, 0.9, 0.2), a, b, s, stageOf(f));
      }),
      st_barracks_trim: tex("st_barracks_trim", (axis, a, b, f) => {
        const s = 41, stage = stageOf(f);
        // the door (dark olive) between the hazard-striped frame
        if (axis === "x" && Math.abs(a) < 20 && b < 62) return wear(times(OLIVE, 0.55), a, b, s, stage);
        return wear(hazard(a, b, s, 8, 0.25), a, b, s, stage);
      }),
      st_barracks_sand: tex("st_barracks_sand", (axis, a, b, f) => wear(canvas(a, b, 51), a, b, 51, stageOf(f), [0.5, 0.45, 0.33])),
      st_barracks_flag: tex("st_barracks_flag", (axis, a, b, f) => {
        const s = 61, c = panel(a, b, s, f);
        // the flag: the team's colour with a pale band across it
        return ((a + b) / 16) % 1 < 0.5 ? c : mix(c, [0.78, 0.78, 0.74], 0.85);
      }),
    },
  };
}
