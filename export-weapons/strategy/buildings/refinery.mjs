// st_refinery.mdl (HAVOC 9 Strategy): the ore refinery over a resource node. A steel deck (126 square, chamfered corners) with an
// octagonal well in its middle open over the vent (the node's crystals and core show through it); over the well an extraction
// hood (a cone in the side's colour on four splayed legs) whose stack rises to 96, a glowing collar at its mouth; two storage
// tanks with domed caps, bands and ladders; a pump skid (a motor and a pump) and the pipe runs between them, flanged; a low rail
// on two sides, a hazard-striped deck edge and lit corner lamps. 126 wide (x and y), 96 tall. Origin: the floor at the centre,
// the node's own (st_node, 126 wide) under it. Collision (st_build 3): 63 x 63 x 96. Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, glow, wear, hazard, mix, times, stageOf, teamOf, RUSTBROWN, fbm, step } from "./lib.mjs";
import { ext, emblem, stencil, painted, teamPaint, runs, mir, PALE, DARKSTEEL, OLIVE } from "./lib.mjs";

const at = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
const H = 63, DECK = 8, WELL = 28;
const TANKS = [[36, -34], [-36, 34]];
const SKID = [-34, -36];

export function refinery() {
  // the deck: eight plates round an octagonal well, chamfered at the outside corners
  const o = WELL * Math.tan(Math.PI / 8); // the well's octagon: half a side
  const ring = (r) => [[r, -o * r / WELL], [r, o * r / WELL], [o * r / WELL, r], [-o * r / WELL, r], [-r, o * r / WELL], [-r, -o * r / WELL], [-o * r / WELL, -r], [o * r / WELL, -r]]; // prettier-ignore
  const inner = ring(WELL);
  const outer = [[H, -H + 8], [H, H - 8], [H - 8, H], [-H + 8, H], [-H, H - 8], [-H, -H + 8], [-H + 8, -H], [H - 8, -H]];
  const deck = outer.map((p, i) => ext("z", [p, outer[(i + 1) % 8], inner[(i + 1) % 8], inner[i]], 0, DECK));
  const lip = inner.map((p, i) => ext("z", [p, inner[(i + 1) % 8], inner[(i + 1) % 8].map((v) => v * 1.12), p.map((v) => v * 1.12)], DECK, DECK + 3));

  // the hood: four splayed legs, a cone, its stack and a cap; the glowing collar at its mouth
  const legs = [[1, 1], [1, -1], [-1, 1], [-1, -1]].map(([sx, sy]) => bar([sx * 34, sy * 34, DECK], [sx * 22, sy * 22, 58], 4, 4));
  const hood = [S.lathe(at(0, 0, 54), [[27, 0], [27, 4], [12, 22], [9, 24]], { n: 12 })];
  const stack = [S.tube([0, 0, 76], [0, 0, 94], 6, { n: 10 }), S.tube([0, 0, 92], [0, 0, 96], 8, { n: 10 })];
  const collar = [S.cyl(at(0, 0, 50), 24, 0, 4, { n: 12 })];
  const core = [S.cyl(at(0, 0, 2), 16, 0, 6, { n: 12 })];

  // the tanks: a body, a domed cap, two bands, a ladder up the outside
  const tanks = TANKS.flatMap(([x, y]) => [S.cyl(at(x, y, DECK), 14, 0, 58, { n: 14, bevel: 1.5 }), S.lathe(at(x, y, DECK + 58), [[14, 0], [11, 4], [6, 7], [0, 8]], { n: 14 })]);
  const bands = TANKS.flatMap(([x, y]) => [12, 40].map((z) => S.cyl(at(x, y, DECK), 14.8, z, z + 3, { n: 14 })));
  const ladders = TANKS.flatMap(([x, y]) => {
    const d = Math.sign(x), lx = x + d * 15.5, out = [bar([lx, y - 4, DECK], [lx, y - 4, DECK + 60], 1.2, 1.2), bar([lx, y + 4, DECK], [lx, y + 4, DECK + 60], 1.2, 1.2)];
    for (let z = DECK + 6; z < DECK + 60; z += 8) out.push(bar([lx, y - 4, z], [lx, y + 4, z], 0.9, 0.9));
    return out;
  });

  // the pump skid: a base, a motor (a finned cylinder along y), a pump body and its outlet
  const skid = [
    block(SKID[0] - 14, SKID[0] + 14, SKID[1] - 18, SKID[1] + 18, DECK, DECK + 4, { bevel: 1 }),
    S.tube([SKID[0], SKID[1] - 16, DECK + 14], [SKID[0], SKID[1] + 2, DECK + 14], 9, { n: 12, bevel: 1 }),
    S.tube([SKID[0], SKID[1] + 2, DECK + 14], [SKID[0], SKID[1] + 14, DECK + 14], 7, { n: 10 }),
  ];
  // the pipe runs: tank to pump, pump to the hood, tank to tank over the deck; flanges at the joints
  const P = (a, b, r = 3) => S.tube(a, b, r, { n: 8 });
  const runs3 = [
    P([SKID[0], SKID[1] + 14, DECK + 14], [SKID[0], SKID[1] + 14, DECK + 40]), P([SKID[0], SKID[1] + 14, DECK + 40], [-20, -16, DECK + 40]),
    P([-20, -16, DECK + 40], [-20, -16, 58]),
    P([TANKS[0][0] - 14, TANKS[0][1], DECK + 10], [SKID[0] + 10, SKID[1], DECK + 10]),
    P([TANKS[1][0], TANKS[1][1] - 14, DECK + 30], [TANKS[1][0], 0, DECK + 30]), P([TANKS[1][0], 0, DECK + 30], [-H + 6, 0, DECK + 30]),
    P([TANKS[0][0], TANKS[0][1] + 14, DECK + 30], [TANKS[0][0], H - 10, DECK + 30]), P([TANKS[0][0], H - 10, DECK + 30], [TANKS[1][0] + 14, H - 10, DECK + 30]),
  ];
  const flanges = [[SKID[0], SKID[1] + 14, DECK + 40, [0, 0, 1]], [-20, -16, DECK + 40, [0, 0, 1]], [TANKS[1][0], 0, DECK + 30, [0, 1, 0]], [TANKS[0][0], H - 10, DECK + 30, [1, 0, 0]]]
    .map(([x, y, z, d]) => S.tube([x - d[0] * 1.5, y - d[1] * 1.5, z - d[2] * 1.5], [x + d[0] * 1.5, y + d[1] * 1.5, z + d[2] * 1.5], 5, { n: 8 }));
  // a rail on the -x and +y edges, the corner lamps on posts
  const rail = [];
  for (const [p, q] of [[[-H + 3, -H + 10], [-H + 3, H - 10]], [[-H + 10, H - 3], [H - 10, H - 3]]]) {
    for (let i = 0; i <= 4; i++) { const t = i / 4, x = p[0] + (q[0] - p[0]) * t, y = p[1] + (q[1] - p[1]) * t; rail.push(bar([x, y, DECK], [x, y, DECK + 30], 1.8, 1.8)); } // prettier-ignore
    for (const z of [DECK + 16, DECK + 29]) rail.push(bar([p[0], p[1], z], [q[0], q[1], z], 1.5, 1.5));
  }
  const CORNERS = [[H - 8, -H + 8], [H - 8, H - 8], [-H + 8, -H + 8]];
  const posts = CORNERS.map(([x, y]) => S.tube([x, y, DECK], [x, y, DECK + 14], 1.6, { n: 6 }));
  const lamps = CORNERS.map(([x, y]) => S.ball([x, y, DECK + 17], 3.2, [0, 0, 1], { n: 8 }));

  return {
    name: "st_refinery",
    layout: "packed",
    parts: [
      { tex: "st_refinery_deck", tris: trisOf([...deck, ...lip]) },
      { tex: "st_refinery_hood", tris: trisOf([...hood, ...stack]) },
      { tex: "st_refinery_steel", tris: trisOf([...legs, ...ladders, ...rail, ...posts, ...skid]) },
      { tex: "st_refinery_tank", tris: trisOf(tanks) },
      { tex: "st_refinery_band", tris: trisOf(bands) },
      { tex: "st_refinery_pipe", tris: trisOf([...runs3, ...flanges]) },
      { tex: "st_refinery_glow", tris: trisOf([...collar, ...core]) },
      { tex: "st_refinery_lamp", tris: trisOf(lamps) },
    ],
    textures: {
      st_refinery_deck: tex("st_refinery_deck", (axis, a, b, f, sign) => {
        const s = 71, stage = stageOf(f);
        if (axis === "z" && sign > 0) {
          // tread plate, a hazard band round the well and along the outer edge, the stencil
          const r = Math.max(Math.abs(a), Math.abs(b), (Math.abs(a) + Math.abs(b)) / Math.SQRT2);
          if (r < WELL + 8 || Math.max(Math.abs(a), Math.abs(b)) > H - 5) return wear(hazard(a, b, s, 9, 0.3), a, b, s, stage);
          let c = painted(a, b, s, [0.3, 0.31, 0.29], 0.4);
          const d = ((a + b) / 4 % 1 + 1) % 1, e = ((a - b) / 4 % 1 + 1) % 1;
          if ((d < 0.15 && e < 0.5) || (e < 0.15 && d >= 0.5)) c = times(c, 1.25); // the treads
          if (stencil(a, b, "ORE-3", 0, -44, 7, 1)) c = times(PALE, 0.9);
          return wear(mix(c, [0.09, 0.08, 0.07], 0.4 * step(0.66, 0.8, fbm(a * 0.1, b * 0.1, s + 2, 3))), a, b, s, stage);
        }
        return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
      }),
      st_refinery_hood: tex("st_refinery_hood", (axis, a, b, f, sign) => {
        const s = 73, stage = stageOf(f);
        // the cone in the side's colour (it reads from above), the badge on it, soot round the stack
        if (b > 75 || (axis === "z" && Math.hypot(a, b) < 10)) return wear(mix(painted(a, b, s, DARKSTEEL), [0.05, 0.05, 0.05], 0.5), a, b, s, stage);
        let c = teamPaint(a, b, s, f);
        if (axis === "z" && sign > 0 && Math.hypot(a, b + 18) < 7 && emblem(a, b, teamOf(f), 0, -18, 6.5)) c = times(PALE, 0.92);
        if (axis !== "z" && b < 58) c = hazard(a, b, s, 6, 0.3);
        return wear(mix(c, RUSTBROWN, runs(a, b, s, [76], 10, 0.6)), a, b, s, stage);
      }),
      st_refinery_steel: tex("st_refinery_steel", (axis, a, b, f) => wear(painted(a, b, 75, [0.24, 0.26, 0.21], 0.35), a, b, 75, stageOf(f))),
      st_refinery_tank: tex("st_refinery_tank", (axis, a, b, f, sign) => {
        const s = 79, stage = stageOf(f);
        // pale grey tanks, rust runs from the cap, a stencil
        let c = painted(a, b, s, [0.55, 0.55, 0.5], 0.25);
        if (axis !== "z" && stencil(a, b, "ORE", axis === "x" ? (a < 0 ? 34 : -34) : (a < 0 ? -36 : 36), DECK + 30, 6, mir(axis, sign))) c = [0.08, 0.08, 0.07];
        return wear(mix(c, RUSTBROWN, runs(a, b, s, [DECK + 58, DECK + 43, DECK + 15], 16, 0.7)), a, b, s, stage);
      }),
      st_refinery_band: tex("st_refinery_band", (axis, a, b, f) => wear(teamPaint(a, b, 81, f), a, b, 81, stageOf(f))),
      st_refinery_pipe: tex("st_refinery_pipe", (axis, a, b, f) => wear(mix(painted(a, b, 83, times(OLIVE, 0.9), 0.5), RUSTBROWN, 0.35 * step(0.5, 0.8, fbm(a * 0.3, b * 0.3, 83, 3))), a, b, 83, stageOf(f)), 0, undefined, { size: 128 }),
      st_refinery_glow: glow("st_refinery_glow", (axis, a, b) => mix([0.42, 0.95, 1.0], [0.72, 0.36, 1.0], step(0.5, 0.7, fbm(a * 0.25, b * 0.25, 89, 2))), 64),
      st_refinery_lamp: glow("st_refinery_lamp", () => [1, 0.72, 0.25], 16),
    },
  };
}
