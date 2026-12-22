// How many bots a Strategy map is filled with and which one makes way (include\st_bots.inc, what st_bots.amxx is compiled from).
//
//   node --test tools/strategy/st_bots.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
// the include keeps to whole numbers, "new" and plain ifs: stocks become functions
const js = fs.readFileSync(path.join(ROOT, "src", "include", "st_bots.inc"), "latin1").replace(/\r\n/g, "\n")
  .replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^\s*#.*$/gm, "").replace(/^stock (\w+)/gm, "function $1").replace(/\bnew /g, "let ");
const R = new Function(js + "\nreturn { St_BotTarget, St_BotLeaveScore, St_EmptyStep };")();

test("63 bots and one slot for the next person, one bot fewer for each who joins", () => {
  assert.equal(R.St_BotTarget(63, 64, 1, 0), 63);
  assert.equal(R.St_BotTarget(63, 64, 1, 1), 62);
  assert.equal(R.St_BotTarget(63, 64, 1, 2), 61);
});

test("a smaller server keeps the free slot; a full one has no bots; the numbers stay in range", () => {
  assert.equal(R.St_BotTarget(63, 32, 1, 0), 31);
  assert.equal(R.St_BotTarget(16, 64, 1, 3), 16);
  assert.equal(R.St_BotTarget(63, 32, 1, 31), 0);
  assert.equal(R.St_BotTarget(63, 32, 1, 32), 0);
  assert.equal(R.St_BotTarget(200, 100, 0, 0), 64);
  assert.equal(R.St_BotTarget(63, 64, -5, 0), 63);
});

test("who leaves: on no side, then the bigger side, on foot before aboard, dead before alive", () => {
  const s = R.St_BotLeaveScore;
  assert.ok(s(0, 0, 0, 0, 1) > s(1, 9, 8, 0, 0));
  assert.ok(s(1, 9, 8, 1, 1) > s(2, 8, 9, 0, 0));
  assert.ok(s(1, 8, 8, 0, 1) > s(1, 8, 8, 1, 0));
  assert.ok(s(1, 8, 8, 0, 0) > s(1, 8, 8, 0, 1));
});

test("a match nobody is left in counts up; a person, a test match, no match or st_empty_reset 0 keep it at nothing", () => {
  const e = R.St_EmptyStep;
  assert.equal(e(0, 1, 0, 0, 60), 1);
  assert.equal(e(59, 1, 0, 0, 60), 60);
  assert.equal(e(30, 1, 1, 0, 60), 0);
  assert.equal(e(30, 1, 0, 1, 60), 0);
  assert.equal(e(30, 0, 0, 0, 60), 0);
  assert.equal(e(30, 1, 0, 0, 0), 0);
});
