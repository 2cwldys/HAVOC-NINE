// The soldiers' hold poses: what guards.cpp sets as it arms one, right after the spawn, must still be his after his first thinks (a
// setvard in soldier.script's top block runs at the first think, and put every gun back to the rifle stance and the AK's sound).
//   node test/soldier_stance.mjs      (build the harness first: node build.mjs harness)
import { spawnSync } from "node:child_process";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { scriptDirs } from "../paths.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const dirs = [join(HERE, "scripts"), ...scriptDirs].flatMap((d) => ["--dir", d]);
const r = spawnSync(join(HERE, "../build/msharness.exe"), ["h9/soldier_stance", ...dirs, "--time", "3", "--at", "400"], { encoding: "latin1" });
const got = (r.stdout ?? "").split(/\r?\n/).find((l) => l.startsWith("HARNESS servercmd stance "))?.slice(25);
const want = "idle_onehanded aim_onehanded shoot_onehanded weapons/test.wav";
console.log(got === want ? "PASS a pistol's stance and sound stay after the first think" : `FAIL a pistol soldier has: ${got ?? "nothing"} (want ${want})`);
process.exit(got === want ? 0 : 1);
