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

test("a place about the leader: out of his field of fire, apart, no doorway while there is another", () => {
  const cost = (o) => { const v = { dist: 200, off: 120, apart: 300, walk: 150, narrow: false, ...o }; return R.St_PartySpotCost(v.dist, v.off, v.apart, v.walk, v.narrow); };
  assert.equal(cost({}), 150);
  assert.equal(cost({ narrow: true }), 1150, "only when there is no other");
  for (const no of [{ dist: 100 }, { dist: 500 }, { off: 0 }, { off: 59 }, { apart: 90 }]) assert.equal(cost(no), -1, JSON.stringify(no));
  assert.equal(cost({ off: 60 }), 150);
});

test("a place is kept a little longer than it would be taken", () => {
  assert.equal(R.St_PartySpotKeep(200, 45, 300, false), true, "he looks about: nobody runs");
  assert.equal(R.St_PartySpotKeep(200, 30, 300, false), false, "he aims past it");
  assert.equal(R.St_PartySpotKeep(470, 120, 300, false), true);
  assert.equal(R.St_PartySpotKeep(500, 120, 300, false), false);
  assert.equal(R.St_PartySpotKeep(80, 120, 300, false), false);
});

test("a doorway has a wall on both sides", () => {
  assert.equal(R.St_PartyNarrow(40, 40), true);
  assert.equal(R.St_PartyNarrow(90, 90), false);
  assert.equal(R.St_PartyNarrow(10, -1), false, "along one wall");
});

test("a bot that does not come gives its place up", () => {
  const comes = (...a) => !!R.St_PartyComes(...a);
  assert.equal(comes(5000, -1), true, "the first look");
  assert.equal(comes(1200, 1200), true, "near enough, however long");
  assert.equal(comes(4700, 5000), true, "it walks to him");
  assert.equal(comes(4900, 5000), false);
  assert.equal(comes(21000, 5000), false);
});

test("which bot of his squad a leader comes back beside", () => {
  const before = (...a) => !!R.St_PartyBackBefore(...a);
  assert.equal(before(R.ST_PBK_FIRE, 9000, R.ST_PBK_NONE, -1), true, "the first one");
  assert.equal(before(R.ST_PBK_FIRE, 9000, R.ST_PBK_DOWN, -1), true, "a living one before the dead");
  assert.equal(before(R.ST_PBK_OPEN, 9000, R.ST_PBK_FOE, 100), true, "one that can take him, however far");
  assert.equal(before(R.ST_PBK_ZONE, 100, R.ST_PBK_OPEN, 9000), false);
  assert.equal(before(R.ST_PBK_OPEN, 100, R.ST_PBK_OPEN, 200), true, "the nearest to the order or the front");
  assert.equal(before(R.ST_PBK_OPEN, 200, R.ST_PBK_OPEN, 200), false);
});

test("when a man comes back beside his leader", () => {
  const back = (o) => { const v = { alive: true, fire: 60, foe: -1, zone: false, base: -1, room: true, ...o }; return R.St_PartyBack(v.alive, v.fire, v.foe, v.zone, v.base, v.room); };
  assert.equal(back({}), R.ST_PBK_OPEN);
  assert.equal(back({ alive: false }), R.ST_PBK_DOWN);
  assert.equal(back({ fire: 5 }), R.ST_PBK_FIRE);
  assert.equal(back({ fire: 6 }), R.ST_PBK_OPEN);
  assert.equal(back({ foe: 1199 }), R.ST_PBK_FOE);
  assert.equal(back({ foe: 1200 }), R.ST_PBK_OPEN);
  assert.equal(back({ zone: true }), R.ST_PBK_ZONE, "a zone that is fought over is not refilled");
  assert.equal(back({ base: 3999 }), R.ST_PBK_BASE, "no chain of men on an enemy base, quiet or not");
  assert.equal(back({ base: 4000 }), R.ST_PBK_OPEN);
  assert.equal(back({ room: false }), R.ST_PBK_ROOM);
  assert.equal(R.ST_PBK_NONE, 0, "what the native answers without the plugin");
});

test("when the leader's order is over", () => {
  const over = R.St_PartyOrderOver;   // order, secs, there
  assert.equal(over(R.ST_PARTY_ATTACK, 30, -1), false, "one is still at it");
  assert.equal(over(R.ST_PARTY_ATTACK, 30, 11), false);
  assert.equal(over(R.ST_PARTY_GO, 30, 12), true, "they were there long enough");
  assert.equal(over(R.ST_PARTY_GO, 120, -1), true, "one that never gets there does not hold the others");
  assert.equal(over(R.ST_PARTY_DEFEND, 9999, 9999), false, "a defence stands until he says so");
  assert.equal(over(0, 0, -1), true);
});

test("his order goes before a duty or the AI commander", () => {
  assert.equal(R.St_PartyOrderLost(0, true), true, "sent elsewhere by nobody's order: it gets his again");
  assert.equal(R.St_PartyOrderLost(0, false), false, "it arrived, it is free: it holds the place");
  assert.equal(R.St_PartyOrderLost(3, true), false, "at his own order");
});

test("when a bot follows", () => {
  const f = R.St_PartyFollows;   // seated, lead_rides, called, his, dist
  assert.equal(f(false, false, false, false, 9000), true, "on foot: always");
  assert.equal(f(false, false, true, false, 200), true, "he got out: back from the fight");
  assert.equal(f(true, true, false, false, 0), false, "both ride");
  assert.equal(f(true, false, false, false, 100), true, "he got out: so does it");
  assert.equal(f(false, true, false, false, 2000), true, "no seat: beside his vehicle");
  assert.equal(f(false, true, false, false, 4000), false, "he drove off");
  assert.equal(f(false, true, true, false, 100), false, "on its way to a seat");
  assert.equal(f(false, false, false, true, 100), false, "his own order stands");
});
