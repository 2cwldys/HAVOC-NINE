// The strike's boss, the heavy work mech (msscript/design/strike-mars.md): a re-skin of Classic's Iron Guardian
// (MSRevive assets, GPLv3: models/monsters/guardian.mdl), its bones, animations and events kept.
//   node build.mjs [--previews <folder>]        (default <PREVIEWS>/boss_mech, msscript/paths.mjs)
// What changes:
//   - the sculpted body is pulled in under armour of our own (shell.mjs, on EN's pieces): a flat box over the chest and
//     back, a cab for a head, flat slabs over the pauldrons, boxy housings on the thighs and shins, a block on the hips.
//     The guardian's points under them are shrunk towards their bones and its spikes folded away (EN's shape.mjs), so
//     nothing organic pokes through;
//   - the picture (c_golem_iron.bmp) repainted from its own broad light only (blurred: none of its pattern stays): the
//     upper arms yellow, the frame and joints grey (grey housings on the forearms too), edges worn to steel, red dust low down;
//   - a bodypart "gear" (always drawn): a rotary gun on each forearm (dark housing, long barrels, a muzzle ring) and a
//     rocket pod on the right pauldron's slab, hung on the bones that carry them;
//   - one animation added after the 15 it had (none moved): 15 "aim", the end of "draw" held, the right arm forward.
// Every picture is baked pixel paint, 8-bit; every mark is placed by hand or by the old picture's light, none by noise.
// Needs SMAK (SMAK_DIR, default the repository's SMAK submodule) and Classic's model (MSC_MODELS): msscript/paths.mjs.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
import { paths } from "../../../paths.mjs";
const SMAK_DIR = paths.SMAK_DIR;
const MSC_MODELS = paths.MSC_MODELS;
const smak = await import(pathToFileURL(SMAK_DIR + "/src/index.mjs").href);
const { workshop: W } = smak;
const { makeGear } = await import(pathToFileURL(join(HERE, "gear.mjs")).href);
const { makeShell } = await import(pathToFileURL(join(HERE, "shell.mjs")).href);
const { girth } = await import(pathToFileURL(join(HERE, "../lib/shape.mjs")).href);
const args = process.argv.slice(2);
const PREV = args.includes("--previews") ? args[args.indexOf("--previews") + 1] : join(paths.PREVIEWS, "boss_mech");
mkdirSync(PREV, { recursive: true });

const src = readFileSync(join(MSC_MODELS, "monsters/guardian.mdl"));
const TEX = "c_golem_iron.bmp";
const POSE = { seq: "idle", frame: 0 };

// --- 1. the body pulled in under the shells (the guardian's bone space: a limb's y runs along it, the torso's y up) ---
// The spikes fold into their bones; the covered parts shrink across, so that the shells (sized to what is left) hold them
const SHRINK = {
  "spike": 0.02,
  "torso": [0.8, 0.9, 0.78],
  "sternum": [0.75, 0.8, 0.5],
  "_head": 0.78,
  "thigh": [0.82, 1, 0.82],
  "calf": [0.8, 1, 0.8],
  "Hips": [0.9, 0.9, 0.9],
  "shouldercover": [1, 0.6, 0.8],
  "forearm": [0.72, 1, 0.72],
};
let base = girth(src, SHRINK);

// --- 2. the colours ------------------------------------------------------------------------------------------------
const hex = (h) => [((h >> 16) & 255) / 255, ((h >> 8) & 255) / 255, (h & 255) / 255];
function ramp(stops, t) {
  if (t <= stops[0][0]) return stops[0][1];
  for (let i = 1; i < stops.length; i++)
    if (t <= stops[i][0]) return W.mix(stops[i - 1][1], stops[i][1], (t - stops[i - 1][0]) / (stops[i][0] - stops[i - 1][0]));
  return stops.at(-1)[1];
}
const lum = (c) => 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2];
const clamp = (v, a, b) => Math.min(b, Math.max(a, v));
const YELLOW = [[0, hex(0x3a2e0a)], [0.3, hex(0x7a6014)], [0.55, hex(0xb48c18)], [0.75, hex(0xd8aa24)], [1, hex(0xecc650)]];
const FRAME = [[0, hex(0x141516)], [0.3, hex(0x2a2c2e)], [0.6, hex(0x45484a)], [0.85, hex(0x66696a)], [1, hex(0x8e908e)]];
const STEEL = hex(0x9a9a94);
const DUST = hex(0x8a3f22), DUST_LIGHT = hex(0xb4623a);
// What stays yellow outside the shells: the upper arms (the pauldrons' undersides and the arms' plates)
const YELLOW_BONES = /bicep/i;
const cell = (x, y, seed) => {
  let h = (Math.imul(x | 0, 374761393) + Math.imul(y | 0, 668265263) + Math.imul(seed | 0, 2246822519)) | 0;
  h = Math.imul(h ^ (h >>> 13), 1274126177);
  return ((h ^ (h >>> 16)) >>> 0) / 4294967295;
};
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];

const pass = (fn, o = {}) => ({ fn, ...o });
let mdl = smak.paint(base, [
  // the ground: each part's colour from the old picture's broad light only (blurred far: its pattern and its
  // filigree go), pressed into a narrow range so the parts read flat
  pass(({ bone, blur }) => {
    const l = clamp(lum(blur(6, { orig: true })) * 1.6, 0, 1);
    return YELLOW_BONES.test(bone) ? ramp(YELLOW, 0.58 + l * 0.32) : ramp(FRAME, 0.25 + l * 0.55);
  }),
  // wear on the edges only: steel chips where a picture island ends, placed by cell
  pass(({ edge, u, v }) => (edge < 1.5 && cell(u >> 1, v >> 1, 9) > 0.7 ? STEEL : undefined)),
  // red dust: on the feet and ankles, thinning up the legs, and on what faces up low down
  pass(({ p, n, rgb, u, v }) => {
    const low = clamp((45 - p[2]) / 40, 0, 1);
    const k = Math.min(0.7, low * 0.6 + Math.max(0, n[2]) * 0.3 * low);
    if (k < 0.05 || cell(u >> 1, v >> 1, 21) > 0.88) return undefined;
    return W.mix(rgb, cell(u >> 2, v >> 2, 5) > 0.5 ? DUST : DUST_LIGHT, k);
  }),
  // baked: each channel cut to 20 levels through a 4x4 ordered dither
  pass(({ rgb, u, v }) => {
    const d = (BAYER[(v & 3) * 4 + (u & 3)] + 0.5) / 16 - 0.5;
    return rgb.map((c) => clamp(Math.round(clamp(c, 0, 1) * 19 + d * 0.5) / 19, 0, 1));
  }),
], { pose: POSE, only: [TEX] }).mdl;
// the sword's picture (the weapon bodypart, which the boss never shows) goes flat grey: none of the old art kept unused
{
  const sw = smak.readMdl(mdl).textures.find((t) => t.name !== TEX);
  if (sw) {
    const palette = new Uint8Array(768); palette.set([0x33, 0x33, 0x33]);
    mdl = smak.replaceTexture(mdl, sw.name, { name: sw.name, width: 8, height: 8, pixels: new Uint8Array(64), palette, flags: 0 }, { quiet: true });
  }
}

// --- 3. the shells, then the gear (the pod stands on the right pauldron's slab) --------------------------------------
const shell = makeShell(smak, mdl, POSE);
mdl = smak.addBodypart(mdl, "shell");
{
  const part = smak.readMdl(mdl).bodyparts.length - 1;
  const r = smak.putBody(mdl, { bodypart: part, body: 0, tris: shell.tris, texture: shell.texture, bone: shell.tris[0][0].bone, pose: POSE, smooth: 30, quiet: true });
  mdl = r.mdl;
  for (const w of r.warnings) console.log("  putBody shell:", w);
  writeFileSync(join(PREV, "_shell_texture.png"), smak.png(512, 512, smak.rgbaOf(shell.texture)));
}
const gear = makeGear(smak, base, POSE, { podAt: shell.tops.paulR });
mdl = smak.addBodypart(mdl, "gear");
{
  const part = smak.readMdl(mdl).bodyparts.length - 1;
  const r = smak.putBody(mdl, { bodypart: part, body: 0, tris: gear.tris, texture: gear.texture, bone: gear.tris[0][0].bone, pose: POSE, quiet: true });
  mdl = r.mdl;
  for (const w of r.warnings) console.log("  putBody gear:", w);
  writeFileSync(join(PREV, "_gear_texture.png"), smak.png(256, 256, smak.rgbaOf(gear.texture)));
}
console.log("pod on the slab at", shell.tops.paulR.map((v) => v.toFixed(1)).join(" "));

// the held aim: the end of "draw" (the right arm forward), looped
mdl = smak.addSequenceFrom(mdl, { from: "draw", frames: "27,28,29,29,28,27", name: "aim", fps: 6, loops: true });

// TX: every pixel no triangle wears takes the colour of the nearest worn one (MN's fillUnworn, ../lib/base.mjs), so the
// guardian's old picture around the islands does not bleed into their edges at the game's resampled and mip sizes
{
  const { fillUnworn } = await import(pathToFileURL(join(HERE, "../lib/base.mjs")).href);
  const fill = fillUnworn(mdl, { pose: { ...POSE, body: 0 }, skip: ["W_metal_tex.bmp"] });
  console.log("unworn pixels filled", JSON.stringify(fill.filled));
  mdl = fill.mdl;
}

const c = smak.check(mdl, "goldsrc", { source: src });
for (const w of c.warnings) console.log("WARN", w);
if (c.errors.length) throw new Error(c.errors.join("; "));
const OUT = join(HERE, "boss_mech.mdl");
writeFileSync(OUT, mdl);
console.log(`boss_mech.mdl: ${mdl.length} bytes; ${c.facts?.[0] ?? ""}`);

// previews: the sheet, and each animation the script plays
const save = (name, img) => writeFileSync(join(PREV, name), smak.png(img.width, img.height, img.rgba));
save("sheet_idle.png", smak.sheet(mdl, { seq: "idle", size: 384 }));
save("orig_sheet_idle.png", smak.sheet(src, { seq: "idle", size: 384 }));
for (const seq of ["walk", "run", "aim", "draw", "stomp", "smash", "rawr", "die"])
  save(`strip_${seq}.png`, smak.strip(mdl, { seq, count: 8, cols: 4, width: 300, height: 300 }));
