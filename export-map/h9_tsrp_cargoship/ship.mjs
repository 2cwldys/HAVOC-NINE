// HAVOC 9's cargo hauler (maps/ships/cargoship.bsp): the owner's layout, roomier, with curved surfaces for a sleek
// interior, one texture theme (the hive's cyber set, embedded). A tall vaulted hold with curved ribs, the spine bridge
// through it and upper catwalks joined by a cross catwalk; a vaulted spine; a round engine room round its core; crew
// rooms with cut corners and curved ceiling coves; a cockpit with a curved glass nose and a wrap-around console.
// It is a sub-BSP: entities named for the ship plugin (ship_terminal, ship_fuel, ship_boarding, ship_transporter, ship_crate_N,
// airlock_outer, cargo_ramp). BSP2, Xash, 4 threads.   node ship.mjs   (map and pictures in out)
// Air (ARP_H9Air, docs\ARP_AIR.txt): on a vacuum map the inside has air (marks named ship_h9_air) and both ways out are airlocks
// that cycle (ship_lock: the starboard lock; ship_stern: the stern door to the pad and an inner door behind it). Elsewhere they are plain doors.
// Units: x stern to bow, y port (+) / starboard (-), z: hold floor 0, main deck 128.
import { heavyLock } from "../heavy.mjs";
import { fileURLToPath, pathToFileURL } from "node:url";
import { resolve } from "node:path";
import { writeFileSync, readFileSync, mkdirSync } from "node:fs";
import { join } from "node:path";
const SMAK = process.env.SMAK ? pathToFileURL(resolve(process.env.SMAK) + "/").href : new URL("../../SMAK/", import.meta.url).href;
const HERE = fileURLToPath(new URL("./", import.meta.url));
const S = await import(SMAK + "make/maps/source.mjs");
const { hullLightPlaces, hullLightReport } = await import("./hull_light.mjs");
const { carve, box, light, playerStart, writeMap, pointEntity, brushEntity, prism, arch, cylinder, stairs, textureLights, fitted } = S;
const { checkPlan, wadTextureNames } = await import(SMAK + "check/maps/plan.mjs");
const { findCompilers, compileMap, compileSummary } = await import(SMAK + "make/maps/compile.mjs");
const { reachOf } = await import(SMAK + "check/maps/reach.mjs");
const { planOfSource, planOf, viewsOf } = await import(SMAK + "check/maps/draw.mjs");
const { readBsp } = await import(SMAK + "core/maps/bsp.mjs");
const { readWad } = await import(SMAK + "core/maps/wad.mjs");
const { png } = await import(SMAK + "core/image.mjs");
// light styles moved out of the host map's way (100 up); SMAK may not have it: then the ship must have no switched light (styles 0 and 255 only)
const { renumberStyles } = await import(SMAK + "make/maps/restyle.mjs").catch(() => ({
  renumberStyles: (bytes) => {
    const odd = readBsp(bytes).faces.flatMap((f) => f.styles).filter((s) => s !== 0 && s !== 255);
    if (odd.length) throw new Error("light styles " + [...new Set(odd)].join(" ") + " and no SMAK make/maps/restyle.mjs to move them");
    return { bytes };
  },
}));

const OUT = HERE + "out";
const PREV = HERE + "out/previews";
const WAD = HERE + "out/hive.wad";
const SHIPWAD = HERE + "h9ship.wad"; // the ship's own: {h9_window, h9_starstreak (gen_space.py)
mkdirSync(OUT, { recursive: true });
mkdirSync(PREV, { recursive: true });
const textures = [...wadTextureNames(readFileSync(WAD)), ...wadTextureNames(readFileSync(SHIPWAD))];
const outside = [
  { name: "outside, front three-quarter", from: [2350, 620, 620], yaw: 205, pitch: -14 },
  { name: "outside, side (starboard)", from: [900, -740, 260], yaw: 90, pitch: -4 },
  { name: "outside, stern three-quarter", from: [-480, 640, 560], yaw: -40, pitch: -18 },
  { name: "outside, from above", from: [900, 0, 800], yaw: 0, pitch: -88 },
  { name: "outside, nose", from: [2400, 0, 220], yaw: 180, pitch: 0 },
  { name: "outside, below", from: [700, -700, -280], yaw: 60, pitch: 25 },
];
const save = (name, picture) => writeFileSync(join(PREV, name), png(picture.width, picture.height, picture.rgba));

// ---- the theme: the hive's cyber set ------------------------------------------------------------------------------
const wallFor = (name, height) => ({ name, scale: height / 256 });
const deck = (wall, height, ceiling = "ceiling_panel1") => ({ floor: "cyberfloor", wall: wallFor(wall, height), ceiling });
const FRAME = { name: "cyberwall6", scale: 0.25 };
const VAULT = { name: "ceiling_panel3", scale: 0.5 };
const SKIN = { name: "cyberwallpanel", scale: 0.5 };
const GRATE = { top: { name: "gratefloorcyber", scale: 0.5 }, bottom: "ceiling_panel2", sides: FRAME };

const HOLD = deck("cyberwall1", 208, "ceiling_panel3");
const SPINE = deck("cyberwallpanel", 104);
const CREW = deck("cyberwall5", 112, "ceiling_panel2");
const AIRLOCK = deck("cyberwall6", 160, "ceiling_panel2");
const ENGINE = deck("cyberwall3", 192);
const COCKPIT = deck("cyberwall2", 112);
const RAMPBAY = deck("cyberwall4", 112, "ceiling_panel2");

// ---- the rooms ----------------------------------------------------------------------------------------------------
const room = (min, max, texture, extra = {}) => ({ min, max, texture, ...extra });
const SPINE_Y = 72, SPINE_TOP = 304;
const rooms = [
  room([160, -112, 0], [460, 112, 112], RAMPBAY), // ramp bay, under the engine room
  room([44, -64, 0], [160, 64, 112], RAMPBAY), //   the way out through the stern, to its door
  room([460, -192, 0], [1220, 192, 400], HOLD, { bands: [{ z0: 0, z1: 128, wall: wallFor("cyberwall4", 128) }, { z0: 128, z1: 400, wall: wallFor("cyberwall1", 272) }] }),
  room([60, -160, 128], [380, 160, 320], ENGINE), // engine room (made round below)
  room([380, -SPINE_Y, 128], [460, SPINE_Y, SPINE_TOP], SPINE), // spine, aft
  room([1220, -SPINE_Y, 128], [1560, SPINE_Y, SPINE_TOP], SPINE), // spine, fore
  room([1240, 88, 128], [1400, 248, 288], CREW), // crew quarters (port)
  room([1284, 72, 128], [1356, 88, 224], CREW), //   its door
  room([1416, 88, 128], [1556, 248, 288], CREW), // galley (port)
  room([1450, 72, 128], [1522, 88, 224], CREW), //   its door
  room([1240, -248, 128], [1400, -88, 288], CREW), // captain's cabin (starboard)
  room([1284, -88, 128], [1356, -72, 224], CREW), //   its door
  room([1416, -248, 128], [1556, -88, 288], AIRLOCK), // airlock (starboard)
  room([1450, -88, 128], [1522, -72, 224], AIRLOCK), //   its inner door
  room([1450, -264, 128], [1522, -248, 224], AIRLOCK), //   its outer door's frame
  room([1560, -152, 128], [1892, 152, 304], COCKPIT), // cockpit (its nose made round below)
];
// the rock the carve wraps round everything, less the slab in front of the cockpit's nose: the nose's curved window
// (below) is the hull there, so what is behind it is outside the ship (the space or the hangar it is placed in)
const NOSE_X = 1892;
// a carved box's ends along x: where its two faces across x lie (a face's three points only span its plane, they run past the box)
const endsX = (brush) => brush.faces.filter((f) => f.points.every((pt) => pt[0] === f.points[0][0])).map((f) => f.points[0][0]);
const minX = (brush) => Math.min(...endsX(brush));
const maxX = (brush) => Math.max(...endsX(brush));
// the hull by sections: each block wraps only its own rooms (plus a stub of each neighbour's room at the joint, so the
// opening stays open), and the slab its block would leave inside a neighbour is dropped
const stub = (min, max, texture) => ({ min, max, texture });
const SECTIONS = [
  { rooms: [0, 1, 3, 4], stubs: [stub([460, -192, 0], [476, 192, 400], HOLD)], keep: (b) => maxX(b) > 44 + 0.5 && minX(b) < 476 - 0.5 }, // stern, open at x 44: the ramp door
  { rooms: [2], stubs: [stub([444, -112, 0], [460, 112, 112], RAMPBAY), stub([444, -SPINE_Y, 128], [460, SPINE_Y, SPINE_TOP], SPINE), stub([1220, -SPINE_Y, 128], [1236, SPINE_Y, SPINE_TOP], SPINE)],
    keep: (b) => maxX(b) > 444 + 0.5 && minX(b) < 1236 - 0.5 }, // the hold
  { rooms: [5, 6, 7, 8, 9, 10, 11, 12, 13, 14], stubs: [stub([1204, -192, 0], [1220, 192, 400], HOLD), stub([1560, -152, 128], [1576, 152, 304], COCKPIT)],
    keep: (b) => maxX(b) > 1204 + 0.5 && minX(b) < 1576 - 0.5 }, // the crew section
  { rooms: [15], stubs: [stub([1544, -SPINE_Y, 128], [1560, SPINE_Y, SPINE_TOP], SPINE)], keep: (b) => maxX(b) > 1544 + 0.5 && minX(b) < NOSE_X - 0.5 }, // cockpit
];
const brushes = SECTIONS.flatMap((sec) => carve([...sec.rooms.map((i) => rooms[i]), ...sec.stubs], 16, HOLD).filter(sec.keep));
const add = (list) => brushes.push(...(Array.isArray(list) ? list : [list]));

// curved shapes: what lies outside a circle, inside a box's cross-section, filled (a vault, a cove, a round wall)
const vaultX = (x0, x1, halfWidth, springZ, topZ, texture, pieces = 10) =>
  add(arch("x", { centre: [0, springZ], radius: halfWidth, outer: { min: [-halfWidth, springZ], max: [halfWidth, topZ] }, angles: [0, 180], pieces, snap: 1 }, x0, x1, texture));
const covesX = (x0, x1, y0, y1, springZ, topZ, r, texture) => {
  add(arch("x", { centre: [y1 - r, springZ], radius: r, outer: { min: [y1 - r, springZ], max: [y1, topZ] }, angles: [0, 90], pieces: 4, snap: 1 }, x0, x1, texture));
  add(arch("x", { centre: [y0 + r, springZ], radius: r, outer: { min: [y0, springZ], max: [y0 + r, topZ] }, angles: [90, 180], pieces: 4, snap: 1 }, x0, x1, texture));
};
const cutCorners = (x0, y0, x1, y1, z0, z1, c, texture) => {
  add(prism("z", [[x0, y0], [x0 + c, y0], [x0, y0 + c]], z0, z1, texture));
  add(prism("z", [[x1, y0], [x1, y0 + c], [x1 - c, y0]], z0, z1, texture));
  add(prism("z", [[x1, y1], [x1 - c, y1], [x1, y1 - c]], z0, z1, texture));
  add(prism("z", [[x0, y1], [x0, y1 - c], [x0 + c, y1]], z0, z1, texture));
};

// the hold: a vault over the whole of it, curved ribs, side pillars
vaultX(460, 1220, 192, 208, 400, VAULT, 14);
for (const x of [536, 688, 840, 992, 1144]) {
  add(arch("x", { centre: [0, 208], radius: 176, outer: 192, angles: [38, 142], pieces: 10, snap: 1 }, x, x + 16, FRAME)); // from over a walker's head on the catwalks
  add(box([x, -192, 0], [x + 16, -176, 232], FRAME));
  add(box([x, 176, 0], [x + 16, 192, 232], FRAME));
}
// the spine: a rounded tunnel ceiling, both halves
vaultX(380, 460, SPINE_Y, 232, SPINE_TOP, SKIN, 8);
vaultX(1220, 1560, SPINE_Y, 232, SPINE_TOP, SKIN, 8);
// the engine room: round, open to the spine forward
add(arch("z", { centre: [220, 0], radius: 160, outer: { min: [60, -160], max: [380, 160] }, angles: [28, 332], pieces: 16, snap: 1 }, 128, 320, wallFor("cyberwall3", 192)));
// the crew rooms: cut corners, curved coves along the ceiling
for (const [x0, y0, x1, y1] of [[1240, 88, 1400, 248], [1416, 88, 1556, 248], [1240, -248, 1400, -88], [1416, -248, 1556, -88]]) {
  cutCorners(x0, y0, x1, y1, 128, 288, 32, wallFor("cyberwall5", 112));
  covesX(x0 + 32, x1 - 32, y0, y1, 240, 288, 48, VAULT);
}
// the cockpit: a curved glass nose, coves along its ceiling
// the nose: a curved window of see-through frames ({h9_window: the ship is drawn with rendermode 4, so its holes are holes)
add(arch("z", { centre: [1740, 0], radius: 152, outer: { min: [1740, -152], max: [NOSE_X, 152] }, angles: [-90, 90], pieces: 12, snap: 1 }, 128, 304, { name: "{h9_window", scale: 176 / 128 }));
// the window's floor and roof, past the cockpit's own (the rock that held them is gone)
add(box([NOSE_X, -168, 112], [NOSE_X + 16, 168, 128], FRAME));
add(box([NOSE_X, -168, 304], [NOSE_X + 16, 168, 320], FRAME));
covesX(1560, 1740, -152, 152, 240, 304, 64, VAULT);

// ---- the hold: bridge, catwalks, stairs, crates -------------------------------------------------------------------
add(box([460, -56, 112], [1220, 56, 128], GRATE)); // spine bridge at deck height
add(box([460, -160, 232], [1220, -112, 240], GRATE)); // catwalk, starboard
add(box([460, 112, 232], [1220, 160, 240], GRATE)); // catwalk, port
add(box([816, -112, 232], [864, 112, 240], GRATE)); // cross catwalk
add(box([460, -160, 112], [552, -56, 128], GRATE)); // landing at the cargo stair's top
add(stairs([552, -160, 0], [808, -96, 128], "-x", GRATE, { rise: 16, ramp: "CLIP" })); // cargo stair from the hold floor
for (const s of [1, -1]) add(box([972, s > 0 ? 56 : -112, 112], [1020, s > 0 ? 112 : -56, 128], GRATE)); // landings at the foot of the catwalk stairs
add(stairs([1020, 56, 128], [1212, 112, 240], "+x", GRATE, { rise: 12, ramp: "CLIP" })); // bridge to the port catwalk
add(stairs([1020, -112, 128], [1212, -56, 240], "+x", GRATE, { rise: 12, ramp: "CLIP" })); // bridge to the starboard catwalk
const crates = [[900, 112], [980, 112], [1060, 112], [960, -150]];
const crate = (min, max) => box(min, max, fitted("xcrate10a", [48, 48], min, max, { whole: true }));
for (const [x, y] of crates) add(crate([x - 32, y - 32, 0], [x + 32, y + 32, 64]));
add(crate([908, 80, 64], [972, 144, 128]));
add(box([452, -112, 0], [460, 112, 4], { name: "stripes2", scale: 1 })); // hazard stripes at the ramp bay's mouth

// ---- the transporter pad: in the middle of the ramp bay, where people come in by the stern, an emitter over it in the ceiling ----
// Whoever comes aboard (boards, beams up) stands on it (ship_boarding); E at its console beams down to what the ship is in orbit of
// (ARP_H9Ships). Violet, as the adventure gate and ARP_H9Beam's light: textures of the ship's own (padtex.mjs, in h9ship.wad). No sprite: a
// ship that lands in a running game may not find one loaded. The round textures have their middle on multiples of 96 at scale 0.75.
const PAD = [288, 0], PAD_R = 48, PADTEX = (name) => ({ name, scale: 0.75 });
add(cylinder("z", PAD, PAD_R + 10, 0, 4, { top: FRAME, sides: FRAME, bottom: FRAME }, { sides: 24, snap: 1 })); // its base
add(cylinder("z", PAD, PAD_R, 4, 10, { top: PADTEX("h9_padtop"), sides: { name: "h9_padrim", scale: 0.375 }, bottom: FRAME }, { sides: 24, snap: 1 })); // the pad, its edge glowing
add(cylinder("z", PAD, PAD_R + 4, 100, 112, { top: FRAME, sides: { name: "h9_padrim", scale: 0.75 }, bottom: PADTEX("h9_padhalo") }, { sides: 24, snap: 1 })); // the emitter over it
// the console: on the port wall, square to the pad's middle, its screen toward it
{ const min = [264, 100, 0], max = [312, 112, 36]; add(box(min, max, { sides: FRAME, top: FRAME, bottom: FRAME })); } // its stand
{ const min = [260, 96, 36], max = [316, 112, 78]; add(box(min, max, fitted("h9_padscreen", [128, 96], min, max, { whole: true, faces: ["south"], rest: FRAME }))); } // its screen

// ---- the engine room: core, platform ring, the fuel intake --------------------------------------------------------
add(cylinder("z", [220, 0], 48, 128, 320, "cyberpc", { sides: 16, snap: 1 }));
add(arch("z", { centre: [220, 0], radius: 64, outer: 80, angles: [0, 360], pieces: 16, snap: 1 }, 128, 144, FRAME)); // the ring round the core's foot
{ const min = [64, -40, 152], max = [76, 40, 232]; add(box(min, max, fitted("core01", [128, 128], min, max, { whole: true, faces: ["east"], rest: FRAME }))); }

// ---- the cockpit: wrap-around console, the pilot's terminal and seat ----------------------------------------------
add(arch("z", { centre: [1740, 0], radius: 104, outer: 128, angles: [-75, 75], pieces: 8, snap: 1 }, 128, 168, { top: { name: "cybermon", scale: 0.25 }, sides: FRAME, bottom: FRAME }));
{ const min = [1820, -40, 168], max = [1828, 40, 224]; add(box(min, max, fitted("cypermonitorblu", [128, 96], min, max, { whole: true, faces: ["west"], rest: FRAME }))); }
add(box([1700, -20, 128], [1724, 20, 156], { sides: FRAME, top: "cyberfloor" }, { bevel: 4 }));
const screen = (min, max, name, size, faces) => box(min, max, fitted(name, size, min, max, { whole: true, faces, rest: FRAME }));
add(screen([1580, -152, 160], [1660, -144, 216], "cybermon", [256, 128], ["north"])); // side screens on the cockpit walls
add(screen([1580, 144, 160], [1660, 152, 216], "cybermon", [256, 128], ["south"]));

// ---- the crew rooms -----------------------------------------------------------------------------------------------
add(box([1280, 196, 128], [1384, 244, 152], { top: "cyberfloor", sides: FRAME }, { bevel: 4 })); // bunk, low
add(box([1280, 196, 200], [1384, 244, 208], { top: "cyberfloor", sides: FRAME }, { bevel: 2 })); // bunk, high
add(box([1440, 196, 128], [1540, 244, 168], { top: "ceiling_panel2", sides: FRAME }, { bevel: 4 })); // galley counter
add(cylinder("z", [1454, 164], 24, 128, 160, { top: "ceiling_panel2", sides: FRAME }, { sides: 12, snap: 1 })); // galley table
add(screen([1280, -244, 128], [1360, -196, 168], "cypermonitorblu", [128, 96], ["north"])); // captain's desk
{ const min = [1540, -232, 128], max = [1556, -104, 256]; add(box(min, max, fitted("cyberwall6", [256, 256], min, max, { whole: true }))); } // airlock lockers

// ---- lights: glowing strips under the vaults and ceilings ---------------------------------------------------------
const SIZES = { cyber_white: [64, 32], cyber_blue: [64, 32], lights01: [128, 128], cyberlight3: [128, 32] };
const strip = (x0, x1, y0, y1, z, tex) => { const min = [x0, y0, z - 4], max = [x1, y1, z]; add(box(min, max, fitted(tex, SIZES[tex], min, max, { whole: true, faces: ["bottom"], rest: FRAME }))); };
for (let x = 396; x < 1560; x += 112) if (x < 452 || x >= 1228) strip(x, x + 64, -8, 8, 296, "cyber_white");
for (let x = 500; x < 1200; x += 152) strip(x, x + 64, -8, 8, 392, "cyber_white");
for (let x = 480; x < 1200; x += 120) { strip(x, x + 48, 152, 158, 232, "cyber_blue"); strip(x, x + 48, -158, -152, 232, "cyber_blue"); } // under the catwalks' edges
for (const [x0, x1, cy] of [[1272, 1368, 168], [1436, 1536, 168], [1272, 1368, -168]]) strip(x0, x1, cy - 12, cy + 12, 288, "lights01");
strip(1450, 1522, -180, -156, 288, "cyberlight3"); // the airlock's red
strip(140, 300, -8, 8, 320, "cyber_blue");
strip(1600, 1720, -8, 8, 304, "cyber_blue");

// ---- the outside -----------------------------------------------------------------------------------------------------
// A sub-BSP is compiled unsealed (hlbsp -nofill, no hlvis): nothing round it is filled as the void, so its outside faces
// are kept, and nothing invisible is solid round it (a sealing bubble would be a wall players walk into). The four blocks give
// the silhouette (stern 44..476 wide 176; hold 444..1236, 208, the tallest; crew section 1204..1576, 264 low; cockpit
// 1544..1908, 168); onto them: sloped armour, the hold's spine ridge, keels, cowls round the window, two nacelles on pylons
// off the stern with glowing exhausts, a dorsal fin, stabilisers, running lights, the cargo ramp door.
const HULL = { name: "cyberwall2", scale: 0.5 };
const PLATE = { name: "cyberwall1", scale: 0.5 };
const RIDGE = { name: "cyberwallpanel", scale: 0.5 };
const NAC = { name: "cyberwall6", scale: 0.5 };
for (const s of [1, -1]) {
  // sloped armour along each section's flanks
  add(prism("x", [[176 * s, 112], [208 * s, 150], [208 * s, 300], [176 * s, 336]], 60, 444, PLATE)); // stern
  add(prism("x", [[208 * s, -16], [248 * s, 40], [248 * s, 360], [208 * s, 416]], 470, 1210, PLATE)); // hold
  add(prism("x", [[264 * s, 112], [288 * s, 140], [288 * s, 290], [264 * s, 304]], 1214, 1570, PLATE)); // crew modules
  add(prism("x", [[168 * s, 112], [188 * s, 140], [188 * s, 300], [168 * s, 320]], 1556, 1760, HULL)); // cockpit
  // the cockpit's cheeks, raking in to the window
  add(prism("z", s > 0 ? [[1760, 188], [1906, 156], [1760, 156]] : [[1760, -188], [1760, -156], [1906, -156]], 112, 320, HULL));
}
add(prism("x", [[-120, 416], [120, 416], [60, 470], [-60, 470]], 500, 1180, RIDGE)); // the hold's spine ridge
add(prism("x", [[-150, -16], [150, -16], [80, -60], [-80, -60]], 500, 1180, RIDGE)); // the hold's keel
add(prism("x", [[-140, 112], [140, 112], [70, 80], [-70, 80]], 1240, 1880, RIDGE)); // the forward keel under crew and cockpit
// cowls over and under the window
add(S.solid([[1760, -168, 320], [1760, 168, 320], [1760, -168, 304], [1760, 168, 304], [1906, -156, 314], [1906, 156, 314], [1906, -156, 304], [1906, 156, 304]], HULL));
add(S.solid([[1760, -168, 112], [1760, 168, 112], [1760, -168, 128], [1760, 168, 128], [1906, -156, 118], [1906, 156, 118], [1906, -156, 128], [1906, 156, 128]], HULL));
// engine nacelles on pylons off the stern, and their exhausts
for (const s of [1, -1]) {
  const y = 330 * s;
  add(cylinder("x", [y, 220], 70, -40, 560, NAC, { sides: 16, snap: 1 }));
  add(cylinder("x", [y, 220], 44, 560, 640, HULL, { sides: 16, snap: 1 }));
  add(cylinder("x", [y, 220], 58, -60, -40, { name: "cyber_blue", scale: 0.5 }, { sides: 16, snap: 1 }));
  add(box([120, s > 0 ? 176 : -262, 200], [420, s > 0 ? 262 : -176, 236], HULL)); // pylon
  add(prism("z", s > 0 ? [[20, 396], [280, 396], [160, 520], [50, 520]] : [[20, -396], [50, -520], [160, -520], [280, -396]], 214, 226, HULL)); // stabiliser
  { const min = [60, s > 0 ? 516 : -528, 212], max = [100, s > 0 ? 528 : -516, 228]; add(box(min, max, fitted(s > 0 ? "cyberlight3" : "cyber_blue", [128, 32], min, max, { whole: true }))); } // running light
}
add(prism("y", [[560, 470], [880, 470], [700, 640], [630, 640]], -8, 8, HULL)); // the dorsal fin, on the hold
{ const min = [628, -10, 630], max = [652, 10, 646]; add(box(min, max, fitted("cyber_white", [64, 32], min, max, { whole: true }))); } // its beacon

const entities = [
  textureLights([1600, 0, 200], { cyber_white: [235, 240, 255, 3600], cyber_blue: [120, 170, 255, 2400], lights01: [255, 235, 210, 2400], cyberlight3: [255, 60, 40, 1400], cybermon: [90, 160, 255, 140], cypermonitorblu: [90, 150, 255, 180], cyberpc: [60, 220, 200, 160], core01: [255, 200, 120, 90], h9_padrim: [180, 90, 255, 260], h9_padhalo: [170, 100, 255, 320], h9_padscreen: [150, 90, 255, 60] }),
  ...[560, 700, 980, 1140].map((x) => light([x, 0, 330], { color: [200, 215, 255], brightness: 190 })),
  ...hullLightPlaces([-60, -528, -60], [1908, 528, 646]).map((o) => light(o, { color: [205, 215, 245], brightness: Number(process.env.H9_HULL ?? 250) })), // the outside, from every side
  ...[560, 840, 1120].map((x) => light([x, 0, 70], { color: [255, 210, 150], brightness: 150 })),
  light([400, 0, 60], { color: [255, 200, 120], brightness: 120 }), // the ramp bay, toward the hold (the pad has its own)
  ...[1290, 1400, 1510, 420].map((x) => light([x, 0, 250], { color: [235, 240, 255], brightness: 130 })),
  light([104, 0, 90], { color: [255, 200, 120], brightness: 110 }),
  light([140, 100, 260], { color: [120, 200, 255], brightness: 190 }),
  light([140, -100, 260], { color: [120, 200, 255], brightness: 190 }),
  light([1650, 0, 260], { color: [150, 190, 255], brightness: 210 }),
  light([1486, -168, 240], { color: [255, 150, 110], brightness: 140 }),
  ...[[1320, 168], [1486, 168], [1320, -168]].map(([x, y]) => light([x, y, 240], { color: [255, 225, 190], brightness: 140 })),
  playerStart([176, -96, 0], 0), // the compile wants one; a sub-BSP leaves it out, and no preview looks at it
  pointEntity("info_target", [1790, 0, 180], { targetname: "ship_terminal" }),
  pointEntity("info_target", [1620, -140, 180], { targetname: "ship_cargo" }), // the side screen: it opens the hold
  pointEntity("info_target", [92, 0, 176], { targetname: "ship_fuel" }),
  pointEntity("info_target", [PAD[0], PAD[1], 47], { targetname: "ship_boarding" }), // on the transporter pad: whoever comes aboard
  pointEntity("info_target", [PAD[0], 90, 40], { targetname: "ship_transporter" }), //  at the pad's console: E there
  light([PAD[0], PAD[1], 60], { color: [170, 100, 255], brightness: 200 }), //          the pad's own light
  light([PAD[0], 84, 56], { color: [170, 110, 255], brightness: 60 }), //               the console's screen
  // the pad's light in the air, over the pad and under the emitter, which bodies pass through (drawn additive: its dark is nothing)
  brushEntity("func_illusionary", [cylinder("z", PAD, PAD_R - 4, 10, 11, PADTEX("h9_padglow"), { sides: 24, snap: 1 })], { rendermode: 5, renderamt: 150 }),
  brushEntity("func_illusionary", [cylinder("z", PAD, PAD_R, 99, 100, PADTEX("h9_padglow"), { sides: 24, snap: 1 })], { rendermode: 5, renderamt: 150 }),
  ...[1, -1].map((side, i) => pointEntity("info_target", [-72, 330 * side, 220], { targetname: "ship_exhaust_" + (i + 1) })), // where the engines glow in flight
  ...crates.map(([x, y], i) => pointEntity("info_target", [x, y, 72], { targetname: "ship_crate_" + (i + 1) })),
  // the doors: one whole door picture on each face of the leaf, centred; they slide up when walked to. The airlock's inner one is named
  // for ARP_H9Air (a netname: the ship plugin leaves it alone), which works it with the outer one on a vacuum map
  ...[[1284, 72, 1356, 88, "cyberdoor4", [192, 176]], [1450, 72, 1522, 88, "cyberdoor4", [192, 176]], [1284, -88, 1356, -72, "cyberdoor4", [192, 176]], [1450, -88, 1522, -72, "cyberdoor", [128, 128], { netname: "ship_lock_inner" }]].map(
    ([x0, y0, x1, y1, tex, size, keys = {}]) => { const min = [x0, y0, 128], max = [x1, y1, 224]; return brushEntity("func_door", [box(min, max, fitted(tex, size, min, max, { whole: true, faces: ["north", "south"], rest: FRAME }))], { angles: [-90, 0, 0], speed: 140, wait: 3, lip: 4, ...keys }); },
  ),
  (() => { const min = [1450, -264, 128], max = [1522, -248, 224]; return brushEntity("func_door", [box(min, max, fitted("bigcyberdoor", [128, 128], min, max, { whole: true, faces: ["north", "south"], rest: FRAME }))], { targetname: "airlock_outer", netname: "ship_lock_outer", angles: [-90, 0, 0], speed: 80, wait: -1, lip: 4 }); })(),
  // the stern's inner door, at the end of the way out: with the stern door it makes the stern an airlock
  (() => { const min = [144, -64, 0], max = [160, 64, 112]; return brushEntity("func_door", [box(min, max, fitted("mtl8_cargo_door", [256, 128], min, max, { whole: true, faces: ["east", "west"], rest: FRAME }))], { netname: "ship_stern_inner", angles: [-90, 0, 0], speed: 90, wait: 4, lip: 4 }); })(),
  // air (ARP_H9Air): marks, a cube in each corner of the room they stand for (the entity's bounds are the room, less a unit), never drawn. The rooms
  // with air leave out the two airlocks, whose air the plugin keeps. Both locks cycle only in a bay (h9_when docked): in open space or in flight
  // there is nowhere to go, the starboard lock is a room with air like the rest, and its outer door stays shut (named, it opens to no touch).
  ...(() => {
    const mark = (min, max, keys) => brushEntity("func_illusionary", [box(min.map((v) => v + 1), min.map((v) => v + 3), "black"), box(max.map((v) => v - 3), max.map((v) => v - 1), "black")], { rendermode: 2, renderamt: 0, ...keys }); // 1 unit off the walls
    // a room with air is there parked (no h9_when) and, a copy, in flight (h9_when flight): reTS places nothing else while a ship flies
    const air = (min, max) => [mark(min, max, { netname: "ship_h9_air" }), mark(min, max, { netname: "ship_h9_air", h9_when: "flight" })];
    return [
      ...air([160, -192, 0], [1220, 192, 400]), //    the ramp bay, the hold, the spine aft
      ...air([60, -160, 120], [380, 160, 320]), //    the engine room
      ...air([1220, -88, 128], [1560, 88, 304]), //   the spine fore, to the crew rooms' doors
      ...air([1240, 88, 128], [1400, 248, 288]), //   crew quarters
      ...air([1416, 88, 128], [1556, 248, 288]), //   galley
      ...air([1240, -248, 128], [1400, -88, 288]), // captain's cabin
      ...air([1560, -152, 128], [1892, 152, 304]), // cockpit
      mark([1416, -264, 128], [1556, -72, 288], { netname: "ship_lock_h9_airlock", message: "ship_lock_outer ship_lock_inner", h9_when: "docked" }),
      mark([1416, -264, 128], [1556, -72, 288], { netname: "ship_lock_h9_air", h9_when: "sealed" }), // the same room away from a bay (sealed: in flight too)
      mark([44, -64, 0], [160, 64, 112], { netname: "ship_stern_h9_airlock", message: "ship_stern_outer ship_stern_inner", h9_when: "docked" }),
    ];
  })(),
  // the stern: h9_when (h9_subbsp.cpp) places the door that opens and the ramp to the pad only in a bay, and a wall that looks
  // like the shut door in space and in flight; the airlock's hole is shut in flight, when its door is not there
  ...(() => {
    const min = [44, -64, 0], max = [60, 64, 112], leaf = () => box(min, max, fitted("mtl8_cargo_door", [256, 128], min, max, { whole: true, faces: ["east", "west"], rest: FRAME }));
    const lock = [[1450, -264, 128], [1522, -248, 224]];
    return [
      brushEntity("func_door", [leaf()], { h9_when: "docked", netname: "ship_stern_outer", angles: [-90, 0, 0], speed: 90, wait: 4, lip: 4 }),
      brushEntity("func_wall", [leaf()], { h9_when: "sealed" }),
      brushEntity("func_wall", [prism("y", [[44, 0], [44, -60], [-150, -60]], -60, 60, { name: "gratefloorcyber", scale: 0.5 })], { h9_when: "docked" }),
      brushEntity("func_wall", [box(...lock, fitted("bigcyberdoor", [128, 128], ...lock, { whole: true, faces: ["north", "south"], rest: FRAME }))], { h9_when: "flight" }),
    ];
  })(),
  // see-through railings, open wherever a stair, a landing or the cross catwalk joins
  ...[
    [[552, -58, 128], [972, -56, 168]], [[460, 56, 128], [972, 58, 168]], // the bridge
    [[460, -160, 128], [552, -158, 168]], [[550, -96, 128], [552, -58, 168]], // the cargo stair's landing
    ...[1, -1].flatMap((s) => [
      [[972, s > 0 ? 58 : -112, 128], [974, s > 0 ? 112 : -58, 168]], // the catwalk stairs' landings
      [[974, s > 0 ? 110 : -112, 128], [1020, s > 0 ? 112 : -110, 168]],
      [[460, s > 0 ? 110 : -112, 240], [814, s > 0 ? 112 : -110, 280]], // the catwalks' inner edges
      [[866, s > 0 ? 110 : -112, 240], [1164, s > 0 ? 112 : -110, 280]],
    ]),
    [[814, -112, 240], [816, 112, 280]], [[864, -112, 240], [866, 112, 280]], // the cross catwalk
  ].map(([min, max]) => brushEntity("func_wall", [box(min, max, "{rail1b")], { rendermode: 4, renderamt: 255 })),
];

const map = { worldspawn: { message: "HAVOC 9 cargo hauler", wad: [WAD, SHIPWAD] }, brushes, entities };
const file = join(OUT, "cargoship.map");
writeFileSync(file, writeMap(map));
// checked as it stands in a bay: the stand-ins for the doors ("sealed", "flight") are never there together with them
const whenOf = (e) => e.h9_when ?? e.keys?.h9_when ?? e.properties?.h9_when;
const docked = { ...map, entities: entities.filter((e) => !["sealed", "flight"].includes(whenOf(e))) };
if (docked.entities.length !== entities.length - 10) throw new Error("the stand-ins were not found"); // 2 walls, the lock's room away from a bay, 7 rooms in flight
const plan = checkPlan(docked, { textures });
for (const e of plan.errors) console.log("ERROR: " + e);
for (const w of plan.warnings) console.log("warning: " + w);
if (plan.errors.length) process.exit(1);
// every part of the ship is walked to from the airlock, doors open (the outer doors and the stern's stand-ins left out)
const SPOTS = { "transporter pad": [PAD[0], PAD[1], 18], "ramp bay": [300, 0, 10], "stern door": [84, 0, 10], "hold floor": [840, 0, 10], bridge: [700, 0, 138], "engine room": [330, 60, 138], "spine, aft": [420, 0, 138], "spine, fore": [1400, 0, 138],
  "starboard catwalk": [1000, -136, 250], "port catwalk": [1000, 136, 250], "cross catwalk": [840, 0, 250], "crew quarters": [1320, 150, 138], galley: [1512, 160, 138], cabin: [1320, -150, 138], cockpit: [1640, 60, 138] };
const walk = reachOf(docked, { from: [[1486, -168, 165]], to: Object.values(SPOTS), open: ["airlock_outer"], parts: false, touch: 24 });
const cut = Object.entries(SPOTS).filter(([, at]) => !((walk.walked(at[0], at[1], at[2] + 8) ?? -Infinity) >= at[2] - 18)).map(([name]) => name);
console.log(cut.length ? "ERROR: cannot be walked to: " + cut.join(", ") : "walked to every part: " + Object.keys(SPOTS).join(", "));
if (cut.length) process.exit(1);
if (process.argv[2] === "check") process.exit(0);
save("source-plan.png", planOfSource(map));
const compilers = findCompilers({ folder: HERE + "../sdhlt-goldsrc-net/tools" });
heavyLock("cargo ship compile");                  // one heavy job at a time (../heavy.mjs)
const result = compileMap(file, { wads: [WAD, SHIPWAD], wadinclude: true, compilers, engine: "xash", format: "bsp2", threads: 4, vis: false, args: { hlbsp: ["-nofill"] } });
console.log(compileSummary(result));
if (!result.bsp) process.exit(1);
const { bytes } = renumberStyles(readFileSync(result.bsp), 100);
writeFileSync(result.bsp, bytes);
console.log("bsp " + bytes.length + " bytes");
{ const { checkShip, shipLine } = await import("../shipsize.mjs"); const r = checkShip(readBsp(bytes)); console.log(shipLine("cargoship.bsp", r)); if (!r.fits) process.exit(1); }
{ const h = hullLightReport(readBsp(bytes)); console.log("hull light: mean " + h.mean.toFixed(1) + ", black " + (h.darkShare * 100).toFixed(1) + "%"); if (h.darkShare > 0.02) console.log("ERROR: parts of the hull are black, the largest at " + h.low[0].at.join(" ")); }

const bsp = readBsp(readFileSync(result.bsp));
const drawn = { textures: readWad(readFileSync(WAD)).textures };
save("plan.png", planOf(bsp, drawn));
const eye = 64;
const at = [
  { name: "hold, from the ramp bay", from: [220, 0, 64], yaw: 0, pitch: 8 },
  { name: "spine bridge, forward", from: [470, 0, 128 + eye], yaw: 0, pitch: 4 },
  { name: "upper catwalk", from: [480, -136, 240 + eye], yaw: 12, pitch: -10 },
  { name: "hold vault, from the cross catwalk", from: [840, 90, 240 + eye], yaw: -90, pitch: -25 },
  { name: "spine, forward", from: [1230, 0, 128 + eye], yaw: 0, pitch: 0 },
  { name: "cockpit", from: [1580, 0, 128 + eye], yaw: 0, pitch: -4 },
  { name: "engine room", from: [340, 70, 128 + eye], yaw: 200, pitch: -4 },
  { name: "crew quarters", from: [1300, 100, 128 + eye], yaw: 60, pitch: -6 },
  { name: "galley", from: [1440, 100, 128 + eye], yaw: 60, pitch: -6 },
  { name: "captain's cabin", from: [1390, -100, 128 + eye], yaw: 225, pitch: -6 },
  { name: "airlock", from: [1486, -100, 128 + eye], yaw: -90, pitch: -2 },
  { name: "hold floor", from: [640, 60, eye], yaw: 0, pitch: 18 },
];
for (const [i, v] of at.entries()) save("view_" + String(i + 1).padStart(2, "0") + ".png", viewsOf(bsp, { ...drawn, at: [v], width: 960, height: 540, cols: 1 }));
save("overview.png", viewsOf(bsp, { ...drawn, at, width: 480, height: 270, cols: 3 }));
save("outside.png", viewsOf(bsp, { ...drawn, at: outside, width: 640, height: 360, cols: 2 }));
for (const [i, v] of outside.entries()) save("outside_" + (i + 1) + ".png", viewsOf(bsp, { ...drawn, at: [v], width: 960, height: 540, cols: 1 }));
console.log("previews in " + PREV);
