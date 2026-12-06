// The damage elements in the harness: each adventure monster's takedmg once its spawn has run (npc_post_spawn, a second
// in), and a gun's hit on it weighed by its element (the harness's --hit, as the plugin's TS hit: tsgame.cpp). The
// owner's tables (2026-12-06). The melee items' elements are the plugin's (itemmodels.cpp): msscript_element test.
//   node test/elements.mjs [--first <scripts folder>]   (build the harness first: node build.mjs harness)
// --first puts a folder before ours, to try a script change (the Robot Grunt's skeleton.script) before it is made.
import { spawnSync } from "node:child_process";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { scriptDirs } from "../paths.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const first = process.argv.indexOf("--first") > 0 ? [process.argv[process.argv.indexOf("--first") + 1]] : [];
const dirs = [...first, ...scriptDirs].flatMap((d) => ["--dir", d]);

const drone = { pierce: 1, lightning: 1.5, fire: 0.75, poison: 0, cold: 1 };
const monsters = [
  { script: "monsters/skeleton", name: "Robot Grunt", want: drone, hits: [["gun_laserrifle", "bullet", 1.5], ["gun_m82", "bullet", 1.5], ["gun_ak47", "bullet", 1]] },
  { script: "monsters/giantrat", name: "Crawler Drone", want: drone, hits: [["gun_laserrifle", "bullet", 1.5]] },
  { script: "monsters/bat", name: "Flying Drone", want: drone, hits: [["gun_m82", "bullet", 1.5]] },
  { script: "monsters/spider", name: "Spider Mech", want: { pierce: 1, lightning: 1.25, fire: 0.75, poison: 0, cold: 1 }, hits: [["gun_laserrifle", "bullet", 1.25]] },
  { script: "monsters/zombie", name: "Mutant", want: { pierce: 0.8, lightning: 1, fire: 1.5, poison: 0.5, cold: 1 }, hits: [["gun_mechrocket", "blast", 1.5], ["gun_ak47", "bullet", 0.8], ["gun_laserrifle", "bullet", 1]] },
  { script: "monsters/boss_mech", name: "Excavator", want: { pierce: 1, lightning: 1.25, fire: 0.75, poison: 0 }, hits: [["gun_mechrocket", "blast", 0.75], ["gun_m82", "bullet", 1.25]] },
];

let pass = 0, fail = 0;
const check = (ok, what) => { console.log(`${ok ? "PASS" : "FAIL"} ${what}`); ok ? pass++ : fail++; };
// One run: the monster spawned, a second for its spawn's events, then (2.2 s in: a monster just spawned takes no hit yet)
// one hit of 100; its takedmg is printed before the hit, which may kill it
const run = (m, hit) => {
  const args = [m.script, ...dirs, "--time", "3", "--at", "400", "--takedmg"];
  if (hit) args.push("--hit", "2.2", `items/${hit[0]}`, hit[1]);
  const r = spawnSync(join(HERE, "../build/msharness.exe"), args, { encoding: "latin1" });
  return (r.stdout ?? "").split("\n");
};
for (const m of monsters) {
  const lines = run(m, m.hits[0]);
  const table = lines.find((l) => l.startsWith(`HARNESS takedmg ${m.name}`));
  if (!table) check(false, `${m.name} spawned (${lines.filter((l) => l.startsWith("HARNESS monster") || l.includes("not provided")).join("; ") || "no takedmg line"})`);
  else {
    const got = Object.fromEntries([...table.matchAll(/ (\w+) ([\d.]+)/g)].map((x) => [x[1], Number(x[2])]));
    for (const [type, f] of Object.entries(m.want)) check(Math.abs(got[type] - f) < 0.001, `${m.name} takes ${type} at ${f} (got ${got[type]})`);
  }
  m.hits.forEach(([item, how, f], i) => {
    const hit = (i ? run(m, m.hits[i]) : lines).find((l) => l.startsWith(`HARNESS hit ${m.name} with items/${item} (${how},`));
    const dealt = hit ? Number(/dealt ([\d.]+)/.exec(hit)[1]) : NaN;
    check(Math.abs(dealt - 100 * f) < 0.6, `${item} (${how}) on ${m.name}: 100 deals ${100 * f} (got ${hit ? hit.slice(8).trim() : "no hit"})`);
  });
}
console.log(`${pass} of ${pass + fail} pass`);
process.exit(fail ? 1 : 0);
