// st_armory.mdl (HAVOC 9 Strategy): the Armory, an up-armoured container open at its -x end. A ribbed steel container on skid rails,
// sloped armour plates leaned against its long sides and bolted at the top, a low-pitched roof with chamfered eaves and a vent box.
// The doorway (40 wide, 64 high) in a hazard-striped frame, its roll shutter up, a sign board over it in the side's colour; inside,
// lit by a lamp, a rifle rack and stacked ammo crates; outside by the door more crates and a jerrycan. Team colour: the sign board,
// the roof's stripe and badge (they read from above), the band along each side. 128 long (x -64..64), 92 wide (y -46..46), 90 tall.
// Origin: the floor at the centre. Collision (st_build 4): 64 x 46 x 90. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, glow, wear, hazard, mix, times, stageOf, teamOf, RUSTBROWN, OLIVE, fbm, step } from "./lib.mjs";
import { ext, inside, emblem, stencil, cladding, painted, teamPaint, mir, PALE, DARKSTEEL, YELLOW } from "./lib.mjs";

const X0 = -60, X1 = 60, HW = 38, FL = 4, TOP = 80, DW = 20, DH = 68;

export function armory() {
  const skids = [-28, 28].map((y) => block(-62, 62, y - 5, y + 5, 0, FL, { bevel: 1 }));
  const box = [
    block(X0, X1, -HW, HW, FL, FL + 2), block(X1 - 3, X1, -HW, HW, FL, TOP), // the floor, the back (+x)
    block(X0, X1, -HW, -HW + 3, FL, TOP), block(X0, X1, HW - 3, HW, FL, TOP), // the sides
    block(X0, X0 + 3, -HW, -DW, FL, TOP), block(X0, X0 + 3, DW, HW, FL, TOP), block(X0, X0 + 3, -DW, DW, DH, TOP), // the front round the door
  ];
  // corner posts (the container's castings), the roof, its vent box
  const castings = [X0, X1 - 4].flatMap((x) => [-HW, HW - 4].map((y) => block(x - 1, x + 5, y - 1, y + 5, FL, TOP + 1)));
  const roof = [ext("x", [[-HW - 4, TOP], [HW + 4, TOP], [HW + 4, TOP + 2], [HW - 6, TOP + 6], [-HW + 6, TOP + 6], [-HW - 4, TOP + 2]], X0 - 4, X1 + 4)];
  const vent = [block(18, 40, -10, 10, TOP + 6, TOP + 10, { bevel: 1.5 })];
  // the armour: a sloped plate on each side, three panels along, its top bolted to the wall
  const armour = [];
  for (const [x0, x1] of [[-58, -20], [-18, 20], [22, 58]])
    for (const k of [-1, 1]) armour.push(ext("x", k > 0 ? [[HW, FL], [HW + 8, FL], [HW + 2.6, 64], [HW, 64]] : [[-HW, FL], [-HW - 8, FL], [-HW - 2.6, 64], [-HW, 64]], x0, x1));
  // the door's frame, the shutter rolled up, the sign board
  const frame = [block(X0 - 3, X0, -DW - 4, -DW, FL, DH + 4), block(X0 - 3, X0, DW, DW + 4, FL, DH + 4), block(X0 - 3, X0, -DW - 4, DW + 4, DH, DH + 4)];
  const shutter = [ext("y", [[X0 - 2, DH - 2], [X0 + 8, DH - 2], [X0 + 10, DH + 2], [X0 + 8, DH + 6], [X0 - 2, DH + 6]], -DW, DW)];
  const sign = [block(X0 - 4, X0 - 1, -26, 26, DH + 5, TOP - 1, { bevel: 0.8 })];

  // inside: the room seen through the door, the rack, its rifles, crates; the lamp over the door inside
  const room = inside([block(X0 + 3, X1 - 3, -HW + 3, HW - 3, FL + 2, TOP)], [0, -1]);
  const rack = [
    bar([-40, -32, FL + 2], [-40, -32, 70], 2.2, 2.2), bar([-4, -32, FL + 2], [-4, -32, 70], 2.2, 2.2),
    block(-40, -4, -35, -29, 30, 32), block(-40, -4, -35, -29, 56, 58),
  ];
  const rifles = [];
  for (const z of [32, 58]) for (let x = -37; x < -6; x += 5) rifles.push(bar([x, -31, z], [x + 1.5, -33, z + 22], 1.4, 2.6));
  const crates = [
    block(-30, -6, 8, 30, FL + 2, 22, { bevel: 1 }), block(-28, -8, 10, 28, 22, 36, { bevel: 1 }), block(10, 34, -30, -6, FL + 2, 22, { bevel: 1 }),
    block(-62 - 0, -50, -44, -26, 0, 14, { bevel: 1 }), block(-64, -52, -44, -30, 14, 26, { bevel: 1 }), // by the door, outside
  ];
  const can = [block(-62, -54, 30, 36, 0, 14, { bevel: 1.2 })];
  const lamp = [block(X0 + 6, X0 + 10, -4, 4, TOP - 6, TOP - 2)];

  return {
    name: "st_armory",
    layout: "packed",
    parts: [
      { tex: "st_armory_wall", tris: trisOf(box) },
      { tex: "st_armory_roof", tris: trisOf(roof) },
      { tex: "st_armory_steel", tris: trisOf([...skids, ...castings, ...vent, ...rack, ...shutter]) },
      { tex: "st_armory_plate", tris: trisOf(armour) },
      { tex: "st_armory_frame", tris: trisOf([...frame, ...sign]) },
      { tex: "st_armory_inside", tris: room },
      { tex: "st_armory_crate", tris: trisOf([...crates, ...can]) },
      { tex: "st_armory_rifle", tris: trisOf(rifles) },
      { tex: "st_armory_lamp", tris: trisOf(lamp) },
    ],
    textures: {
      st_armory_wall: tex("st_armory_wall", (axis, a, b, f, sign) => {
        const s = 101, stage = stageOf(f), m = mir(axis, sign);
        if (axis === "z") return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
        // the band along each side above the plates, in the side's colour, a stencil; the back: the badge
        if (axis === "y" && b > 66 && b < 76) return wear(stencil(a, b, "ARMORY", 0, 71, 6, m) ? times(PALE, 0.95) : teamPaint(a, b, s, f), a, b, s, stage);
        if (axis === "x" && sign > 0 && Math.hypot(a, b - 46) < 20) {
          const r = Math.hypot(a, b - 46);
          return wear(r > 17.5 ? DARKSTEEL : emblem(a, b, teamOf(f), 0, 46, 15, m) ? teamPaint(a, b, s, f, 1.1) : times(PALE, 0.88), a, b, s, stage);
        }
        return wear(cladding(a, b, s + (sign > 0 ? 0 : 13), times(OLIVE, 1.08), { rib: 5, sheet: 1e6, girts: [TOP - 1], foot: FL, rust: 0.7 }), a, b, s, stage);
      }),
      st_armory_roof: tex("st_armory_roof", (axis, a, b, f, sign) => {
        const s = 103, stage = stageOf(f);
        if (axis === "z" && sign < 0) return times(painted(a, b, s, DARKSTEEL), 0.6);
        if (axis === "z") {
          if (Math.hypot(a + 14, b) < 17) return wear(emblem(a, b, teamOf(f), -14, 0, 15) ? times(PALE, 0.92) : teamPaint(a, b, s, f), a, b, s, stage);
          if (Math.abs(b) < 12) return wear(teamPaint(a, b, s, f, 0.95), a, b, s, stage);
          return wear(mix(painted(a, b, s, [0.36, 0.37, 0.34], 0.3), RUSTBROWN, 0.4 * step(0.6, 0.8, fbm(a * 0.1, b * 0.1, s + 2, 3))), a, b, s, stage);
        }
        return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
      }),
      st_armory_steel: tex("st_armory_steel", (axis, a, b, f) => wear(painted(a, b, 105, [0.22, 0.23, 0.21], 0.4), a, b, 105, stageOf(f))),
      st_armory_plate: tex("st_armory_plate", (axis, a, b, f, sign) => {
        const s = 107, stage = stageOf(f);
        // armour plate: dark olive, a row of bolt heads along its top, weld seams, scorch and bullet strikes
        let c = painted(a, b, s, times(OLIVE, 0.78), 0.45);
        if (b > 56 && b < 62 && ((((a / 8) % 1) + 1) % 1) < 0.3) c = times(c, 1.45);
        if (b < 8) c = hazard(a, b, s, 8, 0.35);
        const strike = W_strike(a, b, s);
        return wear(mix(c, [0.62, 0.6, 0.55], strike), a, b, s, stage);
      }),
      st_armory_frame: tex("st_armory_frame", (axis, a, b, f, sign) => {
        const s = 109, stage = stageOf(f);
        if (b > DH + 4.5) return wear(axis === "x" && sign < 0 && stencil(a, b, "ARMORY", 0, (DH + 4 + TOP) / 2, 5.5, mir(axis, sign)) ? times(PALE, 0.95) : teamPaint(a, b, s, f), a, b, s, stage);
        return wear(hazard(a, b, s, 8, 0.25), a, b, s, stage);
      }),
      st_armory_inside: tex("st_armory_inside", (axis, a, b, f, sign) => {
        const s = 111;
        if (axis === "z" && sign > 0) return mix(painted(a, b, s, [0.3, 0.3, 0.28]), YELLOW, Math.abs(Math.abs(b) - 24) < 1.2 ? 0.7 : 0);
        return times(cladding(a, b, s, [0.42, 0.43, 0.39], { rib: 5, sheet: 1e6, rust: 0.2 }), axis === "z" ? 0.55 : 0.8 + 0.3 * Math.max(0, (b - 30) / 50));
      }),
      st_armory_crate: tex("st_armory_crate", (axis, a, b, f, sign) => {
        const s = 113, stage = stageOf(f);
        // olive ammo crates, their lids' handles, a yellow stencil; the jerrycan in the same olive
        if (axis === "z") return wear(mix(times(OLIVE, 1.05), [0.15, 0.15, 0.12], ((((a + b) / 6) % 1) + 1) % 1 < 0.12 ? 0.6 : 0), a, b, s, stage);
        let c = painted(a, b, s, times(OLIVE, 1.12), 0.3);
        if (stencil(a, b, "7-62", axis === "x" ? Math.round(a / 22) * 22 : Math.round(a / 22) * 22, 12, 3.5, mir(axis, sign))) c = times(YELLOW, 1.1);
        return wear(c, a, b, s, stage, [0.45, 0.42, 0.3]);
      }, 0, undefined, { size: 128 }),
      st_armory_rifle: tex("st_armory_rifle", (axis, a, b) => times([0.12, 0.12, 0.11], 0.8 + 0.4 * fbm(a, b, 115, 2)), 0, [""], { size: 32 }),
      st_armory_lamp: glow("st_armory_lamp", () => [1, 0.88, 0.6], 16),
    },
  };
}

// bright scrapes where rounds struck the armour: 0..1
function W_strike(a, b, s) {
  const ca = Math.floor(a / 9), cb = Math.floor(b / 9);
  const h = Math.abs(Math.sin(ca * 12.9898 + cb * 78.233 + s) * 43758.5453) % 1;
  if (h > 0.12) return 0;
  const x = (ca + 0.5) * 9, y = (cb + 0.5) * 9;
  return Math.max(0, 1 - Math.hypot(a - x, (b - y) * 1.6) / 2.2) * 0.8;
}
