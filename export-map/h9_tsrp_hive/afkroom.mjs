// The AFK room: a sealed waiting room far outside the three cities, where ARP_H9Afk puts a player who types /afk (or picks "Go AFK" in the
// menu) after the same wait as leaving the server. Nobody walks in or out of it: there is no door, no teleport and no waypoint, only rock
// round it, so nothing in the cities sees, hears or shoots into it. The plugin takes a player in and out (configs\arp\maps\h9_tsrp_hive\afk.ini
// holds the same numbers as AFK_ROOM below), keeps everybody in it from harm, and sends away any monster that ends up in it.
//
// Where: in the empty space of Xenon City's shelf (z 411 .. 4040), east of the city's sealed box (which ends at x 1822), so it is more than
// 1000 units from any place of the cities. The world's box stays as it was (x -3977 .. 3792, y -4036 .. 4040).
// Its floor is 512 x 384: no two points of it are 700 units apart, which is the nearest an msscript hunter may be put round the player it
// hunts, so none can ever be put into it from a player standing inside.
//
// What is in it: wooden walls and floor, a rug, four benches along the long walls, warm lamps in the ceiling, "AFK" in light on the west
// wall, and at the east end the way back: a pad on the floor under the Alexandria portal (sprites/h9_portal_al.spr, the colour of the
// city the adventure gate is in) in a frame, with "GATE" in light over it. Walking onto the pad, or E on it, takes the player to the gate.
//
//   addAfkRoom(map)   merge.mjs's last step: stops the build if anything of the cities stands where the room goes, then adds it
//   AFK_ROOM          the room's inside, and inAfkRoom(point, margin) for the scripts that place things (spots, waypoints) to keep out of it
//                     (..\keepout.mjs stops every spot script that would put something in it)
//
//   node afkroom.mjs views   pictures of the room from out\h9_tsrp_hive.bsp (the map's own light, the portal's sprite from H9XASH\ts), as views.mjs
//                            draws the city: into afk_previews\
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { K, M, SMAK } from "../lib.mjs";
import { portalSprite } from "./portals.mjs";
const S = await import(pathToFileURL(join(SMAK, "make/maps/source.mjs")).href);
const { box, carve, fitted, light, pointEntity } = S;

// the open inside of the room (afk.ini [room] is this box); WALL is the rock round it
export const AFK_ROOM = { x0: 2880, x1: 3392, y0: -3392, y1: -3008, floor: 2304, top: 2496 };
export const AFK_WALL = 16;
// the pad of the way back (afk.ini [pad]) and its middle
export const AFK_PAD = { x0: 3296, x1: 3376, y0: -3240, y1: -3160, high: 2 };
const MID_Y = -3200;

/** Whether a point is inside the room's box, grown by `margin` on every side. */
export function inAfkRoom([x, y, z], margin = 0) {
  const R = AFK_ROOM;
  return x >= R.x0 - margin && x <= R.x1 + margin && y >= R.y0 - margin && y <= R.y1 + margin && z >= R.floor - margin && z <= R.top + margin;
}

const t = (name, scale = 1) => ({ name, scale });
const WOOD_WALL = t("sinwoodwallluxu"), FLOOR = t("sinwoodenfloor2"), CEILING = t("ceiling_panel1");
const SEAT = t("sinfinewood", 0.5), METAL = t("d_drkmtl_mpanel"), RUG = t("greencarpet"), HAZARD = t("h9p_hazard", 0.5);
const PLATE = t("d_drkmtl_mpanel", 0.5), GLOW = "~h9p_strip", LAMP = "~h9p_warm";

// 5 x 7 letters, top row first
const GLYPHS = {
  A: [".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
  F: ["#####", "#....", "#....", "####.", "#....", "#....", "#...."],
  K: ["#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"],
  G: [".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###."],
  T: ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."],
  E: ["#####", "#....", "#....", "####.", "#....", "#....", "#####"],
};

// Words in light on a wall: each row of each letter one brush per run of lit cells. `wall` is the x of the wall's face, `out` +1 when the
// letters stand east of it (the west wall, read from the east) and -1 when west of it; `right` the way along y that the reader's right is
function lettering(word, { wall, out, right, middle, foot, cell, deep }) {
  const brushes = [];
  const wide = word.length * 5 * cell + (word.length - 1) * cell;
  const start = middle - (right * wide) / 2;
  [...word].forEach((letter, k) => {
    GLYPHS[letter].forEach((row, r) => {
      const z1 = foot + (7 - r) * cell, z0 = z1 - cell;
      for (let c = 0; c < 5; ) {
        if (row[c] !== "#") { c++; continue; }
        let e = c;
        while (e < 5 && row[e] === "#") e++;
        const a = start + right * (k * 6 * cell + c * cell), b = start + right * (k * 6 * cell + e * cell);
        const xs = [wall, wall + out * deep].sort((p, q) => p - q);
        brushes.push(box([xs[0], Math.min(a, b), z0], [xs[1], Math.max(a, b), z1], GLOW));
        c = e;
      }
    });
  });
  return { brushes, wide };
}

/** The room: { brushes, entities }, in the merged map's coordinates. */
export function afkRoom() {
  const R = AFK_ROOM, P = AFK_PAD;
  const brushes = [], entities = [];
  const add = (...list) => brushes.push(...list.flat());

  // ---- the shell: rock round the room, so it is sealed on its own -------------------------------------------------------------
  add(carve([{ min: [R.x0, R.y0, R.floor], max: [R.x1, R.y1, R.top] }], AFK_WALL, { floor: FLOOR, ceiling: CEILING, wall: WOOD_WALL }));

  // ---- the rug and the benches -------------------------------------------------------------------------------------------------
  add(box([2944, -3264, R.floor], [3248, -3136, R.floor + 1], { top: RUG, sides: RUG, bottom: RUG }));
  for (const [a, b] of [[2928, 3056], [3120, 3248]])
    for (const north of [true, false]) {
      // the back against the wall, the seat before it, a leg under each end
      const wallY = north ? R.y1 : R.y0, s = north ? -1 : 1;
      const back = [wallY + s * 8, wallY].sort((p, q) => p - q), seat = [wallY + s * 40, wallY + s * 8].sort((p, q) => p - q);
      add(box([a, back[0], R.floor + 16], [b, back[1], R.floor + 52], SEAT));
      add(box([a, seat[0], R.floor + 16], [b, seat[1], R.floor + 22], SEAT));
      for (const [l0, l1] of [[a + 4, a + 10], [b - 10, b - 4]]) add(box([l0, seat[0] + 2, R.floor], [l1, seat[1] - 2, R.floor + 16], METAL));
    }

  // ---- lamps in the ceiling, and a warm light under each --------------------------------------------------------------------
  for (const x of [2976, 3104, 3232]) {
    add(box([x - 32, MID_Y - 16, R.top - 4], [x + 32, MID_Y + 16, R.top], { bottom: LAMP, sides: METAL, top: METAL }));
    entities.push(light([x, MID_Y, R.top - 40], { color: [255, 214, 160], brightness: 90 }));
  }
  entities.push(light([2960, -3080, R.floor + 96], { color: [255, 206, 146], brightness: 40 }), light([2960, -3320, R.floor + 96], { color: [255, 206, 146], brightness: 40 }));

  // ---- "AFK" in light on the west wall, on a dark plate ------------------------------------------------------------------------
  const afk = lettering("AFK", { wall: R.x0 + 2, out: 1, right: 1, middle: MID_Y, foot: 2392, cell: 8, deep: 3 });
  add(box([R.x0, MID_Y - afk.wide / 2 - 16, 2376], [R.x0 + 2, MID_Y + afk.wide / 2 + 16, 2464], PLATE));
  add(afk.brushes);

  // ---- the way back: a frame on the east wall, the pad before it, the portal in it, "GATE" over it ------------------------------
  const F = { x0: R.x1 - 24, in0: MID_Y - 48, in1: MID_Y + 48, post: 16, top: R.floor + 112, lintel: 16 };
  add(box([F.x0, F.in0 - F.post, R.floor], [R.x1, F.in0, F.top + F.lintel], { sides: METAL, west: HAZARD }));
  add(box([F.x0, F.in1, R.floor], [R.x1, F.in1 + F.post, F.top + F.lintel], { sides: METAL, west: HAZARD }));
  add(box([F.x0, F.in0, F.top], [R.x1, F.in1, F.top + F.lintel], { sides: METAL, bottom: HAZARD, west: HAZARD }));
  add(box([R.x1 - 2, F.in0, R.floor], [R.x1, F.in1, F.top], PLATE)); // the dark back of the frame, so the portal glows over it
  // the pad wears the starport's pad picture once, whole
  const padMin = [P.x0, P.y0, R.floor], padMax = [P.x1, P.y1, R.floor + P.high];
  add(box(padMin, padMax, fitted("h9p_pad", [256, 256], padMin, padMax, { whole: true, faces: ["top"], rest: HAZARD })));
  const gate = lettering("GATE", { wall: R.x1 - 2, out: -1, right: -1, middle: MID_Y, foot: F.top + F.lintel + 8, cell: 6, deep: 3 });
  add(box([R.x1 - 2, MID_Y - gate.wide / 2 - 12, F.top + F.lintel + 2], [R.x1, MID_Y + gate.wide / 2 + 12, F.top + F.lintel + 56], PLATE));
  add(gate.brushes);
  entities.push(
    pointEntity("env_sprite", [R.x1 - 30, MID_Y, R.floor + 60], {
      targetname: "hive_afk_portal",
      model: portalSprite("al"),
      scale: "1.25",
      rendermode: "5",
      renderamt: "255",
      framerate: "12",
      spawnflags: "1",
    }),
    light([R.x1 - 48, MID_Y, R.floor + 64], { color: [122, 165, 255], brightness: 110 }),
  );

  return { brushes, entities };
}

const boxOf = (b) => {
  const min = [Infinity, Infinity, Infinity], max = [-Infinity, -Infinity, -Infinity];
  for (const f of M.shapeOf(b).faces) for (const p of f.polygon ?? []) for (let a = 0; a < 3; a++) { min[a] = Math.min(min[a], p[a]); max[a] = Math.max(max[a], p[a]); }
  return { min, max };
};

/** Changes the map: the room's brushes and entities more. Stops the build if anything of the cities stands where it goes. Returns its counts and its sealed box. */
export function addAfkRoom(map) {
  const R = AFK_ROOM, W = AFK_WALL;
  const lo = [R.x0 - W, R.y0 - W, R.floor - W], hi = [R.x1 + W, R.y1 + W, R.top + W];
  // a margin round the rock, so nothing of the cities even touches it
  const near = 64;
  const meets = (b) => { const q = boxOf(b); return [0, 1, 2].every((a) => q.min[a] < hi[a] + near && q.max[a] > lo[a] - near); };
  const inWay = [...map.brushes.filter(meets), ...map.entities.flatMap((e) => (e.brushes ?? []).filter(meets))];
  if (inWay.length) throw new Error(`the AFK room: ${inWay.length} brushes stand where it goes, the first at ${JSON.stringify(boxOf(inWay[0]))}`);
  const there = map.entities.filter((e) => { const o = String(e.origin ?? "").trim().split(/\s+/).map(Number); return o.length === 3 && inAfkRoom(o, W + near); });
  if (there.length) throw new Error(`the AFK room: ${there.length} entities stand where it goes, the first ${there[0].classname} at ${there[0].origin}`);
  const room = afkRoom();
  for (const b of room.brushes) {
    const q = boxOf(b);
    if (![0, 1, 2].every((a) => q.min[a] >= lo[a] - 0.01 && q.max[a] <= hi[a] + 0.01)) throw new Error(`the AFK room: a brush of it reaches out of its rock: ${JSON.stringify(q)}`);
  }
  map.brushes.push(...room.brushes);
  map.entities.push(...room.entities);
  return { brushes: room.brushes.length, entities: room.entities.length, sealed: { min: lo, max: hi } };
}

// ---- pictures ------------------------------------------------------------------------------------------------------------------
const HERE = dirname(fileURLToPath(import.meta.url));
const VIEWS = [
  ["afk-1-inside-to-the-portal", [2904, -3200, 2372], [3392, -3200, 2350]],
  ["afk-2-the-portal", [3210, -3150, 2362], [3392, -3200, 2350]],
  ["afk-3-inside-to-the-sign", [3300, -3200, 2380], [2880, -3200, 2410]],
  ["afk-4-benches", [3300, -3330, 2400], [2950, -3040, 2330]],
];
if (process.argv[1] && fileURLToPath(import.meta.url) === process.argv[1] && process.argv[2] === "views") {
  const bsp = M.readBsp(readFileSync(join(HERE, "out", "h9_tsrp_hive.bsp")));
  const game = join(HERE, "..", "..", "H9XASH");
  const out = join(HERE, "afk_previews");
  mkdirSync(out, { recursive: true });
  for (const [name, from, to] of VIEWS) {
    const img = M.drawMap(bsp, { from, to, width: 960, height: 600, brightness: 1.5, labels: false, folders: [join(game, "ts"), join(game, "valve")] });
    writeFileSync(join(out, `${name}.png`), K.png(img.width, img.height, img.rgba));
    console.log(`  ${join(out, `${name}.png`)}`);
  }
}
