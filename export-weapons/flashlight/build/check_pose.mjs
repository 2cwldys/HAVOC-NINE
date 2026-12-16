// The held flashlight's hold on player models through their own animations (pose.mjs, the client's rule): standing, crouched,
// running, jumping, each through the swing (none, wound up, the hit) and looking 60 down, level and 60 up. Fails when the torch
// touches the head (its mesh), when the hand is more than AIM_SLACK degrees from the turn wanted (AIM_SLACK_SWING in the swing, as flashlightpose_test), or a wrist is past its limit
// (h9_flashlightpose_calc.h: kBendMost 60, kTwistMost 80). flashlightpose_test player does the same on every model's first frame.
//   node check_pose.mjs [--players a.mdl,b.mdl | --every <n>] [--posetool <flashlightpose_test.exe>]
// Default: merc (Italian bones), Urban, soldier and terror (English ones), and every 8th model under H9XASH/ts/models/player.
import { readdirSync, statSync, mkdtempSync, rmSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { DEFAULT_POSE_TOOL, heldPose, loadPlayer, playerPose } from "./pose.mjs";

const here = (p) => fileURLToPath(new URL(p, import.meta.url));
const argv = process.argv.slice(2);
const opt = (k, d) => (argv.includes(k) ? argv[argv.indexOf(k) + 1] : d);
const DIR = here("../../../H9XASH/ts/models/player");
const TOOL = opt("--posetool", DEFAULT_POSE_TOOL);
const EVERY = Number(opt("--every", 8));
const AIM_SLACK = 6, AIM_SLACK_SWING = 9, BEND = 60.5, TWIST = 80.5;

let files = opt("--players", "") ? opt("--players").split(",") : null;
if (!files) {
  const all = readdirSync(DIR).filter((d) => statSync(`${DIR}/${d}`).isDirectory()).sort()
    .map((d) => readdirSync(`${DIR}/${d}`).filter((f) => /\.mdl$/i.test(f) && !/t\.mdl$|\d\d\.mdl$/i.test(f)).map((f) => `${DIR}/${d}/${f}`)[0]).filter(Boolean);
  const named = ["merc/merc.mdl", "Urban/Urban.mdl", "soldier/soldier.mdl", "terror/terror.mdl"].map((f) => `${DIR}/${f}`);
  files = [...new Set([...named, ...all.filter((_, i) => i % EVERY === 0)])];
}
const STATES = [
  ["stand", { seq: "aim_onehanded", frame: 0 }],
  ["crouch", { seq: "crouch_aim_onehanded", frame: 0, gait: "crouch_idle" }],
  ...[0, 8, 16, 24].map((f) => [`run ${f}`, { seq: "aim_onehanded", frame: 0, gait: "run2", gaitFrame: f }]),
  ...[0, 9, 18].map((f) => [`jump ${f}`, { seq: "jump_forward_onehanded", frame: f }]),
];
const TMP = mkdtempSync(here("./.pose-"));
let checked = 0, failed = 0, skipped = 0;
const worst = { clear: Infinity, aim: 0, bend: 0, twist: 0 };
try {
  for (const file of files) {
    const pl = loadPlayer(file);
    for (const [name, state] of STATES) {
      if (!pl.list.some((s) => s.name === state.seq) || (state.gait && !pl.list.some((s) => s.name === state.gait))) continue;
      for (const lookUp of [-60, 0, 60]) for (const t of [-1, 0.12, 0.22]) {
        const held = heldPose(TOOL, TMP, file, playerPose(pl, { ...state, lookUp }), lookUp, t);
        if (!held) { skipped++; break; }
        checked++;
        const r = held.report;
        worst.clear = Math.min(worst.clear, r.clear);
        worst.aim = Math.max(worst.aim, r.aim);
        worst.bend = Math.max(worst.bend, r.bend, r.bendLeft);
        worst.twist = Math.max(worst.twist, Math.abs(r.twist), Math.abs(r.twistLeft));
        const why = r.clear < 0 ? `the torch ${(-r.clear).toFixed(1)} units into the head`
          : r.aim > (t > 0 ? AIM_SLACK_SWING : AIM_SLACK) ? `the hand ${r.aim.toFixed(1)} degrees from the turn wanted`
          : r.bend > BEND || Math.abs(r.twist) > TWIST || r.bendLeft > BEND || Math.abs(r.twistLeft) > TWIST
            ? `a wrist past its limit (right ${r.bend.toFixed(0)}/${r.twist.toFixed(0)}, left ${r.bendLeft.toFixed(0)}/${r.twistLeft.toFixed(0)})` : "";
        if (why && failed++ < 400) console.log(`FAIL ${pl.name} ${name}, look ${lookUp}, swing ${t}: ${why}`);
      }
    }
  }
} finally {
  rmSync(TMP, { recursive: true, force: true });
}
console.log(`${files.length} models, ${checked} poses (${skipped} models with no right arm), ${failed} failures; the worst: the head ${worst.clear.toFixed(1)} units from the torch, the hand ${worst.aim.toFixed(1)} degrees from the turn wanted, a wrist bent ${worst.bend.toFixed(0)} and twisted ${worst.twist.toFixed(0)}`);
process.exit(failed ? 1 : 0);
