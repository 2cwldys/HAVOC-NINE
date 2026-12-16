// The first-person arm of v_flashlight.mdl, frame by frame, against TS's own v_glock18.mdl (its donor), so the torch is held where
// and as big as a pistol is:
//   SEEN       the arm's open end (where the arm mesh stops, past the elbow: the edges of the arm mesh used by one triangle only)
//              is never in view, at every field of view a player can set (default_fov is held to 70..110) at 4:3, 16:9 and 21:9
//              (Hor+: wider screens see more to the sides). The view bob moves the model about a unit, so the corners are taken a
//              unit nearer the middle and two units further forward than they are.
//   STRETCHED  no bone is stretched: every bone but the two forearms (Bone23, whose place is where the arm is held, and the left
//              arm's Bone01, parked) keeps its own place on its parent in every frame, as in the donor; the arm is TS's own at its
//              own length.
//   LEFT       the left arm (kept for the client's wrist raise, parked below the picture) is never in view: none of its corners, at
//              every field of view on the three screens, with the view bob's room, in every frame.
//   RAISE      the client finds the left arm to raise: reTS's ctxanim_test view (h9_ctxanim_pose.h ViewArm::Read, as the client
//              reads the model) on the model's folder lists it with a hand to raise. Skipped, and said so, when ctxanim_test is not
//              built (cmake --build reTS/build-win32 --config Release --target ctxanim_test).
//   At fov 90 on 4:3, 16:9 and 21:9:
//   PLACE      the fist's middle (where the pistol's grip is in the donor's hand) stays in the bottom right of the picture, more than
//              55% of the width from the left and more than 50% of the height from the top, in every frame of idle and toggle, the
//              last of draw and the first of holster;
//   HIGH       in a swing the fist may come in toward the middle and down, never higher than 35% of the height from the top;
//   LONG       the arm seen on the screen (from the index finger's knuckle back along the hand and the forearm to the open end, cut
//              where it leaves the picture or comes nearer than the near plane) is never longer than the Glock-18's in its idle;
//   AXIS       at rest the torch (attachment 0 to 1) is within 15 degrees of the view, its lens into the scene.
//
// node check_arm.mjs [v_flashlight.mdl] [--glock v_glock18.mdl] [--ctxanim ctxanim_test.exe]       exit 1 if anything fails
import { readFileSync, existsSync } from "node:fs";
import { dirname, basename } from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { posed, sequences, readSequence, attachments, apply34, animate as A } from "../../../SMAK/src/index.mjs";

const argv = process.argv.slice(2);
const opt = (k, d) => (argv.includes(k) ? argv[argv.indexOf(k) + 1] : d);
const file = argv[0] && !argv[0].startsWith("--") ? argv[0] : fileURLToPath(new URL("../ts/models/h9/v_flashlight.mdl", import.meta.url));
const mdl = readFileSync(file);
const glock = readFileSync(opt("--glock", fileURLToPath(new URL("../../../H9XASH/ts/models/v_glock18.mdl", import.meta.url))));
const NEAR = 4, BOB = 1, FORWARD = 2;
const FOVS = [70, 75, 80, 85, 90, 95, 100, 105, 110];
const ASPECTS = { "4:3": 4 / 3, "16:9": 16 / 9, "21:9": 21 / 9 };
const PLACE_X = 55, PLACE_Y = 50, HIGHEST = 35, AXIS = 15;
const GRIP = [9.4, -5.6, -5.8]; // the middle of the pistol's grip in the donor's idle frame 0 (models.mjs GRIP.at)
const key = (p) => p.map((x) => x.toFixed(3)).join(",");
const sub = (a, b) => a.map((x, k) => x - b[k]);

/** the corners of the arm mesh's open ends in one frame */
function openEnds(tris, skip = null) {
  const arm = tris.filter((t) => /arm/i.test(t.tex?.name ?? "") && !(skip && t.c.some((c) => skip.has(c.bone))));
  const edges = new Map();
  const edgeOf = (a, b) => (a < b ? `${a}|${b}` : `${b}|${a}`);
  for (const t of arm) for (let i = 0; i < 3; i++) {
    const k = edgeOf(key(t.c[i].p), key(t.c[(i + 1) % 3].p));
    edges.set(k, (edges.get(k) ?? 0) + 1);
  }
  const out = new Map();
  for (const t of arm) for (let i = 0; i < 3; i++) {
    const a = key(t.c[i].p);
    if (edges.get(edgeOf(a, key(t.c[(i + 1) % 3].p))) === 1) out.set(a, t.c[i].p);
  }
  return [...out.values()];
}

const halves = (fov, aspect) => { const half = Math.tan((fov * Math.PI) / 360); return [half * (aspect / (4 / 3)), half * 0.75]; };

/** how far inside the view a point is (above 0: seen), the larger of the two screen edges' ratios */
function seen([x, y, z], fov, aspect) {
  const depth = x + FORWARD;
  if (depth <= NEAR) return 0;
  const [h, v] = halves(fov, aspect);
  const sy = Math.max(0, Math.abs(y) - BOB) / depth / h, sz = Math.max(0, Math.abs(z) - BOB) / depth / v;
  return Math.max(sy, sz) < 1 ? 1 - Math.max(sy, sz) : 0;
}

/** where a point is on the screen: percent of the width from the left, of the height from the top */
const onScreen = ([x, y, z], fov, aspect) => { const [h, v] = halves(fov, aspect); return [50 + 50 * (-y / x / h), 50 - 50 * (z / x / v)]; };

/** the arm's length on the screen (in half-widths of the picture): the line from `from` to the open end's middle, in 200 steps */
function shownLength(from, end, fov, aspect) {
  const [h, v] = halves(fov, aspect);
  let length = 0, last = null;
  for (let k = 0; k <= 200; k++) {
    const p = from.map((x, i) => x + (end[i] - x) * (k / 200));
    const sx = -p[1] / p[0] / h, sy = (p[2] / p[0] / v) * (v / h); // (both in half-widths, so the length is the screen's own)
    const shown = p[0] > NEAR && Math.abs(sx) <= 1 && Math.abs(p[2] / p[0] / v) <= 1;
    if (shown && last) length += Math.hypot(sx - last[0], sy - last[1]);
    last = shown ? [sx, sy] : null;
  }
  return length;
}

/** a model's arm in one frame: the wrist, the open end's middle, the fist's middle, its open end's corners, its bones' own places */
function armOf(src, fistLocal, s, seq, frame, skip = null) {
  const rig = A.rigOf(src);
  const pose = A.poseOfValues(rig, readSequence(src, s.name).frames[frame]);
  const world = A.worldOf(rig, pose);
  const hand = world[rig.index("Bone24")], knuckle = world[rig.index("Bone29")].p;
  const tris = posed(src, { seq, frame }).tris;
  const ends = openEnds(tris, skip);
  if (!ends.length) throw new Error(`${s.name} ${frame}: the arm has no open end (the check would pass anything)`);
  const end = [0, 1, 2].map((k) => ends.reduce((t, p) => t + p[k], 0) / ends.length);
  const left = skip ? tris.filter((t) => t.c.some((c) => skip.has(c.bone))).flatMap((t) => t.c.map((c) => c.p)) : [];
  return { wrist: hand.p, end, ends, left, fist: fistLocal ? hand.p.map((x, k) => x + A.qturn(hand.q, fistLocal)[k]) : null, knuckle, p: pose.p };
}

// the Glock-18: the fist's middle in its hand bone, and its forearm on the screen in its idle
const gRig = A.rigOf(glock);
const gSeq = sequences(glock).findIndex((s) => s.name === "idle");
const gHand = A.worldOf(gRig, A.poseOfValues(gRig, readSequence(glock, "idle").frames[0]))[gRig.index("Bone24")];
const FIST = A.qturn(A.qconj(gHand.q), sub(GRIP, gHand.p));
const gIdle = armOf(glock, null, sequences(glock)[gSeq], gSeq, 0);
const glockLength = Object.fromEntries(Object.entries(ASPECTS).map(([n, a]) => [n, shownLength(gIdle.knuckle, gIdle.end, 90, a)]));
const donorP = A.poseOfValues(gRig, readSequence(glock, "idle").frames[0]).p;

const rig = A.rigOf(mdl);
const FORE = rig.index("Bone23"), LEFT_FORE = rig.index("Bone01");
// the left arm: Bone01 and every bone under it
const LEFT = new Set(rig.bones.map((_, i) => i).filter((i) => { for (let k = i; k >= 0; k = rig.bones[k].parent) if (k === LEFT_FORE) return true; return false; }));
const [att0, att1] = attachments(mdl);

let failed = 0, checked = 0;
const fail = (what) => { if (failed++ < 400) console.log(what); };
const closest = { margin: Infinity }, worst = { long: 0, axis: 0, x: 100, y: 100, high: 100 };
sequences(mdl).forEach((s, seq) => {
  const rest = s.name === "idle" || s.name === "toggle";
  const swing = /^swing/.test(s.name);
  for (let frame = 0; frame < s.frames; frame++) {
    const a = armOf(mdl, FIST, s, seq, frame, LEFT);
    if (!a.left.length) fail(`LEFT ${s.name} frame ${frame}: no left arm in the model (the wrist raise has nothing to bring up)`);
    for (const fov of FOVS) for (const [name, aspect] of Object.entries(ASPECTS)) {
      checked++;
      const p = a.left.find((q) => seen(q, fov, aspect) > 0);
      if (p) fail(`LEFT ${s.name} frame ${frame} at fov ${fov} ${name}: the left arm seen at ${p.map((x) => x.toFixed(1)).join(", ")}`);
    }
    a.p.forEach((p, i) => {
      const d = Math.hypot(...sub(p, donorP[i]));
      if (i !== FORE && i !== LEFT_FORE && d > 0.01) fail(`STRETCHED ${s.name} frame ${frame}: ${rig.names[i]} is ${d.toFixed(2)} units from its own place`);
    });
    const placed = rest || (s.name === "draw" && frame === s.frames - 1) || (s.name === "holster" && frame === 0);
    for (const [name, aspect] of Object.entries(ASPECTS)) {
      checked++;
      const [x, y] = onScreen(a.fist, 90, aspect);
      if (placed) {
        worst.x = Math.min(worst.x, x), worst.y = Math.min(worst.y, y);
        if (!(x > PLACE_X && y > PLACE_Y)) fail(`PLACE ${s.name} frame ${frame} ${name}: the fist at ${x.toFixed(0)}% across, ${y.toFixed(0)}% down`);
      }
      if (swing) {
        worst.high = Math.min(worst.high, y);
        if (y < HIGHEST) fail(`HIGH ${s.name} frame ${frame} ${name}: the fist ${y.toFixed(0)}% down`);
      }
      const shown = shownLength(a.knuckle, a.end, 90, aspect);
      worst.long = Math.max(worst.long, shown / Math.max(1e-3, glockLength[name]));
      if (shown > glockLength[name] + 1e-3) fail(`LONG ${s.name} frame ${frame} ${name}: the arm ${(shown / glockLength[name]).toFixed(2)} times the Glock-18's on the screen`);
    }
    if (placed) {
      const { pose } = posed(mdl, { seq, frame });
      const d = sub(apply34(pose[att1.bone], att1.pos), apply34(pose[att0.bone], att0.pos));
      const angle = (Math.acos(d[0] / Math.hypot(...d)) * 180) / Math.PI;
      worst.axis = Math.max(worst.axis, angle);
      if (angle > AXIS) fail(`AXIS ${s.name} frame ${frame}: the torch ${angle.toFixed(0)} degrees from the view`);
    }
    for (const p of a.ends) for (const fov of FOVS) for (const [name, aspect] of Object.entries(ASPECTS)) {
      checked++;
      if (seen(p, fov, aspect) > 0) {
        fail(`SEEN ${s.name} frame ${frame} at fov ${fov} ${name}: ${p.map((x) => x.toFixed(1)).join(", ")}`);
        continue;
      }
      const depth = p[0] + FORWARD, [h, v] = halves(fov, aspect);
      const margin = depth <= NEAR ? NEAR - depth : Math.max((Math.abs(p[1]) - BOB) / depth / h, (Math.abs(p[2]) - BOB) / depth / v) - 1;
      if (margin < closest.margin) Object.assign(closest, { margin, at: `${s.name} frame ${frame}, fov ${fov} ${name}` });
    }
  }
});
console.log(`${checked} checks (${sequences(mdl).length} animations, every frame): ${failed ? `${failed} FAILED` : "PASS"}; ${failed ? "" : "the left arm never in view; "}the open end nearest the picture at ${closest.at}; ` +
  `at rest the fist at least ${worst.x.toFixed(0)}% across and ${worst.y.toFixed(0)}% down, the torch at most ${worst.axis.toFixed(0)} degrees from the view; ` +
  `in a swing the fist never above ${worst.high.toFixed(0)}% down; the arm on the screen at most ${worst.long.toFixed(2)} times the Glock-18's`);

// RAISE: the client's own reading of the left arm (every v_*.mdl in the model's folder; this one must have a hand to raise)
const ctx = opt("--ctxanim", fileURLToPath(new URL("../../../reTS/build-win32/cl_dll/Release/ctxanim_test.exe", import.meta.url)));
if (!existsSync(ctx)) console.log(`RAISE not checked: no ${ctx}`);
else {
  const r = spawnSync(ctx, ["view", dirname(file)], { encoding: "utf8" });
  const lines = (r.stdout ?? "").split(/\r?\n/).filter((l) => l.includes(basename(file)));
  const withHand = Number(/(\d+) with a hand to raise/.exec(r.stdout ?? "")?.[1] ?? 0);
  if (r.status === null || withHand < 1 || lines.some((l) => /no hand to raise|FAIL|cannot be read/.test(l)))
    fail(`RAISE: the client finds no left arm to raise in ${basename(file)} (${lines.join("; ") || r.error?.message || "ctxanim_test did not run"})`);
  else console.log(`RAISE: ctxanim_test view finds the left arm to raise, every wrist and throw sweep without a failure`);
}
process.exit(failed ? 1 : 0);
