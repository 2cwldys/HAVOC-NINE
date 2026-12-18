// st_barracks.mdl (HAVOC 9 Strategy): the fortified bunkhouse. A long hut of ribbed steel on a concrete plinth under an arched roof
// (a barrel vault of twelve facets), its ends gabled to the arch, a generator set at its +x end. At its -x end a sandbagged entrance porch (a door, a lit lamp, a
// stencil, berms of three courses each side), on its long sides low sandbag blast walls, windows with steel shutters propped open
// over them (some lit), a side door with a hood on +y, two vent cowls and a stove pipe on the roof, a team flag on a pole by the
// entrance. Team colour: the arch's crown stripe and its badge (they read from above), the band along each side, the porch hood,
// the flag. 384 long (x -192..192), 256 wide (y -128..128 over the blast walls), 160 tall with the flag. Origin: the floor at the
// centre. Collision (st_build 2): 192 x 128 x 160. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, glow, wear, concrete, hazard, mix, times, stageOf, teamOf, RUSTBROWN, OLIVE, fbm, step } from "./lib.mjs";
import { ext, emblem, stencil, cladding, painted, glass, teamPaint, grime, mir, sandbagWall, bagPaint, PALE, DARKSTEEL } from "./lib.mjs";

const X0 = -176, X1 = 176, HW = 100, WALL = 76, PL = 10; // the hut; its walls to WALL
const EZ = 72, CROWN = 128, EY = HW + 6; // the arch springs from the eaves (y +-EY, z EZ) and rises to CROWN
const R = (EY * EY + (CROWN - EZ) ** 2) / (2 * (CROWN - EZ)), AZ = CROWN - R; // its circle
const T0 = Math.acos(EY / R);
/** The arch's outline (a convex D): its chord at z0, its curve lifted by `up`, n facets, from +y round to -y. */
const arch = (up = 0, z0 = EZ, k = 1, n = 12) => [[-EY * k, z0], [EY * k, z0], ...Array.from({ length: n + 1 }, (_, i) => { const t = T0 + ((Math.PI - 2 * T0) * i) / n; return [R * Math.cos(t) * k, AZ + R * Math.sin(t) + up]; }).slice(1, -1)]; // prettier-ignore
const WIN = [-130, -80, -30, 20, 70, 120];
const arc = (n, r, z0) => Array.from({ length: n + 1 }, (_, i) => { const t = Math.PI * (0.5 + (0.5 - i / n) * (2 * Math.asin(Math.min(1, (HW + 6) / r)) / Math.PI)); return [r * Math.cos(t), z0 + r * Math.sin(t)]; }); // prettier-ignore

export function barracks() {
  // the hut: plinth, walls, the arched roof and its gable ends
  const plinth = [block(X0 - 3, X1 + 3, -HW - 3, HW + 3, 0, PL, { bevel: 2.5 })];
  const walls = [block(X0, X1, -HW, HW, PL, WALL)];
  const roof = [ext("x", arch(), X0 - 4, X1 + 4)];
  const ribs = [];
  for (let x = X0 + 30; x < X1; x += 44) ribs.push(ext("x", arch(2.2, EZ - 3, 1.02), x - 2, x + 2));

  // (the generator is drawn with the steel)
  // the entrance porch at -x: walls, a hood in the side's colour, the door and its lamp
  const porch = [block(-188, X0, -30, -22, PL, 72), block(-188, X0, 22, 30, PL, 72)];
  const hood = [ext("y", [[-192, 72], [X0, 72], [X0, 84], [-192, 78]], -34, 34)];
  const door = [block(-181, -179, -18, 18, PL, 66)];
  const sideDoor = [block(-40, -8, HW, HW + 1.5, PL, 64)];
  const sideHood = [ext("x", [[HW, 66], [HW + 16, 66], [HW + 16, 69], [HW, 74]], -46, -2)];
  const lamps = [S.ball([-182, 0, 69], 3, [1, 0, 0], { n: 8 }), S.ball([-24, HW + 3, 76], 2.6, [0, 1, 0], { n: 8 })];

  // the windows: glass flush in the wall, and a steel shutter over each, propped out at the top
  const panes = [], shutters = [], lit = [];
  for (const x of WIN)
    for (const k of [-1, 1]) {
      if (k > 0 && x > -50 && x < 0) continue; // the side door's place
      const pane = block(x - 12, x + 12, k > 0 ? HW : -HW - 0.6, k > 0 ? HW + 0.6 : -HW, 36, 58);
      (W_LIT.has(`${x},${k}`) ? lit : panes).push(pane);
      shutters.push(ext("x", k > 0 ? [[HW + 1, 60], [HW + 3, 60], [HW + 15, 44], [HW + 13, 43]] : [[-HW - 1, 60], [-HW - 3, 60], [-HW - 15, 44], [-HW - 13, 43]], x - 14, x + 14));
    }

  // sandbags: the entrance berms (three courses each side of the porch) and the blast walls along the sides
  const bags = [
    ...sandbagWall("y", -96, -34, -184, { deep: 16, courses: 3, h: 11 }), ...sandbagWall("y", 34, 96, -184, { deep: 16, courses: 3, h: 11 }),
    ...sandbagWall("x", -150, -40, -120, { deep: 16, courses: 3, h: 10 }), ...sandbagWall("x", 10, 150, -120, { deep: 16, courses: 3, h: 10 }),
    ...sandbagWall("x", -150, -60, 120, { deep: 16, courses: 3, h: 10 }), ...sandbagWall("x", 20, 150, 120, { deep: 16, courses: 3, h: 10 }),
  ];

  // the roof's fittings: two vent cowls, a stove pipe with its hat; the flag pole and the flag
  const zAt = (y) => AZ + Math.sqrt(Math.max(0, R * R - y * y));
  const fittings = [
    ...[-90, 60].flatMap((x) => [S.tube([x, 30, zAt(30) - 4], [x, 30, zAt(30) + 10], 6, { n: 8 }), S.ball([x, 30, zAt(30) + 13], 8.5, [0, 0, 1], { n: 8 })]),
    S.tube([130, -40, zAt(-40) - 4], [130, -40, zAt(-40) + 26], 3, { n: 8 }), S.tube([130, -40, zAt(-40) + 26], [130, -40, zAt(-40) + 29], 6, { n: 8, r1: 1 }),
  ];
  const pole = [S.tube([-186, 52, 0], [-186, 52, 160], 1.8, { n: 6 }), S.ball([-186, 52, 158.4], 2.2, [0, 0, 1], { n: 6 }), block(-190, -182, 48, 56, 0, 6, { bevel: 1 })];
  const flag = [ext("z", [[-187, 54], [-185, 54], [-185.6, 92], [-186.6, 92]], 122, 154)];

  // the generator at the +x end: a skid, the set with its louvred hood, the exhaust and a cable into the wall
  const genset = [
    block(178, 192, -72, -28, 0, 4, { bevel: 1 }), block(180, 191, -68, -32, 4, 34, { bevel: 2.5 }),
    S.tube([186, -38, 34], [186, -38, 50], 2.2, { n: 6 }), S.tube([186, -38, 50], [186, -38, 52], 3.4, { n: 6 }),
    bar([180, -50, 20], [X1, -50, 30], 1.4, 1.4),
  ];

  return {
    name: "st_barracks",
    layout: "packed",
    parts: [
      { tex: "st_barracks_wall", tris: trisOf([...walls, ...porch]) },
      { tex: "st_barracks_roof", tris: trisOf(roof) },
      { tex: "st_barracks_steel", tris: trisOf([...ribs, ...shutters, ...fittings, ...pole, ...sideHood, ...genset]) },
      { tex: "st_barracks_trim", tris: trisOf([...hood, ...door, ...sideDoor]) },
      { tex: "st_barracks_base", tris: trisOf(plinth) },
      { tex: "st_barracks_sand", tris: trisOf(bags) },
      { tex: "st_barracks_glass", tris: trisOf(panes) },
      { tex: "st_barracks_flag", tris: trisOf(flag) },
      { tex: "st_barracks_lit", tris: trisOf(lit) },
      { tex: "st_barracks_lamp", tris: trisOf(lamps) },
    ],
    textures: {
      st_barracks_wall: tex("st_barracks_wall", (axis, a, b, f, sign) => {
        const s = 31, stage = stageOf(f), team = teamOf(f), m = mir(axis, sign);
        if (axis === "z") return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
        // the band along each side, the side's colour between pale rules, its stencil; a badge on the +x gable
        if (axis === "y" && b > 62 && b < 74) {
          if (b < 63.2 || b > 72.8) return wear(times(PALE, 0.9), a, b, s, stage);
          return wear(stencil(a, b, "BARRACKS", sign > 0 ? 100 : -150, 68, 7, m) ? times(PALE, 0.95) : teamPaint(a, b, s, f), a, b, s, stage);
        }
        return wear(cladding(a, b, s + (sign > 0 ? 0 : 17), b < 30 ? times(OLIVE, 0.85) : times(OLIVE, 1.12), { rib: 6, sheet: 36, girts: [30, 61], foot: PL, rust: 0.5 }), a, b, s, stage);
      }),
      st_barracks_roof: tex("st_barracks_roof", (axis, a, b, f, sign) => {
        const s = 37, stage = stageOf(f), team = teamOf(f);
        if (axis === "z" && sign < 0) return times(painted(a, b, s, DARKSTEEL), 0.6);
        if (axis === "z") {
          // from above: the crown stripe in the side's colour and the badge on it, weathered corrugated sheets either side
          if (Math.hypot(a - 40, b) < 30) return wear(emblem(a, b, team, 40, 0, 27) ? times(PALE, 0.92) : teamPaint(a, b, s, f), a, b, s, stage);
          if (Math.abs(b) < 18) return wear(teamPaint(a, b, s, f, 0.95), a, b, s, stage);
          return wear(mix(cladding(a, b, s, [0.42, 0.42, 0.38], { rib: 5, sheet: 44, rust: 0, shade: 0.14, foot: -1e9 }), RUSTBROWN, 0.45 * step(0.6, 0.8, fbm(a * 0.06, b * 0.3, s + 3, 3))), a, b, s, stage);
        }
        if (axis === "y") return wear(mix(cladding(b, a, s + 9, [0.42, 0.42, 0.38], { rib: 5, sheet: 1e6, rust: 0, foot: -1e9 }), RUSTBROWN, 0.5 * step(0.55, 0.8, fbm(a * 0.05, b * 0.2, s + 5, 3))), a, b, s, stage);
        // the gable ends: cladding, the badge on the +x one, the side's colour along the arch's edge
        const top = AZ + Math.sqrt(Math.max(0, R * R - a * a));
        if (top - b < 5) return wear(teamPaint(a, b, s, f), a, b, s, stage);
        if (sign > 0 && Math.hypot(a, b - 96) < 24) {
          const r = Math.hypot(a, b - 96);
          return wear(r > 21 ? DARKSTEEL : emblem(a, b, team, 0, 96, 18, mir(axis, sign)) ? teamPaint(a, b, s, f, 1.1) : times(PALE, 0.88), a, b, s, stage);
        }
        if (sign < 0 && b > 96 && stencil(a, b, "B-2", 0, 104, 9, mir(axis, sign))) return times(PALE, 0.9);
        return wear(cladding(a, b, s + 23, times(OLIVE, 1.12), { rib: 6, sheet: 36, rust: 0.4, foot: -1e9 }), a, b, s, stage);
      }),
      st_barracks_steel: tex("st_barracks_steel", (axis, a, b, f) => wear(painted(a, b, 39, [0.24, 0.26, 0.2], 0.35), a, b, 39, stageOf(f))),
      st_barracks_trim: tex("st_barracks_trim", (axis, a, b, f, sign) => {
        const s = 41, stage = stageOf(f), m = mir(axis, sign);
        if (b > 70) return wear(axis === "x" && b < 74 ? hazard(a, b, s, 8, 0.25) : teamPaint(a, b, s, f), a, b, s, stage); // the hoods
        // the doors: dark olive steel, a frame, a kick plate, a stencil on the entrance
        let c = painted(a, b, s, times(OLIVE, 0.7), 0.3);
        if (b < 20) c = times(c, 0.8);
        if (axis === "x" && stencil(a, b, "NO 1", 0, 50, 6, m)) c = times(PALE, 0.85);
        return wear(c, a, b, s, stage);
      }),
      st_barracks_base: tex("st_barracks_base", (axis, a, b, f) => wear(axis === "z" ? concrete(a, b, 43, 0.9) : mix(concrete(a, b, 43, 0.82), [0.25, 0.2, 0.15], 0.45 * grime(a, b, 43, 10)), a, b, 43, stageOf(f))),
      st_barracks_sand: tex("st_barracks_sand", (axis, a, b, f) => bagPaint(a, b, 51, stageOf(f))),
      st_barracks_glass: tex("st_barracks_glass", (axis, a, b, f) => wear(glass(a, b, 53, { pane: 12, transoms: [47], b0: 36, b1: 58 }), a, b, 53, Math.max(0, stageOf(f) - 1)), 0, undefined, { size: 128 }),
      st_barracks_flag: tex("st_barracks_flag", (axis, a, b, f, sign) => {
        const s = 61, team = teamOf(f);
        const c = teamPaint(a, b, s, f, 1.05);
        if (axis !== "x") return c;
        return wear(emblem(a, b, team, 73, 138, 12, mir(axis, sign)) ? times(PALE, 0.95) : Math.abs(b - 138) > 13 ? mix(c, PALE, 0.15) : c, a, b, s, stageOf(f));
      }, 0, undefined, { size: 128 }),
      st_barracks_lit: glow("st_barracks_lit", (axis, a, b) => glass(a, b, 57, { pane: 12, transoms: [47], lit: 0.8, b0: 36, b1: 58 }), 64),
      st_barracks_lamp: glow("st_barracks_lamp", () => [1, 0.9, 0.62], 16),
    },
  };
}
const W_LIT = new Set(["-130,-1", "20,-1", "70,1", "-130,1"]);
