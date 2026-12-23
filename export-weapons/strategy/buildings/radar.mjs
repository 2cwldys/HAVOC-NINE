// st_radar.mdl and st_radar_dish.mdl (HAVOC 9 Strategy): the Radar Mast. The mast: a concrete plinth, a small equipment shelter
// (clad steel, a roof with an air unit and a whip aerial, a door, a side-coloured eave band and badge) and two cabinets beside the
// foot, and a tapering lattice mast (four legs, rungs and X bracing) whose AXIS IS THE MODEL ORIGIN, banded orange and grey like an
// aviation mast, with a ladder up its -x face, a small platform near the top, a cable run from the shelter, and a flange / turntable
// at z 224 where the dish sits. Two fullbright aviation lamps on arms at the top. Everything within x -56..56, y -48..48, 224 tall.
// Collision (st_build): 48 x 40 x 224. The dish is its own model (st_radar_dish.mdl: origin = its rotation axis at its mounting
// flange, z 0 = the mast's z 224): a slotted-bar curved reflector on a truss backing with a feed horn on struts, 104 wide at most
// (radius 52 about the axis), 48 tall. Both: skins 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, glow, wear, concrete, hazard, mix, times, stageOf, teamOf, RUSTBROWN, fbm, step } from "./lib.mjs";
import { ext, emblem, stencil, painted, teamPaint, runs, grime, cladding, mir, PALE, DARKSTEEL, GREYGREEN } from "./lib.mjs";

const at = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
const Z0 = 12, Z1 = 200, TOP = 224;
const hw = (z) => 14 - (8 * (z - Z0)) / (Z1 - Z0); // the mast's half width at z

export function radar() {
  const base = [block(-52, 52, -44, 44, 0, 8, { bevel: 2 }), block(-20, 20, -20, 20, 8, Z0, { bevel: 1 })];
  // the shelter (-y side of the foot) and two cabinets (+y)
  const shelter = [block(22, 52, -40, -6, 8, 46, { bevel: 0.6 })];
  const roof = [block(21, 53, -41, -5, 46, 50, { bevel: 1.5 }), block(32, 46, -34, -22, 50, 56, { bevel: 1 })];
  const whip = [S.tube([28, -10, 50], [28, -10, 84], 0.6, { n: 4 }), S.tube([28, -10, 50], [28, -10, 54], 1.4, { n: 6 })];
  const door = [block(52, 52.6, -33, -15, 8, 40)];
  const cabinets = [[8, 26], [28, 46]].map(([y0, y1]) => block(24, 40, y0, y1, 8, 44, { bevel: 1 }));
  const teamPlates = [block(52, 52.8, -37, -34, 8, 44), block(51, 53.2, -41.2, -4.8, 44, 46.2), block(40, 40.8, 10, 24, 20, 40), block(40, 40.8, 30, 44, 20, 40)];
  // the mast: four legs, rungs every bay, X bracing
  const mast = [];
  const corner = (sx, sy, z) => [sx * hw(z), sy * hw(z), z];
  for (const sx of [1, -1]) for (const sy of [1, -1]) mast.push(bar(corner(sx, sy, Z0), corner(sx, sy, Z1 + 2), 2.6, 2.6));
  const BAYS = 8, dz = (Z1 - Z0) / BAYS;
  const faces = [[[1, 1], [1, -1]], [[1, -1], [-1, -1]], [[-1, -1], [-1, 1]], [[-1, 1], [1, 1]]];
  for (let k = 0; k < BAYS; k++) {
    const z0 = Z0 + k * dz, z1 = z0 + dz;
    for (const [a, b] of faces) {
      mast.push(bar(corner(...a, z0), corner(...b, z1), 1.5, 1.5), bar(corner(...b, z0), corner(...a, z1), 1.5, 1.5));
      if (k > 0) mast.push(bar(corner(...a, z0), corner(...b, z0), 1.8, 1.8));
    }
  }
  mast.push(block(-8, 8, -8, 8, Z1, Z1 + 3, { bevel: 0.6 }));
  // the head: a collar, gussets, the turntable flange at TOP
  const head = [S.cyl(at(0, 0, Z1 + 3), 9, 0, 11, { n: 12 }), S.cyl(at(0, 0, Z1 + 14), 13, 0, 7, { n: 14, bevel: 1 }), S.cyl(at(0, 0, 221), 14.5, 0, TOP - 221, { n: 16, bevel: 0.8 })];
  for (const [sx, sy] of [[1, 1], [1, -1], [-1, 1], [-1, -1]]) head.push(bar([sx * 6.4, sy * 6.4, Z1], [sx * 5, sy * 5, Z1 + 14], 2, 2));
  const bolts = [];
  for (let i = 0; i < 8; i++) { const t = (i * Math.PI) / 4; bolts.push(S.cyl(at(11 * Math.cos(t), 11 * Math.sin(t), TOP - 1.2), 1.2, 0, 1.2, { n: 6 })); } // prettier-ignore
  // the ladder up the -x face to past the platform
  const lx = (z) => -hw(z) - 2.6, ladder = [bar([lx(Z0), -3.6, Z0], [lx(190), -3.6, 190], 1.1, 1.1), bar([lx(Z0), 3.6, Z0], [lx(190), 3.6, 190], 1.1, 1.1)];
  for (let z = 20; z < 190; z += 8) ladder.push(bar([lx(z), -3.6, z], [lx(z), 3.6, z], 0.8, 0.8));
  for (const z of [40, 90, 140]) ladder.push(bar([lx(z), 3.6, z], [-hw(z) + 0.5, 3.6, z], 0.8, 0.8), bar([lx(z), -3.6, z], [-hw(z) + 0.5, -3.6, z], 0.8, 0.8));
  // the platform near the top: a deck, brackets to the legs, a rail (open at the ladder)
  const PZ = 176, deckP = [block(-13, 13, -13, 13, PZ - 2.5, PZ, { bevel: 0.6 })];
  const brackets = [[1, 1], [1, -1], [-1, 1], [-1, -1]].map(([sx, sy]) => bar([sx * hw(160), sy * hw(160), 160], [sx * 12, sy * 12, PZ - 2.5], 1.6, 1.6));
  const rail = [];
  for (const [x, y] of [[13, 13], [13, -13], [-13, 13], [-13, -13]]) rail.push(bar([x, y, PZ], [x, y, PZ + 11], 1.4, 1.4));
  rail.push(bar([13, -13, PZ + 11], [13, 13, PZ + 11], 1.2, 1.2), bar([-13, 13, PZ + 11], [13, 13, PZ + 11], 1.2, 1.2), bar([-13, -13, PZ + 11], [13, -13, PZ + 11], 1.2, 1.2), bar([-13, -13, PZ + 11], [-13, -6, PZ + 11], 1.2, 1.2), bar([-13, 13, PZ + 11], [-13, 6, PZ + 11], 1.2, 1.2), bar([-13, -6, PZ], [-13, -6, PZ + 11], 1.2, 1.2), bar([-13, 6, PZ], [-13, 6, PZ + 11], 1.2, 1.2)); // prettier-ignore
  // the cable run: from the shelter over to the mast and up its +x face; straps; a junction box
  const cx = (z) => hw(z) + 2.8, cable = [S.tube([22, -12, 38], [17, -12, 38], 1.3, { n: 6 }), S.tube([17, -12, 38], [cx(38), 5, 38], 1.3, { n: 6 })];
  const zs = [38, 80, 120, 160, 202];
  for (let i = 0; i + 1 < zs.length; i++) cable.push(S.tube([cx(zs[i]), 5, zs[i]], [cx(zs[i + 1]), 5, zs[i + 1]], 1.3, { n: 6 }));
  cable.push(S.tube([cx(202), 5, 202], [6, 3, Z1 + 8], 1.3, { n: 6 }));
  const junction = [block(cx(38) - 3, cx(38) + 3, 1, 9, 30, 38, { bevel: 0.6 })];
  const straps = zs.slice(1, 4).map((z) => block(cx(z) - 2.2, hw(z) + 0.5, 3, 7, z - 1, z + 1));
  // the aviation lamps, on arms at the head
  const arms = [bar([6, 6, Z1 + 4], [15, 15, Z1 + 10], 1.2, 1.2), bar([-6, -6, Z1 + 4], [-15, -15, Z1 + 10], 1.2, 1.2)];
  const lamps = [S.ball([15, 15, Z1 + 12.5], 2.8, [0, 0, 1], { n: 8 }), S.ball([-15, -15, Z1 + 12.5], 2.8, [0, 0, 1], { n: 8 }), S.ball([13, -13, PZ + 13.5], 2, [0, 0, 1], { n: 8 })];

  return {
    name: "st_radar",
    layout: "packed",
    parts: [
      { tex: "st_radar_base", tris: trisOf(base) },
      { tex: "st_radar_wall", tris: trisOf([...shelter, ...cabinets]) },
      { tex: "st_radar_trim", tris: trisOf([...roof, ...door, ...whip]) },
      { tex: "st_radar_steel", tris: trisOf([...mast, ...head, ...bolts, ...ladder, ...deckP, ...brackets, ...rail, ...straps, ...junction, ...arms]) },
      { tex: "st_radar_team", tris: trisOf(teamPlates) },
      { tex: "st_radar_cable", tris: trisOf(cable) },
      { tex: "st_radar_lamp", tris: trisOf(lamps) },
    ],
    textures: {
      st_radar_base: tex("st_radar_base", (axis, a, b, f) => wear(axis === "z" ? concrete(a, b, 201, 0.9) : mix(concrete(a, b, 201, 0.8), [0.25, 0.2, 0.15], 0.4 * grime(a, b, 201, 8)), a, b, 201, stageOf(f)), 0, undefined, { size: 128 }),
      st_radar_wall: tex("st_radar_wall", (axis, a, b, f, sign) => {
        const s = 203, stage = stageOf(f), m = mir(axis, sign);
        if (axis === "z") return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
        let c = cladding(a, b, s, GREYGREEN, { rib: 6, sheet: 30, girts: [26], foot: 8, rust: 0.5 });
        if (axis === "y" && sign < 0 && stencil(a, b, "RADAR", 37, 34, 6, m)) c = times(DARKSTEEL, 1);
        if (b > 41 && b < 46 && b !== 0) c = hazard(a, b, s, 6, 0.3);
        return wear(c, a, b, s, stage);
      }, 0, undefined, { size: 128 }),
      st_radar_trim: tex("st_radar_trim", (axis, a, b, f) => {
        const s = 205, stage = stageOf(f);
        let c = painted(a, b, s, [0.24, 0.26, 0.22], 0.4);
        if (axis === "x" && b < 14 && b > 8) c = hazard(a, b, s, 5, 0.3);
        if (axis === "z" && (((a + b) % 5) + 5) % 5 < 1.2) c = times(c, 0.5); // the air unit's grille
        return wear(c, a, b, s, stage);
      }, 0, undefined, { size: 128 }),
      st_radar_steel: tex("st_radar_steel", (axis, a, b, f) => {
        const s = 207, stage = stageOf(f);
        let c = painted(a, b, s, [0.38, 0.4, 0.36], 0.35);
        if (b > 44 && b < Z1 + 3) { const band = Math.floor((b - 44) / 26) % 2 === 0; if (band) c = mix(c, [0.78, 0.3, 0.1], 0.82); } // aviation orange bands
        if (b > Z1 + 3) c = painted(a, b, s, [0.3, 0.31, 0.3], 0.4);
        return wear(c, a, b, s, stage);
      }, 0, undefined, { size: 256 }),
      st_radar_team: tex("st_radar_team", (axis, a, b, f, sign) => {
        const s = 209, stage = stageOf(f);
        let c = teamPaint(a, b, s, f);
        if (axis === "x" && sign > 0 && emblem(a, b, teamOf(f), -25, 26, 5, mir(axis, sign))) c = times(PALE, 0.9);
        return wear(c, a, b, s, stage);
      }, 0, undefined, { size: 64 }),
      st_radar_cable: tex("st_radar_cable", (axis, a, b, f) => wear(mix([0.05, 0.05, 0.05], [0.14, 0.13, 0.12], fbm(a, b, 211, 2)), a, b, 211, Math.max(0, stageOf(f) - 1)), 0, undefined, { size: 32 }),
      st_radar_lamp: glow("st_radar_lamp", () => [1, 0.22, 0.14], 16),
    },
  };
}

// ---- the dish: origin on its rotation axis at the mounting flange (z 0). The reflector is a curved sheet (a parabolic cylinder,
// concave to +x) of slotted bars, 100 wide (y), 40 tall, its middle 4 behind the axis; a truss backing; a feed horn on four struts.
export function radarDish() {
  const xr = (y) => -4 + 0.0045 * y * y, xb = (y) => xr(y) - 5, ZC = 24;
  const ys = Array.from({ length: 17 }, (_, i) => -50 + 6.25 * i);
  const path = ys.map((y) => [xr(y), y, ZC]);
  const sheet = S.sweepTris([[-0.8, -20], [0.8, -20], [0.8, 20], [-0.8, 20]], path).map((t) => t.map((c) => ({ p: c.p })));
  const strips = [20, -23.5].flatMap((z0) => S.sweepTris([[-1.2, z0], [1.2, z0], [1.2, z0 + 3.5], [-1.2, z0 + 3.5]], path).map((t) => t.map((c) => ({ p: c.p }))));
  const truss = [];
  for (let i = 0; i + 1 < ys.length; i++) for (const z of [8, 40]) truss.push(bar([xb(ys[i]), ys[i], z], [xb(ys[i + 1]), ys[i + 1], z], 1.8, 1.8));
  const ribY = [-48, -32, -16, 0, 16, 32, 48];
  ribY.forEach((y, i) => {
    truss.push(bar([xb(y), y, 8], [xb(y), y, 40], 1.8, 1.8), bar([xb(y), y, 8], [xr(y), y, 8], 1.4, 1.4), bar([xb(y), y, 40], [xr(y), y, 40], 1.4, 1.4));
    if (i + 1 < ribY.length) { const y2 = ribY[i + 1]; truss.push(i % 2 ? bar([xb(y), y, 8], [xb(y2), y2, 40], 1.3, 1.3) : bar([xb(y), y, 40], [xb(y2), y2, 8], 1.3, 1.3)); }
  });
  // the turntable, the column up to the truss, braces
  const mount = [S.cyl(at(0, 0, 0), 14, 0, 5, { n: 14, bevel: 0.8 }), block(-16, -6, -7, 7, 5, 32, { bevel: 0.8 }), block(-18, -4, -9, 9, 24, 28, { bevel: 0.6 })];
  for (const sy of [1, -1]) mount.push(bar([-12, sy * 8, 6], [xb(sy * 24), sy * 24, 12], 2, 2), bar([-10, sy * 7, 28], [xb(sy * 16), sy * 16, 36], 1.8, 1.8));
  // the feed horn at (26, 0, 24) on struts
  const horn = [S.tube([21, 0, ZC], [28, 0, ZC], 1.8, { n: 8, r1: 4.2 }), block(15, 21, -2, 2, ZC - 2, ZC + 2, { bevel: 0.5 })];
  const struts = [bar([xr(0), 0, 44], [18, 0, ZC + 2], 1.5, 1.5), bar([xr(0), 0, 4], [18, 0, ZC - 2], 1.5, 1.5), bar([xr(-40), -40, ZC], [18, -1, ZC], 1.5, 1.5), bar([xr(40), 40, ZC], [18, 1, ZC], 1.5, 1.5)];
  return {
    name: "st_radar_dish",
    layout: "packed",
    parts: [
      { tex: "st_rdish_refl", tris: sheet },
      { tex: "st_rdish_team", tris: strips },
      { tex: "st_rdish_steel", tris: trisOf([...truss, ...mount, ...struts]) },
      { tex: "st_rdish_horn", tris: trisOf(horn) },
    ],
    textures: {
      st_rdish_refl: tex("st_rdish_refl", (axis, a, b, f, sign) => {
        const s = 221, stage = stageOf(f);
        if (axis !== "x" || sign < 0) return wear(painted(a, b, s, [0.28, 0.3, 0.27], 0.4), a, b, s, stage);
        // slotted bars: dark gaps between pale slats (rows every 4 up the face), ribs every 12 across
        const row = (((b / 4) % 1) + 1) % 1, rib = ((((a + 2) / 12) % 1) + 1) % 1;
        let c = painted(a, b, s, [0.62, 0.63, 0.58], 0.25);
        if (row < 0.34 && rib > 0.07) c = [0.07, 0.07, 0.07];
        if (rib < 0.07) c = times(c, 0.6);
        return wear(c, a, b, s, stage);
      }, 0, undefined, { size: 256 }),
      st_rdish_team: tex("st_rdish_team", (axis, a, b, f) => wear(teamPaint(a, b, 223, f), a, b, 223, stageOf(f)), 0, undefined, { size: 64 }),
      st_rdish_steel: tex("st_rdish_steel", (axis, a, b, f) => {
        const s = 225;
        let c = painted(a, b, s, [0.36, 0.38, 0.34], 0.4);
        if (axis === "z" && Math.hypot(a, b) < 14.5 && Math.hypot(a, b) > 12) c = hazard(a, b, s, 4, 0.3);
        return wear(c, a, b, s, stageOf(f));
      }, 0, undefined, { size: 128 }),
      st_rdish_horn: tex("st_rdish_horn", (axis, a, b, f) => wear(painted(a, b, 227, [0.2, 0.2, 0.19], 0.5), a, b, 227, Math.max(0, stageOf(f) - 1)), 0, undefined, { size: 32 }),
    },
  };
}
