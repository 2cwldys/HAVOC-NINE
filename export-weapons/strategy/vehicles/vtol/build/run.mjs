// The VTOL gunship's whole build, one heavy job at a time (export-map/heavy.mjs) and at below-normal priority:
//
//   node build/run.mjs [model] [mdl] [previews]      (all three without a name)
//
//   model     Blender: blender/vtol_build.py makes the shape, the UVs and every paint (source/*.obj, rig.json; work/*.png)
//   mdl       SMAK: build/vtol.mjs makes the BMPs, st_vtol.mdl and st_vtol_wreck.mdl (into export-weapons/strategy/ts/models/h9/strategy)
//   previews  build/previews.mjs draws the .mdl files as the game will: previews/sheet.png
// Blender: BLENDER, else the path on the owner's PC.
import { spawnSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { setPriority, constants } from "node:os";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { heavyLock, userDir } from "../../../../../export-map/heavy.mjs";
const HERE = dirname(fileURLToPath(import.meta.url));
const BLENDER = process.env.BLENDER ?? "C:/Users/sdpay/AppData/Local/Programs/Blender-5.3.1/Blender Foundation/Blender 5.3/blender.exe";
const steps = process.argv.slice(2), want = (s) => !steps.length || steps.includes(s);
const run = (cmd, list) => { const r = spawnSync(cmd, list, { stdio: "inherit" }); if (r.status !== 0) { console.error(`${cmd}: ${r.error ?? `exit ${r.status}`}`); process.exit(1); } };
setPriority(process.pid, constants.priority.PRIORITY_BELOW_NORMAL);   // what it starts inherits it
// in a small slot (H9_HEAVY_LOCK): never beside an fps measurement, it would spoil the numbers
let other = "";
try { other = readFileSync(join(userDir(), "HEAVY-JOB.lock"), "latin1").split(/\r?\n/)[0]; } catch {}
if (/measure/i.test(other)) { console.error(`not started, a measurement is running: ${other}`); process.exit(2); }
heavyLock("vtol build (Blender + SMAK)");
if (want("model")) run(BLENDER, ["--background", "--threads", "4", "--factory-startup", "--python-exit-code", "1", "--python", join(HERE, "../blender/vtol_build.py")]);
if (want("mdl")) run(process.execPath, [join(HERE, "vtol.mjs")]);
if (want("previews")) run(process.execPath, [join(HERE, "previews.mjs")]);
