// STRATEGY's squads from the Barracks without a game: include\st_squads.inc itself (whether a squad may be ordered, how long it trains,
// what a cancel gives back, the groups new squads join), turned into JavaScript by st_units.test.mjs's toJs and run against the cases below.
//
//   node --test tools/strategy/st_squads.test.mjs
//
// The include is read from src\include (the repository) or, failing that, from the game's scripting\include, so the test runs on the
// file st_squads.amxx is compiled from.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { toJs } from "./st_units.test.mjs";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const INC = [
  path.join(ROOT, "src", "include", "st_squads.inc"),
  path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "st_squads.inc"),
].find((p) => fs.existsSync(p));

const R = toJs(fs.readFileSync(INC, "latin1"));
// a side that may order: on, commander, one barracks, nobody yet, nothing queued, squads of 4, cap 16, queue 3, 1000 credits, price 200, reserve 100
const ok = { on: true, cmdr: true, barracks: 1, alive: 0, queued: 0, size: 4, most: 16, queue: 3, pool: 1000, cost: 200, reserve: 100 };
const why = (o) => R.St_SquadWhy(o.on, o.cmdr, o.barracks, o.alive, o.queued, o.size, o.most, o.queue, o.pool, o.cost, o.reserve);

test("the include turns into JavaScript, every rule there", () => {
  for (const f of ["St_SquadSize", "St_SquadQueueMost", "St_SquadWhy", "St_SquadTrainTenths", "St_SquadPercent", "St_SquadRefund", "St_SquadNextGroup", "St_StartSoldiers", "St_StartBatch"]) {
    assert.equal(typeof R[f], "function", f);
  }
  assert.equal(R.ST_SQUAD_OK, 0);
});

test("a squad's size and the queue's room are held to what msscript makes and the table holds", () => {
  assert.deepEqual([-3, 0, 1, 4, 6, 7, 50].map(R.St_SquadSize), [1, 1, 1, 4, 6, 6, 6], "msscript_soldier makes six at a time");
  assert.deepEqual([0, 1, 3, 8, 9].map(R.St_SquadQueueMost), [1, 1, 3, 8, 8]);
});

test("who may order a squad, and why not", () => {
  assert.equal(why(ok), R.ST_SQUAD_OK);
  assert.equal(why({ ...ok, on: false }), R.ST_SQUAD_OFF, "st_squads 0, or not in play");
  assert.equal(why({ ...ok, cmdr: false }), R.ST_SQUAD_NOT_CMDR);
  assert.equal(why({ ...ok, barracks: 0 }), R.ST_SQUAD_NO_BARRACKS, "a finished Barracks is needed");
  assert.equal(why({ ...ok, alive: 12 }), R.ST_SQUAD_OK, "12 standing and 4 more is the cap of 16 exactly");
  assert.equal(why({ ...ok, alive: 13 }), R.ST_SQUAD_CAP, "one more would pass it");
  assert.equal(why({ ...ok, alive: 4, queued: 2 }), R.ST_SQUAD_OK, "4 standing, 8 queued and 4 more: 16");
  assert.equal(why({ ...ok, alive: 5, queued: 2 }), R.ST_SQUAD_CAP, "the queued squads count toward the cap");
  assert.equal(why({ ...ok, most: 0 }), R.ST_SQUAD_CAP, "st_squad_max 0: no squads at all");
  assert.equal(why({ ...ok, most: 40, queued: 3 }), R.ST_SQUAD_QUEUE_FULL);
  assert.equal(why({ ...ok, pool: 299 }), R.ST_SQUAD_CREDITS, "the respawn reserve stays");
  assert.equal(why({ ...ok, pool: 300 }), R.ST_SQUAD_OK, "down to the reserve exactly");
  assert.equal(why({ ...ok, pool: 0, cost: 0 }), R.ST_SQUAD_OK, "a free squad needs no credits");
  // the order of the checks: the first reason is the one the commander is told
  assert.equal(why({ ...ok, cmdr: false, barracks: 0, pool: 0 }), R.ST_SQUAD_NOT_CMDR);
  assert.equal(why({ ...ok, barracks: 0, pool: 0 }), R.ST_SQUAD_NO_BARRACKS);
});

test("training time: st_squad_time at one Barracks, shorter with more, three at the most", () => {
  assert.equal(R.St_SquadTrainTenths(20, 1), 200);
  assert.equal(R.St_SquadTrainTenths(20, 0), 200, "no barracks counted: as one (the queue is refused before)");
  assert.equal(R.St_SquadTrainTenths(20, 2), 100);
  assert.equal(R.St_SquadTrainTenths(20, 3), 66);
  assert.equal(R.St_SquadTrainTenths(20, 9), 66, "no faster past three");
  assert.equal(R.St_SquadTrainTenths(0, 1), 10, "never instant");
  assert.deepEqual([[0, 200], [50, 200], [199, 200], [200, 200], [500, 200], [5, 0]].map(([d, t]) => R.St_SquadPercent(d, t)), [0, 25, 99, 100, 100, 100]);
});

test("a cancel gives everything back while the squad waits, part once it trains", () => {
  assert.equal(R.St_SquadRefund(200, false, 50), 200);
  assert.equal(R.St_SquadRefund(200, true, 50), 100);
  assert.equal(R.St_SquadRefund(200, true, 0), 0);
  assert.equal(R.St_SquadRefund(200, true, 150), 200, "never more than it cost");
  assert.equal(R.St_SquadRefund(200, true, -5), 0);
  assert.equal(R.St_SquadRefund(0, true, 50), 0);
});

test("the group new squads join turns: none, 1 to 9, none", () => {
  const seen = [];
  let g = 0;
  for (let i = 0; i < 11; i++) { g = R.St_SquadNextGroup(g); seen.push(g); }
  assert.deepEqual(seen, [1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 1]);
  assert.equal(R.St_SquadNextGroup(-4), 0);
  assert.equal(R.St_SquadNextGroup(12), 0);
});

test("st_ms_soldiers: 0 to 16 a side at the countdown, made six at a time (16)", () => {
  assert.deepEqual([-2, 0, 1, 6, 16, 17, 400].map(R.St_StartSoldiers), [0, 0, 1, 6, 16, 16, 16]);
  // 16 soldiers come in batches of 6, 6 and 4
  const batches = [];
  for (let left = R.St_StartSoldiers(16); left > 0; left -= R.St_StartBatch(left)) batches.push(R.St_StartBatch(left));
  assert.deepEqual(batches, [6, 6, 4]);
  assert.equal(R.St_StartBatch(0), 0);
  assert.equal(R.St_StartBatch(-1), 0);
});
