// The sentry kit's v_, p_ and w_ models on the MP5K's (../../smartpistol/build/smartgun.mjs says how): the MP5K's hands, bones and
// animations stay for the hands; its gun meshes go, the packed turret goes in on the gun bone (mp5), so both hands hold it as they held
// the gun. design.mjs writes the parts and pictures. Takes the heavy-job lock (export-map/heavy.mjs).
//   node export-weapons/sentrykit/build/models.mjs [--models <folder with v_/p_/w_mp5k.mdl>] [--src <folder>] [--out <folder>]
// Defaults: the repository's H9XASH/ts/models, ../source, ../ts/models/h9.
//
// THE v_ SEQUENCES (the four the owner asked for, in their order; the MP5K's file has 11 slots and the game asks for them by number):
//   0 idle     the MP5K's own idle: the kit held in both hands, low on the right (kept as it is)
//   1 draw     the MP5K's draw: the kit brought up from below the screen into the hold
//   2 holster  the draw played backwards: the kit taken down out of sight
//   3 place    the whole arm (the root bone) pushed forward and down by 4 units and 4.5 down, and back: the kit is pushed down and away
// Slots 4 to 10 are spares: copies of the idle, no events, so the game never plays a donor animation from this model.
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { join } from "node:path";
import { heavyLock } from "../../../export-map/heavy.mjs";
import { buildGun, argsOf } from "../../smartpistol/build/smartgun.mjs";
import { setTip } from "./ptip.mjs";
import { addSkins } from "./skins.mjs";
import { readMdl, readSequence, replaceSequence, setEvents } from "../../../SMAK/src/index.mjs";
import * as A from "../../../SMAK/make/animate.mjs";

heavyLock("sentrykit models (export-weapons/sentrykit/build/models.mjs)");
const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const dirs = argsOf({ models: here("../../../H9XASH/ts/models"), src: here("../source"), out: here("../ts/models/h9") });
mkdirSync(dirs.out, { recursive: true });

const facts = buildGun(
  {
    name: "sentrykit",
    donor: "mp5k",
    root: "mp5",
    textures: { main: ["sentrykit.png", "sentrykit.bmp", 0], glow: ["sentrykit_glow.png", "sentrykit_glow.bmp", 4] },
    pTextures: { main: ["sentrykit.png", "sentrykit_p.bmp", 0], glow: ["sentrykit_glow.png", "sentrykit_p_glow.bmp", 4] },
  },
  dirs,
);
facts.p.tip = setTip("sentrykit", dirs.src, dirs.out, facts);
facts.v.sequences = setSequences(join(dirs.out, "v_sentrykit.mdl"), dirs.models);
// the three skins (0 neutral, 1 blue, 2 red) in each model: the code sets pev->skin to 0, 1 or 2
facts.skins = {
  v: addSkins(join(dirs.out, "v_sentrykit.mdl"), { main: "sentrykit.bmp", glow: "sentrykit_glow.bmp" }),
  p: addSkins(join(dirs.out, "p_sentrykit.mdl"), { main: "sentrykit_p.bmp", glow: "sentrykit_p_glow.bmp" }),
  w: addSkins(join(dirs.out, "w_sentrykit.mdl"), { main: "sentrykit_p.bmp", glow: "sentrykit_p_glow.bmp" }),
};
console.log(JSON.stringify(facts));

/** Renames animation `i`: 32 Latin-1 letters at the start of its description (the header's seqindex at 168, 176 bytes each). */
function renameSequence(src, i, name) {
  const buf = Buffer.from(src);
  const at = buf.readInt32LE(168) + i * 176;
  buf.fill(0, at, at + 32);
  buf.write(name, at, "latin1");
  return buf;
}

/** The four animations and the spares, on the donor's own frames (see the header). Writes the file in place. */
function setSequences(file, models) {
  const donor = readFileSync(join(models, "v_mp5k.mdl"));
  const rig = A.rigOf(donor);
  const idleFrames = readSequence(donor, "idle").frames;
  const drawFrames = readSequence(donor, "draw").frames;
  const idle0 = A.poseOfValues(rig, idleFrames[0]);
  // place: the root bone (the whole arm, the hands and the kit on them) forward 4 and down 4.5, and back to the hold
  const push = { q: idle0.q.map((q) => [...q]), p: idle0.p.map((p) => [...p]) };
  push.p[0] = [idle0.p[0][0] + 4, idle0.p[0][1], idle0.p[0][2] - 4.5];
  const placeFrames = A.animate(rig, {
    frames: 19,
    keys: [{ at: 0, pose: idle0 }, { at: 8, pose: push }, { at: 18, pose: idle0 }],
  });
  const list = [
    { slot: 1, name: "draw", frames: drawFrames, fps: 30, loops: false },
    { slot: 2, name: "holster", frames: drawFrames.slice().reverse(), fps: 30, loops: false },
    { slot: 3, name: "place", frames: placeFrames, fps: 30, loops: false },
  ];
  for (let k = 4; k <= 10; k++) list.push({ slot: k, name: `spare${k}`, frames: idleFrames, fps: 30, loops: true });
  let v = readFileSync(file);
  for (const s of list) {
    v = replaceSequence(v, s.slot, { frames: s.frames, fps: s.fps, loops: s.loops, activity: 0, actweight: 0 });
    v = setEvents(v, s.slot, []);
    v = renameSequence(v, s.slot, s.name);
  }
  writeFileSync(file, v);
  const info = readMdl(v);
  return list.map((s) => `${s.slot} ${s.name} ${s.frames.length}`).concat([`idle 0 ${idleFrames.length}`]);
}
