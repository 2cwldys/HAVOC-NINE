// What a character has equipped comes back with it: the weapons in their slots and the armour worn, through its own file, through a central
// character's part, and through a load before Apollo RP's items are there (the harness's --persisttest: src/harness/harness.cpp, PersistTest).
//   node test/persist.mjs   (build the harness first: node build.mjs harness)
// It runs in build/persisttest, a folder made anew each time: the harness writes the characters' files into ./msscript there.
import { spawnSync } from "node:child_process";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { rmSync, mkdirSync } from "node:fs";
import { scriptDirs } from "../paths.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const where = join(HERE, "../build/persisttest");
rmSync(where, { recursive: true, force: true });
mkdirSync(where, { recursive: true });
const dirs = scriptDirs.flatMap((d) => ["--dir", d]);
const r = spawnSync(join(HERE, "../build/msharness.exe"), ["--persisttest", ...dirs], { encoding: "latin1", cwd: where });
const lines = (r.stdout ?? "").split("\n").map((l) => l.trim()).filter(Boolean);
for (const l of lines) if (l.startsWith("FAIL")) console.log(l);
const pass = lines.filter((l) => l.startsWith("PASS")).length, fail = lines.filter((l) => l.startsWith("FAIL")).length;
console.log(`${pass} of ${pass + fail} pass`);
if (!pass && !fail) console.log(`FAIL no checks ran (${r.error ?? r.stderr ?? "no output"})\n${lines.slice(-10).join("\n")}`);
process.exit(fail || !pass || r.status ? 1 : 0);
