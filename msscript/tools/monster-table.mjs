// The table of docs/MSSCRIPT_MONSTERS.txt: every monster's numbers, from its script as the game runs it.
//
//   node tools/monster-table.mjs            prints the table
//   node tools/monster-table.mjs --write    puts it into docs/MSSCRIPT_MONSTERS.txt, between the two marker lines
//   node tools/monster-table.mjs --check    exit code 1 when that file's table is not what the scripts say
//
// Each monster is run in build/msharness.exe (node build.mjs harness) under a small script that includes it and, some seconds
// after the spawn, says its health, XP, race and size; --takedmg says what each kind of damage does to it. The
// player is too far away to be seen (--at), so a monster that fades or burrows in a fight shows its everyday numbers. What a script
// rolls ($rand) is read from its text, so that the table is the same each time. The attacks are the script's own constants:
// DMG, DOT, DAMAGE or FREQ in the name, and only those the script uses. Which maps a mutant turns up on is lurkers.cpp's s_Kinds.
import { readFileSync, writeFileSync, mkdtempSync, mkdirSync, rmSync, existsSync } from "node:fs";
import { join, dirname } from "node:path";
import { tmpdir } from "node:os";
import { execFile } from "node:child_process";
import { promisify } from "node:util";
import { fileURLToPath } from "node:url";
import { scriptDirs } from "../paths.mjs";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
const DOC = join(ROOT, "../docs/MSSCRIPT_MONSTERS.txt");
const BEGIN = "---- TABLE: node msscript/tools/monster-table.mjs --write ----";
const END = "---- END OF THE TABLE ----";
const TYPES = ["pierce", "slash", "blunt", "lightning", "fire", "cold", "poison", "holy"];

const world = readFileSync(join(ROOT, "src/host/world.cpp"), "latin1");
const listed = world.slice(world.indexOf("#define MSHOST_MONSTERS"), world.indexOf("static bool s_MapStarted"));
const monsters = [...new Set([...listed.matchAll(/monsters\/\w+/g)].map((m) => m[0]))];
// the Crystal kinds, which only a map places (adv_space_asteroid: its info_ms_spawn entities), before the bosses
monsters.push("monsters/skeleton_mutant_crystal", "monsters/brute_mutant_crystal", "monsters/crawler_mutant_crystal");
monsters.push("monsters/lobber_mutant", "monsters/lobber_mutant_crystal"); // the rock thrower and its Crystal kind
monsters.push("monsters/boss_mech", "monsters/boss_cyclopus", "monsters/boss_insanecancer", "monsters/boss_tubequeen"); // an info_ms_boss names them
const kinds = new Map([...readFileSync(join(ROOT, "src/plugin/lurkers.cpp"), "latin1")
  .matchAll(/\{"(monsters\/\w+)", (\d+), (\d+), (true|false)(?:, -?\d+)*\}/g)].map((m) => [m[1], { city: +m[2], other: +m[3], big: m[4] === "true" }]));

// A script and what it includes, nearest first, without its comments. Only ours: Classic's bases have no monster's numbers
const textOf = (name, dir = "scripts") => readFileSync(join(ROOT, dir, name + ".script"), "latin1").replace(/\/\/.*$/gm, "");
const bases = ["base_monster", "base_monster_shared", "base_npc", "skeleton_base", "spider_base"].map((n) => textOf("monsters/" + n, "scripts-classic")).join("\n");
function chain(name, seen = []) {
  if (seen.some((s) => s.name === name) || !existsSync(join(ROOT, "scripts", name + ".script"))) return seen;
  const text = textOf(name);
  seen.push({ name, text });
  for (const m of text.matchAll(/^\s*#include\s+(?:\[[^\]]*\]\s*)*(\S+)/gm)) if (!/base_npc_attack/.test(m[1])) chain(m[1], seen);
  return seen;
}
const clean = (v) => v.trim().replace(/^['"](.*)['"]$/, "$1");
const range = (v) => { const m = /^\$randf?\(\s*([\d.]+)\s*,\s*([\d.]+)\s*\)$/.exec(v); return m ? `${+m[1]}-${+m[2]}` : /^[\d.]+%?$/.test(v) ? String(parseFloat(v)) : null; };
// The value a name has in the scripts: the nearest script's
function valueOf(scripts, name) {
  for (const s of scripts) {
    const all = [...s.text.matchAll(new RegExp(`(?:^|\\))[ \\t]*(?:const|setvard?|local)[ \\t]+${name}[ \\t]+(.+?)[ \\t]*\\r?$`, "gm"))];
    if (all.length) return clean(all[0][1]);
  }
  return null;
}
function rolled(scripts, command) {
  for (const s of scripts) {
    const m = new RegExp(`^[ \\t]*${command}[ \\t]+(.+?)[ \\t]*\\r?$`, "m").exec(s.text);
    if (!m) continue;
    let v = clean(m[1]);
    for (let i = 0; i < 4 && /^[A-Z_0-9]*[A-Z_][A-Z_0-9]*$/.test(v); i++) v = valueOf(scripts, v) ?? "";
    return range(v);
  }
  return null;
}
function attacks(scripts) {
  const names = new Set(), all = scripts.map((s) => s.text).join("\n"), used = all + bases;
  for (const s of scripts)
    for (const m of s.text.matchAll(/^[ \t]*(?:const|setvard?)[ \t]+(\w*(?:DMG|DOT|DAMAGE|FREQ)\w*)[ \t]/gm)) names.add(m[1]);
  const out = [];
  for (const n of names) {
    if (/FLINCH|IDLE|SOUND|SND|TYPE|EFFECT|LOOK|THRESHOLD|UPDATE|DOT_DURATION|NEXT_|LSHIELD_FREQ/.test(n)) continue;
    const defined = [...used.matchAll(new RegExp(`(?:const|setvard?)[ \\t]+${n}\\b`, "g"))].length;
    if ([...used.matchAll(new RegExp(`\\b${n}\\b`, "g"))].length <= defined) continue; // nothing uses it
    const v = range(valueOf(scripts, n) ?? "");
    if (v !== null && v !== "0") out.push([n, v]);
  }
  return out.flatMap(([n, v]) => { // X_LOW and X_HIGH are one number
    if (n.endsWith("_HIGH") && out.some(([o]) => o === n.replace(/HIGH$/, "LOW"))) return [];
    const high = n.endsWith("_LOW") && out.find(([o]) => o === n.replace(/LOW$/, "HIGH"));
    return [high ? `${n}/HIGH ${v}-${high[1]}` : `${n} ${v}`];
  });
}

const work = mkdtempSync(join(tmpdir(), "h9stat-"));
mkdirSync(join(work, "h9stat"));
const PRINT = ["name", "hp", "xp", "race", "width", "height"];
async function run(name) {
  const short = name.replace("monsters/", "");
  const say = PRINT.map((p) => `\tstradd L_T "|"\n\tstradd L_T $get(ent_me,${p === "hp" ? "maxhp" : p})\n`).join("");
  writeFileSync(join(work, "h9stat", short + ".script"), `#include ${name}\n{ game_spawn\n\tcallevent 4.0 h9stat_print\n}\n{ h9stat_print\n\tlocal L_T "H9STAT"\n${say}\tinfomsg all L_T L_T\n}\n`);
  let out;
  try {
    out = (await promisify(execFile)(join(ROOT, "build/msharness.exe"), ["h9stat/" + short, "--time", "8", "--at", "8000", "--takedmg", "--dir", work, ...scriptDirs.flatMap((d) => ["--dir", d])],
      { cwd: work, encoding: "latin1", maxBuffer: 64 << 20, windowsHide: true })).stdout;
  } catch (e) { out = e.stdout ?? ""; }
  const m = /H9STAT\|([^\r\n]*)/.exec(out);
  if (!m) throw new Error(`${name}: the harness did not say its numbers`);
  const r = Object.fromEntries(m[1].split("|").map((v, i) => [PRINT[i], v]));
  const t = out.split(/\r?\n/).find((l) => l.startsWith(`HARNESS takedmg ${r.name} `)) ?? "";
  r.take = Object.fromEntries(TYPES.map((k) => [k, parseFloat(new RegExp(` ${k} ([\\d.]+)`).exec(t)?.[1] ?? "NaN")]));
  return r;
}

// A toxic, acid or alpha kind of a hive mutant includes its monster and then monsters/mutant_variant_*, whose npc_spawn sets the
// health and XP last: that script is read right after the kind's own, before the monster's
const ordered = (scripts) => [scripts[0], ...scripts.slice(1).filter((s) => /mutant_variant_/.test(s.name)), ...scripts.slice(1).filter((s) => !/mutant_variant_/.test(s.name))];
const rows = [];
try {
  const told = new Map(), left = [...monsters]; // four at a time: each start of the harness loads every monster
  await Promise.all([1, 2, 3, 4].map(async () => { for (let n; (n = left.shift()); ) told.set(n, await run(n)); }));
  for (const name of monsters) {
    const scripts = ordered(chain(name)), r = told.get(name), said = rolled(scripts, "hp"), hp = said?.includes("-") ? said : String(+r.hp);
    const [low, high = low] = hp.split("-").map(Number);
    if (+r.hp < low - 1 || +r.hp > high + 1) throw new Error(`${name}: ${r.hp} health in the harness, ${hp} in the script`);
    const base = range(valueOf(scripts, "NPC_BASE_EXP") ?? "") ?? rolled(scripts, "setvard?[ \\t]+NPC_GIVE_EXP");
    const gold = range(valueOf(scripts, "OVR_DROP_GOLD_AMT") ?? "") ?? rolled(scripts, "gold") ?? (valueOf(scripts, "DROP_GOLD_MAX") ? `0 or ${valueOf(scripts, "DROP_GOLD_MIN")}-${valueOf(scripts, "DROP_GOLD_MAX")}` : "-");
    rows.push({ name, r, hp, base, gold, kind: high >= 3000 ? "boss" : high >= 200 ? "tough" : "fodder", hits: attacks(scripts), at: kinds.get(name) });
  }
} finally { rmSync(work, { recursive: true, force: true }); }

const pad = (cells, widths) => cells.map((c, i) => (i ? String(c).padStart(widths[i]) : String(c).padEnd(widths[i]))).join("  ").trimEnd();
const table = (head, body) => { const w = head.map((h, i) => Math.max(h.length, ...body.map((b) => String(b[i]).length))); return [pad(head, w), w.map((n) => "-".repeat(n)).join("  "), ...body.map((b) => pad(b, w))]; };
const wrap = (words, first, rest) => { const out = []; let line = first; for (const w of words) { if (line.length + w.length > 138) { out.push(line.trimEnd()); line = rest; } line += w + "   "; } out.push(line.trimEnd()); return out; };
const size = (v) => Math.round(+v);
const lines = [
  "BODY. The script is msscript/scripts/monsters/<script>.script. XP is what a kill is worth with one player on the server.", "",
  ...table(["Name", "script", "health", "XP set", "XP", "credits", "kind", "race", "wide", "tall"],
    rows.map((x) => [x.r.name, x.name.replace("monsters/", ""), x.hp, x.base ?? "-", size(x.r.xp), x.gold, x.kind, x.r.race, size(x.r.width), size(x.r.height) || rolled(chain(x.name), "height")])), "",
  "DAMAGE TAKEN (takedmg). 1 is the full damage, 0.5 half, 2 double, 0 none.", "",
  ...table(["Name", "pierce", "slash", "blunt", "shock", "thermal", "cryo", "poison", "holy"], rows.map((x) => [x.r.name, ...TYPES.map((t) => x.r.take[t])])), "",
  "WHERE THE MUTANTS TURN UP BY THEMSELVES. The numbers are weights: 12 comes three times as often as 4. 0 is never.", "",
  ...table(["Name", "roleplay maps", "other modes", "needs a wide spot"], rows.filter((x) => x.at).map((x) => [x.r.name, x.at.city, x.at.other, x.at.big ? "yes" : "no"])), "",
  "THE ATTACKS' CONSTANTS, as they are named in the script. DMG and DAMAGE: one hit. DOT: each second or tick. FREQ: seconds between two.", "",
  ...rows.flatMap((x) => wrap(x.hits.length ? x.hits : ["(in the script it is built on)"], x.r.name.padEnd(22) + "  ", " ".repeat(24))),
];
const text = lines.join("\n");
const mode = process.argv[2];
if (!mode) console.log(text);
else {
  const doc = readFileSync(DOC, "latin1"), nl = doc.includes("\r\n") ? "\r\n" : "\n";
  const a = doc.indexOf(BEGIN), b = doc.indexOf(END);
  if (a < 0 || b < a) throw new Error("the marker lines are not in " + DOC);
  const now = doc.slice(0, a) + [BEGIN, "", text, "", ""].join("\n").replace(/\n/g, nl) + doc.slice(b);
  if (mode === "--write") { writeFileSync(DOC, now, "latin1"); console.log("written:", rows.length, "monsters"); }
  else { console.log(now === doc ? `the table is right: ${rows.length} monsters` : "the table is OLD: node tools/monster-table.mjs --write"); process.exitCode = now === doc ? 0 : 1; }
}
