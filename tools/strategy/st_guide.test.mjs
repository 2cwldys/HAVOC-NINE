// STRATEGY's goals and hints without a game: include\st_guide.inc itself, turned into JavaScript, run against the cases below, and the texts of
// st_guide.sma against what a message holds.
//
//   node --test tools/strategy/st_guide.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (f) => fs.readFileSync(path.join(ROOT, f), "latin1");

function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
  t = t.replace(/^native .*;$/gm, "");
  t = t.replace(/^#if .*$|^\s*#endinput.*$|^#endif.*$/gm, "").replace(/^#define _\w+_included\s*$/gm, "");
  t = t.replace(/^#define (\w+)\s+(-?\d+)\s*$/gm, "const $1 = $2;");
  t = t.replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, name, args) =>
    "function " + name + "(" + args.split(",").map((a) => a.trim().replace(/^bool:/, "")).filter(Boolean).join(", ") + ")");
  t = t.replace(/\bnew bool:/g, "let ").replace(/\bnew /g, "let ");
  t = t.replace(/\(([^()]+)\) \/ (\w+)/g, "Math.trunc(($1) / $2)");
  if (/\bstock\b|\b(bool|Float):|#\s*\w/.test(t)) throw new Error("the include holds something this test cannot turn into JavaScript");
  const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
  return new Function(t + "\nreturn {" + names.join(", ") + "};")();
}

const G = toJs(read("src/include/st_guide.inc"));
const cost = (source, dist, more = 0) => G.St_GoalCost(source, dist, more);

test("the order of the goals: the zone he takes, the bare base, the wounded, the commander, a threat, the zones, the rest", () => {
  const near = [G.ST_GS_HERE, G.ST_GS_CHAIR, G.ST_GS_ROLE, G.ST_GS_ORDER, G.ST_GS_AI, G.ST_GS_THREAT, G.ST_GS_ZONE, G.ST_GS_LAST].map((s) => cost(s, 800));
  for (let i = 1; i < near.length; i++) assert.ok(near[i - 1] < near[i], `${i}: ${near}`);
});

test("a person's order holds across the map, against any zone beside him; the AI's gives way to a zone much nearer", () => {
  assert.ok(cost(G.ST_GS_ORDER, 20000) < cost(G.ST_GS_ZONE, 0));
  assert.ok(cost(G.ST_GS_AI, 5000) < cost(G.ST_GS_ZONE, 1000));
  assert.ok(cost(G.ST_GS_AI, 9000) > cost(G.ST_GS_ZONE, 1000));
});

test("a threat too far off is for others; nothing to do comes after everything else", () => {
  assert.equal(cost(G.ST_GS_THREAT, G.ST_GG_THREAT_FAR + 1), G.ST_GG_NEVER);
  assert.ok(cost(G.ST_GS_THREAT, G.ST_GG_THREAT_FAR) < G.ST_GG_NEVER);
  assert.ok(cost(G.ST_GS_LAST, 0) > cost(G.ST_GS_ZONE, 30000));
});

test("the field before the enemy's base, an open zone before a held one, and a side spreads", () => {
  assert.ok(G.St_GoalZone(true, false, 0) > G.St_GoalZone(false, true, 6));
  assert.ok(G.St_GoalZone(false, true, 0) > G.St_GoalZone(false, false, 0));
  assert.equal(G.St_GoalZone(false, false, 2), 0);
  assert.equal(G.St_GoalZone(false, false, 7), 2 * G.ST_GG_CROWD);
});

test("a goal stays: only a clearly better one takes its place", () => {
  assert.equal(G.St_GoalChanges(false, 0, 99999, 0, false), true, "it is done");
  assert.equal(G.St_GoalChanges(true, 3000, 3000 - G.ST_GG_BETTER + 1, 20, true), false);
  assert.equal(G.St_GoalChanges(true, 3000, 3000 - G.ST_GG_BETTER, 20, true), true);
  assert.equal(G.St_GoalChanges(true, 3000, 3000 - G.ST_GG_BETTER, 3, true), false, "he only just got it");
  assert.equal(G.St_GoalChanges(true, 9000, 9000 - G.ST_GG_MUCH, 3, true), true);
  assert.equal(G.St_GoalChanges(true, 3000, 2400, G.ST_GG_AFTER + 1, false), true, "he does not go there");
  assert.equal(G.St_GoalChanges(true, 3000, 2400, G.ST_GG_AFTER + 1, true), false, "he does");
  assert.equal(G.St_GoalChanges(true, cost(G.ST_GS_ZONE, 100), cost(G.ST_GS_ROLE, 500), 0, true), true, "somebody bleeds beside him");
});

test("walking between two zones he never goes back and forth", () => {
  let mine = "a", changes = 0;
  for (let t = 0; t < 200; t++) { // he sways about the middle, 1000 units each way
    const x = 4000 + 1000 * Math.sin(t / 5), a = cost(G.ST_GS_ZONE, Math.round(x)), b = cost(G.ST_GS_ZONE, Math.round(8000 - x));
    const now = mine === "a" ? a : b, best = Math.min(a, b);
    if (best < now && G.St_GoalChanges(true, now, best, 20, true)) { mine = mine === "a" ? "b" : "a"; changes++; }
  }
  assert.ok(changes <= 13, `${changes} changes`); // each a real 1500 units
});

test("of two frames beside each other he keeps the one he builds", () => {
  const his = cost(G.ST_GS_ROLE, G.St_GoalWork(1500, true)), other = cost(G.ST_GS_ROLE, G.St_GoalWork(300, false));
  assert.equal(G.St_GoalChanges(true, his, other, 30, false), false);
  assert.equal(G.St_GoalWork(G.ST_GG_ROLE_KEEP + 1, true), G.ST_GG_ROLE_KEEP + 1);
});

test("a held zone is threatened by three seen, and no longer once none is", () => {
  assert.deepEqual([0, 1, 2, 3].map((n) => G.St_GoalThreat(n, false)), [false, false, false, true]);
  assert.deepEqual([0, 1].map((n) => G.St_GoalThreat(n, true)), [false, true]);
});

test("a zone he can work at", () => {
  assert.equal(G.St_GoalLinked(0, 0), true);
  assert.equal(G.St_GoalLinked(6, 1), false);
  assert.equal(G.St_GoalLinked(6, 4), true);
});

test("hints: a seat's at once, the others in turn, none twice in a row nor more than twice a map", () => {
  assert.equal(G.St_HintSends(G.ST_HINT_RING, 5, -1, 0), false);
  assert.equal(G.St_HintSends(G.ST_HINT_RING, G.ST_HINT_GAP, -1, 0), true);
  assert.equal(G.St_HintSends(G.ST_HINT_DRIVER, 0, -1, 0), true);
  assert.equal(G.St_HintSends(G.ST_HINT_DRIVER, 100, G.ST_HINT_AGAIN - 1, 1), false);
  assert.equal(G.St_HintSends(G.ST_HINT_DRIVER, 100, G.ST_HINT_AGAIN, 1), true);
  assert.equal(G.St_HintSends(G.ST_HINT_DRIVER, 999, 999, G.ST_HINT_MAP), false);
  for (let h = 1; h <= G.ST_HINT_KINDS; h++) assert.ok(G.St_HintMost(h) >= 1 && G.St_HintMost(h) <= 9);
  assert.ok(G.ST_HINT_KINDS <= 30, "the game's store holds 30");
});

test("the hints' numbers are used once each", () => {
  const ids = Object.entries(G).filter(([k, v]) => /^ST_HINT_(?!GAP|AGAIN|MAP|KINDS)/.test(k)).map(([, v]) => v).sort((a, b) => a - b);
  assert.deepEqual(ids, ids.map((_, i) => i + 1));
  assert.equal(ids.length, G.ST_HINT_KINDS);
});

test("the client knows the same goals", () => {
  const h = read("reTS/cl_dll/h9_stgoal_v2.h");
  const list = /G_NONE = 0,([\s\S]*?)G_KINDS/.exec(h)[1].match(/G_\w+/g).map((s) => s.slice(2));
  list.forEach((name, i) => assert.equal(G["ST_GOAL_" + name], i + 1, name));
  assert.equal(list.length, G.ST_GOAL_KINDS);
});

test("each hint's text fits a message, and names only keys the client knows", () => {
  const src = read("src/st_guide.sma"), keys = new Set([...read("reTS/cl_dll/h9_stgoal_v2.h").matchAll(/\{'(\w)', "/g)].map((m) => m[1]));
  assert.ok(keys.size >= 12);
  const part = src.slice(src.indexOf("/// The keys of the seat he has just taken."), src.indexOf("/* ---- the clock"));
  for (const [, s] of part.matchAll(/"((?:[^"\\\n]|\\.)*)"/g)) {
    assert.ok(s.length <= 150, `${s.length}: ${s}`);
    for (const [, k] of s.matchAll(/\{(\w)\}/g)) assert.ok(keys.has(k), `{${k}} in ${s}`);
  }
});

test("the three copies are the same", () => {
  for (const f of ["st_guide.sma", "include/st_guide.inc"])
    for (const d of ["AMXMODX/plugins/", "H9XASH/ts/addons/amxmodx/scripting/"]) assert.equal(read(d + f), read("src/" + f), d + f);
});
