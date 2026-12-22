// The AI commander's decisions without a game: include\st_aicmdr.inc itself (what to build, research, attack; when a group goes, holds or
// falls back; how the side's AI is shared out), turned into JavaScript by st_units.test.mjs's toJs and run against the cases below.
//
//   node --test tools/strategy/st_aicmdr.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { toJs } from "./st_units.test.mjs";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const INC = [
  path.join(ROOT, "src", "include", "st_aicmdr.inc"),
  path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "st_aicmdr.inc"),
].find((p) => fs.existsSync(p));
const R = toJs(fs.readFileSync(INC, "latin1"));

// a side as the match begins: its free barracks, 2500 credits, nodes to take
const start = { have: {}, barracks: 1, refineries: 0, factories: 0, nodes: 2, danger: 0, vehicles: 0, minutes: 0, pool: 2500 };
const CAPS = { 1: 4, 2: 0, 3: 3, 4: 8, 5: 1, 6: 2, 7: 2, 8: 4, 9: 0 };
const score = (w, s) => R.StAi_BuildScore(w, s.have[w] ?? 0, CAPS[w], s.barracks, s.refineries, s.factories, s.nodes, s.danger, s.vehicles, s.minutes, s.pool);
const best = (s) => {
  let b = 0, v = 0;
  for (let w = 1; w <= R.ST_AIW_KINDS; w++) if (score(w, s) > v) { v = score(w, s); b = w; }
  return b;
};

test("the build order: a refinery first, then the factory, the lab, and it goes on", () => {
  assert.equal(best({ ...start, have: { 1: 1 } }), R.ST_AIW_REFINERY);
  assert.equal(best({ ...start, have: { 1: 1, 2: 1 }, refineries: 1, nodes: 0 }), R.ST_AIW_FACTORY, "no free node: the factory is not held up");
  assert.equal(best({ ...start, have: { 1: 1, 2: 1, 6: 1 }, refineries: 1, nodes: 0 }), R.ST_AIW_LAB);
  assert.equal(best({ ...start, have: { 1: 1, 2: 3, 6: 1, 5: 1 }, refineries: 3, factories: 1, nodes: 0 }), R.ST_AIW_ARMORY);
});

test("a lost barracks comes before everything", () => {
  assert.equal(best({ ...start, have: { 1: 0, 2: 1 }, barracks: 0, refineries: 1 }), R.ST_AIW_BARRACKS);
});

test("a capped kind is never wanted, a pressed side wants towers", () => {
  assert.equal(score(R.ST_AIW_LAB, { ...start, have: { 5: 1 }, refineries: 2 }), 0);
  assert.equal(score(R.ST_AIW_TOWER, { ...start, have: { 4: 8 } }), 0);
  const calm = score(R.ST_AIW_TOWER, { ...start, have: { 4: 1 } }), hot = score(R.ST_AIW_TOWER, { ...start, have: { 4: 1 }, danger: 100 });
  assert.ok(hot > calm && hot > score(R.ST_AIW_LAB, { ...start, refineries: 1 }));
});

const research = (o) => {
  const s = { armour: 0, inf: 5, fac: 0, lost: 0, bld: 0, ref: 2, ...o };
  return [1, 2, 3, 4, 5, 6, 11, 12, 13].map((i) => [i, R.StAi_ResearchScore(i, s.armour, s.inf, s.fac, s.lost, s.bld, s.ref)]).sort((a, b) => b[1] - a[1])[0][0];
};
test("research follows what it meets", () => {
  assert.equal(research({}), 1, "infantry alone: armour for its men");
  assert.equal(research({ fac: 1 }), 6, "a factory: the tanks");
  assert.equal(research({ armour: 5, fac: 1 }), 3, "enemy tanks: the rockets first");
  assert.ok(R.StAi_ResearchScore(99, 0, 0, 0, 0, 0, 0) > 0, "an item nobody told it about is still done one day");
});

test("a target that beat it twice is left for another, the enemy's base waits until it is ahead", () => {
  const z = (o) => R.StAi_TargetScore(R.ST_AIT_ZONE, o.worth ?? 60, o.steps ?? 20, o.foes ?? 0, o.fails ?? 0, 20, 50);
  assert.ok(z({}) > z({ steps: 40 }), "the nearer");
  assert.ok(z({ fails: 2 }) < z({ steps: 60 }), "two failures weigh more than a long way");
  const b = (lead, aggr) => R.StAi_TargetScore(R.ST_AIT_BUILDING, 130, 60, 4, 0, 20 + lead, aggr);
  assert.ok(b(0, 50) < z({}), "even: the zones");
  assert.ok(b(6, 50) > b(0, 50) + 60);
  assert.ok(b(0, 100) > b(0, 0));
});

test("the force an attack needs grows with the enemy and its failures, never past what it can bring", () => {
  const n = (o) => R.StAi_NeedForce(o.kind ?? R.ST_AIT_ZONE, o.foes ?? 0, o.fails ?? 0, o.aggr ?? 50, o.av ?? 40);
  assert.equal(n({}), 5);
  assert.ok(n({ foes: 10 }) > 10);
  assert.ok(n({ foes: 10, aggr: 100 }) < n({ foes: 10, aggr: 0 }));
  assert.ok(n({ fails: 2 }) > n({}));
  assert.equal(n({ foes: 30, av: 20 }), 17);
  assert.equal(n({ av: 2 }), 3);
});

test("a second group goes only when the first attack keeps what it needs, and never for an easy commander", () => {
  const s = (men, need, d) => R.StAi_SecondSize(men, need, d);
  assert.equal(s(60, 5, 1), 0);
  assert.equal(s(13, 5, 3), 0);
  assert.equal(s(14, 5, 3), 5);
  assert.equal(s(18, 5, 2), 0);
  assert.equal(s(19, 5, 2), 8);
  assert.equal(s(60, 5, 3), 9);
  for (const d of [2, 3]) for (let need = 3; need <= 30; need++) for (let men = 0; men <= 64; men++) {
    const n = s(men, need, d);
    assert.ok(n === 0 || (n >= 5 && men - n >= need), `men ${men} need ${need} difficulty ${d}: ${n}`);
  }
});

test("nothing is built on the way out of the base, and a tank fits between two buildings", () => {
  // the north base of Rustwater: the ramp's top is at 4224 20096, 768 wide; the barracks that shut the gate in the match of 2026-12-21
  const open = (px, py, half) => R.StAi_WayOpen(4224, 21632, 4224, 18304, px, py, half, 200);
  assert.equal(open(4190, 20397, 192), false, "the barracks on the ramp's top");
  assert.equal(open(4224 + 380, 20397, 192), false);
  assert.equal(open(4224 + 400, 20397, 192), true, "beside the way");
  assert.equal(open(4224 - 240, 20096, 32), true, "a tower at the gate's side");
  assert.equal(open(4224, 21632 + 400, 192), true, "behind its start");
  assert.equal(R.StAi_Gap(0, 0, 100, 500, 0, 100), 300);
  assert.equal(R.StAi_Gap(0, 0, 100, 150, 120, 100), -50);
  assert.equal(R.StAi_Gap(500, 90, 60, 0, 0, 40), 400);
});

const next = (stage, o) => R.StAi_OpNext(stage, o.have ?? 10, o.near ?? 0, o.start ?? 10, o.need ?? 8, o.waited ?? 0, o.patience ?? 60, o.flank ?? 0, o.foes ?? 0);
test("a group waits for its men, goes together, and turns back from a lost fight", () => {
  const { ST_AIO_GATHER: G, ST_AIO_SPLIT: S, ST_AIO_GO: A, ST_AIO_BACK: B, ST_AIO_NONE: N } = R;
  assert.equal(next(G, { near: 3 }), G);
  assert.equal(next(G, { near: 8 }), A);
  assert.equal(next(G, { near: 8, flank: 3 }), S);
  assert.equal(next(G, { near: 5, waited: 60 }), A, "patience over: enough of them");
  assert.equal(next(G, { near: 2, waited: 60 }), G);
  assert.equal(next(G, { near: 2, waited: 120 }), N, "it never came together");
  assert.equal(next(S, { near: 0, flank: 3, waited: 10 }), S);
  assert.equal(next(S, { near: 2, flank: 3 }), A);
  assert.equal(next(S, { near: 0, flank: 3, waited: 45 }), A, "a flank that is stuck holds nobody up for ever");
  assert.equal(next(A, { have: 3, start: 10, foes: 8 }), B);
  assert.equal(next(A, { have: 3, start: 10, foes: 0 }), A, "few left but nobody against them: on");
  assert.equal(next(A, { have: 0 }), N);
  assert.equal(next(A, { waited: 240 }), B, "a stuck front is given up");
  assert.equal(next(B, { waited: 20 }), N);
  assert.equal(R.StAi_OpFailed(A, B), true);
  assert.equal(R.StAi_OpFailed(A, N), true);
  assert.equal(R.StAi_OpFailed(G, N), false);
});

test("who comes back from the dead and a new vehicle join an attack under way, but not one that ends soon", () => {
  const { ST_AIO_GATHER: G, ST_AIO_SPLIT: S, ST_AIO_GO: A, ST_AIO_BACK: B, ST_AIO_NONE: N } = R;
  assert.equal(R.StAi_Joins(G, 200, false), true);
  assert.equal(R.StAi_Joins(A, 100, false), true);
  assert.equal(R.StAi_Joins(A, 150, false), false, "a walk of two minutes would come too late");
  assert.equal(R.StAi_Joins(A, 200, true), true, "a vehicle is there in time");
  assert.equal(R.StAi_Joins(A, 210, true), false);
  for (const stage of [S, B, N]) assert.equal(R.StAi_Joins(stage, 0, true), false);
});

test("who rides in an AI's vehicle gets out at the target, not before, and never stays in one that is going nowhere", () => {
  const { ST_AIO_GATHER: G, ST_AIO_GO: A, ST_AIO_NONE: N } = R;
  const out = (stage, o) => R.StAi_GetsOut(stage, o.in ?? true, o.away ?? 9000, o.still ?? 0, o.driver ?? true, o.mending ?? false);
  assert.equal(out(G, {}), false);
  assert.equal(out(A, {}), false, "on the way");
  assert.equal(out(A, { away: 1800 }), true, "there");
  assert.equal(out(A, { still: 12 }), true, "it got no farther");
  assert.equal(out(N, { still: 60 }), false, "between two attacks it waits in the vehicle");
  assert.equal(out(N, { driver: false }), true);
  assert.equal(out(G, { mending: true }), true);
  assert.equal(out(A, { in: false, away: 100 }), false);
  assert.deepEqual([[true, 0], [true, 3], [true, 6], [false, 0]].map(([apc, n]) => R.StAi_Riders(apc, n)), [4, 1, 0, 0]);
});

test("the gunner puts a track back when nobody is near, and under fire only when the vehicle cannot move at all", () => {
  assert.deepEqual([[0, 0], [1, 0], [1, 1], [2, 0], [2, 5], [2, 6]].map(([off, foes]) => R.StAi_MendsTrack(off, foes)), [false, true, false, true, true, false]);
});

test("a unit that hangs at the same place again and again is set on along its way", () => {
  let n = 0;
  for (const [d, s] of [[9999, 9999], [80, 40], [120, 45]]) n = R.StAi_HangsHere(n, d, s);
  assert.equal(n, 3);
  assert.equal(R.StAi_HangsHere(2, 900, 40), 1);
  assert.equal(R.StAi_HangsHere(2, 100, 400), 1);
  assert.deepEqual([[1, 1], [2, 2], [3, 1], [2, 3]].map(([l, t]) => !!R.StAi_Hops(l, t)), [false, false, true, true]);
});

test("a far attack musters at the barracks first, and not for ever", () => {
  assert.deepEqual([[20, 8], [21, 8], [60, 11]].map(([s, k]) => !!R.StAi_Musters(s, k)), [false, true, true]);
  assert.deepEqual([[6, 10, 5, 10], [5, 10, 5, 10], [4, 5, 5, 10], [0, 10, 5, 89], [0, 10, 5, 90]].map(([n, h, need, w]) => !!R.StAi_Mustered(n, h, need, w, 130)), [true, false, false, false, true]);
});

test("everybody goes against the enemy's base only when nothing else is left for the credits", () => {
  const storms = (o = {}) => { const s = { rich: 2, idle: true, full: true, zones: 2, danger: 0, ...o }; return !!R.StAi_Storms(s.rich, s.idle, s.full, s.zones, s.danger); };
  assert.ok(R.StAi_Armed(10, 10, 0) && R.StAi_Armed(9, 10, 120) && !R.StAi_Armed(9, 10, 119) && !R.StAi_Armed(3, 10, 900));   // match 8 stood at 9 of 10
  assert.equal(storms(), true);
  for (const o of [{ rich: 1 }, { idle: false }, { full: false }, { zones: 1 }, { danger: 40 }]) assert.equal(storms(o), false, JSON.stringify(o));
});

test("an attack does not leave with the vehicles alone while its men are on the way", () => {
  assert.equal(R.StAi_NearWithMen(22, 1, 10, 60, 100), 1);
  assert.equal(R.StAi_NearWithMen(22, 5, 10, 60, 100), 22);
  assert.equal(R.StAi_NearWithMen(22, 1, 10, 200, 100), 22);
  assert.equal(R.StAi_NearWithMen(15, 0, 1, 10, 100), 15);
});

test("barracks go toward the front: before a second one at home, and past the cap by taking the hindmost down", () => {
  assert.ok(R.StAi_BuildScore(8, 1, 4, 1, 2, 1, 0, 0, 2, 5, 900) > R.StAi_BuildScore(1, 1, 4, 1, 2, 1, 0, 0, 2, 5, 900));
  assert.equal(R.StAi_BuildScore(8, 4, 4, 4, 2, 1, 0, 0, 2, 5, 900), 0);
  assert.equal(R.StAi_BuildScore(8, 2, 4, 1, 2, 1, 0, 0, 2, 5, 900), 0);   // one is going up: the next is reached from it
  const leaps = (o = {}) => { const s = { n: 4, cap: 4, places: 9, danger: 0, pool: 2000, ...o }; return R.StAi_Leaps(s.n, s.cap, s.places, s.danger, s.pool, 350); };
  assert.equal(leaps(), true);
  for (const o of [{ n: 3 }, { places: 0 }, { danger: 60 }, { pool: 1000 }, { n: 2, cap: 2 }]) assert.equal(leaps(o), false, JSON.stringify(o));
});

test("every stage ends: no operation can run for ever", () => {
  for (const have of [0, 1, 5, 20]) for (const near of [0, have >> 1, have]) {
    let stage = R.ST_AIO_GATHER, waited = 0, t = 0;
    while (stage !== R.ST_AIO_NONE && t < 2000) {
      const n = next(stage, { have, near, waited, flank: 2 });
      waited = n === stage ? waited + 1 : 0;
      stage = n;
      t++;
    }
    assert.ok(t < 600, `have ${have} near ${near}: ${t} s`);
  }
});

test("the side's AI is shared out: some free, some in reserve, more when pressed", () => {
  assert.equal(R.StAi_FreeSize(0, 0), 0);
  assert.equal(R.StAi_FreeSize(1, 0), 1);
  assert.equal(R.StAi_FreeSize(30, 0), 10);
  assert.equal(R.StAi_FreeSize(30, 1), 5, "credits lie about: bigger attacks");
  assert.deepEqual([[50, 0], [50, 1], [50, 2], [90, 2]].map(([a, r]) => R.StAi_Push(a, r)), [50, 75, 100, 100]);
  assert.ok(R.StAi_ReserveSize(20, 0, 50) >= 2);
  assert.ok(R.StAi_ReserveSize(20, 100, 50) >= 11);
  assert.ok(R.StAi_ReserveSize(20, 0, 0) > R.StAi_ReserveSize(20, 0, 100));
  assert.equal(R.StAi_ReserveSize(4, 0, 100), 1);
  assert.deepEqual([[0, 9], [1, 1], [1, 9], [3, 30], [2, 0]].map(([f, b]) => R.StAi_BuilderSize(f, b)), [0, 1, 2, 6, 0]);
});

test("towers stand at narrow places many ways lead through, not on top of each other", () => {
  assert.ok(R.StAi_ChokeScore(5, 2, 0) > R.StAi_ChokeScore(5, 8, 0));
  assert.ok(R.StAi_ChokeScore(5, 8, 0) > R.StAi_ChokeScore(1, 8, 0));
  assert.ok(R.StAi_ChokeScore(5, 2, 2) < R.StAi_ChokeScore(3, 4, 0));
});

test("vehicles suit the fight, and need men", () => {
  const v = (c, o = {}) => R.StAi_VehicleScore(c, o.have ?? 0, o.total ?? 0, o.armour ?? 0, o.foot ?? 5, o.crews ?? 6, o.attack ?? true, o.rich ?? 0);
  assert.equal(v(4, { crews: 1 }), 0);
  assert.ok(v(4) > v(1));
  assert.ok(v(5, { armour: 5 }) > v(2, { armour: 5 }));
  assert.equal(v(6, { total: 0 }), 0, "no artillery before something to go with it");
  assert.ok(v(6, { total: 3, have: 0 }) > v(4, { have: 2 }));
  assert.equal(v(7), 0);
  assert.equal(v(8), 0);
  assert.equal(R.StAi_Repair(false, 34), true);
  assert.equal(R.StAi_Repair(false, 60), false);
  assert.equal(R.StAi_Repair(true, 60), true, "it stays until it is well");
  assert.equal(R.StAi_Repair(true, 90), false);
});

test("a request is granted when the pool keeps its reserve and the urgent building", () => {
  assert.equal(R.StAi_Approve(1000, 800, 150, 0, 0, 0), true);
  assert.equal(R.StAi_Approve(1000, 800, 150, 300, 0, 0), false);
  assert.equal(R.StAi_Approve(9000, 800, 150, 0, 12, 12), false);
});

test("difficulty: faster, richer in vehicles, less lying about", () => {
  assert.ok(R.StAi_ThinkTenths(1) > R.StAi_ThinkTenths(2) && R.StAi_ThinkTenths(2) > R.StAi_ThinkTenths(3));
  assert.ok(R.StAi_KeepBack(1) > R.StAi_KeepBack(3));
  assert.ok(R.StAi_VehicleMost(3, 30, 12, 0) > R.StAi_VehicleMost(1, 30, 12, 0));
  assert.equal(R.StAi_VehicleMost(3, 30, 2, 0), 2);
  assert.equal(R.StAi_VehicleMost(3, 0, 12, 0), 1);
  assert.ok(R.StAi_VehicleMost(2, 40, 20, 9000) > R.StAi_VehicleMost(2, 40, 20, 500), "credits that lie about buy more vehicles");
});

test("a Radar Mast once two refineries stand, one and no more", () => {
  assert.equal(score(R.ST_AIW_RADAR, { ...start, refineries: 1 }), 0);
  assert.ok(score(R.ST_AIW_RADAR, { ...start, refineries: 2 }) > 0);
  assert.equal(score(R.ST_AIW_RADAR, { ...start, refineries: 4, have: { 10: 1 } }), 0);
});

test("a forced wave is paid for when half the side lies dead and it is needed", () => {
  assert.equal(R.StAi_ForceWave(10, 8, 100, 60, false), true, "the base is pressed");
  assert.equal(R.StAi_ForceWave(10, 8, 100, 0, false), false, "nothing happens: the next free wave will do");
  assert.equal(R.StAi_ForceWave(10, 8, 900, 0, true), true, "an attack under way and money to spare");
  assert.equal(R.StAi_ForceWave(10, 8, 100, 0, true), false);
  assert.equal(R.StAi_ForceWave(3, 1, 900, 100, true), false, "three men are no wave");
  assert.ok(R.StAi_ForceWave(2, 20, 12000, 0, true) && !R.StAi_ForceWave(2, 20, 12000, 0, false));   // match 8: 20,000 lay about
  assert.equal(R.StAi_ForceWave(6, 25, 900, 100, true), false);
  assert.equal(R.StAi_ForceWave(20, 2, -1, 100, true), false, "never into the reserve");
  assert.equal(R.StAi_ForceWave(8, 22, 4500, 0, false), true, "credits lie about: a third of the living is enough");
  assert.equal(R.StAi_ForceWave(4, 6, 7000, 0, false), false);
  assert.equal(R.StAi_ForceWave(3, 20, 8000, 0, true), true, "far too many credits: three men for the attack");
  assert.equal(R.StAi_ForceWave(3, 20, 8000, 0, false), false);
});

test("how far a point is off a straight walk, in tenths squared", () => {
  assert.equal(R.StAi_OffLine(0, 0, 3000, 0, 1500, 200), 400);
  assert.equal(R.StAi_OffLine(0, 0, 3000, 0, -300, 400), 2500, "before its start");
  assert.equal(R.StAi_OffLine(0, 0, 3000, 0, 3300, 0), 900, "past its end");
  assert.equal(R.StAi_OffLine(4224, 20000, 4224, 20000, 4224, 20100), 100, "no length");
  // from the north base's yard over the cliff to the lane: the ramp's middle is far off that line, the ramp's own line is not
  assert.ok(R.StAi_OffLine(5400, 20900, 4224, 17000, 4224, 19200) > 17 * 17);
  assert.ok(R.StAi_OffLine(4300, 20900, 4224, 17000, 4224, 19200) < 17 * 17);
});

test("credits that lie about: more towers, a second factory with three refineries, artillery without an attack", () => {
  assert.deepEqual([0, 4999, 5000, 8999, 9000, 60000].map((p) => R.StAi_Rich(p)), [0, 0, 1, 1, 2, 2]);
  const towers = (have, pool) => R.StAi_BuildScore(4, have, 0, 1, 4, 1, 0, 0, 5, 20, pool);
  assert.equal(towers(6, 4000), 0);
  assert.ok(towers(6, 5000) > 0 && towers(8, 5000) === 0 && towers(8, 9000) > 0 && towers(10, 9000) === 0);
  const factory = (refs, pool) => R.StAi_BuildScore(6, 1, 0, 1, refs, 1, 0, 0, 5, 20, pool);
  assert.ok(factory(3, 5000) > 0 && factory(3, 4000) === 0 && factory(5, 4000) > 0);
  const arty = (have, rich) => R.StAi_VehicleScore(6, have, 5, 0, 5, 6, false, rich);
  assert.ok(arty(0, 0) === 0 && arty(1, 1) > 0 && arty(2, 1) === 0 && arty(2, 2) > 0 && arty(3, 2) === 0);
});

test("the next order comes when a unit is near the end of the last, not 4 seconds later", () => {
  assert.deepEqual([0, 420, 600, 1000, 3200].map((d) => R.StAi_OrderWait(d)), [5, 5, 6, 22, 40], "tenths of a second");
});

test("nobody sits in a vehicle that goes nowhere", () => {
  const out = (still, o = {}) => R.StAi_CrewOut(still, o.most ?? 40, o.foes ?? 0, o.driver ?? false, o.sent ?? false, o.mending ?? false);
  assert.equal(out(39), false);
  assert.equal(out(40), true, "the gunner of one that stands");
  assert.equal(out(400, { foes: 1 }), false, "with an enemy in reach the gun is needed");
  assert.equal(out(400, { driver: true }), false, "a driver without an order waits at the wheel");
  assert.equal(out(79, { driver: true, sent: true }), false);
  assert.equal(out(80, { driver: true, sent: true }), true, "stuck on its way");
  assert.equal(out(400, { mending: true }), false);
  assert.equal(out(400, { most: 0 }), false);
  assert.deepEqual([0, 1, 2, 9].map((n) => R.StAi_CrewStays(n)), [90, 90, 180, 360]);
});
