// The relay sheet's build (G3c's, moved here by G3d): the forge's `map --compile` (packs/forge/bin.mjs) step by step, with relay.mjs's signalEntities (the doors'
// lamps and the HUD hints, which the forge cannot write) added to the map before the compile. Same checks after:
// map-check (xash), map-reach and compare against the sheet.
//   node msscript/maps/strike_mars/build.mjs <out.map> [--no-compile]       (VHLT_DIR: the map compilers' folder)
// From msscript/paths.mjs: SMAK_FORGE (a SMAK checkout with packs/forge; default SMAK_DIR when it has the pack, else
// smak-wt/forge beside this repository), H9_GAME (the game folder whose ts and valve hold the WADs and models; default
// the repository's H9XASH), VHLT_DIR. build.sh runs it under the heavy-job lock.
import { readFileSync, writeFileSync } from "node:fs";
import { spawnSync } from "node:child_process";
import { join, dirname, resolve } from "node:path";
import { pathToFileURL, fileURLToPath } from "node:url";
const HERE = dirname(fileURLToPath(import.meta.url));
const { paths } = await import(pathToFileURL(join(HERE, "../../paths.mjs")));
const KIT = paths.SMAK_FORGE.replaceAll("\\", "/"), F = KIT + "/packs/forge/";
const SHEET = join(HERE, "relay.json"), GAME = paths.H9_GAME.replaceAll("\\", "/");
const imp = (p) => import(pathToFileURL(p));
const { forge, loadSheet } = await imp(F + "sheets.mjs");
const { check } = await imp(F + "checks.mjs");
const { planToMap } = await imp(F + "export-map.mjs");
const { writeMap, pointEntity } = await imp(KIT + "/make/maps/source.mjs");
const { checkPlan, wadTextureNames } = await imp(KIT + "/check/maps/plan.mjs");
const { compileMap, compileSummary } = await imp(KIT + "/make/maps/compile.mjs");
const { compare, readPlace, gameFiles } = await imp(F + "compare.mjs");
const { signalEntities, MUSIC } = await imp(join(HERE, "relay.mjs")); // (it writes relay.json again first)
const out = process.argv[2], games = [GAME + "/ts", GAME + "/valve"], noCompile = process.argv.includes("--no-compile");
const plan = forge(loadSheet(SHEET), 1);
const bad = check(plan).filter((c) => !c.ok);
if (bad.length) { for (const c of bad) console.log(`  FAULT ${c.id}: ${c.faults.slice(0, 3).join(" / ")}`); process.exit(1); }
const { wads, sizes, modelBox } = gameFiles(games);
const { map, facts, warnings, errors, wads: names } = planToMap(plan, { wads, props: true, detail: true, sizes, modelBox });
const extra = signalEntities(plan);
for (const e of extra) { const { classname, origin, ...keys } = e; map.entities.push(pointEntity(classname, origin, keys)); }
// MU: the strike's music (relay.mjs MUSIC): worldspawn's ms_music, and the music key of the arena, boss or hold of each name
const { explore, ...fights } = MUSIC;
if (explore) map.worldspawn.ms_music = explore;
const FIGHTS = new Set(["func_ms_arena", "info_ms_arena", "info_ms_boss", "info_ms_hold", "func_ms_hold"]);
for (const [name, track] of Object.entries(fights)) {
  const hit = map.entities.filter((e) => FIGHTS.has(e.classname) && e.targetname === name);
  if (hit.length !== 1) { console.log(`  ERROR: MUSIC names ${name}, which is ${hit.length ? "more than one" : "no"} arena, boss or hold of the map`); process.exit(1); }
  hit[0].music = track;
}
console.log(`  music: exploring ${explore}; ${Object.entries(fights).map(([n, t]) => `${n} ${t}`).join(", ")}`);
writeFileSync(out, writeMap(map));
for (const f of facts) console.log(`  ${f}`);
// the forge's warnings about names its map lacked: those signalEntities adds are no longer missing
const added = new Set(extra.map((e) => e.targetname));
for (const w of warnings) { const m = w.match(/its (?:target|killtarget) (\S+) names nothing/); console.log(`  WARN: ${w}${m && added.has(m[1]) ? "  (added by signalEntities)" : ""}`); }
for (const e of errors) console.log(`  ERROR: ${e}`);
console.log(`wrote ${out}; ${extra.length} entities added by signalEntities`);
if (errors.length) process.exit(1);
const textures = names.flatMap((n) => wadTextureNames(readFileSync(wads[n])));
const looked = checkPlan(map, { textures, engine: "xash" });
for (const w of looked.warnings) console.log(`  plan warning: ${w}`);
for (const e of looked.errors) console.log(`  plan ERROR: ${e}`);
if (looked.errors.length || noCompile) process.exit(looked.errors.length ? 1 : 0);
const result = compileMap(out, { wads: names.map((n) => wads[n]) });
console.log(compileSummary(result));
if (result.leak) console.log(`  LEAK from ${JSON.stringify(result.leak.entity)} at ${JSON.stringify(result.leak.at)}`);
if (!result.bsp) { console.log("FAIL: no .bsp"); process.exit(1); }
const smak = (rest) => { const r = spawnSync(process.execPath, [join(KIT, "bin", "smak.mjs"), ...rest], { encoding: "utf8" }); const lines = (r.stdout ?? "").trim().split("\n"), last = lines.filter((l) => /^(PASS|FAIL)\b/.test(l)).pop() ?? lines.pop(); console.log(`  smak ${rest[0]}: ${last}`); return r.status === 0; };
const ok = [smak(["map-check", result.bsp, "--engine", "xash", ...games.flatMap((g) => ["--game", g])]), smak(["map-reach", result.bsp])].every(Boolean);
const held = compare(plan, readPlace(result.bsp), { file: result.bsp, made: { sizes, modelBox, props: true, detail: true } });
for (const f of held.faults) console.log(`  compare FAULT ${f}`);
for (const n of held.notes) console.log(`  compare NOTE  ${n}`);
for (const w of held.warnings) console.log(`  compare WARN  ${w}`);
console.log(`  compare: ${held.ok ? "PASS: the map is the sheet's place" : `FAIL: ${held.faults.length} faults against the sheet`}`);
const all = ok && held.ok && !result.leak;
console.log(all ? `PASS: ${result.bsp} compiled with no leak; map-check, map-reach and compare pass` : `FAIL: ${result.bsp}: see the lines above`);
process.exit(all ? 0 : 1);
