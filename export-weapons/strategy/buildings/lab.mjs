// st_lab.mdl (HAVOC 9 Strategy): the Research Lab, a prefab module with a flat roof of team-coloured sheet, a dark-glassed
// front, a canopy over the door, cooling units on one side, and a dish and antenna on the roof: a parabolic dish on a
// pedestal, tipped up to the +x side, with its feed arm, a mast to 150 and two guy wires. 152 long, 122 wide, 150
// tall with the mast. Origin: the floor at the centre (the door on the -y side). Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, wear, panel, olive, sheetSteel, times, stageOf, BLACK, OLIVE } from "./lib.mjs";

export function lab() {
  const at = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
  const body = [block(-68, 68, -56, 56, 0, 84), block(70, 80, -40, -16, 0, 30), block(70, 80, 16, 40, 0, 30)];
  const roof = [block(-72, 72, -60, 60, 84, 90, { bevel: 2 })];
  const canopy = [block(-14, 14, -62, -56, 60, 64), bar([-12, -60, 0], [-12, -60, 60], 3, 3), bar([12, -60, 0], [12, -60, 60], 3, 3)];
  // the dish: a bowl (its apex at the pedestal's top), tipped about 35 degrees to the +x side
  const tilt = (35 * Math.PI) / 180;
  const axis = [Math.sin(tilt), 0, Math.cos(tilt)];
  const DISH = [-20, 0, 100];
  const dish = S.lathe(S.place(DISH, axis, [0, 1, 0]), [[1, 0], [10, 2], [22, 7], [32, 14], [40, 24]], { n: 16 });
  const pedestal = S.cyl(at(-20, 0, 90), 6, 0, 10, { n: 8 });
  const feed = [S.tube([DISH[0] + axis[0] * 2, 0, DISH[2] + axis[2] * 2], [DISH[0] + axis[0] * 26, 0, DISH[2] + axis[2] * 26], 1.2, { n: 4 })];
  const mast = [S.tube([28, 0, 90], [28, 0, 150], 1.6, { n: 4 }), bar([20, 0, 140], [36, 0, 140], 1, 1), bar([22, 0, 120], [34, 0, 120], 1, 1)];
  const wires = [bar([28, 0, 146], [66, -58, 90], 0.8, 0.8), bar([28, 0, 146], [66, 58, 90], 0.8, 0.8)];
  return {
    name: "st_lab",
    parts: [
      { tex: "st_lab", tris: trisOf([...body, ...canopy]) },
      { tex: "st_lab_roof", tris: trisOf(roof) },
      { tex: "st_lab_dish", tris: trisOf([dish, pedestal, ...feed, ...mast, ...wires]) },
    ],
    textures: {
      st_lab: tex("st_lab", (axis, a, b, f) => {
        const s = 131, stage = stageOf(f);
        if (axis === "y" && b > 40 && b < 66 && [-50, -18, 14, 46].some((c) => Math.abs(a - c) < 7)) return [0.06, 0.07, 0.08]; // dark glass
        if (axis === "y" && Math.abs(a) < 10 && b < 50) return wear(times(OLIVE, 0.6), a, b, s, stage); // the door
        return wear(olive(a, b, s, 1, 0.4), a, b, s, stage);
      }),
      st_lab_roof: tex("st_lab_roof", (axis, a, b, f) => {
        const s = 137;
        return axis === "z" ? panel(a, b, s, f) : wear(sheetSteel(a, b, s, 0.95, 0.2), a, b, s, stageOf(f));
      }),
      st_lab_dish: tex("st_lab_dish", (axis, a, b, f) => wear(sheetSteel(a, b, 139, 1.05, 0.15), a, b, 139, stageOf(f))),
    },
  };
}
