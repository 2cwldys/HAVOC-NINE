// texpack/art.mjs -- pictures made here that stand in for an upscale.
//
// A glass texture of 1998 is 128 pixels of dirty diagonal streaks: four times as large it is four times
// the dirt, and a pane of it looks painted. Real glass is clear and shows a soft reflection here and
// there. The engine multiplies a pane's own transparency (renderamt) with the picture's alpha, so these
// pictures carry both: nearly clear between the reflections, fuller in them. Where a map wears the
// texture on something solid the alpha is not looked at, and the colour alone reads as dark glass.
//
// A rule names a texture and may leave out a source whose texture of that name is another thing:
// h9_meridian.wad's glass_dark and glass_bright are leaded tiles and stay as they are. `own`: a texture of
// the game's own maps (h9_tsrp_hiveport's glass), which has its picture whether the scan knows it or not.
//
// place.mjs asks artFor(); the files are written to <work>\art, each named by the sha256 of its own bytes.
import crypto from "node:crypto";

const SIZE = 512;
const OWN = /h9_meridian\.wad$/i;

const RULES = [
  { name: "glass_med", art: "clear" },
  { name: "glass_bright", except: OWN, art: "bright" },
  { name: "glass_dark", except: OWN, art: "dark" },
  { name: "h9p_glass", art: "clear", own: true },
];

// tint: the glass itself; shine: its reflections; clear and full: the alpha between them and in them
const GLASS = {
  clear: { tint: [64, 88, 94], shine: [206, 224, 230], clear: 0.26, full: 0.72 },
  bright: { tint: [112, 136, 142], shine: [224, 238, 242], clear: 0.3, full: 0.8 },
  dark: { tint: [20, 29, 33], shine: [104, 122, 130], clear: 0.5, full: 0.8 },
};

/** A reflection across the pane at 45 degrees: soft on both sides. `u` runs from 0 to 1 and round again. */
function band(u, at, width) {
  let d = Math.abs(u - at);
  d = Math.min(d, 1 - d) / width;
  return d >= 1 ? 0 : (0.5 + 0.5 * Math.cos(d * Math.PI)) ** 1.5;
}

function glass({ tint, shine, clear, full }) {
  const px = Buffer.alloc(SIZE * SIZE * 4);
  const tau = (2 * Math.PI) / SIZE;
  for (let y = 0; y < SIZE; y++)
    for (let x = 0; x < SIZE; x++) {
      // whole turns along both sides, so that the picture goes on without a seam
      const bend = 0.012 * Math.sin(x * tau) + 0.01 * Math.cos(y * tau * 2);
      const u = (((x + y) / SIZE + bend) % 1 + 1) % 1;
      const fade = 0.72 + 0.28 * Math.sin((x - y) * tau + 1.1);
      const s = Math.min(1, (band(u, 0.3, 0.15) * 0.5 + band(u, 0.47, 0.035) * 0.42 + band(u, 0.86, 0.09) * 0.24) * fade);
      const at = (y * SIZE + x) * 4;
      for (let c = 0; c < 3; c++) px[at + 2 - c] = Math.round(tint[c] + (shine[c] - tint[c]) * s); // BGRA
      px[at + 3] = Math.round(255 * (clear + (full - clear) * s));
    }
  return px;
}

/** A 32 bit TGA, run-length coded, its first row at the bottom as the upscaler writes them. */
function tga(px) {
  const head = Buffer.alloc(18);
  head[2] = 10;
  head.writeUInt16LE(SIZE, 12);
  head.writeUInt16LE(SIZE, 14);
  head[16] = 32;
  head[17] = 8;
  const out = [head];
  const same = (a, b) => px.readUInt32LE(a) === px.readUInt32LE(b);
  for (let row = SIZE - 1; row >= 0; row--) {
    const start = row * SIZE * 4;
    let x = 0;
    while (x < SIZE) {
      let n = 1;
      while (n < 128 && x + n < SIZE && same(start + x * 4, start + (x + n) * 4)) n++;
      if (n > 1) {
        out.push(Buffer.from([0x80 | (n - 1)]), px.subarray(start + x * 4, start + x * 4 + 4));
      } else {
        while (n < 128 && x + n < SIZE && !(x + n + 1 < SIZE && same(start + (x + n) * 4, start + (x + n + 1) * 4))) n++;
        out.push(Buffer.from([n - 1]), px.subarray(start + x * 4, start + (x + n) * 4));
      }
      x += n;
    }
  }
  return Buffer.concat(out);
}

/** The textures that have their picture without a scan, as place.mjs lists what it finds. */
export const ownArt = () => RULES.filter((r) => r.own).map(({ name }) => ({ kind: "world", name, safe: name, owner: "", source: "tools/texpack/art.mjs", width: SIZE, height: SIZE, masked: false, status: "ok" }));

/** Whether a texture name (lower case) has a picture made here, for one source of it at least. */
export const isArt = (name) => RULES.some((r) => r.name === name);

const made = new Map();

/** What stands in for a texture: `{ sha, bytes }`, the file and the sha256 of it, or null: its own upscale. */
export function artFor({ kind, safe, source }) {
  if (kind !== "world") return null;
  const rule = RULES.find((r) => r.name === safe.toLowerCase() && !r.except?.test(source));
  if (!rule) return null;
  if (!made.has(rule.art)) {
    const bytes = tga(glass(GLASS[rule.art]));
    made.set(rule.art, { sha: crypto.createHash("sha256").update(bytes).digest("hex"), bytes });
  }
  return made.get(rule.art);
}
