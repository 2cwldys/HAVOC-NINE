// st_lab.mdl (HAVOC 9 Strategy): the Research Lab. A prefab module of insulated panels on a concrete plinth, its upper walls raked
// in (a sloped clerestory band of lit glazing all round), a flat roof edged in the side's colour; an airlock porch with a canopy and
// a lit lamp on its -y face, a caged rack of gas bottles on +y, a step at -x; a strip of lit windows; two cooling units humming on its +x end; on the roof a parabolic dish on a
// pedestal, tipped up toward +x with its feed arm, a lattice mast to 150 with a beacon, two guy wires, and a plant box. Team
// colour: the roof's edge and badge (they read from above), the porch, the band under the windows. 152 long (x -72..80), 122 wide
// (y -61..61), 150 tall with the mast. Origin: the floor at the centre. Collision (st_build 10): 76 x 61 x 150.
// Skins: 3 * team + stage (lib.mjs).
import { S, block, bar, trisOf, tex, glow, wear, concrete, hazard, mix, times, stageOf, teamOf, RUSTBROWN, fbm, step } from "./lib.mjs";
import { ext, emblem, stencil, painted, glass, teamPaint, runs, grime, mir, PALE, DARKSTEEL } from "./lib.mjs";

const X0 = -66, X1 = 66, HW = 54, PL = 6, WALL = 62, RAKE = 80, ROOF = 86;

export function lab() {
  const at = (x, y, z) => S.place([x, y, z], [0, 0, 1], [1, 0, 0]);
  const plinth = [block(X0 - 3, X1 + 3, -HW - 3, HW + 3, 0, PL, { bevel: 2 })];
  const body = [block(X0, X1, -HW, HW, PL, WALL)];
  // the raked band: a frustum from the wall head in to the roof (its faces off the axes: glazing all round)
  const rake = [S.loft(at(0, 0, 0), [{ z: WALL, poly: S.rect(X1 - X0, 2 * HW, 6) }, { z: RAKE, poly: S.rect(X1 - X0 - 20, 2 * HW - 20, 4) }])];
  const roof = [block(X0 + 6, X1 - 6, -HW + 6, HW - 6, RAKE, ROOF, { bevel: 2, cut: 4 })];
  // the airlock porch on -y, its canopy, its lamp; the cooling units on +x; the strip of windows
  const porch = [block(-18, 18, -60.4, -HW, PL, 52, { bevel: 1.5 })];
  const canopy = [ext("x", [[-61, 52], [-HW, 52], [-HW, 60], [-61, 56]], -24, 24)];
  const door = [block(-10, 10, -61, -60.4, PL, 46)];
  const units = [-26, 26].flatMap((y) => [block(X1, 79, y - 16, y + 16, PL, 36, { bevel: 2 }), S.cyl(S.place([79, y, 24], [1, 0, 0], [0, 0, 1]), 11, 0, 0.6, { n: 12 })]);
  const fans = [-26, 26].map((y) => S.cyl(S.place([79.5, y, 24], [1, 0, 0], [0, 0, 1]), 9, 0, 0.5, { n: 12 }));
  const pipes = [-26, 26].map((y) => bar([X1, y, 40], [X1 - 2, y, WALL - 4], 3, 3));
  const windows = [...[-46, -2, 30].map((x) => block(x, x + 26, -HW - 0.6, -HW, 30, 46)), ...[-46, -12, 22].map((x) => block(x, x + 26, HW, HW + 0.6, 30, 46))];
  const lamp = [S.ball([0, -58, 50.6], 2.2, [0, 0, 1], { n: 8 })]; // under the canopy
  // the roof: the dish on its pedestal (tipped 35 degrees toward +x), the feed arm; the mast (a lattice of three legs), its beacon
  // and guys; a plant box
  const tilt = (35 * Math.PI) / 180, axis = [Math.sin(tilt), 0, Math.cos(tilt)], DISH = [-22, 0, 102];
  const dish = [S.lathe(S.place(DISH, axis, [0, 1, 0]), [[1, 0], [10, 2], [22, 7], [32, 14], [38, 21]], { n: 18 })];
  const pedestal = [S.cyl(at(-22, 0, ROOF), 8, 0, 4, { n: 10 }), S.cyl(at(-22, 0, ROOF + 4), 5, 0, 12, { n: 10 })];
  const feed = [0, 2.1, 4.2].map((t) => bar([DISH[0] + 30 * Math.cos(t) * Math.cos(tilt) + axis[0] * 14, 30 * Math.sin(t), DISH[2] - 30 * Math.cos(t) * Math.sin(tilt) + axis[2] * 14], [DISH[0] + axis[0] * 34, 0, DISH[2] + axis[2] * 34], 1, 1));
  const horn = [S.tube([DISH[0] + axis[0] * 30, 0, DISH[2] + axis[2] * 30], [DISH[0] + axis[0] * 38, 0, DISH[2] + axis[2] * 38], 3, { n: 8, r1: 1.5 })];
  const MX = 34, mast = [];
  const legs3 = [0, 1, 2].map((i) => [MX + 5 * Math.cos((i * 2 * Math.PI) / 3), 5 * Math.sin((i * 2 * Math.PI) / 3)]);
  for (const [x, y] of legs3) mast.push(bar([x, y, ROOF], [MX + (x - MX) * 0.4, y * 0.4, 146], 1.1, 1.1));
  for (let z = ROOF + 6; z + 10 <= 146; z += 10) for (let i = 0; i < 3; i++) {
    const k0 = 1 - 0.6 * (z - ROOF) / (146 - ROOF), k1 = 1 - 0.6 * (z + 10 - ROOF) / (146 - ROOF), p = legs3[i], q = legs3[(i + 1) % 3];
    mast.push(bar([MX + (p[0] - MX) * k0, p[1] * k0, z], [MX + (q[0] - MX) * k1, q[1] * k1, z + 10], 0.6, 0.6));
  }
  const beacon = [S.ball([MX, 0, 148.2], 2.4, [0, 0, 1], { n: 8 })];
  // the gas bottles in their cage on +y, the step at the -x end
  const bottles = [22, 29, 36].map((x) => S.tube([x, 57.5, PL], [x, 57.5, PL + 34], 3.5, { n: 10, bevel: 1.2 }));
  const cage = [bar([18, 60.5, PL], [18, 60.5, PL + 30], 1, 1), bar([40, 60.5, PL], [40, 60.5, PL + 30], 1, 1), bar([18, 60.5, PL + 22], [40, 60.5, PL + 22], 1, 1)];
  const footstep = [block(-72, X0 - 3, -14, 14, 0, 3, { bevel: 0.8 })];
  const wires = [[66, -50], [66, 50], [-20, 50]].map(([x, y]) => bar([MX, 0, 140], [x, y, ROOF], 0.5, 0.5));
  const plant = [block(-58, -38, 22, 46, ROOF, ROOF + 12, { bevel: 1.5 })];

  return {
    name: "st_lab",
    layout: "packed",
    parts: [
      { tex: "st_lab_wall", tris: trisOf([...body, ...porch]) },
      { tex: "st_lab_rake", tris: trisOf(rake) },
      { tex: "st_lab_roof", tris: trisOf(roof) },
      { tex: "st_lab_trim", tris: trisOf([...canopy, ...door]) },
      { tex: "st_lab_base", tris: trisOf([...plinth, ...footstep]) },
      { tex: "st_lab_bottle", tris: trisOf(bottles) },
      { tex: "st_lab_steel", tris: trisOf([...units, ...pipes, ...pedestal, ...feed, ...mast, ...wires, ...plant, ...horn, ...cage]) },
      { tex: "st_lab_fan", tris: trisOf(fans) },
      { tex: "st_lab_dish", tris: trisOf(dish) },
      { tex: "st_lab_window", tris: trisOf(windows) },
      { tex: "st_lab_lamp", tris: trisOf([...lamp, ...beacon]) },
    ],
    textures: {
      st_lab_wall: tex("st_lab_wall", (axis, a, b, f, sign) => {
        const s = 131, stage = stageOf(f), m = mir(axis, sign);
        if (axis === "z") return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
        // insulated panels: pale grey-green sheets, 24 wide, a dark joint, the band in the side's colour under the windows
        if (b > 24 && b < 28) return wear(teamPaint(a, b, s, f), a, b, s, stage);
        if (axis === "y" && sign > 0 && stencil(a, b, "RESEARCH", -22, 16, 7, m)) return times(DARKSTEEL, 1);
        let c = painted(a, b, s, [0.6, 0.62, 0.56], 0.2);
        if ((((a + 2) / 24) % 1 + 1) % 1 < 0.04) c = times(c, 0.55);
        c = mix(c, RUSTBROWN, runs(a, b, s, [WALL - 1, 46], 16, 0.45));
        return wear(mix(c, [0.3, 0.26, 0.2], 0.45 * grime(a, b - PL, s, 14)), a, b, s, stage);
      }),
      st_lab_rake: tex("st_lab_rake", (axis, a, b, f) => {
        const s = 133, stage = stageOf(f);
        // the raked band: lit glazing in a steel frame (mullions every 10), dirt on the sill; broken panes as it is damaged
        if (b < WALL + 2 || b > RAKE - 1.5) return wear(painted(a, b, s, DARKSTEEL), a, b, s, stage);
        if (stage >= 1 && Math.abs(Math.sin(Math.floor(a / 10) * 12.9 + stage * 3.1) * 437.5) % 1 < 0.25 * stage) return [0.04, 0.04, 0.04];
        return glass(a, b, s, { pane: 10, lit: 0.55, b0: WALL, b1: RAKE });
      }),
      st_lab_roof: tex("st_lab_roof", (axis, a, b, f, sign) => {
        const s = 137, stage = stageOf(f);
        if (axis !== "z" || sign < 0) return wear(teamPaint(a, b, s, f), a, b, s, stage); // the roof's edge, the side's colour
        if (Math.max(Math.abs(a) - (X1 - 12), Math.abs(b) - (HW - 12)) > 0) return wear(teamPaint(a, b, s, f), a, b, s, stage);
        if (Math.hypot(a - 12, b + 22) < 16) return wear(emblem(a, b, teamOf(f), 12, -22, 14) ? teamPaint(a, b, s, f) : times(PALE, 0.9), a, b, s, stage);
        const c = mix(times([0.3, 0.3, 0.29], 0.9 + 0.2 * fbm(a * 0.1, b * 0.1, s, 3)), [0.4, 0.38, 0.33], 0.4 * step(0.6, 0.72, fbm(a * 0.03, b * 0.03, s + 1, 2)));
        return wear(c, a, b, s, stage);
      }),
      st_lab_trim: tex("st_lab_trim", (axis, a, b, f, sign) => {
        const s = 139, stage = stageOf(f);
        if (b > 50) return wear(axis === "y" && b < 53 ? hazard(a, b, s, 6, 0.3) : teamPaint(a, b, s, f), a, b, s, stage);
        // the airlock door: dark steel, a hazard kick plate, a round window's dark
        let c = painted(a, b, s, [0.22, 0.23, 0.22], 0.3);
        if (b < 12) c = hazard(a, b, s, 6, 0.3);
        if (Math.hypot(a, b - 34) < 4) c = [0.08, 0.1, 0.12];
        return wear(c, a, b, s, stage);
      }, 0, undefined, { size: 128 }),
      st_lab_base: tex("st_lab_base", (axis, a, b, f) => wear(axis === "z" ? concrete(a, b, 141, 0.9) : mix(concrete(a, b, 141, 0.8), [0.25, 0.2, 0.15], 0.4 * grime(a, b, 141, 6)), a, b, 141, stageOf(f))),
      st_lab_steel: tex("st_lab_steel", (axis, a, b, f) => {
        const s = 143, stage = stageOf(f);
        // the cooling units: grilles; the rest painted steel
        if (axis === "z" && a > X1 && b > -44 && b < 44) return wear(((((a + b) / 3) % 1) + 1) % 1 < 0.5 ? [0.12, 0.12, 0.12] : [0.4, 0.41, 0.39], a, b, s, stage);
        return wear(painted(a, b, s, [0.42, 0.44, 0.4], 0.3), a, b, s, stage);
      }),
      st_lab_fan: tex("st_lab_fan", (axis, a, b, f) => {
        const r = Math.hypot(a, b - 24) || 1, t = Math.atan2(b - 24, a);
        return wear(Math.sin(t * 5 + r * 0.3) > 0.2 || r < 2 ? [0.28, 0.28, 0.27] : [0.06, 0.06, 0.06], a, b, 145, stageOf(f));
      }, 0, undefined, { size: 64 }),
      st_lab_dish: tex("st_lab_dish", (axis, a, b, f) => wear(mix(painted(a, b, 147, [0.78, 0.78, 0.74], 0.15), RUSTBROWN, 0.3 * step(0.65, 0.85, fbm(a * 0.2, b * 0.2, 147, 3))), a, b, 147, stageOf(f)), 0, undefined, { size: 128 }),
      st_lab_bottle: tex("st_lab_bottle", (axis, a, b, f) => wear(b > PL + 28 ? [0.2, 0.2, 0.19] : painted(a, b, 151, [0.2, 0.42, 0.3], 0.3), a, b, 151, stageOf(f)), 0, undefined, { size: 64 }),
      st_lab_window: glow("st_lab_window", (axis, a, b) => glass(a, b, 149, { pane: 13, transoms: [38], lit: 0.75, b0: 30, b1: 46 }), 64),
      st_lab_lamp: glow("st_lab_lamp", () => [1, 0.3, 0.2], 16),
    },
  };
}
