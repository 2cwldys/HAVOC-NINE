// The robot grunt's first builder (Classic's skeleton re-skinned), kept for reference since RG (2026-12-06); build.mjs uses robot_grunt.mjs.
// The robot grunt: Classic's skeleton warrior (models/monsters/skeleton.mdl, MSRevive/assets, GPLv3) re-skinned as a
// security robot of the Mars outpost. Body 4 (the plated one: visor helm, chest plate, shin guards, bare limbs) is the
// shape; the knight's sword slot (weapons group, body 36) carries a submachine gun in the left hand; every picture is
// painted again here (gunmetal, hazard yellow, a red optic). The sequences, events and bones stay as they were, so
// the script plays them as it did. TX: msscript's setmodelbody moves only items' bodies in TS (scriptcmds.cpp), so a
// monster is always drawn with body 0, which was Classic's bare skeleton wearing the blanked flat grey pictures. The
// built file keeps one submodel per bodypart (the plated robot, the gun): body 0 is the robot, and the script's
// setmodelbody 0 4 / 1 4 changes nothing (the engine refuses a submodel past the count).
import { readFileSync } from "node:fs";
import { pathToFileURL } from "node:url";
import { girth, mapPoints } from "./lib/shape.mjs";
import { ring, prism, armourTexture, addPieces } from "./lib/pieces.mjs";
import { smak, SMAK_DIR, MSR_MODELS, ramp, GUN, DARK, STEEL, HAZ, DUST, RED, lum, times, hash, stripe, seam, scratch, bake, flatTexture, clamp, mix } from "./lib/base.mjs";
const { firearm } = await import(pathToFileURL(SMAK_DIR + "/kits/firearmkit.mjs").href);

const WEAR = 40; // body 4 of the models, weapons group 4: what is painted, before the other submodels are dropped
export const BODY = 0; // the body of the built file (see onlyBody)

/** TX: each bodypart keeps only the submodel `body` shows; the bases become 1, so every body number shows it. */
function onlyBody(src, body) {
  const out = Buffer.from(src);
  const parts = smak.readMdl(src).bodyparts, at = src.readInt32LE(208); // studiohdr_t bodypartindex
  parts.forEach((bp, i) => {
    const e = at + i * 76; // mstudiobodyparts_t: name[64], nummodels, base, modelindex
    out.writeInt32LE(1, e + 64);
    out.writeInt32LE(1, e + 68);
    out.writeInt32LE(bp.models[Math.floor(body / bp.base) % bp.models.length].at, e + 72);
  });
  return out;
}
const USED = ["zombie5.bmp", "front.bmp", "helmet2.bmp", "helmetb.bmp", "shoe.bmp", "arm.bmp", "handside.bmp", "handback.bmp", "thumb.bmp"];

/** The robot's paint, one pixel: `q` is what SMAK's `paint` hands over. */
function paintRobot(q) {
  const { tex, u, v, p, n, edge, blur } = q;
  const L = clamp(lum(blur(2)) * 1.5, 0, 1); // the old picture's broad light and shade only
  const up = clamp(n[2], 0, 1), low = clamp(1 - p[2] / 12, 0, 1);
  let c;
  if (tex === "front.bmp") {
    // chest plate: gunmetal in panels, hazard chevrons on the shoulder line, a red unit badge, bare steel on worn edges
    c = ramp(GUN, 0.2 + 0.45 * L);
    const seamV = seam(u, v, 55, 61, 20, 18);
    if (seamV) c = times(c, 0.45);
    if (p[2] > 64.5 && stripe(u, v, 7)) c = ramp(HAZ, 0.35 + 0.55 * L); // the shoulder line
    else if (p[2] > 64.5) c = ramp(DARK, 0.5 + 0.3 * L);
    const badge = Math.abs(p[1] - 3.2) < 1.6 && p[2] > 58 && p[2] < 61 && p[0] > 0;
    if (badge) c = ramp(RED, 0.55 + 0.3 * L);
    if (hash(Math.floor(u / 6), Math.floor(v / 6), 5) > 0.97) c = ramp(STEEL, 0.35 + 0.3 * L); // paint chipped off
    if (scratch(u, v, 11, 0.16)) c = ramp(STEEL, 0.5);
    if (edge < 1.4) c = ramp(STEEL, 0.3 + 0.45 * L); // edge wear
    if ((u % 28 === 6 || u % 28 === 7) && (v % 30 === 4 || v % 30 === 5)) c = ramp(STEEL, 0.6); // rivets
  } else if (tex === "helmet2.bmp") {
    // the helm: a dark head with a red visor slit
    c = ramp(GUN, 0.3 + 0.5 * L);
    const slit = v >= 86 && v < 101 && u >= 6 && u < 72; // the old helm's eye slit
    if (slit) c = ramp(RED, v >= 90 && v < 97 ? 0.95 : 0.45);
    else if (hash(Math.floor(u / 5), Math.floor(v / 5), 7) > 0.97) c = ramp(HAZ, 0.6);
    if (edge < 1.2) c = ramp(STEEL, 0.2 + 0.3 * L);
    if (scratch(u, v, 3, 0.1)) c = ramp(STEEL, 0.45);
  } else if (tex === "helmetb.bmp") {
    c = ramp(GUN, 0.28 + 0.45 * L); // the helm's back and crown: a hazard band at the crown
    if (v < 18) c = stripe(u, v, 6) ? ramp(HAZ, 0.5 + 0.4 * L) : ramp(DARK, 0.4);
    if (scratch(u, v, 6, 0.12)) c = ramp(STEEL, 0.4);
  } else if (tex === "shoe.bmp") {
    // shin guards and feet: dark, dusted red from the ground up
    c = ramp(GUN, 0.16 + 0.42 * L);
    c = mix(c, ramp(DUST, 0.3 + 0.5 * L), clamp(low * 0.9, 0, 0.5));
    if (p[2] > 14 && p[2] < 16 && stripe(u, v, 5)) c = ramp(HAZ, 0.5);
    if (scratch(u, v, 8, 0.18)) c = ramp(STEEL, 0.4);
  } else if (tex === "arm.bmp" || tex === "handside.bmp" || tex === "handback.bmp" || tex === "thumb.bmp") {
    c = ramp(GUN, 0.3 + 0.5 * L); // the arm's bracer and the hand: a plain dark servo housing
    if (tex === "arm.bmp" && v % 14 < 2) c = ramp(HAZ, 0.4 + 0.4 * L);
    if (edge < 1.2) c = ramp(STEEL, 0.25 + 0.3 * L);
  } else {
    // the bare parts (ribs, spine, limb bones): the exposed endoskeleton, dark steel rods with brighter rings at the joints
    c = ramp(GUN, 0.22 + 0.6 * L);
    if (v % 20 < 2) c = times(c, 0.6);
    const eye = lum(q.orig()) > 0.35 && q.orig()[1] > q.orig()[0] + 0.1 && v < 80 && u > 190 && u < 260;
    if (eye) c = ramp(RED, 0.85); // the old picture's cyan skull eyes, now red (hidden by the helm)
  }
  return c;
}

export function build({ log = console.log } = {}) {
  const src = readFileSync(MSR_MODELS + "/monsters/skeleton.mdl");
  let base = src;
  // 1. the knight's mail skirt goes (the plaid tabard of the old picture): its island of zombie5.bmp
  const isl = smak.uvIslands(base, { seq: 0, frame: 0, body: 4 });
  const skirt = isl.list.filter((e) => e.tex === "zombie5.bmp" && e.uses.some((u) => u.body === 4) && e.bones.includes("Bip01 L Thigh") && e.bones.includes("Bip01 Pelvis") && e.box[0] > 200 && e.box[1] > 180 && e.tris === 14).map((e) => e.id);
  log("skirt islands", skirt);
  base = smak.dropTriangles(base, (t) => t.tex === "zombie5.bmp" && skirt.includes(isl.of(t)), { seq: 0, frame: 0, body: 4 }).mdl;
  // 2. the head: a flat-topped square housing in place of the pointed great-helm (bone space: x runs up, y forward is -y)
  base = mapPoints(base, (bone, p) => (bone === "Bip01 Head" ? [Math.min(p[0], 12.5), p[1] * 1.12, p[2] * 1.3] : undefined));
  // 3. mechanical bulk: armoured piston limbs, a shoulder block, a heavy pelvis (before the gun, whose mesh is on the forearm bone)
  base = girth(base, { "Pelvis": [1, 1.4, 1.5], "Clavicle": [1.2, 1.8, 2.0], "UpperArm": [1, 1.8, 1.8], "Forearm": [1, 1.5, 1.5], "Spine3": [1, 1.0, 1.15] });
  // the gun: a submachine gun in the left hand (bone 16, L Forearm), the muzzle forward and slightly down
  // 4. our own armour on the bones, so every animation keeps it attached: a hip block closing the waist, an abdomen column up
  //    to the chest plate, armoured thigh sleeves and shin sleeves (bone space: x runs down the limb; the pelvis' x runs up)
  const tris = [];
  const hipRings = [[-7, 8.5, 5.5], [-3, 9.5, 6.3], [4, 9.5, 6.3], [9, 7.5, 5.2]].map(([x, rz, ry]) => ({ x, pts: ring(ry, rz, { box: 1.6 }) }));
  tris.push(...prism("Bip01 Pelvis", hipRings, { v0: 0.2, v1: 0.5 }));
  tris.push(...prism("Bip01 Spine", [0, 4, 8].map((x, i) => ({ x: x - 1, pts: ring(4.2 + (i === 1 ? 0.5 : 0), 5.6, { box: 1.2 }) })), { v0: 0.3, v1: 0.5 }));
  for (const side of ["L", "R"]) {
    tris.push(...prism(`Bip01 ${side} Thigh`, [[0.5, 4.8], [4, 5.2], [11, 4.6], [17.5, 4.0]].map(([x, r]) => ({ x, pts: ring(r, r * 1.05, { sides: 8 }) })), { v0: 0, v1: 1 }));
    tris.push(...prism(`Bip01 ${side} Calf`, [[1, 3.8], [7, 4.2], [14, 3.6], [19, 3.2]].map(([x, r]) => ({ x, pts: ring(r, r * 1.05, { sides: 8 }) })), { v0: 0, v1: 1 }));
  }
  base = addPieces(base, { bodypart: 0, model: 4 }, tris, armourTexture("rarmor.bmp"));
  const piece = firearm({ preset: "smg", finish: "gunmetal", seed: 4, length: 30 });
  const D = [0.34, -0.94, 0], U = [0.94, 0.34, 0].map((x, i) => (i === 2 ? 0 : x));
  // barrel along D (bone space), up along Z-ish: build the frame (D, W = U x D, U) with U perpendicular to D
  const Up = [0, 0, 1], W = [D[1] * Up[2] - D[2] * Up[1], D[2] * Up[0] - D[0] * Up[2], D[0] * Up[1] - D[1] * Up[0]];
  const at = [12.5, -1.5, 0];
  const f = (g) => [D[0] * g[0] + W[0] * g[1] + Up[0] * g[2] + at[0], D[1] * g[0] + W[1] * g[1] + Up[1] * g[2] + at[1], D[2] * g[0] + W[2] * g[1] + Up[2] * g[2] + at[2]];
  const placed = { ...piece, tris: piece.tris.map((t) => t.map((c) => ({ ...c, p: f(c.p) }))) };
  const gunTex = smak.indexed(smak.shrink(piece.image, 2), "rgun.bmp");
  let mdl = smak.swapMesh(base, { bodypart: 1, body: 36, piece: placed, texture: gunTex, place: "bone", name: "skeleton.mdl" }).mdl;
  // paint what body 40 wears
  const pose = { seq: 0, frame: 0, body: WEAR };
  const passes = [paintRobot, bake(20, 0.5)];
  mdl = smak.paint(mdl, passes, { pose, only: USED }).mdl;
  // every other picture of the old model is replaced by a flat grey (none of the old art stays in the file)
  const info = smak.readMdl(mdl);
  const blank = [];
  for (const t of info.textures) {
    if (USED.includes(t.name) || t.name === "rgun.bmp" || t.name === "rarmor.bmp") continue;
    mdl = smak.replaceTexture(mdl, t.name, { ...flatTexture(t.name), flags: 0 }, { quiet: true });
    blank.push(t.name);
  }
  mdl = onlyBody(mdl, WEAR);
  return { mdl, src, blank };
}
