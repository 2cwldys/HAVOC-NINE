// The AFK room: a sealed waiting room far outside the three cities, where ARP_H9Afk puts a player who types /afk (or picks "Go AFK" in the
// menu) after the same wait as leaving the server. Nobody walks in or out of it: there is no door, no teleport and no waypoint, only rock
// round it, so nothing in the cities sees, hears or shoots into it. The plugin takes a player in and out (configs\arp\maps\h9_tsrp_hive\afk.ini
// holds the same numbers as AFK_ROOM and AFK_PAD below), keeps everybody in it from harm, and sends away any monster that ends up in it.
//
// Where: in the empty space of Xenon City's shelf (z 411 .. 4040), east of the city's sealed box (which ends at x 1822), so it is more than
// 1000 units from any place of the cities. The world's box stays as it was (x -3977 .. 3792, y -4036 .. 4040).
// Its box is 512 x 384 x 216: no two points in it are 700 units apart, which is the nearest an msscript hunter may be put round the player
// it hunts, so none can ever be put into it from a player standing inside.
//
// What it is: a survivors' shelter in the style of Xenon's undercity (its fire-barrel tunnels: grated walls, dark concrete, riveted metal, at
// Xenon's own texture scales) with a lounge in the style of Paradise's flats (dark wood panels, a wooden floor, a rubber ceiling), measured
// from the map itself (`node afkroom.mjs refs` draws the rooms it copies). Four spaces, joined:
//   the hall      a barrel-vaulted tunnel (a half circle of 16 pieces) with three dark ribs on round columns, rounded corners, round pipes
//                 along the walls, two arched niches, a lamp hung from the vault over its middle, a mattress, a table with stools,
//                 debris, and "AFK" painted on a plate on the west wall
//   the alcove    at the hall's east end, arched, with the hazard-striped arch of the way back, the pad and the Alexandria portal
//                 (sprites/h9_portal_al.spr, the colour of the city the adventure gate is in), "GATE" glowing a little over it
//   the doorway   arched, in the hall's north wall
//   the lounge    lower, flat-ceilinged: a leather couch (the map's own model, made solid by clip brushes) and an armchair of blocks, a coffee table on a small rug,
//                 a hanging lamp, shelves with junk, a round duct and a fan
// Curves are SMAK's arch, cylinder and cone: convex pieces, 12 to 16 to a half circle (6 to a rounded corner's quarter), textured to the
// world's axes as most of the cities' curves are. The light is the hive's own colours, in pools: the hall's hanging lamp, three dirty
// lamps (one flickers), the lounge's lamp, the portal's blue.
// Walking onto the pad, or E on it, takes the player to the gate.
//
//   addAfkRoom(map)   merge.mjs's last step: stops the build if anything of the cities stands where the room goes, then adds it
//   AFK_ROOM          the room's box, and inAfkRoom(point, margin) for the scripts that place things (spots, waypoints) to keep out of it
//                     (..\keepout.mjs stops every spot script that would put something in it)
//
//   node afkroom.mjs views   pictures of the room from out\h9_tsrp_hive.bsp (the map's own light, the portal's sprite from H9XASH\ts), as views.mjs
//                            draws the city: into afk_previews\
//   node afkroom.mjs refs    the same of the cities' rooms it is modelled on: afk_previews\ref-*.png
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { K, M, SMAK } from "../lib.mjs";
import { portalSprite } from "./portals.mjs";
const S = await import(pathToFileURL(join(SMAK, "make/maps/source.mjs")).href);
const { arch, box, carve, cone, cylinder, fitted, light, pointEntity } = S;

// the box round the room's spaces (afk.ini [room] is this box); WALL is the rock round it
export const AFK_ROOM = { x0: 2880, x1: 3392, y0: -3392, y1: -3008, floor: 2304, top: 2520 };
export const AFK_WALL = 16;
// the pad of the way back (afk.ini [pad]) and its middle
export const AFK_PAD = { x0: 3300, x1: 3380, y0: -3304, y1: -3224, high: 2 };

/** Whether a point is inside the room's box, grown by `margin` on every side. */
export function inAfkRoom([x, y, z], margin = 0) {
  const R = AFK_ROOM;
  return x >= R.x0 - margin && x <= R.x1 + margin && y >= R.y0 - margin && y <= R.y1 + margin && z >= R.floor - margin && z <= R.top + margin;
}

const t = (name, scale = 1, more = {}) => ({ name, scale, ...more });
// The recipe, from the rooms it copies (the textures, and the scales the cities put on them):
// Xenon's undercity: grated walls (e6basegrate 1.5), dark concrete floors and vaults (conc_lnd_crete 2.5), riveted metal (cds_metalw3b 2,
// e6bmetal, e6bmetal2), its rusty barrel metal (generic034 1 x 0.9); Paradise's flats: dark wood panels (cds_woodwall 1.5), a wooden
// floor (WOODFLOOR02_256), a rubber ceiling (rub-cover2), wooden beams (HOWOOD1), grey metal (Pared5d 2).
const GRATE = t("e6basegrate", 1.5), CONC = t("conc_lnd_crete", 2.5), RIVETS = t("cds_metalw3b", 2), DARK = t("e6bmetal"), STEEL = t("e6bmetal2");
const BARREL = t("generic034", [1, 0.9]), GRATE_FLOOR = t("gratefloorcyber");
const WOOD_WALL = t("cds_woodwall", 1.5), WOOD_FLOOR = t("WOODFLOOR02_256"), RUBBER = t("rub-cover2"), BEAM = t("HOWOOD1"), GREY = t("Pared5d", 2);
const CLOTH = t("HOCAR1TOP", 0.5), CLOTH_DARK = t("cpt1_bk", 0.5), SHEET = t("cr_shackroof2", 0.5), CHUNK = t("pkf_concrete5a", 0.5);
const HAZARD = t("h9p_hazard", 0.5), PLATE = t("d_drkmtl_mpanel", 0.5), PAINT = "cd_white", GLOW = "~LIGHT3B", TUBE = "green_orange", SHADE = "au_lampshade";
// the hive's own light colours: Paradise's warm lamps, the portal's blue
const LAMP = [255, 206, 146], WARM = [255, 214, 160], PORTAL = [122, 165, 255];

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
function lettering(word, { wall, out, right, middle, foot, cell, deep, texture }) {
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
        brushes.push(box([xs[0], Math.min(a, b), z0], [xs[1], Math.max(a, b), z1], texture));
        c = e;
      }
    });
  });
  return { brushes, wide };
}

// the spaces (each a box the rock is carved out of; those that touch are one space)
export const AFK_SPACES = {
  hall: { min: [2880, -3360, 2304], max: [3280, -3168, 2520] }, // the vaulted tunnel: walls to SPRING, then the half circle
  alcove: { min: [3280, -3320, 2304], max: [3392, -3208, 2456] }, // the way back, arched
  doorway: { min: [2990, -3168, 2304], max: [3070, -3152, 2408] }, // from the hall to the lounge, arched
  lounge: { min: [2880, -3152, 2304], max: [3168, -3008, 2416] }, // lower, flat-ceilinged
  niche1: { min: [3006, -3392, 2320], max: [3054, -3360, 2392] },
  niche2: { min: [3126, -3392, 2320], max: [3174, -3360, 2392] },
};
const SPRING = 2424; // where the hall's vault starts
const HALL_Y = -3264; // the hall's middle line (and the alcove's)
const RIBS = [2970, 3090, 3210]; // the x of the vault's ribs and their columns
const PIECES = 16; // pieces of a half circle

/** A rounded inside corner: a quarter circle of `radius` filling the corner at `corner` ([x, y]) of a space, `into` [sx, sy] the way the space lies. */
function fillet(corner, into, radius, z0, z1, texture) {
  const [x, y] = corner, [sx, sy] = into;
  const centre = [x + sx * radius, y + sy * radius];
  const min = [Math.min(x, centre[0]), Math.min(y, centre[1])], max = [Math.max(x, centre[0]), Math.max(y, centre[1])];
  // the quarter of the circle that looks into the corner
  const toward = (Math.atan2(-sy, -sx) * 180) / Math.PI;
  return arch("z", { centre, radius, outer: { min, max }, angles: [toward - 45, toward + 45], pieces: 6 }, z0, z1, texture);
}

/** A seat of blocks, its back to `back` ("-x", "+x", "-y", "+y"), its middle at [x, y]. */
function armchair([x, y], back, floor) {
  const brushes = [];
  // laid out facing +x (back at -x), then turned by swapping
  const parts = [
    [[-18, -18, 0], [18, 18, 16], CLOTH_DARK], // the base
    [[-14, -14, 16], [16, 14, 21], CLOTH], // the cushion
    [[-18, -18, 16], [-10, 18, 46], CLOTH_DARK], // the back
    [[-10, -18, 16], [18, -12, 30], CLOTH_DARK], // the arms
    [[-10, 12, 16], [18, 18, 30], CLOTH_DARK],
  ];
  const turn = { "-x": ([a, b]) => [a, b], "+x": ([a, b]) => [-a, -b], "-y": ([a, b]) => [-b, a], "+y": ([a, b]) => [b, -a] }[back];
  for (const [lo, hi, tex] of parts) {
    const p = turn([lo[0], lo[1]]), q = turn([hi[0], hi[1]]);
    brushes.push(box([x + Math.min(p[0], q[0]), y + Math.min(p[1], q[1]), floor + lo[2]], [x + Math.max(p[0], q[0]), y + Math.max(p[1], q[1]), floor + hi[2]], tex));
  }
  return brushes;
}

/** A crate, its picture whole on each side. */
const crate = (min, max, picture = "xcrate10a", size = [48, 48]) => box(min, max, fitted(picture, size, min, max, { whole: true, faces: ["north", "south", "east", "west", "top"], rest: t(picture, 0.5) }));

/** A model the map already uses (ts_model), standing at `at` turned `yaw`. */
const model = (name, at, yaw) => pointEntity("ts_model", at, { model: name, angles: `0 ${yaw} 0`, rendercolor: "0 0 0" });

/** The room: { brushes, entities }, in the merged map's coordinates. */
export function afkRoom() {
  const R = AFK_ROOM, P = AFK_PAD, F = R.floor, Sp = AFK_SPACES;
  const brushes = [], entities = [];
  const add = (...list) => brushes.push(...list.flat());

  // ---- the shell: the spaces carved out of their own rock, so the room is sealed by itself --------------------------------------
  add(carve([
    { ...Sp.hall, texture: { floor: CONC, ceiling: CONC, wall: GRATE }, bands: [{ z0: F, z1: SPRING, wall: GRATE }, { z0: SPRING, z1: Sp.hall.max[2], wall: CONC }] },
    { ...Sp.alcove, texture: { floor: GRATE_FLOOR, ceiling: DARK, wall: DARK } },
    { ...Sp.doorway, texture: { floor: CONC, ceiling: RIVETS, wall: RIVETS } },
    { ...Sp.lounge, texture: { floor: WOOD_FLOOR, ceiling: RUBBER, wall: WOOD_WALL }, bands: [{ z0: F, z1: F + 24, wall: GREY }, { z0: F + 24, z1: Sp.lounge.max[2], wall: WOOD_WALL }] },
    { ...Sp.niche1, texture: { floor: RIVETS, ceiling: CONC, wall: CONC } },
    { ...Sp.niche2, texture: { floor: RIVETS, ceiling: CONC, wall: CONC } },
  ], AFK_WALL, { floor: CONC, ceiling: CONC, wall: GRATE }));

  // ---- the hall's barrel vault: a half circle of 16 pieces from the walls' top, and its three ribs on round columns ---------------
  const hallR = (Sp.hall.max[1] - Sp.hall.min[1]) / 2;
  add(arch("x", { centre: [HALL_Y, SPRING], radius: hallR, outer: { min: [Sp.hall.min[1], SPRING], max: [Sp.hall.max[1], Sp.hall.max[2]] }, pieces: PIECES }, Sp.hall.min[0], Sp.hall.max[0], CONC));
  for (const x of RIBS) {
    add(arch("x", { centre: [HALL_Y, SPRING], radius: hallR - 10, outer: hallR, pieces: PIECES }, x - 8, x + 8, DARK));
    for (const y of [Sp.hall.min[1] + 8, Sp.hall.max[1] - 8]) {
      add(cylinder("z", [x, y], 10, F + 8, SPRING - 8, DARK, { sides: 24 }));
      add(cylinder("z", [x, y], 13, F, F + 8, RIVETS, { sides: 24 }), cylinder("z", [x, y], 13, SPRING - 8, SPRING, RIVETS, { sides: 24 }));
    }
  }
  // a riveted band where the walls meet the vault
  add(box([Sp.hall.min[0], Sp.hall.min[1], SPRING - 6], [Sp.hall.max[0], Sp.hall.min[1] + 3, SPRING], RIVETS), box([Sp.hall.min[0], Sp.hall.max[1] - 3, SPRING - 6], [Sp.hall.max[0], Sp.hall.max[1], SPRING], RIVETS));
  // rounded corners, the hall's four and the lounge's four
  const H = Sp.hall, L = Sp.lounge;
  add(fillet([H.min[0], H.min[1]], [1, 1], 32, F, SPRING, GRATE), fillet([H.min[0], H.max[1]], [1, -1], 32, F, SPRING, GRATE));
  add(fillet([H.max[0], H.min[1]], [-1, 1], 32, F, SPRING, GRATE), fillet([H.max[0], H.max[1]], [-1, -1], 32, F, SPRING, GRATE));
  add(fillet([L.min[0], L.min[1]], [1, 1], 24, F, L.max[2], WOOD_WALL), fillet([L.min[0], L.max[1]], [1, -1], 24, F, L.max[2], WOOD_WALL));
  add(fillet([L.max[0], L.min[1]], [-1, 1], 24, F, L.max[2], WOOD_WALL), fillet([L.max[0], L.max[1]], [-1, -1], 24, F, L.max[2], WOOD_WALL));
  // pipes along the walls: two on the south wall, one on the north, round
  add(cylinder("x", [H.min[1] + 9, SPRING - 18], 4, H.min[0], H.max[0], STEEL, { sides: 16 }), cylinder("x", [H.min[1] + 7, SPRING - 30], 3, H.min[0], H.max[0], BARREL, { sides: 16 }));
  add(cylinder("x", [H.max[1] - 8, SPRING - 12], 5, H.min[0], H.max[0], STEEL, { sides: 16 }));
  for (const x of [2930, 3150, 3250]) add(box([x - 2, H.min[1], SPRING - 34], [x + 2, H.min[1] + 13, SPRING - 14], DARK)); // their brackets

  // ---- the niches in the south wall, arched, with junk in them -------------------------------------------------------------------
  for (const n of [Sp.niche1, Sp.niche2]) {
    const cx = (n.min[0] + n.max[0]) / 2, r = (n.max[0] - n.min[0]) / 2;
    add(arch("y", { centre: [cx, n.max[2] - r], radius: r, outer: { min: [n.min[0], n.max[2] - r], max: [n.max[0], n.max[2]] }, pieces: 12 }, n.min[1], n.max[1], CONC));
  }
  add(cylinder("z", [3018, -3378], 3, 2320, 2328, BARREL, { sides: 12 }), cylinder("z", [3026, -3382], 3, 2320, 2330, BARREL, { sides: 12 }), crate([3034, -3388, 2320], [3050, -3372, 2332]));
  add(box([3128, -3390, 2348], [3172, -3362, 2350], BEAM), crate([3132, -3386, 2320], [3152, -3366, 2340], "xcrate10b", [80, 48]), crate([3150, -3384, 2350], [3166, -3370, 2360]));

  // ---- a dim warm lamp hung from the vault over the hall's middle, the room's main pool of light (Paradise's warm colour) -----------
  const middle = [3030, HALL_Y];
  add(box([middle[0] - 0.5, middle[1] - 0.5, SPRING + 2], [middle[0] + 0.5, middle[1] + 0.5, Sp.hall.max[2] - 2], DARK));
  add(cone("z", middle, 14, SPRING - 10, SPRING + 2, SHADE, { sides: 16, top: 5 }));
  entities.push(light([middle[0], middle[1], SPRING - 18], { color: WARM, brightness: 130, _fade: "1.0" }));
  // an old mattress on the floor under the AFK sign, a pillow on it
  add(box([2900, -3326, F], [2940, -3250, F + 7], { top: CLOTH_DARK, sides: CLOTH, bottom: CLOTH }), box([2904, -3322, F + 7], [2936, -3304, F + 11], CLOTH));

  // ---- a table with three stools ------------------------------------------------------------------------------------------------
  add(box([3141, -3316, F + 30], [3189, -3284, F + 33], BEAM));
  for (const [x, y] of [[3144, -3313], [3183, -3313], [3144, -3290], [3183, -3290]]) add(box([x, y, F], [x + 3, y + 3, F + 30], DARK));
  for (const [x, y] of [[3165, -3338], [3165, -3262], [3208, -3300]]) {
    add(cylinder("z", [x, y], 6, F, F + 18, DARK, { sides: 16 }), cylinder("z", [x, y], 9, F + 18, F + 21, BEAM, { sides: 16 }));
  }
  add(cylinder("z", [3152, -3304], 2.5, F + 33, F + 39, BARREL, { sides: 12 }), crate([3170, -3300, F + 33], [3182, -3290, F + 41]));

  // ---- debris: crates in the north-east corner, sheets and concrete by the south wall ---------------------------------------------
  add(crate([3228, -3204, F], [3260, -3172, F + 32]), crate([3234, -3198, F + 32], [3254, -3178, F + 52], "xcrate10c", [80, 48]));
  add(box([3216, -3346, F], [3252, -3328, F + 2], SHEET), box([3222, -3342, F + 2], [3258, -3324, F + 4], SHEET));
  add(box([3180, -3350, F], [3194, -3336, F + 10], CHUNK, { bevel: 2 }), box([2925, -3356, F], [2939, -3344, F + 7], CHUNK, { bevel: 2 }));

  // ---- the hall's light: two dirty lamps on the north wall (the eastern one flickers), one over the AFK sign ---------------------
  for (const [x, style] of [[2925, 0], [3150, 10]]) {
    const min = [x - 10, H.max[1] - 10, SPRING - 28], max = [x + 10, H.max[1], SPRING - 20];
    add(box(min, max, { sides: DARK, top: DARK, bottom: TUBE }));
    entities.push(light([x, H.max[1] - 16, SPRING - 36], { color: LAMP, brightness: 70, _fade: "1.0", ...(style ? { style: String(style) } : {}) }));
  }
  add(box([H.min[0], HALL_Y - 10, 2426], [H.min[0] + 10, HALL_Y + 10, 2432], { sides: DARK, top: DARK, bottom: TUBE }));
  entities.push(light([H.min[0] + 18, HALL_Y, 2418], { color: LAMP, brightness: 45, _fade: "1.0" }));

  // ---- "AFK" painted on a metal plate on the west wall ------------------------------------------------------------------------------
  const afk = lettering("AFK", { wall: H.min[0] + 3, out: 1, right: 1, middle: HALL_Y, foot: 2366, cell: 6, deep: 1, texture: PAINT });
  add(box([H.min[0], HALL_Y - afk.wide / 2 - 10, 2356], [H.min[0] + 3, HALL_Y + afk.wide / 2 + 10, 2418], { east: DARK, sides: RIVETS }));
  add(afk.brushes);

  // ---- the arched doorway to the lounge, framed in riveted metal on both sides ------------------------------------------------------
  const D = Sp.doorway, dR = (D.max[0] - D.min[0]) / 2, dC = [(D.min[0] + D.max[0]) / 2, D.max[2] - dR];
  add(arch("y", { centre: dC, radius: dR, outer: { min: [D.min[0], dC[1]], max: [D.max[0], D.max[2]] }, pieces: 12 }, D.min[1], D.max[1], RIVETS));
  for (const [y0, y1] of [[D.min[1] - 4, D.min[1]], [D.max[1], D.max[1] + 4]]) {
    add(arch("y", { centre: dC, radius: dR, outer: dR + 8, pieces: 12 }, y0, y1, DARK));
    add(box([D.min[0] - 8, y0, F], [D.min[0], y1, dC[1]], DARK), box([D.max[0], y0, F], [D.max[0] + 8, y1, dC[1]], DARK));
  }

  // ---- the lounge: beams, a couch and an armchair, a coffee table on a small rug, a hanging lamp, shelves, a duct and a fan ---------
  for (const x of [2960, 3090]) add(box([x - 8, L.min[1], L.max[2] - 10], [x + 8, L.max[1], L.max[2]], BEAM));
  entities.push(model("models/h9/couch_leather-black.mdl", [3010, L.max[1] - 28, F], 270));
  // a model is a point to the game, so players would walk through the couch: clip brushes in its shape (measured from the model's
  // vertices: 172 x 52, the back 12 deep and 54 high, the seat 24 high, the arms 20 wide and 41 high) stop players in every hull,
  // standing and crouching, and let them sit or stand on it; bullets and light pass, as through the model
  const couch = { x0: 2924, x1: 3096, front: L.max[1] - 54, back: L.max[1] - 14 };
  add(box([couch.x0, couch.back, F], [couch.x1, L.max[1], F + 54], "CLIP"), box([couch.x0 + 20, couch.front, F], [couch.x1 - 20, couch.back, F + 24], "CLIP"));
  for (const [x0, x1] of [[couch.x0, couch.x0 + 20], [couch.x1 - 20, couch.x1]]) add(box([x0, couch.front, F], [x1, couch.back, F + 41], "CLIP"));
  add(armchair([2914, -3092], "-x", F));
  const rug = { min: [2962, -3126, F], max: [3058, -3070, F + 1] };
  add(box(rug.min, rug.max, fitted("sinrug", [128, 128], rug.min, rug.max, { whole: true, faces: ["top"], rest: CLOTH_DARK })));
  add(box([2984, -3108, F + 15], [3040, -3086, F + 18], BEAM));
  for (const [x, y] of [[2986, -3106], [3035, -3106], [2986, -3091], [3035, -3091]]) add(box([x, y, F + 1], [x + 3, y + 3, F + 15], DARK));
  add(cylinder("z", [3000, -3097], 2.5, F + 18, F + 24, BARREL, { sides: 12 }));
  // the hanging lamp: a shade on a chain, and its pool of warm light
  const lamp = [3012, -3097];
  add(box([lamp[0] - 0.5, lamp[1] - 0.5, L.max[2] - 26], [lamp[0] + 0.5, lamp[1] + 0.5, L.max[2] - 10], DARK));
  add(cone("z", lamp, 12, L.max[2] - 38, L.max[2] - 26, SHADE, { sides: 16, top: 4 }));
  entities.push(light([lamp[0], lamp[1], L.max[2] - 44], { color: WARM, brightness: 110, _fade: "1.0" }));
  // shelves with junk against the east wall
  const sh = { x0: 3148, x1: 3166, y0: -3126, y1: -3058 };
  add(box([sh.x0, sh.y0, F], [sh.x1, sh.y0 + 2, F + 88], BEAM), box([sh.x0, sh.y1 - 2, F], [sh.x1, sh.y1, F + 88], BEAM));
  for (const z of [F + 2, F + 30, F + 58, F + 86]) add(box([sh.x0, sh.y0 + 2, z - 2], [sh.x1, sh.y1 - 2, z], BEAM));
  add(crate([3150, -3122, F + 2], [3164, -3108, F + 14]), crate([3150, -3104, F + 30], [3164, -3086, F + 40], "xcrate10b", [80, 48]), crate([3152, -3080, F + 58], [3164, -3068, F + 70], "xcrate10c", [80, 48]));
  add(cylinder("z", [3157, -3076], 3, F + 30, F + 38, BARREL, { sides: 12 }), cylinder("z", [3157, -3068], 3, F + 30, F + 37, STEEL, { sides: 12 }), cylinder("z", [3156, -3112], 3, F + 58, F + 66, BARREL, { sides: 12 }));
  add(box([3150, -3100, F + 58], [3164, -3090, F + 61], CLOTH), box([3151, -3082, F + 2], [3165, -3066, F + 22], CHUNK));
  // a round duct along the ceiling, on straps, and a fan in the west wall
  add(cylinder("x", [L.max[1] - 22, L.max[2] - 14], 9, L.min[0], L.max[0], DARK, { sides: 16 }));
  for (const x of [2930, 3040, 3130]) add(box([x - 2, L.max[1] - 32, L.max[2] - 24], [x + 2, L.max[1] - 12, L.max[2]], DARK));
  const fan = { y: -3064, z: 2372, r: 20 };
  const capMin = [L.min[0], fan.y - fan.r, fan.z - fan.r], capMax = [L.min[0] + 6, fan.y + fan.r, fan.z + fan.r];
  add(cylinder("x", [fan.y, fan.z], fan.r, L.min[0], L.min[0] + 6, { east: fitted("mtl22vent", [128, 128], capMin, capMax, { whole: true, faces: ["east"] }).east, sides: DARK }, { sides: 24 }));
  add(arch("x", { centre: [fan.y, fan.z], radius: fan.r, outer: fan.r + 3, angles: [0, 360], pieces: 24 }, L.min[0], L.min[0] + 8, DARK));

  // ---- the way back: the arched alcove, its hazard-striped arch, the pad, the portal, "GATE" over it -----------------------------
  const A = Sp.alcove, aR = (A.max[1] - A.min[1]) / 2, aC = [HALL_Y, A.max[2] - aR];
  add(arch("x", { centre: aC, radius: aR, outer: { min: [A.min[1], aC[1]], max: [A.max[1], A.max[2]] }, pieces: PIECES }, A.min[0], A.max[0], DARK));
  const fr = 12; // the hazard frame's width, inside the alcove's mouth
  add(arch("x", { centre: aC, radius: aR - fr, outer: aR, pieces: PIECES }, A.min[0], A.min[0] + 12, HAZARD));
  add(box([A.min[0], A.min[1], F], [A.min[0] + 12, A.min[1] + fr, aC[1]], HAZARD), box([A.min[0], A.max[1] - fr, F], [A.min[0] + 12, A.max[1], aC[1]], HAZARD));
  add(box([A.max[0] - 4, A.min[1] + 16, F], [A.max[0], A.max[1] - 16, aC[1] + 40], PLATE)); // the dark back of the alcove, so the portal glows over it
  const padMin = [P.x0, P.y0, F], padMax = [P.x1, P.y1, F + P.high];
  add(box(padMin, padMax, fitted("h9p_pad", [256, 256], padMin, padMax, { whole: true, faces: ["top"], rest: HAZARD })));
  const gate = lettering("GATE", { wall: A.min[0] - 3, out: -1, right: -1, middle: HALL_Y, foot: 2470, cell: 4, deep: 1, texture: GLOW });
  add(box([A.min[0] - 3, HALL_Y - gate.wide / 2 - 8, 2464], [A.min[0], HALL_Y + gate.wide / 2 + 8, 2504], { west: DARK, sides: RIVETS }));
  add(gate.brushes);
  entities.push(
    pointEntity("env_sprite", [A.max[0] - 18, HALL_Y, F + 60], {
      targetname: "hive_afk_portal",
      model: portalSprite("al"),
      scale: "1.25",
      rendermode: "5",
      renderamt: "255",
      framerate: "12",
      spawnflags: "1",
    }),
    light([A.max[0] - 44, HALL_Y, F + 80], { color: PORTAL, brightness: 110, _fade: "1.0" }),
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
  ["afk-1-inside-to-the-portal", [2900, -3250, 2376], [3392, -3264, 2396]],
  ["afk-2-the-portal", [3196, -3222, 2364], [3392, -3264, 2372]],
  ["afk-3-inside-to-the-sign", [3262, -3226, 2384], [2880, -3270, 2386]],
  ["afk-4-the-lounge", [3066, -3142, 2362], [2896, -3030, 2350]],
  ["afk-5-through-the-doorway", [3120, -3040, 2364], [3020, -3236, 2352]],
];
// the cities' rooms the AFK room copies: Xenon's undercity with its fire barrels, and a Paradise flat
const REFS = [
  ["ref-xenon-fire", [505, 1080, 650], [505, 936, 600]],
  ["ref-xenon-undercity", [505, 1356, 620], [505, 936, 600]],
  ["ref-xenon-fire-2", [-2236, 631, 635], [-2236, 211, 615]],
  ["ref-paradise-flat", [-2688, -1920, -736], [-2588, -1920, -746]],
];
const which = process.argv[2];
if (process.argv[1] && fileURLToPath(import.meta.url) === process.argv[1] && (which === "views" || which === "refs")) {
  const bsp = M.readBsp(readFileSync(join(HERE, "out", "h9_tsrp_hive.bsp")));
  const game = join(HERE, "..", "..", "H9XASH");
  const out = join(HERE, "afk_previews");
  mkdirSync(out, { recursive: true });
  for (const [name, from, to] of which === "refs" ? REFS : VIEWS) {
    const img = M.drawMap(bsp, { from, to, width: 960, height: 600, brightness: 1.5, labels: false, models: true, folders: [join(game, "ts"), join(game, "valve")] });
    writeFileSync(join(out, `${name}.png`), K.png(img.width, img.height, img.rgba));
    console.log(`  ${join(out, `${name}.png`)}`);
  }
}
