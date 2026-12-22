// st_supplydepot.mdl (HAVOC 9 Strategy): the Supply Depot, a storage yard where the supply lorry (st_supply) unloads.
//   the dock (the solid part, round the origin): a concrete loading platform 192 by 192, 24 high, a ramp up to it at one end, rubber
//     bumpers and a hazard edge; over its back half an open-sided hall: steel posts and trusses, a gabled roof, its slope towards the
//     lane in the side's colour with badge and name, a clad back wall with a rack before it, wire mesh at the ends; on the open front
//     a forklift, pallets and a floodlight mast;
//   the lane (flat, 2.5 high): the lorry stops ALONGSIDE the dock (it drives through along y), its middle at LANE.mid in front (+x);
//   the goods: bodypart 1 "stock", 0 empty, 1 a third, 2 two thirds, 3 full (pev->body = 0..3), the lorry's own crates, barrels, sacks
//     and cans (goods.mjs).
// Origin: the dock's middle, at the ground. x and y -96..96, 122 to the ridge; the mast 172; the lane x 96..262, y -208..208.
// Skins: 3 * team + stage (lib.mjs); in the heavily damaged ones the goods are burnt.
import { K } from "../build/lib.mjs";
import { S, block, bar, trisOf, tex, glow, wear, concrete, hazard, mix, times, stageOf, teamOf, RUSTBROWN, OLIVE, fbm, step } from "./lib.mjs";
import { ext, stencil, cladding, painted, teamPaint, runs, grime, mir, emblem, PALE, DARKSTEEL, YELLOW } from "./lib.mjs";
import { GOODS, BURNT, put } from "./goods.mjs";

const H = 96, DOCK = 24, PAL = DOCK + 6; // the dock's half side and top, a pallet's top
const LANE = { x0: 96, x1: 262, y: 208, mid: 179 };
const RAMP = { x0: 28, y0: -96, y1: -60 };
const ROOF = { back: -98, ridge: -36, front: 30, zb: 97, zr: 122, zf: 101, y: 98 };
const POSTS = [-90, -30, 30, 90], RACK = { x0: -90, x1: -42, ys: [-86, -29, 28, 86], z: 65 };
const MAST = [89, 89], LIFT = [50, -20];
// where pallets stand (their middles): under the roof, and on the open dock
const PALLETS = [[-14, -66], [-14, -19], [-14, 28], [-14, 73], [60, 23], [54, 71]];

/** The goods on the dock: [piece (goods.mjs), x, y, z, yaw, from which fill level]. */
const RK = RACK.z + 3, RX = -64;
const STOCK = [
  // the rack: its floor, then its shelf
  [0, RX, -57, PAL, 90, 1], [12, RX, 0, PAL, 0, 1], [23, RX, 57, PAL, 0, 2], [24, RX, -57, RK, 90, 2], [27, RX, -2, RK, 90, 3], [26, RX, 57, RK, 0, 3],
  // under the roof, two high
  [22, -14, -66, PAL, 2, 1], [1, -14, -66, PAL + 36, -5, 2], [22, -14, 73, PAL, 88, 1], [24, -14, 73, PAL + 36, 4, 3], [28, -16, -66, PAL + 63, 14, 3],
  [5, -24, -29, PAL, 10, 2], [15, -4, -29, PAL, 80, 2], [16, -24, -9, PAL, 200, 2], [17, -4, -9, PAL, 300, 2], [36, -14, -19, PAL + 27, 30, 3],
  [25, -14, 28, PAL, 90, 2], [13, -12, 28, PAL + 24, 8, 3], [14, -14, 28, PAL + 44, -10, 3],
  // the open dock: sacks, then barrels and crates, seen from above
  [2, 49, 14, PAL, 0, 1], [3, 71, 15, PAL, 0, 1], [33, 59, 37, PAL, 0, 1], [19, 51, 12, PAL + 9, 4, 2], [20, 70, 31, PAL + 9, 88, 2], [34, 52, 33, PAL + 9, -4, 2], [4, 60, 22, PAL + 18, 12, 3], [21, 68, 14, PAL + 18, 0, 3],
  [15, 44, 61, PAL, 0, 2], [5, 64, 61, PAL, 60, 2], [16, 44, 81, PAL, 130, 1], [17, 64, 81, PAL, 20, 1], [26, 54, 71, PAL + 27, 92, 3], [28, 52, 68, PAL + 49, 70, 3], [36, 26, 50, DOCK, 0, 3],
  // on the forks; cans by the post
  [27, 87, -20, DOCK + 12, 90, 2], [13, 86, -20, DOCK + 36, 84, 3], [6, 32, 4, DOCK, 90, 1], [7, 32, 4, DOCK + 17, 90, 1], [8, 32, 12, DOCK, 90, 2], [9, 32, 12, DOCK + 17, 90, 2],
];

export function supplydepot() {
  // ---- the dock with its ramp, the lane
  const dock = [
    block(-H, RAMP.x0, -H, H, 0, DOCK, { bevel: 1 }), block(RAMP.x0, H, RAMP.y1, H, 0, DOCK, { bevel: 1 }),
    ext("y", [[RAMP.x0, 0], [H, 0], [H, 2.6], [RAMP.x0, DOCK]], RAMP.y0, RAMP.y1),
  ];
  const lane = [block(LANE.x0, LANE.x1, -LANE.y, LANE.y, 0, 2.5, { bevel: 1.5 })];
  const bumpers = [-46, -8, 30, 68].map((y) => block(H - 1, H + 4, y - 6, y + 6, 9, 21, { bevel: 1 }));

  // ---- the hall: posts, trusses, braces, the roof, its gable ends and back wall
  const zAt = (x) => (x < ROOF.ridge ? ROOF.zb + ((x - ROOF.back) / (ROOF.ridge - ROOF.back)) * (ROOF.zr - ROOF.zb) : ROOF.zr + ((x - ROOF.ridge) / (ROOF.front - ROOF.ridge)) * (ROOF.zf - ROOF.zr));
  const steel = POSTS.flatMap((y) => [
    bar([-90, y, DOCK], [-90, y, 95], 5, 5), bar([22, y, DOCK], [22, y, 99], 6, 6), block(17, 27, y - 5, y + 5, DOCK, DOCK + 3),
    bar([-90, y, 92], [22, y, 95], 3, 4), bar([ROOF.ridge, y, 94], [ROOF.ridge, y, 117], 3, 3), // the tie and the king post
    bar([-64, y, 93], [ROOF.ridge, y, 115], 2.4, 2.4), bar([-8, y, 94], [ROOF.ridge, y, 115], 2.4, 2.4),
  ]);
  for (const x of [-88, 22]) steel.push(bar([x, -94, 95], [x, 94, 95], 4, 4));
  for (const y of [-30, 30]) for (const k of [-1, 1]) steel.push(bar([22, y, 78], [22, y + k * 18, 94], 2.6, 2.6));
  const front = [
    ext("y", [[ROOF.front, ROOF.zf], [ROOF.ridge, ROOF.zr], [ROOF.ridge, ROOF.zr - 4], [ROOF.front, ROOF.zf - 4]], -ROOF.y, ROOF.y),
    block(ROOF.front - 1, ROOF.front + 2, -ROOF.y, ROOF.y, 89, 103), // the name board under the eave
  ];
  const roof = [
    ext("y", [[ROOF.back, ROOF.zb], [ROOF.ridge, ROOF.zr], [ROOF.ridge, ROOF.zr - 4], [ROOF.back, ROOF.zb - 4]], -ROOF.y, ROOF.y),
    ext("y", [[ROOF.ridge - 5, ROOF.zr - 1], [ROOF.ridge + 5, ROOF.zr - 1], [ROOF.ridge + 2, ROOF.zr + 2], [ROOF.ridge - 2, ROOF.zr + 2]], -ROOF.y - 1, ROOF.y + 1), // the ridge's cap
  ];
  const wall = [
    block(-94, -91, -94, 94, DOCK, 95),
    ...[-93, 91].map((y) => ext("y", [[-92, 92], [24, 94], [24, zAt(24) - 3], [ROOF.ridge, ROOF.zr - 3], [-92, zAt(-92) - 3]], y, y + 2)), // the gables
  ];
  // the rack before the back wall: uprights and two beams a level (its shelf is a deck of boards)
  const rack = RACK.ys.flatMap((y) => [RACK.x0 + 2, RACK.x1].map((x) => bar([x, y, DOCK], [x, y, 88], 3, 3)));
  for (const x of [RACK.x0 + 2, RACK.x1]) rack.push(bar([x, -86, RACK.z - 1.5], [x, 86, RACK.z - 1.5], 2, 4));

  // ---- pallets, the shelf, a pile of empty pallets
  const pallet = (x, y, z = DOCK, w = 22) => [block(x - w, x + w, y - w, y + w, z + 3.5, z + 6), ...[-1, 0, 1].map((k) => block(x - w, x + w, y + k * (w - 3) - 2.5, y + k * (w - 3) + 2.5, z, z + 3.5))];
  const wood = [...PALLETS.flatMap(([x, y]) => pallet(x, y)), ...[-57, 0, 57].flatMap((y) => pallet(RX, y)), block(RACK.x0 + 1, RACK.x1 + 1, -86, 86, RACK.z, RACK.z + 3),
    ...pallet(87, LIFT[1], DOCK + 6, 19)];

  // ---- the open dock: a rail along the end, the ramp's rail, the mast with its lamps
  const rail = [];
  const railLine = (x0, y0, x1, y1, n) => {
    for (let i = 0; i <= n; i++) { const x = x0 + ((x1 - x0) * i) / n, y = y0 + ((y1 - y0) * i) / n; rail.push(bar([x, y, DOCK], [x, y, DOCK + 34], 2.4, 2.4)); } // prettier-ignore
    for (const z of [18, 33]) rail.push(bar([x0, y0, DOCK + z], [x1, y1, DOCK + z], 2, 2));
  };
  railLine(30, 94, 80, 94, 2);
  railLine(30, -58, 66, -58, 1);
  const mast = [
    block(MAST[0] - 6, MAST[0] + 6, MAST[1] - 6, MAST[1] + 6, DOCK, DOCK + 5, { bevel: 1 }),
    S.tube([...MAST, DOCK + 5], [...MAST, 164], 3, { r1: 2, n: 8 }), bar([MAST[0], MAST[1] - 17, 164], [MAST[0], MAST[1] + 5, 164], 3, 3),
  ];
  const heads = [-15, -1].map((d) => MAST[1] + d);
  const lampHouses = heads.map((y) => ext("y", [[MAST[0] - 2, 170], [MAST[0] + 7, 171], [MAST[0] + 11, 160], [MAST[0] - 2, 161]], y - 6, y + 6));
  const lamps = [
    ...heads.map((y) => ext("y", [[MAST[0] + 7.6, 170], [MAST[0] + 11, 160.6], [MAST[0] + 11.6, 160.9], [MAST[0] + 8.2, 170.3]], y - 5, y + 5)),
    ...[-60, 0, 60].map((y) => block(4, 9, y - 11, y + 11, 91, 93)),
  ];

  // ---- the forklift, facing the lane, a pallet on its forks
  const [fx, fy] = LIFT, z = DOCK;
  const lift = [
    block(fx - 16, fx + 14, fy - 11, fy + 11, z + 4, z + 15, { bevel: 1.5 }), // the chassis
    ext("y", [[fx - 20, z + 5], [fx - 6, z + 5], [fx - 6, z + 23], [fx - 17, z + 23], [fx - 20, z + 18]], fy - 11, fy + 11), // the counterweight
    ext("y", [[fx + 8, z + 15], [fx + 13, z + 15], [fx + 13, z + 22], [fx + 10, z + 26], [fx + 8, z + 26]], fy - 9, fy + 9), // the dash
  ];
  const liftDark = [
    block(fx - 6, fx + 3, fy - 6, fy + 6, z + 15, z + 19, { bevel: 1 }), block(fx - 7, fx - 4, fy - 6, fy + 6, z + 19, z + 31, { bevel: 1 }), // the seat
    ...[-1, 1].flatMap((k) => [
      bar([fx - 14, fy + k * 9.5, z + 22], [fx - 10, fy + k * 9.5, z + 49], 2, 2), bar([fx + 11, fy + k * 9.5, z + 22], [fx + 7, fy + k * 9.5, z + 49], 2, 2), // the guard's posts
      bar([fx + 17, fy + k * 6.5, z + 2], [fx + 17, fy + k * 6.5, z + 58], 3, 3), // the mast
      bar([fx + 19, fy + k * 7, z + 7.5], [fx + 52, fy + k * 7, z + 7.5], 3.5, 1.6), // the forks
      S.tube([fx - 12, fy + k * 8, z + 5], [fx - 12, fy + k * 12.5, z + 5], 5.5, { n: 10 }), S.tube([fx + 9, fy + k * 8, z + 6], [fx + 9, fy + k * 12.5, z + 6], 6.5, { n: 10 }),
    ]),
    block(fx - 11, fx + 8, fy - 11, fy + 11, z + 49, z + 51), bar([fx + 17, fy - 8, z + 57], [fx + 17, fy + 8, z + 57], 2.5, 2.5), bar([fx + 19, fy - 9, z + 22], [fx + 19, fy + 9, z + 22], 1.5, 3), bar([fx + 19, fy - 9, z + 10], [fx + 19, fy + 9, z + 10], 1.5, 3),
    bar([fx + 9, fy, z + 25], [fx + 4, fy, z + 29], 1.5, 1.5), S.tube([fx + 4.4, fy, z + 28], [fx + 3.4, fy, z + 30], 4, { n: 8 }),
  ];

  // ---- wire mesh at the hall's ends, seen from both sides
  const mesh = [];
  for (const y of [-92, 92]) for (const [x0, x1] of [[-88, -34], [-34, 20]]) {
    const q = [[x0, DOCK, 0, 1], [x1, DOCK, 1, 1], [x1, DOCK + 48, 1, 0], [x0, DOCK + 48, 0, 0]].map(([x, zz, u, v]) => ({ p: [x, y, zz], uv: [u * 2, v * 2 ] }));
    const t = [[q[0], q[1], q[2]], [q[0], q[2], q[3]]];
    mesh.push(...t, ...t.map((r) => [...r].reverse()));
  }
  for (const y of [-92, 92]) steel.push(bar([-88, y, DOCK + 48], [20, y, DOCK + 48], 2.4, 2.4), bar([-34, y, DOCK], [-34, y, DOCK + 48], 2.4, 2.4));

  const level = (n) => ({ name: ["empty", "third", "twothirds", "full"][n], meshes: n ? [{ tex: "goods", tris: STOCK.filter((s) => s[5] <= n).flatMap(([p, x, y, zz, yaw]) => put(p, x, y, zz, yaw)) }] : [] });
  const wire = (torn, name) => K.masked({ width: 64, height: 64, rgba: Buffer.from(Array.from({ length: 4096 }, (_, i) => {
    const x = i % 64, y = i >> 6, on = (x + y) % 8 < 1 || (x - y + 64) % 8 < 1 || y < 1, gone = torn && fbm(x * 0.07, y * 0.07, 5, 3) > (torn > 1 ? 0.5 : 0.6), v = torn > 1 ? [62, 48, 38] : [128, 130, 126];
    return [...v, on && !gone ? 255 : 0];
  }).flat()) }, name);
  const nets = [0, 1, 2].map((s) => wire(s, `st_sdepot_net${["", "_dmg", "_wreck"][s]}.bmp`));

  return {
    name: "st_supplydepot",
    layout: "packed",
    given: { goods: Array.from({ length: 9 }, (_, f) => (f === 0 ? GOODS : stageOf(f) === 2 ? BURNT : undefined)), net: Array.from({ length: 9 }, (_, f) => (f && !stageOf(f) ? undefined : nets[stageOf(f)])) },
    extra: [{ name: "stock", models: [0, 1, 2, 3].map(level) }],
    parts: [
      { tex: "st_sdepot_lane", tris: trisOf(lane) },
      { tex: "st_sdepot_dock", tris: trisOf(dock) },
      { tex: "st_sdepot_front", tris: trisOf(front) },
      { tex: "st_sdepot_roof", tris: trisOf(roof) },
      { tex: "st_sdepot_wall", tris: trisOf(wall) },
      { tex: "st_sdepot_steel", tris: trisOf([...steel, ...rack, ...rail, ...mast, ...lampHouses]) },
      { tex: "st_sdepot_wood", tris: trisOf(wood) },
      { tex: "st_sdepot_lift", tris: trisOf(lift) },
      { tex: "st_sdepot_dark", tris: trisOf([...liftDark, ...bumpers]) },
      { tex: "st_sdepot_lamp", tris: trisOf(lamps) },
      { tex: "net", tris: mesh },
    ],
    textures: {
      st_sdepot_lane: tex("st_sdepot_lane", (axis, a, b, f, sign) => {
        const s = 211, stage = stageOf(f), team = teamOf(f);
        if (axis !== "z" || sign < 0) return wear(concrete(a, b, s, 0.8), a, b, s, stage);
        let c = concrete(a, b, s, 0.95);
        if (((b / 69) % 1 + 1) % 1 * 69 < 0.9 || Math.abs(a - LANE.mid) < 0.5) c = times(c, 0.62);
        const line = team ? teamPaint(a, b, s, f) : times(YELLOW, 1.05), x0 = LANE.x0 + 9, x1 = LANE.x1 - 6, y = LANE.y - 8;
        // the lorry's standing place: two long lines, open at both ends, arrows through it, UNLOAD read from the lane's far side
        if (a < LANE.x0 + 6) c = hazard(a, b, s, 10, 0.3);
        else if ((a < x0 + 5 || a > x1 - 5) && a < x1 && Math.abs(b) < y) c = mix(c, line, 0.9);
        const v = Math.abs(b) - 150, u = Math.abs(a - LANE.mid); // an arrow at each end, pointing on along the lane (+y)
        const t = b > 0 ? v : -v; if (Math.abs(t + u * 0.7) < 6 && u < 34) c = mix(c, line, 0.85);
        if (stencil(b, -a, "UNLOAD", 0, -LANE.mid, 34)) c = mix(c, times(PALE, 0.95), 0.88);
        // two tyre tracks and oil
        const tr = Math.min(Math.abs(u - 46), 99); if (tr < 11) c = times(c, 0.8 + 0.18 * fbm(a * 0.2, b * 0.03, s + 4, 3));
        c = mix(c, [0.08, 0.07, 0.06], 0.35 * step(0.7, 0.84, fbm(a * 0.06, b * 0.06, s + 9, 3)));
        return wear(c, a, b, s, stage);
      }),
      st_sdepot_dock: tex("st_sdepot_dock", (axis, a, b, f, sign) => {
        const s = 213, stage = stageOf(f);
        if (axis === "z" && sign > 0) {
          let c = concrete(a, b, s, 0.88);
          const ramp = a > RAMP.x0 && b < RAMP.y1;
          if (ramp) { if (((a / 7) % 1 + 1) % 1 < 0.22) c = times(c, 0.7); if (b > RAMP.y1 - 4 || b < RAMP.y0 + 4) c = hazard(a, b, s, 10, 0.3); } // prettier-ignore
          else if (a > H - 8 || (a > RAMP.x0 && b < RAMP.y1 + 4)) c = hazard(a, b, s, 10, 0.3);
          else if (a > 24 && a < 28) c = mix(c, times(YELLOW, 1.05), 0.85); // the walkway's line along the hall
          c = mix(c, [0.1, 0.09, 0.07], 0.4 * step(0.66, 0.8, fbm(a * 0.08, b * 0.08, s + 3, 3)));
          return wear(c, a, b, s, stage);
        }
        if (axis === "x" && sign > 0 && b > DOCK - 5) return wear(hazard(a, b, s, 10, 0.3), a, b, s, stage);
        let c = concrete(a, b, s, 0.72);
        c = mix(c, RUSTBROWN, runs(a, b, s, [DOCK - 2], 14, 0.5));
        return wear(mix(c, [0.2, 0.17, 0.13], 0.5 * grime(a, b, s, 12)), a, b, s, stage);
      }),
      st_sdepot_front: tex("st_sdepot_front", (axis, a, b, f, sign) => {
        const s = 217, stage = stageOf(f), team = teamOf(f);
        if (axis === "x" && b > 87 && sign > 0) {
          let c = teamPaint(a, b, s, f, 0.8); // the name board
          if (b < 90.2 || b > 101.8) c = times(PALE, 0.8);
          if (stencil(a, b, "SUPPLY DEPOT", 0, 96, 8.6)) c = times(PALE, 1.05);
          if (Math.abs(Math.abs(a) - 80) < 14 && ((((Math.abs(a) + b) / 8) % 1) + 1) % 1 < 0.5 && b > 91.2 && b < 100.8) c = times(PALE, 0.95);
          return wear(c, a, b, s, stage);
        }
        if (axis !== "z") return wear(axis === "x" ? painted(a, b, s, DARKSTEEL) : teamPaint(a, b, s, f, 0.9), a, b, s, stage);
        if (sign < 0) return wear(cladding(b, a, s, [0.42, 0.43, 0.41], { rib: 8, sheet: 49, rust: 0, foot: -999 }), a, b, s, stage);
        // the slope towards the lane: the side's colour, its badge and the name, large
        let c = cladding(b, a, s, team ? teamPaint(a, b, s, f, 1.05) : [0.47, 0.47, 0.43], { rib: 8, sheet: 49, rust: 0, shade: 0.1, foot: -999 });
        if (emblem(b, -a, team, -64, 3, 26) || stencil(b, -a, "SUPPLY", 31, 3, 22)) c = mix(c, times(PALE, 1.05), 0.93);
        if (a > ROOF.front - 3 || Math.abs(b) > ROOF.y - 3) c = times(PALE, 0.8);
        c = mix(c, RUSTBROWN, 0.3 * step(0.6, 0.8, fbm(a * 0.05, b * 0.12, s + 31, 4)));
        return wear(c, a, b, s, stage);
      }),
      st_sdepot_roof: tex("st_sdepot_roof", (axis, a, b, f, sign) => {
        const s = 218, stage = stageOf(f);
        if (axis !== "z") return wear(teamPaint(a, b, s, f, 0.9), a, b, s, stage);
        // the slope behind: bare sheets, two bands of the side's colour
        const band = sign > 0 && Math.abs(Math.abs(b) - 70) < 9;
        const c = cladding(b, a, s, band ? teamPaint(a, b, s, f, 1.05) : [0.47, 0.48, 0.45], { rib: 8, sheet: 49, rust: 0, shade: 0.1, foot: -999 });
        return wear(mix(c, RUSTBROWN, 0.65 * step(0.6, 0.8, fbm(a * 0.05, b * 0.12, s + 31, 4))), a, b, s, stage);
      }, undefined, undefined, { size: 128 }),
      st_sdepot_wall: tex("st_sdepot_wall", (axis, a, b, f, sign) => {
        const s = 219, stage = stageOf(f), m = mir(axis, sign);
        if (axis === "y") return wear(cladding(a, b, s, times(teamPaint(a, b, s, f), 0.95), { rib: 8, sheet: 300 }), a, b, s, stage);
        let c = cladding(a, b, s, OLIVE, { rib: 7, sheet: 47, girts: [DOCK + 36, 94], foot: DOCK, rust: 0.5 });
        if (axis === "x" && sign < 0) {
          if (Math.abs(b - 80) < 10) c = cladding(a, b, s, teamPaint(a, b, s, f), { rib: 7, sheet: 47 });
          if (stencil(a, b, "SUPPLY DEPOT", 0, 80, 14, m)) c = times(PALE, 0.95);
        }
        return wear(c, a, b, s, stage);
      }),
      st_sdepot_steel: tex("st_sdepot_steel", (axis, a, b, f) => {
        const s = 223, stage = stageOf(f);
        if (axis !== "z" && b < DOCK + 14 && b > DOCK + 3) return wear(hazard(a, b, s, 7, 0.3), a, b, s, stage); // the posts' feet
        return wear(painted(a, b, s, [0.36, 0.38, 0.36], 0.35), a, b, s, stage);
      }),
      st_sdepot_wood: tex("st_sdepot_wood", (axis, a, b, f) => {
        const s = 227, t = ((a / 6.3) % 1 + 1) % 1, n = Math.floor(a / 6.3);
        let c = times([0.56, 0.43, 0.27], 0.8 + 0.3 * K.workshop.rand(n, Math.floor(b / 47), s) + 0.25 * (fbm(a * 0.9, b * 0.06, s, 3) - 0.5));
        if (axis === "z" && t < 0.16) c = times(c, 0.3);
        return wear(c, a, b, s, stageOf(f), [0.3, 0.22, 0.14]);
      }, undefined, undefined, { size: 128 }),
      st_sdepot_lift: tex("st_sdepot_lift", (axis, a, b, f, sign) => {
        const s = 229, stage = stageOf(f);
        if (axis === "x" && sign < 0) return wear(b < DOCK + 12 ? hazard(a, b, s, 6, 0.3) : painted(a, b, s, DARKSTEEL), a, b, s, stage);
        let c = painted(a, b, s, [0.86, 0.6, 0.08], 0.35);
        if (axis === "y" && b < DOCK + 7) c = painted(a, b, s, DARKSTEEL);
        if (axis === "y" && Math.abs(b - DOCK - 13.4) < 0.8) c = times(c, 0.4);
        if (axis === "y" && stencil(a, b, "H9", LIFT[0] - 12, DOCK + 17, 6, mir(axis, sign))) c = [0.08, 0.08, 0.07];
        return wear(c, a, b, s, stage);
      }, undefined, undefined, { size: 128 }),
      st_sdepot_dark: tex("st_sdepot_dark", (axis, a, b, f) => wear(times([0.15, 0.15, 0.15], 0.85 + 0.4 * fbm(a * 0.4, b * 0.4, 231, 3)), a, b, 231, stageOf(f), [0.3, 0.3, 0.28]), undefined, undefined, { size: 128 }),
      st_sdepot_lamp: glow("st_sdepot_lamp", () => [1, 0.95, 0.78], 16),
    },
  };
}
