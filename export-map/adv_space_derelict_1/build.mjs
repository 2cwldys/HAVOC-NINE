// adv_space_derelict_1, built with SMAK: a dead ship adrift, infested with mutants (plan.mjs has the plan).
//   python textures.py && node wad.mjs          once, or after a change to them (h9derelict.wad)
//   node build.mjs [--compile [--draft]] [--install]
//       out/adv_space_derelict_1.map, and the .bsp (BSP2: docs/XASH_MAPPING_LIMITATIONS.txt); out/air.ini (the shelter, the med bay
//       and the three airlocks: ../airlock.mjs, docs/ARP_AIR.txt) and out/adv_space_derelict_1_subbsp.txt (the ship kinds its bays take).
//       --install copies the .bsp and the _subbsp.txt into H9XASH/ts/maps and air.ini into configs/arp/maps/adv_space_derelict_1 (H9XASH
//       and H9ApolloRP/base); it refuses while the game is running.
//   node shots.mjs <set>                         pictures of the compiled map
// It is dark on purpose (the owner, 2026-12-15): no light but a faint red sun through the torn roof and the ship's emergency lamps, which blink
// (light styles: 9 the slow strobe, 10 a failing tube, 2 the reactor's pulse). Players bring a flashlight.
import { heavyLock } from "../heavy.mjs";
import { copyFileSync, existsSync, mkdirSync, writeFileSync } from "node:fs";
import { execSync } from "node:child_process";
import { join } from "node:path";
import { GAME, M, NAME, OUT, REPO, S, SKY, VHLT, WADS } from "./lib.mjs";
import { B, grown, minus, room } from "./kit.mjs";
import * as P from "./plan.mjs";
import { airlock, airIni } from "../airlock.mjs";
import { strikeEntities } from "./strike.mjs";
import { SUN } from "./sky.mjs";
const { box, cylinder, pointEntity, brushEntity, light, sunLight } = S;
mkdirSync(OUT, { recursive: true });
const flags = process.argv.slice(2);

// ---- textures ------------------------------------------------------------------------------------------------------------------------
const t = (name, scale = 1) => ({ name, scale });
const PLATE = t("dr_plate"), SCORCH = t("dr_scorch"), DECK = t("dr_deck"), CEIL = t("dr_ceil"), BULK = t("dr_bulk"), HAZARD = t("dr_hazard", 0.5), CRATE = t("dr_crate");
const RUST = t("metal_rusty5eee"), DARK = t("rub-cover2"), PIPE = t("misc_pipes04"), COMP = t("pv_reacgen", 0.5), SCREEN = t("comp_screens03", 0.5), GRATE = t("gratefloor", 0.5);
const PAD = t("h9p_pad", 2), GLASS = t("h9p_glass"), RED = "~dr_red", AMBER = "~dr_amber";
const IN = { wall: PLATE, floor: DECK, ceiling: CEIL, roof: PLATE };
const COLOURS = { red: [255, 36, 20], amber: [255, 140, 40], cold: [150, 175, 225], fire: [255, 90, 30] };

// ---- what is gathered -----------------------------------------------------------------------------------------------------------------
const world = [], props = [], ents = [], glass = [], AIR = { rooms: [], locks: [] };
const add = (...l) => world.push(...l.flat(9)), prop = (...l) => props.push(...l.flat(9)), ent = (...l) => ents.push(...l.flat(9));
/** Every doorway and viewport: each room's walls have them taken out where they meet. */
const HOLES = [...Object.values(P.WAYS), ...P.VIEWPORTS];
/**
 * A lamp of the ship's emergency circuit: its fixture (a dim face of the colour) and its light. style: 0 steady, 9 the slow strobe of an
 * alarm, 10 a failing tube, 2 a slow strong pulse. at: the light's point; face: [x0, y0, z0, x1, y1, z1] of its fixture, or none.
 */
const lamp = (at, colour, brightness, style = 0, face = null, lit = "sides") => {
  ent(light(at, { color: COLOURS[colour], brightness, ...(style ? { style } : {}), _fade: 1.4 }));
  const lens = t(colour === "red" ? RED : AMBER, 0.5), looks = { n: (n) => n[1] > 0.9, s: (n) => n[1] < -0.9, e: (n) => n[0] > 0.9, w: (n) => n[0] < -0.9 }[lit];
  if (face) prop(lit === "bottom" ? B(face, { sides: DARK, top: DARK, bottom: lens }) : looks ? box([face[0], face[1], face[2]], [face[3], face[4], face[5]], (n) => (looks(n) ? lens : DARK)) : B(face, { sides: lens, top: DARK, bottom: lens }));
};
/** A ceiling lamp of the circuit: its fixture flush under the ceiling at z, its light a little below. */
const ceilingLamp = (x, y, z, colour, brightness, style) => lamp([x, y, z - 20], colour, brightness, style, [x - 16, y - 8, z - 6, x + 16, y + 8, z], "bottom");
/** A wall lamp: on the wall face at (x, y), looking `way` (n, s, e, w). */
const wallLamp = (x, y, z, way, colour, brightness, style) => {
  const d = { n: [0, 1], s: [0, -1], e: [1, 0], w: [-1, 0] }[way], ns = way === "n" || way === "s";
  const face = ns ? [x - 16, Math.min(y, y + d[1] * 6), z - 8, x + 16, Math.max(y, y + d[1] * 6), z + 8] : [Math.min(x, x + d[0] * 6), y - 16, z - 8, Math.max(x, x + d[0] * 6), y + 16, z + 8];
  lamp([x + d[0] * 24, y + d[1] * 24, z], colour, brightness, style, face, way);
};
/** A sign of the wad on a wall: a thin plate round the point given (its middle, its foot). way: the side it looks to (n, s, e, w). */
const sign = (name, [x, y, z], way, wide, high, px = 256, py = 64) => {
  const ns = way === "n" || way === "s", a = ns ? [x - wide / 2, y - 4, z] : [x - 4, y - wide / 2, z], b = ns ? [x + wide / 2, y + 4, z + high] : [x + 4, y + wide / 2, z + high];
  const face = S.fitted(name, [px, py], a, b, { whole: true }), looks = { n: (n) => n[1] > 0.9, s: (n) => n[1] < -0.9, e: (n) => n[0] > 0.9, w: (n) => n[0] < -0.9 }[way];
  prop(box(a, b, (n) => (looks(n) ? S.textureFor(face, n) : DARK)));
};
const crate = (x, y, z, w) => prop(B([x, y, z, x + w, y + w, z + w], t("dr_crate", w / 64)));
/** Ribs of a corridor: a frame round it every `step` along y, none across a doorway. */
const ribs = (c, step, skip = []) => {
  const [x0, y0, z0, x1, y1, z1] = c;
  for (let y = y0 + step / 2; y + 24 < y1; y += step) {
    if (skip.some((h) => y + 24 > h[1] - 8 && y < h[4] + 8)) continue;
    prop(B([x0, y, z0, x0 + 12, y + 24, z1], BULK), B([x1 - 12, y, z0, x1, y + 24, z1], BULK), B([x0 + 12, y, z1 - 12, x1 - 12, y + 24, z1], BULK));
  }
};

// ======================================== THE HANGAR ==================================================================================
{
  const H = P.HANGAR, [hx0, hy0, , hx1, hy1, hz] = H;
  add(room(H, HOLES, { wall: SCORCH, floor: DECK, ceiling: CEIL }, { open: true, floor: false }));
  // its floor: the deck, the two pads in it (as the hive's and the asteroid's: their plate, a hazard rim, the bay's number)
  const pads = P.BAYS.map((b) => [b.pad[0], b.pad[1], -16, b.pad[3], b.pad[4], 0]);
  for (const q of minus([hx0 - 16, hy0 - 16, -16, hx1 + 16, hy1 + 16, 0], pads)) add(B(q, { top: DECK, bottom: SCORCH, sides: SCORCH }));
  for (const b of P.BAYS) {
    const [x0, y0, , x1, y1] = b.pad, inner = [x0 + 24, y0 + 24, -16, x1 - 24, y1 - 24, 0], n = [x1 - 700, b.at[1] - 256, -16, x1 - 188, b.at[1] + 256, 0];
    for (const q of minus([x0, y0, -16, x1, y1, 0], [inner])) add(B(q, { top: HAZARD, sides: SCORCH, bottom: SCORCH }));
    for (const q of minus(inner, [n])) add(B(q, { top: PAD, sides: SCORCH, bottom: SCORCH }));
    add(B(n, { top: { name: `h9p_num${b.bay}`, scale: 2, offset: [-n[0] / 2, n[4] / 2] }, sides: SCORCH, bottom: SCORCH }));
    ent(pointEntity("info_h9_dock", b.at, { bay: b.bay, size: "2400 1056 706", maxclass: "L", targetname: `bay_${b.bay}`, gate: `bay_gate_${b.bay}` }));
  }
  // ---- the roof (the owner, 2026-12-15): over each pad an opening as large as the pad, shut by a gate of two leaves that lie on the roof
  // and slide apart, east and west, out over space on their rails (the dock's key `gate`: h9_subbsp.cpp opens it for a ship and shuts it
  // after; docs/SPACEDOCK_MEASUREMENTS.txt, D). In each opening a failing forcefield flickers: a func_illusionary, nothing to a ship or a
  // player, so the hangar stays a vacuum (air.ini has no room here). A hole torn in the roof by the east wall lets the stars in.
  const R = P.ROOF, top = hz + R.thick, openings = P.BAYS.map((b) => [b.pad[0], b.pad[1], hz, b.pad[3], b.pad[4], top]);
  for (const q of minus([hx0 - 16, hy0 - 16, hz, hx1 + 16, hy1 + 16, top], [...openings, R.torn])) add(B(q, { top: SCORCH, bottom: CEIL, sides: HAZARD }));
  for (const o of openings) {
    const [x0, y0, , x1, y1] = o, lap = 16, leaf = (a, b) => [a, y0 - lap, top, b, y1 + lap, top + R.thick];
    // a hazard frame under the roof round the opening, and the field's emitters along its long sides
    for (const q of minus([x0 - 24, y0 - 24, hz - 8, x1 + 24, y1 + 24, hz], [[x0, y0, hz - 8, x1, y1, hz]])) prop(B(q, HAZARD));
    for (const y of [y0 - 24, y1]) for (let x = x0 + 150; x < x1 - 100; x += 500) prop(B([x, y, hz - 22, x + 60, y + 24, hz - 8], { sides: DARK, top: DARK, bottom: t("dr_bulk", 0.5) }));
    // the gate: two leaves, each the opening's half and a lap round it, sliding out of the way by more than their length
    const way = Math.ceil((x1 - x0) / 2 + lap + 16), bay = P.BAYS[openings.indexOf(o)].bay;
    for (const [a, b, yaw] of [[x0 - lap, (x0 + x1) / 2, 180], [(x0 + x1) / 2, x1 + lap, 0]]) {
      const wears = { top: RUST, bottom: t("dr_bulk"), sides: HAZARD };
      ents.push(brushEntity("func_door", [B(leaf(a, b), wears)], { targetname: `bay_gate_${bay}`, angles: `0 ${yaw} 0`, spawnflags: "32", speed: (way / R.seconds).toFixed(2), lip: String(b - a - way),
        wait: "-1", dmg: "0", movesnd: "0", stopsnd: "0", zhlt_lightflags: "2" }));
    }
    // the forcefield: a thin sheet in the opening, additive, flickering (renderfx 12 and 13: slow and fast flicker)
    ents.push(brushEntity("func_illusionary", [B([x0, y0, hz + 6, x1, y1, hz + 10], t("+0dr_field", 2))], { rendermode: 5, renderamt: 110, renderfx: bay === 1 ? 12 : 13, rendercolor: "0 0 0" }));
    for (const x of [x0 + 500, x1 - 500]) ent(light([x, (y0 + y1) / 2, hz - 40], { color: [80, 140, 255], brightness: 55, style: 10, _fade: 1.6 }));
  }
  // the rails the leaves run on, out over space past the walls, between the openings and outside them
  for (const [y0, y1] of [[P.BAYS[0].pad[1] - 48, P.BAYS[0].pad[1] - 20], [-5, 5], [P.BAYS[1].pad[4] + 20, P.BAYS[1].pad[4] + 48]]) prop(B([R.rails[0], y0, top, R.rails[1], y1, top + 24], { top: RUST, sides: RUST, bottom: DARK }));
  // the torn hole: a bent plate still hanging from its edge
  prop(B([R.torn[0] + 20, R.torn[1] - 4, hz - 120, R.torn[3] - 40, R.torn[1] + 12, hz], SCORCH));
  // the roof that was: stubs of its girders along the walls, never over a pad, and the broken tops of the walls
  for (let y = hy0 + 150; y < hy1 - 100; y += 300) for (const [a, b] of [[hx0, hx0 + 120], [hx1 - 120, hx1]]) prop(B([a, y, hz - 40, b, y + 40, hz], RUST));
  for (let x = hx0 + 200; x < hx1 - 100; x += 400) for (const [a, b] of [[hy0, hy0 + 100], [hy1 - 100, hy1]]) prop(B([x, a, hz - 40, x + 40, b, hz], RUST));
  for (const [x0, x1, h] of [[-1500, -900, 140], [-300, 200, 90], [600, 1100, 180]]) prop(B([x0, hy0 - 16, hz, x1, hy0, hz + h], SCORCH), B([x0 + 60, hy1, hz, x1 - 40, hy1 + 16, hz + h - 30], SCORCH));
  // wreckage and cargo left by the walls, in the room the pads leave (plan.mjs BAYS: 275 each side, 222 at the ends)
  for (const [x, y, w] of [[-1490, -1340, 96], [-1490, -1240, 64], [-1390, -1340, 64], [1400, 1250, 96], [1400, 1186, 56], [1430, -400, 64], [1430, 300, 64], [-1490, 600, 80]]) crate(x, y, 0, w);
  prop(cylinder("x", [-1250, 32], 36, 1270, 1490, RUST, { sides: 10, snap: 1 }), cylinder("y", [-1440, 30], 34, -900, -500, PIPE, { sides: 10, snap: 1 })); // lying on the deck
  // the red sun gives a little light through the torn roof; the circuit's red lamps blink on the walls
  for (const [x, y, way] of [[hx0, -700, "e"], [hx0, 700, "e"], [hx1, -700, "w"], [hx1, 700, "w"], [-700, hy0, "n"], [700, hy0, "n"]]) wallLamp(x, y, 260, way, "red", 160, 9);
  wallLamp(-300, hy1, 200, "s", "amber", 140, 10); wallLamp(300, hy1, 200, "s", "red", 150, 9);
  // over lock A: the way to the air
  sign("~dr_air", [0, hy1 - 4, 150], "s", 192, 48);
}

// ======================================== THE WAY IN: LOCK A, THE SHELTER, LOCK B =======================================================
for (const r of [P.LOCK_A.chamber, P.SHELTER, P.LOCK_B.chamber]) add(room(r, HOLES, IN));
for (const [name, L] of [["derelict_hangar", P.LOCK_A], ["derelict_ship", P.LOCK_B]]) {
  const lock = airlock({ name, axis: "y", outer: L.outer, inner: L.inner, across: [-80, 80], floor: P.FLOOR, height: 128, chamber: L.chamber,
    look: { door: "door_blast2", frame: "dr_hazard", signs: { outer: "~dr_vacuum", inner: "~dr_air" } } });
  prop(lock.brushes); ent(lock.entities); AIR.locks.push(lock);
  ceilingLamp(64, (L.chamber[1] + L.chamber[4]) / 2, L.chamber[5], "amber", 120, 0); // beside the lock's vent (../airlock.mjs)
}
{
  const [x0, y0, z, x1, y1, h] = P.SHELTER;
  AIR.rooms.push(grown(P.SHELTER, 16));
  // the crew's last camp: benches along its walls, crates, a failing tube and one lamp that still holds
  prop(B([x0, y0 + 120, z, x0 + 40, y1 - 120, z + 20], { top: t("dr_bulk", 0.5), sides: DARK, bottom: DARK }));
  // the adventure gate's blast door, sealed, in the east wall: the gate's field stands before it (gates.ini below)
  const g = P.GATE.door;
  prop(B(g, (n) => (n[0] < -0.9 ? t("door_blast2", (g[5] - g[2]) / 128) : HAZARD)));
  prop(B([g[0] - 4, g[1] - 12, g[2], g[3], g[1], g[5] + 12], HAZARD), B([g[0] - 4, g[4], g[2], g[3], g[4] + 12, g[5] + 12], HAZARD), B([g[0] - 4, g[1], g[5], g[3], g[4], g[5] + 12], HAZARD));
  for (const [x, y, w] of [[x1 - 64, y1 - 64, 56], [x0 + 8, y1 - 72, 64], [x0 + 8, y0 + 8, 48]]) crate(x, y, z, w);
  ceilingLamp(0, 1700, h, "amber", 150, 0); ceilingLamp(0, 1880, h, "amber", 130, 10);
}

// ======================================== DECK 1 =======================================================================================
for (const r of [P.SPINE, P.CARGO, P.QUARTERS, P.LOCK_C.chamber, P.MEDBAY, P.STAIRS.well, ...Object.values(P.CLOSETS)]) add(room(r, HOLES, IN));
{
  const w = P.WAYS;
  // the spine: ribs, a pipe along its roof, red lamps that blink down its length
  ribs(P.SPINE, 320, [w.spineCargo, w.spineQuarters, w.spineLockC]);
  prop(cylinder("y", [60, P.SPINE[5] - 8], 8, P.SPINE[1], P.SPINE[4], PIPE, { sides: 8, snap: 1 })); // under its roof, end wall to end wall
  for (let y = 2500; y < 4800; y += 560) ceilingLamp(-40, y, P.SPINE[5], "red", 110, 9);
  sign("~dr_cargo", [-92, w.spineCargo[1] - 70, 60], "e", 112, 28); sign("~dr_quarters", [92, 2310, 60], "w", 112, 28); // between lock B and the first rib
  sign("~dr_medbay", [92, 3398, 64], "w", 76, 19); // between the rib at 3334 and the lock's doorway
}
// the lock into the med bay, across the spine's east wall
{
  const L = P.LOCK_C, lock = airlock({ name: "derelict_medbay", axis: "x", outer: L.outer, inner: L.inner, across: [3440, 3560], floor: P.FLOOR, height: 128, chamber: L.chamber,
    look: { door: "door_blast2", frame: "dr_hazard", signs: { outer: "~dr_vacuum", inner: "~dr_air" } } });
  prop(lock.brushes); ent(lock.entities); AIR.locks.push(lock);
  ceilingLamp((L.chamber[0] + L.chamber[3]) / 2, 3444, L.chamber[5], "amber", 110, 0); // beside the lock's vent
}
{ // the cargo hold: stacks of crates, a container on its side, a gantry overhead
  const [x0, y0, z, x1, y1, h] = P.CARGO;
  for (const [x, y, w, n] of [[x0 + 16, y0 + 16, 96, 2], [x0 + 120, y0 + 16, 64, 1], [x0 + 16, y1 - 112, 96, 3], [x1 - 200, y1 - 120, 64, 2], [x1 - 220, y0 + 40, 80, 1], [x0 + 300, y0 + 420, 72, 2]])
    for (let k = 0; k < n; k++) crate(x, y, z + k * w, w);
  prop(B([x0 + 420, y0 + 600, z, x0 + 660, y0 + 760, z + 128], { sides: RUST, top: DARK, bottom: DARK }));
  prop(B([x0, y0 + 480, h - 64, x1, y0 + 520, h - 48], RUST), B([x0, y0 + 480, h - 48, x1, y0 + 484, h - 40], RUST));
  ceilingLamp(x0 + 250, y0 + 250, h, "red", 140, 9); ceilingLamp(x1 - 250, y1 - 250, h, "amber", 120, 10);
}
{ // the crew quarters: bunks in rows, lockers
  const [x0, y0, z, x1, y1, h] = P.QUARTERS;
  for (let y = y0 + 60; y < y1 - 120; y += 180) for (const [a, b] of [[x1 - 220, x1]]) prop(B([a, y, z + 16, b, y + 80, z + 28], { top: t("dr_bulk", 0.5), sides: DARK, bottom: DARK }), B([a, y, z + 84, b, y + 80, z + 96], { top: t("dr_bulk", 0.5), sides: DARK, bottom: DARK }), B([a, y, z, a + 8, y + 8, z + 104], RUST));
  for (let y = y0 + 40; y < y0 + 300; y += 48) prop(B([x0 + 220, y, z, x0 + 260, y + 44, z + 96], { sides: RUST, top: DARK, bottom: DARK }));
  ceilingLamp((x0 + x1) / 2, (y0 + y1) / 2, h, "amber", 120, 10); ceilingLamp(x0 + 140, y1 - 120, h, "red", 110, 9);
}
{ // the med bay: beds and cabinets; its lamps still hold
  const [x0, y0, z, x1, y1, h] = P.MEDBAY;
  AIR.rooms.push(grown(P.MEDBAY, 16));
  for (const y of [y0 + 40, y0 + 160, y1 - 140]) prop(B([x1 - 200, y, z, x1 - 20, y + 90, z + 32], { top: t("dr_bulk", 0.5), sides: DARK, bottom: DARK }));
  prop(B([x0 + 80, y1 - 24, z, x0 + 280, y1, z + 96], { sides: RUST, top: DARK, bottom: DARK }));
  ceilingLamp((x0 + x1) / 2, y0 + 110, h, "amber", 120, 0); ceilingLamp((x0 + x1) / 2, y1 - 110, h, "amber", 110, 10);
}
{ // the stairwell: 18 steps up the ship to deck 2, a landing at the top
  const S1 = P.STAIRS, [x0, , , x1] = S1.well;
  for (let k = 0; k < S1.steps; k++) prop(B([x0, S1.from + k * S1.run, P.FLOOR, x1, S1.from + (k + 1) * S1.run, P.FLOOR + (k + 1) * S1.rise], { top: GRATE, sides: HAZARD, bottom: DARK }));
  add(B([x0, S1.landing[0], P.FLOOR, x1, S1.landing[1], P.DECK2], { top: DECK, sides: BULK, bottom: DARK }));
  wallLamp(x0, 4900, 120, "e", "red", 120, 9); wallLamp(x1, 5300, 380, "w", "red", 120, 9);
}
for (const [k, c] of Object.entries(P.CLOSETS)) ceilingLamp((c[0] + c[3]) / 2, (c[1] + c[4]) / 2, c[5], "red", 60, k === "engine" ? 2 : 9);

// ======================================== DECK 2 =======================================================================================
for (const r of [P.CORRIDOR, P.ENGINE, P.BRIDGE, P.CABIN]) add(room(r, HOLES, IN));
{
  const w = P.WAYS;
  ribs(P.CORRIDOR, 300, [w.corridorEngine, w.corridorCloset]);
  for (const y of [5600, 6100]) ceilingLamp(40, y, P.CORRIDOR[5], "red", 110, 9);
  sign("~dr_engine", [-92, w.corridorEngine[1] - 70, P.DECK2 + 60], "e", 112, 28); sign("~dr_bridge", [-92, 6110, P.DECK2 + 60], "e", 112, 28); // clear of the rib at 6186
}
{ // engineering: the dead reactor, its pipes, its last red pulse
  const [x0, y0, z, x1, y1, h] = P.ENGINE, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
  prop(cylinder("z", [cx, cy], 110, z, z + 40, DARK, { sides: 16, snap: 1 }), cylinder("z", [cx, cy], 80, z + 40, h - 40, COMP, { sides: 16, snap: 1 }), cylinder("z", [cx, cy], 110, h - 40, h, DARK, { sides: 16, snap: 1 }));
  for (const y of [y0 + 60, y1 - 60]) prop(cylinder("x", [y, h - 12], 14, x0, x1, PIPE, { sides: 10, snap: 1 })); // under the roof, wall to wall
  for (const [x, y] of [[x0 + 40, y0 + 40], [x1 - 100, y0 + 40], [x0 + 40, y1 - 100]]) prop(B([x, y, z, x + 60, y + 60, z + 110], { sides: COMP, top: DARK, bottom: DARK }));
  for (const k of [-1, 1]) lamp([cx + k * 150, cy, z + 150], "fire", 200, 2); // beside the reactor, its pulse
  ceilingLamp(x0 + 120, cy, h, "red", 120, 9);
}
{ // the bridge: consoles under the viewports, the captain's chair, its alarm still turning
  const [x0, y0, z, x1, y1, h] = P.BRIDGE;
  for (const [a, b] of [[x0, x0 + 60], [x1 - 60, x1]]) prop(B([a, 6440, z, b, 6980, z + 48], { top: SCREEN, sides: DARK, bottom: DARK }));
  for (const [a, b] of [[-560, -100], [100, 560]]) prop(B([a, y1 - 60, z, b, y1, z + 48], { top: SCREEN, sides: DARK, bottom: DARK }));
  prop(B([-32, 6900, z, 32, 6960, z + 24], DARK), B([-32, 6950, z + 24, 32, 6960, z + 72], DARK));
  for (const g of P.VIEWPORTS) glass.push(B([g[0] < 0 ? x0 - 16 : x1, g[1], g[2], g[0] < 0 ? x0 : x1 + 16, g[4], g[5]], GLASS));
  for (const [x, y] of [[x0 + 200, y0 + 200], [x1 - 200, y0 + 200], [x0 + 200, y1 - 200], [x1 - 200, y1 - 200]]) ceilingLamp(x, y, h, "red", 150, 9);
  lamp([0, 6700, z + 40], "cold", 70, 10);
}
{ // the captain's cabin: a desk and a bunk; the chest appears here (strike.mjs)
  const [x0, y0, z, x1, y1, h] = P.CABIN;
  prop(B([x0 + 20, y0 + 40, z, x0 + 120, y0 + 200, z + 32], { top: t("dr_bulk", 0.5), sides: DARK, bottom: DARK }), B([x1 - 140, y0 + 30, z, x1 - 20, y0 + 90, z + 40], { top: SCREEN, sides: RUST, bottom: DARK }));
  ceilingLamp(0, (y0 + y1) / 2, h, "amber", 110, 0);
}

// ---- the dead crew (the owner, 2026-12-15; plan.mjs CORPSES): TS player models as ts_model, each in a death sequence, which plays once
// as the map starts and holds its last frame from then on (it does not loop), so the body lies where it fell. A ts_model is a point to the
// game, nothing solid: no player, monster or ship is stopped by one. Its origin is where a player's would be, 36 over the floor.
const CREW = {
  mobius: "models/player/Mobius-Private/Mobius-private.mdl",
  prole: "models/player/proletarian_healthy/proletarian_healthy.mdl",
  proleF: "models/player/prole_fem/prole_fem.mdl",
  heavy: "models/player/repuheavy_smashed/repuheavy_smashed.mdl",
  heavyF: "models/player/repuheavy_fem_smashed/repuheavy_fem_smashed.mdl",
};
/** The death sequences every one of them has (the same 171 sequences in each). */
const DIE = { spin: 31, spinback: 32, back: 33, leg: 34, forward: 35, die1: 36, die2: 37, die3: 38 };
for (const m of Object.values(CREW)) if (!existsSync(join(GAME, "ts", m))) throw new Error(`no ${m} in H9XASH/ts`);
for (const [x, y, z, yaw, who, how] of P.CORPSES) {
  if (!CREW[who] || DIE[how] === undefined) throw new Error(`plan.mjs CORPSES: no ${who} or ${how}`);
  ent(pointEntity("ts_model", [x, y, z + 36], { model: CREW[who], sequence: DIE[how], angles: [0, yaw, 0] }));
}
console.log(`  the dead crew: ${P.CORPSES.length} bodies`);

// ---- the fights: monsters, the boss, checkpoints, the chest (strike.mjs, msscript's strike)
const FIGHTS = strikeEntities({ S, B, ent, t, textures: { door: "door_blast2", hazard: HAZARD } });
console.log(`  fights: ${FIGHTS.placed} placed in the hangar, ${FIGHTS.groups} groups, ${FIGHTS.monsters} monsters and the boss before the difficulty`);

// ======================================== THE HULL ====================================================================================
{ // round decks 1 and 2, its aft wall the hangar's bow wall and its bow wall the bridge's aft wall (the bridge stands out of it), with the
  // doorways through them; girders and a mast on its back, a red lamp on the mast for a ship that comes down to the hangar
  const [x0, y0, z0, x1, y1, z1] = P.HULL, T = 32, skin = { sides: SCORCH, top: SCORCH, bottom: SCORCH };
  const walls = [[x0 - T, y0 - T, z0 - T, x1 + T, y1 + 16, z0], [x0 - T, y0 - T, z1, x1 + T, y1 + 16, z1 + T], [x0 - T, y0 - T, z0, x0, y1 + 16, z1], [x1, y0 - T, z0, x1 + T, y1 + 16, z1],
    [x0, y0 - T, z0, x1, y0, z1], [x0, y1, z0, x1, y1 + 16, z1]];
  for (const w of walls) for (const q of minus(w, [P.WAYS.hangarLockA, P.WAYS.corridorBridge])) add(B(q, skin));
  for (let y = y0 + 300; y < y1 - 200; y += 700) prop(B([x0 - T, y, z1 + T, x1 + T, y + 48, z1 + T + 40], RUST));
  prop(cylinder("z", [600, 5200], 10, z1 + T, z1 + T + 420, RUST, { sides: 8, snap: 1 }));
  lamp([600, 5200, z1 + T + 450], "red", 300, 9, [584, 5184, z1 + T + 420, 616, 5216, z1 + T + 436]);
}

// ======================================== THE FILE ====================================================================================
{ // space: a box of sky round it all
  const [x0, y0, z0, x1, y1, z1] = P.SPACE;
  for (const b of [[x0 - 16, y0 - 16, z1, x1 + 16, y1 + 16, z1 + 16], [x0 - 16, y0 - 16, z0 - 16, x1 + 16, y1 + 16, z0], [x0 - 16, y0 - 16, z0, x0, y1 + 16, z1], [x1, y0 - 16, z0, x1 + 16, y1 + 16, z1],
    [x0, y0 - 16, z0, x1, y0, z1], [x0, y1, z0, x1, y1 + 16, z1]]) add(B(b, "sky"));
}
// the red sun of the sky (sky.mjs), faint: it reaches in through the torn roof and the bridge's windows (the gates' leaves block it)
ent(sunLight([0, 0, 1600], { color: [255, 120, 90], brightness: 12, yaw: SUN.yaw - 180, pitch: -SUN.pitch, _diffuse_light: [60, 40, 50, 3] }));
ent(S.textureLights([0, 1800, 100], { "~dr_red": [255, 36, 20, 18], "~dr_amber": [255, 140, 40, 18] }));
ent(S.playerStart(P.SPAWNS[0], 90), P.SPAWNS.map((p) => S.playerStart(p, 90, "info_player_deathmatch")));
if (props.length) ents.push(brushEntity("func_detail", props, {}));
if (glass.length) ents.push(brushEntity("func_wall", glass, { rendermode: 2, renderamt: 50 }));
const map = { worldspawn: { wad: WADS.join(";"), skyname: SKY, MaxRange: 16000, message: "The derelict" }, brushes: world, entities: ents };
const file = join(OUT, `${NAME}.map`);
writeFileSync(file, S.writeMap(map));
writeFileSync(join(OUT, "gates.ini"), ["; The gate of this map into the adventure matches (ARP_H9Gate, docs\\ARP_GATE.txt). Press E at it, pick an adventure map, and your own game goes there.",
  "; written by export-map/adv_space_derelict_1/build.mjs (plan.mjs GATE)", "", "[gate]",
  "; in the shelter, before the sealed blast door in its east wall, facing the room", "name = Adventure Gate", `origin = ${P.GATE.at.join(" ")}`, `angle = ${P.GATE.angle}`, "",
  "; where those come out who return from an adventure", "[arrive]", `origin = ${P.GATE.at.join(" ")}`, `angle = ${P.GATE.angle}`, ""].join("\r\n"));
writeFileSync(join(OUT, "air.ini"), airIni({ map: NAME, rooms: AIR.rooms, locks: AIR.locks, made: "export-map/adv_space_derelict_1/build.mjs" }));
writeFileSync(join(OUT, `${NAME}_subbsp.txt`), ["// the ship kinds this map takes: loaded with the map, landed and launched live (h9_subbsp.cpp). The derelict's ruined hangar has two bays",
  "// (export-map/adv_space_derelict_1/build.mjs, info_h9_dock), so ships land there and it is listed as a port (ARP_H9Ships).", "maps/ships/cargoship.bsp", ""].join("\r\n"));
const total = world.length + ents.reduce((n, e) => n + (e.brushes?.length ?? 0), 0);
console.log(`${NAME}.map: ${total} brushes (${world.length} world, ${props.length} detail), ${ents.length} entities`);
const plan = M.checkPlan(map, { range: 32768 });
for (const e of (plan.errors ?? []).slice(0, 12)) console.log(`  PLAN ERROR ${e}`);
for (const w of (plan.warnings ?? []).slice(0, 8)) console.log(`  plan warn  ${w}`);

if (flags.includes("--compile")) {
  const draft = flags.includes("--draft"), hour = 3600000;
  heavyLock(`${NAME} compile`);                  // one heavy job at a time (../heavy.mjs)
  const res = M.compileMap(file, {
    wads: WADS, wadinclude: ["h9derelict", "h9port", "paradise_missing"], out: join(OUT, `${NAME}.bsp`), compilers: { folder: VHLT }, engine: "xash", format: "bsp2", threads: 6, fast: draft,
    args: { hlrad: draft ? [] : ["-chop", "128", "-texchop", "64", "-bounce", "2"] }, timeout: { hlcsg: hour, hlbsp: hour, hlvis: 2 * hour, hlrad: 3 * hour }, log: join(OUT, "compile.log"),
  });
  for (const l of res.logs) console.log(`  ${l.tool}: ${l.code} in ${l.seconds.toFixed(0)} s`);
  for (const e of res.errors) console.log(`  ERROR ${e}`);
  for (const w of res.warnings.slice(0, 14)) console.log(`  warn  ${w.slice(0, 300)}`);
  if (res.leak) console.log(`  LEAK from ${JSON.stringify(res.leak.entity)} at ${JSON.stringify(res.leak.at)} near ${JSON.stringify(res.leak.nearest)}`);
  console.log(`  ${Object.entries(res.limits ?? {}).map(([k, v]) => `${k} ${v.used}/${v.most}`).join(", ")}`);
  console.log(res.bsp ? `  ${res.bsp}` : "  NO .bsp");
  if (!res.bsp) process.exit(1);
}

if (flags.includes("--install")) {
  const running = execSync("tasklist", { encoding: "utf8" }).split(/\r?\n/).filter((l) => /HAVOC 9/i.test(l));
  if (running.length) { console.log("  NOT INSTALLED: the game is running (HAVOC 9). Close it and run --install again."); process.exit(1); }
  const bsp = join(OUT, `${NAME}.bsp`);
  if (!existsSync(bsp)) { console.log("  NOT INSTALLED: no out/" + NAME + ".bsp (build with --compile first)"); process.exit(1); }
  copyFileSync(bsp, join(GAME, "ts/maps", `${NAME}.bsp`));
  copyFileSync(join(OUT, `${NAME}_subbsp.txt`), join(GAME, "ts/maps", `${NAME}_subbsp.txt`));
  // the sky (node sky.mjs), when it has been drawn
  for (const side of ["rt", "lf", "bk", "ft", "up", "dn"]) {
    const tga = join(OUT, "gfx/env", `${SKY}${side}.tga`);
    if (existsSync(tga)) copyFileSync(tga, join(GAME, "ts/gfx/env", `${SKY}${side}.tga`));
    else console.log(`  no out/gfx/env/${SKY}${side}.tga: run node sky.mjs`);
  }
  for (const base of [join(GAME, "ts"), join(REPO, "H9ApolloRP/base")]) {
    const dir = join(base, "addons/amxmodx/configs/arp/maps", NAME);
    mkdirSync(dir, { recursive: true });
    copyFileSync(join(OUT, "air.ini"), join(dir, "air.ini"));
    copyFileSync(join(OUT, "gates.ini"), join(dir, "gates.ini"));
  }
  console.log(`  installed: ts/maps/${NAME}.bsp and _subbsp.txt, the sky, configs/arp/maps/${NAME}/air.ini and gates.ini (H9XASH and H9ApolloRP/base)`);
}
