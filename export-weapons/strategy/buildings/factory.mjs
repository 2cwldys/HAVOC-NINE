// st_factory.mdl (HAVOC 9 Strategy): the Vehicle Factory, a motor works. A steel-framed hall on a chamfered concrete plinth under a
// sawtooth roof of three north-light teeth (their glazed faces look -y), its front (+x) a 200-wide opening closed by a steel roll-up
// shutter, raised to 116 so the hall's lit inside shows (the tank, 102 to its cupola, rolls out under it). A steel portal frames the
// opening, hazard-striped jamb guards and bollards, an amber warning lamp on each jamb, the shutter's hood in the side's colour with
// its stencil. A two-storey control room with a lit window band stands on the -y front corner, a plant room with two exhaust stacks
// on the +y back corner, H-section columns on sloped concrete feet down the side walls. Over the apron (a concrete pad out to 330,
// under the vehicles' roll-out point) a crane runway cantilevers from the front gable, held by tie rods from two posts on the roof,
// with a bridge, a hoist and its hook. Team colour: the shutter hood, a bold band round the hall, the badge on the back wall, the
// front gables and the roof (read from above).
// Origin: the floor, at the middle of the hall. The hall 300 long (x -150..150), 224 wide (y -112..112), 176 to the eaves, 220 to the
// teeth; the control room and plant room take it to y -144..144; the stacks to 252; the apron and runway to x 330.
// Collision (st_build g_khx/g_khy/g_khz 13): 160 x 144 x 176, the hall with its lean-tos to the eaves; the apron is flat (2.5) and
// the runway is overhead (bottom 186), so neither needs to block. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, glow, wear, concrete, hazard, mix, times, stageOf, teamOf, RUSTBROWN, OLIVE, fbm, step, W } from "./lib.mjs";
import { ext, inside, emblem, stencil, cladding, painted, glass, teamPaint, runs, grime, mir, PALE, DARKSTEEL, GREYGREEN } from "./lib.mjs";

const X0 = -150, X1 = 150, HW = 112, EAVE = 176, PL = 14, RISE = 44;
const DW = 100, DH = 144, SHUT = 116; // the opening's half width and height; the shutter's foot, rolled up to here
const TW = (2 * HW) / 3; // a roof tooth's span
const TEETH = [0, 1, 2].map((i) => -HW + i * TW); // each tooth's glazed (high) side
const roofAt = (y) => { const i = Math.min(2, Math.max(0, Math.floor((y + HW) / TW))); return EAVE + RISE * (TEETH[i] + TW - y) / TW; }; // prettier-ignore
const AN = { x0: 30, x1: 158, y0: -144, y1: -HW, h: 104 }; // the control room
const PR = { x0: X0, x1: -40, y0: HW, y1: 144, h: 84 }; // the plant room
const STACKS = [[-124, 128], [-84, 128]];
const RY = 56, RZ = 186, RX1 = 266; // the crane runway: its beams at y +-RY, their foot at RZ, out to RX1
const APRON = 330;

export function factory() {
  // ---- the hall: walls, the plinth, the sawtooth roof
  const walls = [
    block(X0, X1, -HW, -HW + 4, PL, EAVE), block(X0, X1, HW - 4, HW, PL, EAVE), // the side walls
    block(X0, X0 + 4, -HW, HW, PL, EAVE), // the back wall
    block(X1 - 4, X1, -HW, -DW, PL, EAVE), block(X1 - 4, X1, DW, HW, PL, EAVE), block(X1 - 4, X1, -DW, DW, DH, EAVE), // the front
  ];
  const plinth = [
    block(X0 - 3, X1 + 3, -HW - 3, -HW + 6, 0, PL, { bevel: 3 }), block(X0 - 3, X1 + 3, HW - 6, HW + 3, 0, PL, { bevel: 3 }),
    block(X0 - 3, X0 + 6, -HW, HW, 0, PL, { bevel: 3 }),
    block(X1 - 6, X1 + 3, -HW, -DW, 0, PL, { bevel: 3 }), block(X1 - 6, X1 + 3, DW, HW, 0, PL, { bevel: 3 }),
    block(X1 - 6, X1 + 8, -DW, DW, 0, 1.5), // the sill
  ];
  const teeth = TEETH.map((ya) => ext("x", [[ya - 1, EAVE], [ya + TW + 3, EAVE], [ya + TW + 3, EAVE + 2], [ya - 1, EAVE + RISE]], X0 - 4, X1 + 4));
  const ridges = TEETH.map((ya) => bar([X0 - 5, ya - 1, EAVE + RISE], [X1 + 5, ya - 1, EAVE + RISE], 4, 4));
  const gutters = [...TEETH.slice(1), HW].map((y) => bar([X0 - 6, y + 1, EAVE + 1], [X1 + 6, y + 1, EAVE + 1], 5, 5));
  // the turbine vents on the slopes: a throat and a cowl
  const vents = [];
  for (const x of [-96, -8, 80]) for (const ya of TEETH) {
    const y = ya + TW * 0.62, z = roofAt(y);
    vents.push(S.tube([x, y, z - 4], [x, y, z + 10], 5, { n: 8 }), S.ball([x, y, z + 14], 8, [0, 0, 1], { n: 8 }));
  }

  // ---- the steel: columns on sloped feet, the portal round the opening, downpipes, the stacks, the runway and its posts
  const steel = [], feet = [];
  for (const [side, from, to] of [[-1, X0 + 24, AN.x0 - 10], [1, PR.x1 + 18, X1 - 20]])
    for (let x = from; x <= to; x += 46) {
      const y = side * (HW + 4);
      steel.push(bar([x, y, PL], [x, y, EAVE + 2], 7, 8), bar([x, y + side * 3.2, PL], [x, y + side * 3.2, EAVE + 2], 9, 1.6));
      feet.push(ext("x", side > 0 ? [[HW, 0], [HW + 16, 0], [HW + 8, 40], [HW, 40]] : [[-HW, 0], [-HW - 16, 0], [-HW - 8, 40], [-HW, 40]], x - 6, x + 6));
    }
  const portal = [
    block(X1 - 2, X1 + 8, -DW - 12, -DW, 0, EAVE + 6, { cut: 1.5 }), block(X1 - 2, X1 + 8, DW, DW + 12, 0, EAVE + 6, { cut: 1.5 }),
    block(X1, X1 + 7, -DW - 12, DW + 12, DH, DH + 2), // the lintel's foot, under the hood
  ];
  const rails = [-1, 1].map((k) => block(X1 - 9, X1 - 4, k > 0 ? DW - 4 : -DW, k > 0 ? DW : -DW + 4, 0, DH));
  const pipes = [...TEETH.slice(1), HW].map((y) => S.tube([X0 - 4, y - 2, EAVE + 1], [X0 - 4, y - 2, 4], 2.6, { n: 6 }));
  const stacks = STACKS.flatMap(([x, y]) => [
    S.tube([x, y, PR.h - 2], [x, y, 252], 6.5, { n: 10 }), S.tube([x, y, 236], [x, y, 240], 8, { n: 10 }), S.tube([x, y, 248], [x, y, 252], 8, { n: 10 }),
    bar([x, y - 7, 200], [x, HW + 1, 200], 2, 2), // a stay to the wall
  ]);
  const runway = [
    ...[-RY, RY].map((y) => bar([X1 - 6, y, RZ], [RX1, y, RZ], 10, 5)), // the beams (10 deep)
    ...[-RY, RY].map((y) => bar([X1 - 6, y, RZ + 10], [RX1, y, RZ + 10], 1.5, 9)), // their top flanges
    ...[-RY, RY].map((y) => bar([X1 - 2, y, roofAt(y) - 2], [X1 - 2, y, 244], 6, 6)), // the posts on the roof
    ...[-RY, RY].map((y) => bar([X1 - 2, y, 240], [RX1 - 4, y, RZ + 10], 1.4, 1.4)), // the tie rods
    bar([RX1 - 2, -RY - 6, RZ + 5], [RX1 - 2, RY + 6, RZ + 5], 8, 8), // the end stop
  ];
  // the bridge across the runway, its hoist, the cable and the hook block
  const BX = 236;
  const bridge = [block(BX - 8, BX + 8, -RY - 10, RY + 10, RZ + 12, RZ + 22, { bevel: 2 }), ...[-1, 1].map((k) => block(BX - 10, BX + 10, k * RY - 6, k * RY + 6, RZ + 10, RZ + 16))];
  const hoist = [block(BX - 9, BX + 9, -10, 10, RZ - 4, RZ + 12, { bevel: 2 })];
  const cable = [bar([BX - 3, 0, RZ - 4], [BX - 3, 0, 152], 1.2, 1.2), bar([BX + 3, 0, RZ - 4], [BX + 3, 0, 152], 1.2, 1.2)];
  const hook = [block(BX - 7, BX + 7, -5, 5, 140, 154, { bevel: 2 }), S.tube([BX, 0, 140], [BX, 0, 132], 2.4, { n: 6 })];
  // the jamb guards and the bollards (hazard-striped), and the lamp housings
  const guards = [-1, 1].map((k) => block(X1 + 8, X1 + 12, k > 0 ? DW : -DW - 12, k > 0 ? DW + 12 : -DW, 0, 44));
  const bollards = [-1, 1].map((k) => S.tube([X1 + 22, k * (DW + 4), 0], [X1 + 22, k * (DW + 4), 34], 4.5, { n: 8, bevel: 1.2 }));
  const housings = [-1, 1].map((k) => block(X1 + 8, X1 + 14, k * (DW + 6) - 4, k * (DW + 6) + 4, DH - 10, DH - 2));

  // ---- the shutter: four slats of seven, its bottom rail, the hood it rolls into
  const slats = [];
  for (let z = SHUT + 4; z < DH; z += 7) slats.push(block(X1 - 8, X1 - 5, -DW, DW, z, Math.min(z + 7, DH + 2), { bevel: 1 }));
  const bottomRail = [block(X1 - 9, X1 - 4, -DW, DW, SHUT, SHUT + 4, { bevel: 1 })];
  const hood = [ext("y", [[X1 - 2, DH + 2], [X1 + 13, DH + 2], [X1 + 17, DH + 8], [X1 + 17, DH + 22], [X1 + 11, DH + 28], [X1 - 2, DH + 28]], -DW - 12, DW + 12)];

  // ---- inside: the hall as seen through the opening (a room turned inside out, open at the front), its lights and crane beams
  const room = inside([block(X0 + 4, X1 - 4, -HW + 4, HW - 4, 1, EAVE - 2)], [0, 1]);
  const lights = [];
  for (const x of [-100, -30, 40, 110]) for (const y of [-50, 50]) lights.push(block(x - 14, x + 14, y - 2.5, y + 2.5, EAVE - 8, EAVE - 3));
  const inBeams = [-60, 60].map((x) => bar([x, -HW + 4, EAVE - 18], [x, HW - 4, EAVE - 18], 10, 5));

  // ---- the control room (two storeys, -y front corner) and the plant room (+y back corner)
  const annex = [
    block(AN.x0, AN.x1, AN.y0, AN.y1, 0, AN.h),
    block(AN.x0 - 2, AN.x1 + 2, AN.y0 - 2, AN.y1, AN.h, AN.h + 5, { bevel: 1.5 }), // the parapet's cap
    block(AN.x0 - 1.5, AN.x1 + 1.5, AN.y0 - 1.5, AN.y1, 50, 54), // the floor band
    block(AN.x0 + 40, AN.x0 + 66, AN.y0 + 6, AN.y0 + 26, AN.h + 5, AN.h + 20, { bevel: 2 }), // a cooling unit on its roof
    block(PR.x0, PR.x1, PR.y0, PR.y1, 0, PR.h),
    block(PR.x0 - 2, PR.x1 + 2, PR.y0, PR.y1 + 2, PR.h, PR.h + 4, { bevel: 1.5 }),
    ext("x", [[HW, PR.h], [HW + 20, PR.h], [HW + 20, PR.h + 14], [HW, PR.h + 30]], -116, -60), // the duct into the hall
  ];
  const annexRail = [
    ...[AN.x0, (AN.x0 + AN.x1) / 2, AN.x1].map((x) => bar([x, AN.y0 - 1, AN.h + 5], [x, AN.y0 - 1, AN.h + 22], 1.6, 1.6)),
    bar([AN.x0, AN.y0 - 1, AN.h + 22], [AN.x1, AN.y0 - 1, AN.h + 22], 1.8, 1.8), bar([AN.x1 + 1, AN.y0, AN.h + 22], [AN.x1 + 1, AN.y1, AN.h + 22], 1.8, 1.8),
  ];
  const windows = [
    block(AN.x0 + 6, AN.x1 - 6, AN.y0 - 0.8, AN.y0, 62, 94), // the upper storey's band, -y side
    block(AN.x1, AN.x1 + 0.8, AN.y0 + 5, AN.y1 - 3, 62, 94), // and round its front
    ...[AN.x0 + 50, AN.x0 + 86].map((x) => block(x, x + 22, AN.y0 - 0.8, AN.y0, 22, 40)), // the lower storey's windows
  ];
  const beacon = [S.tube([AN.x1 - 8, AN.y1 - 6, AN.h + 5], [AN.x1 - 8, AN.y1 - 6, AN.h + 9], 4, { n: 8 })];
  const lamps = [
    ...[-1, 1].map((k) => S.ball([X1 + 15, k * (DW + 6), DH - 6], 4.2, [1, 0, 0], { n: 8 })), // the warning lamps on the jambs
    S.ball([AN.x1 - 8, AN.y1 - 6, AN.h + 13], 5, [0, 0, 1], { n: 8 }), // the control room's beacon
  ];
  const flood = [block(X1 + 4, X1 + 12, -12, 12, EAVE + 10, EAVE + 18, { bevel: 1.5 })];
  const floodLens = [block(X1 + 12, X1 + 12.8, -10, 10, EAVE + 11, EAVE + 17)];

  // ---- the apron: a concrete pad out to the roll-out point, chamfered
  const apron = [block(X1 + 3, APRON, -DW - 28, DW + 28, 0, 2.5, { bevel: 1.5 })];

  return {
    name: "st_factory",
    layout: "packed",
    parts: [
      { tex: "st_factory_wall", tris: trisOf(walls) },
      { tex: "st_factory_roof", tris: trisOf([...teeth]) },
      { tex: "st_factory_steel", tris: trisOf([...steel, ...portal, ...rails, ...ridges, ...gutters, ...pipes, ...stacks, ...runway, ...hoist, ...cable, ...housings, ...flood, ...annexRail, ...beacon, ...vents]) },
      { tex: "st_factory_hazard", tris: trisOf([...guards, ...bollards, ...bridge, ...hook]) },
      { tex: "st_factory_door", tris: trisOf([...slats, ...bottomRail, ...hood]) },
      { tex: "st_factory_concrete", tris: trisOf([...plinth, ...feet, ...apron]) },
      { tex: "st_factory_annex", tris: trisOf(annex) },
      { tex: "st_factory_inside", tris: [...room, ...trisOf(inBeams)] },
      { tex: "st_factory_window", tris: trisOf(windows) },
      { tex: "st_factory_lamp", tris: trisOf(lamps) },
      { tex: "st_factory_light", tris: trisOf([...lights, ...floodLens]) },
    ],
    textures: {
      st_factory_wall: tex("st_factory_wall", (axis, a, b, f, sign) => {
        const s = 131, stage = stageOf(f), team = teamOf(f), m = mir(axis, sign);
        if (axis === "z") return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
        // the band round the hall: the side's colour between pale rules, the stencils on it
        if (b > 128 && b < 152) {
          if (b < 130.5 || b > 149.5) return wear(times(PALE, 0.9), a, b, s, stage);
          let c = teamPaint(a, b, s, f, 1.05);
          // the side walls: the works' code in the bay between two columns; the back wall: its name
          const word = axis === "y" ? stencil(a, b, "VF-1", sign > 0 ? 47 : -103, 140, 11, m) : axis === "x" && sign < 0 ? stencil(a, b, "MOTOR POOL", 0, 140, 12, m) : 0;
          if (word) c = times(PALE, 0.95);
          return wear(c, a, b, s, stage);
        }
        // the badge on the back wall, big, on the pale field of a plate
        if (axis === "x" && sign < 0 && Math.hypot(a, b - 86) < 40) {
          const r = Math.hypot(a, b - 86);
          if (r > 37) return wear(DARKSTEEL, a, b, s, stage);
          return wear(emblem(a, b, team, 0, 86, 32, m) ? teamPaint(a, b, s, f, 1.1) : times(PALE, 0.88), a, b, s, stage);
        }
        // below the first girt: dark olive sheets; above it the grey-green cladding, ribbed, with its seams and rust runs
        const base = b < 64 ? times(OLIVE, 0.9) : GREYGREEN;
        return wear(cladding(a, b, s + (axis === "x" ? 50 : sign > 0 ? 0 : 20), base, { girts: [64, 128, 152, EAVE - 1], foot: PL, rust: 0.55 }), a, b, s, stage);
      }),
      st_factory_roof: tex("st_factory_roof", (axis, a, b, f, sign) => {
        const s = 137, stage = stageOf(f), team = teamOf(f);
        if (axis === "z" && sign < 0) return times(painted(a, b, s, DARKSTEEL), 0.6);
        if (axis === "z") {
          // the slopes, seen from above: weathered sheeting, ribs down the slope, the side's colour along each ridge and the badge
          const i = Math.min(2, Math.max(0, Math.floor((b + HW) / TW))), from = b - TEETH[i];
          if (i === 1 && Math.hypot(a, b - (TEETH[1] + TW * 0.55)) < 26) {
            return wear(emblem(a, b, team, 0, TEETH[1] + TW * 0.55, 24) ? times(PALE, 0.9) : teamPaint(a, b, s, f), a, b, s, stage);
          }
          if (from < 12) return wear(teamPaint(a, b, s, f, 0.95), a, b, s, stage);
          let c = cladding(a, b, s, [0.38, 0.38, 0.36], { rib: 10, sheet: 60, rust: 0, shade: 0.1, foot: -1e9 });
          c = mix(c, RUSTBROWN, 0.5 * step(0.6, 0.8, fbm(a * 0.08, b * 0.3, s + 4, 3)));
          return wear(c, a, b, s, stage);
        }
        if (axis === "y" && sign < 0) {
          // the north lights: a steel frame, glazing bars every 12, a transom; dim warm light from the hall behind
          if (b < EAVE + 5 || b > EAVE + RISE - 4) return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
          const g = glass(a, b, s, { pane: 12, transoms: [EAVE + 22], lit: 0, b0: EAVE, b1: EAVE + RISE });
          return stage >= 1 && W.rand(Math.floor(a / 12), Math.floor((b - EAVE) / 17), s + stage) < 0.2 * stage ? [0.03, 0.03, 0.03] : wear(g, a, b, s, Math.max(0, stage - 1));
        }
        if (axis === "y") return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
        // the gables: cladding, the side's colour along the slope, the badge on the middle one at the front
        const i = Math.min(2, Math.max(0, Math.floor((a + HW) / TW))), edge = roofAt(a) - b;
        if (edge < 6) return wear(teamPaint(a, b, s, f), a, b, s, stage);
        const mid = TEETH[1] + TW * 0.36;
        if (sign > 0 && i === 1 && Math.hypot(a - mid, b - (EAVE + 15)) < 12) return wear(emblem(a, b, team, mid, EAVE + 15, 11, 1) ? times(PALE, 0.95) : teamPaint(a, b, s, f, 0.8), a, b, s, stage);
        return wear(cladding(a, b, s + 30, GREYGREEN, { rib: 8, sheet: 40, rust: 0.3 }), a, b, s, stage);
      }),
      st_factory_steel: tex("st_factory_steel", (axis, a, b, f) => wear(painted(a, b, 139, [0.2, 0.22, 0.18], 0.35), a, b, 139, stageOf(f))),
      st_factory_hazard: tex("st_factory_hazard", (axis, a, b, f) => wear(hazard(a, b, 153, 12, 0.3), a, b, 153, stageOf(f))),
      st_factory_door: tex("st_factory_door", (axis, a, b, f, sign) => {
        const s = 141, stage = stageOf(f), m = mir(axis, sign);
        if (b > DH + 2) {
          // the hood: the side's colour, its stencilled code and a hazard edge at its foot
          if (axis === "x" && b < DH + 6) return wear(hazard(a, b, s, 10, 0.25), a, b, s, stage);
          let c = teamPaint(a, b, s, f, 0.95);
          if (axis === "x" && sign > 0 && stencil(a, b, "BAY 1", 0, DH + 15, 10, m)) c = times(PALE, 0.95);
          return wear(c, a, b, s, stage);
        }
        if (b < SHUT + 4) return wear(axis === "x" ? hazard(a, b, s, 8, 0.25) : painted(a, b, s, DARKSTEEL), a, b, s, stage);
        // the slats: dark steel, each lit along its top and in shade under its lip, a dark joint, scuffs along the guides
        const t = (((b - SHUT - 4) / 7) % 1 + 1) % 1;
        let c = times(painted(a, b, s, [0.26, 0.27, 0.27], 0.2), t > 0.85 ? 1.25 : t < 0.12 ? 0.55 : 1 - 0.15 * t);
        if (Math.abs(Math.abs(a) - DW) < 6) c = mix(c, [0.45, 0.44, 0.4], 0.35);
        return wear(mix(c, RUSTBROWN, runs(a, b, s, [DH], 18, 0.5)), a, b, s, stage);
      }),
      st_factory_concrete: tex("st_factory_concrete", (axis, a, b, f, sign) => {
        const s = 151, stage = stageOf(f), team = teamOf(f);
        if (axis === "z" && sign > 0 && a > X1 + 3) {
          // the apron: slabs with sawn joints, the side's lead-in lines, a hazard band at the threshold, oil and track marks
          let c = concrete(a, b, s, 0.95);
          if ((((a - X1) / 60) % 1 + 1) % 1 * 60 < 0.8 || Math.abs(((b / 64) % 1 + 1) % 1 * 64 - 32) > 31.4) c = times(c, 0.6);
          if (a < X1 + 16) return wear(hazard(a, b, s, 12, 0.35), a, b, s, stage);
          if (Math.abs(Math.abs(b) - 86) < 3 && a < APRON - 10) c = mix(c, team ? teamPaint(a, b, s, f) : [0.75, 0.66, 0.3], 0.85);
          const tracks = Math.abs(Math.abs(b) - 62) < 14 ? step(0.45, 0.75, fbm(a * 0.6, b * 0.1, s + 8, 2)) * 0.35 : 0;
          c = times(c, 1 - tracks * 0.5);
          c = mix(c, [0.1, 0.09, 0.07], 0.45 * step(0.72, 0.84, fbm(a * 0.07, b * 0.07, s + 9, 3)));
          return wear(c, a, b, s, stage);
        }
        const c = concrete(a, b, s, axis === "z" ? 0.95 : 0.82);
        return wear(axis === "z" ? c : mix(c, [0.25, 0.2, 0.15], 0.45 * grime(a, b, s, 16)), a, b, s, stage);
      }),
      st_factory_annex: tex("st_factory_annex", (axis, a, b, f, sign) => {
        const s = 147, stage = stageOf(f), m = mir(axis, sign);
        if (axis === "z") return wear(felt(a, b, s), a, b, s, stage);
        const plant = axis === "y" ? sign > 0 : a > 0;
        if (b > 48 && b < 58 && !plant) return wear(teamPaint(a, b, s, f), a, b, s, stage); // the floor band, the side's
        if (plant) {
          // the plant room: louvres on its long face, cladding elsewhere, a hazard-striped door
          if (axis === "y" && a > -120 && a < -66 && b > 18 && b < 62) {
            const t = ((b / 5) % 1 + 1) % 1;
            return wear(times([0.24, 0.25, 0.23], t < 0.3 ? 0.35 : 1.1 - 0.4 * t), a, b, s, stage);
          }
          if (axis === "x" && sign > 0 && Math.abs(a - 128) < 10 && b < 60) return wear(Math.abs(a - 128) > 8.5 || b > 58 ? DARKSTEEL : hazard(a, b, s, 9, 0.3), a, b, s, stage);
          return wear(cladding(a, b, s, times(OLIVE, 0.95), { girts: [40, 82], rust: 0.6 }), a, b, s, stage);
        }
        // the control room: rendered blockwork below, cladding above, its door and its stencil
        if (axis === "y" && a > AN.x0 + 14 && a < AN.x0 + 34 && b < 42) return wear(b > 40 || Math.abs(a - AN.x0 - 24) > 8.5 ? DARKSTEEL : painted(a, b, s, [0.3, 0.33, 0.26]), a, b, s, stage);
        if (axis === "y" && b > 94 && stencil(a, b, "CONTROL", AN.x0 + 64, 99, 6, m)) return times(PALE, 0.9);
        if (b < 50) {
          const blk = (((b / 8) % 1 + 1) % 1 < 0.08) || ((((a + (Math.floor(b / 8) % 2) * 8) / 16) % 1 + 1) % 1 < 0.05);
          return wear(times(concrete(a, b, s, 0.9), blk ? 0.78 : 1), a, b, s, stage);
        }
        return wear(cladding(a, b, s, GREYGREEN, { girts: [58, AN.h - 1], rust: 0.4 }), a, b, s, stage);
      }),
      st_factory_inside: tex("st_factory_inside", (axis, a, b, f, sign) => {
        const s = 157;
        if (axis === "z" && sign > 0) {
          // the floor: dark concrete, painted lanes, oil
          let c = concrete(a, b, s, 0.7);
          if (Math.abs(Math.abs(b) - 70) < 2) c = mix(c, [0.7, 0.58, 0.18], 0.8);
          return mix(c, [0.05, 0.05, 0.04], 0.5 * step(0.6, 0.8, fbm(a * 0.06, b * 0.06, s, 3)));
        }
        if (axis === "z") return times(painted(a, b, s, [0.16, 0.16, 0.15]), 0.7); // the roof's underside
        return times(cladding(a, b, s, [0.46, 0.47, 0.43], { girts: [64, 128], rust: 0.2 }), 0.85 + 0.35 * Math.max(0, (b - 60) / 120));
      }),
      st_factory_window: glow("st_factory_window", (axis, a, b) => glass(a, b, 159, { pane: axis === "x" ? 9 : 14, transoms: [78], lit: 0.85, b0: 22, b1: 94 })),
      st_factory_lamp: glow("st_factory_lamp", (axis, a, b) => mix([1.0, 0.55, 0.08], [1, 0.9, 0.55], 0.25 + 0.2 * Math.sin(a + b)), 16),
      st_factory_light: glow("st_factory_light", () => [1, 0.96, 0.82], 16),
    },
  };
}

// a flat roof's membrane: dark grey felt, patched
function felt(a, b, s) {
  const c = times([0.24, 0.24, 0.23], 0.9 + 0.2 * fbm(a * 0.1, b * 0.1, s, 3));
  return mix(c, [0.32, 0.3, 0.27], 0.5 * step(0.62, 0.7, fbm(a * 0.03, b * 0.03, s + 2, 2)));
}
