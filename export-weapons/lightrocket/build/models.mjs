// The light rocket launcher's v_, p_ and w_ models (weapon 41 for whoever carries the light one). The shape is shape.mjs, its pictures
// paints.mjs; the hands are The Specialists' own, each carried onto its grip (satchel/build/lib.mjs).
//   node export-weapons/lightrocket/build/models.mjs [--out <folder>] [--draft]
//
// THE v_ SEQUENCES, numbered, long and fast as v_mechrocket.mdl's   0 idle 31 (30 a second)   1 draw 31 (33)   2 shoot 31 (33)   3 shoot2 31 (33)
// 4 reload 91 (30): the empty tube is thrown away to the left, a full one comes up, is pulled open and its sight unfolds   5 stock 31 (30)
// ATTACHMENTS   0 the muzzle   1 ten units before it   2 the nozzle behind (back blast)   3 the ready lamp
// THE SKINS (v_, p_, w_)   0 neutral, 1 blue, 2 red
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url"; import { join } from "node:path";
import { K, A, pictured, dress, pngOf, turnOf, rig, bone, handsOnly, animated, GAME, HAND, donor } from "../../satchel/build/lib.mjs";
import { launcher, GRIP, MUZZLE, NOZZLE, LAMP, HINGE } from "./shape.mjs"; import { colourOf, lamp } from "./paints.mjs"; import { T, SEQ, at } from "./hold.mjs";
import { pruneVerts } from "../../smartpistol/build/smartgun.mjs";
const here = (p) => fileURLToPath(new URL(p, import.meta.url)), argv = process.argv.slice(2), draft = argv.includes("--draft");
const out = argv.includes("--out") ? argv[argv.indexOf("--out") + 1] : here("../ts/models/h9"), src = here("../source"), env = (n) => (process.env[n] ? JSON.parse(process.env[n]) : {});
mkdirSync(out, { recursive: true });
const { add, sub, mul } = K.solids, flat = { lamp }, rays = draft ? 6 : 28, facts = {}, ON = { body: "mp5", front: "car", sight: "grill" };
{
  const shape = pictured(launcher(), { size: 512, from: 12, cache: join(src, "layout_full.json"), colour: colourOf, flat, rays, reach: 3 });
  let mdl = handsOnly(pruneVerts);
  mdl = dress(mdl, shape, (q) => ON[q.on], (q, p) => mul(q.on === "sight" ? sub(p, HINGE) : p, T.scale), "lightrocket");
  mdl = K.setAttachments(mdl, [["car", MUZZLE], ["car", add(MUZZLE, [10 / T.scale, 0, 0])], ["mp5", NOZZLE], ["mp5", LAMP]].map(([b, p], i) => ({ name: `a${i}`, bone: bone(b), pos: mul(p, T.scale) })));
  mdl = animated(mdl, SEQ, A.valuesOf(rig, at({})));
  writeFileSync(join(out, "v_lightrocket.mdl"), K.setModelName(mdl, "v_lightrocket.mdl"));
  facts.v = { tris: shape.count, density: shape.density, bytes: mdl.length };
  if (!draft) writeFileSync(join(src, "lightrocket.png"), pngOf(shape.pictures[0].main));
}
{
  // the right fist is where the MP5K's pistol grip is in its p_ model: the tube's grip goes into it, the tube over the shoulder
  const P = { scale: 0.95, yaw: 2, pitch: 0, roll: 0, off: [0, -1.2, 0.3], neck: 2.8, ...env("LR_P") }, NECK = P.neck;
  const shape = pictured(launcher({ low: true, neck: NECK }), { size: 384, from: 9, cache: join(src, "layout_low.json"), colour: colourOf, flat, rays, reach: 3 });
  const pSrc = readFileSync(new URL("p_mp5k.mdl", GAME)), info = K.readMdl(pSrc), hand = info.bones.indexOf("Bip01 DX Mano"), inv = K.inverse34(K.posed(pSrc, { seq: 0, frame: 0 }).pose[hand]);
  const boxOf = (s) => { const x = K.posed(s, { seq: 0, frame: 0 }).tris.filter((t) => !K.HANDS.test(t.tex?.name ?? "")).flatMap((t) => t.c.map((c) => c.p)); return [0, 1, 2].map((a) => [Math.min(...x.map((p) => p[a])), Math.max(...x.map((p) => p[a]))]); };
  const vb = boxOf(donor), pb = boxOf(pSrc), k = (pb[0][1] - pb[0][0]) / (vb[0][1] - vb[0][0]);
  const palm = add([0, 1, 2].map((a) => (pb[a][0] + pb[a][1]) / 2 + k * (HAND.right.fist.at[a] - (vb[a][0] + vb[a][1]) / 2)), P.off), q = turnOf(P), toP = (p) => add(palm, A.qturn(q, mul(sub(p, add(GRIP.right.at, [0, 0, -NECK])), P.scale)));
  let mdl = dress(K.clearModel(pSrc, { bodypart: 0, model: 0 }), shape, () => "Bip01 DX Mano", (_, p) => K.apply34(inv, toP(p)), "lightrocket_p");
  mdl = K.setAttachments(mdl, [MUZZLE, add(MUZZLE, [10, 0, 0]), NOZZLE].map((p, i) => ({ name: `a${i}`, bone: hand, pos: K.apply34(inv, toP(p)) })));
  writeFileSync(join(out, "p_lightrocket.mdl"), K.setModelName(mdl, "p_lightrocket.mdl"));
  facts.p = { tris: shape.count, density: shape.density, bytes: mdl.length, palm };
  // on the floor: on its right side, resting on the bumper and the muzzle ring
  const wSrc = readFileSync(new URL("w_mp5k.mdl", GAME)), wInv = K.inverse34(K.posed(wSrc, { seq: 0, frame: 0 }).pose[0]), lie = A.qabout([1, 0, 0], 78 * Math.PI / 180), low = Math.min(...shape.tris.main.flatMap((x) => x.tris.flat().map((c) => A.qturn(lie, c.p)[2])));
  const w = dress(K.clearModel(wSrc, { bodypart: 0, model: 0 }), shape, () => K.readMdl(wSrc).bones[0], (_, p) => K.apply34(wInv, mul(sub(A.qturn(lie, p), [0, 0, low]), 0.95)), "lightrocket_p");
  writeFileSync(join(out, "w_lightrocket.mdl"), K.setModelName(w, "w_lightrocket.mdl"));
  facts.w = { bytes: w.length };
}
console.log(JSON.stringify(facts));
