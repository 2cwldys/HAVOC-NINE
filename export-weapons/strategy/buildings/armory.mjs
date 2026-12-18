// st_armory.mdl (HAVOC 9 Strategy): a reinforced container, open at the front. Corrugated walls on a steel floor, a roof of
// team-coloured sheet, armour plates on the front corners, a doorway with a weapon rack and ammo crates inside. 128 long
// (x), 88 wide (y), 90 tall. Origin: the floor at the centre. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, wear, panel, olive, sheetSteel, hazard, times, stageOf, OLIVE } from "./lib.mjs";

export function armory() {
  // the corrugation: ribs up both side walls every 12 units
  const ribs = [];
  for (let x = -56; x <= 56; x += 12) for (const y of [-45, 45]) ribs.push(bar([x, y, 6], [x, y, 82], 4, 2));
  const shell = [
    block(-62, 62, -44, 44, 0, 4), // the floor
    block(58, 62, -44, 44, 4, 84), // the back
    block(-62, 62, -44, -40, 4, 84), block(-62, 62, 40, 44, 4, 84), // the sides
    block(-62, -58, -40, -22, 4, 84), block(-62, -58, 22, 40, 4, 84), block(-62, -58, -22, 22, 70, 84), // the front, the doorway open
    block(-64, -62, -44, -22, 4, 84), block(-64, -62, 22, 44, 4, 84), // armour plates on the front corners
  ];
  const roof = [block(-64, 64, -46, 46, 84, 90, { bevel: 2 })];
  // inside, a weapon rack on the left side (two shelves of rifles) and three ammo crates
  const rack = [
    bar([-54, -38, 4], [-54, -38, 70], 2.2, 2.2), bar([-30, -38, 4], [-30, -38, 70], 2.2, 2.2),
    block(-54, -30, -40, -36, 30, 33), block(-54, -30, -40, -36, 56, 59),
    ...[36, 62].flatMap((z) => [-37.5, -39].map((y) => bar([-52, y, z + 2], [-32, y, z + 2], 1.6, 2))),
  ];
  const crates = [block(-30, -14, -18, 6, 4, 20), block(-30, -14, 8, 30, 4, 20), block(-27, -17, -12, 12, 20, 34)];
  return {
    name: "st_armory",
    parts: [
      { tex: "st_armory", tris: trisOf([...shell, ...ribs]) },
      { tex: "st_armory_roof", tris: trisOf(roof) },
      { tex: "st_armory_rack", tris: trisOf(rack) },
      { tex: "st_armory_crate", tris: trisOf(crates) },
    ],
    textures: {
      st_armory: tex("st_armory", (axis, a, b, f) => {
        const s = 101, stage = stageOf(f);
        // the sides carry a team band (it reads from above, with the roof)
        if (axis === "y" && b > 30 && b < 48 && Math.abs(a) < 52) return panel(a, b, s, f);
        return wear(olive(a, b, s, 1, 0.5), a, b, s, stage);
      }),
      st_armory_roof: tex("st_armory_roof", (axis, a, b, f) => {
        const s = 103;
        return axis === "z" ? panel(a, b, s, f) : wear(sheetSteel(a, b, s, 0.95, 0.25), a, b, s, stageOf(f));
      }),
      st_armory_rack: tex("st_armory_rack", (axis, a, b, f) => wear(sheetSteel(a, b, 107, 0.8, 0.5), a, b, 107, stageOf(f))),
      st_armory_crate: tex("st_armory_crate", (axis, a, b, f) => {
        const s = 109, stage = stageOf(f);
        if (axis === "z") return wear(hazard(a, b, s, 9, 0.3), a, b, s, stage); // the lids: hazard stripes
        return wear(times(OLIVE, 1.1), a, b, s, stage, [0.45, 0.42, 0.3]);
      }),
    },
  };
}
