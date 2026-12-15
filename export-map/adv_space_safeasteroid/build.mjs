// adv_space_safeasteroid, built with SMAK: the safe asteroid, Stonehaven Station (plan.mjs has the plan).
//   python textures.py && node wad.mjs && node sky.mjs      once, or after a change to them
//   node build.mjs [--compile [--draft]] [--crystals]      out/adv_space_safeasteroid.map, and the .bsp (BSP2: docs/XASH_MAPPING_LIMITATIONS.txt)
// It writes as well: out/crystals.ini (the crystals and ore to mine; the build copies it into configs/arp/maps/adv_space_safeasteroid of H9XASH and
// apollo-rp/base) and out/tsrp_roamspots_adv_space_safeasteroid.cfg (the patrols' and citizens' spots; copied into H9XASH's configs/, as the hive's).
// --crystals draws the crystals and ore as brushes, for pictures; in the game they are the plugin's (ARP_H9Mining).
import { heavyLock } from "../heavy.mjs";
import { existsSync, mkdirSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { GAME, M, NAME, OUT, REPO, S, SKY, VHLT, WADS } from "./lib.mjs";
import { B, boulder, clamp, cluster, dice, field, grown, minus, room } from "../adv_space_asteroid/kit.mjs";
import * as P from "./plan.mjs";
import { SUN } from "./sky.mjs";
const { box, prism, cylinder, arch, pointEntity, brushEntity, light, spotLight, sunLight } = S;
mkdirSync(OUT, { recursive: true });
const flags = process.argv.slice(2);
const MADE = "export-map/adv_space_safeasteroid/build.mjs";

// ---- textures ------------------------------------------------------------------------------------------------------------------------
const t = (name, scale = 1) => ({ name, scale });
const PLATE = t("Pared5d"), PANEL = t("wall_grey05"), DARK = t("rub-cover2"), GRATE = t("gratefloorcyber", 0.5), DIAMOND = t("flr_diamond"), CEIL = t("ceiling_panel1"), VENT = t("gratefloor");
const PAD = t("h9p_pad", 2), HAZARD = t("h9p_hazard"), PIPE = t("misc_pipes04"), COMP = t("pv_reacgen", 0.5), SCREEN = t("comp_screens03", 0.5), RUST = t("metal_rusty5eee"), BOARD = t("bldg_low1");
const DECK = t("flr_grey02"), ROCK = t("as_rock1", 2), ROCKS = t("as_rock1", 1), CRATE = (w) => t("geno_wall3_1", w / 256), GLASS = t("h9p_glass");
const FLOOD = "~h9p_flood", WARM = "~h9p_warm", STRIP = "~h9p_strip";
const IN = { wall: PLATE, floor: PANEL, ceiling: CEIL, roof: DARK }, WORK = { wall: BOARD, floor: DECK, ceiling: VENT, roof: DARK };
const WARMTH = [255, 206, 140], COLD = [196, 224, 255], ALERT = [255, 70, 40], GO = [90, 255, 130], MED = [170, 255, 210];

// ---- what is gathered -----------------------------------------------------------------------------------------------------------------
const world = [], detail = { built: [], rock: [], cleft: [] }, ghost = [], ents = [], glass = [];
const add = (...l) => world.push(...l.flat(9)), prop = (...l) => detail.built.push(...l.flat(9)), ent = (...l) => ents.push(...l.flat(9));
/** Boxes that belong to rooms, shafts and the cleft: the rock's own walls and fillings leave them free. */
const OWNED = [];
const doorsOf = (room) => P.DOORS.filter(([, joins]) => joins.includes(room)).map(([b]) => b);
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
/** A sign on the inner face of a room's wall, over a point of it: way is the side the face looks to. */
const wallSign = (name, roomBox, side, along, z, wide = 192, high = 48) => {
  const [x0, y0, , x1, y1] = roomBox;
  const at = { w: [x0 + 4, along, z, "e"], e: [x1 - 4, along, z, "w"], s: [along, y0 + 4, z, "n"], n: [along, y1 - 4, z, "s"] }[side];
  sign(name, [at[0], at[1], at[2]], at[3], wide, high);
};
/** A bar from a to b (2D, along x or y) whose height runs from za to zb. */
function bar(a, b, za, zb, half, texture) {
  const alongX = Math.abs(b[0] - a[0]) > Math.abs(b[1] - a[1]), k = alongX ? 0 : 1, c = alongX ? a[1] : a[0];
  let [p, q, zp, zq] = [a[k], b[k], za, zb];
  if (p > q) [p, q, zp, zq] = [q, p, zq, zp];
  if (q - p < 1) return [];
  return [prism(alongX ? "y" : "x", [[p, zp - half], [q, zq - half], [q, zq + half], [p, zp + half]], c - half, c + half, texture)];
}
/** A work lamp on a cable from the rock. */
function hang(x, y, top, bright, color = WARMTH) {
  const z = top - 60;
  prop(B([x - 1, y - 1, z, x + 1, y + 1, top + 30], DARK), B([x - 12, y - 12, z - 10, x + 12, y + 12, z], { bottom: t(WARM, 0.375), sides: RUST, top: DARK }));
  lamp([x, y, z - 22], color, bright);
}
const roomAt = (name, tex, extra = []) => {
  const inner = P.ROOMS[name];
  OWNED.push(grown(inner, 16), ...doorsOf(name));
  add(room(inner, [...doorsOf(name), ...extra], tex));
  return inner;
};
const mid = (b) => [(b[0] + b[3]) / 2, (b[1] + b[4]) / 2];

// ======================================== THE HANGAR ==================================================================================
{
  const H = P.HANGAR.inner, [hx0, hy0, , hx1, hy1, top] = H, SKYZ = P.HANGAR.sky;
  // the roof's openings: over each pad, from the side wall to the pad's inner edge, so the gate's panels slide straight into the wall
  const holes = P.BAYS.map((b) => (b.out === "w" ? [hx0, b.y0, b.x1] : [b.x0, b.y0, hx1]).concat()).map(([a, y0, c], k) => ({ bay: P.BAYS[k], x0: Math.min(a, c), x1: Math.max(a, c), y0: P.BAYS[k].y0, y1: P.BAYS[k].y1 }));
  const floorBox = [hx0 - 16, hy0 - 16, -16, hx1 + 16, hy1 + 16, 0];
  OWNED.push(grown(H, 16));
  add(room(H, [...doorsOf("hangar"), floorBox, ...holes.map((h) => [h.x0, h.y0, top - 8, h.x1, h.y1, top + 24])], { wall: ROCK, floor: DECK, ceiling: CEIL, roof: DARK }));
  // the floor: the deck, and the pads in it with their hazard rims and numbers
  const pads = P.BAYS.map((b) => [b.x0, b.y0, -16, b.x1, b.y1, 0]);
  for (const q of minus(floorBox, pads)) add(B(q, { top: DECK, sides: "NULL", bottom: "NULL" }));
  for (const b of P.BAYS) {
    const inner = [b.x0 + 24, b.y0 + 24, -16, b.x1 - 24, b.y1 - 24, 0], west = b.out === "w", nx = west ? b.x1 - 700 : b.x0 + 188, n = [nx, b.at[1] - 256, -16, nx + 512, b.at[1] + 256, 0];
    for (const q of minus([b.x0, b.y0, -16, b.x1, b.y1, 0], [inner])) add(B(q, { top: HAZARD, sides: "NULL", bottom: "NULL" }));
    for (const q of minus(inner, [n])) add(B(q, { top: PAD, sides: "NULL", bottom: "NULL" }));
    add(B(n, { top: { name: ["h9p_num1", "h9p_num2", "as_num3", "as_num4"][b.bay - 1], scale: 2, offset: [-n[0] / 2, n[4] / 2] }, sides: "NULL", bottom: "NULL" }));
    ent(pointEntity("info_h9_dock", b.at, { bay: b.bay, size: "2400 1056 706", maxclass: "L", targetname: `bay_${b.bay}`, gate: b.gate }));
    // a mast between the pad and the walk, its board with the bay's number both ways
    const sx = west ? -260 : 260, sy = b.at[1];
    prop(cylinder("z", [sx, sy], 8, 0, 150, RUST, { sides: 8, snap: 1 }), B([sx - 8, sy - 100, 150, sx + 8, sy + 100, 252], DARK));
    for (const way of ["e", "w"]) sign(b.bay < 3 ? `~h9p_bay${b.bay}` : `~as_bay${b.bay}`, [sx + (way === "e" ? 11 : -11), sy, 154], way, 188, 94, 256, 128);
  }
  // over each opening: the shaft up through the rock to the sky, and in it the forcefield that keeps the air in
  for (const h of holes) {
    const s = [h.x0, h.y0, top + 16, h.x1, h.y1, SKYZ];
    OWNED.push(grown(s, 16));
    for (const w of [[h.x0 - 16, h.y0 - 16, top + 16, h.x0, h.y1 + 16, SKYZ], [h.x1, h.y0 - 16, top + 16, h.x1 + 16, h.y1 + 16, SKYZ], [h.x0, h.y0 - 16, top + 16, h.x1, h.y0, SKYZ], [h.x0, h.y1, top + 16, h.x1, h.y1 + 16, SKYZ]]) add(B(w, ROCK));
    add(B([h.x0 - 16, h.y0 - 16, SKYZ, h.x1 + 16, h.y1 + 16, SKYZ + 16], "sky"));
    // the field: no body (a ship and the game's look for the sky pass through it), drawn added to what is behind it, its four pictures in turn
    ent(brushEntity("func_illusionary", [B([h.x0, h.y0, P.HANGAR.field, h.x1, h.y1, P.HANGAR.field + 2], { top: t("+0sa_field", 2), bottom: t("+0sa_field", 2), sides: "NULL" })], { rendermode: 5, renderamt: 150, rendercolor: [0, 0, 0] }));
    lamp([(h.x0 + h.x1) / 2, (h.y0 + h.y1) / 2, P.HANGAR.field - 40], [90, 170, 255], 160);
    // the gate: four panels that slide under one another into the side wall (the hive's starport, starport.mjs), the outermost the highest
    const out = h.bay.out === "w", len = (h.x1 - h.x0) / 4, lap = 14, G = P.GATE, RIB = RUST;
    for (let i = 0; i < 4; i++) {
      // i 0 is at the wall; each reaches `lap` under the one before it
      const a = out ? Math.round(h.x0 + len * i) - (i ? lap : 0) : Math.round(h.x1 - len * (i + 1)), b = out ? Math.round(h.x0 + len * (i + 1)) : Math.round(h.x1 - len * i) + (i ? lap : 0);
      const high = G.high - G.step * i, low = high - G.thick, plate = high - 4, y0 = h.y0 + 1, y1 = h.y1 - 1, F = 26;
      const parts = [box([a, y0, plate], [b, y1, high], { top: DARK, bottom: CEIL, sides: HAZARD })];
      const rim = (p, q, wears, z = low) => parts.push(box([...p, z], [...q, plate], wears));
      const lead = out ? b : a, seen0 = out ? a + (i ? lap : 0) : a, seen1 = out ? b : b - (i ? lap : 0);
      rim([lead - (out ? F : 0), y0], [lead + (out ? 0 : F), y1], HAZARD);
      rim([seen0, y0], [seen1, y0 + F], RIB); rim([seen0, y1 - F], [seen1, y1], RIB);
      for (let q = 1; q < 3; q++) rim([seen0 + F, Math.round(y0 + ((y1 - y0) * q) / 3) - 10], [seen1 - F, Math.round(y0 + ((y1 - y0) * q) / 3) + 10], RUST, low + 2);
      const way = out ? b - h.x0 + 1 : h.x1 - a + 1; // until its leading edge is in the wall
      ent(brushEntity("func_door", parts, { targetname: h.bay.gate, angles: out ? "0 180 0" : "0 0 0", spawnflags: "32", speed: (way / G.seconds).toFixed(2), lip: String(b - a - way), wait: "-1", dmg: "0", movesnd: "0", stopsnd: "0", rendercolor: "0 0 0", _minlight: "0.1" }));
    }
    // the opening's frame on the ceiling, lit under, on the three sides that are not the wall
    const fr = (q) => prop(B(q, { top: DARK, bottom: t(STRIP), sides: HAZARD }));
    fr([h.x0, h.y0 - 24, top - 14, h.x1, h.y0, top]); fr([h.x0, h.y1, top - 14, h.x1, h.y1 + 24, top]);
    fr(out ? [h.x1, h.y0 - 24, top - 14, h.x1 + 24, h.y1 + 24, top] : [h.x0 - 24, h.y0 - 24, top - 14, h.x0, h.y1 + 24, top]);
  }
  // the rock it is cut from: ribs left standing along the walls, and rubble at their feet, clear of the pads, the doors and the walk
  const r = dice(17), doorsN = doorsOf("hangar"), clearN = (x) => doorsN.every((d) => x < d[0] - 140 || x > d[3] + 140);
  for (let x = hx0 + 320; x < hx1 - 200; x += 640) for (const [y, s] of [[hy1, -1], [hy0, 1]]) {
    if (s < 0 && !clearN(x)) continue;
    const d = 40 + Math.round(r(0, 3)) * 8, w = 96 + Math.round(r(0, 4)) * 16;
    prop(B([x - w / 2, Math.min(y, y + s * d), 0, x + w / 2, Math.max(y, y + s * d), top], ROCKS));
  }
  for (let y = hy0 + 280; y < hy1 - 200; y += 560) for (const [x, s] of [[hx0, 1], [hx1, -1]]) {
    const d = 40 + Math.round(r(0, 3)) * 8, w = 96 + Math.round(r(0, 4)) * 16;
    prop(B([Math.min(x, x + s * d), y - w / 2, 0, Math.max(x, x + s * d), y + w / 2, top], ROCKS));
  }
  for (let k = 0, n = 0; k < 400 && n < 46; k++) {
    const side = Math.floor(r(0, 4)), along = r(0, 1), size = r(30, 80);
    const x = side < 2 ? hx0 + 200 + along * (hx1 - hx0 - 400) : side === 2 ? hx0 + size * 0.8 : hx1 - size * 0.8, y = side === 0 ? hy1 - size * 0.8 : side === 1 ? hy0 + size * 0.8 : hy0 + 200 + along * (hy1 - hy0 - 400);
    if (side === 0 && !clearN(x)) continue;
    n++; prop(boulder([Math.round(x), Math.round(y), 0], Math.round(size), r, { name: "as_rock1", scale: 1, align: "auto" }));
  }
  // beams across the roof where no ship rises: along the walk and between the rows, on posts by the walls
  prop(B([-352, hy0, top - 40, 352, hy1, top], { top: DARK, bottom: DARK, sides: HAZARD }), B([hx0, -3296, top - 40, hx1, -3168, top], { top: DARK, bottom: DARK, sides: HAZARD }));
  for (const x of [-320, 320]) for (const y of [hy0, -3232, hy1]) prop(cylinder("z", [x, Math.min(Math.max(y, hy0 + 20), hy1 - 20)], 18, 0, top - 40, RUST, { sides: 10, snap: 1 }));
  // light: floods on the beams over the walk, spots on the walls aimed at the pads, the sun down the shafts
  for (const y of [-4400, -3900, -3232, -2560, -2100]) { ceilingLamp(0, y, top - 40, 96, 32, 0); ent(spotLight([0, y, top - 64], { color: COLD, brightness: 700, pitch: -90, cone: 70, inner: 30, _fade: 0.8 })); }
  for (const b of P.BAYS) {
    const wx = b.out === "w" ? hx0 + 24 : hx1 - 24;
    for (const y of [b.y0 + 260, b.y1 - 260]) {
      prop(B([Math.min(wx, wx + (b.out === "w" ? -24 : 24)), y - 30, 620, Math.max(wx, wx + (b.out === "w" ? -24 : 24)), y + 30, 650], { top: DARK, bottom: DARK, sides: t(FLOOD, 0.5) }));
      ent(spotLight([wx + (b.out === "w" ? 30 : -30), y, 630], { color: COLD, brightness: 900, at: [b.at[0], y, 0], cone: 60, inner: 25, _fade: 0.7 }));
    }
    glow([b.out === "w" ? -260 : 260, b.at[1], 262], ALERT, 0.4);
  }
  // a walk down the middle, lit along its edges
  for (const x of [-344, 336]) prop(B([x, hy0 + 40, 0, x + 8, hy1 - 40, 2], { top: t(STRIP), sides: DARK, bottom: "NULL" }));
  wallSign("~sa_station", H, "n", 0, 200, 288, 72); wallSign("~sa_storage", H, "n", 608, 196, 192, 48); wallSign("~sa_security", H, "n", -640, 164, 192, 48);
  lamp([0, hy1 - 80, 180], WARMTH, 240); lamp([608, hy1 - 80, 180], WARMTH, 200); lamp([-640, hy1 - 80, 160], ALERT, 160);
  ent(pointEntity("ambient_generic", [0, -3232, 600], { message: "ambience/labdrone2.wav", health: 3, spawnflags: 4, pitch: 90 }));
}

// ======================================== STONEHAVEN STATION ============================================================================
const R = P.ROOMS;
{
  // the link from the hangar, a short hall with the hangar's blast frame
  const L = roomAt("link", IN);
  for (const y of [L[1] + 80, L[4] - 80]) ceilingLamp(0, y, L[5], 64, 24, 200);
  for (const x of [L[0] + 12, L[3] - 12]) prop(B([x - 12, L[1], L[5] - 40, x + 12, L[4], L[5] - 12], { sides: PIPE, top: DARK, bottom: PIPE }));
  // the concourse: pillars, a lit band, ducts, the signs over each way out
  const C = roomAt("concourse", IN), [cx0, cy0, , cx1, cy1, ch] = C;
  for (const x of [cx0 + 28, cx1 - 28]) for (const y of [cy0 + 28, -1168, -776, -300, cy1 - 28]) prop(B([x - 28, y - 28, 0, x + 28, y + 28, ch], { sides: BOARD, top: DARK, bottom: DARK }));
  for (const b of [[cx0, cy0 + 56, 230, cx0 + 10, cy1 - 56, 246], [cx1 - 10, cy0 + 56, 230, cx1, cy1 - 56, 246]]) prop(B(b, { top: DARK, bottom: t(STRIP), sides: t(STRIP) }));
  for (const x of [cx0 + 70, cx1 - 70]) prop(cylinder("y", [x, ch - 30], 14, cy0 + 16, cy1 - 16, PIPE, { sides: 10, snap: 1 }));
  for (const y of [-1450, -1100, -750, -400]) for (const x of [-220, 220]) ceilingLamp(x, y, ch, 64, 24, 210);
  prop(cylinder("z", [0, -864], 150, 0, 2, { top: DIAMOND, sides: HAZARD, bottom: "NULL" }, { sides: 16, snap: 1 }));
  for (const y of [-1200, -520]) prop(B([-40, y - 90, 0, 40, y + 90, 18], { top: DARK, sides: RUST, bottom: "NULL" }), B([-36, y - 86, 18, 36, y + 86, 22], { top: t("flr_grey02"), sides: DARK, bottom: DARK })); // benches
  wallSign("~sa_hangar", C, "s", 0, 196); wallSign("~sa_canteen", C, "n", 0, 206);
  wallSign("~as_desk", C, "e", -1344, 180); wallSign("~sa_security", C, "e", -592, 164);
  wallSign("~sa_medbay", C, "w", -592, 164); wallSign(P.GALLERIES[0].sign, C, "w", -976, 180); wallSign(P.GALLERIES[1].sign, C, "e", -976, 180);
  ent(pointEntity("ambient_generic", [0, -864, 220], { message: "ambience/labdrone2.wav", health: 2, spawnflags: 4, pitch: 100 }));

  // the gate room: the adventure gate, a ring of steel round a light (no sign: the ring and its light say what it is)
  {
    const G = roomAt("gate", IN), [gx0, gy0, , gx1, gy1, gh] = G, gx = P.GATE_SPOT.ring, gy = (gy0 + gy1) / 2, ring = { east: RUST, west: RUST, sides: HAZARD, top: RUST, bottom: RUST };
    for (const a of [0, 90, 180, 270]) prop(arch("x", { centre: [gy, 80], radius: 72, outer: 100, angles: [a, a + 90], pieces: 5, snap: 1 }, gx - 14, gx + 14, ring));
    prop(B([gx - 44, gy - 120, 0, gx + 44, gy + 120, 6], { top: DIAMOND, sides: HAZARD, bottom: "NULL" }));
    ent(brushEntity("func_illusionary", [cylinder("x", [gy, 80], 73, gx - 1, gx + 1, t("~as_voidstone", 0.6), { sides: 20, snap: 1 })], { rendermode: 5, renderamt: 130 }));
    lamp([gx + 50, gy, 90], [180, 90, 255], 260);
    for (const y of [gy0 + 100, gy1 - 100]) ceilingLamp((gx0 + gx1) / 2 + 60, y, gh);
    for (const y of [gy0 + 12, gy1 - 12]) prop(B([gx0 + 120, y - 12, gh - 40, gx1 - 20, y + 12, gh - 12], { sides: PIPE, top: DARK, bottom: PIPE }));
  }
  // the Dock Master's office: his counter, his screens, his stock (ports.ini: he stands at 1155 -1360, facing the room)
  {
    const D = roomAt("dock", IN), [dx0, dy0, , ex, dy1, dh] = D, my = (dy0 + dy1) / 2;
    prop(B([ex - 150, my - 170, 0, ex - 110, my + 170, 42], { top: PANEL, sides: BOARD, bottom: "NULL" }), B([ex - 12, my - 128, 64, ex, my + 128, 128], { west: SCREEN, sides: DARK, top: DARK, bottom: DARK }));
    for (const y of [my - 226, my + 170]) prop(B([ex - 56, y, 0, ex, y + 56, 96], { sides: COMP, top: DARK, bottom: "NULL" }));
    for (const [x, y, w] of [[dx0 + 40, dy0 + 20, 64], [dx0 + 40, dy0 + 90, 48], [dx0 + 110, dy0 + 20, 48]]) prop(B([x, y, 0, x + w, y + w, w], CRATE(w)));
    lamp([ex - 190, my, 150], WARMTH, 220);
    for (const y of [my - 160, my + 160]) ceilingLamp((dx0 + ex) / 2, y, dh);
  }
  // the med bay: four beds along the west wall, a cabinet, the doctor's desk (npcs.ini)
  {
    const Mb = roomAt("med", { ...IN, floor: t("flr_diamond") }), [mx0, my0, , mx1, my1, mh] = Mb;
    for (let k = 0; k < 4; k++) {
      const y = my0 + 40 + k * 112;
      prop(B([mx0 + 8, y, 0, mx0 + 104, y + 64, 26], { top: t("wall_grey05"), sides: RUST, bottom: "NULL" }), B([mx0 + 8, y, 26, mx0 + 104, y + 64, 32], { top: t("ceiling_panel1"), sides: DARK, bottom: DARK }), B([mx0, y, 32, mx0 + 8, y + 64, 70], DARK));
    }
    prop(B([mx1 - 200, my1 - 40, 0, mx1 - 60, my1, 110], { south: COMP, sides: DARK, top: DARK, bottom: "NULL" }));
    prop(B([mx0 + 210, my1 - 170, 0, mx0 + 250, my1 - 50, 40], { top: PANEL, sides: BOARD, bottom: "NULL" }));
    for (const y of [my0 + 130, my1 - 130]) ceilingLamp((mx0 + mx1) / 2, y, mh, 64, 24, 230, COLD);
    lamp([mx0 + 300, (my0 + my1) / 2, 120], MED, 160);
  }
  // the MSR security office: desks with screens, lockers, the red light of the watch
  {
    const So = roomAt("security", IN), [sx0, sy0, , sx1, sy1, sh] = So;
    for (const y of [sy0 + 90, sy0 + 290]) prop(B([sx1 - 220, y, 0, sx1 - 120, y + 120, 34], { top: PANEL, sides: DARK, bottom: "NULL" }), B([sx1 - 12, y - 10, 56, sx1, y + 130, 120], { west: SCREEN, sides: DARK, top: DARK, bottom: DARK }));
    for (let x = sx0 + 120; x < sx1 - 280; x += 52) prop(B([x, sy1 - 40, 0, x + 48, sy1, 112], { south: t("metal_rusty5eee"), sides: DARK, top: DARK, bottom: "NULL" }));
    for (const y of [sy0 + 130, sy1 - 130]) ceilingLamp((sx0 + sx1) / 2, y, sh, 64, 24, 210);
    lamp([sx0 + 60, (sy0 + sy1) / 2, 160], ALERT, 120);
  }
  // the canteen: the counter along its east wall (the cook, npcs.ini), tables, and the great window on the cleft and the planet
  {
    const Ca = roomAt("canteen", { ...IN, floor: t("flr_grey02") }, [P.WINDOW.hole]), [ax0, ay0, , ax1, ay1, ah] = Ca;
    prop(B([ax1 - 130, ay0 + 120, 0, ax1 - 90, ay1 - 140, 42], { top: PANEL, sides: BOARD, bottom: "NULL" }), B([ax1 - 40, ay0 + 120, 0, ax1, ay1 - 140, 90], { west: COMP, sides: DARK, top: DARK, bottom: "NULL" }));
    for (const [x, y] of [[-380, 40], [-140, 40], [100, 40], [-380, 300], [-140, 300], [100, 300]]) {
      prop(cylinder("z", [x, y], 6, 0, 30, RUST, { sides: 6, snap: 1 }), B([x - 40, y - 40, 30, x + 40, y + 40, 34], { top: PANEL, sides: DARK, bottom: DARK }));
      for (const s of [-1, 1]) prop(B([x - 34, y + s * 62 - 12, 0, x + 34, y + s * 62 + 12, 18], { top: DARK, sides: RUST, bottom: "NULL" }));
    }
    for (const x of [-300, 0, 300]) for (const y of [60, 330]) ceilingLamp(x, y, ah, 48, 16, 170, WARMTH);
    // the window's frame and its glass (a func_wall: the glass does not seal, the cleft has its own sky)
    const [wx0, , wz0, wx1, , wz1] = P.WINDOW.hole;
    for (const q of [[wx0 - 16, ay1 - 12, wz0 - 16, wx1 + 16, ay1, wz0], [wx0 - 16, ay1 - 12, wz1, wx1 + 16, ay1, wz1 + 16], [wx0 - 16, ay1 - 12, wz0, wx0, ay1, wz1], [wx1, ay1 - 12, wz0, wx1 + 16, ay1, wz1]]) prop(B(q, { sides: HAZARD, top: DARK, bottom: DARK }));
    for (let x = wx0 + 224; x < wx1; x += 224) prop(B([x - 6, ay1 + 22, wz0, x + 6, ay1 + 34, wz1], RUST));
    glass.push(B(P.WINDOW.glass, (n) => (Math.abs(n[1]) > 0.9 ? GLASS : "NULL")));
    wallSign(P.GALLERIES[2].sign, Ca, "w", 288, 190);
  }
  // storage and loading, off the hangar: crates in stacks, a shelf, the floor striped (no trader here: what is mined is sold at the hive)
  {
    const St = roomAt("storage", WORK), [tx0, ty0, , tx1, ty1, th] = St;
    const q = dice(5);
    for (const [x, y] of [[tx0 + 20, ty1 - 80], [tx0 + 100, ty1 - 80], [tx1 - 260, ty1 - 80], [tx1 - 180, ty1 - 80], [tx1 - 80, ty1 - 160], [tx1 - 80, ty0 + 40]]) {
      const w = 56 + Math.round(q(0, 2)) * 8; prop(B([x, y, 0, x + w, y + w, w], CRATE(w)));
      if (q() > 0.4) { const v = w - 16; prop(B([x + 8, y + 8, w, x + 8 + v, y + 8 + v, w + v], CRATE(v))); }
    }
    prop(B([tx0 + 200, ty1 - 40, 0, tx0 + 440, ty1, 8], DARK), B([tx0 + 200, ty1 - 40, 80, tx0 + 440, ty1, 88], DARK), B([tx0 + 200, ty1 - 40, 0, tx0 + 208, ty1, 160], RUST), B([tx0 + 432, ty1 - 40, 0, tx0 + 440, ty1, 160], RUST));
    for (const x of [tx0 + 200, (tx0 + tx1) / 2, tx1 - 200]) ceilingLamp(x, (ty0 + ty1) / 2, th, 64, 24, 200, WARMTH);
  }
  // the barracks: bunks in two tiers, lockers
  {
    const Bk = roomAt("barracks", IN), [bx0, by0, , bx1, by1, bh] = Bk;
    for (let k = 0; k < 5; k++) {
      const x = bx0 + 40 + k * 120;
      for (const z of [16, 96]) prop(B([x, by1 - 90, z, x + 80, by1 - 4, z + 10], { top: t("wall_grey05"), sides: RUST, bottom: DARK }));
      for (const dx of [0, 76]) prop(B([x + dx, by1 - 8, 0, x + dx + 4, by1 - 4, 160], RUST));
    }
    for (let y = by0 + 40; y < by1 - 120; y += 52) prop(B([bx0, y, 0, bx0 + 40, y + 48, 112], { east: t("metal_rusty5eee"), sides: DARK, top: DARK, bottom: "NULL" }));
    for (const x of [bx0 + 200, bx1 - 200]) ceilingLamp(x, (by0 + by1) / 2, bh, 64, 24, 180);
  }
  // the passages to the galleries: a steel frame at the rock, a lamp, the rock's breath
  for (const [name, g] of [["pass1", P.GALLERIES[0]], ["pass2", P.GALLERIES[1]], ["pass3", P.GALLERIES[2]]]) {
    const Pq = roomAt(name, WORK), [px0, py0, , px1, py1, ph] = Pq, west = px0 < 0, fx = west ? px0 : px1 - 32;
    prop(B([fx, py0, 0, fx + 32, py0 + 16, ph], HAZARD), B([fx, py1 - 16, 0, fx + 32, py1, ph], HAZARD), B([fx, py0, ph - 16, fx + 32, py1, ph], HAZARD));
    for (const x of [px0 + 160, (px0 + px1) / 2, px1 - 160]) ceilingLamp(x, (py0 + py1) / 2, ph, 48, 16, 170, WARMTH);
    lamp([west ? px0 - 90 : px1 + 90, (py0 + py1) / 2, 120], g.lamp, 220);
  }
}

// ======================================== THE ROCK AND THE GALLERIES ==================================================================
{
  const Rk = P.ROCK, box6 = [Rk.x0, Rk.y0, Rk.zlo, Rk.x1, Rk.y1, Rk.zhi];
  const cleftOwned = [P.CLEFT.rect[0] - 16, P.CLEFT.rect[1], P.CLEFT.zlo - 16, P.CLEFT.rect[2] + 16, P.CLEFT.rect[3] + 16, P.CLEFT.top + 16];
  OWNED.push(cleftOwned);
  const made = field({ ...Rk, floor: P.floor, ceiling: P.ceiling, skip: [P.STATION, P.CLEFT.rect], slope: 0.78, tex: { ground: "as_floor1", rock: "as_rock1", scale: 1 } });
  detail.rock.push(...made.detail);
  for (const b of made.fill) add(B(b, "NULL"));
  for (const b of minus([P.STATION[0], P.STATION[1], Rk.zlo, P.STATION[2], P.STATION[3], Rk.zhi], OWNED)) add(B(b, ROCKS));
  for (const w of minus(grown(box6, 16), [box6, ...OWNED])) add(B(w, ROCKS));
  // work lamps along the tunnels and in the chambers, a post with a lamp at each crossing
  for (const g of P.GALLERIES) for (const p of g.parts) {
    if (p.at) {
      const n = p.r > 420 ? 3 : 1;
      for (let k = 0; k < n; k++) { const a = k * 2.1 + 0.4, q = n > 1 ? p.r * 0.55 : 0, x = Math.round(p.at[0] + Math.cos(a) * q), y = Math.round(p.at[1] + Math.sin(a) * q), c = P.look(x, y); if (c.g - c.f > 200) hang(x, y, Math.round(c.g), 200 * p.h / 300, g.lamp); }
      continue;
    }
    const n = Math.max(1, Math.round(Math.hypot(p.to[0] - p.from[0], p.to[1] - p.from[1]) / 480));
    for (let k = 0; k < n; k++) {
      const u = (k + 0.5) / n, x = Math.round(p.from[0] + (p.to[0] - p.from[0]) * u), y = Math.round(p.from[1] + (p.to[1] - p.from[1]) * u), q = P.look(x, y);
      if (q.inside > 110 && q.g - q.f > 180 && (x < P.STATION[0] || x > P.STATION[2])) hang(x, y, Math.round(q.g), 210 * p.h / 250, g.lamp);
    }
  }
  // the catwalks over the pits: a grating along x on legs down to the pit's floor, rails both sides, a lamp over the middle
  for (const pt of P.PITS) {
    const [x, y] = pt.at, x0 = x - pt.r - 40, x1 = x + pt.r + 40, h = pt.half;
    prop(B([x0, y - h, -10, x1, y + h, 0], { top: GRATE, bottom: VENT, sides: HAZARD }));
    for (const s of [-1, 1]) {
      const q = y + s * (h - 4);
      for (const z of [22, 44]) prop(B([x0, q - 3, z - 3, x1, q + 3, z + 3], RUST));
      for (let px = x0 + 8; px <= x1 - 8; px += 96) prop(B([px - 3, q - 3, 0, px + 3, q + 3, 47], RUST));
      prop(B([x0, q - 6, -34, x1, q + 6, -10], RUST));
    }
    for (const lx of [x - 180, x, x + 180]) { const z = Math.round(P.floor(lx, y)); if (z < -20) prop(B([lx - 8, y - 8, z - 8, lx + 8, y + 8, -10], RUST)); }
    lamp([x, y, 140], WARMTH, 300);
  }
}

// ======================================== THE CLEFT: WHAT THE WINDOW SEES ==============================================================
{
  const [cx0, cy0, cx1, cy1] = P.CLEFT.rect, low = P.CLEFT.zlo, top = P.CLEFT.top;
  detail.cleft.push(...field({ x0: cx0, y0: cy0, x1: cx1, y1: cy1, cell: P.CLEFT.cell, zlo: low, zhi: top, floor: P.cleftFloor, ceiling: null, slope: 0.8, tex: { ground: "as_floor2", rock: "as_rock1", scale: 2 } }).detail);
  add(B([cx0 - 16, cy0, low - 16, cx1 + 16, cy1 + 16, low], "NULL"));
  for (const q of minus([cx0, cy0, low, cx1, cy0 + 16, top], [P.WINDOW.hole])) add(B(q, ROCK)); // the station's face, the window through it
  add(B([cx0 - 16, cy0, low, cx0, cy1, top], ROCK), B([cx1, cy0, low, cx1 + 16, cy1, top], ROCK));
  add(B([cx0 - 16, cy1, low - 16, cx1 + 16, cy1 + 16, top + 16], "sky"), B([cx0 - 16, cy0, top, cx1 + 16, cy1, top + 16], "sky"));
  // the station's deck under the window, on struts
  prop(B([-560, cy0 + 16, -40, 560, cy0 + 200, -24], { top: GRATE, bottom: DARK, sides: HAZARD }));
  for (const x of [-520, -180, 180, 520]) { const z = Math.round(P.cleftFloor(x, cy0 + 180)); if (z < -60) prop(B([x - 10, cy0 + 170, z - 16, x + 10, cy0 + 190, -40], RUST)); }
  for (const x of [-500, 500]) { prop(B([x - 12, cy0 + 16, 200, x + 12, cy0 + 40, 216], { bottom: t(FLOOD, 0.5), sides: DARK, top: DARK })); ent(spotLight([x, cy0 + 60, 196], { color: COLD, brightness: 600, at: [x * 0.6, cy0 + 700, -300], cone: 60, inner: 25, _fade: 0.8 })); }
  // a round tower with lit bands on the west shoulder, and a gun deck with its turret on the east
  const tx = -640, ty = 1250, foot = Math.round(P.cleftFloor(tx, ty)) - 24;
  prop(cylinder("z", [tx, ty], 120, foot, 520, t("Pared5d", 2), { sides: 16, snap: 1 }), cylinder("z", [tx, ty], 140, 520, 560, DARK, { sides: 16, snap: 1 }), cylinder("z", [tx, ty], 60, 560, 700, RUST, { sides: 12, snap: 1 }));
  for (let z = foot + 120; z < 500; z += 140) prop(cylinder("z", [tx, ty], 124, z, z + 14, { top: DARK, bottom: DARK, sides: t(STRIP) }, { sides: 16, snap: 1 }));
  glow([tx, ty, 730], ALERT, 1); lamp([tx, ty, 760], ALERT, 220); lamp([tx + 200, ty - 150, 300], [120, 210, 255], 260);
  const gx = 600, gy = 1100, gz = Math.round(P.cleftFloor(gx, gy)) + 40;
  prop(B([gx - 200, gy - 160, gz - 220, gx + 200, gy + 160, gz], { top: GRATE, sides: t("Pared5d", 2), bottom: DARK }));
  prop(cylinder("z", [gx, gy], 70, gz, gz + 60, DARK, { sides: 12, snap: 1 }), B([gx - 50, gy - 40, gz + 60, gx + 50, gy + 40, gz + 120], { top: DARK, sides: RUST, bottom: DARK }));
  for (const s of [-1, 1]) prop(cylinder("y", [gx + s * 22, gz + 92], 9, gy + 40, gy + 320, DARK, { sides: 8, snap: 1 }));
  lamp([gx, gy - 220, gz + 120], WARMTH, 260); glow([gx, gy + 330, gz + 92], ALERT, 0.3);
}

// ======================================== THE CRYSTALS AND THE ORE TO MINE ============================================================
// At the foot of a wall, off the ways (the passages' mouths, the catwalks), spread out. Each crystal has a little light of its own colour.
const TINT = { quartz: [225, 235, 255], azurite: [60, 140, 255] };
const spots = [], ores = [];
{
  const q = dice(2468), R0 = P.ROCK;
  const offWay = (x, y) => [[-1536, -976], [1536, -976], [-1536, 288]].every(([a, b]) => Math.hypot(x - a, y - b) > 420)
    && P.PITS.every((p) => !(Math.abs(y - p.at[1]) < p.half + 70 && Math.abs(x - p.at[0]) < p.r + 120));
  const fits = (x, y, zone) => {
    const c = P.look(x, y);
    if (c.gallery !== zone || c.inside < 55 || c.inside > 200 || c.g - c.f < 110 || !offWay(x, y)) return null;
    const slope = Math.hypot(P.floor(x + 24, y) - P.floor(x - 24, y), P.floor(x, y + 24) - P.floor(x, y - 24)) / 48;
    return slope > 0.75 ? null : c;
  };
  const put = (list, zone, kind, x, y, z, dice_) => list.push({ zone, kind, at: [Math.round(x), Math.round(y), Math.round(z)], yaw: Math.round(dice_(0, 360)) });
  for (const g of P.GALLERIES) for (const [kind, many] of [...P.CRYSTALS[g.id]].sort((a, b) => a[1] - b[1])) for (let n = 0, k = 0; n < many && k < 60000; k++) {
    const x = q(R0.x0 + 100, R0.x1 - 100), y = q(R0.y0 + 100, R0.y1 - 100), c = fits(x, y, g.id);
    if (!c || !spots.every((s) => Math.hypot(s.at[0] - x, s.at[1] - y) > 200)) continue;
    put(spots, g.id, kind, x, y, c.f, q); n++;
  }
  const qo = dice(8642);
  for (const g of P.GALLERIES) for (const [kind, many] of [...P.ORES[g.id]].sort((a, b) => a[1] - b[1])) for (let n = 0, k = 0; n < many && k < 60000; k++) {
    const x = qo(R0.x0 + 100, R0.x1 - 100), y = qo(R0.y0 + 100, R0.y1 - 100), c = fits(x, y, g.id);
    if (!c || !ores.every((s) => Math.hypot(s.at[0] - x, s.at[1] - y) > 160) || !spots.every((s) => Math.hypot(s.at[0] - x, s.at[1] - y) > 140)) continue;
    put(ores, g.id, kind, x, y, c.f, qo); n++;
  }
  for (const table of [P.CRYSTALS, P.ORES]) for (const [zone, list] of Object.entries(table)) for (const [kind, many] of list) {
    const got = [...spots, ...ores].filter((s) => s.zone === zone && s.kind === kind).length;
    if (got < many) console.log(`  only ${got} of ${many} ${kind} in ${zone}`);
  }
  for (const s of spots) lamp([s.at[0], s.at[1], s.at[2] + 46], TINT[s.kind], 100);
  if (flags.includes("--crystals")) {
    const qc = dice(99);
    for (const s of spots) ghost.push(...cluster(s.at, 46, qc, { name: `~as_${s.kind}`, scale: 0.4, align: "auto" }));
    for (const s of ores) ghost.push(boulder([s.at[0], s.at[1], s.at[2] + 10], 22, qc, { name: "metal_rusty5eee", scale: 0.5, align: "auto" }));
  }
  writeFileSync(join(OUT, "crystals.json"), JSON.stringify({ crystals: spots, ores }, null, 1));
}
/** crystals.ini for ARP_H9Mining (docs/ARP_MINING.txt): the dangerous asteroid's format (its strike.mjs placesIni), no Spice. */
function placesIni() {
  const n = (list, k) => list.filter((c) => c.kind === k).length, ORE = ["iron", "copper", "tin", "silver", "titanium", "iridium", "coal"];
  return [
    `; crystals.ini of ${NAME}: the places of the crystals and the ore to mine, for ARP_H9Mining (docs/ARP_MINING.txt).`,
    `; Written by ${MADE}: change that, not this. A rebuild writes it again.`,
    ";   crystal <kind> <x> <y> <z> [yaw]     kind: quartz azurite (the simple ones only: the rare crystals and Spice are adv_space_asteroid's)",
    ";   ore <kind> <x> <y> <z> [yaw]         kind: iron copper tin silver titanium iridium coal",
    ";   x y z the floor point it stands on. Nobody buys them here: they are sold at the hive (its Mineral Trader).",
    `; ${spots.length} crystals: quartz ${n(spots, "quartz")}, azurite ${n(spots, "azurite")}; ${ores.length} ores: ${ORE.map((k) => `${k} ${n(ores, k)}`).join(", ")}`,
    "",
    ...P.GALLERIES.flatMap((g) => [`; ${g.name}`, ...spots.filter((c) => c.zone === g.id).map((c) => `crystal ${c.kind} ${c.at.join(" ")} ${c.yaw}`),
      ...ores.filter((c) => c.zone === g.id).map((c) => `ore ${c.kind} ${c.at.join(" ")} ${c.yaw}`), ""]),
  ].join("\r\n");
}

// ======================================== THE PATROLS' WAY: ROAM SPOTS ================================================================
// configs/tsrp_roamspots_<map>.cfg: where ARP_H9Guards' patrols (and tsrp_roambots' citizens) come and walk. A district is <town>_<n>, n a square of
// 2048; ARP_H9Guards takes the town from the district's name on a map whose towns have no zone boxes (an adventure map: ARP_SiegeDoors is paused there).
function roamSpots() {
  const out = [], STEP = 192, H = P.HANGAR.inner;
  const onPad = (x, y) => P.BAYS.some((b) => x > b.x0 - 64 && x < b.x1 + 64 && y > b.y0 - 64 && y < b.y1 + 64);
  const inRoom = (x, y) => Object.entries(P.ROOMS).some(([k, r]) => k !== "barracks" && x > r[0] + 40 && x < r[3] - 40 && y > r[1] + 40 && y < r[4] - 40);
  for (let x = P.ROCK.x0 + 96; x < P.ROCK.x1; x += STEP) for (let y = H[1] + 96; y < P.ROCK.y1; y += STEP) {
    let z = null;
    if (x > H[0] + 64 && x < H[3] - 64 && y > H[1] + 64 && y < H[4] - 64) { if (!onPad(x, y)) z = 0; }
    else if (x >= P.STATION[0] && x <= P.STATION[2] && y >= P.STATION[1] && y <= P.STATION[3]) { if (inRoom(x, y)) z = 0; }
    else if (y > P.ROCK.y0 && !(x > P.CLEFT.rect[0] && x < P.CLEFT.rect[2] && y > P.CLEFT.rect[1])) {
      const c = P.look(x, y), slope = Math.hypot(P.floor(x + 32, y) - P.floor(x - 32, y), P.floor(x, y + 32) - P.floor(x, y - 32)) / 64;
      if (c.inside > 150 && c.g - c.f > 160 && slope < 0.45 && c.f > -40 && P.PITS.every((p) => !(Math.abs(y - p.at[1]) < p.half + 40 && Math.abs(x - p.at[0]) < p.r + 60))) z = Math.round(c.f);
    }
    if (z === null) continue;
    const town = P.TOWNS.find((tw) => tw.has(x, y)).key, sector = `${Math.floor((x + 8192) / 2048)}${Math.floor((y + 8192) / 2048)}`;
    out.push({ town, sector, at: [x, y, z + 36] });
  }
  const names = new Map();
  for (const s of out) { const k = `${s.town}:${s.sector}`; if (!names.has(k)) names.set(k, `${s.town}_${[...names.keys()].filter((q) => q.startsWith(s.town + ":")).length + 1}`); s.district = names.get(k); }
  return out;
}
const ROAM = roamSpots();

// ======================================== THE FILE ====================================================================================
ent(sunLight([0, 1400, 900], { color: [255, 246, 232], brightness: 110, yaw: SUN.yaw - 180, pitch: -SUN.pitch, _diffuse_light: [40, 50, 80, 20] }));
ent(S.textureLights([0, -864, 250], { "~h9p_flood": [214, 232, 255, 900], "~h9p_warm": [255, 200, 130, 700], "~h9p_strip": [120, 210, 255, 260] }));
// the player starts: the gate room, before the gate and facing out of it (where the gate and a ship's beam bring people)
const STARTS = [[-900, -1460], [-900, -1360], [-900, -1260], [-780, -1460], [-780, -1360], [-780, -1260], [-660, -1420], [-660, -1300]];
ent(S.playerStart([STARTS[0][0], STARTS[0][1], 2], 0), STARTS.map(([x, y]) => S.playerStart([x, y, 2], 0, "info_player_deathmatch")));
for (const list of Object.values(detail)) if (list.length) ents.push(brushEntity("func_detail", list, {}));
if (ghost.length) ents.push(brushEntity("func_detail", ghost, { zhlt_noclip: 1 }));
if (glass.length) ents.push(brushEntity("func_wall", glass, { rendermode: 2, renderamt: 60 }));
const map = { worldspawn: { wad: WADS.join(";"), skyname: SKY, MaxRange: 16000, message: "The safe asteroid: Stonehaven Station" }, brushes: world, entities: ents };
const file = join(OUT, `${NAME}.map`);
writeFileSync(file, S.writeMap(map));
writeFileSync(join(OUT, "crystals.ini"), placesIni());
const roamFile = `tsrp_roamspots_${NAME}.cfg`, roamText = [`// ${roamFile} -- where ARP_H9Guards' patrols and tsrp_roambots' citizens come and walk.`, `// Written by ${MADE} from its plan (the hangar's floor off the pads, the station's rooms, the galleries' floor): do not edit.`,
  "// roamspot <district> <x> <y> <z>   (a standing player's origin; the district is <town>_<n>, the town siege.ini's)", ...ROAM.map((s) => `roamspot ${s.district} ${s.at.join(" ")}`), ""].join("\r\n");
writeFileSync(join(OUT, roamFile), roamText);
// into the game's configs, both copies (H9XASH, apollo-rp/base), where the folders are
for (const base of [join(GAME, "ts"), join(REPO, "apollo-rp/base")]) {
  const cfg = join(base, "addons/amxmodx/configs"), dir = join(cfg, "arp/maps", NAME);
  if (existsSync(dir)) writeFileSync(join(dir, "crystals.ini"), placesIni());
  if (existsSync(cfg) && base === join(GAME, "ts")) writeFileSync(join(cfg, roamFile), roamText); // the hive's lives in H9XASH alone too
}
const total = world.length + ents.reduce((n, e) => n + (e.brushes?.length ?? 0), 0);
const towns = P.TOWNS.map((tw) => `${tw.key} ${ROAM.filter((s) => s.town === tw.key).length}`).join(", ");
console.log(`${NAME}.map: ${total} brushes (${world.length} world; ${Object.entries(detail).map(([k, v]) => `${k} ${v.length}`).join(", ")}), ${ents.length} entities, ${spots.length} crystals, ${ores.length} ores; roam spots ${ROAM.length} (${towns}) in ${new Set(ROAM.map((s) => s.district)).size} districts`);
const plan = M.checkPlan(map, { range: 32768 });
for (const e of (plan.errors ?? []).slice(0, 12)) console.log(`  PLAN ERROR ${e}`);
for (const w of (plan.warnings ?? []).slice(0, 8)) console.log(`  plan warn  ${w}`);
if (flags.includes("--compile")) {
  const draft = flags.includes("--draft"), hour = 3600000;
  heavyLock(`${NAME} compile`);                  // one heavy job at a time (../heavy.mjs)
  const res = M.compileMap(file, {
    wads: WADS, wadinclude: ["h9safeast", "h9asteroid", "h9port", "paradise_missing"], out: join(OUT, `${NAME}.bsp`), compilers: { folder: VHLT }, engine: "xash", format: "bsp2", threads: 6, fast: draft,
    args: { hlrad: draft ? [] : ["-chop", "128", "-texchop", "64", "-bounce", "4"] }, timeout: { hlcsg: hour, hlbsp: hour, hlvis: 2 * hour, hlrad: 3 * hour }, log: join(OUT, "compile.log"),
  });
  for (const l of res.logs) console.log(`  ${l.tool}: ${l.code} in ${l.seconds.toFixed(0)} s`);
  for (const e of res.errors) console.log(`  ERROR ${e}`);
  for (const w of res.warnings.slice(0, 14)) console.log(`  warn  ${w.slice(0, 300)}`);
  if (res.leak) console.log(`  LEAK from ${JSON.stringify(res.leak.entity)} at ${JSON.stringify(res.leak.at)} near ${JSON.stringify(res.leak.nearest)}`);
  console.log(`  ${Object.entries(res.limits ?? {}).map(([k, v]) => `${k} ${v.used}/${v.most}`).join(", ")}`);
  console.log(res.bsp ? `  ${res.bsp}` : "  NO .bsp");
  process.exit(res.bsp ? 0 : 1);
}
