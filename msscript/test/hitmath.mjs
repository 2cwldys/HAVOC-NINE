// The plugin's hit numbers and the hit log's sentences, checked with no game: the harness's --selftest runs
// src/plugin/selftest.h (the guns' and melee's skill factors, the level's penalty, critical hits' chance by skill, build-up,
// window and multiplier, every form of the hit log's line). The plugin runs the same checks with msscript_crit test.
//   node test/hitmath.mjs   (build the harness first: node build.mjs harness)
import { spawnSync } from "node:child_process";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const r = spawnSync(join(HERE, "../build/msharness.exe"), ["--selftest"], { encoding: "latin1" });
const lines = (r.stdout ?? "").split("\n").map((l) => l.trim()).filter(Boolean);
for (const l of lines) if (!l.startsWith("PASS")) console.log(l);
const pass = lines.filter((l) => l.startsWith("PASS")).length, fail = lines.filter((l) => l.startsWith("FAIL")).length;
if (!pass && !fail) console.log(`FAIL no checks ran (${r.error ?? r.stderr ?? "no output"})`);
process.exit(fail || !pass || r.status ? 1 : 0);
