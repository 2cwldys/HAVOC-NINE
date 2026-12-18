// The tank's whole build, one heavy job at a time (export-map/heavy.mjs) and at below-normal priority:
//
//   node run.mjs [steps...] [--previews <folder>]
//
// steps (all four, in order, unless named):
//   model     Blender: ../blender/tank_build.py makes the shape, the UVs and the paints (../source/st_tank.obj, rig.json; ../work/*.png)
//   mdl       SMAK: tank.mjs makes the BMPs and ts/models/h9/strategy/st_tank.mdl and st_tank_wreck.mdl
//   render    Blender: ../blender/tank_render.py draws the .obj with its BMPs (front three-quarter, side, back, top, each skin)
//   previews  SMAK: previews.mjs draws the .mdl files as the game will (each skin, the turret turned, the gun raised, beside a player)
// Blender is found by BLENDER, else the path on the owner's PC. Pictures go to --previews (default: the scratchpad's strategy_tank).
import { spawn } from "node:child_process";
import { setPriority, constants } from "node:os";
import { existsSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { heavyLock } from "../../../../../export-map/heavy.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const BLENDER = process.env.BLENDER ?? "C:/Users/sdpay/AppData/Local/Programs/Blender-5.3.1/Blender Foundation/Blender 5.3/blender.exe";
const args = process.argv.slice(2);
const at = args.indexOf("--previews");
const PREVIEWS = at >= 0 ? args[at + 1] : "C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_tank";
const steps = args.filter((a, i) => !a.startsWith("--") && (at < 0 || i !== at + 1));
const want = (s) => !steps.length || steps.includes(s);

/** Runs a program at below-normal priority and waits for it; throws when it fails. */
function run(cmd, list) {
  return new Promise((resolve, reject) => {
    const child = spawn(cmd, list, { stdio: "inherit" });
    try { setPriority(child.pid, constants.priority.PRIORITY_BELOW_NORMAL); } catch { /* gone already */ }
    child.on("error", reject);
    child.on("exit", (code) => (code === 0 ? resolve() : reject(new Error(`${cmd} ${list.join(" ")}: exit ${code}`))));
  });
}
const blender = (script, more = []) => {
  if (!existsSync(BLENDER)) throw new Error(`Blender not found at ${BLENDER}: set BLENDER`);
  return run(BLENDER, ["--background", "--factory-startup", "--python-exit-code", "1", "--python", join(HERE, "../blender", script), "--", ...more]);
};

setPriority(process.pid, constants.priority.PRIORITY_BELOW_NORMAL);
heavyLock("st_tank build (Blender + SMAK)");
if (want("model")) await blender("tank_build.py");
if (want("mdl")) await run(process.execPath, [join(HERE, "tank.mjs")]);
if (want("render")) await blender("tank_render.py", ["--previews", PREVIEWS]);
if (want("previews")) await run(process.execPath, [join(HERE, "previews.mjs"), "--out", PREVIEWS]);
console.log("done");
