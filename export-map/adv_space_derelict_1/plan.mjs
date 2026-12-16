// THE DERELICT'S PLAN: every room, doorway and height. x across the ship (east +), y along it (bow +, north), z up; a box is
// [x0, y0, z0, x1, y1, z1], a room's box its inside (kit.mjs room() puts 16 of wall round it). Rooms that meet share one wall:
// their insides stand 16 apart, and a doorway is a hole through that wall.
//
//   the hangar (aft)    two landing bays side by side under a roof with a gate over each (two leaves that slide apart, out over
//                       space on rails) and a failing forcefield in each opening; a hole torn in the roof. Vacuum.
//   lock A              from the hangar into the shelter
//   the shelter         the one room the crew kept their air in: where a beam-down arrives (the player spawns). Air.
//   lock B              from the shelter into the ship
//   deck 1              the spine corridor; the cargo hold (west), the crew quarters (east), the med bay behind lock C (east,
//                       air, a checkpoint); the stairwell at the spine's head. Vacuum but for the med bay.
//   deck 2 (the bow)    up the stairwell: a corridor, engineering (west), and the bridge (the boss), the captain's cabin behind
//                       it (the chest, open when the boss is dead). Vacuum.
// Every room is dark; the ship's emergency lamps still blink (build.mjs).

export const FLOOR = 0;      // deck 1
export const DECK2 = 288;    // deck 2's floor: the stairwell's 18 steps of 16
export const SKY_TOP = 2800; // a ship coming down to a bay wants 2,122 of open sky over the pad (docs/SPACEDOCK_MEASUREMENTS.txt)

/** The space round the hull, sealed with sky: wide enough across for the gates' leaves, open, and their rails (ROOF). */
export const SPACE = [-2900, -2100, -700, 2900, 8100, SKY_TOP];

// ---- the hangar: its roof at the top of its walls (880), an opening over each pad
export const HANGAR = [-1500, -1350, FLOOR, 1500, 1350, 880];
/** The roof: its thickness, the gates' time to open (seconds), the rails' ends across x, and the hole torn in it by the east wall. */
export const ROOF = { thick: 16, seconds: 7, rails: [-2560, 2560], torn: [1262, -620, 880, 1470, -280, 896] };
/** The bays: info_h9_dock at the middle of each pad on its floor; a pad is the largest ship (2400 x 1056 x 706) and its margin. */
export const BAYS = [
  { bay: 1, at: [0, -575, FLOOR], pad: [-1225, -1128, FLOOR, 1225, -22, FLOOR + 706] },
  { bay: 2, at: [0, 575, FLOOR], pad: [-1225, 22, FLOOR, 1225, 1128, FLOOR + 706] },
];

// ---- the way in: lock A, the shelter, lock B
export const LOCK_A = { chamber: [-112, 1382, FLOOR, 112, 1574, 144], outer: 1366, inner: 1582 };
export const SHELTER = [-256, 1590, FLOOR, 256, 1990, 160];
export const LOCK_B = { chamber: [-112, 2006, FLOOR, 112, 2198, 144], outer: 2206, inner: 1998 };

// ---- deck 1
export const SPINE = [-96, 2214, FLOOR, 96, 4800, 160];
export const CARGO = [-900, 2300, FLOOR, -112, 3300, 320];
export const QUARTERS = [112, 2300, FLOOR, 800, 3100, 144];
export const LOCK_C = { chamber: [112, 3420, FLOOR, 300, 3580, 144], outer: 104, inner: 308 };
export const MEDBAY = [316, 3300, FLOOR, 800, 3700, 144];
export const STAIRS = { well: [-96, 4816, FLOOR, 96, 5420, 448], from: 4840, run: 28, steps: 18, rise: 16, landing: [5344, 5420] };

// ---- deck 2
export const CORRIDOR = [-96, 5436, DECK2, 96, 6300, DECK2 + 136];
export const ENGINE = [-900, 5500, DECK2, -112, 6300, DECK2 + 312];
export const BRIDGE = [-640, 6316, DECK2, 640, 7100, DECK2 + 232];
export const CABIN = [-200, 7116, DECK2, 200, 7400, DECK2 + 144];

/** The hull round decks 1 and 2, from the hangar's bow wall to the bridge, which stands out of its bow: its inside (32 thick). The pocket
 * between it and the rooms holds nothing, so the compiler fills it. */
export const HULL = [-1140, 1382, -48, 1140, 6300, 640];

/** Closets the monsters come out of, out of sight of the room they open on (strike.mjs). */
export const CLOSETS = {
  cargo: [-1100, 2600, FLOOR, -916, 2760, 128],
  quarters: [816, 2780, FLOOR, 1000, 2940, 128],
  engine: [-1100, 5640, DECK2, -916, 5800, DECK2 + 128],
  corridor: [112, 5560, DECK2, 300, 5720, DECK2 + 128],
};

// ---- the doorways: holes through the wall two rooms share (a door's leaves stand in some of them)
const z1 = FLOOR, z2 = DECK2;
export const WAYS = {
  hangarLockA: [-80, 1340, z1, 80, 1392, z1 + 128],
  lockAShelter: [-80, 1569, z1, 80, 1595, z1 + 128],
  shelterLockB: [-80, 1985, z1, 80, 2011, z1 + 128],
  lockBSpine: [-80, 2193, z1, 80, 2219, z1 + 128],
  spineCargo: [-117, 2700, z1, -91, 2860, z1 + 128],
  spineQuarters: [91, 2420, z1, 117, 2580, z1 + 128],
  spineLockC: [91, 3440, z1, 117, 3560, z1 + 128],
  lockCMedbay: [295, 3440, z1, 321, 3560, z1 + 128],
  spineStairs: [-80, 4795, z1, 80, 4821, z1 + 128],
  stairsCorridor: [-80, 5415, z2, 80, 5441, z2 + 128],
  corridorEngine: [-117, 5880, z2, -91, 6040, z2 + 128],
  corridorBridge: [-80, 6295, z2, 80, 6321, z2 + 128],
  bridgeCabin: [-64, 7095, z2, 64, 7121, z2 + 128],
  cargoCloset: [-921, 2640, z1, -895, 2720, z1 + 112],
  quartersCloset: [795, 2820, z1, 821, 2900, z1 + 112],
  engineCloset: [-921, 5680, z2, -895, 5760, z2 + 112],
  corridorCloset: [91, 5600, z2, 117, 5680, z2 + 112],
};
/** The bridge's viewports: holes in its east and west walls to the stars, glass in them (build.mjs). */
export const VIEWPORTS = [[-661, 6460, z2 + 96, -635, 6960, z2 + 200], [635, 6460, z2 + 96, 661, 6960, z2 + 200]];

/** Where a beam-down arrives: the shelter, in two rows looking aft at lock A (yaw 270). */
export const SPAWNS = [-170, -90, -10, 70].flatMap((x) => [1700, 1820].map((y) => [x, y, FLOOR]));
/** The adventure gate (the owner, 2026-12-15): in the shelter, before a sealed blast door in its east wall, facing the room (ARP_H9Gate
 * draws its field: gates.ini, docs/ARP_GATE.txt). The spawns stand west of it, out of its light. */
export const GATE = { door: [240, 1730, FLOOR, 256, 1850, FLOOR + 128], at: [208, 1790, FLOOR + 36], angle: 180 };
