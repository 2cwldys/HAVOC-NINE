// The transport helicopter's whole build, one heavy job at a time (export-map/heavy.mjs) and at below-normal priority:
//
//   node build/run.mjs [steps...] [--previews <folder>]
//
//   steps   model     Blender: blender/heli_build.py makes the shape, the UVs and every paint (source/*.obj, rig.json; work/*.png)
//           mdl       SMAK: build/heli.mjs makes the BMPs and st_heli.mdl, st_heli_wreck.mdl (into this folder)
//           render    Blender: lib/render.py draws the .obj with the BMPs (the shots in build/shots.txt)
//           previews  build/previews.mjs draws the .mdl files as the game will, and beside the tank
// Blender: BLENDER, else the path on the owner's PC. Pictures go to --previews (default: ../previews).
import { spawn } from "node:child_process";
import { setPriority, constants } from "node:os";
import { existsSync, readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { heavyLock } from "../../../../../../export-map/heavy.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));          // .../heli/new/build
const NEW = join(HERE, "..");                                  // .../heli/new
const VEH = join(NEW, "..", "..");                             // .../vehicles
const BLENDER = process.env.BLENDER ?? "C:/Users/sdpay/AppData/Local/Programs/Blender-5.3.1/Blender Foundation/Blender 5.3/blender.exe";
const args = process.argv.slice(2);
const optOf = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : undefined);
const steps = args.filter((a, i) => !a.startsWith("--") && !(i > 0 && args[i - 1].startsWith("--")));
const want = (s) => !steps.length || steps.includes(s);
const PREVIEWS = optOf("--previews") ?? join(NEW, "previews");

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
heavyLock("heli (new) build (Blender + SMAK)");
if (want("model")) await blender(join(NEW, "blender", "heli_build.py"));
if (want("mdl")) await run(process.execPath, [join(HERE, "heli.mjs")]);
if (want("render")) {
  const file = join(HERE, "shots.txt");
  const listed = existsSync(file) ? readFileSync(file, "utf8").split(/\r?\n/).map((l) => l.replace(/#.*/, "").trim()).filter(Boolean).join(",") : "";
  await blender(join(VEH, "lib", "render.py"), ["--vehicle", NEW, "--previews", PREVIEWS, "--shots", optOf("--shots") ?? (listed || "front34:neutral_0")]);
}
if (want("previews")) await run(process.execPath, [join(HERE, "previews.mjs"), "--out", PREVIEWS]);
console.log("done");
