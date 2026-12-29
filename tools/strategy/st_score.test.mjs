// STRATEGY won by tickets (docs\STRATEGY.txt 13.0, st_win_mode 1) without a game: the rules of include\st_rules.inc (the bleeding, the base, who is
// out, the time limit's order, when a side is told) and what the AI commander makes of them (include\st_aiplan.inc).
//
//   node --test tools/strategy/st_score.test.mjs
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { toJs as rulesJs } from "./st_rules.test.mjs";
import { toJs as planJs } from "./st_units.test.mjs";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (f) => fs.readFileSync(path.join(ROOT, "src", f), "latin1");
const R = rulesJs(read("include/st_rules.inc"));
const A = planJs(read("include/st_aiplan.inc"));

test("the reasons are bits of their own", () => {
  const bits = [R.ST_WIN_ALLBITS, R.ST_WIN_TIME, R.ST_WIN_SCORE, R.ST_WIN_BASE];
  for (let i = 0; i < bits.length; i++) for (let j = 0; j < i; j++) assert.equal(bits[i] & bits[j], 0);
});

test("the tickets both begin with", () => {
  assert.equal(R.St_ScoreStart(150, 5, 32), 310);
  assert.equal(R.St_ScoreStart(150, 5, 0), 150);
  assert.equal(R.St_ScoreStart(0, 0, 10), 1, "a match cannot be over as it begins");
});

test("the side with fewer zones bleeds, by how many it is behind, and nobody in the first minutes", () => {
  assert.equal(R.St_BleedRate(300, 180, 2, 5, 2), 6);
  assert.equal(R.St_BleedRate(300, 180, 5, 5, 2), 0, "level: nobody");
  assert.equal(R.St_BleedRate(300, 180, 6, 6, 2), 0, "the side with most never");
  assert.equal(R.St_BleedRate(179, 180, 0, 9, 2), 0);
  assert.equal(R.St_BleedRate(180, 180, 0, 9, 2), 18);
  assert.equal(R.St_BleedRate(300, 180, 0, 9, 0), 0, "switched off");
});

test("a rate a minute comes to exactly that many tickets in 60 seconds, whatever it is", () => {
  for (const rate of [1, 2, 7, 18, 90, 150]) {
    let debt = 0, lost = 0;
    for (let s = 0; s < 60; s++) { debt += rate; const n = R.St_BleedDue(debt); debt -= n * 60; lost += n; }
    assert.equal(lost, rate);
    assert.equal(debt, 0);
  }
});

test("the base is destroyed when the truck and every finished barracks are gone, not by one of them", () => {
  assert.equal(R.St_BaseLost(true, false, 0), true);
  assert.equal(R.St_BaseLost(true, false, 1), false, "a barracks brings them back");
  assert.equal(R.St_BaseLost(true, true, 0), false, "the truck can build a new one");
  assert.equal(R.St_BaseLost(false, false, 0), false, "no truck was ever placed: before the base stands");
  assert.deepEqual([[true, true, 1, true], [true, false, 2, true], [true, false, 1, true], [true, true, 0, true], [true, true, 0, false], [false, false, 0, false]].map((a) => R.St_BaseEdge(...a)), [0, 1, 1, 2, 0, 0]);
});

test("the last side in wins; out together, or at the time limit: tickets, zones, value, else a draw", () => {
  assert.equal(R.St_LastIn([0, false, false], 2), 0);
  assert.equal(R.St_LastIn([0, true, false], 2), 2);
  assert.equal(R.St_LastIn([0, false, true], 2), 1);
  assert.equal(R.St_LastIn([0, true, true], 2), -1);
  assert.equal(R.St_LastIn([0, false, true, false], 3), 0, "two of three fight on");
  assert.equal(R.St_LastIn([0, true, true, false, true], 4), 3);
  assert.equal(R.St_ScoreBetter(10, 9, 0, 9, 0, 99), 1, "tickets before zones");
  assert.equal(R.St_ScoreBetter(10, 10, 3, 4, 99, 0), 2);
  assert.equal(R.St_ScoreBetter(10, 10, 4, 4, 5, 3), 1);
  assert.equal(R.St_ScoreBetter(10, 10, 4, 4, 5, 5), 0);
});

test("what is said, once each", () => {
  const marks = [];
  for (let t = 310; t > 0; t--) { const m = R.St_LowMark(t, t - 1, 310); if (m) marks.push(m); }
  assert.deepEqual(marks, [100, 50, 20]);
  assert.equal(R.St_LowMark(120, 15, 310), 20, "several at once: the lowest");
  assert.equal(R.St_LowMark(101, 100, 120), 0, "a match of 120 is not low at 100");
  assert.equal(R.St_LowMark(50, 50, 310), 0);
  const at = [];
  for (let s = 1800; s > 0; s--) { const m = R.St_TimeMark(s, s - 1, 1800); if (m) at.push([m, s - 1]); }
  assert.deepEqual(at, [[10, 600], [5, 300], [1, 60]]);
  assert.equal(R.St_TimeMark(601, 600, 600), 0, "a match of ten minutes does not begin with it");
  assert.equal(R.St_TimeMark(-1, -1, 0), 0, "no limit");
  let lead = 0, turns = 0;
  for (const [a, b] of [[300, 298], [290, 295], [280, 296], [285, 284], [284, 276], [260, 240]]) { const n = R.St_ScoreLeader(lead, a, b, 15); if (n !== lead) turns++; lead = n; }
  assert.deepEqual([lead, turns], [1, 2], "a lead of a few tickets changes nothing");
});

test("the AI: zones while it is behind or level, not when it is ahead", () => {
  const z = A.StAp_ScoreZone;
  assert.equal(z(5, 3, true), 0);
  assert.ok(z(3, 3, false) > 0 && z(2, 5, false) > z(3, 3, false) && z(2, 5, true) > z(2, 5, false));
  assert.equal(z(0, 30, false), z(0, 4, false), "it does not grow for ever");
  const { ST_AIS_BUILD: B, ST_AIS_ATTACK: K, ST_AIS_EXPAND: E, ST_AIS_DEFEND: D, ST_AIS_RECOVER: C } = A;
  assert.deepEqual([B, K, E, D, C].map((s) => A.StAp_ScoreStance(s, 3, 5, false)), [E, E, E, D, C]);
  assert.deepEqual([B, K, E, D, C].map((s) => A.StAp_ScoreStance(s, 5, 3, false)), [B, K, E, D, C]);
  assert.deepEqual([B, K, E, D, C].map((s) => A.StAp_ScoreStance(s, 3, 5, true)), [K, K, K, D, C], "one more blow wins");
});

test("the AI: what of his base is worth it", () => {
  const b = A.StAp_ScoreBase;
  assert.ok(b(false, false, true, 2) < 0, "a lab wins nothing");
  assert.equal(b(true, false, true, 0), b(false, true, false, 1), "the last thing standing, whichever");
  assert.ok(b(false, true, false, 1) > b(false, true, false, 3) && b(false, true, false, 3) > b(true, false, true, 2) && b(true, false, true, 2) > b(false, true, true, 2));
  assert.equal(A.StAp_ScoreGuard(0, true), 0, "nobody there: no threat");
  assert.ok(A.StAp_ScoreGuard(2, true) > 0);
  assert.equal(A.StAp_ScoreGuard(2, false), 0);
});

test("the AI: when everybody goes", () => {
  const P = (o) => { const s = { min: 15, bar: 1, danger: 0, own: 20, foes: 20, near: false, mine: 200, his: 200, start: 300, left: 900, ...o };
    return A.StAp_ScorePushes(s.min, s.bar, s.danger, s.own, s.foes, s.near, s.mine, s.his, s.start, s.left); };
  assert.equal(P({}), false);
  assert.equal(P({ min: 6, near: true }), true, "his truck is gone: at any time");
  assert.equal(P({ near: true, own: 10, foes: 20 }), false, "not into twice as many");
  assert.equal(P({ mine: 90, his: 200 }), true, "far behind: the base is the way left");
  assert.equal(P({ mine: 90, his: 120 }), false, "a little behind: zones");
  assert.equal(P({ mine: 200, his: 90 }), false, "ahead: no");
  assert.equal(P({ mine: 100, his: 140, left: 300 }), true, "behind and the time runs out");
  assert.equal(P({ mine: 100, his: 140, left: -1 }), false, "no limit");
  assert.equal(P({ mine: 90, his: 200, bar: 0 }), false);
  assert.equal(P({ mine: 90, his: 200, danger: 80 }), false);
});

test("the key zone breaks a stalemate: as many zones each, and the side without it bleeds", () => {
  assert.equal(R.St_ZoneWeight(4, true, 2), 5);
  assert.equal(R.St_ZoneWeight(4, false, 2), 4);
  assert.equal(R.St_ZoneWeight(4, true, 1), 4, "a weight of one is no key zone");
  assert.equal(R.St_BleedRate(300, 180, R.St_ZoneWeight(4, false, 2), R.St_ZoneWeight(4, true, 2), 2), 2);
  assert.equal(R.St_BleedRate(300, 180, R.St_ZoneWeight(5, false, 2), R.St_ZoneWeight(4, true, 2), 2), 0, "one zone more makes up for it");
});

test("level with the key zone counted: its holder is still ahead by one", () => {
  assert.equal(R.St_KeyTips(4, 4, 2), 5, "4 to 3 and the key one");
  assert.equal(R.St_KeyTips(5, 5, 1), 5, "he leads anyway");
  assert.equal(R.St_KeyTips(5, 4, 1), 5, "the other leads: he bleeds as before");
  assert.equal(R.St_KeyTips(4, -1, 2), 4, "nobody holds it");
});

test("the summary's order: a zone is worth two kills", () => {
  assert.equal(R.St_SummaryPoints(3, 2), 7);
  assert.ok(R.St_SummaryPoints(0, 2) > R.St_SummaryPoints(3, 0));
});

test("the AI: when it goes for his base", () => {
  const go = (o) => { const s = { army: true, since: -1, bar: 1, danger: 0, own: 30, foes: 10, ours: 5, theirs: 4, mine: 90, his: 90, start: 130, left: 900, ...o };
    return A.StAp_Assaults(s.army, s.since, s.bar, s.danger, s.own, s.foes, s.ours, s.theirs, s.mine, s.his, s.start, s.left); };
  assert.equal(go({}), true, "more zones");
  assert.equal(go({ army: false }), false);
  assert.equal(go({ ours: 4, mine: 80 }), false, "level on zones and behind");
  assert.equal(go({ ours: 4 }), true, "level on both");
  assert.equal(go({ ours: 2, theirs: 6, his: 40 }), true, "he is nearly out of tickets");
  assert.equal(go({ ours: 3 }), false, "behind on zones: those first");
  assert.equal(go({ since: 100 }), false, "the last one is hardly over");
  assert.equal(go({ left: 200 }), false, "no time to get there");
  assert.equal(go({ own: 9, foes: 5 }), false);
  assert.equal(go({ own: 20, foes: 30 }), false);
  assert.equal(go({ danger: 60 }), false, "its own base first");
  assert.equal(A.StAp_AssaultWalks(0, 20, 20, 300), true, "still on their way after five minutes");
  assert.equal(A.StAp_AssaultWalks(5, 20, 20, 300), false, "they were there: the usual rules");
  assert.equal(A.StAp_AssaultWalks(0, 6, 20, 300), false, "two of three are gone");
  assert.equal(A.StAp_AssaultWalks(0, 20, 20, 430), false, "they do not get there");
  const w = A.StAp_AssaultWorth;
  assert.ok(w(true, false, 500) > w(false, true, 500) && w(false, true, 500) > w(false, true, 15000));
  assert.ok(w(false, false, 0) < -600, "a refinery wins nothing");
  assert.ok(A.StAp_KeyZone(true) > A.StAp_KeyZone(false));
});
