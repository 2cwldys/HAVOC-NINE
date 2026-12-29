// STRATEGY's players' squads without a game: include\st_party.inc itself (who fits, how many bots fill a squad and which one first, who
// leads, which bots may be taken), turned into JavaScript by st_units.test.mjs's toJs and run against the cases below.
//
//   node --test tools/strategy/st_party.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { toJs } from "./st_units.test.mjs";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const INC = [
  path.join(ROOT, "src", "include", "st_party.inc"),
  path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "st_party.inc"),
].find((p) => fs.existsSync(p));
const R = toJs(fs.readFileSync(INC, "latin1"));

/** The plugin's fill (st_party.sma, fill_side): squads of `persons` people on a side with `bots` bots. Bots a squad gets, and those left. */
function fill(persons, bots, { size = 5, share = 50 } = {}) {
  const got = persons.map(() => 0);
  const most = R.St_PartyBotsMost(bots, share);
  for (let n = 0; n < most; n++) {
    let best = -1, bestN = -1;
    persons.forEach((p, i) => {
      if (R.St_PartyFillFirst(R.St_PartyBotRoom(p, size), got[i], p + got[i], bestN)) { best = i; bestN = p + got[i]; }
    });
    if (best < 0) break;
    got[best]++;
  }
  return { got, left: bots - got.reduce((a, b) => a + b, 0) };
}

test("a squad's places: two to five", () => {
  assert.deepEqual([-1, 0, 1, 2, 4, 5, 9].map(R.St_PartySize), [2, 2, 2, 2, 4, 5, 5]);
});

test("who may join, and why not", () => {
  assert.equal(R.St_PartyWhy(true, false, 1, 5), R.ST_PARTY_OK);
  assert.equal(R.St_PartyWhy(true, false, 4, 5), R.ST_PARTY_OK, "the last place; a bot in it makes room");
  assert.equal(R.St_PartyWhy(true, false, 5, 5), R.ST_PARTY_FULL);
  assert.equal(R.St_PartyWhy(true, false, 0, 5), R.ST_PARTY_NONE, "a squad needs a person");
  assert.equal(R.St_PartyWhy(true, true, 5, 5), R.ST_PARTY_MINE);
  assert.equal(R.St_PartyWhy(false, false, 1, 5), R.ST_PARTY_OFF);
});

test("at most the share of a side's bots, rounded up", () => {
  assert.equal(R.St_PartyBotsMost(7, 50), 4, "one person and seven bots: his squad is full");
  assert.equal(R.St_PartyBotsMost(15, 50), 8);
  assert.equal(R.St_PartyBotsMost(0, 50), 0);
  assert.equal(R.St_PartyBotsMost(7, 0), 0);
  assert.equal(R.St_PartyBotsMost(7, 250), 7);
  assert.equal(R.St_PartyBotsMost(7, -5), 0);
});

test("a person alone gets a full squad, and the commander keeps the rest", () => {
  assert.deepEqual(fill([1], 7), { got: [4], left: 3 });
  assert.deepEqual(fill([1], 15), { got: [4], left: 11 });
  assert.deepEqual(fill([4], 4), { got: [1], left: 3 });
  assert.deepEqual(fill([5, 3], 0), { got: [0, 0], left: 0 });
  assert.deepEqual(fill([1], 7, { share: 0 }), { got: [0], left: 7 });
});

test("the smaller squad gets the next bot", () => {
  assert.deepEqual(fill([4, 1], 6), { got: [0, 3], left: 3 });
  assert.deepEqual(fill([1, 1], 6), { got: [2, 1], left: 3 });
  assert.deepEqual(fill([1, 1, 1, 1], 28), { got: [4, 4, 3, 3], left: 14 });
});

test("the one who came first leads", () => {
  assert.equal(R.St_PartyLeadsBefore(3, 0), true);
  assert.equal(R.St_PartyLeadsBefore(3, 5), true);
  assert.equal(R.St_PartyLeadsBefore(5, 3), false);
  assert.equal(R.St_PartyLeadsBefore(0, 0), false, "nobody");
});

test("which bots a squad may take", () => {
  const free = { alive: true, side: true, seated: false, busy: false, others: false, ordered: false, ai: true };
  const ask = (o) => { const v = { ...free, ...o }; return R.St_PartyBotFree(v.alive, v.side, v.seated, v.busy, v.others, v.ordered, v.ai); };
  assert.equal(ask({}), true);
  assert.equal(ask({ ordered: true }), true, "the AI commander's order gives way");
  assert.equal(ask({ ordered: true, ai: false }), false, "a person's order as commander stands");
  assert.equal(ask({ ai: false }), true);
  for (const no of [{ alive: false }, { side: false }, { seated: true }, { busy: true }, { others: true }]) assert.equal(ask(no), false, JSON.stringify(no));
});
