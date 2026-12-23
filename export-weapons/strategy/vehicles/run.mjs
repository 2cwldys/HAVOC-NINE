// A vehicle's whole build, one heavy job at a time (export-map/heavy.mjs) and at below-normal priority:
//
//   node run.mjs <vehicle> [steps...] [--previews <folder>] [--shots <list>]
//
//   vehicle   a folder here: tank, apc, truck ...
//   steps     (all four, in order, unless named)
//     model     Blender: <vehicle>/blender/<vehicle>_build.py makes the shape, the UVs and every paint (source/*.obj, rig.json; work/*.png)
//     mdl       SMAK: <vehicle>/build/<vehicle>.mjs makes the BMPs and the .mdl files in export-weapons/strategy/ts/models/h9/strategy
//     render    Blender: lib/render.py draws the .obj with its BMPs (--shots view:paint,... else the vehicle's build/shots.txt)
//     previews  SMAK: <vehicle>/build/previews.mjs draws the .mdl files as the game will
// Blender is found by BLENDER, else the path on the owner's PC. Pictures go to --previews (default: the scratchpad's strategy_<vehicle>).
import { spawn } from "node:child_process";
import { setPriority, constants } from "node:os";
import { existsSync, readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { heavyLock } from "../../../export-map/heavy.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const BLENDER = process.env.BLENDER ?? "C:/Users/sdpay/AppData/Local/Programs/Blender-5.3.1/Blender Foundation/Blender 5.3/blender.exe";
const args = process.argv.slice(2);
const optOf = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : undefined);
const [name, ...rest] = args.filter((a, i) => !a.startsWith("--") && !(i > 0 && args[i - 1].startsWith("--")));
if (!name || !existsSync(join(HERE, name))) throw new Error("node run.mjs <vehicle> [model] [mdl] [render] [previews]: no such vehicle folder");
const PREVIEWS = optOf("--previews") ?? `C:/Users/sdpay/AppData/Local/Temp/claude/s/860517712617/scratchpad/strategy_${name}`;
const want = (s) => !rest.length || rest.includes(s);

/** Runs a program at below-normal priority and waits for it; throws when it fails. */
function run(cmd, list) {
  return new Promise((resolve, reject) => {
    const child = spawn(cmd, list, { stdio: "inherit" });
    try { setPriority(child.pid, constants.priority.PRIORITY_BELOW_NORMAL); } catch { /* gone already */ }
    child.on("error", reject);
    child.on("exit", (code) => (code === 0 ? resolve() : reject(new Error(`${cmd} ${list.join(" ")}: exit ${code}`))));
  });
}
// --python-exit-code: Blender ends with 0 after a script's error unless told
const blender = (script, more = []) => {
  if (!existsSync(BLENDER)) throw new Error(`Blender not found at ${BLENDER}: set BLENDER`);
  return run(BLENDER, ["--background", "--threads", "4", "--factory-startup", "--python-exit-code", "1", "--python", script, "--", ...more]);
};

setPriority(process.pid, constants.priority.PRIORITY_BELOW_NORMAL);
heavyLock(`${name} build (Blender + SMAK)`);
if (want("model")) await blender(join(HERE, name, "blender", `${name}_build.py`));
if (want("mdl")) await run(process.execPath, [join(HERE, name, "build", `${name}.mjs`)]);
if (want("render")) {
  // the vehicle's own list of Blender shots, one "view:paint" a line (build/shots.txt), unless --shots gives one
  const file = join(HERE, name, "build", "shots.txt");
  const listed = existsSync(file) ? readFileSync(file, "utf8").split(/\r?\n/).map((l) => l.replace(/#.*/, "").trim()).filter(Boolean).join(",") : "";
  await blender(join(HERE, "lib", "render.py"), ["--vehicle", join(HERE, name), "--previews", PREVIEWS, "--shots", optOf("--shots") ?? (listed || "front34:neutral_0")]);
}
if (want("previews")) await run(process.execPath, [join(HERE, name, "build", "previews.mjs"), "--out", PREVIEWS]);
console.log("done");
