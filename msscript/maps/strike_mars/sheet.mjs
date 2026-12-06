// adv_mars: the first strike, a mining outpost in a Martian canyon (design/strike-mars.md), as a sheet for SMAK's forge
// (packs/forge, docs/FORGE.md). This script writes the sheet; the forge checks it, draws it and writes the .map.
//
//   node msscript/maps/strike_mars/sheet.mjs            writes msscript/maps/strike_mars/adv_mars.json
//   node <smak>/packs/forge/bin.mjs check msscript/maps/strike_mars/adv_mars.json
//   node <smak>/packs/forge/bin.mjs capture msscript/maps/strike_mars/adv_mars.json --dir <folder>
//   node <smak>/packs/forge/bin.mjs map msscript/maps/strike_mars/adv_mars.json -o <folder>/adv_mars.map
//        --game <game>/ts --game <game>/valve --compile
//
// The sheet is in GoldSrc units (profile goldsrc). The forge's axes: x east, z south, y up; a room's box is
// [x0, z0, x1, z1]. The map's are x east, y north (= -z), z up.
//
// The route, about 15 to 20 minutes, winds west, north, then east:
//   1 pad and canyon (outdoors, rock walls under the sky): a few robots and crawler drones
//   2 the hangar (arena, two waves): the gate shuts behind the players, the north door opens when it is cleared
//   3 corridor, control room, mining tunnel: patrols; the cave of the spider mech (a mini-boss), then the long tunnel
//   4 the processing plant (arena, three waves from three bays, flying drones)
//   5 the pit (open to the sky, gantries round it): the Excavator, and the end chest in its middle
import { writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));

// ---- the scripts (msscript/scripts) and the bodies the doors must pass (width, height in units) ----
const ROBOT = "monsters/skeleton", MUTANT = "monsters/zombie", CRAWLER = "monsters/giantrat", FLYER = "monsters/bat", SPIDER = "monsters/spider", MECH = "monsters/boss_mech";
const BODIES = { [ROBOT]: [32, 72], [MUTANT]: [34, 88], [CRAWLER]: [32, 28], [FLYER]: [16, 16], [SPIDER]: [80, 128], [MECH]: [72, 200] };

// ---- materials: how the forge's viewer paints them, and the game's textures ----
const MATERIALS = {
  mars_rock: { pattern: "rubble", inks: ["#8a4a2e", "#5a2e1c", "#a0603a", "#6e3a24"], grid: 3, joint: 0.03, noise: 0.2, tone: 0.16 },
  mars_dust: { pattern: "earth", inks: ["#9a5a36", "#b87448", "#7a4428"], noise: 0.22, pebbles: 40 },
  tunnel_rock: { pattern: "rubble", inks: ["#7a4a34", "#4a2a1e", "#8a5a40", "#5e3a28"], grid: 4, joint: 0.04, noise: 0.2, tone: 0.14 },
  concrete: { pattern: "coursed", inks: ["#8a8a84", "#5e5e5a", "#7a7a74"], course: 32, piece: 64, variation: 0, joint: 1, noise: 0.1, tone: 0.06 },
  concrete_floor: { pattern: "coursed", inks: ["#6e6e6a", "#4e4e4a", "#626260"], course: 64, piece: 64, variation: 0, joint: 1, noise: 0.12, tone: 0.05 },
  hazard_wall: { pattern: "coursed", inks: ["#7e7e7a", "#c8a020", "#5a5a56"], course: 32, piece: 64, variation: 0, joint: 1, noise: 0.08, tone: 0.05 },
  metal_wall: { pattern: "coursed", inks: ["#4e5458", "#2e3236", "#5e6468"], course: 32, piece: 32, variation: 0, joint: 1, noise: 0.06, tone: 0.08 },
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
// The game's textures for them (TS's and H9's own .wad files, chosen by looking at them, 2026-12-06); scale: units a texel
const TEXTURES = {
  mars_rock: { name: "canyon_bryce2", wad: "specialists.wad", scale: 2 },
  mars_dust: { name: "redground", wad: "specialists.wad", scale: 2 },
  tunnel_rock: { name: "rocks3", wad: "specialists.wad", scale: 2 },
  concrete: { name: "crete36", wad: "specialists.wad" },
  concrete_floor: { name: "crete33", wad: "specialists.wad" },
  hazard_wall: { name: "h_concrete4", wad: "specialists.wad" },
  metal_wall: { name: "bin", wad: "specialists.wad" },
  metal_ceiling: { name: "metal2", wad: "specialists.wad" },
  floor_plate: { name: "mr_floorplate", wad: "meridian.wad" },
  grating: { name: "boiler1b", wad: "specialists.wad" },
  hazard: { name: "stripes2", wad: "h9_meridian.wad", scale: 2 },
  pipes: { name: "pipes1a", wad: "specialists.wad" },
  machine: { name: "comp3c", wad: "specialists.wad" },
  crate: { name: "crate02", wad: "h9_meridian.wad" },
  tank: { name: "metal_rusty5ccc", wad: "specialists.wad" },
  pad: { name: "crete28", wad: "specialists.wad" },
  "*gate": { name: "door005", wad: "specialists.wad", scale: 2 },
};

// ---- helpers ----
const B = (x0, z0, x1, z1, y0, height, mat, walkable) => ({ box: [x0, z0, x1, z1], y0, height, mat, ...(walkable ? { walkable: true } : {}) });
/** A square crate stack: n crates of side s at (x, z), on floor y. */
const crates = (x, z, s, n, y = 0) => Array.from({ length: n }, (_, i) => B(x - s / 2, z - s / 2, x + s / 2, z + s / 2, y + i * s, s, "crate"));
/** A straight stair of blocks: from (x0, z0)-(x1, z1) on floor y, rising `rise` toward side `toward` in steps of 16. */
function stairBlocks(x0, z0, x1, z1, y, rise, toward, rails = false) {
  const n = Math.ceil(rise / 16), out = [], along = toward === "e" || toward === "w" ? x1 - x0 : z1 - z0, tread = along / n;
  for (let i = 0; i < n; i++) {
    const h = Math.min(rise, (i + 1) * 16);
    const a = i * tread, b = (i + 1) * tread;
    if (toward === "e") out.push(B(x0 + a, z0, x0 + b, z1, y, h, "grating", true));
    if (toward === "w") out.push(B(x1 - b, z0, x1 - a, z1, y, h, "grating", true));
    // a hand rail on both open sides of each step (the stairs stand free in the pit)
    if (rails && (toward === "e" || toward === "w")) {
      const u0 = toward === "e" ? x0 + a : x1 - b, u1 = toward === "e" ? x0 + b : x1 - a;
      out.push(B(u0, z0, u1, z0 + 8, y + h, 40, "hazard"), B(u0, z1 - 8, u1, z1, y + h, 40, "hazard"));
    }
    if (toward === "s") out.push(B(x0, z0 + a, x1, z0 + b, y, h, "grating", true));
    if (toward === "n") out.push(B(x0, z1 - b, x1, z1 - a, y, h, "grating", true));
  }
  return out;
}
const room = (id, name, type, box, y0, height, extra) => ({ id, name, type, box, y0, height,
  ...(type !== "outdoor" && !extra.sky ? { covering: "a flat ceiling: the outpost is indoors or under rock" } : {}), ...extra });
const OUT = { wall: "mars_rock", floor: "mars_dust" };
const lamps = (pts, y) => pts.map(([x, z]) => ({ source: "sodium", x, z, y }));

// ---- the rooms ----
const rooms = [
  // 1 the landing pad and the canyon
  room("pad", "Landing pad", "outdoor", [-6400, 2304, -5120, 3584], 0, 640, {
    sky: true, mat: { wall: "mars_rock", floor: "pad" }, // the landing pad's concrete is the room's floor
    shapes: [{ shape: "rocks", sides: ["n", "w", "s"], depth: 160, spacing: 192, reach: 0.75 },
      { shape: "blocks", boxes: [B(-6096, 2608, -6080, 3280, 0, 12, "hazard"), B(-5440, 2608, -5424, 3280, 0, 12, "hazard"),
        ...crates(-5600, 2560, 64, 2), ...crates(-5536, 2560, 64, 1)] }],
    purpose: "where the players land", state: "the pad is empty and the beacon is dark", play: "the start; the canyon opens east" }),
  room("canyon_a", "Canyon", "outdoor", [-5120, 2688, -2816, 3200], 0, 640, {
    sky: true, mat: OUT, fight: "robots",
    shapes: [{ shape: "rocks", sides: ["n", "s"], depth: 128, spacing: 192, reach: 0.8 },
      { shape: "blocks", boxes: [B(-4480, 2880, -4352, 3008, 0, 96, "mars_rock"), B(-3712, 2816, -3584, 2944, 0, 72, "mars_rock"), B(-4096, 3008, -3968, 3104, 0, 56, "mars_rock")] }],
    purpose: "the way to the outpost", state: "security robots on the road", play: "the first fight, in the open; boulders for cover" }),
  room("canyon_b", "Canyon bend", "outdoor", [-3328, 1152, -2816, 2688], 0, 640, {
    sky: true, mat: OUT, fight: "crawlers",
    shapes: [{ shape: "rocks", sides: ["w", "e"], depth: 112, spacing: 192, reach: 0.8 }],
    purpose: "the canyon turns north to the outpost", state: "crawler drones in the rocks", play: "a quick fight with small fast enemies" }),
  room("gate_yard", "Outpost gate yard", "outdoor", [-3840, 128, -2560, 1152], 0, 640, {
    sky: true, mat: OUT,
    shapes: [{ shape: "rocks", sides: ["n", "w"], depth: 128, spacing: 192, reach: 0.7 },
      { shape: "blocks", boxes: [...crates(-3200, 448, 64, 2), ...crates(-3136, 448, 64, 1), B(-3584, 768, -3456, 896, 0, 128, "tank"), B(-2688, 160, -2576, 352, 0, 256, "concrete"), B(-2688, 928, -2576, 1120, 0, 256, "concrete")] }],
    lights: lamps([[-2640, 640]], 200),
    purpose: "the yard before the hangar's gate", state: "quiet; the gate stands open", play: "checkpoint; get ready for the hangar" }),

  // 2 the hangar arena
  room("hangar", "Hangar", "room", [-2560, -768, -768, 1152], 0, 512, {
    mat: { wall: "metal_wall", floor: "floor_plate", ceiling: "metal_ceiling" },
    shapes: [{ shape: "blocks", boxes: [
      // a parked lander in the middle: body, two engine pods
      B(-1920, -64, -1408, 448, 0, 160, "machine"), B(-2048, 32, -1920, 352, 0, 96, "tank"), B(-1408, 32, -1280, 352, 0, 96, "tank"),
      // crate stacks for cover
      ...crates(-2240, -448, 96, 2), ...crates(-2144, -448, 96, 1), ...crates(-1120, -448, 96, 2), ...crates(-1120, 832, 96, 1), ...crates(-1216, 832, 96, 2),
      ...crates(-2240, 832, 96, 1), ...crates(-1664, -512, 64, 1), ...crates(-1664, 800, 64, 2),
      // a hazard line round the lander and pipes along the north wall
      B(-2048, -96, -1280, -80, 0, 2, "hazard"), B(-2048, 480, -1280, 496, 0, 2, "hazard"),
      B(-2544, -760, -784, -728, 384, 32, "pipes"), B(-2544, -760, -784, -696, 352, 32, "pipes")] }],
    lights: lamps([[-2240, -448], [-1664, -448], [-1088, -448], [-2240, 192], [-1088, 192], [-2240, 832], [-1664, 832], [-1088, 832]], 448),
    purpose: "the first arena", state: "robots stand by the lander", play: "two waves; the gate behind locks, the north door opens when cleared" }),

  // 3 corridors, control room, tunnels, the spider's cave
  room("corridor_a", "North corridor", "room", [-1792, -1792, -1536, -768], 0, 224, {
    mat: { wall: "hazard_wall", floor: "concrete_floor", ceiling: "metal_ceiling" },
    shapes: [{ shape: "blocks", boxes: [B(-1784, -1776, -1760, -784, 160, 24, "pipes")] }],
    lights: lamps([[-1664, -1024], [-1664, -1536]], 200),
    purpose: "out of the hangar", state: "empty", play: "checkpoint after the hangar" }),
  room("control", "Control room", "room", [-2560, -2560, -1280, -1792], 0, 256, {
    mat: { wall: "concrete", floor: "floor_plate", ceiling: "metal_ceiling" }, fight: "robots",
    shapes: [{ shape: "blocks", boxes: [B(-2304, -2496, -1536, -2432, 0, 64, "machine"), B(-2176, -2176, -1920, -2112, 0, 48, "machine"), B(-1664, -2176, -1408, -2112, 0, 48, "machine")] }],
    lights: lamps([[-2240, -2176], [-1600, -2176]], 232),
    purpose: "the outpost's control room", state: "screens still lit, a guard of robots", play: "a patrol; the tunnel opens west" }),
  room("tunnel_a", "Mining tunnel", "room", [-4352, -2432, -2560, -1920], 0, 256, {
    mat: { wall: "tunnel_rock", floor: "mars_dust", ceiling: "tunnel_rock" }, fight: "mutants",
    shapes: [{ shape: "rocks", sides: ["n", "s"], depth: 64, spacing: 224, reach: 0.6 }],
    lights: lamps([[-3008, -2176], [-3712, -2176]], 232),
    purpose: "the miners' tunnel west", state: "changed miners wander here", play: "mutant patrol; checkpoint before the cave" }),
  room("cave", "Spider's cave", "room", [-5888, -3328, -4352, -1280], 0, 448, {
    mat: { wall: "tunnel_rock", floor: "mars_dust", ceiling: "tunnel_rock" },
    shapes: [{ shape: "rocks", sides: ["n", "w", "s"], depth: 160, spacing: 224, reach: 0.7 },
      { shape: "blocks", boxes: [B(-5376, -2560, -5184, -2368, 0, 160, "tunnel_rock"), B(-4864, -1920, -4672, -1728, 0, 112, "tunnel_rock"), B(-5120, -3008, -4928, -2816, 0, 128, "tunnel_rock")] }],
    lights: lamps([[-5504, -2944], [-4736, -2944], [-5504, -1664], [-4736, -1664], [-5120, -2304]], 416),
    purpose: "the spider mech's den", state: "webs of cable, crushed drills", play: "mini-boss; the far gate opens when it falls" }),
  room("tunnel_b", "Deep tunnel", "room", [-5632, -3840, -1536, -3328], 0, 256, {
    mat: { wall: "tunnel_rock", floor: "mars_dust", ceiling: "tunnel_rock" }, fight: "mutants_many",
    shapes: [{ shape: "rocks", sides: ["n", "s"], depth: 64, spacing: 224, reach: 0.6 },
      { shape: "blocks", boxes: [B(-3584, -3824, -3520, -3344, 192, 64, "concrete"), B(-2560, -3824, -2496, -3344, 192, 64, "concrete")] }],
    lights: lamps([[-5120, -3584], [-4352, -3584], [-3584, -3584], [-2816, -3584], [-2048, -3584]], 232),
    purpose: "the long tunnel back east", state: "more mutants, mining carts left behind", play: "patrols; checkpoint at the east end" }),

  // 4 the processing plant arena and its three bays
  room("plant", "Processing plant", "room", [-1536, -5376, 768, -2816], 0, 640, {
    mat: { wall: "concrete", floor: "concrete_floor", ceiling: "metal_ceiling" },
    shapes: [{ shape: "blocks", boxes: [
      // the central machine: a base, a crusher drum, a hopper
      B(-704, -4416, 0, -3776, 0, 96, "machine"), B(-576, -4288, -128, -3904, 96, 192, "tank"), B(-640, -4352, -64, -3840, 288, 32, "hazard"),
      // tanks and crates round it for cover
      B(-1280, -5120, -1088, -4928, 0, 224, "tank"), B(384, -5120, 576, -4928, 0, 224, "tank"), B(-1280, -3264, -1088, -3072, 0, 224, "tank"), B(384, -3264, 576, -3072, 0, 224, "tank"),
      ...crates(-1024, -4096, 96, 1), ...crates(320, -4096, 96, 2), ...crates(-352, -4864, 96, 1), ...crates(-352, -3328, 96, 1),
      // pipes along the walls
      B(-1528, -5368, 760, -5336, 512, 32, "pipes"), B(-1528, -2856, 760, -2824, 512, 32, "pipes")] }],
    lights: lamps([[-1152, -4864], [-352, -4864], [448, -4864], [-1152, -4096], [448, -4096], [-1152, -3328], [-352, -3328], [448, -3328]], 600),
    purpose: "the second arena", state: "the machine still turns; drones circle it", play: "three waves from three bays; flying drones" }),
  room("bay_n", "North bay", "room", [-640, -5888, -128, -5376], 0, 256, { mat: { wall: "metal_wall", floor: "floor_plate", ceiling: "metal_ceiling" },
    lights: lamps([[-384, -5632]], 232), purpose: "a loading bay", state: "dark", play: "waves come from here" }),
  room("bay_e", "East bay", "room", [768, -4352, 1280, -3840], 0, 256, { mat: { wall: "metal_wall", floor: "floor_plate", ceiling: "metal_ceiling" },
    lights: lamps([[1024, -4096]], 232), purpose: "a loading bay", state: "dark", play: "waves come from here" }),
  room("bay_s", "South bay", "room", [-640, -2816, -128, -2304], 0, 256, { mat: { wall: "metal_wall", floor: "floor_plate", ceiling: "metal_ceiling" },
    lights: lamps([[-384, -2560]], 232), purpose: "a loading bay", state: "dark", play: "waves come from here" }),

  // 5 the way to the pit, the pit
  room("corridor_b", "Pit corridor", "room", [768, -3328, 1792, -3072], 0, 224, {
    mat: { wall: "hazard_wall", floor: "concrete_floor", ceiling: "metal_ceiling" },
    lights: lamps([[1024, -3200], [1536, -3200]], 200),
    purpose: "out of the plant", state: "empty", play: "a breath before the pit" }),
  room("pit_edge", "Pit edge", "room", [1792, -3584, 2304, -2560], 0, 256, {
    mat: { wall: "concrete", floor: "grating", ceiling: "metal_ceiling" },
    lights: lamps([[2048, -3328], [2048, -2816]], 232),
    purpose: "the control cabin over the pit", state: "the windows are cracked", play: "checkpoint before the boss" }),
  room("pit", "Excavation pit", "room", [2304, -4352, 4352, -1792], -256, 1024, {
    sky: true, mat: { wall: "mars_rock", floor: "mars_dust" },
    shapes: [{ shape: "rocks", sides: ["n", "e", "s"], depth: 96, spacing: 256, reach: 0.2 },
      { shape: "blocks", boxes: [
        // the gantry ring, 256 over the pit's floor (the cabin's floor), 192 deep, and a ledge under the cabin's door
        B(2304, -4352, 4352, -4160, -16, 16, "grating", true), B(2304, -1984, 4352, -1792, -16, 16, "grating", true),
        B(4160, -4160, 4352, -1984, -16, 16, "grating", true), B(2304, -4160, 2560, -1984, -16, 16, "grating", true),
        // hand rails on the ring's inner edges
        B(2560, -4160, 4160, -4144, 0, 40, "hazard"), B(2560, -2000, 4160, -1984, 0, 40, "hazard"), B(4144, -4144, 4160, -2000, 0, 40, "hazard"),
        B(2544, -4144, 2560, -3264, 0, 40, "hazard"), B(2544, -3136, 2560, -3008, 0, 40, "hazard"), B(2544, -2880, 2560, -2000, 0, 40, "hazard"),
        // two stairs down from the west gantry to the floor
        ...stairBlocks(2560, -3264, 2816, -3136, -256, 240, "w", true), ...stairBlocks(2560, -3008, 2816, -2880, -256, 240, "w", true),
        // the gantries' legs
        ...[[2560, -4160], [3328, -4160], [4160, -4160], [4160, -3072], [4160, -1984], [3328, -1984], [2560, -1984]].map(([x, z]) => B(x - 16, z - 16, x + 16, z + 16, -256, 240, "metal_wall")),
        // cover on the floor: broken drills, a tank, crates
        B(2944, -3776, 3136, -3584, -256, 128, "tank"), B(3584, -2560, 3776, -2368, -256, 128, "tank"), B(3712, -3776, 3840, -3648, -256, 96, "machine"),
        ...crates(3008, -2432, 96, 2, -256), ...crates(3840, -3200, 96, 1, -256)] }],
    lights: lamps([[2432, -4256], [4256, -4256], [4256, -1888], [2432, -1888], [3328, -4256], [3328, -1888]], 416), // 160 over the gantry
    purpose: "the boss arena", state: "the Excavator waits on the floor", play: "the boss; circle on the floor or fight from the gantries" }),
];

// ---- doors: a gate is a func_door that the strike shuts and opens ----
const doors = [
  { a: "pad", b: "canyon_a", width: 480, height: 600 },
  { a: "canyon_a", b: "canyon_b", width: 480, height: 600 },
  { a: "canyon_b", b: "gate_yard", width: 480, height: 600 },
  { a: "gate_yard", b: "hangar", type: "gate", name: "hangar_in", starts_open: true, width: 256, height: 224 },
  { a: "hangar", b: "corridor_a", type: "gate", name: "hangar_out", width: 192, height: 192 },
  { a: "corridor_a", b: "control", width: 192, height: 192 },
  { a: "control", b: "tunnel_a", width: 256, height: 208 },
  { a: "tunnel_a", b: "cave", width: 256, height: 224 },
  { a: "cave", b: "tunnel_b", type: "gate", name: "cave_out", width: 256, height: 224, at: 0.85 },
  { a: "tunnel_b", b: "plant", type: "gate", name: "plant_in", starts_open: true, width: 256, height: 224 },
  { a: "plant", b: "bay_n", width: 256, height: 224 },
  { a: "plant", b: "bay_e", width: 256, height: 224 },
  { a: "plant", b: "bay_s", width: 256, height: 224 },
  { a: "plant", b: "corridor_b", type: "gate", name: "plant_out", width: 192, height: 192 },
  { a: "corridor_b", b: "pit_edge", width: 192, height: 192 },
  { a: "pit_edge", b: "pit", type: "gate", name: "pit_in", starts_open: true, width: 256, height: 224, y: 0 },
];

// ---- the strike ----
const wave = (arena, n, monster, count, x, z, extra = {}) => ({ arena, wave: n, monster, count, x, z, spread: 56, ...extra });
const goldsrc = {
  sky_box: false,
  sky: "rally01",
  sun: { color: [255, 214, 176], brightness: 230, pitch: -55, yaw: 35 },
  starts: 4,
  monsters: { robots: ROBOT, crawlers: CRAWLER, mutants: MUTANT, mutants_many: MUTANT },
  bodies: BODIES,
  materials: TEXTURES,
  checkpoints: [
    { room: "pad", x: -5760, z: 2944, radius: 160, id: "cp_pad" },
    { room: "gate_yard", x: -2880, z: 640, radius: 160, id: "cp_gate" },
    { room: "corridor_a", x: -1664, z: -1088, radius: 112, id: "cp_hangar" },
    { room: "tunnel_a", x: -3840, z: -2176, radius: 128, id: "cp_tunnel" },
    { room: "tunnel_b", x: -1920, z: -3584, radius: 128, id: "cp_tunnels" },
    { room: "pit_edge", x: 2048, z: -3072, radius: 128, id: "cp_pit" },
  ],
  arenas: [
    { room: "hangar", name: "arena_hangar", inset: 128, doors: ["hangar_in"], exits: ["hangar_out"], wave_gap: 4, message: "The hangar doors lock" },
    { room: "plant", name: "arena_plant", inset: 128, doors: ["plant_in"], exits: ["plant_out"], wave_gap: 5, message: "Lockdown in the processing plant" },
  ],
  waves: [
    wave("arena_hangar", 1, ROBOT, 3, -900, -560), wave("arena_hangar", 1, CRAWLER, 3, -900, 960),
    wave("arena_hangar", 2, ROBOT, 3, -2400, -600), wave("arena_hangar", 2, ROBOT, 2, -1088, 192), wave("arena_hangar", 2, CRAWLER, 4, -1600, 960, { delay: 3 }),
    wave("arena_plant", 1, ROBOT, 2, -384, -5632), wave("arena_plant", 1, ROBOT, 2, 1024, -4096), wave("arena_plant", 1, ROBOT, 2, -384, -2560),
    wave("arena_plant", 2, FLYER, 4, -1024, -4600), wave("arena_plant", 2, CRAWLER, 3, 1024, -4096), wave("arena_plant", 2, CRAWLER, 3, -384, -2560, { delay: 2 }),
    wave("arena_plant", 3, ROBOT, 2, -384, -5632), wave("arena_plant", 3, ROBOT, 2, -384, -2560), wave("arena_plant", 3, FLYER, 3, 1024, -4096, { delay: 3 }), wave("arena_plant", 3, MUTANT, 2, 1024, -4096, { delay: 5 }),
  ],
  bosses: [
    { room: "cave", name: "boss_spider", monster: SPIDER, title: "Spider mech", x: -5120, z: -2304, radius: 800, height: 320, exits: ["cave_out"], final: 0, heading: 90 },
    { room: "pit", name: "boss_pit", monster: MECH, title: "Excavator", x: 3456, z: -3072, radius: 1100, height: 900, doors: ["pit_in"], final: 1, heading: 270,
      chest: { x: 3328, z: -3072, heading: 270 } },
  ],
  // the decoration pass: the rally map's static models (they do not collide; CLIP round each, as wide as it is in any turn)
  models: [
    { model: "models/h9/rally01/rally01_dish1.mdl", x: -5320, z: 2480, heading: 225, clip: [-120, -120, 120, 120, 200] },
    { model: "models/h9/rally01/rally01_dish2.mdl", x: -6160, z: 3380, heading: 300, clip: [-150, -150, 150, 150, 200] },
    { model: "models/h9/rally01/rally01_tyres.mdl", x: -5700, z: 2480, heading: 20, clip: [-56, -56, 56, 56, 48] },
    { model: "models/h9/rally01/rally01_wreck_truck.mdl", x: -3480, z: 470, heading: 90, clip: [-200, -130, 240, 155, 220] },
    { model: "models/h9/rally01/rally01_pylon1.mdl", x: 4040, z: -4040, heading: 0, clip: [-72, -72, 72, 72, 568] },
    { model: "models/h9/rally01/rally01_pylon2.mdl", x: 3900, z: -2400, heading: 90, clip: [-66, -192, 66, 192, 668] },
  ],
};

const sheet = {
  place: "adv_mars",
  layer: 0,
  name: "Mars outpost strike",
  note: "GoldSrc units (profile goldsrc). Written by msscript/maps/strike_mars/sheet.mjs; edit that script, not this file. Rooms open to the sky are sealed by their own rock walls and a sky lid (goldsrc.sky_box false).",
  profile: "goldsrc",
  entrance: "pad",
  exits: [],
  door: { width: 192, height: 192 },
  eye: 64,
  light: { ambient: 0.081, sky: 0.12, dark: [0, 100], note: "lit by sodium lamps inside and the sun outside; no darkness goal" },
  fights: { enemies: { robots: 3, crawlers: 4, mutants: 3, mutants_many: 5 } },
  materials: MATERIALS,
  rooms,
  doors,
  path: ["pad", "canyon_a", "canyon_b", "gate_yard", "hangar", "corridor_a", "control", "tunnel_a", "cave", "tunnel_b", "plant", "corridor_b", "pit_edge", "pit"],
  figures: [{ faction: "player", room: "pad", x: -5760, z: 2944, heading: 90, pose: "standing", note: "the landing" }],
  goldsrc,
};
const out = join(HERE, "adv_mars.json");
writeFileSync(out, JSON.stringify(sheet, null, 1) + "\n");
console.log(`wrote ${out}: ${rooms.length} rooms, ${doors.length} doors, ${goldsrc.waves.length} wave spots, ${goldsrc.bosses.length} bosses`);
