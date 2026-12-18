// st_depot.mdl (HAVOC 9 Strategy): the Repair and Refit Depot. Two parts:
//   the service yard (the solid part, round the origin): a concrete platform 128 by 224 with a fuel island under a canopy (two
//     pump cabinets in the side's colour, lit read-outs, hoses), two horizontal fuel tanks on saddles behind a low rail, a parts
//     store (a steel container with a roll door), two hose reels on the front edge, a light mast with a lit lamp bar aimed at the
//     bay, and the repair crane: a slewing pedestal and a knuckle boom (main boom, jib, hydraulic rams) reaching out 170 to hold a
//     tool head and its hose over the vehicle in the bay;
//   the bay (flat, 2.5 high): a concrete apron in front (+x) with the parking box in the side's colour, hazard corners, lead-in
//     chevrons and its stencil, centred on the point st_factory.inc's ST_DEPOT_PAD (240 in front of the middle) where the
//     vehicles park; the box holds the tank's hull (301 long, 171 wide), its gun reaching over the apron's end.
// Origin: the yard's middle, at the ground. The yard x -64..64, y -112..112, 100 to the canopy; the mast 172; the crane's jib over
// the bay at 150; the bay out to x 430. Collision (st_build 14): 64 x 112 x 100, the yard; the bay is driven on and the crane's
// jib is overhead. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, glow, wear, concrete, hazard, mix, times, stageOf, teamOf, RUSTBROWN, OLIVE, fbm, step } from "./lib.mjs";
import { ext, stencil, cladding, painted, teamPaint, runs, grime, mir, emblem, PALE, DARKSTEEL, YELLOW } from "./lib.mjs";

const HX = 64, HY = 112, DECK = 8; // the yard, its deck's top
const BAY = { x0: 84, x1: 400, y: 98, mid: 240 }; // the parking box (its border's outside), centred on ST_DEPOT_PAD
const APRON = { x0: HX, x1: 430, y: 122 };
const CANOPY = { x0: 2, x1: 62, y0: -108, y1: -34, z: 92 };
const PUMPS = [-90, -54];
const TANKS = [-80, -20]; // the fuel tanks' axes (y), along x
const SHED = { x0: -60, x1: -14, y0: 44, y1: 108, h: 62 };
const MAST = [56, 104];
// the crane: the pedestal's foot, the boom's root (shoulder), the knuckle (elbow), the jib's tip (wrist) and the tool head below it
const PED = [40, 62], SHOULDER = [40, 62, 72], ELBOW = [110, 34, 168], WRIST = [214, 4, 150], HEAD = 112;

export function depot() {
  // ---- the yard's platform and the bay
  const deck = [block(-HX, HX, -HY, HY, 0, DECK, { bevel: 2.5 })];
  const apron = [block(APRON.x0, APRON.x1, -APRON.y, APRON.y, 0, 2.5, { bevel: 1.5 })];
  const kerbs = [block(HX - 2, HX + 6, -HY, HY, 0, 4, { bevel: 1.2 }), block(BAY.x1 + 4, BAY.x1 + 12, -60, 60, 2.5, 7, { bevel: 1.5 })]; // the yard's edge, a wheel stop

  // ---- the fuel island and its canopy
  const island = [block(CANOPY.x0 + 8, CANOPY.x1 - 4, -104, -40, DECK, DECK + 6, { bevel: 1.5 })];
  const pumps = PUMPS.flatMap((y) => [block(22, 44, y - 9, y + 9, DECK + 6, DECK + 52, { bevel: 2 }), block(24, 42, y - 7, y + 7, DECK + 52, DECK + 58, { bevel: 1.5 })]);
  const displays = PUMPS.map((y) => block(44, 44.6, y - 6, y + 6, DECK + 36, DECK + 46));
  const nozzles = PUMPS.map((y) => block(44, 48, y + 4, y + 7, DECK + 24, DECK + 34, { bevel: 0.6 }));
  const hoses = PUMPS.flatMap((y) => [bar([46, y + 5.5, DECK + 24], [52, y + 9, DECK + 12], 1.6, 1.6), bar([52, y + 9, DECK + 12], [44, y + 9, DECK + 40], 1.6, 1.6)]);
  const canopyPosts = [[CANOPY.x0 + 6, CANOPY.y0 + 6], [CANOPY.x0 + 6, CANOPY.y1 - 6], [CANOPY.x1 - 6, CANOPY.y0 + 6], [CANOPY.x1 - 6, CANOPY.y1 - 6]].map(([x, y]) => bar([x, y, DECK], [x, y, CANOPY.z], 5, 5));
  const canopy = [ext("y", [[CANOPY.x0 - 4, CANOPY.z], [CANOPY.x1 + 6, CANOPY.z], [CANOPY.x1 + 6, CANOPY.z + 4], [CANOPY.x1, CANOPY.z + 9], [CANOPY.x0 - 4, CANOPY.z + 7]], CANOPY.y0 - 4, CANOPY.y1 + 4)];
  const canopyLights = [block(CANOPY.x0 + 14, CANOPY.x1 - 10, -80, -76, CANOPY.z - 2, CANOPY.z), block(CANOPY.x0 + 14, CANOPY.x1 - 10, -66, -62, CANOPY.z - 2, CANOPY.z)];

  // ---- the fuel tanks: horizontal, on saddles, a walkway and ladder on their ends, a filler dome
  const tanks = TANKS.flatMap((y) => [
    S.tube([-58, y, DECK + 28], [-4, y, DECK + 28], 20, { n: 14, bevel: 3 }),
    S.tube([-38, y, DECK + 46], [-38, y, DECK + 52], 6, { n: 8 }),
  ]);
  const saddles = TANKS.flatMap((y) => [-48, -14].map((x) => ext("x", [[y - 18, DECK], [y + 18, DECK], [y + 14, DECK + 18], [y - 14, DECK + 18]], x - 3, x + 3)));
  const pipes = [bar([-30, TANKS[0], DECK + 10], [-30, TANKS[1], DECK + 10], 3, 3), bar([-30, TANKS[0], DECK + 10], [20, -72, DECK + 10], 3, 3)];

  // ---- the parts store: a steel container, its roll door facing +x, a team roof
  const shed = [block(SHED.x0, SHED.x1, SHED.y0, SHED.y1, DECK, DECK + SHED.h, { bevel: 1.5 })];
  const shedRoof = [ext("y", [[SHED.x0 - 3, DECK + SHED.h], [SHED.x1 + 3, DECK + SHED.h], [SHED.x1 + 3, DECK + SHED.h + 3], [SHED.x0 - 3, DECK + SHED.h + 8]], SHED.y0 - 3, SHED.y1 + 3)];

  // ---- the hose reels on the front edge, the rail round the back and sides, the light mast and its lamps
  const reels = [-8, 18].flatMap((y) => [
    S.tube([54, y - 8, DECK + 18], [54, y + 8, DECK + 18], 12, { n: 12 }),
    S.tube([54, y - 9.5, DECK + 18], [54, y - 8, DECK + 18], 15, { n: 12 }), S.tube([54, y + 8, DECK + 18], [54, y + 9.5, DECK + 18], 15, { n: 12 }),
    bar([54, y - 11, DECK], [54, y - 11, DECK + 20], 3, 3), bar([54, y + 11, DECK], [54, y + 11, DECK + 20], 3, 3),
  ]);
  const reelHose = [-8, 18].map((y) => bar([62, y, DECK + 8], [74, y + 6, 3], 2.4, 2.4));
  const rail = [];
  const railLine = (x0, y0, x1, y1) => {
    const L = Math.hypot(x1 - x0, y1 - y0), n = Math.max(1, Math.round(L / 36));
    for (let i = 0; i <= n; i++) rail.push(bar([x0 + ((x1 - x0) * i) / n, y0 + ((y1 - y0) * i) / n, DECK], [x0 + ((x1 - x0) * i) / n, y0 + ((y1 - y0) * i) / n, DECK + 36], 2.6, 2.6));
    for (const z of [DECK + 18, DECK + 35]) rail.push(bar([x0, y0, z], [x1, y1, z], 2, 2));
  };
  railLine(-HX + 4, -HY + 4, -HX + 4, SHED.y0 - 4);
  railLine(-HX + 4, -HY + 4, CANOPY.x0 - 6, -HY + 4);
  railLine(SHED.x1 + 4, HY - 4, MAST[0] - 8, HY - 4);
  const mast = [
    block(MAST[0] - 7, MAST[0] + 7, MAST[1] - 7, MAST[1] + 7, DECK, DECK + 6, { bevel: 1.5 }),
    S.tube([MAST[0], MAST[1], DECK + 6], [MAST[0], MAST[1], 162], 3, { r1: 2.2, n: 8 }),
    bar([MAST[0], MAST[1] - 14, 162], [MAST[0], MAST[1] + 6, 162], 3, 3), // the lamp bar
  ];
  const lampHouses = [MAST[1] - 12, MAST[1] + 2].map((y) => ext("y", [[MAST[0] - 2, 165], [MAST[0] + 8, 165], [MAST[0] + 10, 156], [MAST[0] - 2, 158]], y - 5, y + 5));
  const lamps = [MAST[1] - 12, MAST[1] + 2].map((y) => ext("y", [[MAST[0] + 8.5, 164.5], [MAST[0] + 10.8, 156.3], [MAST[0] + 11.4, 156.6], [MAST[0] + 9.1, 164.8]], y - 4, y + 4));

  // ---- the crane: slewing pedestal, main boom, jib, the rams, the tool head and its hose
  const pedestal = [
    S.tube([PED[0], PED[1], DECK], [PED[0], PED[1], DECK + 6], 18, { n: 10, bevel: 1.5 }), // the slewing ring's base
    S.tube([PED[0], PED[1], DECK + 6], [PED[0], PED[1], 56], 11, { r1: 9, n: 10 }),
    block(PED[0] - 14, PED[0] + 14, PED[1] - 12, PED[1] + 12, 56, 70, { bevel: 2.5 }), // the turret
  ];
  const boom = [
    bar(SHOULDER, ELBOW, 12, 10, { bevel: 1.5 }), bar(ELBOW, WRIST, 9, 8, { bevel: 1.2 }),
    S.tube([SHOULDER[0], SHOULDER[1] - 7, SHOULDER[2]], [SHOULDER[0], SHOULDER[1] + 7, SHOULDER[2]], 8, { n: 10 }),
    S.tube([ELBOW[0], ELBOW[1] - 6, ELBOW[2]], [ELBOW[0], ELBOW[1] + 6, ELBOW[2]], 7, { n: 10 }),
    S.tube([WRIST[0], WRIST[1] - 5, WRIST[2]], [WRIST[0], WRIST[1] + 5, WRIST[2]], 5, { n: 8 }),
  ];
  // a ram from the turret up under the boom, and one along the boom's top to the jib's heel
  const along = (p, q, t) => p.map((v, k) => v + (q[k] - v) * t);
  const ramA0 = [PED[0] + 14, PED[1] - 4, 60], ramA1 = along(SHOULDER, ELBOW, 0.45);
  const ramB0 = along(SHOULDER, ELBOW, 0.55).map((v, k) => v + (k === 2 ? 8 : 0)), ramB1 = along(ELBOW, WRIST, 0.12).map((v, k) => v + (k === 2 ? 7 : 0));
  const rams = [
    S.tube(ramA0, along(ramA0, ramA1, 0.55), 4, { n: 8 }), S.tube(along(ramA0, ramA1, 0.5), ramA1, 2.2, { n: 8 }),
    S.tube(ramB0, along(ramB0, ramB1, 0.55), 3.4, { n: 8 }), S.tube(along(ramB0, ramB1, 0.5), ramB1, 1.9, { n: 8 }),
  ];
  const head = [
    bar([WRIST[0], WRIST[1], WRIST[2] - 4], [WRIST[0], WRIST[1], HEAD + 14], 4, 4),
    block(WRIST[0] - 10, WRIST[0] + 10, WRIST[1] - 8, WRIST[1] + 8, HEAD, HEAD + 14, { bevel: 2 }), // the tool head's body
    S.tube([WRIST[0], WRIST[1], HEAD], [WRIST[0], WRIST[1], HEAD - 10], 3.2, { n: 8 }), // the spindle
    ...[-1, 1].map((k) => bar([WRIST[0] + k * 6, WRIST[1], HEAD], [WRIST[0] + k * 9, WRIST[1], HEAD - 12], 2, 3)), // the grippers
  ];
  const hoseRun = [[PED[0] + 8, PED[1] + 10, 68], along(SHOULDER, ELBOW, 0.5).map((v, k) => v + [0, 7, 4][k]), [ELBOW[0], ELBOW[1] + 8, ELBOW[2] + 2], along(ELBOW, WRIST, 0.6).map((v, k) => v + [0, 7, 3][k]), [WRIST[0] + 4, WRIST[1] + 6, WRIST[2] - 6], [WRIST[0] + 10, WRIST[1] + 7, HEAD + 22], [WRIST[0] + 8, WRIST[1] + 6, HEAD + 8]];
  const craneHose = hoseRun.slice(1).map((p, i) => bar(hoseRun[i], p, 2.2, 2.2));

  return {
    name: "st_depot",
    layout: "packed",
    parts: [
      { tex: "st_depot_slab", tris: trisOf([...deck, ...apron, ...kerbs, ...island, ...saddles]) },
      { tex: "st_depot_tank", tris: trisOf(tanks) },
      { tex: "st_depot_pump", tris: trisOf([...pumps, ...nozzles]) },
      { tex: "st_depot_steel", tris: trisOf([...canopyPosts, ...canopy, ...rail, ...mast, ...lampHouses, ...reels, ...pipes]) },
      { tex: "st_depot_shed", tris: trisOf([...shed, ...shedRoof]) },
      { tex: "st_depot_crane", tris: trisOf([...pedestal, ...boom, ...rams, ...head]) },
      { tex: "st_depot_hose", tris: trisOf([...hoses, ...reelHose, ...craneHose]) },
      { tex: "st_depot_lamp", tris: trisOf([...lamps, ...canopyLights]) },
      { tex: "st_depot_display", tris: trisOf(displays) },
    ],
    textures: {
      st_depot_slab: tex("st_depot_slab", (axis, a, b, f, sign) => {
        const s = 171, stage = stageOf(f), team = teamOf(f);
        if (axis === "z" && sign > 0 && a > APRON.x0) {
          // the bay: the parking box in the side's colour (hazard yellow for neutral), hazard corners, chevrons and its stencil
          let c = concrete(a, b, s, 0.95);
          if ((((a - APRON.x0) / 64) % 1 + 1) % 1 * 64 < 0.8 || Math.abs(b) < 0.4) c = times(c, 0.62);
          const ins = a > BAY.x0 && a < BAY.x1 && Math.abs(b) < BAY.y;
          const border = ins && (a < BAY.x0 + 6 || a > BAY.x1 - 6 || Math.abs(b) > BAY.y - 6);
          const corner = ins && (a < BAY.x0 + 30 || a > BAY.x1 - 30) && Math.abs(b) > BAY.y - 30;
          const line = team ? teamPaint(a, b, s, f) : times(YELLOW, 1.05);
          if (border) c = corner ? hazard(a, b, s, 10, 0.3) : mix(c, line, 0.9);
          // chevrons pointing in, at the open end; the stencil across the box's far end
          const u = a - (APRON.x1 - 22), chev = Math.abs(Math.abs(b) * 0.55 - u) < 4 && Math.abs(b) < 40 && u > -26 && u < 26;
          if (chev) c = mix(c, line, 0.85);
          if (stencil(a, b, "REPAIR", BAY.x0 + 24, 0, 18, 1) && ins) c = mix(c, times(PALE, 0.95), 0.9);
          if (ins && Math.hypot(a - BAY.mid, b) < 30 && emblem(a, b, team, BAY.mid, 0, 28, 1)) c = mix(c, line, 0.8);
          c = mix(c, [0.08, 0.07, 0.06], 0.4 * step(0.7, 0.84, fbm(a * 0.06, b * 0.06, s + 9, 3))); // oil
          return wear(c, a, b, s, stage);
        }
        if (axis === "z" && sign > 0) {
          // the yard's deck: hazard edge along the front, walkways marked, stains
          let c = concrete(a, b, s, 0.9);
          if (a > HX - 8) c = hazard(a, b, s, 10, 0.3);
          c = mix(c, [0.1, 0.09, 0.07], 0.45 * step(0.66, 0.8, fbm(a * 0.08, b * 0.08, s + 3, 3)));
          return wear(c, a, b, s, stage);
        }
        const c = concrete(a, b, s, 0.8);
        return wear(mix(c, [0.25, 0.2, 0.15], 0.4 * grime(a, b, s, 8)), a, b, s, stage);
      }),
      st_depot_tank: tex("st_depot_tank", (axis, a, b, f, sign) => {
        const s = 177, stage = stageOf(f), m = mir(axis, sign);
        // painted pale grey (fuel), the side's band round each, a hazard diamond and stencil on the side
        if (axis !== "x" && Math.abs(a + 31) < 5) return wear(teamPaint(a, b, s, f), a, b, s, stage);
        let c = painted(a, b, s, [0.55, 0.55, 0.5], 0.25);
        if (axis === "y" && stencil(a, b, "F-34", -16, DECK + 28, 6, m)) c = [0.08, 0.08, 0.07];
        if (axis === "y" && Math.abs(a + 46) + Math.abs(b - DECK + -28) < 7) c = times(YELLOW, 1.05);
        return wear(mix(c, RUSTBROWN, runs(a, b, s, [DECK + 46], 18, 0.6)), a, b, s, stage);
      }),
      st_depot_pump: tex("st_depot_pump", (axis, a, b, f, sign) => {
        const s = 179, stage = stageOf(f);
        if (b > DECK + 52) return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
        if (axis === "x" && sign > 0 && b > DECK + 32 && b < DECK + 50) return wear(painted(a, b, s, [0.1, 0.1, 0.1]), a, b, s, stage); // the read-out's bezel
        if (b < DECK + 14) return wear(painted(a, b, s, [0.2, 0.2, 0.19]), a, b, s, stage);
        return wear(teamPaint(a, b, s, f, 0.95), a, b, s, stage, [0.5, 0.5, 0.47]);
      }),
      st_depot_steel: tex("st_depot_steel", (axis, a, b, f, sign) => {
        const s = 183, stage = stageOf(f);
        // the canopy's fascia (its +x and -x faces between 92 and 101) in the side's colour with a stencil; the rest painted steel
        if (axis === "x" && b > CANOPY.z && b < CANOPY.z + 9 && a < CANOPY.y1 + 6) {
          let c = teamPaint(a, b, s, f);
          if (sign > 0 && stencil(a, b, "FUEL", -71, CANOPY.z + 4.5, 5.5, mir(axis, sign))) c = times(PALE, 0.95);
          return wear(c, a, b, s, stage);
        }
        return wear(painted(a, b, s, [0.24, 0.26, 0.22], 0.35), a, b, s, stage);
      }),
      st_depot_shed: tex("st_depot_shed", (axis, a, b, f, sign) => {
        const s = 187, stage = stageOf(f), m = mir(axis, sign);
        if (b > DECK + SHED.h) return wear(axis === "z" ? teamPaint(a, b, s, f, 0.9) : painted(a, b, s, DARKSTEEL), a, b, s, stage);
        if (axis === "x" && sign > 0) {
          // the roll door, ribbed, a hazard foot
          if (Math.abs(a - 76) < 22 && b < DECK + 50) {
            if (b < DECK + 4) return wear(hazard(a, b, s, 8, 0.3), a, b, s, stage);
            const t = (((b - DECK) / 4) % 1 + 1) % 1;
            return wear(times(painted(a, b, s, [0.3, 0.31, 0.3]), t > 0.8 ? 1.2 : t < 0.15 ? 0.6 : 1), a, b, s, stage);
          }
        }
        let c = cladding(a, b, s, OLIVE, { rib: 6, sheet: 400, girts: [DECK + SHED.h - 1], foot: DECK, rust: 0.6 });
        if (axis === "y" && sign < 0 && Math.hypot(a + 37, b - 42) < 14) c = emblem(a, b, teamOf(f), -37, 42, 13, m) ? teamPaint(a, b, s, f) : times(PALE, 0.85);
        if (axis === "y" && stencil(a, b, "PARTS", -37, 20, 6, m)) c = times(PALE, 0.9);
        return wear(c, a, b, s, stage);
      }),
      st_depot_crane: tex("st_depot_crane", (axis, a, b, f) => {
        const s = 191, stage = stageOf(f);
        // crane yellow, worn to the primer, oil runs; hazard bands round the knuckle; the pedestal's foot in the side's colour
        if (b < 54) return wear(teamPaint(a, b, s, f, 0.9), a, b, s, stage);
        const near = Math.hypot(a - (axis === "y" ? ELBOW[0] : ELBOW[1]), b - ELBOW[2]) < 16 && axis !== "z";
        if (near) return wear(hazard(a, b, s, 7, 0.3), a, b, s, stage);
        let c = painted(a, b, s, [0.7, 0.55, 0.12], 0.45);
        c = mix(c, [0.12, 0.1, 0.06], 0.5 * step(0.62, 0.8, fbm(a * 0.3, b * 0.08, s + 2, 3)));
        return wear(c, a, b, s, stage);
      }),
      st_depot_hose: tex("st_depot_hose", (axis, a, b, f) => wear(times([0.07, 0.07, 0.065], 0.9 + 0.3 * fbm(a * 0.5, b * 0.5, 181, 2)), a, b, 181, stageOf(f))),
      st_depot_lamp: glow("st_depot_lamp", () => [1, 0.95, 0.78], 16),
      st_depot_display: glow("st_depot_display", (axis, a, b) => ((((b - 8) / 3.2) % 1 + 1) % 1 < 0.6 && Math.abs(((a % 12) + 12) % 12 - 6) < 4.5 ? [0.45, 1, 0.55] : [0.04, 0.12, 0.06]), 32),
    },
  };
}
