// The claim console's ring (ARP_SiegeClaim.sma): h9_claim_ring.spr, drawn by rule and written with SMAK.
//
//   h9_claim_ring.spr  the ring on the floor round a town's claim console while the town is in siege: oriented (laid flat by
//                      the plugin's pitch of 90), additive, 128 px with the ring at 56 -- the plugin scales it to a radius of
//                      96 units (96 / 56). Orange [1.0, 0.55, 0.0], the colour of the console's glow shell (255 140 0): its
//                      brightest palette entry is that colour. One frame group of 10 frames, 0.1 s each, played by the
//                      client's own clock: a pulse runs out to the rim and the dashes turn once a second, at no cost in
//                      network traffic.
//
// The painting is the zone rings' ringLight of export-map\h9_drainage\sprites.mjs, copied here (that script writes its own
// sprites when it is imported). The palette is made here: an additive light of one colour is 256 steps of that colour, index
// 0 black (it adds nothing). SMAK writes the file (maps.writeSpr) and reads it back (maps.readSpr, spriteFrameRgba,
// spriteBorder) for the checks, which are printed: the frames, the size, the type and format, the radius the ring is
// brightest at in every frame, the dark corners, and the loop closing on itself.
//
//   node claim_ring.mjs [<folder> ...]   writes out\sprites\h9_claim_ring.spr and its two pictures, prints the checks, and
//                                        copies the three files into each folder named; nothing is written anywhere else
import { copyFileSync, mkdirSync, writeFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { K, M } from "../lib.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const OUT = join(HERE, "out", "sprites");
const NAME = "h9_claim_ring";

const ORANGE = [1.0, 0.55, 0.0];
const SIZE = 128;
const RING_PX = 56;
const FRAMES = 10;
const STEP = 0.1;

// ---- painting (sprites.mjs's) ------------------------------------------------------------------------
const clamp01 = (v) => Math.min(1, Math.max(0, v));
const smooth = (a, b, x) => {
  const t = clamp01((x - a) / (b - a));
  return t * t * (3 - 2 * t);
};
const bell = (d, w) => Math.exp(-((d / w) ** 2));

/**
 * A frame { width, height, rgb, a } painted by `light(u, v)` -> [r, g, b] (0 to 1, added: black is clear). u runs -1 to 1
 * left to right, v -1 to 1 bottom to top. The outer `edge` pixels fade to nothing, so the frame's square never shows.
 */
function frame(size, light, edge = 2) {
  const rgb = new Float32Array(size * size * 3);
  const a = new Float32Array(size * size);
  for (let y = 0; y < size; y++)
    for (let x = 0; x < size; x++) {
      const u = ((x + 0.5) / size) * 2 - 1;
      const v = 1 - ((y + 0.5) / size) * 2;
      const fade = clamp01(Math.min(x + 0.5, size - x - 0.5) / edge) * clamp01(Math.min(y + 0.5, size - y - 0.5) / edge);
      const c = light(u, v).map((k) => clamp01(k * fade));
      const i = y * size + x;
      rgb.set(c, i * 3);
      a[i] = Math.max(...c);
    }
  return { width: size, height: size, rgb, a };
}

/** The zone ring at phase p (0 to 1 round the loop): the rim, a turning dashed band, a pulse running out. */
function ringLight(colour, p, { pulses = 1, turns = 1, bright = 1 } = {}) {
  const RIM = 56 / 64; // the ring's radius: 56 px of the 64 to the frame's edge, clear of the border
  const DASHES = 10;
  return (u, v) => {
    const r = Math.hypot(u, v);
    const around = (Math.atan2(v, u) / (2 * Math.PI) + 1) % 1;
    const rim = bell(r - RIM, 0.032);
    // the dashes turn one dash's width round the loop (times `turns`), so the loop closes exactly
    const d = (around * DASHES + p * turns) % 1;
    const dash = bell(r - (RIM - 0.13), 0.022) * smooth(0.05, 0.15, d) * (1 - smooth(0.45, 0.55, d));
    // a pulse from the middle out to the rim, fading as it goes, `pulses` of them a loop
    let pulse = 0;
    for (let k = 0; k < pulses; k++) {
      const q = (p * pulses + k / pulses) % 1;
      const at = 0.22 + (RIM - 0.22) * q;
      pulse += bell(r - at, 0.045) * (1 - q) ** 1.3 * 0.55;
    }
    const inside = r < RIM ? 0.045 * (1 - smooth(RIM - 0.08, RIM, r)) : 0;
    const e = clamp01((rim + 0.75 * dash + pulse + inside) * bright);
    return colour.map((c) => c * e);
  };
}

const paint = (p) => frame(SIZE, ringLight(ORANGE, p, { pulses: 1, turns: 1, bright: 1 }));

// ---- the palette: 256 steps of the one colour --------------------------------------------------------
const top = Math.max(...ORANGE);
const palette = new Uint8Array(768);
for (let i = 0; i < 256; i++) for (let k = 0; k < 3; k++) palette[i * 3 + k] = Math.round((ORANGE[k] / top) * i);
/** A painted frame as palette indices: its light over the colour's, in 255 steps. */
const indicesOf = (f) => Uint8Array.from(f.a, (e) => Math.round(clamp01(e / top) * 255));

// ---- the file ------------------------------------------------------------------------------------------
const painted = Array.from({ length: FRAMES }, (_, n) => paint(n / FRAMES));
const bytes = M.writeSpr({
  type: "oriented",
  format: "additive",
  palette,
  frames: painted.map((f) => ({ width: f.width, height: f.height, pixels: indicesOf(f) })),
  groups: [{ first: 0, count: FRAMES, ends: painted.map((_, k) => +(STEP * (k + 1)).toFixed(4)) }],
});
mkdirSync(OUT, { recursive: true });
const files = [join(OUT, `${NAME}.spr`), join(OUT, `${NAME}-sheet.png`), join(OUT, `${NAME}-frame0.png`)];
writeFileSync(files[0], bytes);

// ---- read back, as the engine would, and measured -----------------------------------------------------
const spr = M.readSpr(bytes);
const light = (rgba, i) => Math.max(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]);
/** The radius (whole pixels from the frame's middle) whose ring of pixels is brightest on average. */
function brightestRadius(n) {
  const { width, height, rgba } = M.spriteFrameRgba(spr, n);
  const sum = new Float64Array(width);
  const count = new Float64Array(width);
  for (let y = 0; y < height; y++)
    for (let x = 0; x < width; x++) {
      const r = Math.round(Math.hypot(x + 0.5 - width / 2, y + 0.5 - height / 2));
      if (r >= width) continue;
      sum[r] += light(rgba, y * width + x);
      count[r]++;
    }
  let best = 0;
  for (let r = 1; r < width; r++) if (count[r] && sum[r] / count[r] > sum[best] / (count[best] || 1)) best = r;
  return best;
}
const radii = spr.frames.map((_, n) => brightestRadius(n));
const borders = spr.frames.map((_, n) => M.spriteBorder(spr, n).max);
const wrapped = indicesOf(paint(1));
const first = spr.frames[0].pixels;
const differ = wrapped.reduce((s, v, i) => s + (v !== first[i] ? 1 : 0), 0);
const used = new Set(spr.frames.flatMap((f) => Array.from(f.pixels))).size;
const md5 = createHash("md5").update(bytes).digest("hex");
const brightest = Array.from(palette.subarray(765, 768)).join(" ");

// ---- the pictures: every frame on black (as the ring adds to a dark floor), and the first frame ------
const COLS = 5;
const ROWS = Math.ceil(FRAMES / COLS);
const sheet = new Uint8Array(COLS * SIZE * ROWS * SIZE * 4);
spr.frames.forEach((_, n) => {
  const { rgba } = M.spriteFrameRgba(spr, n);
  const ox = (n % COLS) * SIZE;
  const oy = Math.floor(n / COLS) * SIZE;
  for (let y = 0; y < SIZE; y++) sheet.set(rgba.subarray(y * SIZE * 4, (y + 1) * SIZE * 4), ((oy + y) * COLS * SIZE + ox) * 4);
});
writeFileSync(files[1], K.png(COLS * SIZE, ROWS * SIZE, sheet));
const f0 = M.spriteFrameRgba(spr, 0);
writeFileSync(files[2], K.png(f0.width, f0.height, f0.rgba));

const pass = (ok) => (ok ? "PASS" : "FAIL");
const checks = [
  [`${spr.frames.length} frames in ${spr.groups.length} group (${spr.groups.map((g) => `${g.count} frames, ends ${g.ends[0].toFixed(2)} .. ${g.ends[g.ends.length - 1].toFixed(2)} s`).join("; ")})`,
    spr.frames.length === FRAMES && spr.groups.length === 1 && spr.groups[0].count === FRAMES && Math.abs(spr.groups[0].ends[FRAMES - 1] - FRAMES * STEP) < 1e-4],
  [`size ${spr.width} x ${spr.height} px, every frame ${SIZE} x ${SIZE}`, spr.width === SIZE && spr.height === SIZE && spr.frames.every((f) => f.width === SIZE && f.height === SIZE)],
  [`type ${spr.type}`, spr.type === "oriented"],
  [`format ${spr.format}`, spr.format === "additive"],
  [`the ring is brightest at ${[...new Set(radii)].join(", ")} px from the middle in the ${FRAMES} frames (the plugin scales a radius R by R / ${RING_PX})`, radii.every((r) => r === RING_PX)],
  [`the corners outside the inscribed circle: brightest ${Math.max(...borders)} of 255 (0: no square shows)`, Math.max(...borders) === 0],
  [`the loop closes: the frame of p = 1 differs from frame 0 in ${differ} pixels`, differ === 0],
  [`palette: ${used} indices used, the brightest entry ${brightest} (the glow shell's 255 140 0)`, brightest === "255 140 0"],
];
console.log(`${NAME}.spr  ${bytes.length} bytes  md5 ${md5}`);
for (const [what, ok] of checks) console.log(`  ${pass(ok)}  ${what}`);
console.log(`  wrote ${files.join(", ")}`);
for (const dir of process.argv.slice(2)) {
  mkdirSync(dir, { recursive: true });
  for (const file of files) copyFileSync(file, join(dir, file.split(/[\\/]/).pop()));
  console.log(`  copied the ${files.length} files to ${dir}`);
}
if (checks.some(([, ok]) => !ok)) process.exit(1);
