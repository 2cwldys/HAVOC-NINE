// The damaged looks of the three mechs: two more skin families on each model, painted over its own
// pictures, so the game shows a hurt mech by its skin number alone (pev->skin; ARP_H9Mech.sma and
// ts_mechwarrior.sma set it from the mech's health):
//
//     skin 0   whole, the model as it was
//     skin 1   damaged: scraped to bare metal, dented, pitted by bullets, scorched in patches
//     skin 2   wrecked: all of skin 1 and more of it, burnt panels, plates torn open on the wiring
//              behind them, fluid run down from the tears, some lamps dead
//
//     node make-mech-damage.mjs [mech_msr_bot mech_ins_bot mech_bm_bot]
//         reads   ../H9XASH/ts/models/player/<name>/<name>.mdl
//         writes  ../export-mdl/<name>/<name>.mdl, and its pictures beside it in ../export-mdl
//
// Install by copying the written .mdl over the one it was read from. Read again, a model that has
// the damaged families already is first cut back to its first family (their textures are the last
// in its table and the last bytes of the file), so running this twice paints the same and the file
// does not grow.
//
// ONLY THE PICTURES CHANGE. Each damaged family is the first one with ed209_sheet0.bmp and
// mechgear.bmp swapped for painted copies of the same size (<name>_d1.bmp, <name>_d2.bmp) on the
// same corners: no mesh, bone, animation, event, hit box or attachment is touched. The two unused
// textures (trench.bmp, DM_Face.bmp, which wear no triangles) are shared by every family.
//
// THE PAINT IS BY PLACE ON THE BODY, as the liveries' wear is (make-mech-msr.mjs): every mark is a
// function of the point in model space in the idle pose, so a scorch or a tear runs on across a
// seam and lies on the machine rather than on the picture. Skin 2's marks are skin 1's with lower
// thresholds, from the same noise, so the damage grows where it already was and nothing moves.
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { K, W, checked, clamp, POSE } from "./lib.mjs";

const GAME = join(process.cwd(), "..", "H9XASH", "ts", "models", "player");
const OUT = join(process.cwd(), "..", "export-mdl");
const PAINTED = ["ed209_sheet0.bmp", "mechgear.bmp"];
const STEPS = 2;

// What each mech's bare metal and its own wire look like: the colour its plates show where the
// paint is gone, and the one wire of its side's colour in a torn bundle.
const STYLE = {
  mech_msr_bot: { bare: [0.70, 0.74, 0.80], wire: [0.20, 0.50, 1.00] },
  mech_ins_bot: { bare: [0.62, 0.61, 0.56], wire: [0.30, 0.62, 0.22] },
  mech_bm_bot: { bare: [0.66, 0.68, 0.72], wire: [0.78, 0.78, 0.80] },
};

const SOOT = [0.045, 0.042, 0.040];
const HEAT = [0.30, 0.19, 0.11];        // the straw-brown of steel burnt round a scorch
const CAVITY = [0.035, 0.035, 0.045];
const FLUID = [0.06, 0.05, 0.03];
const WIRES = [[0.78, 0.12, 0.08], [0.86, 0.70, 0.12], [0.74, 0.44, 0.20], [0.10, 0.10, 0.10], null];

// how much of each mark there is: skin 1, then skin 2. A threshold on noise: the lower, the more.
const LEVEL = [
  { scorch: 0.60, scrape: 0.51, dent: 0.22, tear: 1.00, lamps: 0.0, grime: 0.08 },
  { scorch: 0.545, scrape: 0.46, dent: 0.38, tear: 0.62, lamps: 0.55, grime: 0.18 },
];

const lum = (c) => 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2];
const r3 = (x, y, z, s) => W.rand(x + z * 17.13, y - z * 9.71, s);

// The nearest of the dents on a grid of cells `size` units a side, one in each cell that `chance`
// lets have one: its distance from the point as a share of its radius, and a number of its own.
function dentAt(p, size, chance, seed) {
  const c = p.map((v) => Math.floor(v / size));
  let best = { d: Infinity, id: 0, off: [0, 0, 0] };
  for (let i = -1; i <= 1; i++)
    for (let j = -1; j <= 1; j++)
      for (let k = -1; k <= 1; k++) {
        const x = c[0] + i, y = c[1] + j, z = c[2] + k;
        const id = r3(x, y, z, seed);
        if (id > chance) continue;
        const m = [
          (x + r3(x, y, z, seed + 1)) * size,
          (y + r3(x, y, z, seed + 2)) * size,
          (z + r3(x, y, z, seed + 3)) * size,
        ];
        const radius = size * (0.10 + 0.12 * r3(x, y, z, seed + 4));
        const off = [p[0] - m[0], p[1] - m[1], p[2] - m[2]];
        const d = Math.hypot(...off) / radius;
        if (d < best.d) best = { d, id, off };
      }
  return best;
}

function damage(style, L) {
  return ({ p, n, rgb }) => {
    let c = rgb;
    const was = lum(c);
    const sat = Math.max(...c) - Math.min(...c);

    // grime over everything, heavier low on the legs
    const low = clamp((8 - p[2]) / 40);
    c = W.mix(c, W.times(c, 0.55), L.grime * (0.5 + low) * W.fbm3(p, 0.15, 41));

    // scrapes: long thin strokes to bare metal, in patches, each patch running its own way
    const patch = W.fbm3(p, 0.11, 7);
    if (patch > L.scrape) {
      const a = W.fbm3(p, 0.03, 9) * Math.PI * 4;
      const along = p[0] * Math.cos(a) + p[1] * Math.sin(a) + p[2] * 0.55 * Math.sin(2 * a);
      const f = along * 1.9 + W.fbm3(p, 0.5, 11) * 2.5;
      const line = Math.floor(f);
      const t = f - line;
      const keep = W.rand(line, Math.floor(along * 0.15), 13) < 0.45;
      const strength = clamp((patch - L.scrape) * 14);
      if (keep && t < 0.22) c = W.mix(c, W.times(style.bare, 0.8 + 0.35 * W.rand(line, 3, 17)), strength * (1 - t / 0.22) * 0.9);
      else if (keep && t < 0.3) c = W.mix(c, W.times(c, 0.45), strength * 0.6);
    }

    // scorches: soot in the middle, burnt brown at the rim
    const burn = W.fbm3(p, 0.075, 23);
    if (burn > L.scorch - 0.05) {
      const s = clamp((burn - (L.scorch - 0.05)) / 0.05);
      const rim = Math.min(s, 1 - clamp((burn - L.scorch) / 0.05));
      c = W.mix(c, W.mix(c, HEAT, 0.5 + 0.3 * lum(c)), rim * 0.65);
      if (burn > L.scorch) {
        const core = clamp((burn - L.scorch) / 0.06);
        c = W.mix(c, W.times(SOOT, 0.8 + 0.6 * W.fbm3(p, 0.9, 27)), 0.55 + 0.4 * core);
      }
    }

    // dents and bullet strikes: a dark pit, a bright ring of metal knocked bare round it, and the
    // dish of the dent lit from above and shaded below
    const dent = dentAt(p, 6.5, L.dent, 31);
    if (dent.d < 2.2) {
      const up = -dent.off[2] / (Math.hypot(...dent.off) + 1e-6);
      if (dent.d < 0.45) c = W.mix(W.times(SOOT, 1.5), c, dent.d / 0.45 * 0.3);
      else if (dent.d < 0.8) c = W.mix(c, style.bare, 0.75 * (1 - (dent.d - 0.45) / 0.35));
      else c = W.times(c, 1 + 0.35 * up * (1 - (dent.d - 0.8) / 1.4));
    }

    // dead lamps: a share of what glows goes dark and cracked
    if (L.lamps > 0 && sat > 0.3 && Math.max(...c) > 0.45 && W.fbm3(p, 0.08, 61) > L.lamps)
      c = W.mix(W.times(c, 0.18), SOOT, 0.3 + 0.4 * W.rand(Math.floor(p[0] * 3), Math.floor(p[2] * 3), 63));

    // torn plates: a ragged hole, its torn edge bright, the wiring behind it, the fluid run below
    const tear = W.fbm3(p, 0.10, 43) + 0.05 * (W.fbm3(p, 0.8, 47) - 0.5);
    if (L.tear < 1) {
      // fluid from a tear above runs down
      let run = 0;
      for (let dz = 1.5; dz <= 9; dz += 1.5) {
        const above = W.fbm3([p[0], p[1], p[2] + dz], 0.10, 43);
        if (above > L.tear) run = Math.max(run, 1 - dz / 10);
      }
      const streak = clamp((W.fbm(p[0] * 0.9 + p[1] * 0.9, p[2] * 0.08, 53, 3) - 0.45) * 5);
      if (run > 0 && tear < L.tear - 0.012) c = W.mix(c, FLUID, run * streak * 0.8);

      if (tear > L.tear - 0.03 && tear <= L.tear - 0.012) c = W.mix(c, W.times(SOOT, 1.2), 0.55);
      else if (tear > L.tear - 0.012 && tear <= L.tear) c = W.mix(c, style.bare, 0.85);
      else if (tear > L.tear) {
        const flat = Math.abs(n[2]) > 0.7;
        const w = (flat ? p[0] : p[2]) * 2.2 + W.fbm3(p, 0.35, 49) * 2.4;
        const band = Math.floor(w);
        const t = w - band;
        const pick = WIRES.map((x) => x ?? style.wire)[Math.floor(W.rand(band, 5, 51) * WIRES.length)];
        const deep = clamp((tear - L.tear) / 0.04);
        // a wire is a round thing in the dark: lit along its middle, sooted and dim at its sides
        if (t < 0.25 || W.rand(band, 7, 57) < 0.3) c = W.times(CAVITY, 1 - 0.4 * deep);
        else {
          const round = 1 - (2 * ((t - 0.25) / 0.75) - 1) ** 2;
          c = W.times(W.mix(pick, [0.3, 0.3, 0.3], 0.3), 0.25 + 0.6 * round);
        }
      }
    }

    return c.map((v) => clamp(v));
  };
}

// A model read again after an earlier run: only its first family, and only the textures before the
// painted ones, which are the last bytes of the file (a model laid out for the engine ends in its
// textures, in the table's order).
function undamaged(src) {
  if (K.skinFamilies(src).length < 2) return src;
  const info = K.readMdl(src);
  const keep = info.textures.findIndex((t) => /_d\d\.bmp$/i.test(t.name));
  if (keep < 0) throw new Error("several skin families, none of them painted here: not a model this script made");
  if (K.skinFamilies(src)[0].some((t) => t >= keep)) throw new Error("the first family wears a damaged texture");
  const last = info.textures[keep - 1];
  const out = Buffer.from(src.subarray(0, last.index + last.width * last.height + 768));
  out.writeInt32LE(keep, 180);
  out.writeInt32LE(1, 196);
  out.writeInt32LE(out.length, 72);
  if (!K.isEngineLayout(out)) throw new Error("cut back, the model is not laid out for the engine");
  return out;
}

// The model with one more skin family for each step: the first family with each painted texture's
// references pointing at its copy for that step.
function withFamilies(src, steps) {
  const info = K.readMdl(src);
  const first = K.skinFamilies(src)[0];
  const count = src.readInt32LE(180), table = src.readInt32LE(184);
  const parts = [src];
  let size = src.length;
  const add = (buf) => {
    const pad = (4 - (size % 4)) % 4;
    if (pad) parts.push(Buffer.alloc(pad));
    size += pad;
    const at = size;
    parts.push(buf);
    size += buf.length;
    return at;
  };
  const entries = [Buffer.from(src.subarray(table, table + count * 80))];
  const families = [first];
  let next = count;
  for (const step of steps) {
    const family = first.slice();
    for (const [name, tex] of Object.entries(step)) {
      const was = info.textures.findIndex((t) => t.name === name);
      const entry = Buffer.alloc(80);
      entry.write(tex.name, 0, 63, "latin1");
      entry.writeInt32LE(info.textures[was].flags, 64);
      entry.writeInt32LE(tex.width, 68);
      entry.writeInt32LE(tex.height, 72);
      entry.writeInt32LE(add(Buffer.concat([Buffer.from(tex.pixels), Buffer.from(tex.palette)])), 76);
      entries.push(entry);
      first.forEach((t, ref) => { if (t === was) family[ref] = next; });
      next++;
    }
    families.push(family);
  }
  const tableAt = add(Buffer.concat(entries));
  const skins = Buffer.alloc(families.length * first.length * 2);
  families.forEach((f, i) => f.forEach((t, ref) => skins.writeInt16LE(t, (i * first.length + ref) * 2)));
  const skinAt = add(skins);
  const out = Buffer.concat(parts, size);
  out.writeInt32LE(next, 180);
  out.writeInt32LE(tableAt, 184);
  out.writeInt32LE(families.length, 196);
  out.writeInt32LE(skinAt, 200);
  out.writeInt32LE(out.length, 72);
  return K.engineLayout(out);
}

const names = process.argv.slice(2).length ? process.argv.slice(2) : Object.keys(STYLE);
for (const name of names) {
  const style = STYLE[name];
  if (!style) throw new Error(`no style for ${name}: one of ${Object.keys(STYLE).join(", ")}`);
  const src = undamaged(readFileSync(join(GAME, name, name + ".mdl")));

  const steps = [];
  for (let s = 0; s < STEPS; s++) {
    const { mdl: painted } = K.paint(src, damage(style, LEVEL[s]), { pose: POSE, only: PAINTED, soft: 2 });
    const step = {};
    for (const t of PAINTED) step[t] = { ...K.textureOf(painted, t), name: t.replace(/\.bmp$/i, `_d${s + 1}.bmp`) };
    steps.push(step);
  }
  const out = withFamilies(src, steps);
  console.log(`${name}: skin families ${JSON.stringify(K.skinFamilies(out))}`);

  mkdirSync(join(OUT, name), { recursive: true });
  writeFileSync(join(OUT, name, name + ".mdl"), checked(name, out));
  console.log(`  wrote export-mdl/${name}/${name}.mdl`);

  const put = (f, img) => { writeFileSync(join(OUT, f), K.png(img.width, img.height, img.rgba)); console.log(`  wrote export-mdl/${f}`); };
  const rows = [0, 1, 2].map((skin) => K.lineup([[`${name} skin ${skin}`, out]], { ...POSE, skin, yaws: [25, 150, 215], zoom: 1.4, width: 300, cols: 3 }));
  const w = rows[0].width, h = rows[0].height;
  const rgba = new Uint8Array(w * h * 3 * 4);
  rows.forEach((r, i) => rgba.set(r.rgba, i * w * h * 4));
  put(`${name}_damage.png`, { width: w, height: h * 3, rgba });
  for (let s = 1; s <= STEPS; s++) {
    const tx = K.textureOf(out, `ed209_sheet0_d${s}.bmp`);
    put(`${name}_damage_texture_d${s}.png`, { width: tx.width, height: tx.height, rgba: K.rgbaOf(tx) });
  }
}
