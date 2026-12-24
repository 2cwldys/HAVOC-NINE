// ts_duel_katanadojo: a small katana dojo for two: a hall of tatami with paper screens, open on one side to a veranda and a garden of raked
// gravel. src/ts_duel.sma runs the duels on it (mapconfigs/ts_duel_katanadojo.cfg switches that on).
//
//     node build.mjs            files/maps/ts_duel_katanadojo.bsp and .txt, files/rcbot/waypoints/ts/ts_duel_katanadojo.rcw, out/ (pictures)
//     node build.mjs --plan     checks and draws the source only, no compile
//
// Compiled with our own sdhlt (../sdhlt-goldsrc-net/tools, BSP30), hidden, under ../heavy.mjs's lock. H9_SMAK and H9_VHLT: where the kit
// and the compilers are, when not in this checkout. Every texture is drawn here, so there is nothing to license.
import { heavyLock } from "../heavy.mjs";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { constants, setPriority } from "node:os";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url)), REPO = resolve(HERE, "../..");
const SMAK = resolve(process.env.H9_SMAK ?? join(REPO, "SMAK"));
const K = await import(pathToFileURL(join(SMAK, "src/index.mjs")).href);
const S = await import(pathToFileURL(join(SMAK, "make/maps/source.mjs")).href);
const M = K.maps;
const { box, pointEntity, brushEntity, sunLight, light, playerStart, wedge, cylinder, textureLights } = S;
const NAME = "ts_duel_katanadojo";
const VHLT = resolve(process.env.H9_VHLT ?? join(REPO, "export-map/sdhlt-goldsrc-net/tools"));
const OUT = join(HERE, "out"), FILES = join(HERE, "files");
const MAPS = join(FILES, "maps"), WAYPOINTS = join(FILES, "rcbot/waypoints/ts");
for (const d of [OUT, MAPS, WAYPOINTS]) mkdirSync(d, { recursive: true });

// ---- the textures --------------------------------------------------------------------------------------------------------------------
const hash = (x, y, s = 0) => { let h = Math.imul(x, 374761393) ^ Math.imul(y, 668265263) ^ Math.imul(s + 1, 1274126177); h = Math.imul(h ^ (h >>> 13), 1103515245); return ((h ^ (h >>> 16)) >>> 0) / 4294967296; };
const draw = (name, w, h, at) => {
  const rgb = new Uint8Array(w * h * 3);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const c = at(x, y); for (let k = 0; k < 3; k++) rgb[(y * w + x) * 3 + k] = Math.max(0, Math.min(255, Math.round(c[k]))); }
  return { name, image: { width: w, height: h, rgb } };
};
const tint = (c, k) => c.map((v) => v * k);
// boards of "wide" pixels along y, each its own shade, the grain long streaks
const boards = (name, base, wide, len = 128) => draw(name, 128, 128, (x, y) => {
  const b = Math.floor(x / wide), end = (y + Math.floor(hash(b, 0, 3) * len)) % len, k = .86 + .22 * hash(b, Math.floor((y + hash(b, 0, 3) * len) / len), 5);
  const grain = .94 + .1 * hash(x, Math.floor((y + b * 37) / 22), 7) + .04 * Math.sin((x * .9 + Math.sin(y * .05 + b) * 2));
  return tint(base, x % wide === 0 || end === 0 ? k * .55 : k * grain);
});
const PICS = [
  boards("dojo_floor", [142, 92, 52], 16),
  boards("dojo_beam", [74, 46, 30], 64, 512),
  boards("dojo_ceil", [96, 64, 40], 32),
  // a tatami: straw across its length, a dark cloth edge with a pale thread along both sides
  draw("dojo_tatami", 128, 256, (x, y) => {
    if (x < 7 || x > 120) return (x + y) % 8 < 1 && (x === 3 || x === 124) ? [120, 104, 60] : tint([44, 52, 40], .9 + .15 * hash(x, y));
    const row = y % 4, k = (row === 0 ? .82 : 1) * (.93 + .1 * hash(Math.floor(x / 5), y, 2)) * (y < 2 || y > 253 ? .6 : 1);
    return tint([178, 172, 112], k);
  }),
  // a paper screen: paper in a lattice, a frame round it
  draw("~dojo_shoji", 128, 256, (x, y) => {
    const frame = x < 7 || x > 120 || y < 8 || y > 247, bar = (x - 7) % 38 < 3 || (y - 8) % 48 < 3;
    if (frame) return tint([82, 52, 34], .9 + .15 * hash(x, Math.floor(y / 9)));
    if (bar) return tint([104, 70, 46], .92 + .12 * hash(x, y));
    return tint([244, 230, 196], .955 + .05 * hash(Math.floor(x / 2), Math.floor(y / 2), 4));
  }),
  draw("dojo_plaster", 128, 128, (x, y) => tint([206, 192, 162], .94 + .05 * hash(x, y) + .04 * hash(Math.floor(x / 9), Math.floor(y / 9), 6))),
  // gravel raked in long waves
  draw("dojo_gravel", 128, 128, (x, y) => tint([188, 184, 174], (.8 + .16 * Math.sin((y + 5 * Math.sin(x * Math.PI / 32)) * Math.PI / 8)) * (.88 + .22 * hash(x, y)))),
  draw("dojo_stone", 128, 128, (x, y) => tint([118, 120, 116], .78 + .2 * hash(x, y) + .2 * hash(Math.floor(x / 7), Math.floor(y / 6), 9))),
  draw("dojo_moss", 64, 64, (x, y) => tint([74, 96, 50], .72 + .5 * hash(x, y) * hash(Math.floor(x / 3), Math.floor(y / 3), 2) + .1)),
  // a bamboo fence
  draw("dojo_bamboo", 128, 128, (x, y) => {
    const p = Math.floor(x / 16), u = (x % 16) / 16, node = (y + Math.floor(hash(p, 0) * 64)) % 64;
    if (y > 24 && y < 32 && x % 16 > 1) return [58, 42, 28];
    return tint([164, 148, 84], (.45 + .65 * Math.sin(Math.PI * (u + .03))) * (node < 2 ? .6 : 1) * (.85 + .2 * hash(p, 1)));
  }),
  draw("dojo_tiles", 64, 64, (x, y) => tint([64, 70, 78], (.55 + .55 * Math.sin(Math.PI * ((x % 32) / 32))) * (y % 32 < 4 ? .5 : .85 + .15 * (y % 32) / 32))),
  // a hanging scroll: one brushed circle
  draw("dojo_scroll", 128, 256, (x, y) => {
    if (y < 14 || y > 241) return [50, 32, 24];
    if (x < 12 || x > 115 || y < 36 || y > 219) return tint([92, 40, 34], .9 + .15 * hash(x, y));
    const dx = x - 64, dy = y - 118, r = Math.hypot(dx, dy), a = Math.atan2(dy, dx), wide = 5 + 4 * Math.sin(a * .5 + 1), open = a > -1.15 && a < -.8;
    if (!open && Math.abs(r - 36 - 1.5 * Math.sin(a * 3)) < wide && hash(Math.floor(a * 30), Math.floor(r)) > .1) return [28, 24, 24];
    if (x > 88 && x < 100 && y > 186 && y < 200) return [168, 40, 30];
    return tint([236, 226, 200], .96 + .05 * hash(x, y));
  }),
  draw("~dojo_lamp", 64, 64, (x, y) => (x % 32 < 2 || y % 21 < 2 ? [120, 80, 44] : [255, 232, 176])),
  // the bath's water, pale and slow; the cloth over its door with the hot spring's mark; the plate one presses to go in
  draw("!dojo_spring", 64, 64, (x, y) => { const T = Math.PI / 32, w = Math.sin((x + 6 * Math.sin(y * T)) * T * 2) * Math.sin((y + 5 * Math.sin(x * T)) * T * 2); return tint([96, 206, 184], .82 + .16 * w + .05 * hash(x, y)); }),
  draw("!dojo_pond", 64, 64, (x, y) => { const T = Math.PI / 32, w = Math.sin((x + 5 * Math.sin(y * T * 2)) * T) * Math.sin((y + 7 * Math.sin(x * T)) * T); return tint([46, 96, 88], .82 + .16 * w + .06 * hash(x, y)); }),
  // vermilion lacquer, black lacquer; blossom, a maple's red, and what has fallen on the moss
  draw("dojo_red", 64, 64, (x, y) => tint([186, 52, 34], .86 + .1 * hash(Math.floor(x / 3), Math.floor(y / 17), 4) + .06 * hash(x, y))),
  draw("dojo_black", 32, 32, (x, y) => tint([38, 34, 36], .85 + .25 * hash(x, y))),
  ...[["dojo_sakura", [236, 176, 192], [252, 226, 230], [150, 96, 104]], ["dojo_maple", [176, 58, 34], [222, 112, 48], [88, 30, 26]]].map(([n, base, high, deep]) => draw(n, 128, 128, (x, y) => {
    const a = hash(Math.floor(x / 6 + hash(0, y >> 2)), Math.floor(y / 6), 5), b = hash(Math.floor(x / 3), Math.floor(y / 3), 8);
    return tint(a > .72 ? high : a < .2 ? deep : base, .82 + .26 * b);
  })),
  draw("dojo_petals", 128, 128, (x, y) => (hash(Math.floor(x / 2), Math.floor(y / 2), 11) > .78 ? tint([242, 198, 208], .85 + .15 * hash(x, y)) : tint([74, 96, 50], .72 + .5 * hash(x, y) * hash(Math.floor(x / 3), Math.floor(y / 3), 2) + .1))),
  draw("dojo_noren", 128, 64, (x, y) => {
    if (y < 5) return [96, 66, 42];
    if (x % 32 < 1 && y > 16) return [16, 20, 44];
    const dx = x - 64, dy = (y - 42) * 1.5, r = Math.hypot(dx * .8, dy), steam = [-10, 0, 10].some((c) => Math.abs(dx - c - 2.4 * Math.sin((y - 14) * .42)) < 1.9 && y > (c ? 17 : 13) && y < 42);
    if (steam || (Math.abs(r - 19) < 2.4 && (dy > -7 || Math.abs(dx) > 19))) return [236, 232, 220];
    return tint([36, 48, 98], .9 + .15 * hash(x, y));
  }),
  draw("dojo_plate", 32, 32, (x, y) => {
    const dx = x - 15.5, dy = y - 15.5, r = Math.hypot(dx, dy);
    if (x < 2 || y < 2 || x > 29 || y > 29) return [60, 38, 26];
    if (r < 11) return (Math.abs(dx) < 2.6 && Math.abs(dy) < 7.5) || (Math.abs(dy) < 2.6 && Math.abs(dx) < 7.5) ? [250, 250, 240] : [40, 150, 116];
    return tint([150, 104, 62], .9 + .15 * hash(Math.floor(x / 6), y));
  }),
  draw("dojo_steel", 16, 16, (x, y) => tint([176, 182, 190], .9 + .1 * hash(x, y))),
];
const wad = join(OUT, `${NAME}.wad`);
writeFileSync(wad, M.writeWad(PICS));
const t = (name, scale = 1, more = {}) => ({ name, scale, ...more });
const FLOOR = t("dojo_floor"), BEAM = t("dojo_beam", .5), CEIL = t("dojo_ceil"), TATAMI = t("dojo_tatami", .5), PLASTER = t("dojo_plaster"), GRAVEL = t("dojo_gravel"),
  STONE = t("dojo_stone", .5), MOSS = t("dojo_moss"), BAMBOO = t("dojo_bamboo"), TILES = t("dojo_tiles"), LAMP = t("~dojo_lamp", .5), STEEL = t("dojo_steel"), SKYT = t("sky"),
  RED = t("dojo_red", .5), BLACK = t("dojo_black"), SAKURA = t("dojo_sakura"), MAPLE = t("dojo_maple"), PETALS = t("dojo_petals");

// ---- the plan ------------------------------------------------------------------------------------------------------------------------
// the hall x -512..512, y -320..320, 240 high; the veranda y -448..-320; the garden to y -1216, 16 lower, under the sky
const X = 512, Y = 320, TOP = 240, VER = -448, END = -1216, LOW = -16, SKY = 512, W = 32;
const A = 384, B = 256; // the tatami, half its sides
const POND = [[-352, -928], [352, -688]]; // its corners, x and y
const world = [
  // floors: the mats in the middle, boards round them and out over the veranda
  box([-A, -B, -32], [A, B, 0], TATAMI),
  box([-X - W, B, -32], [X + W, Y + W, 0], FLOOR), box([-X - W, VER, -32], [X + W, -B, 0], FLOOR),
  box([-X - W, -B, -32], [-A, B, 0], FLOOR), box([A, -B, -32], [X + W, B, 0], FLOOR),
  // the garden's ground, round its pond: two ledges down to the bottom, so one wades in and out
  box([-X - W, END - W, -112], [X + W, POND[0][1], LOW], GRAVEL), box([-X - W, POND[1][1], -112], [X + W, VER, LOW], GRAVEL),
  box([-X - W, POND[0][1], -112], [POND[0][0], POND[1][1], LOW], GRAVEL), box([POND[1][0], POND[0][1], -112], [X + W, POND[1][1], LOW], GRAVEL),
  box([POND[0][0], POND[0][1], -112], [POND[1][0], POND[1][1], LOW - 56], MOSS),
  ...[[32, LOW - 16], [64, LOW - 36]].flatMap(([d, z]) => { const [[x0, y0], [x1, y1]] = POND, b = LOW - 56; return [box([x0, y0, b], [x0 + d, y1, z], STONE), box([x1 - d, y0, b], [x1, y1, z], STONE), box([x0, y0, b], [x1, y0 + d, z], STONE), box([x0, y1 - d, b], [x1, y1, z], STONE)]; }),
  ...[[0, 0, 1, 1], [1, 0, -1, 1], [0, 1, 1, -1], [1, 1, -1, -1]].map(([i, j, sx, sy]) => { const x = POND[i][0], y = POND[j][1]; return S.prism("z", [[x, y], [x + sx * 88, y], [x, y + sy * 88]], LOW - 56, LOW, GRAVEL); }),
  box([POND[0][0], POND[0][1], LOW - 56], [POND[1][0], POND[1][1], LOW - 6], t("!dojo_pond")),
  // the hall's walls: plaster, on which the screens and the wood stand; the east one with a deep alcove
  box([-X - W, Y, 0], [X + W, Y + W, TOP], PLASTER),
  box([-X - W, VER, 0], [-X, -48, TOP], PLASTER), box([-X - W, 48, 0], [-X, Y, TOP], PLASTER), box([-X - W, -48, 112], [-X, 48, TOP], PLASTER),
  // the hot spring behind it: a room of its own, stone round a sunken pool with two steps, water to a hand under the edge
  box([-816, -176, -60], [-752, 176, 0], STONE), box([-592, -176, -60], [-X - W, 176, 0], STONE), box([-752, 96, -60], [-592, 176, 0], STONE), box([-752, -176, -60], [-592, -96, 0], STONE),
  box([-752, -96, -76], [-592, 96, -44], STONE), box([-612, -96, -44], [-592, 96, -14], STONE), box([-632, -96, -44], [-612, 96, -30], STONE),
  box([-752, -96, -44], [-592, 96, -8], t("!dojo_spring")),
  box([-832, -176, 0], [-816, 176, 144], PLASTER), box([-816, 160, 0], [-X - W, 176, 144], PLASTER), box([-816, -176, 0], [-X - W, -160, 144], PLASTER),
  box([-832, -176, 144], [-X - W, 176, 160], CEIL),
  box([X, 96, 0], [X + 96, Y, TOP], PLASTER), box([X, VER, 0], [X + 96, -96, TOP], PLASTER),
  box([X, -96, -32], [X + 96, 96, 12], BEAM), box([X, -96, 184], [X + 96, 96, TOP], PLASTER), box([X + 64, -96, 12], [X + 96, 96, 184], PLASTER),
  // the ceiling, out to the eaves, and over it the roof and the sky's end
  box([-X - W, VER - 48, TOP], [X + 96, Y + W, TOP + 16], CEIL),
  box([-X - W, VER, TOP + 16], [X + 96, Y + W, SKY + 32], SKYT),
  // the garden: a fence on three sides, sky over it
  box([-X - W, END, LOW], [-X, VER, 144], BAMBOO), box([X, END, LOW], [X + W, VER, 144], BAMBOO), box([-X - W, END - W, LOW], [X + W, END, 144], BAMBOO),
  box([-X - W, END, 144], [-X, VER, SKY], SKYT), box([X, END, 144], [X + W, VER, SKY], SKYT), box([-X - W, END - W, 144], [X + W, END, SKY], SKYT),
  box([-X - W, END - W, SKY], [X + W, VER, SKY + 32], SKYT),
];
const detail = [];
// posts and rails: every 256 along the long walls, 192 along the short ones, and the open side's
for (const x of [-512, -256, 0, 256, 512]) {
  const a = Math.max(-X, x - 8), b = Math.min(X, x + 8);
  detail.push(box([a, Y - 12, 0], [b, Y, TOP], BEAM));
  if (x !== 0) detail.push(box([a, -Y - 14, 0], [b, -Y + 4, TOP], BEAM));
  if (Math.abs(x) < 512) detail.push(box([x - 6, -Y + 8, TOP - 20], [x + 6, Y - 12, TOP], BEAM)); // the beam over the hall
}
detail.push(box([-X, -Y - 8, TOP - 36], [X, -Y + 8, TOP - 20], BEAM), box([-X, Y - 10, 44], [X, Y, 56], BEAM), box([-X, Y - 10, 184], [X, Y, 196], BEAM));
// the garden side: a front door in the middle with screens beside it, and two wide windows
for (const s of [-1, 1]) {
  const span = (x0, x1, z0, z1, tex, y0 = -Y - 10, y1 = -Y) => detail.push(box([Math.min(s * x0, s * x1), y0, z0], [Math.max(s * x0, s * x1), y1, z1], tex));
  span(62, 72, 0, TOP - 36, BEAM, -Y - 14, -Y + 2); // the door's post
  span(72, 248, 0, 48, PLASTER), span(72, 248, 48, 56, BEAM, -Y - 12, -Y + 2), span(72, 248, 184, 196, BEAM, -Y - 12, -Y + 2), span(72, 248, 196, TOP - 36, PLASTER);
  span(264, 504, 0, 36, PLASTER), span(264, 504, 36, 42, BEAM, -Y - 14, -Y + 4);
}
detail.push(box([-62, -Y - 14, 120], [62, -Y + 2, 130], BEAM), box([-62, -Y - 10, 130], [62, -Y, TOP - 36], PLASTER));
for (const s of [-1, 1]) { // the short walls' wood
  const wall = (y0, y1, z0, z1, d, tex) => detail.push(s < 0 ? box([-X, y0, z0], [-X + d, y1, z1], tex) : box([X - d, y0, z0], [X, y1, z1], tex));
  for (const y of s < 0 ? [-Y + 8, -104, 88, Y - 28] : [-Y + 8, -112, 96, Y - 28]) wall(y, y + 16, 0, TOP, 12, BEAM);
  const ends = s < 0 ? [[-Y, Y]] : [[-Y, -96], [96, Y]];
  for (const [a, b] of ends) wall(a, b, 184, 196, 10, BEAM);
  for (const [a, b] of s < 0 ? [[-Y, -88], [88, Y]] : ends) wall(a, b, 44, 56, 10, BEAM); // not across the bath's door
}
// the bath's door frame and its cloth; inside, rails and posts, a bench
detail.push(box([-X - W - 4, -56, 0], [-X + 8, -48, 120], BEAM), box([-X - W - 4, 48, 0], [-X + 8, 56, 120], BEAM), box([-X - W - 4, -56, 112], [-X + 8, 56, 120], BEAM));
const NOREN = [[-X, -44, 126], [-X + 2, 44, 170]];
detail.push(box(...NOREN, S.fitted("dojo_noren", [128, 64], ...NOREN, { whole: true })));
detail.push(box([-816, -160, 40], [-812, 160, 48], BEAM), box([-816, -160, 128], [-812, 160, 136], BEAM));
for (const s of [-1, 1]) for (const x of [-816, -684, -556]) detail.push(box([x, s < 0 ? -160 : 152, 0], [x + 10, s < 0 ? -152 : 160, 144], BEAM));
detail.push(box([-744, 128, 14], [-600, 152, 18], BEAM), box([-736, 132, 0], [-730, 148, 14], BEAM), box([-614, 132, 0], [-608, 148, 14], BEAM));
for (const [x, y, d] of [[-772, -120, 16], [-776, 118, 18], [-566, -132, 13]]) detail.push(S.cone("z", [x, y], d, 0, d, STONE, { sides: 7, top: Math.round(d * .5), snap: 1 }));
// the screens: each its own thin box, one picture on it whole
const screens = [];
const shoji = (min, max) => screens.push(box(min, max, S.fitted("~dojo_shoji", [128, 256], min, max, { whole: true })));
for (let i = 0; i < 4; i++) for (let k = 0; k < 4; k++) {
  const x0 = -504 + i * 256 + k * 60 + (i > 0 ? 0 : 0);
  shoji([x0 + 2, Y - 6, 56], [x0 + 60, Y, 184]);
}
for (let k = 0; k < 5; k++) shoji([-816, -150 + k * 60 + 1, 48], [-812, -150 + (k + 1) * 60 - 1, 128]); // the bath's far wall
for (const [a, b] of [[-296, -108], [108, 288]]) for (let k = 0; k < 3; k++) {
  const w = (b - a) / 3; shoji([-X, Math.round(a + k * w), 56], [-X + 6, Math.round(a + (k + 1) * w) - 2, 184]);
}
for (const [a, b] of [[-296, -116], [116, 288]]) for (let k = 0; k < 3; k++) {
  const w = (b - a) / 3; shoji([X - 6, Math.round(a + k * w), 56], [X, Math.round(a + (k + 1) * w) - 2, 184]);
}
// the alcove: the scroll, and two swords on a stand
const SCROLL = [[X + 62, -30, 40], [X + 64, 30, 160]];
detail.push(box(...SCROLL, S.fitted("dojo_scroll", [128, 256], ...SCROLL, { whole: true })));
detail.push(box([X + 20, -44, 12], [X + 44, 44, 16], BEAM), box([X + 28, -34, 16], [X + 34, -30, 38], BEAM), box([X + 28, 30, 16], [X + 34, 34, 38], BEAM));
for (const z of [24, 32]) detail.push(box([X + 26, -40, z], [X + 28, 18, z + 2], STEEL), box([X + 25, 18, z - 1], [X + 29, 42, z + 3], BEAM));
// paper lamps under the beams
const LAMPS = [[-384, 0], [0, -160], [0, 160], [384, 0]];
for (const [x, y] of LAMPS) detail.push(box([x - 12, y - 12, TOP - 52], [x + 12, y + 12, TOP - 24], LAMP), box([x - 1, y - 1, TOP - 24], [x + 1, y + 1, TOP], BEAM));
// the roof's edge over the garden, a step down, stones to walk on
detail.push(wedge([-X, VER - 56, TOP + 16], [X, VER, TOP + 80], "+y", TILES));
detail.push(box([-64, VER - 32, LOW], [64, VER, -8], STONE));
for (const [x, y, q] of [[0, -512, 26], [30, -572, 22], [-8, -630, 24], [0, -986, 26], [-26, -1040, 22]]) detail.push(cylinder("z", [x, y], q, LOW, LOW + 3, STONE, { sides: 8, snap: 1 }));
// the bridge: an arch of planks from bank to bank, a rail on both sides
{
  const y0 = POND[1][1] + 14, y1 = POND[0][1] - 14, N = 10, up = (k) => LOW + 2 + Math.round(48 * Math.sin(Math.PI * k / N)), at = (k) => Math.round(y0 + (y1 - y0) * k / N);
  const strip = (k, lo, hi, x0, x1, tex) => detail.push(S.prism("x", [[at(k), up(k) + lo], [at(k), up(k) + hi], [at(k + 1), up(k + 1) + hi], [at(k + 1), up(k + 1) + lo]], x0, x1, tex));
  for (let k = 0; k < N; k++) {
    strip(k, -5, 0, -44, 44, BEAM);
    for (const s of [-1, 1]) strip(k, -8, 3, Math.min(s * 44, s * 49), Math.max(s * 44, s * 49), RED), strip(k, 30, 35, Math.min(s * 44, s * 49), Math.max(s * 44, s * 49), RED);
  }
  for (let k = 0; k <= N; k += 2) for (const s of [-1, 1]) detail.push(box([s > 0 ? 43 : -50, at(k) - 3, up(k) - 4], [s > 0 ? 50 : -43, at(k) + 3, up(k) + 40], k === 0 || k === N ? BLACK : RED));
}
// the torii, and the little shrine behind it
for (const s of [-1, 1]) detail.push(cylinder("z", [s * 84, -1070], 10, LOW + 14, LOW + 176, RED, { sides: 10, snap: 1 }), cylinder("z", [s * 84, -1070], 13, LOW, LOW + 14, BLACK, { sides: 10, snap: 1 }));
detail.push(box([-112, -1075, LOW + 132], [112, -1065, LOW + 146], RED), box([-10, -1075, LOW + 146], [10, -1065, LOW + 176], RED), box([-124, -1080, LOW + 176], [124, -1060, LOW + 188], RED), box([-134, -1083, LOW + 188], [134, -1057, LOW + 196], BLACK));
detail.push(box([-60, -1200, LOW], [60, -1128, LOW + 10], STONE), box([-40, -1196, LOW + 10], [40, -1144, LOW + 18], BEAM), box([-32, -1192, LOW + 18], [32, -1152, LOW + 70], BEAM),
  box([-20, -1152, LOW + 26], [20, -1150, LOW + 62], LAMP), wedge([-46, -1172, LOW + 70], [46, -1138, LOW + 92], "-y", TILES), wedge([-46, -1206, LOW + 70], [46, -1172, LOW + 92], "+y", TILES));
// trees: a trunk of two leaning pieces, the crown rough balls of blossom; moss under them, with what has fallen
const ball = (x, y, z, q, tex) => { const h = Math.round(q * .62), top = Math.round(q * .45); detail.push(S.cone("z", [x, y], q, z, z + h, tex, { sides: 8, top, snap: 1 }), S.cone("z", [x, y], q, z, z - Math.round(h * .7), tex, { sides: 8, top, snap: 1 })); };
const tree = (x, y, tex, under, k = 1, lean = 1) => {
  const n = (v) => Math.round(v * k);
  detail.push(cylinder("z", [x, y], n(84), LOW, LOW + 2, under, { sides: 12, snap: 1 }), S.cone("z", [x, y], n(15), LOW + 2, LOW + n(76), BEAM, { sides: 7, top: n(9), snap: 1 }));
  for (const [dx, dy] of [[34 * lean, 10], [-28 * lean, 22], [6 * lean, -32]]) detail.push(S.solid([[x - 5, y - 5, LOW + n(70)], [x + 5, y - 5, LOW + n(70)], [x, y + 6, LOW + n(70)], [x + n(dx) - 3, y + n(dy) - 3, LOW + n(124)], [x + n(dx) + 3, y + n(dy) - 3, LOW + n(124)], [x + n(dx), y + n(dy) + 4, LOW + n(124)]], BEAM));
  for (const [dx, dy, z, q] of [[0, 0, 176, 58], [52 * lean, 14, 146, 46], [-46 * lean, 34, 150, 44], [10 * lean, -52, 142, 42], [-34 * lean, -30, 158, 36], [30 * lean, 48, 164, 38]]) ball(x + n(dx), y + n(dy), LOW + n(z), n(q), tex);
};
tree(-392, -590, SAKURA, PETALS); tree(384, -1090, SAKURA, PETALS, 1.1, -1); tree(-372, -1088, MAPLE, MOSS);
// stones round the pond's edge
for (let k = 0; k < 34; k++) {
  const u = hash(k, 1, 21), side = k % 4, [[px0, py0], [px1, py1]] = POND, x = side < 2 ? px0 + 100 + u * (px1 - px0 - 200) : (side === 2 ? px0 - 4 : px1 + 4), y = side < 2 ? (side ? py1 + 4 : py0 - 4) : py0 + 90 + u * (py1 - py0 - 180);
  if (Math.abs(x) < 78) continue;
  const q = Math.round(10 + 10 * hash(k, 2, 22));
  detail.push(S.cone("z", [Math.round(x), Math.round(y)], q, LOW - 8, LOW + Math.round(q * .7), STONE, { sides: 7, top: Math.round(q * .5), snap: 1 }));
}
// three rocks on moss, and a stone lantern
for (const [x, y, r, h] of [[410, -650, 34, 46], [352, -620, 20, 22], [-440, -760, 26, 34], [440, -860, 24, 30]]) {
  detail.push(cylinder("z", [x, y], r + 20, LOW, LOW + 2, MOSS, { sides: 10, snap: 1 }));
  detail.push(S.cone("z", [x, y], r, LOW + 2, LOW + h, STONE, { sides: 7, top: Math.round(r * .45), snap: 1 }));
}
const L = [170, -590];
detail.push(cylinder("z", L, 14, LOW, LOW + 6, STONE, { sides: 8, snap: 1 }), cylinder("z", L, 6, LOW + 6, LOW + 44, STONE, { sides: 8, snap: 1 }),
  box([L[0] - 14, L[1] - 14, LOW + 44], [L[0] + 14, L[1] + 14, LOW + 50], STONE), box([L[0] - 9, L[1] - 9, LOW + 50], [L[0] + 9, L[1] + 9, LOW + 66], LAMP),
  S.cone("z", L, 22, LOW + 66, LOW + 82, STONE, { sides: 8, top: 4, snap: 1 }));

// ---- who stands where ----------------------------------------------------------------------------------------------------------------
const ents = [sunLight([0, -700, 400], { pitch: -38, yaw: 65, color: [255, 206, 150], brightness: 170, _diffuse_light: "150 160 200 70" }),
  textureLights([0, 0, 200], { "~dojo_shoji": "255 226 176 260", "~dojo_lamp": "255 208 130 2600" })];
for (const [x, y] of LAMPS) ents.push(light([x, y, TOP - 72], { color: [255, 212, 150], brightness: 150 }));
ents.push(light([X + 30, 0, 170], { color: [255, 220, 170], brightness: 60 }), light([L[0], L[1] + 24, 44], { color: [255, 190, 110], brightness: 90 }));
// the duellists' marks (ts_duel.sma), and where people come in
// the duel's square, two of its corners: the mats. Who steps off them is put back on his mark (src/ts_duel.sma)
ents.push(pointEntity("info_target", [-A, -B, 8], { targetname: "h9_ring_a" }), pointEntity("info_target", [A, B, 200], { targetname: "h9_ring_b" }));
ents.push(pointEntity("info_target", [-300, 0, 37], { targetname: "h9_dojo_a", angles: [0, 0, 0] }), pointEntity("info_target", [300, 0, 37], { targetname: "h9_dojo_b", angles: [0, 180, 0] }));
ents.push(playerStart([-448, 0, 1], 0));
for (const [x, y, yaw] of [[-448, -128, 0], [-448, 128, 0], [-448, -224, 0], [-448, 224, 0], [448, -128, 180], [448, 128, 180], [448, -224, 180], [448, 224, 180]])
  ents.push(playerStart([x, y, 1], yaw, "info_player_deathmatch"));
// the front door: its two leaves slide apart before whoever comes to it, from either side
for (const [x0, x1, yaw] of [[-61, 0, 180], [0, 61, 0]]) {
  const leaf = [[x0, -Y + 3, 0], [x1, -Y + 9, 120]];
  ents.push(brushEntity("func_door", [box(...leaf, S.fitted("~dojo_shoji", [128, 256], ...leaf, { whole: true }))], { targetname: "front_door", angles: [0, yaw, 0], speed: 110, wait: 3, lip: 4, movesnd: 0, stopsnd: 0, dmg: 0 }));
}
ents.push(brushEntity("trigger_multiple", [box([-60, -Y - 60, 0], [60, -Y + 60, 72], t("AAATRIGGER"))], { target: "front_door", wait: 1 }));
// the koto from the alcove, chimes in two of the trees, birds over the garden (sound/h9/dojo; modelling/make-chime-sounds.py)
const sound = (at, file, loud, reach) => ents.push(pointEntity("ambient_generic", at, { message: file, health: loud, pitch: 100, pitchstart: 100, spawnflags: reach }));
sound([X + 20, 0, 90], "h9/dojo/music.wav", 5, 8);
sound([-392, -590, 120], "h9/dojo/chimes.wav", 6, 4); sound([384, -1090, 130], "h9/dojo/chimes.wav", 5, 4);
sound([0, -1000, 260], "ambience/birds_outside1.wav", 2, 8);
// steam over the bath
for (const [x, y] of [[-700, -40], [-660, 44]]) ents.push(pointEntity("env_sprite", [x, y, 40], { model: "sprites/steam1.spr", rendermode: 5, renderamt: 38, rendercolor: "210 230 226", scale: 1.1, framerate: 9, spawnflags: 1 }));
// the bath: a plate on either side of the wall slides its two leaves apart for four seconds, into the wall; the water heals 10 a second
// (ts_duel.sma: nobody who is in a duel)
for (const [y0, y1, yaw] of [[-48, 0, 270], [0, 48, 90]]) {
  const leaf = [[-531, y0, 0], [-525, y1, 112]];
  ents.push(brushEntity("func_door", [box(...leaf, S.fitted("~dojo_shoji", [128, 256], ...leaf, { whole: true }))], { targetname: "spring_door", angles: [0, yaw, 0], speed: 90, wait: 4, lip: 2, movesnd: 0, stopsnd: 0, dmg: 0 }));
}
for (const plate of [[[-X, -80, 42], [-X + 4, -62, 60]], [[-X - W - 4, -80, 42], [-X - W, -62, 60]]])
  ents.push(brushEntity("func_button", [box(...plate, S.fitted("dojo_plate", [32, 32], ...plate, { whole: true }))], { target: "spring_door", spawnflags: 1, speed: 5, wait: 1, sounds: 0, angles: [0, 0, 0] }));
ents.push(brushEntity("trigger_hurt", [box([-752, -96, -44], [-592, 96, 8], t("AAATRIGGER"))], { dmg: -10, damagetype: 0 }));
ents.push(light([-672, 0, 96], { color: [255, 214, 160], brightness: 170 }), light([-680, 0, 14], { color: [110, 230, 200], brightness: 110 }));
ents.push(brushEntity("func_detail", detail, {}), brushEntity("func_detail", screens, {}));

const map = { worldspawn: { wad: [wad, join(VHLT, "sdhlt.wad")].join(";"), skyname: "morningmount", MaxRange: 4096, message: "Duel: The Katana Dojo" }, brushes: world, entities: ents };
const source = join(OUT, `${NAME}.map`);
writeFileSync(source, S.writeMap(map));
const plan = M.checkPlan(map, { textures: PICS.map((p) => p.name) });
for (const e of plan.errors) console.log(`  ERROR ${typeof e === "string" ? e : JSON.stringify(e)}`);
for (const w of plan.warnings.slice(0, 10)) console.log(`  warn  ${(typeof w === "string" ? w : JSON.stringify(w)).slice(0, 220)}`);

// ---- the waypoints: every 96 on the mats, the boards and the gravel, joined to the eight round them, none by a post or a rock -------------
const solid = [[-392, -590, 16], [384, -1090, 18], [-372, -1090, 16], [410, -650, 40], [352, -620, 26], [-440, -760, 32], [440, -860, 30], [170, -590, 18], [84, -1070, 14], [-84, -1070, 14]];
const walls = [[-512, -336, -62, -312], [62, -336, 512, -312], [POND[0][0] - 8, POND[0][1] - 8, POND[1][0] + 8, POND[1][1] + 8], [-60, -1210, 60, -1128]];
const free = (x, y) => !solid.some(([a, b, r]) => Math.hypot(x - a, y - b) < r + 22) && !walls.some(([a, b, c, d]) => x > a - 18 && x < c + 18 && y > b - 18 && y < d + 18);
const points = [];
for (let y = -1200; y <= 288; y += 96) for (let x = -464; x <= 464; x += 92.8) if (free(x, y)) points.push([Math.round(x), y, y < VER ? LOW + 37 : 37]);
const joins = (a, c) => { for (let k = 0; k <= 16; k++) if (!free(a[0] + (c[0] - a[0]) * k / 16, a[1] + (c[1] - a[1]) * k / 16)) return false; return true; };
const waypoints = points.map((a) => ({ flags: 0, origin: a, paths: points.flatMap((c, j) => c !== a && Math.abs(c[0] - a[0]) < 100 && Math.abs(c[1] - a[1]) < 100 && joins(a, c) ? [j] : []) }));
writeFileSync(join(WAYPOINTS, `${NAME}.rcw`), M.writeRcw(waypoints, { mapName: NAME }));
console.log(`  ${waypoints.length} waypoints, ${waypoints.filter((w) => !w.paths.length).length} with no path`);
writeFileSync(join(MAPS, `${NAME}.txt`), ["Duel: The Katana Dojo", "", "Katanas only. Pick somebody in the duel menu (M) to ask for a duel.", "It begins ten seconds later.", "", "The hot spring behind the blue cloth heals you: press E on the plate beside", "its door.", ""].join("\r\n"));
if (plan.errors.length) process.exit(1);

// ---- the compile ---------------------------------------------------------------------------------------------------------------------
const bsp = join(MAPS, `${NAME}.bsp`);
if (!process.argv.includes("--plan")) {
  heavyLock(`${NAME} compile`);
  try { setPriority(0, constants.priority.PRIORITY_BELOW_NORMAL); } catch { /* the compilers then run at the default */ }
  const res = M.compileMap(source, { wads: [wad, join(VHLT, "sdhlt.wad")], wadinclude: [NAME], out: bsp, compilers: { folder: VHLT }, threads: 6, log: join(OUT, "compile.log") });
  for (const l of res.logs) console.log(`  ${l.tool}: ${l.code} in ${l.seconds.toFixed(0)} s`);
  for (const e of res.errors) console.log(`  ERROR ${e}`);
  for (const w of res.warnings.slice(0, 8)) console.log(`  warn  ${w.slice(0, 200)}`);
  if (res.leak) console.log(`  LEAK near ${JSON.stringify(res.leak.nearest)}`);
  if (!res.bsp) { console.log("  NO .bsp"); process.exit(1); }
  const b = M.readBsp(readFileSync(bsp));
  for (const [n, from, yaw, pitch] of [["hall", [-440, -230, 80], 28, -4], ["garden", [260, 250, 80], 245, -4], ["back", [-250, -1010, 80], 62, 2], ["gate", [150, -640, 110], 258, -8], ["front", [0, -120, 70], 270, 0], ["alcove", [250, 0, 70], 0, 0], ["door", [-250, 40, 70], 188, 0], ["spring", [-560, 70, 100], 200, -22]]) {
    try { const im = M.drawMap(b, { from, yaw, pitch, width: 960, height: 600, sky: [150, 120, 110] }); writeFileSync(join(OUT, `view_${n}.png`), K.png(im.width, im.height, im.rgba)); }
    catch (e) { console.log(`  no picture ${n}: ${e.message}`); }
  }
  console.log(`  ${bsp}`);
}
process.exit(0);
