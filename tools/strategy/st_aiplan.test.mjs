// The AI commander's plan without a game: include\st_aiplan.inc itself (the phase, what is built next, research, the jobs, the credits), turned into
// JavaScript by st_units.test.mjs's toJs and run against a table of situations.
//
//   node --test tools/strategy/st_aiplan.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { toJs } from "./st_units.test.mjs";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const R = toJs(fs.readFileSync(path.join(ROOT, "src", "include", "st_aiplan.inc"), "latin1"));
const { ST_PH_OPENING: O, ST_PH_ECONOMY: E, ST_PH_ARMY: A, ST_PH_FINISH: F } = R;
const NAME = { 1: "barracks", 2: "refinery", 3: "armory", 4: "tower", 5: "lab", 6: "factory", 7: "repair depot", 8: "forward barracks", 9: "barricade", 10: "radar", 11: "supply depot" };
const CAP = { 1: 4, 2: 0, 3: 3, 4: 8, 5: 1, 6: 2, 7: 2, 8: 4, 9: 0, 10: 1, 11: 3 };

const phase = (s) => R.StAp_Phase(s.was ?? 0, s.minutes ?? 0, s.barracks ?? 1, s.refineries ?? 0, s.labs ?? 0, s.factories ?? 0, s.depots ?? 0, s.supplies ?? true, s.ours ?? 1, s.theirs ?? 1, s.credits ?? 1000);
/** What it builds next in a situation. */
const next = (s) => {
  let best = 0, bs = 0;
  for (let w = 1; w <= 11; w++) {
    const have = w === 8 ? (s.have[1] ?? 0) : (s.have[w] ?? 0);
    const v = R.StAp_Build(w, have, CAP[w], s.phase, s.have[1] ?? 0, s.have[2] ?? 0, s.have[6] ?? 0, s.nodes ?? 1, s.danger ?? 0, s.vehicles ?? 0, s.credits ?? 1000, s.logistics ?? false, s.stock ?? 100, s.bare ?? 0, s.held ?? false);
    if (v > bs) { bs = v; best = w; }
  }
  return NAME[best] ?? "nothing";
};

test("the phases, and back again when what they stand on is lost", () => {
  assert.equal(phase({}), O);
  assert.equal(phase({ refineries: 2, minutes: 3 }), O, "no lab yet");
  assert.equal(phase({ refineries: 2, labs: 1, minutes: 3 }), E);
  assert.equal(phase({ refineries: 1, minutes: 9 }), E, "the opening does not last for ever");
  assert.equal(phase({ refineries: 3, labs: 1, factories: 1, minutes: 8 }), E, "no Supply Depot yet");
  assert.equal(phase({ refineries: 3, labs: 1, factories: 1, depots: 1, minutes: 8 }), A);
  assert.equal(phase({ refineries: 3, labs: 1, factories: 1, supplies: false, minutes: 8 }), A, "a match without supplies needs none");
  assert.equal(phase({ refineries: 3, labs: 1, factories: 1, depots: 1, minutes: 12, ours: 5, theirs: 2 }), F);
  assert.equal(phase({ was: F, refineries: 3, labs: 1, factories: 1, depots: 1, minutes: 12, ours: 3, theirs: 3 }), F);
  assert.equal(phase({ was: F, refineries: 3, labs: 1, factories: 1, depots: 1, minutes: 12, ours: 2, theirs: 3 }), A);
  assert.equal(phase({ was: F, refineries: 3, labs: 1, factories: 0, depots: 1, minutes: 30, ours: 5, theirs: 1 }), E, "the factory lost");
  assert.equal(phase({ was: A, barracks: 0, refineries: 3, labs: 1, factories: 1, depots: 1, minutes: 30 }), O);
});

test("the opening's order, one after the other", () => {
  const have = { 1: 1 }, order = [];
  for (let i = 0; i < 4; i++) { const n = next({ phase: O, have }); order.push(n); const w = Object.keys(NAME).find((k) => NAME[k] === n); have[w] = (have[w] ?? 0) + 1; }
  assert.deepEqual(order, ["refinery", "armory", "lab", "refinery"]);
});

test("a table of situations: what is built next", () => {
  const base = { 1: 1, 2: 2, 3: 1, 5: 1 };
  for (const [want, s, why] of [
    ["barracks", { phase: O, have: { 2: 3 } }, "nobody comes back without one"],
    ["factory", { phase: E, have: base }, "the factory before the third refinery"],
    ["supply depot", { phase: E, have: base, logistics: true }, "as soon as it may"],
    ["supply depot", { phase: E, have: { ...base, 6: 1 }, logistics: true, stock: 40 }, "the stock runs low"],
    ["refinery", { phase: E, have: { ...base, 6: 1, 11: 1 }, logistics: true }, "every node it can take"],
    ["tower", { phase: E, have: { ...base, 6: 1, 11: 1 }, nodes: 0, logistics: true }],
    ["radar", { phase: E, have: { ...base, 4: 2, 6: 1, 11: 1 }, nodes: 0, logistics: true }],
    ["forward barracks", { phase: E, have: { ...base, 4: 2, 6: 1, 10: 1, 11: 1 }, nodes: 0, logistics: true, held: true }],
    ["forward barracks", { phase: E, have: { ...base, 11: 1 }, logistics: true, held: true }, "the first one before the factory: everybody walks the whole map until it stands"],
    ["supply depot", { phase: E, have: { ...base, 1: 2, 4: 2, 6: 1, 10: 1, 11: 1 }, nodes: 0, logistics: true, bare: 1 }, "one for the forward barracks"],
    ["repair depot", { phase: A, have: { ...base, 4: 2, 6: 1, 10: 1, 11: 1 }, nodes: 0, vehicles: 3 }],
    ["tower", { phase: A, have: { ...base, 4: 3, 6: 1, 7: 1, 10: 1, 11: 1 }, nodes: 0, vehicles: 3, danger: 60, held: true }, "pressed hard: towers before another barracks"],
    ["tower", { phase: A, have: { ...base, 1: 2, 4: 5, 6: 2, 7: 1, 10: 1, 11: 2 }, nodes: 0, credits: 9000 }, "credits lie about"],
  ]) assert.equal(next(s), want, why ?? want);
  assert.notEqual(next({ phase: E, have: { ...base, 4: 2, 6: 1, 10: 1, 11: 1 }, nodes: 0, held: false }), "forward barracks", "no zone of its own there: none");
});

test("research: Logistics Management first where supplies are on, rockets only once armour was seen", () => {
  const cost = Array.from({ length: 20 }, (_, i) => i + 1);
  const order = (s) => { const done = new Set(), out = []; const need = { 12: 11, 9: 8, 10: 9 };
    while (out.length < (s.n ?? 3)) { let b = 0, bs = 0; for (const i of cost) { if (done.has(i) || (need[i] && !done.has(need[i]))) continue;
      const v = R.StAp_Research(i, s.phase, s.supplies ?? true, s.factories ?? 1, s.armour ?? 0, s.infantry ?? 5, s.bars ?? 0, s.losses ?? 0, 0, s.refineries ?? 3, s.credits ?? 1500); if (v > bs) { b = i; bs = v; } } done.add(b); out.push(b); } return out; };
  assert.equal(order({ phase: E })[0], 20);
  assert.ok(!order({ phase: E, supplies: false, n: 19 }).includes(20), "a match without supplies has no use for it");
  assert.ok(!order({ phase: E, n: 6 }).includes(3), "no armour seen: no rockets yet");
  assert.ok(order({ phase: A, armour: 3, n: 3 }).includes(3));
  assert.deepEqual(order({ phase: F, n: 3 }).slice(1), [11, 12], "the way to the Lance");
  assert.ok(order({ phase: A, bars: 8, n: 4 }).includes(4), "buildings bar the way: demolitions");
});

test("the jobs: posts first, then the attack, by phase and danger", () => {
  assert.deepEqual([O, E, A, F].map((p) => R.StAp_AttackShare(p, 0)), [30, 40, 60, 80]);
  assert.equal(R.StAp_AttackShare(A, 50), 30, "in danger half of them stay");
  assert.deepEqual([O, E, A, F].map((p) => R.StAp_PostRoom(20, R.StAp_AttackShare(p, 0), 3)), [11, 9, 5, 1]);
  assert.equal(R.StAp_PostRoom(3, 80, 3), 0);
  const { ST_AJ_GUARD: G, ST_AJ_ZONE: Z, ST_AJ_ESCORT: S } = R;
  assert.deepEqual([R.StAp_PostWant(S, E, 0, 0, false), R.StAp_PostWant(S, E, 0, 1, false)], [0, 2], "an escort after a truck was lost");
  assert.equal(R.StAp_PostWant(G, E, 0, 0, false), 2);
  assert.equal(R.StAp_PostWant(G, E, 6, 1, false), 5);
  assert.deepEqual([[E, 0, true], [E, 0, false], [F, 0, false], [F, 3, false]].map(([p, f, fr]) => R.StAp_PostWant(Z, p, f, 0, fr)), [2, 1, 0, 1]);
  assert.ok(R.StAp_PostRank(S, 0, 1, false) > R.StAp_PostRank(G, 0, 0, true) && R.StAp_PostRank(G, 0, 0, false) > R.StAp_PostRank(Z, 0, 0, true));
  assert.deepEqual([0, 1, 2].map((n) => R.StAp_PlaceLost(n)), [false, false, true]);
  const P = R.ST_AJ_PLANT;
  assert.deepEqual([[0, 0], [0, 1], [6, 1], [20, 2]].map(([f, l]) => R.StAp_PostWant(P, F, f, l, false)), [1, 2, 4, 4], "a refinery far from home: one man, more once somebody came");
  assert.ok(R.StAp_PostRank(G, 0, 0, false) > R.StAp_PostRank(P, 0, 0, false) && R.StAp_PostRank(P, 0, 0, false) > R.StAp_PostRank(Z, 0, 0, false));
});

test("where a guard stands: behind something low he can see over, a wall beside him, toward the enemy; never before a wall", () => {
  const g = R.StAp_GuardSpot;
  assert.equal(g(true, 2, 399, 0), -1);
  assert.ok(g(true, 0, 1000, 0) > g(false, 2, 1000, 0), "sandbags before a corner");
  assert.ok(g(false, 1, 1000, 0) > g(false, 0, 1000, 0) && g(false, 0, 1000, 0) > g(false, 0, 1000, 70));
  assert.ok(g(false, 0, 400, 180) > 0, "bad, but a spot");
});

test("credits that lie about: more vehicles, then waves", () => {
  assert.deepEqual([0, 3000, 6000, 20000].map((c) => R.StAp_Vehicles(5, 12, c)), [5, 6, 8, 12]);
  assert.equal(R.StAp_IdleWave(1, 20000, true), false);
  assert.equal(R.StAp_IdleWave(2, 6000, false), true);
  assert.equal(R.StAp_IdleWave(3, 3000, true), true);
  assert.equal(R.StAp_IdleWave(3, 2900, true), false);
});

test("what it does now: a table of situations", () => {
  const S = (o) => { const s = { phase: A, bar: 1, danger: 0, alive: 80, own: 20, foes: 15, free: 0, ours: 4, theirs: 4, lost: 0, credits: 1500, ...o };
    return R.StAp_Stance(s.phase, s.bar, s.danger, s.alive, s.own, s.foes, s.free, s.ours, s.theirs, s.lost, s.credits); };
  for (const [want, s, why] of [
    ["EXPAND", { phase: O, free: 5, ours: 1, theirs: 1 }, "free zones"],
    ["EXPAND", { phase: A, free: 1 }],
    ["ATTACK", {}, "the stronger one"],
    ["BUILD", { own: 10, foes: 20 }, "the weaker one grows"],
    ["ATTACK", { own: 10, foes: 20, credits: 7000 }, "it can afford it"],
    ["DEFEND", { danger: 60 }], ["DEFEND", { danger: 60, free: 2 }],
    ["RECOVER", { bar: 0, danger: 80 }], ["RECOVER", { lost: 2 }], ["RECOVER", { alive: 20 }],
    ["ATTACK", { alive: 20, credits: 12000 }, "rich: waves bring them back"],
    ["ATTACK", { phase: F, own: 5, foes: 40 }],
    ["BUILD", { phase: E, ours: 5, theirs: 4 }],
    ["EXPAND", { phase: E, ours: 3, theirs: 4 }, "behind, and strong enough"],
  ]) assert.equal(S(s), R["ST_AIS_" + want], why ?? want + JSON.stringify(s));
  assert.equal(R.StAp_Waits(R.ST_AIS_RECOVER, 60), true); assert.equal(R.StAp_Waits(R.ST_AIS_RECOVER, 130), false, "it never waits for ever");
  assert.equal(R.StAp_Waits(R.ST_AIS_DEFEND, 80), false); assert.equal(R.StAp_Waits(R.ST_AIS_BUILD, 0), false);
  assert.deepEqual([R.ST_AIS_ATTACK, R.ST_AIS_EXPAND, R.ST_AIS_DEFEND, R.ST_AIS_BUILD].map((s) => R.StAp_StanceShare(60, s)), [75, 60, 40, 60]);
});

test("where it attacks: the odds, and not the same failed attack again", () => {
  assert.deepEqual([[20, 0], [15, 10], [10, 10], [5, 20]].map(([a, b]) => R.StAp_OddsCost(a, b)), [0, 0, 150, 360]);
  assert.equal(R.StAp_NotAgain(0, 0, 3), false);
  assert.equal(R.StAp_NotAgain(1, 12, 14), true, "hardly more than last time");
  assert.equal(R.StAp_NotAgain(1, 12, 15), false, "a quarter more");
  assert.equal(R.StAp_NotAgain(3, 12, 40), true, "three times: somewhere else first");
  assert.equal(R.StAp_NeedMore(8, 1, 12, false, true, 1, 30), 15);
  assert.equal(R.StAp_NeedMore(10, 0, 0, true, false, 1, 30), 16, "the base without vehicles");
  assert.equal(R.StAp_NeedMore(10, 0, 0, true, false, 0, 30), 10, "there is no factory");
  assert.equal(R.StAp_NeedMore(20, 0, 0, false, true, 1, 10), 9, "never more than it has");
});

test("an attack is called off when it fails, not when it is hard", () => {
  assert.equal(R.StAp_CallOff(12, 2, 6, 25, 60), true, "most are gone");
  assert.equal(R.StAp_CallOff(12, 2, 6, 5, 60), false, "but it still does damage");
  assert.equal(R.StAp_CallOff(12, 6, 6, 25, 60), false);
  assert.equal(R.StAp_CallOff(3, 0, 6, 30, 60), false, "they are only arriving");
  assert.equal(R.StAp_CallOff(8, 4, 9, 65, 120), true);
  assert.equal(R.StAp_CallOff(8, 6, 0, 100, 160), true, "nothing moves there");
  assert.equal(R.StAp_CallOff(12, 0, 20, 39, 39), false, "too early to say");
});

test("answers: the nearest back to a zone being taken before all other posts, Anti-Air to aircraft", () => {
  const { ST_AJ_HELP: H, ST_AJ_ESCORT: S } = R;
  assert.deepEqual([0, 3, 20].map((f) => R.StAp_PostWant(H, A, f, 0, false)), [3, 5, 8]);
  assert.ok(R.StAp_PostRank(H, 0, 0, false) > R.StAp_PostRank(S, 9, 3, false));
  assert.deepEqual([0, 1, 2, 9].map((n) => R.StAp_AaTowers(n)), [0, 1, 2, 3]);
  assert.ok(R.StAp_Research(19, A, true, 1, 0, 5, 0, 0, 1, 3, 1500) > R.StAp_Research(1, A, true, 1, 0, 5, 0, 0, 1, 3, 1500));
});

test("where it builds: the best of a few places, by what the building is for", () => {
  const S = (w, back, walk, road, cover = 0, lost = 0) => R.StAp_SiteScore(R["ST_APW_" + w], back, walk, road, cover, lost);
  assert.ok(S("LAB", 4, 1500, 2000) > S("LAB", -3, 1200, 300), "the lab behind the truck");
  assert.ok(S("FACTORY", 1, 1500, 500) > S("FACTORY", 5, 1500, 3000), "a factory where its vehicles reach the road");
  assert.ok(S("SUPPLY", 0, 1500, 400) > S("SUPPLY", 4, 1500, 2500), "a depot by the road");
  assert.ok(S("RADAR", -3, 1500, -1) > S("RADAR", 3, 1500, -1), "the mast in front");
  assert.ok(S("AATOWER", 0, 1500, -1, 6) > S("AATOWER", 3, 1500, -1, 1), "the anti-air tower among its buildings");
  assert.ok(S("BARRACKS", 2, 1500, 500, 0, 0) > S("BARRACKS", 2, 1500, 500, 0, 1), "not where one was lost");
  assert.equal(S("LAB", 20, 0, -1), S("LAB", 8, 0, -1), "far behind is far enough");
});

test("no second loss in one place: never without a guard first", () => {
  assert.deepEqual([[0, 0], [1, 0], [1, 1], [1, 2], [2, 9]].map(([l, g]) => R.StAp_PlaceBad(l, g)), [false, true, true, false, true]);
});

test("towers cover the ways in, what matters, and each other", () => {
  const T = R.StAp_TowerSpot;
  assert.ok(T(6, 5, 0, 1, 3, 0) > T(6, 5, 0, 0, 0, 0));
  assert.ok(T(6, 5, 1, 0, 3, 0) < T(4, 5, 0, 1, 1, 0), "no second one in the same spot");
  assert.ok(T(8, 5, 0, 0, 1, 0) > T(2, 5, 0, 0, 1, 0));
  assert.ok(T(6, 5, 0, 1, 2, 1) < T(6, 5, 0, 1, 2, 0));
});

test("Anti-Tank Guns: once vehicles were met, before the factory when tanks come, on the ways they use, with an MG Tower beside", () => {
  const N = R.StAp_AtGuns, W = R.StAp_AtGunWant, S = R.StAp_AtGunSpot;
  assert.deepEqual([[0, 0], [5, 0], [8, 0], [1, 1], [20, 3], [90, 6]].map(([m, a]) => N(m, a, 4)), [0, 0, 1, 1, 3, 4]);
  assert.equal(N(50, 5, 0), 0, "none allowed");
  assert.equal(W(0, 0, A, 0, 0, 3), 0);
  assert.equal(W(1, 1, A, 2, 50, 3), 0, "as many as wanted stand");
  assert.equal(W(0, 1, E, 2, 0, 0), 0, "an income first");
  const factory = R.StAp_Build(6, 0, 2, E, 1, 2, 0, 1, 0, 0, 1000, false, 100, 0, false), second = R.StAp_Build(2, 1, 0, E, 1, 1, 0, 1, 0, 0, 1000, false, 100, 0, false);
  assert.ok(W(0, 1, E, 1, 0, 1) > factory && W(0, 1, E, 1, 0, 1) < second, "tanks: before the factory, after the second refinery");
  assert.ok(W(0, 1, E, 0, 0, 2) < factory && W(1, 2, A, 2, 0, 2) < factory);
  assert.ok(S(2, 6, 0, 0, 1, 0) > S(8, 0, 0, 0, 1, 0), "where vehicles were seen before where many ways meet");
  assert.ok(S(6, 8, 1, 0, 2, 0) < S(6, 4, 0, 0, 2, 0), "not two in one place");
  assert.ok(S(6, 4, 0, 1, 2, 0) > S(6, 4, 0, 0, 2, 0) && S(6, 4, 0, 1, 2, 1) < S(6, 4, 0, 1, 2, 0));
});

test("aircraft: after the economy and the first vehicle, fewer when anti-air waits, no loss replaced at once", () => {
  const T = R.StAp_FlightResearch, H = R.StAp_Helipad, V = R.StAp_Flyer;
  assert.equal(T(false, O, 1, 1, 0, 0, 0), 20, "not in the opening");
  assert.ok(T(false, E, 0, 1, 0, 0, 0) < 100 && T(false, E, 1, 0, 0, 0, 0) < 100, "the factory and a ground vehicle first");
  assert.ok(T(false, E, 1, 1, 0, 0, 0) > 500 && T(false, E, 1, 1, 0, 0, 0) < R.StAp_Research(20, E, true, 1, 0, 0, 0, 0, 0, 2, 900), "but never before Logistics Management");
  assert.ok(T(true, A, 1, 2, 0, 0, 0) < 100 && T(true, A, 1, 2, 1, 0, 0) > 500, "Gunship Armament once one flies");
  assert.ok(T(false, A, 1, 1, 0, 3, 0) < T(false, A, 1, 1, 0, 0, 0));
  assert.equal(T(false, A, 1, 1, 0, 0, 80), 20, "not under attack");
  assert.equal(H(0, false, 2, 0, 0), 0); assert.equal(H(1, true, 2, 0, 0), 0); assert.equal(H(0, true, 0, 0, 0), 0); assert.equal(H(0, true, 1, 70, 0), 0);
  const depot = R.StAp_Build(R.ST_APW_SUPPLY, 0, 3, A, 1, 2, 1, 1, 0, 1, 1000, true, 80, 0, false);
  assert.ok(H(0, true, 1, 0, 0) > 0 && H(0, true, 1, 0, 0) < depot, "after the first Supply Depot");
  assert.ok(V(false, 0, 1, 8, 0, -1, 0, 0, false, 2000) > 0 && V(true, 0, 1, 8, 0, -1, 0, 0, false, 2000) > V(false, 0, 1, 8, 0, -1, 0, 0, false, 2000));
  assert.equal(V(false, 1, 1, 8, 0, -1, 0, 0, false, 9000), 0, "one transport"); assert.ok(V(true, 1, 1, 8, 0, -1, 0, 0, false, 9000) > 0, "a second gunship when rich");
  assert.equal(V(false, 0, 1, 5, 0, -1, 0, 0, false, 2000), 0, "nobody to fly and ride in it");
  assert.equal(V(false, 0, 1, 8, 1, 60, 0, 0, false, 2000), 0, "lost a minute ago"); assert.ok(V(false, 0, 1, 8, 1, 130, 0, 0, false, 2000) > 0);
  assert.equal(V(false, 0, 1, 8, 3, 200, 0, 0, false, 2000), 0, "longer each time"); assert.equal(V(true, 0, 1, 8, 0, -1, 0, 3, true, 9000), 0, "three towers wait");
});

test("the lab does not stand idle while the side can pay", () => {
  assert.equal(R.StAp_LabFirst(10, 500, 400), false, "a building may be next");
  assert.equal(R.StAp_LabFirst(45, 500, 400), true);
  assert.equal(R.StAp_LabFirst(45, 900, 400), false, "a building it needs");
  assert.equal(R.StAp_LabFirst(45, 720, 400), false, "the first factory, a refinery, the first forward barracks");
  assert.equal(R.StAp_LabFirst(130, 900, 400), true);
  assert.equal(R.StAp_LabFirst(999, 990, 400), false, "one it dies without");
  assert.equal(R.StAp_LabFirst(130, 0, -1), false);
  assert.equal(R.StAp_LabInstead(61, 400, 210), true); assert.equal(R.StAp_LabInstead(61, 400, 150), false); assert.equal(R.StAp_LabInstead(20, 400, 399), false);
});

test("supply routes are a standing job: so many trucks, and what an ambush changes", () => {
  assert.deepEqual([[0, 0], [1, 0], [3, 0], [1, 2], [5, 3]].map(([f, l]) => R.StAp_Trucks(f, l, 4)), [1, 2, 4, 3, 4]);
  assert.equal(R.StAp_Trucks(3, 0, 3), 3);
  assert.deepEqual([[0, -1], [0, 10], [2, 10], [9, 10], [0, 200]].map(([f, s]) => R.StAp_TruckDanger(f, s)), [0, 40, 80, 100, 0]);
});

test("the artillery's fire plan: towers first, by the attack's target before others, never where its own are", () => {
  const S = R.StAp_ShellWorth, [B, T, K, G] = [1, 2, 3, 4];
  assert.ok(S(T, true, false, false, 0, false) > S(K, true, false, false, 0, false)); assert.ok(S(K, true, false, false, 0, false) > S(B, true, false, false, 0, false));
  assert.ok(S(B, true, false, true, 0, false) > S(T, true, false, false, 0, false), "by the attack's target");
  assert.ok(S(K, true, false, false, 0, true) > S(T, true, false, false, 0, false) - 1, "it does not lay anew for little");
  assert.equal(S(T, true, true, true, 5, true), -1); assert.equal(S(T, false, false, true, 5, true), -1); assert.equal(S(G, true, false, true, 2, false), -1); assert.ok(S(G, true, false, false, 3, false) > 0);
  assert.deepEqual([[2299, 0], [2300, 0], [9500, 1], [9501, 0], [5000, 2]].map(([d, n]) => !!R.StAp_ArtyStays(d, 2000, 10000, n)), [false, true, true, false, false]);
});

test("walls where attacks came: after them, with credits to spare, more after more attacks", () => {
  assert.deepEqual([0, 1, 2, 3, 9].map((n) => R.StAp_WallsWanted(n)), [0, 4, 6, 8, 8]);
  const N = (...a) => !!R.StAp_WallNow(...a);
  assert.ok(N(1, 0, 20, 0, 0, 700)); assert.ok(N(1, 3, 899, 0, 29, 700));
  for (const a of [[1, 4, 20, 0, 0, 900], [1, 0, 14, 0, 0, 900], [1, 0, 900, 0, 0, 900], [1, 0, 20, 1, 0, 900], [1, 0, 20, 0, 30, 900], [1, 0, 20, 0, 0, 699], [0, 0, 20, 0, 0, 900]]) assert.ok(!N(...a), String(a));
  assert.deepEqual([0, 1, 2, 3].map((i) => R.StAp_WallKind(i, true, true)), [8, 7, 8, 9]);
  assert.deepEqual([0, 1, 2, 3].map((i) => R.StAp_WallKind(i, false, false)), [6, 7, 6, 7], "no scrap wall before its research");
  assert.deepEqual([0, 1, 2, 3, 4].map((i) => R.StAp_WallSide(i, 170) + 0), [0, 170, -170, 340, -340]);
});

test("the mutants on the way: a man alone waits for those behind, not for ever and never before the enemy", () => {
  const W = (...a) => !!R.StAp_MarchWaits(...a);
  assert.ok(W(20, 0, 2, 0, 0)); assert.ok(W(20, 1, 1, 0, 24));
  for (const a of [[7, 0, 3, 0, 0], [20, 3, 3, 0, 0], [20, 0, 0, 0, 0], [20, 0, 1, 0, 0], [20, 0, 3, 1, 0], [20, 0, 3, 0, 25]]) assert.ok(!W(...a), String(a));
  assert.ok(R.StAp_MarchFights(1000, 9, 0, 39)); assert.ok(!R.StAp_MarchFights(1000, 9, 0, 40)); assert.ok(!R.StAp_MarchFights(1100, 9, 0, 0)); assert.ok(!R.StAp_MarchFights(500, 4, 0, 0)); assert.ok(!R.StAp_MarchFights(500, 9, 1, 0));
  assert.deepEqual([[5, 0], [6, 0], [6, 479], [6, 480], [6, -1]].map(([n, t]) => !!R.StAp_NestKnown(n, t)), [false, true, true, false, false]);
});

test("the second front: only with a base, credits and vehicles, and the attack keeps what it needs", () => {
  const S = R.StAp_SecondFront;
  assert.equal(S(24, 10, A, 4000, 6, 0), 9); assert.equal(S(40, 10, A, 4000, 6, 0), 12, "never the larger part");
  for (const a of [[24, 10, E, 4000, 6, 0], [24, 10, A, 2999, 6, 0], [24, 10, A, 4000, 2, 0], [24, 10, A, 4000, 6, 40], [13, 10, A, 4000, 6, 0], [9, 3, A, 4000, 6, 0]]) assert.equal(S(...a), 0);
  assert.deepEqual([2, 3, 6, 12].map((n) => R.StAp_SecondCars(n)), [0, 1, 2, 3]);
  assert.ok(R.StAp_RaidWorth(2, 0, 10) > R.StAp_RaidWorth(1, 0, 10)); assert.equal(R.StAp_RaidWorth(0, 0, 10), 0); assert.equal(R.StAp_RaidWorth(2, 7, 10), 0, "too well guarded");
});

test("vehicles that stand with their crew: aside twice, then on foot; repairs only where a depot is; room at the factory", () => {
  const J = R.StAp_VehJam;
  assert.deepEqual([[false, 44, 0], [false, 45, 0], [true, 0, 0], [true, 5, 1], [true, 5, 2], [false, 60, 2]].map((a) => J(...a)), [0, 1, 1, 1, 2, 2]);
  const M = (...a) => !!R.StAp_VehMends(...a);
  assert.equal(M(true, 1, 0, -1), true); assert.equal(M(true, 0, 0, -1), false, "nothing mends it there");
  assert.equal(M(true, 1, 220, -1), false, "it does not get to the pad"); assert.equal(M(true, 1, 0, 60), false); assert.equal(M(true, 1, 0, 120), true); assert.equal(M(false, 1, 0, -1), false);
  assert.deepEqual([[true, true, 6], [true, false, 5], [false, true, 19], [false, true, 20], [false, false, 99]].map((a) => !!R.StAp_VehParks(...a)), [true, false, false, true, false]);
});

test("a factory's pad has room, and no vehicle holds its crew at the base", () => {
  const P = (...a) => !!R.StAp_PadRoom(...a);
  assert.equal(P(100, 800), false, "rustwater's west wall: the nose is in it");
  assert.equal(P(330, 450), true); assert.equal(P(800, 200), false);
  const H = (s, o = {}) => R.StAp_BaseHold(s, o.sent ?? true, o.personal ?? false, o.foes ?? 0, o.mending ?? false, o.moves ?? 0);
  assert.deepEqual([59, 60, 600].map((s) => H(s)), [0, 1, 1]);
  assert.deepEqual([0, 1, 2, 5].map((moves) => H(60, { moves })), [1, 1, 2, 2]);
  assert.equal(H(900, { personal: true, moves: 2 }), 0, "a person's vehicle is never touched");
  assert.equal(H(900, { foes: 1 }), 0, "it fights");
  assert.deepEqual([60, 239, 240].map((s) => H(s, { mending: true })), [0, 0, 1]);
  assert.deepEqual([60, 179, 180].map((s) => H(s, { sent: false })), [0, 0, 2]);
});

test("the final push: when it begins, when it stops, the waves", () => {
  const P = (o = {}) => { const s = { m: 20, bar: 1, danger: 0, own: 30, foes: 25, ours: 4, theirs: 4, left: 12, ...o }; return !!R.StAp_Pushes(s.m, s.bar, s.danger, s.own, s.foes, s.ours, s.theirs, s.left); };
  assert.equal(P(), false, "level at 20 minutes: not yet");
  assert.equal(P({ ours: 6 }), true, "two zones ahead");
  assert.equal(P({ ours: 6, m: 14 }), false);
  assert.equal(P({ left: 4, ours: 1 }), true, "hardly anything stands");
  assert.equal(P({ left: 3, m: 5 }), false, "nobody has much in the opening");
  assert.equal(P({ m: 25 }), true);
  assert.equal(P({ m: 41, ours: 2, theirs: 6, own: 20, foes: 25 }), true, "late, and behind in zones: somebody has to end it");
  assert.equal(P({ m: 41, own: 15 }), false);
  assert.equal(P({ m: 41, bar: 0 }), false); assert.equal(P({ m: 41, danger: 75 }), false); assert.equal(P({ m: 41, own: 5, foes: 2 }), false);
  assert.equal(P({ m: 45, own: 27, foes: 27 }) && P({ m: 45, own: 27, foes: 27, ours: 4, theirs: 4 }), true, "both sides at once");
  const E = R.StAp_PushEnds;
  assert.deepEqual([[1, 0, 20, 30, 1], [1, 0, 20, 30, 3], [1, 0, 20, 30, 4], [0, 0, 40, 5, 0], [1, 85, 10, 30, 0], [1, 85, 30, 10, 0]].map((a) => !!E(...a)), [false, false, true, true, true, false], "one lost attack does not end it");
  assert.deepEqual([[59, 10], [60, 10], [20, 45], [20, 44]].map((a) => !!R.StAp_PushReady(...a)), [false, true, true, false]);
  assert.equal(R.StAp_PushNeed(30, 30), 21); assert.equal(R.StAp_PushNeed(12, 30), 12); assert.equal(R.StAp_PushNeed(12, 3), 3);
  assert.equal(!!R.StAp_PushStays(10, 1, 20, 9), true, "it still does damage");
  assert.equal(!!R.StAp_PushStays(60, 1, 5, 9), false); assert.equal(!!R.StAp_PushStays(60, 6, 5, 9), true); assert.equal(!!R.StAp_PushStays(150, 6, 0, 9), false, "stuck is stuck");
  assert.equal(!!R.StAp_PushWave(5, 15, 0), true); assert.equal(!!R.StAp_PushWave(5, 15, -1), false); assert.equal(!!R.StAp_PushWave(2, 3, 900), false);
  assert.ok(R.StAp_PushWorth(true, false, 0) > R.StAp_PushWorth(false, false, 0));
  assert.ok(R.StAp_PushWorth(false, true, 500) > R.StAp_PushWorth(true, true, 9000), "what stands beside the last one before one far away");
});

test("an attack goes in together: the one far ahead waits, but never under fire, at the target or for long", () => {
  const C = R.StAp_CloseUp;
  assert.equal(C(8, 13, 0, 0), true);
  assert.equal(C(8, 11, 0, 0), false, "near enough");
  assert.equal(C(8, 13, 1, 0), false, "he sees an enemy"); assert.equal(C(4, 20, 0, 0), false, "he is there"); assert.equal(C(8, 13, 0, 25), false);
});

test("a gathered attack goes in when nearly half of those sent are together", () => {
  assert.equal(R.StAp_Together(6, 29, 99, 98), false, "the first trial's Furnace Nine");
  assert.equal(R.StAp_Together(14, 29, 60, 98), true);
  assert.equal(R.StAp_Together(6, 29, 196, 98), true, "not for ever");
  assert.equal(R.StAp_Together(3, 5, 50, 98), true, "a small one as before");
});

test("aircraft the AI commander flies: who gets in, when they leave, when they make room on the pad", () => {
  assert.equal(R.StAp_AirCrew(true, true), 3, "the gunship: the chin gun and two door guns");
  assert.equal(R.StAp_AirCrew(false, false), 2);
  assert.equal(R.StAp_AirCrew(false, true), 5, "the transport: two door guns and three who ride");
  const G = (o = {}) => { const s = { gun: false, target: true, clear: true, hull: 100, in: 5, secs: 0, ...o }; return !!R.StAp_AirGoes(s.gun, s.target, s.clear, s.hull, s.in, s.secs); };
  assert.equal(G(), true);
  assert.equal(G({ target: false }), false);
  assert.equal(G({ clear: false }), false, "an Anti-Air Tower by the way");
  assert.equal(G({ hull: 59 }), false);
  assert.deepEqual([[3, 19], [3, 20], [1, 44], [1, 45], [0, 500]].map(([n, secs]) => G({ in: n, secs })), [false, true, false, true, false], "never an empty cabin");
  assert.equal(G({ gun: true, in: 0, secs: 29 }), false);
  assert.equal(G({ gun: true, in: 0, secs: 30 }), true);
  assert.equal(R.StAp_AirParks(true, 100, 25), true);
  assert.equal(R.StAp_AirParks(true, 94, 99), false, "it is being mended");
  assert.equal(R.StAp_AirParks(false, 100, 99), false);
  assert.equal(R.StAp_AirHolds(-1), false, "nobody stands beside it");
  assert.equal(R.StAp_AirHolds(0), true);
  assert.equal(R.StAp_AirHolds(5), true);
  assert.equal(R.StAp_AirHolds(6), false, "he only stands there");
  assert.equal(R.StAp_AirLetsOut(1, 9), true);
  assert.equal(R.StAp_AirLetsOut(1, 10), false);
  assert.equal(R.StAp_AirLetsOut(0, 0), false, "nobody to wait for");
});

test("dead bots come back where they are needed", () => {
  const F = R.ST_ASP_FRONT, H = R.ST_ASP_HELP, A = R.ST_ASP_ATTACK, B = R.ST_ASP_BUILD;
  const all = (e, foes, att, fr) => [0, 1, 2, 3, 4, 5].map((n) => R.StAp_SpawnFor(n, e, foes, att, fr));
  assert.deepEqual(all(false, 0, false, false), [F, F, F, F, F, F]);
  assert.deepEqual(all(false, 0, true, true), [A, A, A, A, A, A]);
  assert.deepEqual(all(false, 3, true, false), [A, H, H, A, H, H], "two of three save the place, the attack goes on");
  assert.deepEqual(all(false, 6, true, false), [H, H, H, H, H, H], "a big attack: all of them");
  assert.deepEqual(all(true, 0, true, true), [B, B, B, B, B, B]);
  assert.deepEqual(all(true, 3, false, true), [F, H, H, F, H, H]);
});

test("a spawn point is worth more the nearer it is, less under enemy eyes, nothing when they stand at it or it has no supplies", () => {
  const w = R.StAp_SpawnWorth;
  assert.ok(w(1000, 0, -1) > w(4000, 0, -1) && w(1000, 1, -1) < w(1000, 0, -1));
  assert.equal(w(0, 3, -1), -1);
  assert.equal(w(0, 0, 0), -1);
  assert.ok(w(3000, 0, 2) < w(9000, 0, 40) && w(3000, 0, 2) > 0, "its last supplies are kept while another will do");
  assert.ok(w(90000, 2, 1) > 0);
});

test("a dead bot comes back at a held zone only when that is much nearer; one of four stays for a vehicle that waits at the base", () => {
  const z = (n, zone, point, idle) => !!R.StAp_ZoneBack(n, zone, point, idle);
  assert.equal(z(1, 5000, 16000, 0), true);
  assert.equal(z(1, 5000, 5000 + R.ST_AZ_GAIN - 1, 0), false, "hardly nearer: the barracks");
  assert.equal(z(1, -1, 16000, 0), false, "no zone");
  assert.equal(z(1, 5000, -1, 0), true, "no spawn point for it");
  assert.deepEqual([0, 1, 2, 3, 4].map((n) => z(n, 5000, 16000, 2)), [false, true, true, true, false]);
});

test("a person under fire: one enemy is enough while he is alone, and never more than five come", () => {
  const p = R.StAp_PersonNeeds;
  assert.deepEqual([p(0, 1), p(1, 1), p(1, 2), p(1, 3), p(3, 1), p(12, 1), p(2, 8)], [0, 3, 2, 0, 5, 5, 0]);
});

test("the reserve: half at home in danger, one of four while nothing threatens the base", () => {
  const home = (danger, tempo) => [0, 1, 2, 3, 4, 5, 6, 7].filter((i) => R.StAp_ReserveHome(i, danger, tempo)).length;
  assert.deepEqual([home(0, false), home(0, true), home(20, true)], [4, 2, 4]);
});

test("an attack goes on while its men are on their way there", () => {
  assert.equal(!!R.StAp_CallOff(12, 1, 6, 25, 60, 0), true);
  assert.equal(!!R.StAp_CallOff(12, 1, 6, 25, 60, 8), false, "eight are coming back to it");
  assert.equal(!!R.StAp_CallOff(12, 1, 6, 100, 160, 8), true, "nothing moves there");
});

test("a target is worth more where the enemy, a person of ours or our vanguard is", () => {
  assert.deepEqual([R.StAp_LateGo(1, 10), R.StAp_LateGo(1, 10, R.ST_TEMPO_WAIT), R.StAp_CloseUp(8, 14, 0, 10), R.StAp_CloseUp(8, 14, 0, 10, R.ST_TEMPO_WAIT)].map(Boolean), [false, true, true, false], "shorter waits");
  const w = R.StAp_TempoWorth;
  assert.equal(w(false, false, false, 1), 0);
  assert.ok(w(true, false, false, 0) > 0 && w(false, true, false, 0) > 0 && w(false, false, true, 0) > w(true, true, false, 0));
  const fail = (n) => w(true, false, false, n) - 90 * n;   // what StAi_TargetScore takes for each failure
  assert.ok(fail(0) - fail(1) === 20 && fail(1) - fail(2) === 90, "the first failure weighs little, the next as ever");
});

test("the vanguard: the attack keeps six men and what it needs, and nobody goes ahead where the zone is fought for", () => {
  const v = R.StAp_Vanguard;
  assert.deepEqual([v(25, 5, 0), v(16, 7, 0), v(14, 12, 0), v(11, 5, 0), v(40, 7, 0), v(25, 5, 3)], [14, 8, 0, 5, 14, 0]);
  assert.deepEqual([[3, 0], [4, 0], [4, 4], [4, 5]].map(([a, f]) => !!R.StAp_GoesStraight(a, f, false)), [false, true, true, false]);
  assert.deepEqual([0, 2, 3].map((f) => !!R.StAp_GoesStraight(0, f, true)), [true, true, false], "a free zone: straight to it");
});

test("a retake of the key zone gathers a little before the side's own nearest zone, never nearer than any attack", () => {
  assert.deepEqual([32, 30, 11, 9, 0].map((b) => R.StAp_RetakeKeep(b)), [29, 27, 8, 8, 8]);
});

test("one of five of the bots sits at a wheel or a gun; who only rides gets out before the fight", () => {
  assert.deepEqual([[24, 3], [24, 4], [6, 1], [6, 2]].map(([b, s]) => !!R.StAp_SeatRoom(b, s)), [true, false, true, false]);
  assert.deepEqual([2800, 2801].map((a) => !!R.StAp_CarrierStops(a)), [true, false]);
  assert.deepEqual([[2800, 0], [2801, 0], [9000, 1]].map(([a, f]) => !!R.StAp_RiderOut(a, f)), [true, false, true]);
});

test("a vehicle at the base goes twelve seconds after its driver got in, whoever is still on his way to it", () => {
  assert.deepEqual([[true, 0], [true, 11], [true, 12], [false, 60]].map(([b, s]) => !!R.StAp_VehGoes(b, s)), [false, false, true, false]);
});

test("a rescue wave: more enemies than its own people there, three who wait, a spawn point near enough", () => {
  const r = (o = {}) => { const a = { waiting: 3, own: 2, foes: 3, spare: 0, dist: 3000, ...o }; return !!R.StAp_RescueWave(a.waiting, a.own, a.foes, a.spare, a.dist); };
  assert.equal(r(), true);
  for (const o of [{ waiting: 2 }, { own: 3 }, { foes: 2, own: 0 }, { spare: -1 }, { dist: 5001 }, { dist: -1 }]) assert.equal(r(o), false, JSON.stringify(o));
});

test("one of its people under fire: two enemies at least and more than friends; as many go as are too few, five at the most", () => {
  assert.deepEqual([[1, 1], [2, 1], [2, 2], [6, 2], [0, 1]].map(([f, o]) => R.StAp_NeedsHelp(f, o)), [0, 1, 0, 4, 0]);
  const M = R.ST_AJ_MATES;
  assert.deepEqual([1, 3, 12].map((f) => R.StAp_PostWant(M, R.ST_PH_ARMY, f, 0, false)), [2, 4, 5]);
  assert.ok(R.StAp_PostRank(R.ST_AJ_HELP, 0, 0, false) > R.StAp_PostRank(M, 10, 0, false), "a place that is being lost comes first");
  assert.ok(R.StAp_PostRank(M, 1, 0, false) > R.StAp_PostRank(R.ST_AJ_ESCORT, 0, 1, false));
});

test("the scout: when one goes, when he turns back, how long until the next", () => {
  const w = (u, d, s) => !!R.StAp_ScoutWanted(u, d, s), s = R.StAp_ScoutStep;
  assert.deepEqual([w(12, 0, false), w(5, 0, false), w(12, 60, false), w(12, 0, true)], [true, false, false, false]);
  assert.equal(s(20, 100, 0, 0, false), R.ST_SO_ON);
  assert.equal(s(20, 1, 5, 80, false), R.ST_SO_SEEN, "seen is seen, whatever it cost");
  assert.deepEqual([s(20, 100, 2, 0, false), s(20, 100, 1, 30, false), s(20, 100, 0, 22, true), s(20, 100, 1, 22, false)], [R.ST_SO_BACK, R.ST_SO_BACK, R.ST_SO_BACK, R.ST_SO_ON]);
  assert.deepEqual([s(130, 200, 0, 0, true), s(130, 200, 0, 0, false), s(150, 200, 0, 0, false)], [R.ST_SO_LATE, R.ST_SO_ON, R.ST_SO_LATE]);
  assert.ok(R.StAp_ScoutPause(R.ST_SO_SEEN) < R.StAp_ScoutPause(R.ST_SO_LATE) && R.StAp_ScoutPause(R.ST_SO_LATE) < R.StAp_ScoutPause(R.ST_SO_GONE));
});

test("the Mech walker: after two other vehicles, one, and back to a pad hurt or empty", () => {
  const r = R.StAp_WalkerResearch, s = R.StAp_WalkerScore, b = (...a) => !!R.StAp_WalkerBack(...a);
  assert.deepEqual([r(1, 1, 4, 9000), r(3, 0, 4, 9000), r(3, 1, 1, 9000)], [25, 25, 25]);
  assert.ok(r(3, 1, 2, 1000) > 300 && r(3, 1, 2, 90000) < 500, "never before the armour or the tanks");
  assert.deepEqual([s(0, 1, 20, 0, false, 5000), s(1, 4, 20, 0, false, 5000), s(0, 4, 5, 0, false, 5000), s(0, 4, 20, 3, false, 3000)], [0, 0, 0, 0]);
  assert.ok(s(0, 2, 20, 0, false, 1000) > 0 && s(1, 4, 20, 0, true, 9500) > 0 && s(2, 4, 20, 0, true, 90000) === 0);
  assert.deepEqual([b(false, 100, 100, 1, 2, 0, -1), b(false, 39, 100, 1, 2, 0, -1), b(false, 39, 100, 0, 1, 0, -1), b(false, 100, 29, 0, 1, 0, -1)], [false, true, false, true]);
  assert.deepEqual([b(true, 89, 100, 1, 2, 50, -1), b(true, 90, 80, 1, 2, 50, -1), b(true, 50, 10, 1, 2, 240, -1), b(false, 20, 10, 1, 2, 0, 60)], [true, false, false, false]);
  assert.equal(b(false, 10, 0, 0, 0, 0, -1), false, "no pad, no way back");
});

test("those late for an attack follow it three together, or after 25 seconds", () => {
  const g = (n, w) => !!R.StAp_LateGo(n, w), sm = R.StAp_SmokeResearch;
  assert.deepEqual([sm(1, 1, 3, 4), sm(3, 0, 3, 4), sm(3, 1, 0, 4)], [50, 50, 50], "smoke for tanks that are there");
  const mi = R.StAp_MinesResearch;
  assert.deepEqual([mi(1, 4), mi(3, 0)], [45, 45], "mines: only against vehicles it has met");
  assert.ok(mi(3, 1) > 200 && mi(3, 9) <= 410);
  assert.ok(sm(3, 1, 2, 0) < 300 && sm(3, 1, 2, 5) > 300 && sm(3, 1, 2, 50) <= 420, "more after losses, never before the weapons it needs");
  assert.deepEqual([g(0, 99), g(1, 0), g(2, 24), g(3, 0), g(1, 25)], [false, false, false, true, true]);
});

test("three and four sides: which enemy it makes war on, and that it does not swing", () => {
  const sc = (o) => R.StAp_FoeScore(o.way ?? 40, o.least ?? 40, o.zones ?? 2, o.most ?? 2, o.found ?? false, o.truck ?? true, o.turn ?? 0);
  // four bases equally far, equally strong: each goes for another one, nobody has three against him
  const pick = [1, 2, 3, 4].map((side) => [1, 2, 3, 4].filter((n) => n !== side)
    .map((n) => [n, sc({ turn: ((n - side + 4) % 4) - 1 })]).sort((a, b) => b[1] - a[1])[0][0]);
  assert.deepEqual(pick, [2, 3, 4, 1]);
  assert.ok(sc({ way: 40, turn: 2 }) > sc({ way: 60, turn: 0 }), "a clearly nearer one goes before the order");
  assert.ok(sc({ zones: 0, most: 4 }) > sc({ zones: 4, most: 4 }), "the weaker of two as near");
  assert.ok(sc({ way: 80, zones: 0, most: 4 }) < sc({ way: 40, zones: 4, most: 4 }), "not one twice as far because he is weak");
  assert.ok(sc({ truck: false }) > sc({}), "one without his truck is nearly beaten");
  assert.ok(sc({ way: 400, least: 0 }) > 0 && sc({ way: 0, least: 0 }) >= 300, "a base next door divides by nothing");
  const t = (old, best, os, bs, lives, busy, held) => !!R.StAp_FoeTurns(old, best, os, bs, lives, busy, held);
  assert.deepEqual([t(0, 2, 0, 250, false, false, 0), t(2, 3, 0, 250, false, false, 5)], [true, true], "the first one, and at once when the old one is out");
  assert.deepEqual([t(2, 3, 200, 290, true, false, 239), t(2, 3, 200, 229, true, false, 900), t(2, 3, 200, 230, true, false, 240)], [false, false, true]);
  assert.deepEqual([t(2, 3, 0, 290, false, true, 900), t(2, 0, 0, 0, false, false, 900), t(2, 2, 0, 300, false, false, 900)], [false, false, false], "never in an attack, never nobody");
  // zones that change hands all the time: over an hour it turns a few times at the most
  let foe = 2, since = 0, turns = 0;
  for (let s = 0; s < 3600; s += 10) {
    const z = { 2: (s / 10) % 3, 3: (s / 10 + 1) % 3, 4: (s / 10 + 2) % 3 }, most = 2;
    const pts = [2, 3, 4].map((n) => [n, sc({ zones: z[n], most, turn: n - 2 })]).sort((a, b) => b[1] - a[1]);
    if (t(foe, pts[0][0], pts.find((p) => p[0] === foe)[1], pts[0][1], true, false, s - since)) { foe = pts[0][0]; since = s; turns++; }
  }
  assert.equal(turns, 0);
  assert.deepEqual([R.StAp_ZoneOf(true, true), R.StAp_ZoneOf(false, true), R.StAp_ZoneOf(true, false), R.StAp_ZoneOf(false, false)], [70, 45, 30, 30]);
});

test("three and four sides: nothing of it runs with two, and never two commanders in a frame", () => {
  const src = fs.readFileSync(path.join(ROOT, "src", "st_aicmdr.sma"), "latin1").replace(/\r/g, "");
  const fn = (head) => { const i = src.indexOf("\n" + head + "\n{"); assert.ok(i > 0, head); return src.slice(i, src.indexOf("\n}\n", i)); };
  assert.match(fn("bool:many()"), /return St_Sides\(\) > 2 && get_pcvar_num\(g_cv_foes\) > 0;/);
  for (const f of ["bool:foe_lives(side, other)", "near_foe(side, const Float:at[3])"]) assert.match(fn(f), /if \(!many\(\)\)/, f);
  assert.match(fn("foe_id(side)"), /many\(\) \? foe_of\(side\) : 1/);
  assert.match(fn("public task_tick()"), /g_turn2 = many\(\);/);
  // the clock and the frames, as the plugin's: a tick each 0.1 s at two frame rates
  for (const [sides, dt] of [[2, 0.01], [3, 0.01], [4, 0.01], [4, 0.1], [4, 0.2]]) {
    let ticks = 0, turn2 = false, at = -1, next = 0;
    const had = Array(sides + 1).fill(0), many = sides > 2;
    for (let k = 1; k * dt < 60; k++) {
      const now = k * dt; let n = 0;
      const side = () => { had[1 + (++ticks % sides)]++; at = now; n++; };
      if (turn2 && now !== at) { turn2 = false; side(); }
      if (now >= next) { next = now + 0.1 - 1e-9; if (!(now === at && many)) { side(); turn2 = many; } }
      assert.ok(n <= 1, "one a frame");
    }
    const [low, high] = [Math.min(...had.slice(1)), Math.max(...had.slice(1))];
    assert.ok(high - low <= 1, "each as often as the others");
    if (dt < 0.05) assert.ok(low >= (sides === 4 ? 270 : sides === 3 ? 360 : 270), `${sides}: ${low} turns a minute`);
  }
});

test("three and four sides: no second ore node to be had, credits idle: the factory is built all the same", () => {
  const p = R.StAp_PlanRefineries;
  assert.deepEqual([p(1, 0, 4000, 3), p(1, 0, 2499, 9), p(1, 0, 9000, 2), p(1, 1, 9000, 9), p(0, 0, 9000, 9), p(3, 0, 9000, 9)], [2, 1, 1, 1, 0, 3]);
  const have = { 1: 1, 2: 1, 3: 1, 5: 1 };
  assert.equal(next({ phase: O, have, nodes: 0, credits: 4000 }), "nothing", "with two sides it waits, as before");
  assert.equal(next({ phase: O, have: { ...have, 2: p(1, 0, 4000, 3) }, nodes: 0, credits: 4000 }), "factory");
});

test("packs: fives by the way they have to go, only who is ahead waits, and the attack keeps its men", () => {
  // a line of men two steps apart: walking (a step a second) and waiting by the rule, all are together and none stands for long
  const men = Array.from({ length: 20 }, (_, i) => ({ s: 30 + i * 2, waited: 0 }));
  const packs = [];
  for (const m of men) {
    const p = packs.at(-1);
    if (p && R.StAp_PackTakes(p.length, m.s - p[0].s)) p.push(m); else packs.push([m]);
  }
  assert.deepEqual(packs.map((p) => p.length), [5, 5, 5, 5]);
  for (let t = 0; t < 100; t++) {
    for (const p of packs) {
      const gaps = p.map((m) => Math.max(0, ...p.map((o) => o.s - m.s).filter((g) => g <= R.ST_PACK_REACH)));
      assert.ok(gaps.some((g) => g < 3), "somebody of every pack always walks");
      p.forEach((m, i) => { if (R.StAp_PackWaits(m.s, gaps[i], 0, m.waited)) m.waited++; else m.s = Math.max(0, m.s - 1); });
    }
  }
  for (const p of packs) {
    assert.ok(p.every((m) => m.s === 0), "all are there");
    assert.ok(p.every((m) => m.waited <= 12));
  }
  assert.equal(R.StAp_PackTakes(3, 9), false, "too far behind the first");
  assert.equal(R.StAp_PackWaits(20, 5, 1, 0), false, "not with an enemy near");
  assert.deepEqual([R.StAp_PackNeed(5, 25), R.StAp_PackNeed(5, 7), R.StAp_PackNeed(14, 25)], [8, 5, 14]);
  assert.deepEqual([R.StAp_PackSecond(8, 20, 5), R.StAp_PackSecond(8, 13, 5), R.StAp_PackSecond(8, 11, 5), R.StAp_PackSecond(9, 20, 14)], [8, 5, 0, 6]);
  // on a leg of his way only while he walks to a place near its end: not who stands in the yard beside it
  assert.deepEqual([R.StAp_LegGoes(true, 200), R.StAp_LegGoes(true, 600), R.StAp_LegGoes(false, 0)], [true, false, false]);
  assert.deepEqual([R.StAp_PackGoes(8, 8, 98, 98), R.StAp_PackGoes(7, 8, 150, 98), R.StAp_PackGoes(12, 8, 60, 98)], [true, false, false]);
  assert.deepEqual([R.StAp_PackBuilders(13, 39), R.StAp_PackBuilders(2, 39), R.StAp_PackBuilders(4, 6)], [7, 2, 2]);
  assert.deepEqual([R.StAp_PackBails(10, 1, false, 0), R.StAp_PackBails(10, 1, true, 3000), R.StAp_PackBails(10, 2, true, 9000), R.StAp_PackBails(10, 0, false, 0), R.StAp_PackBails(30, 3, false, 0)], [true, false, true, false, false]);
});
