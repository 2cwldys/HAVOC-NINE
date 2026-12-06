// The robot grunt (RG, 2026-12-06): our own robot of the figures research, made on The Specialists' player skeleton
// (msr-web figures/, experiment E1g: msrdroid_bot, built by figures/lab/e1g-ts.mjs --livery msr into
// build/figures/ts/models/player/msrdroid_bot/msrdroid_bot.mdl; all our own code and paint), made into a monster
// of the Mars outpost that holds and fires its gun as a TS player does.
//   - the robot's pieces, bones, hit boxes and attachments are E1g's as built (TS merc's 40-bone skeleton)
//   - the livery: E1g's baked pixel paint recoloured per pixel (olive grey to dark gunmetal, the blue accents to
//     hazard stripes, the white head and chest marks to hazard yellow, the visor to a red optic)
//   - the gun: our own submachine gun (SMAK's firearmkit), a rigid piece on the right hand bone (Bip01 DX Mano)
//     placed where TS's own p_ weapon models put theirs (p_ump.mdl's mesh in the hand's space was the reference:
//     barrel along the hand's +x, up along +z, the forend under the left hand of TS's two-handed aim); no TS
//     weapon mesh is copied
//   - the animations: the monster script asks for Classic's skeleton's names (skeleton_base and skeleton.script):
//     idle1, walk, attack1, llflinch, dieheadshot, dieheadshot2, diesimple, diebackward, dieforward,
//     dead_on_stomach, getup. Each is made here from TS merc's animations (TS's two-blend aims taken at their
//     middle, level; TS player legs under the two-handed aim for the walk, as TS's own player drawing does);
//     TS's 171 player animations are not kept (a monster asks by name and never for them)
//   - a TS player model stands about its middle (its feet at -36); a monster stands on its origin: every
//     animation is lifted by LIFT
//   - TS's four spine controllers are dropped: a monster sends controller 0, which would twist each spine bone
//     to its -30 degree end
// The robot's E1g input is vendored as robot_grunt_src/msrdroid_bot.mdl (its ORIGIN.txt says where it was made); it is read
// and never written; override its place with RG_DROID.
import { readFileSync } from "node:fs";
import { pathToFileURL, fileURLToPath } from "node:url";
import { smak, SMAK_DIR, ramp, GUN, DARK, STEEL, HAZ, RED, lum, clamp } from "./lib/base.mjs";
const { firearm } = await import(pathToFileURL(SMAK_DIR + "/kits/firearmkit.mjs").href);

export const DROID = process.env.RG_DROID ?? fileURLToPath(new URL("robot_grunt_src/msrdroid_bot.mdl", import.meta.url));
export const BODY = 0;
export const LIFT = 36; // TS's player hull is 72 high about the origin
const TORSO = 8; // Bip01 Dorso: bones before it are the root, the pelvis and the legs (TS's gait bones)
const HAND_R = "Bip01 DX Mano";
// studiohdr_t
const H = { eyeposition: 76, min: 88, max: 100, bbmin: 112, bbmax: 124, numseq: 164, seqindex: 168 };
const SEQ_SIZE = 176;

// ---- the frames ----
const wrap = (d) => d - 2 * Math.PI * Math.round(d / (2 * Math.PI));
/** Two bone-value lists mixed (angles the short way round). */
const mixValues = (a, b, k) => a.map((v, i) => v.map((x, j) => (j < 3 ? x + (b[i][j] - x) * k : x + wrap(b[i][j] - x) * k)));
/** An animation's frames, a two-blend one taken at `k` between its blends (0.5: TS's aims level). */
function framesOf(mdl, name, k = 0.5) {
  const a = smak.readSequence(mdl, name, 0);
  if (a.blends < 2) return a.frames;
  const b = smak.readSequence(mdl, name, 1).frames;
  return a.frames.map((f, i) => mixValues(f, b[i], k));
}
/** The legs and root of one animation under the torso and arms of another (frame by frame, the torso looping). */
const underTorso = (legs, torso) => legs.map((f, i) => f.map((v, b) => (b < TORSO ? v : torso[i % torso.length][b])));
const lifted = (frames) => frames.map((f) => f.map((v, b) => (b === 0 ? [v[0], v[1], v[2] + LIFT, v[3], v[4], v[5]] : v)));
/** `base`'s pose with what `from` does between its frames a and b added on the torso bones, by weights. */
function stagger(base, from, a, b, weights) {
  return weights.map((w, i) => base[i % base.length].map((v, bone) => {
    if (bone < 1 || bone > 13) return v; // the pelvis, the spine, the neck and the head take the blow
    const d = from[b][bone];
    return v.map((x, j) => (j < 3 ? x : x + wrap(d[j] - from[a][bone][j]) * w));
  }));
}
/** `frames` eased in from `pose` over its first `n` frames (TS's falls start from its standing pose, not from the hold). */
const easedFrom = (pose, frames, n = 6) => frames.map((f, i) => (i >= n ? f : mixValues(pose, f, i / n)));
/** Frames at which a foot bone is lowest in its stride (for step sounds). */
function footfalls(mdl, frames, bone) {
  const parents = smak.boneParents(mdl);
  const zs = frames.map((f) => smak.poseOfValues(f, parents)[bone][2][3]);
  return zs.map((z, i) => i).filter((i) => zs[i] <= zs[(i + zs.length - 1) % zs.length] && zs[i] < zs[(i + 1) % zs.length] && zs[i] < Math.min(...zs) + 3);
}
/** The first frame from which the root stays within 3 units of its last height (the body is down). */
function landing(frames) {
  const end = frames.at(-1)[0][2];
  let i = frames.length - 1;
  while (i > 0 && Math.abs(frames[i - 1][0][2] - end) < 3) i--;
  return Math.min(i + 1, frames.length - 1);
}

// ---- the livery ----
/** E1g's paint recoloured: olive grey to gunmetal, blue to hazard stripes (red at the visor), white to hazard yellow. */
function livery(tex) {
  const { width: W, height: Hh, pixels, palette } = tex;
  const col = (i) => [palette[pixels[i] * 3] / 255, palette[pixels[i] * 3 + 1] / 255, palette[pixels[i] * 3 + 2] / 255];
  const kind = new Uint8Array(W * Hh); // 0 body, 1 accent (blue), 2 light (white)
  for (let i = 0; i < W * Hh; i++) {
    const c = col(i), L = lum(c), sat = Math.max(...c) - Math.min(...c);
    kind[i] = c[2] > c[0] + 0.08 && c[2] > c[1] + 0.04 ? 1 : L > 0.6 && sat < 0.12 ? 2 : 0;
  }
  const nearLight = (x, y) => {
    for (let dy = -3; dy <= 3; dy++) for (let dx = -3; dx <= 3; dx++) {
      const X = x + dx, Y = y + dy;
      if (X >= 0 && Y >= 0 && X < W && Y < Hh && kind[Y * W + X] === 2) return true;
    }
    return false;
  };
  const rgb = new Uint8Array(W * Hh * 3);
  for (let y = 0; y < Hh; y++) for (let x = 0; x < W; x++) {
    const i = y * W + x, c0 = col(i), L = lum(c0);
    let c;
    if (kind[i] === 1) c = nearLight(x, y) ? ramp(RED, 0.45 + 0.6 * L) : ((x + y) >> 2) & 1 ? ramp(HAZ, 0.35 + 0.8 * L) : ramp(DARK, 0.25 + 0.6 * L);
    else if (kind[i] === 2) c = ramp(HAZ, clamp(0.15 + 0.85 * L, 0, 1));
    else c = ramp(GUN, clamp(0.14 + 1.25 * L, 0, 1));
    rgb.set(c.map((v) => Math.round(v * 255)), i * 3);
  }
  return smak.indexed({ width: W, height: Hh, rgb }, tex.name);
}

// ---- the gun ----
/** Our submachine gun in the right hand's space, where TS's p_ models lie (see the header). */
export function gun() {
  const piece = firearm({ preset: "smg", finish: "black", seed: 7, length: 29 });
  // the kit's origin is the top of the grip's back edge; in TS's hand space the receiver's bottom is about 2.5
  // under the wrist and the grip's back a unit ahead of it (p_ump: x -11.1..18.3, z -9.7..5.9; the kit's smg at
  // this length: x -12.3..16.7, z -8.2..3.3)
  const at = [1.2, 0.3, -2.4];
  const tris = piece.tris.map((t) => t.map((c) => ({ ...c, p: [c.p[0] + at[0], c.p[1] + at[1], c.p[2] + at[2]] })));
  const image = smak.shrink(piece.image, 2);
  return { tris, texture: smak.indexed(image, "rgun.bmp"), muzzle: [16.7 + at[0], at[1], 1.1 + at[2]] };
}

// ---- the animations the script asks for ----
function monsterSequences(mdl) {
  const hold = framesOf(mdl, "idle_twohanded");
  const shoot = framesOf(mdl, "shoot_twohanded");
  const run = framesOf(mdl, "run2");
  const runInfo = smak.sequences(mdl)[smak.sequenceAt(mdl, "run2")];
  const fall = Object.fromEntries(["normal_die1", "normal_die2", "normal_die3", "die_back", "forward_die"].map((n) => [n, framesOf(mdl, n)]));
  const die = Object.fromEntries(Object.entries(fall).map(([n, f]) => [n, easedFrom(hold[0], f)]));
  // the walk: TS's run under the two-handed hold, slowed to a jog: at the script's framerate 1.5 and movespeed 1
  // it covers WALK_SPEED units a second with its feet on the ground (Classic's grunt went 185)
  const WALK_SPEED = 185, FRAMERATE = 1.5;
  const walkFrames = underTorso(run, hold);
  const walkFps = (WALK_SPEED / FRAMERATE) * (walkFrames.length - 1) / runInfo.movement[0];
  const steps = [...new Set([...footfalls(mdl, walkFrames, 4), ...footfalls(mdl, walkFrames, 7)])].sort((a, b) => a - b);
  const stepSounds = ["common/npc_step1.wav", "common/npc_step3.wav", "common/npc_step2.wav", "common/npc_step4.wav"];
  // the burst: two of TS's two-handed shots, a round on the second frame of each (the script's attack_1)
  const burst = [...shoot, ...shoot];
  // the flinch: the hold, the spine and head thrown back by the first frames of TS's fall and brought back
  const w = [0, 0.35, 0.7, 1, 1, 0.9, 0.75, 0.6, 0.45, 0.3, 0.2, 0.1, 0.05, 0, 0, 0];
  const flinch = stagger(hold, fall.normal_die1, 0, 9, w);
  const deaths = [["dieheadshot", "normal_die1", 66], ["dieheadshot2", "normal_die2", 68], ["diesimple", "normal_die3", 36], ["diebackward", "die_back", 37], ["dieforward", "forward_die", 38]];
  const lying = die.forward_die.at(-1);
  return [
    { name: "idle1", frames: hold, fps: 30, loops: true, activity: 1 },
    { name: "walk", frames: walkFrames, fps: walkFps, loops: true, activity: 3, movement: [runInfo.movement[0], 0, 0],
      events: steps.map((frame, i) => ({ frame, event: 1004, type: 0, options: stepSounds[i % 4] })) },
    { name: "attack1", frames: burst, fps: 30, loops: false, activity: 30,
      events: [2, shoot.length + 2].map((frame) => ({ frame, event: 600, type: 0, options: "attack_1" })) },
    { name: "llflinch", frames: flinch, fps: 15, loops: false, activity: 75 },
    ...deaths.map(([name, from, activity]) => ({ name, frames: die[from], fps: 30, loops: false, activity,
      events: [{ frame: landing(die[from]), event: 2001, type: 0, options: "" }] })),
    { name: "dead_on_stomach", frames: [lying, lying], fps: 20, loops: false, activity: 0 },
    { name: "getup", frames: [...die.forward_die].reverse(), fps: 30, loops: false, activity: 0 },
  ];
}

/** Writes `list` over the file's first animations and drops the rest. */
function onlySequences(src, list) {
  let out = src;
  list.forEach((s, i) => {
    out = smak.replaceSequence(out, i, { frames: lifted(s.frames), fps: s.fps, loops: s.loops, activity: s.activity, actweight: s.activity ? 1 : 0,
      movement: s.movement ?? [0, 0, 0], motiontype: s.movement ? 64 : 0 }); // 64: LX, as TS's run
    out = smak.setEvents(out, i, s.events ?? []);
    const at = out.readInt32LE(H.seqindex) + i * SEQ_SIZE;
    out.fill(0, at, at + 32);
    out.write(s.name, at, "latin1");
  });
  out = Buffer.from(out);
  out.writeInt32LE(list.length, H.numseq);
  return out;
}
const addZ = (buf, at, dz) => buf.writeFloatLE(buf.readFloatLE(at + 8) + dz, at + 8);

export function build({ log = console.log } = {}) {
  const src = readFileSync(DROID);
  let mdl = src;
  // 1. the livery
  const name = smak.readMdl(mdl).textures.find((t) => t.width >= 256).name;
  mdl = smak.replaceTexture(mdl, name, livery(smak.textureOf(mdl, name)), { quiet: true });
  // 2. the gun, its own bodypart (one submodel: every body shows it)
  const g = gun();
  mdl = smak.putRigid(mdl, { pieces: [{ bone: HAND_R, tris: g.tris }], space: "bone", texture: g.texture, name: "gun" }).mdl;
  // 3. no spine controllers; the muzzle as attachment 0's place (TS's first attachment is on the right hand too)
  mdl = smak.setBoneControllers(mdl, []);
  const att = smak.attachments(mdl);
  att[0] = { ...att[0], bone: smak.readMdl(mdl).bones.indexOf(HAND_R), pos: g.muzzle };
  mdl = smak.setAttachments(mdl, att.map((a) => ({ ...a, name: a.name ?? "" })));
  // 4. the animations, lifted onto the origin
  const list = monsterSequences(mdl);
  mdl = onlySequences(mdl, list);
  for (const f of [H.eyeposition, H.min, H.max, H.bbmin, H.bbmax]) addZ(mdl, f, LIFT);
  mdl = smak.setModelName(mdl, "msscript/monsters/robot_grunt.mdl");
  log(`robot_grunt: ${list.map((s) => `${s.name} ${s.frames.length}f@${s.fps.toFixed(1)}`).join(", ")}`);
  return { mdl, src, blank: [] };
}
