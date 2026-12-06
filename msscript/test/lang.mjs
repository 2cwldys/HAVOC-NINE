// The language test: runs test/scripts/tests/lang/t1 (msr-web's, copied) in the harness and compares every "LANG" line
// with what Classic printed for the same script (test/lang-classic.txt, the local game, 2026-10-24).
//   node test/lang.mjs      (build the harness first: node build.mjs harness)
// Lines listed in PENDING need a later stage; they are reported, not failed (none now: all 72 are Classic's).
import { readFileSync } from "node:fs";
import { spawnSync } from "node:child_process";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { scriptDirs } from "../paths.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const PENDING = {};
const norm = (t) => t.replace(/\r/g, "").split("\n").filter((l) => l.startsWith("LANG")).map((l) => (l.startsWith("LANG start ") ? "LANG start <entity>" : l));
const want = norm(readFileSync(join(HERE, "lang-classic.txt"), "latin1"));
const dirs = [join(HERE, "scripts"), ...scriptDirs].flatMap((d) => ["--dir", d]); // the test's scripts, then the package's
const r = spawnSync(join(HERE, "../build/msharness.exe"), ["tests/lang/t1", ...dirs], { encoding: "latin1" });
const got = norm(r.stdout ?? "");
if (r.status !== 0) console.log(`harness exit ${r.status}\n${(r.stdout ?? "").split("\n").filter((l) => l.startsWith("HARNESS")).join("\n")}`);

let i = 0, j = 0, bad = 0, pending = 0;
while (i < want.length || j < got.length) {
  if (i < want.length && j < got.length && want[i] === got[j]) { i++; j++; continue; }
  if (i < want.length && PENDING[want[i]]) { console.log(`pending  ${want[i]}  (${PENDING[want[i]]})`); pending++; i++; continue; }
  if (i < want.length && !got.slice(j).includes(want[i])) { console.log(`missing  ${want[i]}`); bad++; i++; continue; }
  console.log(`extra    ${got[j]}`); bad++; j++;
}
console.log(`${want.length - bad - pending} of ${want.length} lines as Classic, ${pending} pending, ${bad} wrong`);
process.exit(bad || r.status ? 1 : 0);
