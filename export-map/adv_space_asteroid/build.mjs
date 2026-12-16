// adv_space_asteroid, built with SMAK: the mining asteroid (plan.mjs has the plan).
//   node sources.mjs && python textures.py && node wad.mjs && node sky.mjs      once, or after a change to them
//   node build.mjs [--compile [--draft]] [--crystals]      out/adv_space_asteroid.map, and the .bsp (BSP2: docs/XASH_MAPPING_LIMITATIONS.txt)
//   node shots.mjs <set>                                   pictures of the compiled map
//   node build.mjs --mw [--compile [--draft]]              h9_mw_asteroid instead: the same surface without its buildings, the mine or the crystals,
//                                                          for Mech Warrior, the sides at the landing ground (south) and the mine head's clearing (north)
// --crystals draws the crystals to mine as brushes, for pictures; in the game they are the plugin's (ARP_H9Mining), placed by out/crystals.json.
import { heavyLock } from "../heavy.mjs";
import { existsSync, mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { GAME, M, NAME, OUT, REPO, S, SKY, VHLT, WADS } from "./lib.mjs";
import { B, boulder, clamp, cluster, decline, dice, field, grown, minus, room } from "./kit.mjs";
import * as P from "./plan.mjs";
import { SUN } from "./sky.mjs";
import { airlock, airIni } from "../airlock.mjs";
import { transporter, transportersIni } from "../transporter.mjs";
import { strikeEntities, liftButtons, placesIni, VAULT, SPICE } from "./strike.mjs";
const { box, prism, cylinder, arch, pointEntity, brushEntity, light, spotLight, sunLight } = S;
mkdirSync(OUT, { recursive: true });
const flags = process.argv.slice(2);
/** h9_mw_asteroid: the surface alone, for Mech Warrior (docs/GAME_MODES.txt). */
const MW = flags.includes("--mw"), MAP = MW ? "h9_mw_asteroid" : NAME;

// ---- textures ------------------------------------------------------------------------------------------------------------------------
const t = (name, scale = 1) => ({ name, scale });
const PLATE = t("Pared5d"), PANEL = t("wall_grey05"), DARK = t("rub-cover2"), GRATE = t("gratefloorcyber", 0.5), DIAMOND = t("flr_diamond"), CEIL = t("ceiling_panel1"), VENT = t("gratefloor");
const PAD = t("h9p_pad", 2), HAZARD = t("h9p_hazard"), PIPE = t("misc_pipes04"), COMP = t("pv_reacgen", 0.5), SCREEN = t("comp_screens03", 0.5), RUST = t("metal_rusty5eee"), BOARD = t("bldg_low1");
const FLOOD = "~h9p_flood", WARM = "~h9p_warm", STRIP = "~h9p_strip";
const IN = { wall: PLATE, floor: PANEL, ceiling: CEIL, roof: DARK }, MINE = { wall: BOARD, floor: t("flr_grey02"), ceiling: VENT, roof: DARK };
const WARMTH = [255, 206, 140], COLD = [196, 224, 255], ALERT = [255, 70, 40], GO = [90, 255, 130];

// ---- what is gathered -----------------------------------------------------------------------------------------------------------------
const world = [], detail = { surface: [], l1: [], l2: [], l3: [], built: [] }, ghost = [], AIR = { rooms: [], locks: [] }, ents = [], glass = [];
const add = (...l) => world.push(...l.flat(9)), prop = (...l) => detail.built.push(...l.flat(9)), ent = (...l) => ents.push(...l.flat(9));
/** Boxes that belong to rooms and shafts: a field's own walls and fillings leave them free. */
const OWNED = [];
/** What stands on the open ground, [x, y, reach]: for h9_mw_asteroid's waypoints (waypoints.mjs), so that no path runs through it. */
const OBSTACLES = [];
const roomAt = (inner, doors, tex) => { OWNED.push(grown(inner, 16)); add(room(inner, doors, tex)); };
const lamp = (at, color, brightness, keys = {}) => ent(light(at, { color, brightness, ...keys }));
const glow = (at, color, scale) => ent(pointEntity("env_sprite", at, { model: "sprites/glow04.spr", rendermode: 5, renderamt: 230, rendercolor: color, scale, spawnflags: 1, framerate: 10 }));
/** A lamp on a ceiling: its glass and its light. */
const ceilingLamp = (x, y, z, w = 48, d = 16, bright = 220, color = COLD) => {
  prop(B([x - w / 2, y - d / 2, z - 6, x + w / 2, y + d / 2, z], { top: DARK, sides: DARK, bottom: t(color === WARMTH ? WARM : FLOOD, 0.5) }));
  lamp([x, y, z - 18], color, bright);
};
/** A sign of the wad on a wall: a thin plate round the point given (its middle, its foot). way: the side it looks to (n, s, e, w). */
const sign = (name, [x, y, z], way, wide, high, px = 256, py = 64) => {
  const ns = way === "n" || way === "s", a = ns ? [x - wide / 2, y - 4, z] : [x - 4, y - wide / 2, z], b = ns ? [x + wide / 2, y + 4, z + high] : [x + 4, y + wide / 2, z + high];
  const face = S.fitted(name, [px, py], a, b, { whole: true }), looks = { n: (n) => n[1] > 0.9, s: (n) => n[1] < -0.9, e: (n) => n[0] > 0.9, w: (n) => n[0] < -0.9 }[way];
  prop(box(a, b, (n) => (looks(n) ? S.textureFor(face, n) : DARK)));
};
/** A door that slides away: for whoever comes (no name), or held shut by the game (targetname). */
const door = (b, way, keys = {}) => ent(brushEntity("func_door", [B(b, { sides: t("door_blast2", (b[5] - b[2]) / 128), top: HAZARD, bottom: HAZARD })],
  { angles: way === "up" ? [-90, 0, 0] : [0, { e: 0, n: 90, w: 180, s: 270 }[way], 0], speed: 260, lip: 6, wait: 3, movesnd: 2, stopsnd: 1, dmg: 0, ...keys }));
/** Two leaves that part, across x. */
const pairDoor = (x0, x1, y0, y1, z, h, keys = {}) => { const m = (x0 + x1) / 2; door([x0, y0, z, m, y1, z + h], "w", keys); door([m, y0, z, x1, y1, z + h], "e", keys); };
/** A bar from a to b (2D, along x or y) whose height runs from za to zb. */
function bar(a, b, za, zb, half, texture) {
  const alongX = Math.abs(b[0] - a[0]) > Math.abs(b[1] - a[1]), k = alongX ? 0 : 1, c = alongX ? a[1] : a[0];
  let [p, q, zp, zq] = [a[k], b[k], za, zb];
  if (p > q) [p, q, zp, zq] = [q, p, zq, zp];
  if (q - p < 1) return [];
  return [prism(alongX ? "y" : "x", [[p, zp - half], [q, zq - half], [q, zq + half], [p, zp + half]], c - half, c + half, texture)];
}
/** A leaning leg: a square at its foot and a smaller one at its head. */
function leg(a, b, h, texture) {
  const sq = (p, k) => [[-k, -k], [k, -k], [k, k], [-k, k]].map(([x, y]) => [p[0] + x, p[1] + y, p[2]]);
  return S.solid([...sq(a, h), ...sq(b, h * 0.6)], texture);
}
/** A lamp on a cable from the rock. */
function hang(x, y, ceiling, bright) {
  const z = ceiling - 60;
  prop(B([x - 1, y - 1, z, x + 1, y + 1, ceiling + 30], DARK), B([x - 12, y - 12, z - 10, x + 12, y + 12, z], { bottom: t(WARM, 0.375), sides: RUST, top: DARK }));
  lamp([x, y, z - 22], WARMTH, bright);
}

// ======================================== THE SURFACE =================================================================================
// what strike.mjs builds with
const HELP = { S, B, box, ent, prop, lamp, t, obstacles: OBSTACLES, textures: { door: "door_blast2", hazard: HAZARD, dark: DARK, screen: SCREEN } };
const r = dice(7);
// ---- the landing deck: four pads, their frames, numbers and boards, and the masts round them
{
  const D = P.DECK, pads = P.BAYS.map((b) => [b.x0, b.y0, -24, b.x1, b.y1, 0]);
  if (!MW) for (const b of minus([D[0], D[1], -24, D[2], D[3], 0], pads)) prop(B(b, { top: t("flr_grey02"), sides: HAZARD, bottom: "NULL" }));
  if (!MW) for (const b of P.BAYS) {
    const inward = b.x0 < 0, nx = inward ? b.x1 - 700 : b.x0 + 188, n = [nx, b.at[1] - 256, -24, nx + 512, b.at[1] + 256, 0];
    const inner = [b.x0 + 24, b.y0 + 24, -24, b.x1 - 24, b.y1 - 24, 0];
    for (const q of minus([b.x0, b.y0, -24, b.x1, b.y1, 0], [inner])) prop(B(q, { top: HAZARD, sides: "NULL", bottom: "NULL" }));
    for (const q of minus(inner, [n])) prop(B(q, { top: PAD, sides: "NULL", bottom: "NULL" }));
    prop(B(n, { top: { name: ["h9p_num1", "h9p_num2", "as_num3", "as_num4"][b.bay - 1], scale: 2, offset: [-n[0] / 2, n[4] / 2] }, sides: "NULL", bottom: "NULL" }));
    ent(pointEntity("info_h9_dock", b.at, { bay: b.bay, size: "2400 1056 706", maxclass: "L", targetname: `bay_${b.bay}` }));
    const sx = inward ? b.x1 + 96 : b.x0 - 96, sy = b.at[1];
    prop(cylinder("z", [sx, sy], 8, 0, 150, RUST, { sides: 8, snap: 1 }), B([sx - 8, sy - 100, 150, sx + 8, sy + 100, 252], DARK));
    for (const way of ["e", "w"]) sign(b.bay < 3 ? `~h9p_bay${b.bay}` : `~as_bay${b.bay}`, [sx + (way === "e" ? 11 : -11), sy, 154], way, 188, 94, 256, 128);
  }
  for (const x of [-2816, 0, 2816]) for (const y of [-3376, -4704, -6032]) {
    if (x === 0 && y === -3376) continue;
    OBSTACLES.push([x, y, 24]);
    prop(cylinder("z", [x, y], 20, MW ? -32 : 0, 40, DARK, { sides: 8, snap: 1 }), cylinder("z", [x, y], 9, 40, 560, RUST, { sides: 8, snap: 1 }), B([x - 60, y - 60, 560, x + 60, y + 60, 576], { top: DARK, sides: HAZARD, bottom: t(FLOOD, 1.875) }));
    ent(spotLight([x, y, 548], { color: COLD, brightness: 900, pitch: -90, cone: 82, inner: 30, _fade: 0.7 }));
    for (const s of x === 0 ? [-1, 1] : [x < 0 ? 1 : -1]) ent(spotLight([x + s * 40, y, 540], { color: COLD, brightness: 1300, at: [x + s * 900, y + (y < -5000 ? 420 : y > -4000 ? -420 : 0), 0], cone: 62, inner: 20, _fade: 0.6 }));
    glow([x, y, 590], ALERT, 0.6);
  }
}
// ---- Cinder Station
if (!MW) {
  const s = P.STATION, [hx0, hy0, , hx1, hy1, hh] = s.hall, [mx, my] = s.middle, R = s.eye;
  const sq = [mx - 420, my - 420, hh - 8, mx + 420, my + 420, hh + 24];
  const doorS = [-80, hy0 - 24, 0, 80, hy0 + 8, 128], doorN = [-80, hy1 - 8, 0, 80, hy1 + 24, 128], wayW = [hx0 - 24, my - 128, 0, hx0 + 8, my + 128, 160], wayE = [hx1 - 8, my - 128, 0, hx1 + 24, my + 128, 160];
  const outS = [-80, s.south[1] - 24, 0, 80, s.south[1] + 8, 128], outN = [-80, s.north[4] - 8, 0, 80, s.north[4] + 24, 128];
  roomAt(s.hall, [doorS, doorN, wayW, wayE, sq], IN);
  roomAt(s.west, [wayW], IN); roomAt(s.east, [wayE], IN);
  roomAt(s.south, [outS, doorS], IN); roomAt(s.north, [outN, doorN], IN);
  // the airlocks (../airlock.mjs, ARP_H9Air): each door shuts before the other opens, and the station keeps its air
  for (const [name, chamber, outer, inner] of [["station_south", s.south, s.south[1] - 8, hy0 - 8], ["station_north", s.north, s.north[4] + 8, hy1 + 8]]) {
    const lock = airlock({ name, axis: "y", outer, inner, across: [-80, 80], floor: 0, height: 128, chamber, look: { signs: { outer: "~as_vacuum", inner: "~as_air" } } });
    prop(lock.brushes); ent(lock.entities); AIR.locks.push(lock);
  }
  AIR.rooms.push(...[s.hall, s.west, s.east, wayW, wayE].map((b) => grown(b, 16)));
  AIR.rooms.push(...P.LOCKS.map((q) => grown(q.inside, 16))); // the mine's rooms with air: before each level, and behind each boss
  // the air: ducts along the hall under its roof, grilles low on its walls, and the hum of the plant
  for (const x of [hx0 + 28, hx1 - 28]) prop(cylinder("y", [x, hh - 40], 14, hy0 + 16, hy1 - 16, PIPE, { sides: 10, snap: 1 }));
  for (const x of [-300, 300]) for (const [y, way] of [[hy0, 1], [hy1, -1]]) prop(B([x - 36, Math.min(y, y + way * 4), 24, x + 36, Math.max(y, y + way * 4), 60], { sides: t("gratefloor", 0.25), top: DARK, bottom: DARK }));
  for (const [x, y] of [[-972, -2470], [972, -2780]]) prop(B([x - 4, y - 30, 150, x + 4, y + 30, 180], { sides: t("gratefloor", 0.25), top: DARK, bottom: DARK }));
  ent(pointEntity("ambient_generic", [0, my, 200], { message: "ambience/labdrone2.wav", health: 2, spawnflags: 4, pitch: 100 }));
  // the eye in the roof and its glass dome: the sky over the hall
  for (let k = 0; k < 4; k++) {
    const east = k === 0 || k === 3, north = k < 2;
    add(arch("z", { centre: [mx, my], radius: R, outer: { min: [east ? mx : mx - 420, north ? my : my - 420], max: [east ? mx + 420 : mx, north ? my + 420 : my] }, angles: [k * 90, k * 90 + 90], pieces: 6, snap: 1 }, hh, hh + 16, { top: DARK, bottom: CEIL, sides: HAZARD }));
  }
  glass.push(...M.dome([mx, my, hh + 17], R + 16, { rings: 4, segments: 24, thick: 6, texture: t("h9p_glass") }));
  for (let k = 0; k < 12; k++) { // its ribs: bent bars from the roof to the crown
    const a = (k * Math.PI) / 6, c = Math.cos(a), q = Math.sin(a), at = (rad, e, side) => [mx + c * rad * Math.cos(e) - q * side, my + q * rad * Math.cos(e) + c * side, hh + 16 + rad * Math.sin(e)];
    for (let i = 0; i < 5; i++) { const e0 = (i * Math.PI) / 2 / 5.6, e1 = ((i + 1) * Math.PI) / 2 / 5.6; prop(S.solid([e0, e1].flatMap((e) => [at(R + 8, e, -6), at(R + 8, e, 6), at(R + 26, e, -6), at(R + 26, e, 6)]), RUST)); }
  }
  prop(cylinder("z", [mx, my], 78, hh + 16 + R + 2, hh + 16 + R + 28, DARK, { sides: 12, snap: 1 }));
  // pillars, a lit band round the hall, lamps
  for (const x of [hx0 + 28, hx1 - 28]) for (const y of [hy0 + 28, my - 190, my + 190, hy1 - 28]) prop(B([x - 28, y - 28, 0, x + 28, y + 28, hh], { sides: BOARD, top: DARK, bottom: DARK }));
  for (const b of [[hx0, hy0 + 56, 200, hx0 + 10, hy1 - 56, 216], [hx1 - 10, hy0 + 56, 200, hx1, hy1 - 56, 216], [hx0 + 56, hy0, 200, hx1 - 56, hy0 + 10, 216], [hx0 + 56, hy1 - 10, 200, hx1 - 56, hy1, 216]]) prop(B(b, { top: DARK, bottom: t(STRIP), sides: t(STRIP) }));
  for (const x of [-330, 330]) for (const y of [my - 330, my, my + 330]) lamp([x, y, 190], COLD, 190);
  lamp([mx, my, 240], [255, 240, 220], 260);
  prop(cylinder("z", [mx, my], 150, 0, 2, { top: DIAMOND, sides: HAZARD, bottom: "NULL" }, { sides: 16, snap: 1 }));
  // west: the adventure gate, a ring of steel round a light
  {
    const gx = s.west[0] + 70, gy = my, ring = { east: RUST, west: RUST, sides: HAZARD, top: RUST, bottom: RUST };
    for (const a of [0, 90, 180, 270]) prop(arch("x", { centre: [gy, 80], radius: 72, outer: 100, angles: [a, a + 90], pieces: 5, snap: 1 }, gx - 14, gx + 14, ring));
    prop(B([gx - 44, gy - 120, 0, gx + 44, gy + 120, 6], { top: DIAMOND, sides: HAZARD, bottom: "NULL" }));
    ent(brushEntity("func_illusionary", [cylinder("x", [gy, 80], 73, gx - 1, gx + 1, t("~as_voidstone", 0.6), { sides: 20, snap: 1 })], { rendermode: 5, renderamt: 130 }));
    lamp([gx + 50, gy, 90], [180, 90, 255], 260);
    for (const y of [gy - 180, gy + 180]) ceilingLamp((s.west[0] + s.west[3]) / 2, y, s.west[5]);
  }
  // east: the Dock Master's counter, his screens and his stock
  {
    const ex = s.east[3];
    prop(B([ex - 150, my - 170, 0, ex - 110, my + 170, 42], { top: PANEL, sides: BOARD, bottom: "NULL" }), B([ex - 12, my - 128, 64, ex, my + 128, 128], { west: SCREEN, sides: DARK, top: DARK, bottom: DARK }));
    for (const y of [my - 226, my + 170]) prop(B([ex - 56, y, 0, ex, y + 56, 96], { sides: COMP, top: DARK, bottom: "NULL" }));
    for (const [x, y, w] of [[560, -2850, 64], [560, -2780, 48], [630, -2850, 48], [560, -2462, 64]]) prop(B([x, y, 0, x + w, y + w, w], t("geno_wall3_1", w / 256)));
    sign("~as_desk", [ex - 4, my, 138], "w", 192, 48); lamp([ex - 190, my, 150], WARMTH, 220);
    for (const y of [my - 180, my + 180]) ceilingLamp((s.east[0] + s.east[3]) / 2, y, s.east[5]);
  }
  for (const a of [s.south, s.north]) ceilingLamp(0, (a[1] + a[4]) / 2, a[5], 64, 24, 200, WARMTH);
  // over each airlock's outer door: standing on its roof, the face on the wall's outer face (the wall is 16 thick), not hung in the air before it
  sign("~as_station", [0, s.south[1] - 12, 160], "s", 224, 56); sign("~as_mine", [0, s.north[4] + 12, 160], "n", 224, 56);
  sign("~as_bays", [0, hy0 + 4, 138], "n", 176, 44); sign("~as_mine", [0, hy1 - 4, 138], "s", 176, 44);
  lamp([0, s.south[1] - 70, 130], COLD, 260); lamp([0, s.north[4] + 70, 130], WARMTH, 260);
  // tanks and an aerial beside it
  for (const [x, y, q] of [[-640, -3010, 92], [-850, -3000, 84], [640, -3010, 92]]) prop(cylinder("z", [x, y], q, -24, 190, RUST, { sides: 12, snap: 1 }), cylinder("z", [x, y], q * 0.7, 190, 214, DARK, { sides: 12, snap: 1 }));
  prop(cylinder("z", [760, -2280], 12, 0, 760, RUST, { sides: 8, snap: 1 }), B([730, -2310, -20, 790, -2250, 60], DARK)); glow([760, -2280, 770], ALERT, 0.8); lamp([760, -2280, 790], ALERT, 200);
}
// ---- stakes with a lamp along the ways
for (const road of P.ROADS) for (let i = 0; i + 1 < road.at.length; i++) {
  const [a, b] = [road.at[i], road.at[i + 1]], len = Math.hypot(b[0] - a[0], b[1] - a[1]), n = Math.max(1, Math.round(len / 460)), nx = -(b[1] - a[1]) / len, ny = (b[0] - a[0]) / len;
  for (let k = 0; k < n; k++) {
    const u = (k + 0.5) / n, side = (i + k) % 2 ? 1 : -1, x = Math.round(a[0] + (b[0] - a[0]) * u + nx * side * (road.half + 20)), y = Math.round(a[1] + (b[1] - a[1]) * u + ny * side * (road.half + 20)), z = Math.round(P.ground(x, y));
    if (Math.abs(x) < 1000 && y < -1980 && y > -3260) continue;
    OBSTACLES.push([x, y, 10]);
    prop(cylinder("z", [x, y], 4, z - 30, z + 92, RUST, { sides: 6, snap: 0 }), B([x - 8, y - 8, z + 92, x + 8, y + 8, z + 108], t(WARM, 0.25)));
    lamp([x, y, z + 122], WARMTH, 150);
  }
}
// ---- the mine head: a hall round the shaft, its headframe over it
if (!MW) {
  const H = P.HEAD, z = H.z, [x0, y0, x1, y1] = H.rect, sh = P.SHAFT.inside, high = 336, roof = z + high + 16;
  const gate = [-112, y0 - 8, z, 112, y0 + 24, z + 176], hole = [sh[0], sh[1], z - 32, sh[2], sh[3], z + 8];
  roomAt([x0 + 16, y0 + 16, z, x1 - 16, y1 - 16, z + high], [gate, hole], MINE);
  // the shaft under it, and its bottom's way out into the first room with air
  const shaft = [sh[0], sh[1], P.Z1, sh[2], sh[3], z - 16], out = [264, sh[1] - 40, P.Z1, 376, sh[1] + 8, P.Z1 + 128];
  OWNED.push(grown(shaft, 16)); add(room(shaft, [out, [sh[0] - 20, sh[1] - 20, z - 16, sh[2] + 20, sh[3] + 20, z + 8]], { wall: t("as_rock1"), floor: DIAMOND, ceiling: "NULL" }));
  // the stair down its walls: three flights of 25 steps and two landings
  const w = P.SHAFT.step, n = 25, rise = 16, [sx0, sy0, sx1, sy1] = sh, run = (sy1 - sy0 - 2 * w) / n, tread = { top: GRATE, sides: HAZARD, bottom: VENT };
  let top = z;
  const flight = (x, y, dx, dy) => { // from a corner, along x or y
    for (let k = 0; k < n; k++) {
      top -= rise;
      const a = k * run, b = (k + 1) * run, X = dx ? [x + dx * a, x + dx * b].sort((p, q) => p - q) : [x, x + w], Y = dy ? [y + dy * a, y + dy * b].sort((p, q) => p - q) : [y, y + w];
      prop(box([X[0], Y[0], top - 12], [X[1], Y[1], top], tread));
    }
  };
  const rail = (a, b, za, zb) => { // two bars and their posts
    for (const h of [20, 40]) prop(bar(a, b, za + h, zb + h, 3, RUST));
    for (let k = 0; k <= 4; k++) { const u = k / 4, x = a[0] + (b[0] - a[0]) * u, y = a[1] + (b[1] - a[1]) * u, q = za + (zb - za) * u; prop(box([x - 2, y - 2, q - 12], [x + 2, y + 2, q + 42], RUST)); }
  };
  let a = top;
  prop(box([sx0, sy0, z - 12], [sx0 + w, sy0 + w, z], tread)); rail([sx0 + w - 4, sy0 + 4], [sx0 + w - 4, sy0 + w], z, z);
  flight(sx0, sy0 + w, 0, 1); rail([sx0 + w - 4, sy0 + w], [sx0 + w - 4, sy1 - w], a, top);
  prop(box([sx0, sy1 - w, top - 12], [sx0 + w, sy1, top], tread));
  a = top; flight(sx0 + w, sy1 - w, 1, 0); rail([sx0 + w, sy1 - w + 4], [sx1 - w, sy1 - w + 4], a, top);
  prop(box([sx1 - w, sy1 - w, top - 12], [sx1, sy1, top], tread));
  a = top; flight(sx1 - w, sy1 - w, 0, -1); rail([sx1 - w + 4, sy1 - w], [sx1 - w + 4, sy0 + w], a, top);
  // the rail round the hole in the hall's floor, open at the head of the stair: its south-west corner, from the south
  rail([sx0 + w, sy0 - 6], [sx1, sy0 - 6], z, z); rail([sx1 + 6, sy0], [sx1 + 6, sy1], z, z); rail([sx0, sy1 + 6], [sx1, sy1 + 6], z, z); rail([sx0 - 6, sy0], [sx0 - 6, sy1], z, z);
  // the old cage, stuck near the bottom, and its cables
  const cg = P.Z1 + 150;
  for (const [x, y] of [[-40, 5064], [40, 5064], [-40, 5144], [40, 5144]]) prop(box([x - 2, y - 2, cg + 74], [x + 2, y + 2, z + high], DARK));
  prop(B([-90, 5014, cg, 90, 5194, cg + 10], { top: DIAMOND, bottom: VENT, sides: HAZARD }), B([-90, 5014, cg + 66, 90, 5194, cg + 74], { top: DARK, bottom: VENT, sides: HAZARD }));
  for (const [x, y] of [[-90, 5014], [82, 5014], [-90, 5186], [82, 5186]]) prop(B([x, y, cg + 10, x + 8, y + 8, cg + 66], RUST));
  for (const q of [0, 1, 2, 3, 4]) { const lz = z - 120 - q * 250; for (const x of [sx0 + 8, sx1 - 8]) { prop(B([x - 8, 5080, lz, x + 8, 5128, lz + 16], t(WARM, 0.75))); lamp([x + (x < 0 ? 30 : -30), 5104, lz + 4], WARMTH, 260); } }
  lamp([0, 5104, P.Z1 + 90], WARMTH, 260);
  for (const [x, y] of [[-440, 4664], [440, 4664], [-440, 5560], [440, 5560], [0, 4664], [0, 5560]]) ceilingLamp(x, y, z + high, 64, 24, 260, WARMTH);
  lamp([0, 5104, z + 240], COLD, 320);
  // outside: the headframe and its wheel
  const tip = roof + 760, cy = 5100;
  for (const x of [-300, 300]) for (const y of [-300, 300]) prop(leg([x, cy + y, roof], [x * 0.3, cy + y * 0.3, tip], 16, RUST));
  for (const k of [0.3, 0.6]) {
    const h = Math.round(300 * (1 - 0.7 * k)), q = Math.round(roof + (tip - roof) * k);
    for (const s of [-1, 1]) prop(B([-h - 10, cy + s * h - 10, q, h + 10, cy + s * h + 10, q + 20], RUST), B([s * h - 10, cy - h + 10, q, s * h + 10, cy + h - 10, q + 20], RUST));
  }
  prop(B([-130, cy - 130, tip, 130, cy + 130, tip + 20], { top: DARK, bottom: VENT, sides: HAZARD }), cylinder("x", [cy, tip + 130], 16, -60, 60, DARK, { sides: 8, snap: 1 }));
  for (const a0 of [0, 90, 180, 270]) prop(arch("x", { centre: [cy, tip + 130], radius: 84, outer: 104, angles: [a0, a0 + 90], pieces: 4, snap: 1 }, -10, 10, RUST));
  prop(B([-4, cy - 90, tip + 126, 4, cy + 90, tip + 134], DARK), B([-4, cy - 4, tip + 40, 4, cy + 4, tip + 220], DARK));
  for (const x of [-60, 44]) prop(B([x, cy - 16, tip + 20, x + 16, cy + 16, tip + 150], DARK));
  glow([0, cy, tip + 250], ALERT, 1.2); lamp([0, cy, tip + 270], ALERT, 400);
  sign("~as_mine", [0, y0 - 4, z + 196], "s", 384, 96);
  for (const x of [-190, 190]) { prop(B([x - 24, y0 - 20, z + 150, x + 24, y0, z + 166], { bottom: t(WARM, 0.75), sides: DARK, top: DARK })); lamp([x, y0 - 50, z + 130], WARMTH, 340); }
  ent(spotLight([0, y0 - 30, z + high], { color: WARMTH, brightness: 900, at: [0, 4150, z], cone: 60, inner: 20, _fade: 0.8 }));
  pairDoor(-112, 112, y0 + 2, y0 + 14, z, 176);
  for (const q of minus([x0, y0, P.SURFACE.zlo, x1, y1, z - 16], OWNED)) add(B(q, "NULL"));
}
// ---- the lifts: a shaft each, its head on the surface, the platform (a door that rides up) at its foot
if (!MW) for (const L of P.LIFTS) {
  const [x0, y0, x1, y1] = L.cell, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, inner = [x0 + 16, y0 + 16, L.low, x1 - 16, y1 - 16, L.top + 208], roof = L.top + 224;
  const way = { e: (z) => [x1 - 24, cy - 64, z, x1 + 24, cy + 64, z + 144], s: (z) => [cx - 64, y0 - 24, z, cx + 64, y0 + 24, z + 144] };
  L.doors = [way[L.bottomSide](L.low), way[L.topSide](L.top)];
  roomAt(inner, L.doors, { wall: BOARD, floor: DIAMOND, ceiling: VENT, roof: DARK });
  // the platform waits at the head of the shaft, so nobody steps into an empty shaft from the surface. A button rides it down: in the shaft at its
  // head, or in the room with air at its foot (which calls it); it waits 5 seconds at the foot and comes back up. The buttons are dead until the
  // level's boss is dead (their master, strike.mjs). Its travel is its own height (8) less the lip: down to 2 over the shaft's floor
  const travel = L.top - L.low - 2;
  ent(brushEntity("func_door", [box([inner[0] + 2, inner[1] + 2, L.top - 8], [inner[3] - 2, inner[4] - 2, L.top], { top: DIAMOND, sides: HAZARD, bottom: VENT })], { targetname: `lift_${L.n}`, angles: [90, 0, 0], speed: 480, lip: 8 - travel, wait: 5, dmg: 0, movesnd: 3, stopsnd: 1 }));
  liftButtons(HELP, L, L.cell);
  for (let z = L.low + 170; z < L.top + 100; z += 420) lamp([cx, cy, z], WARMTH, 200);
  prop(B([x0 - 20, y0 - 20, roof, x1 + 20, y1 + 20, roof + 18], { top: DARK, sides: HAZARD, bottom: DARK }));
  for (const x of [x0 - 16, x1]) for (const y of [y0 - 16, y1]) prop(B([x, y, L.top - 60, x + 16, y + 16, roof], RUST));
  prop(cylinder("z", [cx, cy], 8, roof + 18, roof + 300, RUST, { sides: 6, snap: 1 })); lamp([cx, cy, roof + 320], GO, 260); glow([cx, cy, roof + 306], GO, 0.8);
  sign("~as_lift", L.topSide === "e" ? [x1 + 4, cy, L.top + 152] : [cx, y0 - 4, L.top + 152], L.topSide, 160, 40);
  lamp(L.topSide === "e" ? [x1 + 60, cy, L.top + 120] : [cx, y0 - 60, L.top + 120], [150, 255, 180], 220);
}
// ---- the ground itself, and the sky round it
{
  const G = P.SURFACE, E = P.EDGE, top = P.SKY_TOP, low = G.zlo;
  detail.surface.push(...field({ ...G, x0: -E, y0: -E, x1: E, y1: E, zhi: top, floor: P.ground, ceiling: null, skip: MW ? [] : [P.HEAD.rect, ...P.LIFTS.map((l) => l.cell)], slope: 0.83, tex: { ground: "as_dust", rock: "as_cliff", scale: 4 } }).detail);
  for (const b of minus([-E - 16, -E - 16, low - 16, E + 16, E + 16, low], OWNED)) add(B(b, "NULL"));
  for (const b of [[-E - 16, -E - 16, top, E + 16, E + 16, top + 16], [-E - 16, -E - 16, low, -E, E + 16, top], [E, -E - 16, low, E + 16, E + 16, top], [-E, -E - 16, low, E, -E, top], [-E, E, low, E, E + 16, top]]) add(B(b, "sky"));
  // nobody climbs over the rim: walls along its crest, eight sides as it has
  for (const [i, j] of [[1, 1], [1, -1], [-1, 1], [-1, -1]]) { const a = 2600, b = 7608, p = [[b, a], [a, b], [a - 16, b], [b, a - 16]].map(([x, y]) => [i * x, j * y]); add(prism("z", i * j > 0 ? p : p.reverse(), low, top, "clip")); }
  for (const b of [[-7616, -7616, low, -7600, 7616, top], [7600, -7616, low, 7616, 7616, top], [-7600, -7616, low, 7600, -7600, top], [-7600, 7600, low, 7600, 7616, top]]) add(B(b, "clip"));
  // boulders: not on flat ground or a way, nor on a steep slope or close to another (pockets a player slides into and cannot leave)
  const stones = [];
  const toRoad = (q, x, y) => Math.min(...q.at.slice(1).map((a, i) => { const b = q.at[i], dx = a[0] - b[0], dy = a[1] - b[1], u = clamp(((x - b[0]) * dx + (y - b[1]) * dy) / (dx * dx + dy * dy)); return Math.hypot(x - b[0] - u * dx, y - b[1] - u * dy); }));
  const free = (x, y, d) => !(Math.abs(x) < 3200 + d && y < -1700 + d && y > -6400 - d) && P.ROADS.every((q) => toRoad(q, x, y) > q.half + d) && !(Math.abs(x) < 800 + d && y > 3900 && y < 5900) && P.LIFTS.every((l) => Math.hypot(x - l.cell[0] - 128, y - l.cell[1] - 128) > 420 + d);
  for (let k = 0, n = 0; k < 2400 && n < 330; k++) {
    const x = r(-7100, 7100), y = r(-6900, 7100), size = k % 9 === 0 ? r(150, 300) : r(26, 110);
    const steep = Math.hypot(P.ground(x + size, y) - P.ground(x - size, y), P.ground(x, y + size) - P.ground(x, y - size)) / (2 * size);
    if (!free(x, y, size + 40) || steep > 0.45 || stones.some((s) => Math.hypot(s[0] - x, s[1] - y) < (s[2] + size) * 1.3 + 80)) continue;
    stones.push([x, y, size]);
    OBSTACLES.push([x, y, size]);
    n++; detail.surface.push(boulder([x, y, P.ground(x, y)], size, r, { name: "as_cliff", scale: size > 120 ? 2 : 1, align: "auto" }));
  }
}

// ======================================== THE MINE ====================================================================================
const exits = {
  p1: [[264, 4680, P.Z1, 376, 4728, P.Z1 + 128], [-80, 4216, P.Z1, 80, 4248, P.Z1 + 144]], p2: [[-80, 1128, P.Z1, 80, 1160, P.Z1 + 144], [744, 560, P.Z1, 776, 720, P.Z1 + 144]],
  p3: [[2968, 560, P.Z2, 3000, 720, P.Z2 + 144], [3152, 248, P.Z2, 3312, 280, P.Z2 + 144]], p4: [[-2896, 248, P.Z2, -2736, 280, P.Z2 + 144], [-2584, 560, P.Z2, -2552, 720, P.Z2 + 144]],
  p5: [[440, 560, P.Z3, 472, 720, P.Z3 + 144], [688, 1000, P.Z3, 848, 1032, P.Z3 + 144]], p6: [[1840, 6264, P.Z3, 2000, 6296, P.Z3 + 144], VAULT.door],
};
if (!MW) for (const q of P.LOCKS) {
  roomAt(q.inside, [...exits[q.id], ...P.LIFTS.flatMap((l) => l.doors)], IN);
  const [x0, y0, z, x1, y1, h] = q.inside, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
  for (const y of y1 - y0 > 420 ? [y0 + (y1 - y0) * 0.25, y0 + (y1 - y0) * 0.75] : [cy]) ceilingLamp(cx, y, h, 64, 24, 260);
  for (const x of [x0 + 12, x1 - 12]) prop(B([x - 12, y0, h - 40, x + 12, y1, h - 12], { sides: PIPE, top: DARK, bottom: PIPE }));
}
// the Spice vault, off p6 behind the Tube Queen (strike.mjs): a store room of the old mine, its door the one from p6
if (!MW) {
  const [x0, y0, z, x1, y1, h] = VAULT.inside;
  roomAt(VAULT.inside, [VAULT.door], MINE);
  for (const x of [x0 + 128, x1 - 128]) ceilingLamp(x, (y0 + y1) / 2, h, 64, 24, 180, WARMTH);
  for (const [x, y, w] of [[x1 - 72, y0 + 8, 56], [x1 - 72, y1 - 64, 56], [x1 - 136, y1 - 56, 48]]) prop(B([x, y, z, x + w, y + w, z + w], t("geno_wall3_1", w / 256)));
  sign("~as_mine", [x0 + 4, (y0 + y1) / 2, z + 150], "e", 160, 40);
}
if (!MW) for (const d of P.DECLINES) {
  add(decline(d.x0, d.z0, d.x1, d.z1, d.y[0], d.y[1], d.h, { wall: t("as_rock1"), floor: t("as_floor1"), ceiling: t("as_rock1") }));
  const cy = (d.y[0] + d.y[1]) / 2, up = (x) => d.z0 + ((x - d.x0) * (d.z1 - d.z0)) / (d.x1 - d.x0);
  for (const y of [cy - 34, cy + 34]) prop(bar([d.x0, y], [d.x1, y], d.z0 + 7, d.z1 + 7, 3, RUST));
  for (let x = d.x0 + 40; x < d.x1 - 20; x += 64) prop(prism("y", [[x, up(x) - 4], [x + 14, up(x + 14) - 4], [x + 14, up(x + 14) + 4], [x, up(x) + 4]], cy - 56, cy + 56, DARK));
  for (let x = d.x0 + 180; x < d.x1 - 60; x += 370) { // frames that hold the rock, a lamp on each
    const z = Math.round(up(x)), q = z + d.h;
    prop(B([x - 10, d.y[0], z - 14, x + 10, d.y[0] + 16, q + 10], BOARD), B([x - 10, d.y[1] - 16, z - 14, x + 10, d.y[1], q + 10], BOARD), B([x - 10, d.y[0] + 16, q - 22, x + 10, d.y[1] - 16, q + 10], BOARD), B([x - 14, cy - 20, q - 30, x + 14, cy + 20, q - 22], t(WARM, 0.5)));
    lamp([x, cy, q - 44], WARMTH, 260);
  }
}
const TINT = { quartz: [225, 235, 255], azurite: [60, 140, 255], verdite: [50, 255, 130], aurite: [255, 180, 50], pyrope: [255, 50, 40], voidstone: [170, 70, 255] };
const LAMPS = { l1: 205, l2: 125, l3: 170 };
if (!MW) for (const L of P.LEVELS) {
  const box6 = [L.x0, L.y0, L.zlo, L.x1, L.y1, L.zhi], made = field({ ...L, slope: 0.78 }), arena = P.ARENAS.find((a) => a.id === "a" + L.id[1]);
  detail[L.id].push(...made.detail);
  for (const b of made.fill) add(B(b, "NULL"));
  for (const s of L.skip) for (const b of minus([s[0], s[1], L.zlo, s[2], s[3], L.zhi], OWNED)) add(B(b, t(L.tex.rock)));
  for (const w of minus(grown(box6, 16), [box6, ...OWNED])) add(B(w, t(L.tex.rock))); // the level's own walls, 16 thick round its box
  // the gates of its arena: a wall of steel across a tunnel, with a way through it
  for (const [x, y, z] of arena.gates) {
    const side = Math.sign(x - arena.at[0]), hole = [x - 32, y - 96, z - 40, x + 32, y + 96, z + 176];
    for (const b of minus([x - 16, y - 360, z - 110, x + 16, y + 360, z + 420], [hole])) add(B(b, BOARD));
    prop(B([x - 30, y - 124, z - 30, x + 30, y - 96, z + 204], HAZARD), B([x - 30, y + 96, z - 30, x + 30, y + 124, z + 204], HAZARD), B([x - 30, y - 96, z + 176, x + 30, y + 96, z + 204], HAZARD), B([x - 30, y - 96, z - 40, x + 30, y + 96, z + 4], { top: DIAMOND, sides: HAZARD, bottom: "NULL" }));
    lamp([x + side * 70, y, z + 170], ALERT, 200);
  }
  // lamps along the tunnels, and in the chambers
  const left = (x, y) => L.skip.some((s) => x > s[0] && x < s[2] && y > s[1] && y < s[3]);
  for (const p of L.parts) {
    if (p.at) {
      const n = p.arena ? 0 : p.r > 450 ? 3 : 1;
      for (let k = 0; k < n; k++) { const a = k * 2.1 + 0.4, q = n > 1 ? p.r * 0.5 : 0, x = Math.round(p.at[0] + Math.cos(a) * q), y = Math.round(p.at[1] + Math.sin(a) * q); hang(x, y, Math.round(L.ceiling(x, y)), LAMPS[L.id] * p.h / 260); }
      continue;
    }
    const n = Math.max(1, Math.round(Math.hypot(p.to[0] - p.from[0], p.to[1] - p.from[1]) / 620));
    for (let k = 0; k < n; k++) {
      const u = (k + 0.5) / n, x = Math.round(p.from[0] + (p.to[0] - p.from[0]) * u), y = Math.round(p.from[1] + (p.to[1] - p.from[1]) * u), q = L.look(x, y);
      if (q.inside > 110 && !left(x, y)) hang(x, y, Math.round(q.g), LAMPS[L.id] * p.h / 240);
    }
  }
}
// ---- the arenas' own light, the bridges, and the great crystals of the heart
if (!MW) {
  const L = Object.fromEntries(P.LEVELS.map((l) => [l.id, l]));
  const post = (l, x, y, color, bright, tex, size) => { const z = Math.round(l.floor(x, y)); prop(cylinder("z", [x, y], 7, z - 20, z + 170, RUST, { sides: 6, snap: 1 }), B([x - 14, y - 14, z + 170, x + 14, y + 14, z + 190], t(tex, size))); lamp([x, y, z + 206], color, bright); };
  for (let k = 0; k < 8; k++) { const a = (k * Math.PI) / 4 + 0.39; post(L.l1, Math.round(Math.cos(a) * 560), Math.round(1990 + Math.sin(a) * 560), WARMTH, 300, WARM, 0.5); }
  for (let k = 0; k < 7; k++) { const a = (k * 2 * Math.PI) / 7; post(L.l2, Math.round(-2816 + Math.cos(a) * 620), Math.round(-1100 + Math.sin(a) * 620), k % 2 ? ALERT : [255, 160, 110], 340, FLOOD, 0.4375); }
  for (const x of [2450, 1850, 700, -300]) for (const y of [-1680, -520]) post(L.l2, x, y, [255, 170, 120], 250, WARM, 0.5);
  for (const [x, half, w] of P.BRIDGES) {
    const y0 = P.CHASM.y - half, y1 = P.CHASM.y + half, z = P.Z2 + 10;
    prop(B([x - w / 2, y0, z - 12, x + w / 2, y1, z], { top: GRATE, bottom: VENT, sides: HAZARD }));
    for (const s of [-1, 1]) {
      const q = x + s * (w / 2 - 4);
      for (const h of [22, 44]) prop(B([q - 3, y0, z + h - 3, q + 3, y1, z + h + 3], RUST));
      for (let y = y0; y <= y1; y += 104) prop(B([q - 3, y - 3, z, q + 3, y + 3, z + 47], RUST));
      prop(B([q - 6, y0, z - 40, q + 6, y1, z - 12], RUST));
    }
    for (const y of [y0 + 110, y1 - 110]) prop(B([x - 8, y - 8, P.Z2 - P.CHASM.deep - 60, x + 8, y + 8, z - 12], RUST));
    lamp([x, P.CHASM.y, z + 130], WARMTH, 300);
  }
  const great = [[-900, 3500, 420, "voidstone"], [900, 3550, 380, "voidstone"], [-1150, 5550, 460, "pyrope"], [1250, 4950, 360, "pyrope"], [-300, 6000, 520, "voidstone"], [480, 5980, 440, "voidstone"], [-1350, 4150, 320, "aurite"], [1300, 4150, 320, "aurite"],
    [-1850, 2650, 300, "pyrope"], [2500, 2600, 300, "aurite"], [-3150, 3700, 280, "voidstone"], [3200, 3700, 280, "pyrope"], [60, 2705, 260, "voidstone"], [1000, 1850, 220, "aurite"]];
  const q = dice(77);
  const stand = (l, [x, y, size, kind]) => {
    const z = Math.round(l.floor(x, y)), over = Math.min(z + size * 1.5, l.ceiling(x, y) - 40);
    // bullets meet its facets; a body meets one plain box in its foot (its many slopes would each cost planes for three sizes of body)
    ghost.push(...cluster([x, y, z], size, q, { name: `~as_${kind}`, scale: size / 220, align: "auto" }));
    add(B([x - size * 0.2, y - size * 0.2, z - 8, x + size * 0.2, y + size * 0.2, z + size * 0.9].map(Math.round), "clip"));
    lamp([x, y, Math.round(over)], TINT[kind], 520, { _fade: 0.7 });
    for (const s of [-1, 1]) { const px = Math.round(x + s * size * 0.6), py = Math.round(y + (y > 4650 ? -size : size) * 0.6), c = l.look(px, py); if (c.g - c.f > 120) lamp([px, py, Math.round(c.f) + 64], TINT[kind], 240); }
  };
  for (const g of great) stand(L.l3, g);
  for (const g of [[-1250, -1080, 240, "verdite"], [-300, -1120, 300, "verdite"], [700, -1080, 320, "aurite"], [1900, -1110, 240, "verdite"]]) stand(L.l2, g); // in the chasm: its light from below
}

// ---- the fights: monsters, bosses, checkpoints, chests (strike.mjs, msscript's strike)
const FIGHTS = MW ? null : strikeEntities(HELP);
if (FIGHTS) console.log(`  fights: surface ${FIGHTS.surface} placed, level 1 ${FIGHTS.l1}, level 2 ${FIGHTS.l2}, level 3 ${FIGHTS.l3} before the difficulty (${FIGHTS.spawns} groups)`);

// ---- the way out from the bottom: a transporter by the Tube Queen to the gate (../transporter.mjs, ARP_H9Transporter)
const PADS = [];
if (!MW) {
  const s = P.STATION, at = [450, 5100, Math.round(P.LEVELS[2].floor(450, 5100))];
  // in the gate's room, in two rows before the gate and looking at it
  const to = [-770, -690].flatMap((x) => [-2730, -2660, -2590, -2520].map((y) => [x, y, s.west[2], 180]));
  const pad = transporter({ name: "mine", at, face: "n", to, title: "Cinder Station, by the gate", hold: 3 });
  prop(pad.brushes); ent(pad.entities); PADS.push(pad);
}

// ======================================== THE CRYSTALS AND THE ORE TO MINE ============================================================
// Their places, for the plugin: at the foot of a wall, never on a way, spread out. Each crystal has a little light of its own colour in the map.
const spots = [], ores = [];
if (!MW) {
  const q = dice(1234);
  const put = (zone, kind, x, y, z) => spots.push({ zone, kind, at: [Math.round(x), Math.round(y), Math.round(z)], yaw: Math.round(q(0, 360)) });
  const apart = (x, y, zone, d) => spots.every((s) => s.zone !== zone || Math.hypot(s.at[0] - x, s.at[1] - y) > d);
  for (const [kind, many] of P.CRYSTALS.surface) for (let n = 0, k = 0; n < many && k < 6000; k++) {
    const x = q(-6400, 6400), y = q(-1700, 6600), z = P.ground(x, y), slope = Math.hypot(P.ground(x + 60, y) - P.ground(x - 60, y), P.ground(x, y + 60) - P.ground(x, y - 60)) / 120;
    if (slope > 0.5 || !apart(x, y, "surface", 420) || P.ROADS.some((w) => w.at.some((a) => Math.hypot(a[0] - x, a[1] - y) < 330)) || (Math.abs(x) < 900 && y > 3900 && y < 5900) || P.LIFTS.some((l) => Math.hypot(x - l.cell[0] - 128, y - l.cell[1] - 128) < 420)) continue;
    if (kind === "azurite" && Math.hypot(x, y - 1500) < 2300) continue;
    put("surface", kind, x, y, z); n++;
  }
  for (const L of P.LEVELS) for (const [kind, many] of P.CRYSTALS[L.id]) for (let n = 0, k = 0; n < many && k < 60000; k++) {
    const x = q(L.x0 + 100, L.x1 - 100), y = q(L.y0 + 100, L.y1 - 100), c = L.look(x, y);
    if (c.inside < 70 || c.inside > 190 || c.g - c.f < 110 || L.skip.some((s) => x > s[0] - 60 && x < s[2] + 60 && y > s[1] - 60 && y < s[3] + 60)) continue;
    const slope = Math.hypot(L.floor(x + 24, y) - L.floor(x - 24, y), L.floor(x, y + 24) - L.floor(x, y - 24)) / 48;
    if (slope > 0.75 || !apart(x, y, L.id, 260)) continue;
    put(L.id, kind, x, y, c.f); n++;
  }
  writeFileSync(join(OUT, "crystals.json"), JSON.stringify(spots, null, 1));
  // ---- the ore: after the crystals, with dice of its own, so that not one crystal moves. The same rules (the foot of a wall below, off the ways above), and clear of
  // every crystal and Spice node. No light of its own in the map: dull rock, and the map was compiled before it (the beam's light shows it)
  // Coal came after the metals: it is placed in a second round with dice of its own (4322), so that the metals stay where they were
  let qo = dice(4321);
  const clear = (x, y, zone, d, dc) => ores.every((s) => s.zone !== zone || Math.hypot(s.at[0] - x, s.at[1] - y) > d) && spots.every((s) => s.zone !== zone || Math.hypot(s.at[0] - x, s.at[1] - y) > dc)
    && (zone !== "l3" || SPICE.every((s) => Math.hypot(s.at[0] - x, s.at[1] - y) > 400));
  const dig = (zone, kind, x, y, z) => ores.push({ zone, kind, at: [Math.round(x), Math.round(y), Math.round(z)], yaw: Math.round(qo(0, 360)) });
  for (const round of [(kind) => kind !== "coal", (kind) => kind === "coal"]) {
  if (round("coal")) qo = dice(4322);
  for (const [kind, many] of P.ORES.surface.filter(([kind]) => round(kind))) for (let n = 0, k = 0; n < many && k < 20000; k++) {
    const x = qo(-6400, 6400), y = qo(-1700, 6600), z = P.ground(x, y), slope = Math.hypot(P.ground(x + 60, y) - P.ground(x - 60, y), P.ground(x, y + 60) - P.ground(x, y - 60)) / 120;
    if (slope > 0.5 || !clear(x, y, "surface", 360, 300) || P.ROADS.some((w) => w.at.some((a) => Math.hypot(a[0] - x, a[1] - y) < 330)) || (Math.abs(x) < 900 && y > 3900 && y < 5900) || P.LIFTS.some((l) => Math.hypot(x - l.cell[0] - 128, y - l.cell[1] - 128) < 420)) continue;
    dig("surface", kind, x, y, z); n++;
  }
  for (const L of P.LEVELS) for (const [kind, many] of P.ORES[L.id].filter(([kind]) => round(kind))) for (let n = 0, k = 0; n < many && k < 60000; k++) {
    const x = qo(L.x0 + 100, L.x1 - 100), y = qo(L.y0 + 100, L.y1 - 100), c = L.look(x, y);
    if (c.inside < 70 || c.inside > 190 || c.g - c.f < 110 || L.skip.some((s) => x > s[0] - 60 && x < s[2] + 60 && y > s[1] - 60 && y < s[3] + 60)) continue;
    const slope = Math.hypot(L.floor(x + 24, y) - L.floor(x - 24, y), L.floor(x, y + 24) - L.floor(x, y - 24)) / 48;
    if (slope > 0.75 || !clear(x, y, L.id, 240, 200)) continue;
    dig(L.id, kind, x, y, c.f); n++;
  }
  }
  for (const [zone, list] of Object.entries(P.ORES)) for (const [kind, many] of list) { const got = ores.filter((s) => s.zone === zone && s.kind === kind).length; if (got < many) console.log(`  ore: only ${got} of ${many} ${kind} on ${zone}`); }
  writeFileSync(join(OUT, "ores.json"), JSON.stringify(ores, null, 1));
  // the places for ARP_H9Mining, in the agreed format (strike.mjs placesIni), into the game's configs as well (H9XASH, H9ApolloRP/base)
  const places = placesIni({ crystals: spots, spice: SPICE, ores, made: "export-map/adv_space_asteroid/build.mjs" });
  writeFileSync(join(OUT, "crystals.ini"), places);
  for (const base of [join(GAME, "ts"), join(REPO, "H9ApolloRP/base")]) {
    const dir = join(base, "addons/amxmodx/configs/arp/maps", NAME);
    if (existsSync(dir)) writeFileSync(join(dir, "crystals.ini"), places);
  }
  writeFileSync(join(OUT, "transporters.ini"), transportersIni({ map: NAME, transporters: PADS, made: "export-map/adv_space_asteroid/build.mjs" }));
  writeFileSync(join(OUT, "air.ini"), airIni({ map: NAME, rooms: AIR.rooms, locks: AIR.locks, made: "export-map/adv_space_asteroid/build.mjs" }));
  for (const s of spots) lamp([s.at[0], s.at[1], s.at[2] + 46], TINT[s.kind], s.zone === "surface" ? 70 : 110);
  if (flags.includes("--crystals")) for (const s of spots) ghost.push(...cluster(s.at, 46, q, { name: `~as_${s.kind}`, scale: 0.4, align: "auto" }));
}

// ======================================== THE FILE ====================================================================================
ent(sunLight([0, -4700, 1200], { color: [255, 246, 232], brightness: 95, yaw: SUN.yaw - 180, pitch: -SUN.pitch, _diffuse_light: [40, 46, 70, 16] }));
ent(S.textureLights([0, -2600, 250], { "~h9p_flood": [214, 232, 255, 900], "~h9p_warm": [255, 200, 130, 700], "~h9p_strip": [120, 210, 255, 260] }));
if (!MW) ent(S.playerStart([-640, -2624, 2], 0), [[-640, -2700], [-640, -2548], [-700, -2780], [-700, -2468], [-580, -2780], [-580, -2468]].map(([x, y]) => S.playerStart([x, y, 2], 0, "info_player_deathmatch")));
// h9_mw_asteroid's sides: 16 each, 128 apart, on the flat landing ground (1, facing north) and the mine head's clearing (2, facing south), the crater between
const SIDES = [{ team: 1, at: [0, -5370], yaw: 90 }, { team: 2, at: [0, 4880], yaw: 270 }];
const spawns = MW ? SIDES.flatMap(({ team, at: [cx, cy], yaw }) => [-1.5, -0.5, 0.5, 1.5].flatMap((i) => [-1.5, -0.5, 0.5, 1.5].map((j) => {
  const x = cx + i * 128, y = cy + j * 128;
  return { team, at: [x, y, Math.round(P.ground(x, y))], yaw };
}))) : [];
if (MW) {
  ent(S.playerStart([spawns[0].at[0], spawns[0].at[1], spawns[0].at[2] + 2], spawns[0].yaw));
  for (const { team, at, yaw } of spawns) ent(S.playerStart([at[0], at[1], at[2] + 2], yaw, `info_player_team${team}`), S.playerStart([at[0], at[1], at[2] + 2], yaw, "info_player_deathmatch"));
  // ts_matchmode's spawns (z the origin, 37 over the ground), the map's settings for h9_autoconfig, and what a player without the sky is sent
  writeFileSync(join(OUT, `tsm_spawns_${MAP}.cfg`), [`// ts_matchmode spawn points for ${MAP} -- written by export-map/adv_space_asteroid/build.mjs --mw`, "// tsm_spawn <team> <x> <y> <z> <pitch> <yaw> <tier>",
    ...spawns.map(({ team, at, yaw }) => `tsm_spawn ${team} ${at[0].toFixed(2)} ${at[1].toFixed(2)} ${(at[2] + 37).toFixed(2)} 0.00 ${yaw.toFixed(2)} 0`), ""].join("\r\n"));
  mkdirSync(join(OUT, "mapconfigs"), { recursive: true });
  writeFileSync(join(OUT, "mapconfigs", `${MAP}.cfg`), [`// h9_autoconfig map config for ${MAP}: Mech Warrior.`,
    "// The Mech Warrior mode takes the map by its name (h9_mw_): the asteroid's surface without its buildings, the sides at the landing ground (south) and the",
    "// mine head's clearing (north), 10,000 units apart with the crater between them, and a round long enough to cross it.", "// ts_matchmode.cfg sets these back on the next map.", "",
    `echo "[h9_autoconfig] ${MAP}.cfg applied"`, "", "tsm_respawns 1", "tsm_roundtime 600", "",
    "// the asteroid's half gravity, as on adv_space_asteroid out of the air (there per player; here for the whole map). game.cfg sets 800 back on the next map.",
    "sv_gravity 400", "",
    "// Mechs alone (the owner, 2026-12-15): no Officer and no Combat Engineer. ts_mechwarrior.cfg sets both back on the next map.",
    "tsm_mw_officers 0", "tsm_mw_engineer 0", "",
    "// Half the mutants that come are of the strongest kinds (addons\\msscript\\mutants\\strong.ini). game.cfg sets 0 back on the next map.",
    "msscript_mutants_strong 50", ""].join("\r\n"));
  writeFileSync(join(OUT, `${MAP}.obstacles.json`), JSON.stringify(OBSTACLES));
  writeFileSync(join(OUT, `${MAP}.res`), [`// ${MAP}: sent with the map to a player who joins without it`, ...["rt", "lf", "bk", "ft", "up", "dn"].map((side) => `gfx/env/${SKY}${side}.tga`), ""].join("\r\n"));
}
for (const list of Object.values(detail)) if (list.length) ents.push(brushEntity("func_detail", list, {}));
if (ghost.length) ents.push(brushEntity("func_detail", ghost, { zhlt_noclip: 1 }));
// the dome's glass in eight slices: one entity over it all would touch more leaves than the engine keeps of one (48)
const slices = Array.from({ length: 8 }, () => []);
for (const b of glass) { const c = S.shapeOf(b), x = (c.min[0] + c.max[0]) / 2 - P.STATION.middle[0], y = (c.min[1] + c.max[1]) / 2 - P.STATION.middle[1]; slices[Math.floor(((Math.atan2(y, x) / Math.PI + 2) % 2) * 4) % 8].push(b); }
for (const s of slices) if (s.length) ents.push(brushEntity("func_wall", s, { rendermode: 2, renderamt: 46 }));
const map = { worldspawn: { wad: WADS.join(";"), skyname: SKY, MaxRange: 24000, message: MW ? "The asteroid -- Mech Warrior" : "The asteroid: Cinder Station" }, brushes: world, entities: ents };
const file = join(OUT, `${MAP}.map`);
writeFileSync(file, S.writeMap(map));
const total = world.length + ents.reduce((n, e) => n + (e.brushes?.length ?? 0), 0);
console.log(`${MAP}.map: ${total} brushes (${world.length} world; ${Object.entries(detail).map(([k, v]) => `${k} ${v.length}`).join(", ")}), ${ents.length} entities, ${spots.length} crystals, ${ores.length} ores`);
const plan = M.checkPlan(map, { range: 32768 });
for (const e of (plan.errors ?? []).slice(0, 12)) console.log(`  PLAN ERROR ${e}`);
for (const w of (plan.warnings ?? []).slice(0, 8)) console.log(`  plan warn  ${w}`);
if (flags.includes("--compile")) {
  const draft = flags.includes("--draft"), hour = 3600000;
  heavyLock(`${MAP} compile`);                  // one heavy job at a time (../heavy.mjs)
  const res = M.compileMap(file, {
    wads: WADS, wadinclude: ["h9asteroid", "h9port", "paradise_missing"], out: join(OUT, `${MAP}.bsp`), compilers: { folder: VHLT }, engine: "xash", format: "bsp2", threads: 6, fast: draft,
    args: { hlrad: draft ? [] : ["-chop", "128", "-texchop", "64", "-bounce", "4"] }, timeout: { hlcsg: hour, hlbsp: hour, hlvis: 2 * hour, hlrad: 3 * hour }, log: join(OUT, MW ? `compile-${MAP}.log` : "compile.log"),
  });
  for (const l of res.logs) console.log(`  ${l.tool}: ${l.code} in ${l.seconds.toFixed(0)} s`);
  for (const e of res.errors) console.log(`  ERROR ${e}`);
  for (const w of res.warnings.slice(0, 14)) console.log(`  warn  ${w.slice(0, 300)}`);
  if (res.leak) console.log(`  LEAK from ${JSON.stringify(res.leak.entity)} at ${JSON.stringify(res.leak.at)} near ${JSON.stringify(res.leak.nearest)}`);
  console.log(`  ${Object.entries(res.limits ?? {}).map(([k, v]) => `${k} ${v.used}/${v.most}`).join(", ")}`);
  console.log(res.bsp ? `  ${res.bsp}` : "  NO .bsp");
  process.exit(res.bsp ? 0 : 1);
}
