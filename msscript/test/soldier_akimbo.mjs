// A soldier's pair of guns (akimbo): the left and the right one kick in turn, and a single gun keeps its own animation.
//   node test/soldier_akimbo.mjs      (build the harness first: node build.mjs harness)
import { spawnSync } from "node:child_process";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { scriptDirs } from "../paths.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const dirs = [join(HERE, "scripts"), ...scriptDirs].flatMap((d) => ["--dir", d]);
const r = spawnSync(join(HERE, "../build/msharness.exe"), ["h9/soldier_akimbo", ...dirs, "--time", "3", "--at", "400"], { encoding: "latin1" });
const got = (r.stdout ?? "").split(/\r?\n/).filter((l) => l.startsWith("HARNESS servercmd kick ")).map((l) => l.slice(23)).join(" ");
const want = "shoot_akimbo_left shoot_akimbo_right shoot_akimbo_left shoot_onehanded";
console.log(got === want ? "PASS a pair fires left and right in turn" : `FAIL a pair fires: ${got || "nothing"} (want ${want})`);
process.exit(got === want ? 0 : 1);
