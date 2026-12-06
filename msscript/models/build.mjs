// Builds the item models into msscript/models/built/ (laid out as the game's models/ folder) and draws their
// previews into the folder given by --previews (default <PREVIEWS>/items, msscript/paths.mjs).
//   node build.mjs [--previews <folder>] [--only club,shortsword,...]
// Needs SMAK (SMAK_DIR) and the game's own TS models (TS_MODELS), which are read, never copied: a first-person model
// keeps TS's arms, skeleton and animations (v_katana / v_sealknife) and a third-person one the p_katana / p_sealknife
// rig; only the weapon's mesh and texture are ours (lib/weapons.mjs).
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { smak, pixelPass, shiftPiece, writePng, TS_MODELS } from "./lib/common.mjs";
import { paths } from "../paths.mjs";
import * as W from "./lib/weapons.mjs";
import * as P from "./lib/props.mjs";
import { scrub } from "./lib/scrub.mjs";
import { previewView, previewHand, previewGround } from "./lib/preview.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const OUT = join(HERE, "built/msscript");
const args = process.argv.slice(2);
const opt = (name, def) => (args.includes(name) ? args[args.indexOf(name) + 1] : def);
const PREV = opt("--previews", join(paths.PREVIEWS, "items"));
const only = opt("--only", "").split(",").filter(Boolean);
const want = (n) => !only.length || only.includes(n);
mkdirSync(OUT, { recursive: true });

const ts = (f) => readFileSync(join(TS_MODELS, f));
const save = (name, mdl) => {
  const c = smak.check(mdl, "goldsrc");
  for (const w of c.warnings) console.log(`  WARN ${name}: ${w}`);
  if (c.errors.length) throw new Error(`${name}: ${c.errors.join("; ")}`);
  writeFileSync(join(OUT, name), mdl);
  console.log(`${name}: ${mdl.length} bytes, ${c.facts[0]}`);
  return mdl;
};
const tex = (piece, name, k, seed = 1, opts = {}) => smak.indexed(pixelPass(piece.image, { k, seed, ...opts }), name);

// The first-person model: TS's v_ model with every body's weapon mesh swapped for ours. The old weapon textures
// stay in the file, unused, so they are blanked to a few bytes of flat grey (TS's blade paint is not carried)
function view(srcFile, piece, name, texName, shiftX, katana = false) {
  const src = ts(srcFile);
  const placed = shiftPiece(piece, [shiftX, 0, 0]);
  const texture = tex(placed, texName, placed.image.width > 600 ? 2 : 1, 3);
  let mdl = src;
  const bodies = smak.readMdl(src).bodyparts[0].models.length;
  for (let b = 0; b < bodies; b++) mdl = smak.swapMesh(mdl, { body: b, piece: placed, texture, place: "bone", name: srcFile }).mdl;
  const old = smak.readMdl(src).textures.map((t) => t.name).filter((n) => !/arms|hand/i.test(n));
  for (const n of old) mdl = smak.replaceTexture(mdl, n, { ...smak.textureOf(mdl, n), ...flat(null, 0x555555), name: n }, { quiet: true });
  mdl = scrub(mdl, src, { blank: old }).mdl;
  return katana ? katanaLayout(mdl) : mdl;
}

// TS plays the katana's animations by number (0 idle, 1 draw, 2..4 slashes, 5 block); the seal knife has a throw at 5
// and its block at 6. A model made on the seal knife's one-handed arms for a katana-held item gets its block at 5 too
// (the throw's place takes the block's frames and events; 6 stays a copy of the block, which nothing plays)
function katanaLayout(mdl) {
  const seqs = smak.sequences(mdl);
  const block = seqs.findIndex((x) => x.name === "block"), throwAt = seqs.findIndex((x) => x.name === "throw");
  if (block < 0 || throwAt !== 5) throw new Error("katanaLayout: the model is not the seal knife's");
  const b = seqs[block], r = smak.readSequence(mdl, block);
  mdl = smak.replaceSequence(mdl, throwAt, { frames: r.frames, fps: b.fps, loops: b.loops, activity: b.activity, actweight: b.actweight });
  return smak.setEvents(mdl, throwAt, smak.events(mdl, block));
}
// a texture's replacement: one flat colour in the size the old one had
function flat(t, grey) {
  const palette = new Uint8Array(768); palette.fill(0); palette.set([grey >> 16, (grey >> 8) & 255, grey & 255], 0);
  return { width: 8, height: 8, pixels: new Uint8Array(64), palette, flags: 0 };
}

// The third-person model: TS's p_ model (the weapon on the player's hand bone) with its one mesh swapped for ours.
function held(srcFile, piece, texName, k) {
  const src = ts(srcFile);
  const texture = tex(piece, texName, k, 5);
  let mdl = smak.swapMesh(src, { body: 0, piece, texture, place: "fit", size: "own", name: srcFile }).mdl;
  const old = smak.readMdl(src).textures.map((t) => t.name);
  for (const n of old) mdl = smak.replaceTexture(mdl, n, { ...smak.textureOf(mdl, n), ...flat(null, 0x555555), name: n }, { quiet: true });
  return scrub(mdl, src, { blank: old }).mdl;
}

const jobs = {
  baton: { piece: W.baton, v: ["v_sealknife.mdl", -4.8], p: ["p_katana.mdl", "Bip01 DX Mano"], pk: 2, idle: "katana_idle", katana: true },
  machete: { piece: W.machete, v: ["v_sealknife.mdl", -4.8], p: ["p_katana.mdl", "Bip01 DX Mano"], pk: 4, idle: "katana_idle", katana: true },
  combatknife: { piece: W.combatKnife, v: ["v_sealknife.mdl", -4.7], p: ["p_sealknife.mdl", "Bip01 SX Mano"], pk: 4, idle: "knife_idle" },
};
const made = {};
for (const [item, job] of Object.entries(jobs)) {
  if (!want(item)) continue;
  const piece = job.piece();
  made[item] = {};
  made[item].v = save(`v_${item}.mdl`, view(job.v[0], piece, `v_${item}`, `${item}_v.bmp`, job.v[1], job.katana));
  previewView(made[item].v, join(PREV, `${item}_view.png`));
  made[item].p = save(`p_${item}.mdl`, held(job.p[0], piece, `${item}_p.bmp`, job.pk));
  previewHand(made[item].p, join(PREV, `${item}_hand.png`), job.idle);
}
// The ground models
const groundTiles = [];
const ground = {
  baton: P.groundBaton, machete: P.groundMachete, combatknife: P.groundKnife, platecarrier: P.plateCarrier, stim: P.stimInjector,
  medkit: P.medkit, traumakit: P.traumaKit, ration: P.rationBar, canteen: P.canteen, beercan: P.beerCan, bypass: P.bypassTool, thermalcell: P.thermalCell,
};
for (const [item, make] of Object.entries(ground)) {
  if (!want("ground") && !want(item)) continue;
  const m = save(`w_${item}.mdl`, make());
  previewGround(m, join(PREV, `${item}_ground.png`));
  groundTiles.push([item, smak.render(m, { view: "orbit", seq: 0, frame: 0, yaw: 35, pitch: 28, width: 300, height: 240 })]);
}
if (groundTiles.length > 1) writePng(join(PREV, "ground_all.png"), smak.tile(groundTiles.map((x) => x[1]), 5, groundTiles.map((x) => x[0])));
export { made, OUT, PREV };
