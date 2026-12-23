// The satchel charge's v_, p_ and w_ models (weapon 51). The shape is shape.mjs, its pictures paints.mjs; the hands are The Specialists' own
// (v_mp5k.mdl: the same arms as the Glock-18's, both closed on upright bars), each carried onto its grip: the right one on the charge's, the
// left one on the detonator's, its thumb by the button.
//   node export-weapons/satchel/build/models.mjs [--out <folder>] [--draft]
//
// THE v_ SEQUENCES (30 a second)   0 idle, looping   1 draw 24 frames   2 holster   3 place 24: pushed ahead onto the wall and let go at frame 13
// (the w_ model appears there then), ends with both hands out of sight   4 fire 20: the thumb presses the button at frame 8
// and for the man whose last charge is out: 5 idle with the detonator alone   6 draw it   7 fire it
// THE SKINS (v_, p_, w_)   0 neutral, 1 blue, 2 red
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url"; import { join } from "node:path";
import { K, A, pictured, dress, pngOf, turnOf, rig, bone, handsOnly, animated, GAME } from "./lib.mjs";
import { C, D, SEQ, at, breathe } from "./hold.mjs";
import { charge, detonator, GRIP, DET, LAMP } from "./shape.mjs";
import { colourOf, lamp, counter, bars } from "./paints.mjs";
import { pruneVerts } from "../../smartpistol/build/smartgun.mjs";
const here = (p) => fileURLToPath(new URL(p, import.meta.url)), argv = process.argv.slice(2), draft = argv.includes("--draft");
const out = argv.includes("--out") ? argv[argv.indexOf("--out") + 1] : here("../ts/models/h9"), src = here("../source"), env = (n) => (process.env[n] ? JSON.parse(process.env[n]) : {});
mkdirSync(out, { recursive: true });
const { add, sub, mul } = K.solids, flat = { lamp, screen: counter, bars }, rays = draft ? 6 : 28;

// ==== first person =======================================================================================================
const facts = {};
{
  // one picture for both things: the detonator's pieces lie 100 ahead of the charge while the picture is made
  const OFF = [100, 0, 0], both = [...charge(), ...detonator().map((q) => ({ ...q, det: true, tris: q.tris.map((t) => t.map((p) => add(p, OFF))), along: q.along }))];
  const shape = pictured(both, { size: 512, from: 14, cache: join(src, "layout_v.json"), colour: colourOf, flat, rays, reach: 3 });
  let mdl = handsOnly(pruneVerts);
  mdl = dress(mdl, shape, (q) => (q.det ? "car" : "mp5"), (q, p) => (q.det ? mul(sub(p, OFF), D.scale) : mul(p, C.scale)), "satchel");
  mdl = K.setAttachments(mdl, [["mp5", mul(LAMP, C.scale)], ["mp5", [0, 0, 0]], ["car", mul(DET.lamp, D.scale)], ["car", mul(DET.button, D.scale)]].map(([b, p], i) => ({ name: `a${i}`, bone: bone(b), pos: p })));
  mdl = animated(mdl, SEQ, A.valuesOf(rig, at(breathe(0))));
  writeFileSync(join(out, "v_satchel.mdl"), K.setModelName(mdl, "v_satchel.mdl"));
  facts.v = { tris: shape.count, density: shape.density, bytes: mdl.length };
  if (!draft) writeFileSync(join(src, "satchel.png"), pngOf(shape.pictures[0].main));
}
// ==== in a player's hand, and stuck or lying ==============================================================================
{
  const low = charge({ low: true }), shape = pictured(low, { size: 384, from: 9, cache: join(src, "layout_low.json"), colour: colourOf, flat, rays, reach: 3 });
  // the right fist is where the Glock-18's grip is in its p_ model; the charge's grip goes into it, its flat back ahead
  const P = { scale: 0.95, yaw: 0, pitch: 0, roll: 0, off: [1.6, 0, 2.6], ...env("SAT_P") };
  const pSrc = readFileSync(new URL("p_glock18.mdl", GAME)), info = K.readMdl(pSrc), hand = info.bones.indexOf("Bip01 DX Mano"), got = K.posed(pSrc, { seq: 0, frame: 0 }), inv = K.inverse34(got.pose[hand]);
  const pts = got.tris.flatMap((t) => t.c.map((c) => c.p)), box = [0, 1, 2].map((a) => [Math.min(...pts.map((p) => p[a])), Math.max(...pts.map((p) => p[a]))]);
  const grip = pts.filter((p) => p[2] < box[2][0] + 0.5 * (box[2][1] - box[2][0])), palm = add([0, 1, 2].map((a) => grip.reduce((s, p) => s + p[a], 0) / grip.length), P.off);
  facts.palm = { palm, box };
  const q = turnOf(P), toP = (p) => add(palm, A.qturn(q, mul(sub(p, GRIP.at), P.scale)));
  let mdl = dress(K.clearModel(pSrc, { bodypart: 0, model: 0 }), shape, () => "Bip01 DX Mano", (_, p) => K.apply34(inv, toP(p)), "satchel_p");
  mdl = K.setAttachments(mdl, [LAMP, [0, 0, 0]].map((p, i) => ({ name: `a${i}`, bone: hand, pos: K.apply34(inv, toP(p)) })));
  writeFileSync(join(out, "p_satchel.mdl"), K.setModelName(mdl, "p_satchel.mdl"));
  facts.p = { tris: shape.count, density: shape.density, bytes: mdl.length };
  // on a surface: the flat back's middle is the origin, z away from the surface, x up along the pack (its lid towards +x), y to its left
  const wSrc = readFileSync(new URL("w_glock18.mdl", GAME)), wInv = K.inverse34(K.posed(wSrc, { seq: 0, frame: 0 }).pose[0]), toW = ([x, y, z]) => mul([z, y, -x], 0.95);
  let w = dress(K.clearModel(wSrc, { bodypart: 0, model: 0 }), shape, () => K.readMdl(wSrc).bones[0], (_, p) => K.apply34(wInv, toW(p)), "satchel_p");
  w = K.setAttachments(w, [LAMP, [0, 0, 0]].map((p, i) => ({ name: `a${i}`, bone: 0, pos: K.apply34(wInv, toW(p)) })));
  writeFileSync(join(out, "w_satchel.mdl"), K.setModelName(w, "w_satchel.mdl"));
  facts.w = { bytes: w.length };
}
console.log(JSON.stringify(facts));
