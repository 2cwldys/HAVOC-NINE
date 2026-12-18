// st_charge.mdl (HAVOC 9 Strategy): a demolition block charge, 16 long, 12 wide, 9 tall, with a lamp on its timer that the
// game blinks (a model cannot blink: the lamp is fullbright and the plugin should flash it, or swap a skin). One skin
// family (a neutral charge; the side is not shown). Origin: the floor at the centre.
// NOTE: st_build does not load this file; its SB_DEMO_MDL is models/ammopack.mdl. See README.txt.
import { S, block, trisOf, tex, wear, olive } from "./lib.mjs";

export function charge() {
  const body = [block(-8, 8, -6, 6, 0, 7, { bevel: 1 }), block(-8.6, 8.6, -6.6, 6.6, 3.5, 4.5)]; // the block, with a tape band
  const timer = [block(-5, 5, -4, 4, 7, 8)];
  const lamp = [S.cyl(S.place([0, 0, 8], [0, 0, 1], [1, 0, 0]), 1.6, 0, 2.5, { n: 6 })];
  return {
    name: "st_charge",
    parts: [
      { tex: "st_charge", tris: trisOf([...body, ...timer]) },
      { tex: "st_charge_lamp", tris: trisOf(lamp) },
    ],
    textures: {
      st_charge: tex("st_charge", (axis, a, b) => wear(olive(a, b, 149, 1, 0.3), a, b, 149, 0), 0, [""]),
      st_charge_lamp: tex("st_charge_lamp", () => [1, 0.12, 0.05], 4, [""]), // fullbright: a red lamp
    },
  };
}
