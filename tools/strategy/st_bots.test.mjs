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
  .replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "").replace(/^\s*#(?!define ST_B[CK]).*$/gm, "")
  .replace(/^#define (\w+)\s+(\d+)\s*$/gm, "const $1 = $2;")
  .replace(/^stock (\w+)\(([^)]*)\)/gm, (_, n, a) => `function ${n}(${a.replace(/\[\]/g, "")})`).replace(/\bnew /g, "let ")
  .replace(/(\([^()]*(?:\([^()]*\)[^()]*)*\)) \/ (\d+)/g, "Math.trunc($1 / $2)");
const R = new Function("const St_IsSide = (n) => n === 1 || n === 2;\n" + js + "\nreturn { St_BotTarget, St_BotLeaveScore, St_EmptyStep, St_BotClassWant, St_BotClassWantLean, St_BotClassLean, St_BotClassNext, St_BotKitDo };")();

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

// the bots of a side put on classes one after another until nobody changes: what st_bots does as they die
const LIMITS = [0, 0, 6, 3, 4, 4, 4, 0, 4];
function settle(bots, people = 0, held = [], start = null) {
  const cls = start ?? Array(bots).fill(1);
  const want = LIMITS.map((cap, c) => (c ? R.St_BotClassWant(c, bots, cap, people, held[c] ?? 0) : 0));
  const have = () => LIMITS.map((_, c) => cls.filter((x) => x === c).length);
  for (let round = 0; round < 4; round++) {
    for (let i = 0; i < bots; i++) cls[i] = R.St_BotClassNext(cls[i], have(), want);
  }
  return have();
}

test("the bots' classes: a third to a half are specialists, within st_class_limits, the rest Assault, never an Officer", () => {
  //                                       A  E  Mk H  B  Md O  R
  assert.deepEqual(settle(32), [0, 10, 6, 2, 4, 4, 4, 0, 2]);
  assert.deepEqual(settle(20), [0, 8, 4, 1, 2, 2, 2, 0, 1]);
  assert.deepEqual(settle(5), [0, 1, 1, 0, 1, 1, 1, 0, 0]);
  assert.deepEqual(settle(1), [0, 1, 0, 0, 0, 0, 0, 0, 0]);
  for (let n = 1; n <= 32; n++) settle(n).forEach((h, c) => assert.ok(c < 2 || LIMITS[c] === 0 || h <= LIMITS[c]));
});

test("people go first: a place of every capped class stays open for them, and what they hold is not counted twice", () => {
  const h = settle(31, 1);
  assert.equal(h[2], 5);
  assert.equal(h[6], 3);
  // two people are Medics: one bot Medic at most, one place open
  assert.equal(settle(30, 2, { 6: 2 })[6], 1);
  // all Medics are people: no bot is one, not even one that was
  assert.equal(settle(28, 4, { 6: 4 }, [6, ...Array(27).fill(1)])[6], 0);
  // a class that is not played
  assert.equal(R.St_BotClassWant(4, 32, -1, 0, 0), 0);
});

test("a bot keeps its class while the side does not have too many of it", () => {
  const want = [0, 0, 2, 0, 1, 0, 1, 0, 0];
  assert.equal(R.St_BotClassNext(2, [0, 3, 2, 0, 0, 0, 0, 0, 0], want), 2);
  assert.equal(R.St_BotClassNext(2, [0, 3, 3, 0, 1, 0, 1, 0, 0], want), 1);
  assert.equal(R.St_BotClassNext(1, [0, 3, 2, 0, 0, 0, 1, 0, 0], want), 4);
  assert.equal(R.St_BotClassNext(0, [0, 3, 1, 0, 0, 0, 0, 0, 0], want), 2);
});

test("a bot's kit: one nobody armed gets it after a second, one the match mode armed is looked at after three", () => {
  const WAIT = 0, FINE = 1, GIVE = 2, TIDY = 3, k = R.St_BotKitDo;   // seen, armed, tenths of a second, class, armed as, extra, missing
  assert.equal(k(0, 0, 9, 2, 2, 0, 0), WAIT);
  assert.equal(k(0, 0, 10, 2, 2, 7, 23), GIVE);
  assert.equal(k(0, 0, 10, 2, 2, 0, 0), GIVE);        // even with guns that look right: health, tools and armour are missing
  assert.equal(k(0, 1, 29, 2, 2, 7, 0), WAIT);        // the rest of an M60's kit is still on its way
  assert.equal(k(0, 1, 30, 2, 2, 0, 0), FINE);
  assert.equal(k(0, 1, 30, 2, 2, 7, 0), TIDY);        // its kit and one of rcbot's guns
  assert.equal(k(0, 1, 30, 2, 2, 0, 23), GIVE);
  assert.equal(k(0, 1, 30, 6, 2, 0, 0), GIVE);        // its class was changed since
  assert.equal(k(1, 1, 900, 6, 2, 0, 0), GIVE);
  assert.equal(k(1, 1, 900, 2, 2, 0, 23), FINE);      // knocked out of its hands: play
  assert.equal(k(1, 1, 900, 2, 2, 13, 0), TIDY);      // picked up
});

test("the classes lean to what an AI-led side has met, and people keep their places", () => {
  const mix = (armour, foot, siege, bots = 20, cap = 0, people = 0, held = 0) =>
    [2, 3, 4, 5, 6, 8].map((c) => R.St_BotClassWantLean(c, bots, cap, people, held, R.St_BotClassLean(c, armour, foot, siege)));
  assert.deepEqual(mix(0, 0, 0), [2, 3, 4, 5, 6, 8].map((c) => R.St_BotClassWant(c, 20, 0, 0, 0)), "nothing met: the fixed shares");
  assert.ok(mix(3, 0, 0)[2] > mix(0, 0, 0)[2], "Heavies against armour");
  assert.equal(mix(9, 0, 0)[2], mix(3, 0, 0)[2], "no more of them past three tanks");
  assert.ok(mix(0, 0, 1)[3] > mix(0, 0, 0)[3], "Breachers for buildings");
  assert.ok(mix(0, 12, 0)[4] >= mix(0, 0, 0)[4] && mix(0, 12, 0)[1] > mix(0, 0, 0)[1]);
  for (const a of [0, 1, 2, 3, 9]) for (const f of [0, 8, 30]) for (const s of [0, 1]) for (const n of [8, 10, 16, 20, 31]) {
    assert.ok(mix(a, f, s, n).reduce((x, y) => x + y, 0) <= (n < 16 ? n - 1 : n * 0.9), "somebody is left for the Assault: " + [a, f, s, n]);
  }
  assert.equal(mix(3, 0, 1, 32, 4, 2, 2)[2], 1, "two people are Heavies of four: one bot, one place open");
  assert.equal(mix(3, 0, 1, 32, 4, 4, 4)[2], 0);
});
