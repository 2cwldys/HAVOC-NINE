// STRATEGY's medpack heal rules without a game: include\st_medic.inc itself, turned into JavaScript, run against the cases below.
//
//   node --test tools/strategy/st_medic.test.mjs
//
// The include is read from src\include (the repository) or, failing that, from the game's scripting\include, so the test runs on the
// file st_medic.amxx is compiled from. st_medic.inc keeps to what this can turn (integers and bools, no Float, no strings, no natives):
// a stock it cannot turn fails the first test rather than passing a wrong rule. Pawn's whole-number division is kept (Math.trunc).
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const INC = [
  path.join(ROOT, "src", "include", "st_medic.inc"),
  path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "st_medic.inc"),
].find((p) => fs.existsSync(p));

/** Pawn (the subset st_medic.inc keeps to) into JavaScript: the defines become constants, the stocks functions. */
function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
  t = t.replace(/^#if defined .*$|^\s*#endinput.*$|^#endif.*$/gm, "");
  t = t.replace(/^#define _\w+_included\s*$/gm, "");
  t = t.replace(/^#define (\w+)\s+(-?\d+)(.*)$/gm, "const $1 = $2;$3");
  t = t.replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, name, args) =>
    "function " + name + "(" + args.split(",").map((a) => a.trim().replace(/^bool:/, "")).filter(Boolean).join(", ") + ")");
  t = t.replace(/\bnew bool:/g, "let ").replace(/\bnew /g, "let ");
  // whole-number division: "(a) / b" and "(a) / F(b)"
  t = t.replace(/\(([^()]+)\) \/ (\w+(?:\([^()]*\))?)/g, "Math.trunc(($1) / $2)");
  if (/\bstock\b|\b(bool|Float):|#\s*\w|[^/*]\/[^/*]/.test(t.replace(/Math\.trunc\(\([^()]+\) \/ \w+(?:\([^()]*\))?\)/g, "")))
    throw new Error("st_medic.inc holds something this test cannot turn into JavaScript");
  const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
  // eslint-disable-next-line no-new-func
  return new Function(t + "\nreturn {" + names.join(", ") + "};")();
}

const M = toJs(fs.readFileSync(INC, "latin1"));

// a heal anyone would allow: a live Medic, ready, 4 charges, a live wounded teammate 40 units off (range 80), not seated, no Mech
const base = {
  on: true, medic: true, alive: true, seated: false, busy: false, cooling: false, charges: 4, palive: true, self: false,
  sameside: true, dist: 40, range: 80, pseated: false, mech: false, hp: 50, maxhp: 100, taken: false,
};
const why = (o = {}) => {
  const a = { ...base, ...o };
  return M.St_MedWhy(a.on, a.medic, a.alive, a.seated, a.busy, a.cooling, a.charges, a.palive, a.self, a.sameside, a.dist, a.range,
    a.pseated, a.mech, a.hp, a.maxhp, a.taken);
};

test("the include turns into JavaScript, every rule there", () => {
  for (const name of ["St_MedWhy", "St_MedTop", "St_MedAmount", "St_MedBreak", "St_MedLeft", "St_MedBotBetter", "St_MedChargesAfter"])
    assert.equal(typeof M[name], "function", name);
  const codes = Object.keys(M).filter((k) => k.startsWith("ST_MED_")).map((k) => M[k]);
  assert.equal(new Set(codes).size, codes.length, "every reason has its own number");
  assert.equal(M.ST_MED_OK, 0);
});

test("a heal starts when every check passes", () => {
  assert.equal(why(), M.ST_MED_OK);
  assert.equal(why({ dist: 80 }), M.ST_MED_OK, "at the range itself");
  assert.equal(why({ hp: 99 }), M.ST_MED_OK, "one short of full");
  assert.equal(why({ charges: 1 }), M.ST_MED_OK, "the last charge");
});

test("each check refuses on its own, with its own reason", () => {
  assert.equal(why({ on: false }), M.ST_MED_OFF);
  assert.equal(why({ medic: false }), M.ST_MED_NOT_MEDIC);
  assert.equal(why({ alive: false }), M.ST_MED_DEAD);
  assert.equal(why({ seated: true }), M.ST_MED_SEATED);
  assert.equal(why({ busy: true }), M.ST_MED_BUSY);
  assert.equal(why({ cooling: true }), M.ST_MED_COOLING);
  assert.equal(why({ charges: 0 }), M.ST_MED_EMPTY);
  assert.equal(why({ charges: -3 }), M.ST_MED_EMPTY);
  assert.equal(why({ palive: false }), M.ST_MED_NOBODY);
  assert.equal(why({ sameside: false }), M.ST_MED_ENEMY);
  assert.equal(why({ dist: 81 }), M.ST_MED_FAR);
  assert.equal(why({ pseated: true }), M.ST_MED_PSEATED);
  assert.equal(why({ mech: true }), M.ST_MED_MECH);
  assert.equal(why({ hp: 100 }), M.ST_MED_FULL);
  assert.equal(why({ hp: 120 }), M.ST_MED_FULL, "over his class's health (an admin's, a Heavy's armour) is full too");
  assert.equal(why({ taken: true }), M.ST_MED_TAKEN);
});

test("the order a player is told in: the match, the healer, then the patient", () => {
  assert.equal(why({ on: false, medic: false, charges: 0, sameside: false }), M.ST_MED_OFF);
  assert.equal(why({ medic: false, alive: false }), M.ST_MED_NOT_MEDIC);
  assert.equal(why({ cooling: true, charges: 0 }), M.ST_MED_COOLING, "cooling is said before empty");
  assert.equal(why({ charges: 0, sameside: false }), M.ST_MED_EMPTY, "his own state before the patient's");
  assert.equal(why({ sameside: false, dist: 500, hp: 100 }), M.ST_MED_ENEMY, "an enemy is an enemy, however far or full");
  assert.equal(why({ dist: 500, hp: 100 }), M.ST_MED_FAR);
  assert.equal(why({ hp: 100, taken: true }), M.ST_MED_FULL);
});

test("his own heal: no side, distance or seat check on himself, the rest as for anyone", () => {
  assert.equal(why({ self: true, sameside: false, dist: 9999, pseated: true }), M.ST_MED_OK);
  assert.equal(why({ self: true, hp: 100 }), M.ST_MED_FULL);
  assert.equal(why({ self: true, charges: 0 }), M.ST_MED_EMPTY);
  assert.equal(why({ self: true, seated: true }), M.ST_MED_SEATED, "but not from a vehicle seat");
});

test("a class with no health of its own heals to 100", () => {
  assert.equal(M.St_MedTop(0), 100);
  assert.equal(M.St_MedTop(-5), 100);
  assert.equal(M.St_MedTop(200), 200);
  assert.equal(why({ maxhp: 0, hp: 99 }), M.ST_MED_OK);
  assert.equal(why({ maxhp: 0, hp: 100 }), M.ST_MED_FULL);
  assert.equal(why({ maxhp: 200, hp: 150 }), M.ST_MED_OK, "a Heavy at 150 of 200 is hurt");
});

test("the health a heal gives: the heal, never past the class's health, a part of it on himself", () => {
  assert.equal(M.St_MedAmount(50, 100, 40, 50, false), 40);
  assert.equal(M.St_MedAmount(80, 100, 40, 50, false), 20, "topped up to his class's health, no more");
  assert.equal(M.St_MedAmount(100, 100, 40, 50, false), 0, "full already: nothing (and the heal costs nothing)");
  assert.equal(M.St_MedAmount(110, 100, 40, 50, false), 0, "over full: nothing, never taken away");
  assert.equal(M.St_MedAmount(50, 100, 40, 50, true), 20, "himself: half");
  assert.equal(M.St_MedAmount(50, 100, 45, 50, true), 22, "whole numbers, rounded down as Pawn does");
  assert.equal(M.St_MedAmount(50, 100, 40, 0, true), 0, "self 0: nothing");
  assert.equal(M.St_MedAmount(50, 100, 40, 250, true), 40, "self is at most 100 percent");
  assert.equal(M.St_MedAmount(50, 100, 40, -20, true), 0, "and at least 0");
  assert.equal(M.St_MedAmount(50, 100, -10, 50, false), 0, "a negative heal gives nothing, takes nothing");
  assert.equal(M.St_MedAmount(150, 200, 40, 50, false), 40, "a Heavy's 200");
  assert.equal(M.St_MedAmount(50, 0, 80, 50, false), 50, "a class with no health heals to 100");
});

test("a channel goes on, or breaks off for its reason", () => {
  const brk = (o = {}) => {
    const a = { on: true, malive: true, palive: true, sameside: true, seated: false, dist: 60, leash: 128, drop: 0, hard: 20, ...o };
    return M.St_MedBreak(a.on, a.malive, a.palive, a.sameside, a.seated, a.dist, a.leash, a.drop, a.hard);
  };
  assert.equal(brk(), M.ST_MED_OK);
  assert.equal(brk({ dist: 128 }), M.ST_MED_OK, "at the leash itself");
  assert.equal(brk({ drop: 19 }), M.ST_MED_OK, "a scratch does not stop him");
  assert.equal(brk({ drop: -40 }), M.ST_MED_OK, "health gained (an Armory, another medic) does not either");
  assert.equal(brk({ on: false }), M.ST_MED_OFF, "the match ended");
  assert.equal(brk({ malive: false }), M.ST_MED_GONE);
  assert.equal(brk({ palive: false }), M.ST_MED_GONE);
  assert.equal(brk({ sameside: false }), M.ST_MED_ENEMY, "a side changed");
  assert.equal(brk({ seated: true }), M.ST_MED_SEATED);
  assert.equal(brk({ dist: 129 }), M.ST_MED_LEASH);
  assert.equal(brk({ drop: 20 }), M.ST_MED_HIT, "a hard hit");
  assert.equal(brk({ drop: 90, hard: 0 }), M.ST_MED_OK, "break 0: no hit breaks it");
  assert.equal(brk({ malive: false, dist: 999, drop: 99 }), M.ST_MED_GONE, "death is said before the rest");
});

test("a bot Medic picks the most hurt teammate below his percent, the first on a tie", () => {
  assert.equal(M.St_MedLeft(35, 100), 35);
  assert.equal(M.St_MedLeft(100, 200), 50);
  assert.equal(M.St_MedLeft(1, 3), 33, "whole percent, rounded down");
  assert.equal(M.St_MedLeft(50, 0), 50, "a class with no health counts as 100");
  // candidates in the order found: (id, percent left)
  const pick = (list, pct) => {
    let best = 0, left = 101;
    for (const [id, l] of list) if (M.St_MedBotBetter(l, pct, best, left)) { best = id; left = l; }
    return best;
  };
  assert.equal(pick([[3, 90], [4, 60], [5, 30], [6, 69]], 70), 5);
  assert.equal(pick([[3, 70], [4, 85]], 70), 0, "nobody below 70: no pick");
  assert.equal(pick([[3, 40], [4, 40]], 70), 3, "a tie keeps the first");
  assert.equal(pick([], 70), 0);
});

test("charges: one used by a heal that lands, never below 0; a refill fills them", () => {
  assert.equal(M.St_MedChargesAfter(4, false, 4), 3);
  assert.equal(M.St_MedChargesAfter(1, false, 4), 0);
  assert.equal(M.St_MedChargesAfter(0, false, 4), 0);
  assert.equal(M.St_MedChargesAfter(0, true, 4), 4);
  assert.equal(M.St_MedChargesAfter(2, true, 6), 6);
  assert.equal(M.St_MedChargesAfter(2, true, -1), 0, "a negative count is none");
});
