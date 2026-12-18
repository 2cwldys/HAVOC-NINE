// st_depot.mdl (HAVOC 9 Strategy): the Repair and Refit Depot. A 192-square concrete pad, 16 high, with a bold parking box on
// its +x side (where vehicles pull in; team-colour border, hazard corners). On the west: a fuel island (two pump columns with
// lit heads and a hose each), three fuel tanks on cradles with team bands, and a steel hose reel. In the north-west, an ammo
// rack. In the east: a repair crane (a pedestal, a jointed two-segment boom with elbow joints, and a hose and tool head hanging
// over the parking box). A light mast in the south-west with a fullbright lamp head, and a low perimeter rail round the
// three sides that are not the parking side. Origin: the pad's middle, at ground level. 192 square. About 120 tall (the crane's
// top). Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, wear, panel, olive, sheetSteel, hazard, concrete, times, stageOf, mix, OLIVE } from "./lib.mjs";

const H = 96, SLAB = 16;

export function depot() {
  const pad = [block(-H, H, -H, H, 0, SLAB, { bevel: 2 })];
  // the perimeter rail: posts every 32 and two rails (at 20 and 34), on the north, west and south edges (the +x side is open)
  const rail = [];
  const railLine = (x0, y0, x1, y1) => {
    const L = Math.hypot(x1 - x0, y1 - y0), n = Math.round(L / 32);
    for (let i = 0; i <= n; i++) rail.push(bar([x0 + ((x1 - x0) * i) / n, y0 + ((y1 - y0) * i) / n, SLAB], [x0 + ((x1 - x0) * i) / n, y0 + ((y1 - y0) * i) / n, SLAB + 34], 3, 3));
    for (const z of [SLAB + 20, SLAB + 33]) rail.push(bar([x0, y0, z], [x1, y1, z], 2.4, 2.4));
  };
  railLine(-H + 6, -H + 6, -H + 6, H - 6); // west
  railLine(-H + 6, H - 6, H - 6, H - 6); // north
  railLine(-H + 6, -H + 6, H - 6, -H + 6); // south
  // the fuel island (west-centre): a base, two pump columns, a hose each, and a light head on each
  const pumps = [-30, 6].map((y) => [block(-30 - 8, -30 + 8, y - 8, y + 8, SLAB, SLAB + 6), block(-26, -18, y - 4, y + 4, SLAB + 6, SLAB + 46, { bevel: 2 }), block(-27, -17, y - 5, y + 5, SLAB + 46, SLAB + 54, { bevel: 2 })]).flat();
  const hoses = [-30, 6].map((y) => bar([-22, y, SLAB + 30], [-22, y, SLAB + 16], 1.5, 1.5)).concat([bar([-22, -30, SLAB + 16], [-22, 6, SLAB + 16], 1.2, 1.2)]);
  // three fuel tanks on cradles, on the west edge, behind the rail
  const TANKS = [[-70, -58], [-70, -18], [-44, -58]];
  const tanks = TANKS.map(([x, y]) => S.tube([x, y, SLAB], [x, y, SLAB + 58], 15, { n: 10 }));
  const caps = TANKS.map(([x, y]) => S.tube([x, y, SLAB + 58], [x, y, SLAB + 62], 10, { n: 10 }));
  const cradles = TANKS.flatMap(([x, y]) => [block(x - 18, x + 18, y - 3, y + 3, SLAB, SLAB + 4), block(x - 18, x + 18, y - 3, y + 3, SLAB + 36, SLAB + 38)]);
  // a steel hose reel on a post at the north-west corner of the island
  const reel = [S.tube([-60, 56, SLAB + 16], [-60, 70, SLAB + 16], 8, { n: 8 }), bar([-60, 56, SLAB], [-60, 56, SLAB + 24], 3, 3), bar([-60, 70, SLAB], [-60, 70, SLAB + 24], 3, 3)];
  // the ammo rack along the north edge (east of the reel): two uprights and three shelves, with crates
  const RX0 = 12, RX1 = 74, RY = 74;
  const rack = [
    ...[RX0, RX1].map((x) => bar([x, RY, SLAB], [x, RY, SLAB + 48], 3, 3)),
    ...[SLAB + 4, SLAB + 26, SLAB + 46].map((z) => block(RX0, RX1, RY - 10, RY + 2, z, z + 3)),
  ];
  const crates = [
    block(RX0 + 4, RX0 + 20, RY - 8, RY, SLAB + 7, SLAB + 19), block(RX0 + 24, RX0 + 40, RY - 8, RY, SLAB + 7, SLAB + 19),
    block(RX0 + 8, RX0 + 26, RY - 8, RY - 1, SLAB + 29, SLAB + 41), block(RX0 + 50, RX0 + 62, RY - 8, RY, SLAB + 7, SLAB + 23),
  ];
  // the light mast (south-west corner): a pole and a lamp head (fullbright)
  const mast = [S.tube([-78, -78, SLAB], [-78, -78, SLAB + 96], 2.6, { n: 6 }), block(-84, -72, -84, -72, SLAB + 96, SLAB + 104)];
  const lampHead = [block(-82, -74, -82, -74, SLAB + 104, SLAB + 110)];
  // the repair crane (east): a pedestal, an elbow-jointed two-segment boom over the parking box, a hose and a tool head
  const PX = 60, PY = -52;
  const pedestal = [block(PX - 10, PX + 10, PY - 10, PY + 10, SLAB, SLAB + 70, { bevel: 2 }), block(PX - 15, PX + 15, PY - 15, PY + 15, SLAB, SLAB + 6)];
  const SHOULDER = [PX, PY, SLAB + 70], ELBOW = [PX - 10, PY + 62, SLAB + 98], WRIST = [PX - 8, PY + 98, SLAB + 74];
  const boom = [bar(SHOULDER, ELBOW, 9, 8), bar(ELBOW, WRIST, 7, 7)];
  const joints = [S.ball(SHOULDER, 10, [0, 0, 1], { n: 8 }), S.ball(ELBOW, 8, [0, 0, 1], { n: 8 }), S.ball(WRIST, 7, [0, 0, 1], { n: 8 })];
  const head = [bar([WRIST[0], WRIST[1], WRIST[2]], [WRIST[0], WRIST[1], SLAB + 36], 4, 4), block(WRIST[0] - 12, WRIST[0] + 12, WRIST[1] - 10, WRIST[1] + 10, SLAB + 22, SLAB + 36, { bevel: 2 })];
  const hoseDown = [bar([WRIST[0], WRIST[1], SLAB + 22], [WRIST[0] - 4, WRIST[1] - 22, SLAB + 6], 1.6, 1.6)];
  // the parking box: a team-colour border on the pad's +x half (its paint is the pad texture's)
  return {
    name: "st_depot",
    parts: [
      { tex: "st_depot_pad", tris: trisOf(pad) },
      { tex: "st_depot_tank", tris: trisOf([...tanks, ...caps, ...cradles]) },
      { tex: "st_depot_pump", tris: trisOf([...pumps, ...reel]) },
      { tex: "st_depot_hose", tris: trisOf(hoses) },
      { tex: "st_depot_rack", tris: trisOf(rack) },
      { tex: "st_depot_crate", tris: trisOf(crates) },
      { tex: "st_depot_rail", tris: trisOf(rail) },
      { tex: "st_depot_arm", tris: trisOf([...pedestal, ...boom, ...joints, ...head, ...hoseDown]) },
      { tex: "st_depot_mast", tris: trisOf(mast) },
      { tex: "st_depot_lamp", tris: trisOf([...lampHead, ...pumpLamps()]) },
    ],
    textures: {
      st_depot_pad: tex("st_depot_pad", (axis, a, b, f) => {
        const s = 171, stage = stageOf(f);
        if (axis === "z") {
          // the parking box on the +x half: a team-colour border (4 wide), hazard corners
          const inBox = a > 22 && a < 88 && Math.abs(b) < 44;
          const border = inBox && (a < 26 || a > 84 || Math.abs(b) > 40);
          if (border) return panel(a, b, s, f, 1.0);
          const edge = Math.min(Math.abs(Math.abs(a) - H), Math.abs(Math.abs(b) - H));
          if (edge < 6) return wear(hazard(a, b, s, 10, 0.25), a, b, s, stage);
          return wear(concrete(a, b, s, 1.0), a, b, s, stage);
        }
        return wear(concrete(a, b, s, 0.85), a, b, s, stage);
      }),
      st_depot_tank: tex("st_depot_tank", (axis, a, b, f) => {
        const s = 177;
        if (axis === "z") return wear(sheetSteel(a, b, s, 0.9, 0.2), a, b, s, stageOf(f));
        if (b > 30 && b < 44) return panel(a, b, s, f, 1.0); // the team band
        return wear(olive(a, b, s, 1, 0.55), a, b, s, stageOf(f));
      }),
      st_depot_pump: tex("st_depot_pump", (axis, a, b, f) => {
        const s = 179;
        if (axis === "x" && b > SLAB + 36 && b < SLAB + 44) return panel(a, b, s, f, 1.0); // pump head band in team colour
        return wear(sheetSteel(a, b, s, 0.85, 0.35), a, b, s, stageOf(f));
      }),
      st_depot_hose: tex("st_depot_hose", (axis, a, b, f) => wear([0.05, 0.05, 0.05], a, b, 181, stageOf(f))),
      st_depot_rack: tex("st_depot_rack", (axis, a, b, f) => wear(sheetSteel(a, b, 183, 0.8, 0.5), a, b, 183, stageOf(f))),
      st_depot_crate: tex("st_depot_crate", (axis, a, b, f) => {
        const s = 187, stage = stageOf(f);
        if (axis === "z") return wear(hazard(a, b, s, 9, 0.3), a, b, s, stage);
        return wear(times(OLIVE, 1.1), a, b, s, stage, [0.45, 0.42, 0.3]);
      }),
      st_depot_rail: tex("st_depot_rail", (axis, a, b, f) => wear(sheetSteel(a, b, 189, 0.7, 0.5), a, b, 189, stageOf(f))),
      st_depot_arm: tex("st_depot_arm", (axis, a, b, f) => {
        const s = 191, stage = stageOf(f);
        // the boom in steel with hazard bands at the joints, the tool head in the side's colour
        if (axis === "z" && b < 0) return wear(hazard(a, b, s, 8, 0.2), a, b, s, stage);
        return wear(sheetSteel(a, b, s, 0.8, 0.35), a, b, s, stage);
      }),
      st_depot_mast: tex("st_depot_mast", (axis, a, b, f) => wear(sheetSteel(a, b, 193, 0.8, 0.4), a, b, 193, stageOf(f))),
      st_depot_lamp: tex("st_depot_lamp", (axis, a, b, f) => mix([1.0, 0.85, 0.5], [1, 1, 0.9], 0.2), 4),
    },
  };
}

// the pump heads' lamps: a small fullbright cap on each column top
function pumpLamps() {
  return [-30, 6].map((y) => block(-26, -18, y - 2, y + 2, 16 + 54, 16 + 56));
}
