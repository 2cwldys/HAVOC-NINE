// adv_mars v2, "the relay station": the first strike rebuilt as a tight facility in the manner of the co-op maps
// (design/coop-maps-study.md, its principles, targets and route sketch; design/strike-mars.md for the story and the enemies).
// It replaces sheet.mjs's v1 (kept for reference), which the owner found too spacious and too linear.
//
//   node msscript/maps/strike_mars/relay.mjs        writes msscript/maps/strike_mars/relay.json
//   node <smak>/packs/forge/bin.mjs check msscript/maps/strike_mars/relay.json
//   node <smak>/packs/forge/bin.mjs map msscript/maps/strike_mars/relay.json -o <folder>/adv_mars.map
//        --game <game>/ts --game <game>/valve --compile          (VHLT_DIR: the map compilers)
//
// Forge axes: x east, z south, y up; a room's box is [x0, z0, x1, z1] (wall centres: a corridor box 144 wide is 128
// between the faces). The map's: x east, y north (= -z), z up.
//
// ======================================== THE PLAN ========================================
// A Middle Sea Republic relay and mining station dug into a crater wall. Three levels:
//   L0   y 0     the landing pad (outdoors), the airlock, the security ring round the core hall, its wings
//   mid  y -64   the gantry level: the stair top, the gantries, the relay room, the control room (= the pit's ring gantry)
//   L-1  y -256  the lower works (under the ring and the core), the lab, the cistern, the pit's floor
// The landmark is the core: a 256 square machine shaft in the core hall, seen from the airlock (straight on through the
// porch) and lit red; the pit is seen before it is entered, through the relay room's window and from the gantry.
//
// Rooms (box size; clear height):
//   Z1  pad 640x480 sky (start, CP0); airlock 144x448, 144
//   Z2  ring: ring_s 1184x144, ring_w/ring_e 144x896, ring_nw/ring_ne 432x144 (all 144 high), lobby 320x304, 192
//       wings: breaker_w 256x256, breaker_e 256x256, armoury 320x256, barracks 320x320 (192 high)
//   Z3  porch 320x128 (the double door); core 896x768, 384 high: the shaft, half walls and crates in lanes, a catwalk
//       at +192 on the north wall
//   Z4  stair_down 144x448 (rise 256); landing 864x192; tunnel_a/tunnel_b 144x1792; cross_1/cross_2 576x144;
//       south_pass 864x144; pump 512x384, 192; store (secret) 256x256; sump 320x304 (dark side room);
//       service_w 416x144; valve 256x272; service_e 176x144
//   Z5  lab 640x512, 336 high (its top the stair rooms'), a catwalk at +192 on its north wall; cistern 768x640, 320 high, four pillars
//   Z6  stair_up 384x144 (rise 192); stair_top 256x144; gantry_s 144x272; relay 320x368, 224; gantry_n 144x816;
//       control 512x384, 256; ctrl_n 256x192, ctrl_w 144x256 (the hold's closets)
//   Z7  pit 1280x1536, 544 high, open to the sky; ring gantries at +192 on the west and east walls, two stairs, four
//       machine blocks 192x192x160; pit_s 144x400 (its way back to the cistern, after the boss)
//
// The route (the way on is the lit door):
//   pad -> airlock -> ring_s (either way round the ring) -> both breakers -> porch -> core (A1)
//   -> lobby -> stair_down -> landing -> tunnel_a or tunnel_b (crossed twice) -> south_pass -> pump (button)
//   -> service_w -> valve -> service_e -> lab -> cistern (B1) -> stair_up (windows over the lab) -> stair_top
//   -> gantry_s -> relay (window over the pit) -> gantry_n -> control (H1) -> pit (B2) -> chest; pit_s back to the cistern
// Loops: L1 the ring (ring_s, ring_w, ring_nw, lobby, ring_ne, ring_e, ring_s); L2 the tunnels (tunnel_a, cross_1,
//   tunnel_b, cross_2, tunnel_a); L3 lab, cistern, stair_up, stair_top, lab (a door from the stair top onto the lab's
//   catwalk, whose stair drops back to the lab floor). Shortcuts: the core's east door into ring_e (opens with A1),
//   pit_s from the pit back to the cistern (opens with B2).
//
// Encounters (base counts; the difficulty scales them). R robot grunt, M mutant, C crawler drone, F flying drone.
// P placed (info_ms_monster), S spawned (info_ms_spawn, hidden unless said). Trigger = a trigger_once box.
//   E1   airlock, ring end      3 C   P sight
//   E2   ring_w                 2 R   P sight, on guard
//   E3   ring_ne corner         3 C   S, trigger at ring_s's east corner: they come round the far corner
//   E4   barracks               3 R   P wake fired, by a trigger in ring_e or ring_ne before its door
//   E5a  breaker_w             3 R   S from ring_nw, fired by the west breaker's button
//   E5b  breaker_e             2 R + 2 C  S from ring_s and ring_e, fired by the east breaker's button
//   E6   ring_s                 4 C   S, fired by objective O1's end (both breakers): the core's outer door opens
//   A1   core (set piece 1)     w1 3 R + 3 C; w2 4 F + 2 R; w3 2 M + 3 R; the porch door locks behind
//   E7   landing                2 M   P sight
//   E8   tunnel_a               4 C   S (2 at a time) from south_pass, trigger in tunnel_a's north half
//   E9   tunnel_b / cross_2     3 M   P wake fired, when enter at cross_2's east mouth (met either way round)
//   E10  cross_1                2 R   P sight
//   E11  pump                   3 R from the valve room + 3 C from south_pass  S, fired by the pump's button that
//                               opens the way on (the same name opens the gate)
//   E12  sump (optional)        4 M   P sight; cache C2 behind them
//   E13  lab                    2 R + 2 F  S, trigger at the lab's west door
//   E14  lab, east half         4 C   S from the cistern's mouth, trigger past the benches
//   B1   cistern                spider mech, final 0, when enter; its death opens the stair up
//   E15  stair_top              2 R   P sight
//   E16  relay / gantry_n       3 F + 2 R  S, trigger at gantry_s's north end
//   H1   control (set piece 2)  60 s hold from the console button: R from ctrl_n (maxlive 4, every 3 s), C from
//                               ctrl_w (maxlive 3), 2 F at 30 s; the gantry door shuts while it runs
//   E17  pit floor, south       3 R   P sight
//   B2   pit                    the Excavator, final 1, fired by a trigger past the west gantry; the chest at the centre
// 18 encounters, 2 set pieces, 2 bosses. Placed 24, spawned 37 (61 %), besides the arena's 17 and the hold's ~20.
//
// Objectives: O1 power (enter at ring_s): two sub-objectives brk_w / brk_e (one per button) feed it, need 2; its end
//   fires core_open (the porch's outer door, and E6; a relay starts o_core). o_core: clear the hall, done by A1, fires
//   a1_done. O2 a1_done: down to the lower works, done at the landing, starts o_works. o_works: to the cistern, done by
//   B1, fires b1_done. O3 b1_done: up to the control room, done in it, starts o_hold. o_hold: the console and the hold,
//   done by H1, fires pit_open. O4 boss (enter in the pit): stop the Excavator.
// Checkpoints: cp_pad (start), cp_lobby (a1_done), cp_works (south_pass, reached), cp_lab (reached, before B1),
//   cp_top (b1_done, the stair top), cp_hold (hold_ctrl, the hold's start: inside the control room, facing the console,
//   since the gantry door is shut while it runs), cp_ctrl (pit_open, the hold's end). Each faces the way on.
// Caches: C1 armoury (start), C_landing (a1_done), C2 sump (start, behind E12), C_lab (start, before B1), secret store
//   (start), C3 two in the pit's south corners (pit_open).
//
// G3b polish (2026-12-06): textures at the corridor walls' density (about a unit a texel): the rock tunnel's rocks3 and
//   the dust's redground at scale 1 (were 2: 2 units a texel, blurred), the hazard stripe at 0.625 (a 20-unit band; it was
//   64), the stairs' treads of grating (were the forge's default tread, flagstones = mr_stone, and stretched). The forge's
//   floorFit and boxFit fit a face's u and v each on its own (wholeScale per axis, each up to a quarter off), so a face's
//   texels are not square, up to 1.67 to 1 on boiler1b: grating, hazard and the tunnels' ceilings (tunnel_roof) are given
//   size 0 in the table, which leaves them unfitted (world-aligned at their scale). The lab 336 high, so its north wall has no 16-unit strips under the stair rooms'
//   ceiling; the valve room's tank on its north wall (in the north-west corner the kit dropped its body in the doorway's
//   clearance and kept its cap, floating at 144).
// G3c (2026-12-06, the owner's first play): the pad 336 wider east, a bay for the fallen dish, which is turned square
//   with clip "auto" (its own box, 248 x 265); the crates and the tank out of the rocks; the notch over the airlock filled.
//   Wayfinding: a red lamp (light and glow) at every door held shut, green when the fire that opens it comes; a red lamp
//   over each breaker's button, green when thrown; the breaker rooms lit, a lamp in the ring facing each breaker's door;
//   a line on the HUD at the porch's door, in the lobby and at the pump's gate until those doors open. The lamps, their
//   relays and the HUD lines are SIGNALS below: the forge cannot write them, so the build adds signalEntities(plan) to
//   the forged map before compiling (build.mjs beside this sheet does the forge's `map --compile` with that step;
//   build.sh runs it under the heavy-job lock). A plain `bin.mjs map --compile` still makes a whole, playable map,
//   without the lamps, the relay and the HUD lines.
// G3d (2026-12-06): the HUD's objective line never empty: o_core (the core hall fight, from core_open to the arena's
//   end), o_works (the lower works, from the landing to the spider mech's death) and o_hold (the control room, from
//   entering it to the hold's end) between the old ones, each passing its fire on (steps 1 to 7). The pit closed in
//   with rock over the lower rooms' roofs (the forge leaves a shared wall open above the lower room). The doors' lamps a
//   local cue (light 100, 20 off the wall; was 400, 48 off). The core catwalk's stair of grating and unfitted metal
//   (stretched before). Two flyer spawns moved clear (relay_sp, lab_sp).
// MU (2026-12-06): the core hall's lights sodium (they were all alarm red: the owner's play-test found the hall and its
//   enemies flooded red and hard to read), the alert kept in red accents high on the shaft's four faces (SIGNALS.accents)
//   and the doors' red lamps; the porch stays alarm. The strike's music (MUSIC, written into the map by build.mjs).
// ================================================================================================
import { writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));

// ---- the scripts (msscript/scripts/monsters) and their bodies [width, height] ----
const ROBOT = "monsters/skeleton", MUTANT = "monsters/zombie", CRAWLER = "monsters/giantrat", FLYER = "monsters/bat", SPIDER = "monsters/spider", MECH = "monsters/boss_mech";
const BODIES = { [ROBOT]: [32, 72], [MUTANT]: [34, 88], [CRAWLER]: [32, 28], [FLYER]: [16, 16], [SPIDER]: [80, 128], [MECH]: [72, 200] };

// ---- materials (the viewer's paint) and the game's textures: as v1, chosen from TS's and H9's .wad files ----
const MATERIALS = {
  mars_rock: { pattern: "rubble", inks: ["#8a4a2e", "#5a2e1c", "#a0603a", "#6e3a24"], grid: 3, joint: 0.03, noise: 0.2, tone: 0.16 },
  mars_dust: { pattern: "earth", inks: ["#9a5a36", "#b87448", "#7a4428"], noise: 0.22, pebbles: 40 },
  tunnel_rock: { pattern: "rubble", inks: ["#7a4a34", "#4a2a1e", "#8a5a40", "#5e3a28"], grid: 4, joint: 0.04, noise: 0.2, tone: 0.14 },
  tunnel_roof: { pattern: "rubble", inks: ["#7a4a34", "#4a2a1e", "#8a5a40", "#5e3a28"], grid: 4, joint: 0.04, noise: 0.2, tone: 0.14 },
  concrete: { pattern: "coursed", inks: ["#8a8a84", "#5e5e5a", "#7a7a74"], course: 32, piece: 64, variation: 0, joint: 1, noise: 0.1, tone: 0.06 },
  concrete_floor: { pattern: "coursed", inks: ["#6e6e6a", "#4e4e4a", "#626260"], course: 64, piece: 64, variation: 0, joint: 1, noise: 0.12, tone: 0.05 },
  hazard_wall: { pattern: "coursed", inks: ["#7e7e7a", "#c8a020", "#5a5a56"], course: 32, piece: 64, variation: 0, joint: 1, noise: 0.08, tone: 0.05 },
  metal_wall: { pattern: "coursed", inks: ["#4e5458", "#2e3236", "#5e6468"], course: 32, piece: 32, variation: 0, joint: 1, noise: 0.06, tone: 0.08 },
  stair_side: { pattern: "coursed", inks: ["#4e5458", "#2e3236", "#5e6468"], course: 32, piece: 32, variation: 0, joint: 1, noise: 0.06, tone: 0.08 },
  metal_ceiling: { pattern: "coursed", inks: ["#6a6e70", "#45484a", "#7a7e80"], course: 16, piece: 64, variation: 0, joint: 1, noise: 0.05, tone: 0.04 },
  floor_plate: { pattern: "coursed", inks: ["#7a7e80", "#4a4e50", "#8a8e90"], course: 8, piece: 8, variation: 0.5, joint: 1, noise: 0.06, tone: 0.03 },
  grating: { pattern: "coursed", inks: ["#6a5a44", "#3a3028", "#7a6a50"], course: 4, piece: 4, variation: 0.5, joint: 1, noise: 0.08, tone: 0.04 },
  hazard: { pattern: "boards", inks: ["#c8a020", "#202020", "#d8b030"], course: 8, length: [8, 16], grain: 0, noise: 0.04, tone: 0.2 },
  pipes: { pattern: "boards", inks: ["#7a5a3a", "#3a2a1e", "#8a6a46"], course: 6, length: [64, 64], grain: 0.05, noise: 0.08, tone: 0.1 },
  machine: { pattern: "coursed", inks: ["#9a9e9a", "#5a5e5a", "#3a8a5a"], course: 16, piece: 24, variation: 0.3, joint: 1, noise: 0.06, tone: 0.1 },
  crate: { pattern: "boards", inks: ["#5a6a4a", "#2e3626", "#6a7a56"], course: 16, length: [32, 32], grain: 0.05, noise: 0.06, tone: 0.1 },
  tank: { pattern: "plaster", inks: ["#8a5030", "#6a3a22", "#9a6040"], noise: 0.12, stains: 0.5, flaking: 0.6 },
  pad: { pattern: "coursed", inks: ["#9a9690", "#6a6660", "#8a8680"], course: 64, piece: 64, variation: 0, joint: 1, noise: 0.08, tone: 0.06 },
  gate: { pattern: "coursed", inks: ["#5a6470", "#c8a020", "#3a4048"], course: 8, piece: 128, variation: 0, joint: 1, noise: 0.05, tone: 0.05 },
};
const TEXTURES = {
  mars_rock: { name: "canyon_bryce2", wad: "specialists.wad", scale: 2 },
  mars_dust: { name: "redground", wad: "specialists.wad" },
  tunnel_rock: { name: "rocks3", wad: "specialists.wad" },
  // the tunnels' ceilings: rocks3 unfitted (fitted, a 128-wide ceiling took 0.8 across and about 1.1 along)
  tunnel_roof: { name: "rocks3", wad: "specialists.wad", size: 0 },
  concrete: { name: "crete36", wad: "specialists.wad" },
  concrete_floor: { name: "crete33", wad: "specialists.wad" },
  hazard_wall: { name: "h_concrete4", wad: "specialists.wad" },
  metal_wall: { name: "bin", wad: "specialists.wad" },
  metal_ceiling: { name: "metal2", wad: "specialists.wad" },
  // G3d: the core catwalk's stair side (the kit's rail parts, a block from the floor to each step) and its rails: bin,
  // unfitted (fitted, its texture ran in streaks along the stair)
  stair_side: { name: "bin", wad: "specialists.wad", size: 0 },
  floor_plate: { name: "mr_floorplate", wad: "meridian.wad" },
  // size 0: not fitted, world-aligned at 1 (the forge's floorFit and boxFit fit u and v apart and stretched the stair
  // risers and decks up to 1.67 to 1; see the G3b note in the plan)
  grating: { name: "boiler1b", wad: "specialists.wad", size: 0 },
  // 32 texels at 0.625: a band 20 units (it was 64 at scale 2); unfitted, since boxFit stretched the thin rails and
  // lines up to 1.33 to 1
  hazard: { name: "stripes2", wad: "h9_meridian.wad", scale: 0.625, size: 0 },
  pipes: { name: "pipes1a", wad: "specialists.wad" },
  machine: { name: "comp3c", wad: "specialists.wad" },
  crate: { name: "crate02", wad: "h9_meridian.wad" },
  tank: { name: "metal_rusty5ccc", wad: "specialists.wad" },
  pad: { name: "crete28", wad: "specialists.wad" },
  "*gate": { name: "door005", wad: "specialists.wad", scale: 2 },
};

// ---- helpers ----
const B = (x0, z0, x1, z1, y0, height, mat, walkable) => ({ box: [x0, z0, x1, z1], y0, height, mat, ...(walkable ? { walkable: true } : {}) });
/** A square crate stack: n crates of side s at (x, z) on floor y. */
const crates = (x, z, s, n, y) => Array.from({ length: n }, (_, i) => B(x - s / 2, z - s / 2, x + s / 2, z + s / 2, y + i * s, s, "crate"));
/** A straight stair of blocks on floor y rising `rise` toward side `toward`, risers of 16, with hand rails when asked. */
function stairBlocks(x0, z0, x1, z1, y, rise, toward, rails = false) {
  const n = Math.ceil(rise / 16), out = [], along = toward === "e" || toward === "w" ? x1 - x0 : z1 - z0, tread = along / n;
  for (let i = 0; i < n; i++) {
    const h = Math.min(rise, (i + 1) * 16), a = i * tread, b = (i + 1) * tread;
    if (toward === "e") out.push(B(x0 + a, z0, x0 + b, z1, y, h, "grating", true));
    if (toward === "w") out.push(B(x1 - b, z0, x1 - a, z1, y, h, "grating", true));
    if (toward === "s") out.push(B(x0, z0 + a, x1, z0 + b, y, h, "grating", true));
    if (toward === "n") out.push(B(x0, z1 - b, x1, z1 - a, y, h, "grating", true));
    if (rails && (toward === "e" || toward === "w")) {
      const u0 = toward === "e" ? x0 + a : x1 - b, u1 = toward === "e" ? x0 + b : x1 - a;
      out.push(B(u0, z0, u1, z0 + 8, y + h, 40, "hazard"), B(u0, z1 - 8, u1, z1, y + h, 40, "hazard"));
    }
    if (rails && (toward === "n" || toward === "s")) {
      const v0 = toward === "s" ? z0 + a : z1 - b, v1 = toward === "s" ? z0 + b : z1 - a;
      out.push(B(x0, v0, x0 + 8, v1, y + h, 40, "hazard"), B(x1 - 8, v0, x1, v1, y + h, 40, "hazard"));
    }
  }
  return out;
}
const L0 = 0, MID = -64, LOW = -256;
/** A service tunnel on side `k` (-1 west, 1 east): runs 1 and 3 at |x| 288..432, run 2 and the junctions out to |x| 560. */
function tunnel(t, k) {
  const X = (a, b) => (k < 0 ? [-b, -a] : [a, b]), box = (a, b, z0, z1) => { const [x0, x1] = X(a, b); return [x0, z0, x1, z1]; };
  const pipes = { shape: "kit", type: "pipes", place: "wall", side: k < 0 ? "w" : "e", span: 0.95, n: 2, radius: 5, y: 112 };
  const T = { mood: "warm", brightness: 0.6, mat: ROCK };
  return [
    room(`tunnel_${t}1`, `Service tunnel ${t.toUpperCase()}, north`, box(288, 432, -1200, -320), LOW, 144, { ...T, shapes: [pipes], purpose: "a service tunnel", state: "dim amber", play: "from the landing south" }),
    room(`j_${t}1`, `Junction ${t.toUpperCase()}1`, box(288, 560, -320, -176), LOW, 144, { ...T, shapes: [lamp(k < 0 ? "w" : "e", 0.5, 112)], purpose: "where cross-passage 1 meets the tunnel", state: "a lamp", play: "the jog" }),
    room(`tunnel_${t}2`, `Service tunnel ${t.toUpperCase()}, middle`, box(416, 560, -176, 208), LOW, 144, { ...T, shapes: [pipes], purpose: "a service tunnel", state: "dim amber", play: k < 0 ? "E8's crawlers come up it" : "the sump opens east" }),
    room(`j_${t}2`, `Junction ${t.toUpperCase()}2`, box(288, 560, 208, 352), LOW, 144, { ...T, shapes: [lamp(k < 0 ? "w" : "e", 0.5, 112)], purpose: "where cross-passage 2 meets the tunnel", state: "a lamp", play: "the jog" }),
    room(`tunnel_${t}3`, `Service tunnel ${t.toUpperCase()}, south`, box(288, 432, 352, 592), LOW, 144, { ...T, purpose: "a service tunnel", state: "dim amber", play: "to the south passage" }),
  ];
}
const IND = { wall: "metal_wall", floor: "floor_plate", ceiling: "metal_ceiling" };
const HAZ = { wall: "hazard_wall", floor: "concrete_floor", ceiling: "metal_ceiling" };
const CON = { wall: "concrete", floor: "concrete_floor", ceiling: "metal_ceiling" };
const ROCK = { wall: "tunnel_rock", floor: "mars_dust", ceiling: "tunnel_roof" };
const room = (id, name, box, y0, height, extra) => ({ id, name, type: "room", box, y0, height, covering: "indoors: a flat ceiling", ...extra });
/** A lamp on a wall: the lit way on. */
const lamp = (side, at, y) => ({ shape: "kit", type: "lamp", place: "wall", side, at, y });
/** A lamp centred at `at` (the kit's wall frame is `span` 0.8 of the wall unless a length is given, and the lamp stands
 *  in its middle: lamp() off the middle of a long wall slides toward it). */
const lampAt = (side, at, y) => ({ shape: "kit", type: "lamp", place: "wall", side, at, y, length: 40 });
const blocks = (...boxes) => ({ shape: "blocks", boxes });

// ---- the rooms ----
const rooms = [
  // Z1 the landing pad and the airlock
  // G3c: 336 wider east, a bay for the fallen dish (goldsrc.models) clear of the walk to the airlock and of the rocks;
  // the crates and the tank inside the rocks' reach (the rocks come up to about 0.9 of their depth from the wall); the
  // notch over the airlock filled (the forge makes a wall two rooms share once, to the lower room's top: above the
  // airlock's roof the pad's north wall was open to the sky, 144 wide)
  { id: "pad", name: "Landing pad", type: "outdoor", box: [-320, 1040, 656, 1520], y0: L0, height: 448, sky: true,
    mat: { wall: "mars_rock", floor: "pad" },
    shapes: [{ shape: "rocks", sides: ["w", "s", "e"], depth: 112, spacing: 176, reach: 0.7 },
      blocks(B(-176, 1104, -160, 1360, L0, 4, "hazard"), B(160, 1104, 176, 1360, L0, 4, "hazard"), ...crates(-196, 1384, 48, 2, L0), ...crates(-148, 1384, 48, 1, L0), B(168, 1344, 232, 1408, L0, 96, "tank"),
        B(-80, 1040, 80, 1056, 144, 304, "mars_rock"))], // the fill 8 proud of the wall: the gap is sky in the wall's plane
    purpose: "where the drop ship set the team down", state: "dust over the pad, the beacon dark", play: "the start, CP0; the airlock is north" },
  room("airlock", "Airlock", [-72, 592, 72, 1040], L0, 144, { mood: "cold", mat: HAZ,
    shapes: [{ shape: "kit", type: "pipes", place: "ceiling", n: 2, radius: 5 }, lamp("n", 0.5, 112)],
    purpose: "the pressure lock into the station", state: "both doors jammed open", play: "E1: crawler drones at the inner end" }),

  // Z2 the security ring and its wings
  room("ring_s", "Ring, south", [-592, 448, 592, 592], L0, 144, { mood: "sodium", mat: HAZ,
    shapes: [{ shape: "kit", type: "pipes", place: "wall", side: "s", span: 0.9, n: 2, radius: 5, y: 120 }],
    purpose: "the ring's south side", state: "alarm lights dead", play: "two ways round; O1 starts here; E6 comes here" }),
  room("ring_w", "Ring, west", [-592, -448, -448, 448], L0, 144, { mood: "sodium", mat: HAZ,
    // G3c: a lamp on the inner wall facing the west breaker's door
    shapes: [{ shape: "kit", type: "pipes", place: "wall", side: "w", span: 0.9, n: 2, radius: 5, y: 120 }, lampAt("e", 0.143, 112)],
    purpose: "the west side of the ring", state: "robots on guard", play: "E2; the west breaker and the armoury open off it" }),
  room("ring_e", "Ring, east", [448, -448, 592, 448], L0, 144, { mood: "sodium", mat: HAZ,
    // G3c: a lamp on the inner wall facing the east breaker's door
    shapes: [{ shape: "kit", type: "pipes", place: "wall", side: "e", span: 0.9, n: 2, radius: 5, y: 120 }, lampAt("w", 0.857, 112)],
    purpose: "the east side of the ring", state: "the barracks door stands open", play: "E4 wakes; the east breaker; the core's east door" }),
  room("ring_nw", "Ring, north-west", [-592, -592, -160, -448], L0, 144, { mood: "sodium", mat: HAZ,
    purpose: "the ring's north-west run", state: "empty", play: "E5a comes from here" }),
  room("ring_ne", "Ring, north-east", [160, -592, 592, -448], L0, 144, { mood: "sodium", mat: HAZ,
    purpose: "the ring's north-east run", state: "empty", play: "E3 comes round this corner" }),
  room("lobby", "Lift lobby", [-160, -752, 160, -448], L0, 192, { mood: "sodium", brightness: 1.3, mat: IND,
    shapes: [{ shape: "kit", type: "console", place: "wall", side: "w", at: 0.5, width: 96, depth: 28, height: 40 }, lamp("n", 0.5, 160)],
    purpose: "the lobby over the stair to the lower works", state: "the stair gate is locked down", play: "CP1 after A1; the way down" }),
  // G3c: the breaker rooms lit (the way on: a lamp over the breaker's console, the console clear of the tank)
  room("breaker_w", "West breaker room", [-848, -448, -592, -192], L0, 192, { mood: "sodium", brightness: 1.3, mat: IND,
    shapes: [{ shape: "kit", type: "console", place: "wall", side: "w", at: 0.667, width: 96, length: 96, depth: 28, height: 40 }, { shape: "kit", type: "tank", place: "corner", corner: "nw", radius: 28, height: 112 },
      lampAt("w", 0.667, 150)],
    purpose: "a breaker for the core's power", state: "tripped", play: "a button on the west wall: O1, E5a" }),
  room("breaker_e", "East breaker room", [592, 192, 848, 448], L0, 192, { mood: "sodium", brightness: 1.3, mat: IND,
    shapes: [{ shape: "kit", type: "console", place: "wall", side: "e", at: 0.4, width: 96, length: 96, depth: 28, height: 40 }, { shape: "kit", type: "tank", place: "corner", corner: "se", radius: 28, height: 112 },
      lampAt("e", 0.4, 150)],
    purpose: "the second breaker", state: "tripped", play: "a button on the east wall: O1, E5b" }),
  room("armoury", "Armoury", [-912, 192, -592, 448], L0, 192, { mood: "sodium", brightness: 0.6, mat: IND,
    shapes: [{ shape: "kit", type: "crates", place: "corner", corner: "sw", n: 3, size: 48 }, { shape: "kit", type: "crates", place: "corner", corner: "nw", n: 2, size: 48 }],
    purpose: "the guards' armoury", state: "racks half emptied", play: "cache C1" }),
  room("barracks", "Barracks", [592, -448, 912, -128], L0, 192, { mood: "sodium", brightness: 0.5, mat: IND,
    shapes: [blocks(B(640, -432, 864, -384, L0, 40, "crate"), B(640, -192, 864, -144, L0, 40, "crate"), B(800, -320, 864, -256, L0, 72, "metal_wall"))],
    purpose: "the guards' bunks", state: "three robots stand in the dark", play: "E4: they come when the team passes" }),

  // Z3 the porch and the core hall
  room("porch", "Core porch", [-160, 320, 160, 448], L0, 160, { mood: "alarm", brightness: 0.8, mat: HAZ,
    purpose: "the double door into the core hall", state: "the outer door is held shut until the power is back", play: "the arena locks its inner door" }),
  // MU: sodium (was alarm on every light); the red is SIGNALS.accents on the shaft and the doors' lamps
  room("core", "Core hall", [-448, -448, 448, 320], L0, 384, { mood: "sodium", brightness: 0.95, mat: CON,
    shapes: [
      // the core shaft (the landmark) and its hazard skirt
      blocks(B(-128, -192, 128, 64, L0, 384, "machine"), B(-144, -208, 144, 80, L0, 8, "hazard"),
        // half walls that cut the hall into lanes
        B(-320, -80, -288, 112, L0, 64, "concrete"), B(288, -80, 320, 112, L0, 64, "concrete"),
        B(-96, 176, 96, 208, L0, 64, "concrete"),
        // crate stacks: two by the porch, two clear of the catwalk on the north wall
        ...crates(-336, 224, 64, 2, L0), ...crates(336, 224, 64, 1, L0), ...crates(-336, -256, 64, 1, L0), ...crates(336, -256, 64, 2, L0)),
      // G3d: the catwalk's steps of grating and its stair's side and rails of stair_side, both unfitted (the kit gives a step its
      // room's wall, crete36, and the side the forge's rail texture, both fitted and stretched)
      { shape: "kit", type: "catwalk", place: "wall", side: "n", at: 0.5, span: 0.85, y: 192, width: 96, stair: "start", spacing: 128, mat: { tread: "grating", rail: "stair_side" } },
      { shape: "kit", type: "pipes", place: "wall", side: "s", span: 0.8, n: 2, radius: 6, y: 300 }],
    purpose: "the station's core: the relay's power plant", state: "the shaft hums red; robots gather when the power comes on", play: "A1, three waves; its exits open north (the stair) and east (back to the ring)" }),

  // Z4 the lower works
  { id: "stair_down", name: "Stair down", type: "stair", box: [-72, -1200, 72, -752], y0: LOW, height: 416, climb: { from: "n", to: "s", rise: 256 },
    covering: "indoors", mood: "warm", mat: { ...HAZ, tread: "grating" }, purpose: "down to the lower works", state: "empty", play: "the way on after A1" },
  room("landing", "Works landing", [-432, -1392, 432, -1200], LOW, 160, { mood: "warm", brightness: 0.8, mat: ROCK,
    shapes: [{ shape: "kit", type: "crates", place: "corner", corner: "nw", n: 2, size: 48 }, { shape: "kit", type: "tank", place: "corner", corner: "ne", radius: 32, height: 112 }],
    purpose: "the foot of the stair", state: "two changed miners", play: "E7; O2 ends here; a cache after A1; two tunnels south" }),
  // the two service tunnels, each in three runs that jog 128 sideways at the cross-passages' junctions: no line
  // down a tunnel is longer than a run and its junction
  ...tunnel("a", -1),
  ...tunnel("b", 1),
  room("cross_1", "Cross-passage 1", [-288, -320, 288, -176], LOW, 144, { mood: "warm", brightness: 0.6, mat: ROCK,
    shapes: [blocks(B(-48, -304, 48, -256, LOW, 48, "crate"))], purpose: "joins the tunnels", state: "two robots", play: "E10" }),
  room("cross_2", "Cross-passage 2", [-288, 208, 288, 352], LOW, 144, { mood: "warm", brightness: 0.6, mat: ROCK,
    purpose: "joins the tunnels again", state: "mutants lie in the dark", play: "E9" }),
  room("south_pass", "South passage", [-432, 592, 432, 736], LOW, 144, { mood: "warm", mat: ROCK,
    shapes: [lamp("s", 0.5, 112)], purpose: "the tunnels meet before the pump room", state: "lit", play: "cp_works" }),
  room("pump", "Pump room", [-256, 736, 256, 1120], LOW, 192, { mood: "warm", brightness: 1.1, mat: CON,
    shapes: [{ shape: "kit", type: "tank", place: "corner", corner: "sw", radius: 40, height: 144 }, { shape: "kit", type: "tank", place: "corner", corner: "nw", radius: 40, height: 144 },
      blocks(B(-48, 864, 48, 992, LOW, 96, "machine"), B(96, 1040, 208, 1088, LOW, 48, "crate")), lamp("e", 0.55, 160)],
    purpose: "the pumps that keep the works dry", state: "the gate east is shut", play: "the button opens the gate east and brings E11" }),
  room("store", "Hidden store", [-512, 800, -256, 1056], LOW, 128, { mood: "warm", brightness: 0.4, mat: IND,
    shapes: [{ shape: "kit", type: "crates", place: "corner", corner: "sw", n: 3, size: 48 }],
    purpose: "a miner's stash", state: "behind a false panel", play: "the secret: a cache" }),
  room("sump", "Sump", [560, -96, 880, 208], LOW, 160, { mood: "warm", brightness: 0.35, mat: ROCK,
    shapes: [blocks(B(688, -80, 864, 32, LOW, 16, "tank"))], purpose: "the flooded sump", state: "four mutants in the dark", play: "E12; cache C2 at the back" }),
  room("service_w", "Service run", [256, 880, 672, 1024], LOW, 144, { mood: "warm", mat: HAZ,
    purpose: "out of the pump room", state: "pipes along it", play: "the way east" }),
  room("valve", "Valve room", [672, 816, 928, 1088], LOW, 192, { mood: "warm", brightness: 0.7, mat: IND,
    // G3c: the tank and the machine out of the doors' widths (the tank's body had come 17 into the west door's, the machine 8 into the east's)
    shapes: [{ shape: "kit", type: "tank", place: "wall", side: "n", at: 0.7, radius: 40, height: 144 }, blocks(B(832, 1016, 896, 1080, LOW, 96, "machine"))],
    purpose: "the valves between the works and the lab", state: "robots come from here", play: "E11's robots" }),
  room("service_e", "Lab run", [928, 880, 1104, 1024], LOW, 144, { mood: "cold", mat: HAZ,
    shapes: [lamp("e", 0.5, 112)], purpose: "into the lab", state: "cold light ahead", play: "the way on" }),

  // Z5 the lab and the cistern
  room("lab", "Laboratory", [1104, 528, 1744, 1040], LOW, 336, { mood: "cold", mat: IND,
    shapes: [
      // the catwalk on the north wall, built of blocks (the kit leaves out a deck that stands in a doorway): its deck
      // from the west wall under the stair head's door, a rail on its edge, its stair down east along the wall
      blocks(B(1112, 536, 1488, 632, MID - 16, 16, "grating", true), B(1112, 616, 1488, 632, MID, 40, "hazard"),
        ...[1200, 1344, 1472].map((x) => B(x, 616, x + 16, 632, LOW, 176, "metal_wall")),
        ...stairBlocks(1488, 536, 1680, 632, LOW, 192, "w", true)),
      // benches and partitions in rows
      blocks(B(1232, 752, 1488, 800, LOW, 40, "machine"), B(1360, 880, 1616, 928, LOW, 40, "machine"), B(1232, 960, 1264, 1024, LOW, 88, "metal_wall"),
        B(1520, 672, 1552, 784, LOW, 88, "metal_wall"), B(1616, 960, 1696, 1024, LOW, 72, "crate")),
      lamp("e", 0.25, 256)],
    purpose: "the research lab", state: "benches overturned, the cistern door open", play: "E13, E14; CP2 before the cistern; a catwalk above" }),
  room("cistern", "Cistern", [1744, 144, 2512, 784], LOW, 320, { mood: "cold", brightness: 0.85, mat: { wall: "concrete", floor: "concrete_floor", ceiling: "metal_ceiling" },
    shapes: [blocks(B(1904, 240, 2032, 368, LOW, 320, "concrete"), B(2224, 240, 2352, 368, LOW, 320, "concrete"), B(1904, 560, 2032, 688, LOW, 320, "concrete"), B(2224, 560, 2352, 688, LOW, 320, "concrete"),
      B(2096, 656, 2160, 720, LOW, 64, "tank"))],
    purpose: "the water cistern", state: "the spider mech nests here", play: "B1; its death opens the stair up" }),
  room("stair_foot", "Stair foot", [1664, 384, 1744, 528], LOW + 16, 144, { mood: "cold", mat: HAZ, purpose: "the foot of the stair up", state: "the cistern's gate", play: "a step before the treads" }),
  { id: "stair_up", name: "Stair up", type: "stair", box: [1360, 384, 1664, 528], y0: LOW, height: 336, climb: { from: "e", to: "w", rise: 192 },
    covering: "indoors", mood: "cold", mat: { ...HAZ, tread: "grating" }, purpose: "up to the gantries", state: "windows over the lab", play: "the way on after B1" },

  // Z6 the gantry level and the control room
  room("stair_top", "Stair head", [1104, 384, 1360, 528], MID, 144, { mood: "sodium", mat: IND,
    purpose: "the head of the stair", state: "a door onto the lab's catwalk", play: "CP3 after B1; E15" }),
  room("gantry_s", "South gantry", [1104, 112, 1248, 384], MID, 144, { mood: "sodium", mat: HAZ,
    purpose: "the gantry north", state: "grating", play: "E16's trigger" }),
  room("relay", "Relay room", [1104, -256, 1424, 112], MID, 224, { mood: "cold", brightness: 0.9, mat: IND,
    shapes: [{ shape: "kit", type: "console", place: "wall", side: "e", at: 0.5, width: 128, depth: 28, height: 40 }, blocks(B(1232, -32, 1296, 32, MID, 128, "machine"))],
    purpose: "the station's relay", state: "the dish's console dark; the pit below its window", play: "E16; the pit seen first" }),
  room("gantry_n", "North gantry", [960, -912, 1104, -96], MID, 144, { mood: "sodium", mat: HAZ,
    purpose: "the gantry to the control room", state: "the pit's wall on its east side", play: "the way on" }),
  room("control", "Control room", [592, -1296, 1104, -912], MID, 256, { mood: "sodium", brightness: 1.2, mat: IND,
    shapes: [{ shape: "kit", type: "console", place: "wall", side: "w", at: 0.6, width: 160, depth: 28, height: 40 },
      blocks(B(752, -1168, 816, -1104, MID, 72, "machine"), B(880, -1056, 944, -992, MID, 72, "machine"), ...crates(992, -1216, 48, 2, MID)), lamp("e", 0.5, 224)],
    purpose: "the pit's control room", state: "the gate console waits", play: "H1, the hold; CP4 after it" }),
  room("ctrl_n", "Control store", [720, -1488, 976, -1296], MID, 160, { mood: "sodium", brightness: 0.3, mat: IND,
    purpose: "a store off the control room", state: "dark", play: "H1's robots come from here" }),
  room("ctrl_w", "Cable duct", [448, -1232, 592, -976], MID, 160, { mood: "sodium", brightness: 0.3, mat: IND,
    purpose: "a cable duct", state: "dark", play: "H1's crawlers come from here" }),

  // Z7 the pit
  { id: "pit", name: "Excavation pit", type: "room", box: [1104, -1792, 2384, -256], y0: LOW, height: 544, sky: true,
    mat: { wall: "mars_rock", floor: "mars_dust" },
    shapes: [blocks(
      // the ring gantries, +192 over the floor (the control room's floor), 128 deep
      B(1104, -1792, 1232, -256, MID - 16, 16, "grating", true), B(2256, -1792, 2384, -256, MID - 16, 16, "grating", true),
      // rails on their inner edges, open where the stairs come up
      B(1232, -1792, 1248, -512, MID, 40, "hazard"), B(1232, -384, 1248, -256, MID, 40, "hazard"),
      B(2240, -1792, 2256, -1664, MID, 40, "hazard"), B(2240, -1536, 2256, -256, MID, 40, "hazard"),
      // two stairs down to the floor
      ...stairBlocks(1248, -512, 1536, -384, LOW, 192, "w", true), ...stairBlocks(1952, -1664, 2240, -1536, LOW, 192, "e", true),
      // the gantries' legs
      ...[-1664, -1152, -640].flatMap((z) => [B(1216, z - 16, 1232, z + 16, LOW, 176, "metal_wall"), B(2256, z - 16, 2272, z + 16, LOW, 176, "metal_wall")]),
      // the four machine blocks: cover, and what stops a charge
      B(1440, -1376, 1632, -1184, LOW, 160, "machine"), B(1856, -1376, 2048, -1184, LOW, 160, "machine"),
      B(1440, -864, 1632, -672, LOW, 160, "machine"), B(1856, -864, 2048, -672, LOW, 160, "machine"),
      // a hazard line round the boss's ground
      B(1504, -1712, 1984, -1696, LOW, 2, "hazard"),
      // G3d: the pit closed in. The forge makes a wall two rooms share only to the lower room's top and leaves the rest
      // open in the wall's plane, so the outsides of the control room, the north gantry, the relay room and the drain
      // showed over it. Rock 16 thick, 8 proud of the pit's wall face (no flicker), from each roof to the pit's top (288)
      B(1104, -912, 1120, -264, 80, 208, "mars_rock"),     // over the north gantry (top 80; its window is under it)
      B(1104, -1312, 1120, -912, 192, 96, "mars_rock"),    // over the control room (top 192; the pit gate's top is 160)
      B(1120, -272, 1440, -256, 160, 128, "mars_rock"),    // over the relay room (top 160)
      B(1800, -272, 1960, -256, -16, 304, "mars_rock"))],  // over the drain (top -16; its gate's top is -32)
    purpose: "the excavation pit, open to the sky", state: "the Excavator waits at its north end", play: "B2; charge lanes between the blocks; the gantries to shoot from; the chest at the centre" },
  room("pit_s", "Pit drain", [1808, -256, 1952, 144], LOW, 240, { mood: "cold", brightness: 0.5, mat: ROCK,
    purpose: "the drain from the pit to the cistern", state: "shut until the Excavator falls", play: "the way back" }),
];

// ---- doors ----
const D = (a, b, extra = {}) => ({ a, b, width: 128, height: 128, ...extra });
const doors = [
  D("pad", "airlock", { width: 128, height: 128 }),
  D("airlock", "ring_s"),
  D("ring_s", "ring_w"), D("ring_s", "ring_e"),
  D("ring_w", "ring_nw"), D("ring_e", "ring_ne"),
  D("ring_nw", "lobby"), D("ring_ne", "lobby"),
  D("ring_w", "breaker_w", { width: 112 }), D("ring_w", "armoury", { width: 112 }),
  D("ring_e", "barracks", { width: 112 }), D("ring_e", "breaker_e", { width: 112 }),
  // the porch: its outer door opens with O1, its inner door is the arena's
  D("ring_s", "porch", { type: "gate", name: "core_open", width: 144 }),
  D("porch", "core", { type: "gate", name: "core_lock", starts_open: true, width: 144 }),
  D("core", "lobby", { type: "gate", name: "core_n", width: 128 }),
  D("core", "ring_e", { type: "gate", name: "core_e", width: 112, at: 0.3 }),
  D("lobby", "stair_down", { type: "gate", name: "works_gate", y: L0 }),
  D("stair_down", "landing", { y: LOW }),
  ...["a", "b"].flatMap((t) => [D("landing", `tunnel_${t}1`), D(`tunnel_${t}1`, `j_${t}1`), D(`j_${t}1`, `tunnel_${t}2`), D(`tunnel_${t}2`, `j_${t}2`), D(`j_${t}2`, `tunnel_${t}3`), D(`tunnel_${t}3`, "south_pass")]),
  D("j_a1", "cross_1"), D("cross_1", "j_b1"), D("j_a2", "cross_2"), D("cross_2", "j_b2"),
  D("south_pass", "pump", { width: 144 }),
  D("pump", "store", { type: "secret", width: 64, height: 96 }),
  D("tunnel_b2", "sump", { width: 112 }),
  D("pump", "service_w", { type: "gate", name: "pump_out" }),
  D("service_w", "valve"), D("valve", "service_e"),
  D("service_e", "lab"),
  D("lab", "cistern", { width: 144, height: 160, at: 0.5 }),
  D("cistern", "stair_foot", { type: "gate", name: "cistern_out", width: 112, height: 144, y: LOW + 16 }),
  D("stair_foot", "stair_up", { width: 112, height: 144, y: LOW + 16 }),
  D("stair_up", "stair_top", { y: MID }),
  // the stair's window over the lab, and the stair head's door onto the lab's catwalk
  D("stair_up", "lab", { type: "window", width: 128, height: 64, y: -128, at: 0.55 }),
  D("stair_top", "lab", { y: MID, width: 96, at: 0.45 }),
  D("stair_top", "gantry_s", { y: MID }),
  D("gantry_s", "relay", { y: MID }),
  D("relay", "pit", { type: "window", width: 160, height: 80, y: MID + 48, at: 0.8 }),
  D("relay", "gantry_n", { y: MID, width: 112 }),
  D("gantry_n", "pit", { type: "window", width: 192, height: 64, y: MID + 56, at: 0.55 }),
  D("gantry_n", "control", { type: "gate", name: "ctrl_in", starts_open: true, y: MID }),
  D("control", "ctrl_n", { y: MID, width: 112 }), D("control", "ctrl_w", { y: MID, width: 112 }),
  D("control", "pit", { type: "gate", name: "pit_open", width: 128, height: 224, y: MID }),
  D("pit", "pit_s", { type: "gate", name: "pit_back", width: 128, height: 224, y: LOW }),
  D("pit_s", "cistern", { width: 128, height: 224, y: LOW }),
];

// ---- the strike and its wiring ----
const wave = (n, monster, count, x, z, extra = {}) => ({ arena: "arena_core", wave: n, monster, count, x, z, spread: 48, ...extra });
const placed = (name, room, x, z, monster, extra = {}) => ({ room, x, z, monster, ...(name ? { name } : {}), wake: "sight", ...extra });
const spawn = (name, room, x, z, monster, count, extra = {}) => ({ name, room, x, z, monster, count, spread: 40, hidden: 1, ...extra });
const trigger = (target, room, box, extra = {}) => ({ room, ...(box ? { box } : {}), target, height: 128, ...extra });

const goldsrc = {
  sky_box: false,
  sky: "rally01",
  sun: { color: [255, 206, 168], brightness: 220, pitch: -58, yaw: 35 },
  starts: 4,
  bodies: BODIES,
  materials: TEXTURES,
  targets: { width: [200, 260], corridor_width: [112, 160], headroom: [128, 176], corridor_headroom: [128, 176], sight: [600, 800], corridors: [30, 100] },
  checkpoints: [
    { room: "pad", x: 0, z: 1360, radius: 144, id: "cp_pad", toward: "airlock" },
    { room: "lobby", x: 0, z: -640, radius: 112, id: "a1_done", when: "fired", toward: "stair_down" },
    { room: "south_pass", x: 0, z: 664, radius: 112, id: "cp_works", toward: "pump" },
    { room: "lab", x: 1632, z: 720, radius: 112, id: "cp_lab", toward: "cistern" },
    { room: "stair_top", x: 1232, z: 456, radius: 96, id: "b1_done", when: "fired", toward: "gantry_s" },
    // the hold's: on when the console's button fires hold_ctrl (the hold's own name), so a player who dies while the
    // gantry door is shut comes back inside, facing the console on the west wall; radius over the whole room
    { room: "control", x: 1008, z: -1040, radius: 288, id: "hold_ctrl", when: "fired", heading: 270 },
    { room: "control", x: 800, z: -1000, radius: 112, id: "pit_open", when: "fired", toward: "pit" },
  ],
  arenas: [
    { room: "core", name: "arena_core", inset: 64, doors: ["core_lock"], exits: ["core_n", "core_e", "works_gate"], target: "o_core", wave_gap: 4,
      message: "The core hall seals. Robots on every side" },
  ],
  waves: [
    wave(1, ROBOT, 3, -224, -288, { heading: 180 }), wave(1, CRAWLER, 3, 224, -288, { heading: 180 }),
    wave(2, FLYER, 4, 0, -288, { heading: 180, delay: 1 }), wave(2, ROBOT, 2, -384, 0, { heading: 90 }),
    wave(3, MUTANT, 2, 384, 0, { heading: 270 }), wave(3, ROBOT, 3, 0, 264, { heading: 0, delay: 2 }),
  ],
  bosses: [
    { room: "cistern", name: "boss_spider", monster: SPIDER, title: "Spider mech", x: 2128, z: 464, radius: 520, height: 256, exits: ["cistern_out"], target: "o_works", final: 0, heading: 270 },
    { room: "pit", name: "boss_pit", monster: MECH, title: "Excavator", x: 1744, z: -1536, radius: 960, height: 560, when: "fired", exits: ["pit_back"], final: 1, heading: 180, target: "b2_done",
      chest: { x: 1744, z: -1024, heading: 180 } },
  ],
  triggers: [
    trigger("ring_ne_sp", "ring_s", [448, 448, 592, 592]),                     // E3
    trigger("barracks_wake", "ring_e", [448, -48, 592, 16]),                   // E4, from the south
    trigger("barracks_wake", "ring_ne", [368, -592, 432, -448]),               // E4, from the north
    trigger("a1_done", "landing", [-128, -1392, 128, -1216]),                  // O2 done
    trigger("tunnel_a_sp", "tunnel_a1", [-432, -720, -288, -656]),              // E8
    trigger("lab_sp", "lab", [1120, 864, 1184, 1040]),                         // E13
    trigger("lab_c", "lab", [1504, 528, 1568, 1040], { height: 96 }),          // E14
    trigger("relay_sp", "gantry_s", [1104, 112, 1248, 176]),                   // E16
    trigger("b1_done", "control", [592, -976, 1104, -912]),                    // O3 done
    trigger("boss_pit", "pit", [1264, -1792, 2240, -256], { height: 544 }),    // B2
    // G3c wayfinding: a line on the HUD (a game_text, written by signalEntities below) to whoever stands at a door held
    // shut by an objective, again every 15 s; each trigger is taken out (a relay's killtarget) when the door opens
    trigger("hint_power_porch", "ring_s", [-96, 448, 96, 528], { name: "hint_power", once: false, wait: 15, delay: 3 }),
    trigger("hint_power_lobby", "lobby", null, { name: "hint_power", once: false, wait: 15, height: 192 }),
    trigger("hint_pump_text", "pump", [96, 752, 240, 1104], { name: "hint_pump", once: false, wait: 15, height: 192 }),
  ],
  buttons: [
    // G3c: each breaker's button over its console's screen, under its lamp (the west one stood bare on the wall, the east
    // one on the north wall away from its console)
    { room: "breaker_w", side: "w", at: 0.656, y: 84, size: 24, target: "brk_w" },
    { room: "breaker_e", side: "e", at: 0.406, y: 84, size: 24, target: "brk_e" },
    { room: "pump", side: "e", at: 0.25, y: 56, size: 24, target: "pump_out" },
    { room: "control", side: "w", at: 0.3, y: 56, size: 24, target: "hold_ctrl", locked_by: undefined },
  ],
  objectives: [
    { name: "power", room: "ring_s", x: 0, z: 520, when: "enter", radius: 200, height: 128, need: 2, step: 1,
      message: "Restore power to the core hall. Throw the breakers in the west and east wings", done: "Power is back and the core hall door is open", target: "core_open" },
    { name: "brk_w", room: "breaker_w", when: "start", need: 1, done: "The west breaker is on", target: "power" },
    { name: "brk_e", room: "breaker_e", when: "start", need: 1, done: "The east breaker is on", target: "power" },
    // G3d: every stretch of the route has a running objective, so the HUD line is never empty. The fights' ends feed
    // objectives that pass the fire on: o_core (started by core_open) ends when the arena is cleared and fires a1_done;
    // o_works (started by a1_done's end) ends when the spider mech dies and fires b1_done; o_hold (started by b1_done's
    // end) ends when the hold is held and fires pit_open. Each passes it through a relay (<name>_next, SIGNALS.relays):
    // targeting the next objective by name would list this one's done words under it on the line for good (that is
    // for sub-objectives), and the relay's frame puts the next one's message on the screen after this one's done words.
    { name: "o_core", room: "core", x: 0, z: 128, when: "fired", need: 1, step: 2, message: "The core hall door is open. Go in and clear the hall", done: "The core hall is clear", target: "o_core_next" },
    { name: "a1_done", room: "lobby", x: 0, z: -560, when: "fired", need: 1, step: 3, message: "The stair gate is open. Go down to the lower works", done: "You are in the lower works", target: "a1_done_next" },
    { name: "o_works", room: "landing", x: 0, z: -1300, when: "fired", need: 1, step: 4, message: "Take the tunnels south to the pump room. Then go east through the lab to the cistern", done: "The cistern is clear", target: "o_works_next" },
    { name: "b1_done", room: "stair_top", when: "fired", need: 1, step: 5, message: "The spider mech is down. Climb to the control room and open the pit gate", done: "You are in the control room", target: "b1_done_next" },
    { name: "o_hold", room: "control", x: 848, z: -1040, when: "fired", need: 1, step: 6, message: "Use the gate console. Hold the room until the pit gate opens", done: "The pit gate is open", target: "o_hold_next" },
    { name: "o4", room: "pit", x: 1300, z: -1104, when: "enter", radius: 320, height: 256, step: 7, message: "Stop the Excavator", done: "The Excavator is down" },
  ],
  holds: [
    { name: "hold_ctrl", room: "control", x: 848, z: -1104, radius: 288, height: 192, seconds: 60, doors: "ctrl_in",
      message: "The pit gate is cycling. Hold the control room for a minute", target: "o_hold" },
  ],
  placed: [
    // E1 airlock
    placed(null, "airlock", -24, 656, CRAWLER, { heading: 180 }), placed(null, "airlock", 24, 688, CRAWLER, { heading: 180 }), placed(null, "airlock", 0, 720, CRAWLER, { heading: 180 }),
    // E2 ring_w
    placed(null, "ring_w", -520, 40, ROBOT, { heading: 180 }), placed(null, "ring_w", -520, -120, ROBOT, { heading: 180 }),
    // E4 barracks, waking when the team passes the door
    placed("barracks_wake", "barracks", 832, -352, ROBOT, { wake: "fired", heading: 270 }), placed("barracks_wake", "barracks", 832, -224, ROBOT, { wake: "fired", heading: 270 }),
    placed("barracks_wake", "barracks", 704, -288, ROBOT, { wake: "fired", heading: 270 }),
    // E7 landing
    placed(null, "landing", -320, -1296, MUTANT, { heading: 90 }), placed(null, "landing", 320, -1296, MUTANT, { heading: 270 }),
    // E9 mutants at cross_2's east mouth, met from either tunnel
    placed("cross2_m", "cross_2", 224, 280, MUTANT, { wake: "fired", when: "enter", radius: 288, height: 128, heading: 270 }),
    placed("cross2_m", "cross_2", 160, 248, MUTANT, { wake: "fired", when: "enter", radius: 288, height: 128, heading: 270 }),
    placed("cross2_m", "j_b2", 480, 312, MUTANT, { wake: "fired", when: "enter", radius: 288, height: 128, heading: 0 }),
    // E10 cross_1
    placed(null, "cross_1", -160, -232, ROBOT, { heading: 90 }), placed(null, "cross_1", 160, -264, ROBOT, { heading: 270 }),
    // E12 sump
    placed(null, "sump", 688, 112, MUTANT, { heading: 270 }), placed(null, "sump", 768, 48, MUTANT, { heading: 270 }), placed(null, "sump", 816, 160, MUTANT, { heading: 270 }), placed(null, "sump", 656, -48, MUTANT, { heading: 270 }),
    // E15 the stair head
    placed(null, "stair_top", 1152, 424, ROBOT, { heading: 90 }), placed(null, "stair_top", 1168, 488, ROBOT, { heading: 90 }),
    // E17 the pit's south end
    placed(null, "pit", 1744, -400, ROBOT, { heading: 0 }), placed(null, "pit", 1520, -560, ROBOT, { heading: 0 }), placed(null, "pit", 2000, -520, ROBOT, { heading: 0 }),
  ],
  spawns: [
    // E3: crawlers round the north-east corner
    spawn("ring_ne_sp", "ring_ne", 520, -520, CRAWLER, 3, { heading: 180 }),
    // E5a / E5b: the breakers' buttons
    spawn("brk_w", "ring_nw", -224, -520, ROBOT, 3, { maxlive: 3, heading: 270 }),
    spawn("brk_e", "ring_s", 160, 520, ROBOT, 2, { heading: 90 }), spawn("brk_e", "ring_e", 520, -32, CRAWLER, 2, { heading: 180 }),
    // E6: O1's end
    spawn("core_open", "ring_s", -448, 520, CRAWLER, 4, { maxlive: 2, total: 4, interval: 2, heading: 90 }),
    // E8: tunnel A, crawlers up from the south
    spawn("tunnel_a_sp", "south_pass", -360, 664, CRAWLER, 2, { maxlive: 2, total: 4, interval: 3, heading: 0 }),
    // E11: the pump button; robots from the valve room, crawlers behind from the south passage
    spawn("pump_out", "valve", 800, 976, ROBOT, 3, { maxlive: 3, heading: 270 }),
    spawn("pump_out", "south_pass", 360, 664, CRAWLER, 3, { delay: 3, heading: 270 }),
    // E13: the lab's door; E14 past the benches
    spawn("lab_sp", "lab", 1680, 704, ROBOT, 2, { heading: 270 }), spawn("lab_sp", "lab", 1440, 960, FLYER, 2, { delay: 2, heading: 270 }),
    spawn("lab_c", "cistern", 1808, 720, CRAWLER, 2, { maxlive: 2, total: 4, interval: 2, heading: 270 }),
    // E16: the relay room and the north gantry
    spawn("relay_sp", "relay", 1296, -192, FLYER, 3, { heading: 180 }), spawn("relay_sp", "gantry_n", 1032, -800, ROBOT, 2, { heading: 180 }),
    // H1: the hold's spawns, stopped when it is over
    spawn("hold_ctrl", "ctrl_n", 848, -1424, ROBOT, 2, { maxlive: 4, total: 10, interval: 3, until: "hold_ctrl", heading: 180 }),
    spawn("hold_ctrl", "ctrl_w", 520, -1104, CRAWLER, 2, { maxlive: 3, total: 8, interval: 4, until: "hold_ctrl", heading: 90 }),
    spawn("hold_ctrl", "ctrl_n", 848, -1360, FLYER, 2, { delay: 30, until: "hold_ctrl", heading: 180 }),
  ],
  caches: [
    { name: "c1", room: "armoury", x: -864, z: 320, toward: "ring_w", health: 1, ammo: 1 },
    { name: "a1_done", room: "landing", x: 0, z: -1352, toward: "landing", when: "fired", health: 1, ammo: 1 },
    { name: "c2", room: "sump", x: 840, z: 176, toward: "tunnel_b2", health: 2, ammo: 1 },
    { name: "c_secret", room: "store", x: -464, z: 928, toward: "pump", health: 2, ammo: 1 },
    { name: "c_lab", room: "lab", x: 1704, z: 848, toward: "cistern", health: 1, ammo: 1 },
    { name: "pit_open", room: "pit", x: 1296, z: -320, heading: 0, when: "fired", health: 2, ammo: 1 },
    { name: "pit_open", room: "pit", x: 2192, z: -320, heading: 0, when: "fired", health: 2, ammo: 1 },
  ],
  models: [
    // G3c: the fallen dish in the pad's east bay, turned square (heading 90: yaw 0) so its clip is its own box: the model
    // is 248 x 265 and 270 high (70 of it under the floor); the old clip was 144 square round a dish turned 45 degrees,
    // whose rim stood 100 past it on every side
    { model: "models/h9/rally01/rally01_dish1.mdl", x: 396, z: 1200, heading: 90, clip: "auto" },
  ],
};
// the control button has no master: drop the empty key
for (const b of goldsrc.buttons) if (b.locked_by === undefined) delete b.locked_by;

// ---- G3c: the doors' lamps and the HUD hints (the forge writes neither: signalEntities adds them to the forged map) ----
// A door held shut has a red lamp (a light and a glow sprite) over it on the side the players come to it from; the fire
// that opens it puts the red out and the green on. Two trigger_relays per fire, one "off" to the red, one "on" to the
// green: set, not toggled, so a fire heard twice leaves them right. Each breaker's console has its own: red until thrown.
// The arena's and the bosses' exits are opened by the plugin, not by a fire: their lamps follow the fight's target.
export const SIGNALS = {
  lamps: [
    { fire: "core_open", door: "core_open", side: "ring_s" },
    { fire: "a1_done", door: "core_n", side: "lobby" }, { fire: "a1_done", door: "core_n", side: "core" },
    { fire: "a1_done", door: "works_gate", side: "lobby" },
    { fire: "a1_done", door: "core_e", side: "ring_e" }, { fire: "a1_done", door: "core_e", side: "core" },
    { fire: "pump_out", door: "pump_out", side: "pump" },
    { fire: "b1_done", door: "cistern_out", side: "cistern" },
    { fire: "pit_open", door: "pit_open", side: "control" },
    { fire: "b2_done", door: "pit_back", side: "pit" },
    // the breakers: over each button, 40 out from the console's wall (x, z the sheet's; y over the room's floor)
    { fire: "brk_w", at: [-800, -280, 120], wall: [-836, -280, 108] },
    { fire: "brk_e", at: [800, 296, 120], wall: [836, 296, 108] },
  ],
  // G3d: the lamps' light, a local cue round the door's frame (it was 400, which flooded the core hall and the pump room)
  light: 100,
  // MU: red alarm beacons always on, high on the core shaft's four faces (over the fighters' heads, so the hall reads as on
  // alert and the enemies under them keep their colours): forge x, z, height over the room's floor; 12 out from the face
  accents: { room: "core", light: 350, at: [[0, -204, 300], [0, 76, 300], [-140, -64, 300], [140, -64, 300]] },
  kills: { core_open: "hint_power", pump_out: "hint_pump" },
  // G3d: fires passed on by a trigger_relay in a room (the forge writes none): core_open, a door's name, also starts
  // o_core; each objective's <name>_next hands its end on to the next name
  relays: [{ on: "core_open", fire: "o_core", room: "porch" }, { on: "o_core_next", fire: "a1_done", room: "core" },
    { on: "a1_done_next", fire: "o_works", room: "landing" }, { on: "o_works_next", fire: "b1_done", room: "cistern" },
    { on: "b1_done_next", fire: "o_hold", room: "control" }, { on: "o_hold_next", fire: "pit_open", room: "control" }],
  hints: {
    hint_power_porch: "This door has no power. Throw the two breakers, in the rooms off the west and east sides of the ring.",
    hint_power_lobby: "The lift gates are locked down until the core has power. The breakers are in the rooms off the west and east sides of the ring.",
    hint_pump_text: "The gate east is shut. The button on the east wall opens it.",
  },
};
// MU: the strike's music (msscript strike.cpp, The music; design/music-elements.md): mp3s H9 ships in ts/sound/music,
// looped for every player in the strike. build.mjs writes explore as worldspawn's ms_music and each other entry as the
// music key of the arena, boss or hold of that name (the forge writes neither). Picked by length and name only: the owner
// may swap any of them by ear (any mp3 in ts/sound/music; avoid equilibrium_suite, long and quiet, and TS's loud tracks).
export const MUSIC = {
  explore: "rachels_song.mp3",        // from the pad on, between the fights (288 s)
  arena_core: "clubbedtodeath_ii.mp3", // the core hall's three waves (370 s)
  hold_ctrl: "supression.mp3",         // the control room's minute (148 s)
  boss_spider: "grammaton_cleric.mp3", // the spider mech in the cistern (78 s)
  boss_pit: "equilibrium.mp3",         // the Excavator in the pit (282 s); its death completes the strike and stops the music
};
/** The entities SIGNALS makes, placed by the forged plan's doors (metres, forge axes): [{ classname, origin, ...keys }]
 *  in map units and axes, for the build to add to the map before it is compiled. */
export function signalEntities(plan) {
  const U = 39.37, out = [], rooms = new Map(plan.rooms.map((r) => [r.id, r])), RED = [255, 36, 20], GREEN = [40, 255, 70];
  const lampAt = (name, colour, on, [x, y, z], glow) => {
    out.push({ classname: "light", origin: [x, -z, y], targetname: name, _light: [...colour, SIGNALS.light], ...(on ? {} : { spawnflags: 1 }) });
    out.push({ classname: "env_sprite", origin: glow ? [glow[0], -glow[2], glow[1]] : [x, -z, y], targetname: name, model: "sprites/glow01.spr", rendermode: 5, renderamt: 255, rendercolor: colour, scale: 0.3, framerate: 10, ...(on ? { spawnflags: 1 } : {}) });
  };
  for (const l of SIGNALS.lamps) {
    let spot, glow;
    if (l.door) {
      const d = plan.doors.find((q) => q.name === l.door), r = rooms.get(l.side);
      if (!d || !r) throw new Error(`SIGNALS: no door ${l.door} or room ${l.side}`);
      const cx = ((r.box[0] + r.box[2]) / 2) * U, cz = ((r.box[1] + r.box[3]) / 2) * U, dx = d.x * U, dz = d.z * U;
      // the light 20 out at the door's top (G3d: was 48), on its face; the glow on the wall over the door, or at its head when the
      // ceiling is too low for one over it
      const top = (r.y0 + r.height) * U, head = d.y * U + d.height * U, y = Math.min(head + 8, top - 10);
      const sx = d.axis === "x" ? Math.sign(cx - dx) : 0, sz = d.axis === "z" ? Math.sign(cz - dz) : 0;
      spot = [Math.round(dx + sx * 20), Math.round(head - 8), Math.round(dz + sz * 20)];
      glow = [Math.round(dx + sx * 14), Math.round(y), Math.round(dz + sz * 14)];
    } else {
      const r = [...rooms.values()].find((q) => l.at[0] / U >= q.box[0] && l.at[0] / U <= q.box[2] && l.at[1] / U >= q.box[1] && l.at[1] / U <= q.box[3]);
      spot = [l.at[0], Math.round(r.y0 * U) + l.at[2], l.at[1]];
      glow = [l.wall[0], Math.round(r.y0 * U) + l.wall[2], l.wall[1]];
    }
    const i = out.length;
    lampAt(`${l.fire}_red${i}`, RED, true, spot, glow);
    lampAt(`${l.fire}_green${i}`, GREEN, false, spot, glow);
    out.push({ classname: "trigger_relay", origin: [spot[0], -spot[2], spot[1] - 16], targetname: l.fire, target: `${l.fire}_red${i}`, triggerstate: 0, ...(SIGNALS.kills[l.fire] ? { killtarget: SIGNALS.kills[l.fire] } : {}) });
    out.push({ classname: "trigger_relay", origin: [spot[0], -spot[2], spot[1] - 16], targetname: l.fire, target: `${l.fire}_green${i}`, triggerstate: 1 });
  }
  {
    const a = SIGNALS.accents, r = rooms.get(a.room);
    if (!r) throw new Error(`SIGNALS.accents: no room ${a.room}`);
    for (const [x, z, y] of a.at) {
      const o = [x, -z, Math.round(r.y0 * U) + y];
      out.push({ classname: "light", origin: o, _light: [...RED, a.light] });
      out.push({ classname: "env_sprite", origin: o, model: "sprites/glow01.spr", rendermode: 5, renderamt: 200, rendercolor: RED, scale: 0.4, framerate: 10, spawnflags: 1 });
    }
  }
  for (const q of SIGNALS.relays) {
    const r = rooms.get(q.room);
    out.push({ classname: "trigger_relay", origin: [Math.round(((r.box[0] + r.box[2]) / 2) * U), Math.round(-((r.box[1] + r.box[3]) / 2) * U), Math.round(r.y0 * U) + 32], targetname: q.on, target: q.fire, triggerstate: 2 });
  }
  const triggers = plan.goldsrc?.triggers ?? [];
  for (const [name, message] of Object.entries(SIGNALS.hints)) {
    const t = triggers.find((q) => q.target === name), r = rooms.get(t?.room);
    const at = t?.box ? [(t.box[0] + t.box[2]) / 2, (t.box[1] + t.box[3]) / 2] : [((r.box[0] + r.box[2]) / 2) * U, ((r.box[1] + r.box[3]) / 2) * U];
    out.push({ classname: "game_text", origin: [Math.round(at[0]), Math.round(-at[1]), Math.round(r.y0 * U) + 96], targetname: name, message, x: -1, y: 0.7, effect: 0,
      color: [255, 210, 120], color2: [255, 255, 255], fadein: 0.03, fadeout: 1, holdtime: 7, fxtime: 0.25, channel: 4 });
  }
  return out;
}

const sheet = {
  place: "adv_mars",
  layer: 0,
  name: "Mars relay station strike",
  note: "GoldSrc units (profile goldsrc). Written by msscript/maps/strike_mars/relay.mjs (adv_mars v2); edit that script, not this file.",
  profile: "goldsrc",
  entrance: "pad",
  exits: [],
  door: { width: 128, height: 128 },
  eye: 64,
  light: { ambient: 0.081, sky: 0.12, dark: [0, 100], fill: { spacing: 256 }, brightness: { warm: 0.85, alarm: 1.2 },
    note: "each zone its colour: cold airlock and lab, sodium ring and gantries, an alarm-red porch and red beacons on the core shaft, warm lower works; side rooms dim, the way on lit" },
  materials: MATERIALS,
  rooms,
  doors,
  path: ["pad", "airlock", "ring_s", "ring_w", "breaker_w", "ring_w", "ring_nw", "lobby", "ring_ne", "ring_e", "breaker_e", "ring_e", "ring_s", "porch", "core", "lobby", "stair_down", "landing",
    "tunnel_a1", "j_a1", "tunnel_a2", "j_a2", "cross_2", "j_b2", "tunnel_b3", "south_pass", "pump", "service_w", "valve", "service_e", "lab", "cistern", "stair_foot", "stair_up", "stair_top", "gantry_s", "relay", "gantry_n", "control", "pit"],
  loops: [
    ["ring_s", "ring_w", "ring_nw", "lobby", "ring_ne", "ring_e", "ring_s"],
    ["tunnel_a2", "j_a1", "cross_1", "j_b1", "tunnel_b2", "j_b2", "cross_2", "j_a2", "tunnel_a2"],
    ["lab", "cistern", "stair_foot", "stair_up", "stair_top", "lab"],
  ],
  figures: [{ faction: "player", room: "pad", x: 0, z: 1400, heading: 0, pose: "standing", note: "the landing" }],
  goldsrc,
};
const out = join(HERE, "relay.json");
writeFileSync(out, JSON.stringify(sheet, null, 1) + "\n");
const n = (k) => (goldsrc[k] ?? []).length;
console.log(`wrote ${out}: ${rooms.length} rooms, ${doors.length} doors; ${n("placed")} placed, ${n("spawns")} spawns, ${n("triggers")} triggers, ${n("buttons")} buttons, ${n("objectives")} objectives, ${n("caches")} caches, ${n("checkpoints")} checkpoints`);

// The field doctor (implants, msscript/src/plugin/doctor.cpp): an info_ms_doctor in the armoury, a side room off the west ring, a little
// way from cache C1. The forge has no such entity, so the plugin reads it from maps/adv_mars_doctors.txt, in the entity lump's own text
// form, which is written here and goes into the game's maps folder beside adv_mars.bsp: no new BSP is needed. Keys: title, model
// (default player/ins_medic/ins_medic.mdl), fee (credits; none here), angles. Sheet x, z become the map's x, -y (z south).
const DOCTORS = [{ room: "armoury", x: -760, z: 400, heading: 0, title: "Field doctor" }];
const lump = DOCTORS.map((d) => `{\n"classname" "info_ms_doctor"\n"origin" "${d.x} ${-d.z} 16"\n"angles" "0 ${d.heading} 0"\n"title" "${d.title}"\n}\n`).join("");
writeFileSync(join(HERE, "adv_mars_doctors.txt"), lump);
console.log(`wrote adv_mars_doctors.txt: ${DOCTORS.length} doctors (copy it to <game>/ts/maps/)`);
