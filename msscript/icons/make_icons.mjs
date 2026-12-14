// msscript's sheet of item pictures for H9's inventory window: each item of items.json drawn from the world model its
// script names, the way it lies on the ground, by SMAK's icon renderer (smak/src/icon.mjs), into
//   ms_icons.spr   a Half-Life sprite as H9's own sheet is (version 2, parallel, alpha test: palette index 255 is a
//                  hole; each frame has its own size), three frames an item, 64, 48 and 32 pixels square, largest first
//   ms_icons.txt   its names, "<item's name>|<frame>", the name as the window gets it (the script's name after the bar), the
//                  frame its 64 one's (the client takes the largest of the three its tile holds: MsPicture in h9_arpinv_draw.h)
//   ms_icons_atlas.png, ms_icons_preview.png   the 64 frames to look at (8 a row; the preview twice as large)
// H9's sheet (sprites/h9_arpicons.spr) is never touched: the client looks in this one only on an adventure map, for a
// name H9's has no picture of (reTS/cl_dll/h9_arpinv.cpp). tools/package.mjs copies the two files into sprites/.
//
//   node msscript/icons/make_icons.mjs [--out <folder>] [--install <ts folder>]
//
// Run it again whenever an item's model changes (new ground models in msscript/models are found first, by the path
// the script or items.json names). Paths from ../paths.mjs: the scripts (scriptDirs, as package.mjs), SMAK_DIR,
// HL_DIR (Half-Life with Classic's msc), H9_GAME (a game folder with TS's own models in ts/models). GPLv3, as the rest of msscript.
import { readFileSync, writeFileSync, mkdirSync, existsSync, copyFileSync } from "node:fs";
import { join, dirname, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { paths, scriptDirs } from "../paths.mjs";
import { drawShape } from "./shapes.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = join(HERE, "..");
const FORK = join(ROOT, "..");
const SMAK = paths.SMAK_DIR;
const HL = paths.HL_DIR;
const TS = join(paths.H9_GAME, "ts");
const arg = (name, dflt) => { const i = process.argv.indexOf(name); return i > 0 && process.argv[i + 1] ? process.argv[i + 1] : dflt; };
const OUT = resolve(arg("--out", HERE));
const INSTALL = arg("--install", null);

const smak = (rel) => import(pathToFileURL(join(SMAK, rel)).href);
const { iconPicture, reducedPicture, png } = await smak("src/index.mjs");
// the sprite writer is not in SMAK's index: make/sprite/ since SMAK 1.0, src/sprite/ before
const { writeSpr } = await smak(existsSync(join(SMAK, "make/sprite/spr.mjs")) ? "make/sprite/spr.mjs" : "src/sprite/spr.mjs");

const SIZES = [64, 48, 32]; // each picture's frames, largest first (MS_SIZES in h9_arpinv_draw.h); H9's own sheet is 32 (ICON_PX)
const SIZE = SIZES[0];
const DRAWN = 384;    // drawn at this side and reduced to each size (6, 8 and 12 times): the reduction makes the edges
const HOLE = 255;     // the palette index that is not drawn
const MAX_PICTURES = 85; // 255 frames
const FALLBACK = { model: "misc/p_misc.mdl", body: 0 }; // what an item with no MODEL_WORLD lies as (src/plugin/pickups.cpp)

// ---- an item's script, read as src/character/inventory.cpp reads it: the first value of a name wins, the file's own
// lines before what it includes, the includes in order and each whole before the next
function readFields(path, fields = new Map(), depth = 0) {
  if (depth > 8) return fields;
  const file = scriptDirs.map((d) => join(d, path + ".script")).find((p) => existsSync(p));
  if (!file) return fields;
  const includes = [];
  for (const raw of readFileSync(file, "latin1").split(/\r?\n/)) {
    const line = raw.replace(/\/\/.*$/, "").trim();
    const m = line.match(/^(\S+)\s+(.*)$/);
    if (!m) continue;
    const [, word, rest] = m;
    if (word === "name" || word === "desc") { if (!fields.has(word)) fields.set(word, rest.trim()); }
    else if (word === "const" || word === "setvar" || word === "setvard") {
      const v = rest.match(/^(\S+)\s+(.*)$/);
      if (v && !fields.has(v[1])) fields.set(v[1], v[2].trim().replace(/^"(.*)"$/, "$1"));
    } else if (word === "#include") includes.push(rest.trim().split(/[\s\]]+/).pop());
  }
  for (const inc of includes) readFields(inc, fields, depth + 1);
  return fields;
}

// A model named as MODEL_WORLD is (under models/): msscript's own first (models/built, as models/build.mjs writes the new ground
// models, "msscript/<name>.mdl"; then models/), then the fork's game
// folder, the test game's, Classic's, Half-Life's
const modelDirs = [join(ROOT, "models/built"), join(ROOT, "models"), join(FORK, "H9XASH/ts/models"), join(TS, "models"), join(HL, "msc/models"), join(HL, "valve/models")];
const findModel = (rel) => modelDirs.map((d) => join(d, rel)).find((p) => existsSync(p));

// ---- the palette: a median cut of every picture's colours to 255, and each pixel to its nearest
function medianCut(colours, count) {
  let boxes = [colours];
  while (boxes.length < count) {
    let best = -1, bestRange = -1, axis = 0;
    boxes.forEach((b, i) => {
      if (b.length < 2) return;
      for (let a = 0; a < 3; a++) {
        let lo = 255, hi = 0;
        for (const c of b) { lo = Math.min(lo, c[a]); hi = Math.max(hi, c[a]); }
        if (hi - lo > bestRange) { bestRange = hi - lo; best = i; axis = a; }
      }
    });
    if (best < 0 || bestRange <= 0) break;
    const b = boxes[best].sort((p, q) => p[axis] - q[axis]);
    const half = b.length >> 1;
    boxes.splice(best, 1, b.slice(0, half), b.slice(half));
  }
  return boxes.map((b) => [0, 1, 2].map((a) => Math.round(b.reduce((s, c) => s + c[a], 0) / b.length)));
}
function nearest(palette, c) {
  let best = 0, bestD = Infinity;
  for (let i = 0; i < palette.length; i++) {
    const p = palette[i];
    const d = (p[0] - c[0]) ** 2 + (p[1] - c[1]) ** 2 + (p[2] - c[2]) ** 2;
    if (d < bestD) { bestD = d; best = i; }
  }
  return best;
}

// ---- HAVOC 9's own name and ground model for a Classic item: src/plugin/itemmodels.cpp's table, read from its source as
// inventory.cpp applies it (MSItemModels_Text). The window's picture name is the kind's name, so the table's name wins.
const ourTable = new Map();
{
  const src = readFileSync(join(ROOT, "src/plugin/itemmodels.cpp"), "latin1");
  const body = src.slice(src.indexOf("s_Table[]"), src.indexOf("#undef M"));
  const field = String.raw`\s*(NULL|M\("([^"]+)"\)|"[^"]*")\s*`;
  const row = new RegExp(String.raw`\{\s*"([^"]+)"\s*,\s*[^,]+,` + field + "," + field + "," + field + String.raw`,\s*"([^"]*)"\s*,\s*"[^"]*"\s*(?:,\s*(?:NULL|"[^"]*")\s*)?\}`, "g");
  for (const m of body.matchAll(row)) ourTable.set(m[1], { world: m[7] ? `msscript/${m[7]}.mdl` : null, name: m[8] });
}

// ---- draw every item
const manifest = JSON.parse(readFileSync(join(HERE, "items.json"), "utf8"));
const pictures = []; // { name, rgba }
const report = [];
for (const it of manifest.items.slice(0, MAX_PICTURES)) {
  const f = readFields("items/" + it.script);
  if (!f.size) { report.push(`MISSING ${it.script}: no script found`); continue; }
  const ours = ourTable.get(it.script);
  const name = (ours?.name ?? (f.get("name") ?? it.script).split("|").pop().trim()).slice(0, 32);
  if (ours?.world && !it.ground) it.ground = ours.world;
  // "shape": a picture drawn by shapes.mjs (the implants, until they have models of their own), not a rendered model
  if (it.shape) {
    let r;
    try { r = drawShape(it.shape, DRAWN); } catch (e) { report.push(`FAILED ${it.script}: ${e.message}`); continue; }
    const sizes = SIZES.map((s) => {
      const rgb = reducedPicture(r, DRAWN, DRAWN / s);
      const rgba = new Uint8Array(s * s * 4);
      for (let p = 0; p < s * s; p++) {
        const R = Math.round(rgb[p * 3]), G = Math.round(rgb[p * 3 + 1]), B = Math.round(rgb[p * 3 + 2]);
        rgba.set([R, G, B, R + G + B > 6 ? 255 : 0], p * 4);
      }
      return { side: s, rgba };
    });
    pictures.push({ name, sizes, rgba: sizes[0].rgba });
    report.push(`${String(pictures.length - 1).padStart(2)} ${name}  (${it.script}: drawn as ${it.shape})`);
    continue;
  }
  let rel = it.model ?? f.get("MODEL_WORLD") ?? FALLBACK.model;
  let body = it.body ?? (it.model || f.has("MODEL_WORLD") ? Number(f.get("MODEL_BODY_OFS") ?? 0) || 0 : FALLBACK.body);
  let view = it.view ?? {};
  // our own ground model (src/plugin/itemmodels.cpp's table), once models/build.mjs has made it: it, as it stands, body 0
  if (it.ground && findModel(it.ground)) { rel = it.ground; body = 0; view = it.groundView ?? { yaw: 30, pitch: 15 }; }
  let file = findModel(rel);
  if (!file) { report.push(`FALLBACK ${it.script}: ${rel} not found, drawn as the bag`); rel = FALLBACK.model; body = FALLBACK.body; file = findModel(rel); }
  if (!file) { report.push(`MISSING ${it.script}: no model to draw`); continue; }
  const side = DRAWN;
  let r;
  try {
    r = iconPicture(readFileSync(file), {
      side, body, lie: it.lie ?? null, flip: !!it.flip, roll: it.roll ?? 0, lean: it.lean ?? 0,
      view, levels: { gamma: 0.7, gain: 1.25 },
    });
  } catch (e) { report.push(`FAILED ${it.script}: ${e.message}`); continue; }
  const sizes = SIZES.map((s) => {
    const rgb = reducedPicture(r.rgb, side, side / s);
    const rgba = new Uint8Array(s * s * 4);
    for (let p = 0; p < s * s; p++) {
      const R = Math.round(rgb[p * 3]), G = Math.round(rgb[p * 3 + 1]), B = Math.round(rgb[p * 3 + 2]);
      rgba.set([R, G, B, R + G + B > 6 ? 255 : 0], p * 4); // H9's rule (modelling/arpicons/bake_final.mjs): the dark ground is a hole
    }
    return { side: s, rgba };
  });
  pictures.push({ name, sizes, rgba: sizes[0].rgba });
  report.push(`${String(pictures.length - 1).padStart(2)} ${name}  (${it.script}: ${rel} body ${body}${it.lie ? ", " + it.lie : ""})`);
}
if (!pictures.length) { console.log(report.join("\n")); console.log("FAIL: no picture drawn"); process.exit(1); }

const colours = [];
for (const p of pictures) for (const v of p.sizes) for (let i = 0; i < v.side * v.side; i++) if (v.rgba[i * 4 + 3]) colours.push([v.rgba[i * 4], v.rgba[i * 4 + 1], v.rgba[i * 4 + 2]]);
const pal = medianCut(colours, 255);
const palette = new Uint8Array(768);
pal.forEach((c, i) => palette.set(c, i * 3));
palette.set([0, 0, 255], HOLE * 3); // the hole, blue as H9's sheet has it
const cache = new Map();
const frames = pictures.flatMap((p) => p.sizes.map(({ side: s, rgba }) => {
  const pixels = new Uint8Array(s * s);
  for (let i = 0; i < s * s; i++) {
    if (!rgba[i * 4 + 3]) { pixels[i] = HOLE; continue; }
    const key = (rgba[i * 4] << 16) | (rgba[i * 4 + 1] << 8) | rgba[i * 4 + 2];
    if (!cache.has(key)) cache.set(key, nearest(pal, [rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]]));
    pixels[i] = cache.get(key);
  }
  return { width: s, height: s, pixels };
}));

mkdirSync(OUT, { recursive: true });
writeFileSync(join(OUT, "ms_icons.spr"), writeSpr({ type: "parallel", format: "alpha test", palette, frames, sync: 0 }));
const lines = ["# msscript's item pictures for H9's inventory window: made by msscript/icons/make_icons.mjs; an item that is not here is H9's picture or a monogram."];
pictures.forEach((p, i) => lines.push(`${p.name}|${i * SIZES.length}`));
writeFileSync(join(OUT, "ms_icons.txt"), lines.join("\n") + "\n", "latin1");

// the atlas of the largest frames as the sheet will look (the palette's colours), and a preview twice as large on a dark ground
const largest = frames.filter((f, n) => n % SIZES.length === 0);
const cols = 8, rows = Math.ceil(largest.length / cols);
const atlas = new Uint8Array(cols * SIZE * rows * SIZE * 4);
largest.forEach((f, n) => {
  for (let y = 0; y < SIZE; y++) for (let x = 0; x < SIZE; x++) {
    const ix = f.pixels[y * SIZE + x];
    if (ix === HOLE) continue;
    const at = (((n / cols | 0) * SIZE + y) * cols * SIZE + (n % cols) * SIZE + x) * 4;
    atlas.set([palette[ix * 3], palette[ix * 3 + 1], palette[ix * 3 + 2], 255], at);
  }
});
writeFileSync(join(OUT, "ms_icons_atlas.png"), png(cols * SIZE, rows * SIZE, atlas));
const S = 2, W = cols * SIZE * S, H = rows * SIZE * S;
const big = new Uint8Array(W * H * 4);
for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
  const src = ((y / S | 0) * cols * SIZE + (x / S | 0)) * 4;
  const cell = ((x / (SIZE * S) | 0) + (y / (SIZE * S) | 0)) % 2;
  const ground = cell ? [22, 18, 34] : [30, 26, 44];
  big.set(atlas[src + 3] ? [atlas[src], atlas[src + 1], atlas[src + 2], 255] : [...ground, 255], (y * W + x) * 4);
}
writeFileSync(join(OUT, "ms_icons_preview.png"), png(W, H, big));

console.log(report.join("\n"));
console.log(`${pictures.length} pictures (${frames.length} frames) in ${join(OUT, "ms_icons.spr")} (${cache.size} colours to ${pal.length}); look at ms_icons_preview.png`);
if (INSTALL) {
  mkdirSync(join(INSTALL, "sprites"), { recursive: true });
  for (const f of ["ms_icons.spr", "ms_icons.txt"]) copyFileSync(join(OUT, f), join(INSTALL, "sprites", f));
  console.log(`installed into ${join(INSTALL, "sprites")}`);
}
const missing = report.filter((l) => /^(MISSING|FAILED)/.test(l)).length;
console.log(missing ? `WARN: ${missing} item(s) without a picture (above)` : "PASS: every item of items.json has a picture");
