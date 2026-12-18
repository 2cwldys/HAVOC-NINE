// The tipped ore car (HAVOC 9's Rustwater set pieces): a mine cart, 96 long, on its side. Built upright (a tapered hopper on a chassis of
// two rails, four wheels on two axles), turned 75 degrees about its low outer edge so it lies on its side, grounded, and the ore it spilled
// piled on the ground beside its open side.
//   st_orecar.mdl   96 long, about 44 wide and 40 tall when upright; tipped, it is about 78 tall at the wheels and 96 long, with the
//                   spilled ore out to one side
// Three textures (the body, the iron of the wheels and chassis, the ore), each in two skins: 0 intact, 1 damaged (cracks, chips, scorch).
import { S, trisOf, bar, propMdl, grounded, mapTris, rollX, rng } from "./lib.mjs";
import { carOf, ironRust, oreOf } from "./paint.mjs";

const TIP = (75 * Math.PI) / 180;

function upright() {
  const body = trisOf([S.box(S.place([0, 0, 20], [0, 0, 1], [1, 0, 0]), 96, 44, 40, { foot: true, taper: 0.9, taperY: 0.85, bevel: 3 })]);
  const iron = [];
  for (const s of [-1, 1]) iron.push(...trisOf([bar([-44, s * 18, 18], [44, s * 18, 18], 4, 4)])); // the two rails under the hopper
  for (const x of [-30, 30]) {
    iron.push(...trisOf([bar([x, -22, 10], [x, 22, 10], 3, 3)])); // an axle
    for (const s of [-1, 1]) iron.push(...trisOf([S.cyl(S.place([x, s * 22, 10], [0, s, 0]), 10, 0, 6, { n: 10, bevel: 1 })])); // a wheel
  }
  return [
    { tex: "st_orecar", tris: body },
    { tex: "st_orecar_iron", tris: iron },
  ];
}

/** The spilled ore: faceted stones on the ground, beside the car's open side (the -y side once it lies). */
function spill(car) {
  const lo = Math.min(...car.flatMap((p) => p.tris).flatMap((t) => t.map((c) => c.p[1])));
  const r = rng(53);
  const stones = [];
  for (let k = 0; k < 14; k++) {
    const rad = 3.5 + 4 * r();
    const c = [-40 + 80 * r(), lo - 6 - 26 * r(), 0.72 * rad];
    stones.push(...trisOf([S.ball(c, rad, [0, 0, 1], { n: 6 })]));
  }
  return { tex: "st_orecar_ore", tris: stones };
}

export function orecar() {
  const tip = rollX(TIP, 22, 0);
  const car = grounded(upright().map((p) => ({ ...p, tris: mapTris(p.tris, tip) })));
  const parts = grounded([...car, spill(car)]);
  const SKINS = ["", "_dmg"];
  const prop = propMdl({
    name: "st_orecar",
    parts,
    textures: {
      st_orecar: { file: "st_orecar", suffixes: SKINS, paint: (axis, a, b, level) => carOf(a, b, 71, level) },
      st_orecar_iron: { file: "st_orecar_iron", suffixes: SKINS, paint: (axis, a, b, level) => ironRust(a, b, 73, level, 0.4) },
      st_orecar_ore: { file: "st_orecar_ore", suffixes: SKINS, paint: (axis, a, b) => oreOf(a, b, 79) },
    },
  });
  return [{ prop, file: "st_orecar.mdl" }];
}
