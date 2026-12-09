// Combat shielding in the harness (src/host/shielding.cpp): every way a script can hurt a player, with the shielding on and
// without it, and the mutants whose blows bring fire, poison or acid.
//   node test/shielding.mjs      (build the harness first: node build.mjs harness)
import { spawnSync } from "node:child_process";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { scriptDirs, paths } from "../paths.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const dirs = [join(HERE, "scripts"), ...scriptDirs].flatMap((d) => ["--dir", d]);
const run = (script, ...args) => (spawnSync(join(HERE, "../build/msharness.exe"), [script, ...dirs, ...args], { encoding: "latin1", maxBuffer: 1 << 28 }).stdout ?? "").split(/\r?\n/);
let pass = 0, fail = 0;
const check = (ok, what, got) => { console.log(`${ok ? "PASS" : "FAIL"} ${what}${ok ? "" : `: ${got}`}`); ok ? pass++ : fail++; };

const striker = (...args) => {
  const out = run("tests/shielding/striker", "--time", "18", "--at", "64", "-v", ...args), r = { out, hit: {} };
  for (const l of out) {
    let m = l.match(/SHIELDING (\w+) hp ([\d.]+) on (\d) poison (\d)/);
    if (m) r[m[1]] = { hp: Number(m[2]), on: Number(m[3]), poison: Number(m[4]) };
    if ((m = l.match(/SHIELDING (\w+) hit (\d)/))) r.hit[m[1]] = Number(m[2]);
    if ((m = l.match(/SHIELDING me on (\d)/))) r.me = Number(m[1]);
  }
  return r;
};
const show = (x) => JSON.stringify(x);

const on = striker("--shielding", "100");
check(on.start?.on === 1 && on.me === 0, "shielded: 1 for the player, 0 for a monster", show([on.start, on.me]));
for (const way of ["melee", "area", "direct"]) {
  check(on[way]?.hp === 100 && on[way].on === 1, `${way}: no health is lost`, show(on[way]));
  check(on.hit[way] === 1, `${way}: the monster counts it as a hit`, on.hit[way]);
  check(on[way]?.poison === 0, `${way}: the poison that comes with it does not take hold`, show(on[way]));
}
check(on.effect?.poison === 1, "poison without a blow takes hold", show(on.effect));
check(on.effect_over?.hp === 100 && on.effect_over.on === 1, "and what it does meets the shielding", show(on.effect_over));
for (const way of ["drain", "take", "set"]) check(on[way]?.hp === 100 && on[way].on === 1, `${way}: health taken without a blow meets it too`, show(on[way]));
check(on.break?.on === 0 && on.break.hp < 100, "a blow that breaks it: the rest goes on to him", show(on.break));
check(on.break?.poison === 1 && on.hit.break === 1, "and so is the poison", show(on.break));
check(on.after?.hp < on.break?.hp, "after that he is hurt as ever", show(on.after));
const taken = on.out.map((l) => l.match(/shielding takes ([\d.]+) of/)).filter(Boolean).reduce((a, m) => a + Number(m[1]), 0);
check(Math.abs(taken - 100) < 0.5, "it took 100 points in all, none twice", taken);
const own = on.out.findIndex((l) => /player's shield takes/.test(l)), broke = on.out.findIndex((l) => /shielding takes .*broken/.test(l));
check(broke >= 0 && own > broke, "the character's own shield is not touched before the shielding is broken", `${own} ${broke}`);
const m = (on.out[broke] ?? "").match(/takes ([\d.]+) of ([\d.]+)/), o = (on.out[own] ?? "").match(/takes [\d.]+ of ([\d.]+)/);
check(m && o && Math.abs(m[2] - m[1] - o[1]) < 0.2, "and gets exactly what was left", show([on.out[broke], on.out[own]]));

const off = striker("--shielding", "0");
check(off.start?.on === 0 && off.out.some((l) => /player's shield takes 20/.test(l)) && off.melee?.poison === 1 && off.hit.melee === 1 && off.set?.hp === 85, "without it: hurt, poisoned and drained", show(off.melee));
check(!off.out.some((l) => /shielding (takes|keeps)/i.test(l)), "without it: not a word of it", "");

// The mutants themselves, with their models for the blows: H9_GAME's, if it is there
for (const name of ["burner_mutant", "crawler_mutant", "ravager_mutant_acid", "revenant_mutant", "zombie", "stealth_mutant", "shambler_mutant", "brute_mutant", "boss_mech", "skeleton", "spider"]) {
  const args = [`monsters/${name}`, "--time", "45", "--at", "72", "-v", "--models", join(paths.H9_GAME, "ts"), "--health", "100"];
  const s = run(...args, "--shielding", "100000"), bare = run(...args.slice(0, -1), "100000", "--shielding", "0");
  const hurt = (o) => o.filter((l) => /player hit for|player's shield takes/.test(l)).length, n = (o, re) => o.filter((l) => re.test(l)).length;
  const took = n(s, /player's shielding takes/), kept = n(s, /combat shielding keeps/);
  console.log(`     ${name}: shielding took ${took} blows, kept off ${kept} effects; without it ${hurt(bare)} blows`);
  if (hurt(bare) || took) check(took > 0 && hurt(s) === 0, `${name}: every blow meets the shielding`, `${took} taken, ${hurt(s)} went round it`);
}
console.log(`${pass} of ${pass + fail} pass`);
process.exit(fail ? 1 : 0);
