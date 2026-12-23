// The parachute's whole build (a few seconds, one thread): node build/run.mjs [paint] [mdl] [previews]    (all three without a name)
//   paint     build/paint.py (Python with Pillow and numpy; PYTHON, else "python"): work/*.png
//   mdl       build/parachute.mjs: source/*.bmp and st_parachute.mdl (into this folder, never into the game)
//   previews  build/previews.mjs draws the .mdl: previews/sheet.png and previews/movement.png
import { spawnSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { setPriority, constants } from "node:os";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { heavyLock, userDir } from "../../../../export-map/heavy.mjs";
const HERE = dirname(fileURLToPath(import.meta.url)), steps = process.argv.slice(2), want = (s) => !steps.length || steps.includes(s);
const run = (cmd, list) => { const r = spawnSync(cmd, list, { stdio: "inherit" }); if (r.status !== 0) { console.error(`${cmd}: ${r.error ?? `exit ${r.status}`}`); process.exit(1); } };
setPriority(process.pid, constants.priority.PRIORITY_BELOW_NORMAL);
// never beside an fps measurement, it would spoil the numbers
let other = "";
try { other = readFileSync(join(userDir(), "HEAVY-JOB.lock"), "latin1").split(/\r?\n/)[0]; } catch {}
if (/measure/i.test(other)) { console.error(`not started, a measurement is running: ${other}`); process.exit(2); }
heavyLock("parachute build (Python + SMAK, seconds)");
if (want("paint")) run(process.env.PYTHON ?? "python", [join(HERE, "paint.py")]);
if (want("mdl")) run(process.execPath, [join(HERE, "parachute.mjs")]);
if (want("previews")) run(process.execPath, [join(HERE, "previews.mjs")]);
