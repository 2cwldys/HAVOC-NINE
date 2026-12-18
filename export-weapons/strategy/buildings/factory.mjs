// st_factory.mdl (HAVOC 9 Strategy): the Vehicle Factory, a vehicle hangar. A steel-framed shed on a concrete base course: its
// front (+x) a roll-up door 200 wide and 130 tall in a steel frame with a hazard-striped lintel. The tank (171 wide, its cupola at
// 102) rolls out of it over a concrete apron. A control annex with lit windows stands at the front corner, buttress columns run
// up the side walls, three roof vents sit on the ridge, and a gantry crane stands over the apron on two legs. Team colour: a
// bold band round the hall, a stencilled emblem over the door, and the roof sheets. Origin: the floor, at the centre.
// 320 long (x), 256 wide (y), 200 to the eaves, 224 to the ridge. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, wear, panel, olive, sheetSteel, hazard, concrete, times, stageOf, mix, rustOf, OLIVE, RUSTBROWN, fbm, step } from "./lib.mjs";

const X0 = -160, X1 = 160, HW = 128, EAVE = 200, DOOR_W = 100, DOOR_H = 130, BASE = 30;
const GX = X1 + 74; // the gantry crane's legs, out over the apron

export function factory() {
  // the hall: floor, back wall, the side walls, and the front wall around the door opening
  const hall = [
    block(X0, X1, -HW, HW, 0, 8), // floor
    block(X0, X0 + 6, -HW, HW, 8, EAVE), // back wall (-x)
    block(X0, X1, -HW, -HW + 6, 8, EAVE), block(X0, X1, HW - 6, HW, 8, EAVE), // the side walls
    block(X1 - 6, X1, -HW, -DOOR_W, 8, EAVE), block(X1 - 6, X1, DOOR_W, HW, 8, EAVE), // the front, either side of the door
    block(X1 - 6, X1, -DOOR_W, DOOR_W, DOOR_H, EAVE), // the wall over the door
  ];
  const plinth = [block(X0 - 3, X1 + 3, -HW - 3, HW + 3, 0, 14, { bevel: 2 })];
  // buttress columns on the side walls: H-section steel, every 64 along, standing proud of the wall
  const columns = [];
  for (let x = X0 + 32; x <= X1 - 32; x += 64) for (const y of [-HW - 4, HW + 4]) columns.push(bar([x, y, 0], [x, y, EAVE - 2], 8, 8));
  // corrugation on the side walls, every 16 units, between the base and the eaves
  const ribs = [];
  for (let x = X0 + 8; x < X1; x += 16) for (const y of [-HW - 2, HW + 2]) ribs.push(bar([x, y, BASE], [x, y, EAVE - 4], 4, 3));
  // the steel door frame: jambs and a lintel (its hazard-striped face), and the door's guide rails
  const frame = [block(X1, X1 + 4, -DOOR_W - 8, -DOOR_W, 8, DOOR_H + 14), block(X1, X1 + 4, DOOR_W, DOOR_W + 8, 8, DOOR_H + 14), block(X1, X1 + 4, -DOOR_W - 8, DOOR_W + 8, DOOR_H + 2, DOOR_H + 14)];
  // the roof: a gable on the eaves, its slopes in the team's colour; a ridge cap, and three vents on the ridge
  const roof = S.prism(S.place([X0, 0, 0], [1, 0, 0], [0, 1, 0]), [[-HW - 6, EAVE], [HW + 6, EAVE], [HW + 6, EAVE + 6], [0, EAVE + 26], [-HW - 6, EAVE + 6]], 0, X1 - X0);
  const ridgeCap = [block(X0 + 2, X1 - 2, -6, 6, EAVE + 25, EAVE + 29, { bevel: 2 })];
  const vents = [-100, 0, 100].map((x) => S.tube([x, 0, EAVE + 20], [x, 0, EAVE + 52], 9, { n: 8 }));
  const ventCaps = [-100, 0, 100].map((x) => S.tube([x, 0, EAVE + 52], [x, 0, EAVE + 58], 13, { n: 8 }));
  // the door: thirteen slats of ten, rolled up into the frame's head (they hang just inside the front face)
  const slats = [];
  for (let z = 0; z < DOOR_H - 2; z += 10) slats.push(block(X1 - 8, X1 - 3, -DOOR_W + 1, DOOR_W - 1, 8 + z, 8 + z + 8.5, { bevel: 1 }));
  // the control annex: a block on the front-left corner, its +x face glazed (lit windows), a flat roof with a rail
  const ANX0 = X1 - 6, ANX1 = X1 + 26, ANY0 = -HW - 46, ANY1 = -HW;
  const annex = [block(ANX0, ANX1, ANY0, ANY1, 0, 100)];
  const annexRoof = [block(ANX0 - 2, ANX1 + 2, ANY0 - 2, ANY1 + 2, 100, 106, { bevel: 2 })];
  const windows = [block(ANX1, ANX1 + 2, ANY0 + 6, ANY1 - 6, 50, 84)];
  const rail = [bar([ANX0, ANY0 - 2, 110], [ANX1, ANY0 - 2, 110], 1.6, 1.6)];
  // the apron: concrete out in front of the door, and the gantry crane standing over it on two legs with a bridge and a hook
  const apron = [block(X1, X1 + 70, -DOOR_W - 30, DOOR_W + 30, 0, 4)];
  const LEG_Y = DOOR_W + 26, BR_Z = 196;
  const gantry = [
    bar([GX, -LEG_Y, 4], [GX, -LEG_Y, BR_Z], 7, 7), bar([GX, LEG_Y, 4], [GX, LEG_Y, BR_Z], 7, 7),
    bar([GX, -LEG_Y, 60], [GX, LEG_Y, 60], 3, 3), // one knee brace between the legs, the apron side kept clear
    block(GX - 8, GX + 8, -LEG_Y - 6, LEG_Y + 6, BR_Z, BR_Z + 12, { bevel: 2 }), // the bridge girder across the apron
    block(GX - 20, GX + 2, -18, 18, BR_Z - 14, BR_Z), // the trolley, under the girder
  ];
  const hook = [bar([GX - 9, 0, BR_Z - 14], [GX - 9, 0, 144], 1.8, 1.8), block(GX - 14, GX - 4, -6, 6, 136, 146, { bevel: 1 })];
  // the team band round the hall, a stencilled emblem over the door, and the lamps (fullbright) beside it
  const lamps = [block(X1 + 4, X1 + 9, -DOOR_W - 10, -DOOR_W - 2, DOOR_H + 4, DOOR_H + 12), block(X1 + 4, X1 + 9, DOOR_W + 2, DOOR_W + 10, DOOR_H + 4, DOOR_H + 12)];
  return {
    name: "st_factory",
    parts: [
      { tex: "st_factory", tris: trisOf([...hall, ...ribs, ...columns]) },
      { tex: "st_factory_plinth", tris: trisOf(plinth) },
      { tex: "st_factory_roof", tris: trisOf([roof, ...ridgeCap, ...ventCaps]) },
      { tex: "st_factory_vent", tris: trisOf(vents) },
      { tex: "st_factory_door", tris: trisOf([...slats]) },
      { tex: "st_factory_frame", tris: trisOf(frame) },
      { tex: "st_factory_annex", tris: trisOf([...annex, ...annexRoof, ...rail]) },
      { tex: "st_factory_window", tris: trisOf(windows) },
      { tex: "st_factory_apron", tris: trisOf(apron) },
      { tex: "st_factory_crane", tris: trisOf([...gantry, ...hook]) },
      { tex: "st_factory_lamp", tris: trisOf(lamps) },
    ],
    textures: {
      st_factory: tex("st_factory", (axis, a, b, f) => {
        const s = 131, stage = stageOf(f);
        if (axis !== "z" && b < BASE) return wear(concrete(a, b, s + 7, 0.9), a, b, s + 7, stage); // the base course
        if (axis === "y" && b > 60 && b < 80) return panel(a, b, s, f, 1.05); // the team band, bold
        if (axis === "y" && ((b > 55 && b <= 60) || (b >= 80 && b < 85))) return wear(hazard(a, b, s, 10, 0.2), a, b, s, stage);
        // the stencilled roundel over the door: the side's colour, a pale ring round it, and a bar across its middle
        if (axis === "x" && Math.hypot(a, b - 166) < 34) {
          const r = Math.hypot(a, b - 166);
          if (r > 27 && r < 30) return wear(mix(OLIVE, [0.78, 0.78, 0.72], 0.7), a, b, s, stage);
          if (r < 27 && Math.abs(b - 166) < 4) return wear(mix(panel(a, b, s, f), [0.8, 0.8, 0.76], 0.6), a, b, s, stage);
          return panel(a, b, s, f, 1.05);
        }
        // corrugated olive steel with rust streaks running down from the rivets
        const streak = step(0.6, 0.85, fbm(a * 0.12, b * 0.02, s + 3, 3));
        const base = wear(mix(olive(a, b, s, 1, 0.15), [0.2, 0.22, 0.14], 0.3), a, b, s, stage);
        return mix(base, RUSTBROWN, streak * 0.45 * (b > 90 ? 1 : 0.5));
      }),
      st_factory_roof: tex("st_factory_roof", (axis, a, b, f) => {
        const s = 137;
        return axis === "z" ? panel(a, b, s, f) : wear(sheetSteel(a, b, s, 0.9, 0.3), a, b, s, stageOf(f));
      }),
      st_factory_vent: tex("st_factory_vent", (axis, a, b, f) => wear(sheetSteel(a, b, 139, 0.8, 0.5), a, b, 139, stageOf(f))),
      st_factory_door: tex("st_factory_door", (axis, a, b, f) => {
        const s = 141, stage = stageOf(f);
        // olive slats with a dark joint at each slat's top (zone coords on an x face: (y, z))
        const seam = ((b - 8) % 10 + 10) % 10 < 1.0; // each slat's joint: a dark gap
        const steel = mix(sheetSteel(a, b, s, 0.55, 0.45), [0.1, 0.1, 0.09], 0.35);
        return wear(seam ? mix(steel, [0.02, 0.02, 0.02], 0.8) : steel, a, b, s, stage);
      }),
      st_factory_frame: tex("st_factory_frame", (axis, a, b, f) => {
        const s = 143, stage = stageOf(f);
        // dark steel, with the hazard band only along the lintel's underside
        if (b > DOOR_H - 4 && b < DOOR_H + 4) return wear(hazard(a, b, s, 8, 0.2), a, b, s, stage);
        return wear(sheetSteel(a, b, s + 2, 0.55, 0.5), a, b, s, stage);
      }),
      st_factory_annex: tex("st_factory_annex", (axis, a, b, f) => {
        const s = 147, stage = stageOf(f);
        if (axis === "z") return wear(sheetSteel(a, b, s, 0.8, 0.4), a, b, s, stage);
        return wear(olive(a, b, s, 1, 0.5), a, b, s, stage);
      }),
      st_factory_window: tex("st_factory_window", (axis, a, b, f) => mix([1.0, 0.7, 0.25], [1, 0.95, 0.7], 0.35), 4),
      st_factory_plinth: tex("st_factory_plinth", (axis, a, b, f) => wear(concrete(a, b, 133, 0.85), a, b, 133, stageOf(f))),
      st_factory_apron: tex("st_factory_apron", (axis, a, b, f) => wear(concrete(a, b, 151, 1.0), a, b, 151, stageOf(f))),
      st_factory_crane: tex("st_factory_crane", (axis, a, b, f) => wear(hazard(a, b, 153, 14, 0.35), a, b, 153, stageOf(f))),
      st_factory_lamp: tex("st_factory_lamp", (axis, a, b, f) => mix([1.0, 0.62, 0.14], [1, 0.9, 0.6], 0.25), 4),
    },
  };
}
