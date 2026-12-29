// How far the monsters are heard, in the harness: each step their models' walks call, a cry, a loop, in the open and behind a
// wall (src/host/sounds.cpp). The harness prints every sound as a player's game gets it: its volume and the units at which it
// has faded out. No step may carry past its reach, and none may be sent for the whole map: the stealth mutant's were ("playsound
// 0 10 a.wav b.wav": the second file was read as attenuation 0).
//   node test/sounds.mjs [--exe <msharness.exe>] [--say]   (build the harness first: node build.mjs harness)
import { spawnSync } from "node:child_process";
import { readdirSync, readFileSync, existsSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { scriptDirs } from "../paths.mjs";

const HERE = dirname(fileURLToPath(import.meta.url));
const at = process.argv.indexOf("--exe");
const exe = at > 0 ? process.argv[at + 1] : join(HERE, "../build/msharness.exe");
const say = process.argv.includes("--say");
if (!existsSync(exe)) { console.log(`FAIL there is no ${exe}: node build.mjs harness`); process.exit(1); }
let pass = 0, fail = 0;
const check = (ok, what) => { if (!ok || say) console.log(`${ok ? "PASS" : "FAIL"} ${what}`); ok ? pass++ : fail++; };

const dirs = scriptDirs.flatMap((d) => ["--dir", d]);
// the game's sounds: how long each is, and whether it loops
const wavs = ["ts", "valve"].map((d) => join(HERE, "../../H9XASH", d, "sound")).filter(existsSync).flatMap((d) => ["--wavs", d]);
// One monster standing still: [second, event] pairs called on it, [second, units] pairs where the player stands from then on
// (the monster is `ahead` of where he starts). Every sound the player's game got. One run does all of a monster: starting a
// fresh program takes a virus scanner's time.
const run = (script, { at: ahead = 100, events = [], moves = [], extra = [], time = 5 } = {}) => {
  const args = [script, ...dirs, ...wavs, "--sounds", "--still", "--at", String(ahead), "--time", String(time), "--health", "100000",
    ...events.flatMap(([t, e]) => ["--event", String(t), e]), ...moves.flatMap(([t, x]) => ["--move", String(t), String(x)]), ...extra];
  const r = spawnSync(exe, args, { encoding: "latin1", timeout: 120000 });
  return [...(r.stdout ?? "").matchAll(/^HARNESS heard ([\d.]+) (\S+) #\d+ channel (\d+) volume ([\d.]+) reach (\S+) at (\d+) to (him|all)( stop| volume| once)?/gm)]
    .map((m) => ({ t: +m[1], file: m[2], channel: +m[3], volume: +m[4], reach: m[5] === "map" ? Infinity : +m[5], at: +m[6], to: m[7], what: (m[8] ?? " play").trim() }));
};
const isStep = (s) => /step/i.test(s.file) || /^debris\/flesh/.test(s.file);
const between = (list, from, to) => list.filter((s) => s.t >= from && s.t < to);

// Every monster with step events: script, its events, how far it may carry
const HEAVY = 402, LIGHT = 257; // a step's reach, and what the network's rounding adds
const walkers = [
  ["monsters/stealth_mutant", ["run_step", "walk_step"], LIGHT],
  ["monsters/zombie", ["walk_step1", "walk_step2"], LIGHT],
  ["monsters/crawler_mutant", ["crawl_step"], LIGHT],
  ["monsters/burner_mutant", ["monster_walk_step", "monster_run_step"], LIGHT],
  ["monsters/tube_mutant", ["frame_step"], LIGHT],
  ["monsters/huge_mutant", ["walk_step1", "walk_step2"], HEAVY],
  ["monsters/great_shambler_mutant", ["walk_step"], HEAVY],
  ["monsters/boss_mech", ["frame_step1_land", "frame_step2_land"], HEAVY],
];
for (const [script, events, most] of walkers) {
  // near by from 2 s on, past its reach from 6 s on
  const all = run(script, { time: 10, moves: [[5.5, 100 - most - 60]], events: [...events.map((e, i) => [2 + i, e]), ...events.map((e, i) => [6 + i, e])] }).filter(isStep);
  const near = between(all, 1.9, 5.4), far = between(all, 5.9, 99);
  const worst = Math.max(0, ...all.map((s) => s.reach)), loud = Math.max(0, ...near.map((s) => s.volume));
  check(near.length > 0, `${script}: its steps are heard close by (${near.length})`);
  check(worst <= most, `${script}: its steps carry ${worst === Infinity ? "over the whole map" : worst + " units"} (at most ${most}), volume ${loud}`);
  check(!all.some((s) => s.to === "all"), `${script}: each player gets the steps for himself`);
  check(far.length === 0, `${script}: past ${most} units its steps are not heard (${far.length})`);
}
// Behind a wall a step carries 0.35 of its way: 87 units
const walled = run("monsters/zombie", { at: 70, time: 8, moves: [[4, -60]], events: [[2, "walk_step1"], [5, "walk_step1"]], extra: ["--wall", "40"] }).filter(isStep);
check(between(walled, 1.9, 3).length === 1 && walled[0].volume < 0.2, `a step close behind a wall is faint (${walled[0]?.volume})`);
check(between(walled, 4.9, 9).length === 0, "a step at 130 units behind a wall is not heard");
// The cvar
check(run("monsters/zombie", { at: 60, events: [[2, "walk_step1"]], extra: ["--cvar", "msscript_stepreach", "0"] }).filter(isStep).length === 0, "msscript_stepreach 0: no steps");
check(run("monsters/zombie", { at: 400, events: [[2, "walk_step1"]], extra: ["--cvar", "msscript_stepreach", "2"] }).filter(isStep).length === 1, "msscript_stepreach 2: a step is heard at 400 units");

// A loop (the Brute's breath attack) begins and ends as the player comes and goes, and is softer behind a wall
{
  const breath = [[2, "do_breath_attack"]];
  const loops = (list) => list.filter((s) => s.file === "ambience/steamjet1.wav" && s.channel === 2); // on channel 1 the same file is its beginning, once
  const open = loops(run("monsters/brute_mutant", { at: 200, time: 9, moves: [[3, -2000], [4, 0]], events: breath }));
  const starts = open.filter((s) => s.what === "play").length, stops = open.filter((s) => s.what === "stop").length;
  check(starts === 2 && stops === 2, `the Brute's breath begins twice (${starts}) and ends twice (${stops}) for a player who goes away and comes back while it lasts`);
  const loud = (list) => Math.max(0, ...list.filter((s) => s.what !== "stop").map((s) => s.volume));
  const wall = loops(run("monsters/brute_mutant", { at: 200, time: 9, events: breath, extra: ["--wall", "100"] }));
  check(wall.length > 0 && loud(wall) < loud(open) * 0.6, `the Brute's breath is softer behind a wall (${loud(wall)} for ${loud(open)})`);
  check(![...open, ...wall].some((s) => s.to === "all" && s.what !== "stop"), "each player gets the loop for himself (its end goes to all)");
}

// No script of ours gives a playsound that is no playrandomsound a file where the attenuation stands
const files = (d) => readdirSync(d, { withFileTypes: true }).flatMap((e) => e.isDirectory() ? files(join(d, e.name)) : e.name.endsWith(".script") ? [join(d, e.name)] : []);
const wrong = [];
for (const f of files(join(HERE, "../scripts")))
  readFileSync(f, "latin1").split("\n").forEach((line, i) => {
    const m = /(?:^|\s)(?:sv)?playsound\s+(.*)/.exec(line.split("//")[0]);
    const a = m ? m[1].match(/"[^"]*"|\$\w+\([^)]*\)|\S+/g) ?? [] : [];
    if (a.length > 3 && !/^-?[\d.]+$/.test(a[3])) wrong.push(`${f.split(/[\\/]/).pop()}:${i + 1}`);
  });
check(wrong.length === 0, `no playsound names a second file for its attenuation (${wrong.join(", ") || "none"})`);
console.log(`${pass} of ${pass + fail} pass`);
process.exit(fail || !pass ? 1 : 0);
