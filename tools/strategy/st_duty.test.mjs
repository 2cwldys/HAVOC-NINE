// STRATEGY's bot duties without a game: include\st_duty.inc itself, turned into JavaScript, run against the cases below.
//
//   node --test tools/strategy/st_duty.test.mjs
//
// The include keeps to what this can turn (integers and bools, no Float, no strings, no natives). A stock it cannot turn fails the first
// test rather than passing a wrong rule.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (f) => fs.readFileSync([path.join(ROOT, "src", "include", f), path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", f)]
  .find((p) => fs.existsSync(p)), "latin1");

function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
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

const D = toJs(read("st_duty.inc"));
const order = (name) => Number(new RegExp(`#define ST_ORDER_${name}\\s+(\\d+)`).exec(read("st_units.inc"))[1]);

const free = { busy: false, person: false, seated: false, fights: false, order: 0, away: 0, mates: 1, left: 100 };
const take = (o = {}) => { const a = { ...free, ...o }; return D.St_DutyTake(a.busy, a.person, a.seated, a.fights, a.order, a.away, a.mates, a.left); };

test("a free bot is taken; each thing that holds it stops that", () => {
  assert.equal(take(), D.ST_DT_OK);
  assert.equal(take({ busy: true }), D.ST_DT_BUSY);
  assert.equal(take({ person: true }), D.ST_DT_PERSON);
  assert.equal(take({ seated: true }), D.ST_DT_VEHICLE);
  assert.equal(take({ fights: true }), D.ST_DT_FIGHTS);
  assert.equal(take({ left: D.ST_DUTY_SELF_BELOW - 1 }), D.ST_DT_HURT);
});

test("a player's order wins over a wound: whatever else is true", () => {
  for (const o of [{}, { seated: true }, { order: order("MOVE") }, { order: order("ATTACK"), away: 9000 }])
    assert.equal(take({ person: true, ...o }), D.ST_DT_PERSON);
});

test("orders by st_units' own numbers: a way to a vehicle, an attack's last way, a lone guard", () => {
  for (const k of ["BOARD", "UNLOAD", "DRIVE"]) assert.equal(take({ order: order(k), away: 9000 }), D.ST_DT_VEHICLE, k);
  for (const k of ["ATTACKMOVE", "ATTACK", "CAPTURE"]) {
    assert.equal(take({ order: order(k), away: D.ST_DUTY_LAST_WAY }), D.ST_DT_ATTACK, k);
    assert.equal(take({ order: order(k), away: D.ST_DUTY_LAST_WAY + 1 }), D.ST_DT_OK, k);
  }
  for (const k of ["DEFEND", "HOLD"]) {
    assert.equal(take({ order: order(k), mates: 0 }), D.ST_DT_GUARD, k);
    assert.equal(take({ order: order(k), mates: 1 }), D.ST_DT_OK, k);
  }
  assert.equal(take({ order: order("MOVE"), mates: 0 }), D.ST_DT_OK);
});

test("never more than a quarter of a side, whatever the cvar says", () => {
  assert.equal(D.St_DutyMost(40, 25), 10);
  assert.equal(D.St_DutyMost(40, 90), 10);
  assert.equal(D.St_DutyMost(40, 10), 4);
  assert.equal(D.St_DutyMost(3, 25), 0);
  assert.equal(D.St_DutyMost(40, -5), 0);
  for (let n = 0; n < 130; n++) assert.ok(D.St_DutyMost(n, 25) * 4 <= n);
});

test("the wounded: who is gone to, and who first", () => {
  assert.equal(D.St_DutyHeal(70, 100, 0, 0, false), -1, "not hurt enough");
  assert.equal(D.St_DutyHeal(0, 100, 0, 0, false), -1, "dead");
  assert.equal(D.St_DutyHeal(30, 1501, 0, 0, true), -1, "too far");
  assert.equal(D.St_DutyHeal(30, 100, -401, 0, true), -1, "a floor away");
  assert.equal(D.St_DutyHeal(30, 100, 0, 3, true), -1, "the enemy stands round him");
  const h = D.St_DutyHeal;
  assert.ok(h(20, 500, 0, 0, false) < h(60, 500, 0, 0, false), "the worse hurt first");
  assert.ok(h(40, 300, 0, 0, false) < h(40, 900, 0, 0, false), "the nearer first");
  assert.ok(h(40, 700, 0, 0, true) < h(40, 500, 0, 0, false), "a person before a bot a little nearer");
  assert.ok(h(40, 500, 0, 0, false) < h(40, 500, 0, 2, false), "the safer first");
});

test("what is damaged: a track off counts at any health, two Engineers at most, not with two enemies near", () => {
  const m = (...a) => D.St_DutyMend(...a, false), idle = (...a) => D.St_DutyMend(...a, true);
  assert.equal(m(75, 100, 0, 0, false, false, 0), -1);
  assert.ok(m(100, 100, 0, 0, true, true, 0) >= 0);
  assert.equal(m(40, 100, 0, D.ST_DUTY_MEND_FOES, false, true, 0), -1);
  assert.ok(m(40, 100, 0, 1, false, true, 0) > m(40, 100, 0, 0, false, true, 0), "one enemy: the safer thing first");
  assert.equal(m(40, 100, 0, 0, false, true, D.ST_DUTY_MEND_CREW), -1);
  assert.equal(m(40, 1201, 0, 0, false, true, 0), -1);
  assert.ok(m(40, 500, 0, 0, false, true, 0) < m(40, 500, 0, 0, false, false, 0), "one with a crew first");
  assert.ok(m(40, 500, 0, 0, false, true, 0) < m(40, 500, 0, 0, false, true, 1), "one nobody works on first");
  assert.ok(idle(94, 2500, 0, 0, false, false, 0) >= 0, "with nothing better to do he mends what is below 95 percent, farther off");
  assert.equal(idle(95, 100, 0, 0, false, false, 0), -1);
  assert.equal(idle(40, 2501, 0, 0, false, false, 0), -1);
  assert.equal(m(94, 100, 0, 0, false, false, 0), -1, "not off an attack that is on its way");
});

test("how a duty ends", () => {
  const e = (o) => { const a = { duty: D.ST_DUTY_HEAL, there: true, left: 50, track: false, charges: 2, working: false, foes: 0, secs: 5, ...o };
    return D.St_DutyEnd(a.duty, a.there, a.left, a.track, a.charges, a.working, a.foes, a.secs); };
  assert.equal(e({}), D.ST_DE_GOES_ON);
  assert.equal(e({ there: false }), D.ST_DE_GONE);
  assert.equal(e({ left: 90 }), D.ST_DE_DONE);
  assert.equal(e({ charges: 0 }), D.ST_DE_EMPTY);
  assert.equal(e({ foes: 3 }), D.ST_DE_DANGER);
  assert.equal(e({ foes: 3, working: true }), D.ST_DE_GOES_ON, "a heal begun is ended");
  assert.equal(e({ working: true, secs: 25 }), D.ST_DE_TIME, "25 seconds at most");
  assert.equal(e({ duty: D.ST_DUTY_MEND, secs: 25 }), D.ST_DE_TIME, "and for the way to what is damaged");
  assert.equal(e({ duty: D.ST_DUTY_MEND, working: true, secs: 25 }), D.ST_DE_GOES_ON, "there he works on");
  assert.equal(e({ duty: D.ST_DUTY_MEND, working: true, secs: D.ST_DUTY_MEND_SECS }), D.ST_DE_TIME);
  const truck = 8000, second = 25 * 2; // st_repair_rate_vehicle, st_build_eng_rate: from three quarters to whole within one duty
  assert.ok(D.ST_DUTY_SECS + truck * (D.ST_DUTY_MEND_TO - D.ST_DUTY_MEND_BELOW + 1) / 100 / second <= D.ST_DUTY_MEND_SECS);
  assert.equal(e({ duty: D.ST_DUTY_MEND, left: 100, track: true }), D.ST_DE_GOES_ON, "the track first");
  assert.equal(e({ duty: D.ST_DUTY_MEND, left: 98 }), D.ST_DE_DONE);
  assert.equal(e({ duty: D.ST_DUTY_MEND, foes: 1 }), D.ST_DE_GOES_ON);
  assert.equal(e({ duty: D.ST_DUTY_MEND, foes: 2, working: true }), D.ST_DE_DANGER);
  assert.equal(e({ duty: D.ST_DUTY_MEND, charges: 0 }), D.ST_DE_GOES_ON, "an Engineer has no charges");
});

test("the place is told again only when that helps (each telling starts the bot's way anew)", () => {
  const t = D.St_DutyTell;
  assert.equal(t(false, 900, 0, 0, false, false), true);
  assert.equal(t(true, 900, 150, 50, false, false), false);
  assert.equal(t(true, 900, 201, 50, false, false), true);
  assert.equal(t(true, 300, 61, 50, false, false), true);
  assert.equal(t(true, 100, 0, 50, true, false), true, "it stopped short");
  assert.equal(t(true, 0, 500, 50, true, true), false, "in reach");
  assert.equal(t(true, 300, 500, 9, false, false), false, "a second at least between two");
});

test("he waits only for a Medic who is near, and only when nothing else wants him", () => {
  assert.equal(D.St_DutyWaits(350, false, false, false), true);
  assert.equal(D.St_DutyWaits(351, false, false, false), false);
  assert.equal(D.St_DutyWaits(100, true, false, false), false);
  assert.equal(D.St_DutyWaits(100, false, true, false), false);
  assert.equal(D.St_DutyWaits(100, false, false, true), false);
});

const worth = (o = {}) => { const a = { age: 200, dist: 4000, foes: 0, towers: 0, theirs: false, sent: 0, ...o };
  return D.St_ScoutWorth(a.age, a.dist, a.foes, a.towers, a.theirs, a.sent); };

test("a scout goes where nobody has looked for long, and not where the side knows of danger or somebody goes already", () => {
  assert.equal(worth({ age: D.ST_SCOUT_OLD - 1 }), -1);
  assert.equal(worth({ dist: D.ST_SCOUT_NEAR - 1 }), -1);
  assert.equal(worth({ dist: D.ST_SCOUT_FAR + 1 }), -1);
  assert.equal(worth({ foes: 1 }), -1);
  assert.equal(worth({ towers: 1 }), -1);
  assert.equal(worth({ sent: 1 }), -1);
  assert.ok(worth() > 0);
  assert.ok(worth({ age: 400 }) > worth({ age: 200 }));
  assert.ok(worth({ dist: 2000 }) > worth({ dist: 6000 }));
  assert.ok(worth({ theirs: true }) > worth());
  assert.equal(worth({ age: 5000 }), worth({ age: D.ST_SCOUT_OLDEST }));
});

test("nobody is taken out of an attack to scout: only a Recon with no order, or one that defends or holds", () => {
  for (const name of ["DEFEND", "HOLD"]) assert.equal(D.St_ScoutFree(order(name)), true);
  assert.equal(D.St_ScoutFree(0), true);
  for (const name of ["MOVE", "ATTACKMOVE", "ATTACK", "CAPTURE", "FOLLOW", "BOARD", "UNLOAD", "DRIVE"]) assert.equal(D.St_ScoutFree(order(name)), false, name);
});

const step = (part, o = {}) => { const a = { dist: 5000, view: false, left: 100, hit: false, foes: 0, secs: 1, ...o };
  return D.St_ScoutStep(part, a.dist, a.view, a.left, a.hit, a.foes, a.secs); };

test("a trip: out, a look from where the place is in sight, back, home", () => {
  assert.equal(step(D.ST_SP_OUT), D.ST_SP_OUT);
  assert.equal(step(D.ST_SP_OUT, { dist: D.ST_SCOUT_VIEW, view: true }), D.ST_SP_LOOK);
  assert.equal(step(D.ST_SP_OUT, { dist: D.ST_SCOUT_VIEW + 1, view: true }), D.ST_SP_OUT);
  assert.equal(step(D.ST_SP_OUT, { dist: D.ST_SCOUT_AT }), D.ST_SP_LOOK);
  assert.equal(step(D.ST_SP_LOOK, { secs: D.ST_SCOUT_LOOK - 1 }), D.ST_SP_LOOK);
  assert.equal(step(D.ST_SP_LOOK, { secs: D.ST_SCOUT_LOOK }), D.ST_SP_BACK);
  assert.equal(step(D.ST_SP_BACK, { dist: D.ST_SCOUT_HOME + 1 }), D.ST_SP_BACK);
  assert.equal(step(D.ST_SP_BACK, { dist: D.ST_SCOUT_HOME }), D.ST_SP_DONE);
});

test("a scout who is hit, hurt or found turns back, one who cannot get there gives up, and nothing turns him round on the way home", () => {
  for (const part of [D.ST_SP_OUT, D.ST_SP_LOOK]) {
    assert.equal(step(part, { hit: true }), D.ST_SP_BACK);
    assert.equal(step(part, { left: D.ST_SCOUT_HURT - 1 }), D.ST_SP_BACK);
    assert.equal(step(part, { foes: D.ST_SCOUT_FOES }), D.ST_SP_BACK);
  }
  assert.equal(step(D.ST_SP_OUT, { secs: D.ST_SCOUT_OUT }), D.ST_SP_BACK);
  assert.equal(step(D.ST_SP_BACK, { hit: true, foes: 9, left: 5 }), D.ST_SP_BACK);
});

test("a mine goes where vehicles drove, once they are through, not into a base, not beside another, not too far from the side's own ground", () => {
  const w = (o = {}) => { const a = { age: 60, seen: 1, dist: 1000, ours: 1500, gap: 9999, base: false, foes: 0, ...o };
    return D.St_MineWorth(a.age, a.seen, a.dist, a.ours, a.gap, a.base, a.foes); };
  assert.ok(w() > 0);
  assert.equal(w({ age: D.ST_LAY_SETTLED - 1 }), -1);
  assert.equal(w({ age: D.ST_LAY_FRESH + 1 }), -1);
  assert.equal(w({ dist: D.ST_LAY_FAR + 1 }), -1);
  assert.equal(w({ ours: D.ST_LAY_OURS + 1 }), -1);
  assert.equal(w({ gap: D.ST_LAY_MINE_GAP - 1 }), -1);
  assert.equal(w({ base: true }), -1);
  assert.equal(w({ foes: 1 }), -1);
  assert.ok(w({ seen: 3, dist: 2400 }) > w({ seen: 1, dist: 100 }));
});

test("a mine with st_ai_mines: roads and bridges first, farther for one with no order, a quarter kept for people", () => {
  const w = (o = {}) => { const a = { age: 60, seen: 2, dist: 1000, ours: 1000, gap: 2000, base: false, foes: 0, idle: false, way: D.ST_LW_NONE, ...o };
    return D.St_MineWays(a.age, a.seen, a.dist, a.ours, a.gap, a.base, a.foes, a.idle, a.way); };
  assert.equal(w(), D.St_MineWorth(60, 2, 1000, 1000, 2000, false, 0), "open ground: as before");
  assert.ok(w({ way: D.ST_LW_BRIDGE }) > w({ way: D.ST_LW_ROAD }) && w({ way: D.ST_LW_ROAD }) > w());
  assert.deepEqual([w({ dist: 3000 }), w({ base: true, way: D.ST_LW_BRIDGE }), w({ foes: 1 }), w({ gap: 200 }), w({ ours: 5000 }), w({ age: 5 })], [-1, -1, -1, -1, -1, -1]);
  assert.ok(w({ dist: 3000, idle: true }) > 0 && w({ ours: 5000, way: D.ST_LW_BRIDGE }) > 0);
  assert.deepEqual([10, 4, 1, 0].map((n) => D.St_MinesOfBots(n)), [7, 3, 0, 0]);
});

test("an enemy mine is lifted near home, with nobody and no gun about, by one man", () => {
  const w = (o = {}) => { const a = { dist: 1000, ours: 1000, foes: 0, guns: 0, taken: false, ...o }; return D.St_LiftWorth(a.dist, a.ours, a.foes, a.guns, a.taken); };
  assert.ok(w() > 0 && w({ dist: 500 }) > w() && w({ ours: 200 }) > w());
  assert.ok(w({ dist: D.ST_LAY_FAR, ours: D.ST_LIFT_OURS }) >= 0);
  assert.deepEqual([w({ foes: 1 }), w({ guns: 1 }), w({ taken: true }), w({ dist: D.ST_LAY_FAR + 1 }), w({ ours: D.ST_LIFT_OURS + 1 })], [-1, -1, -1, -1, -1]);
  const sma = fs.readFileSync(path.join(ROOT, "src", "st_mines.sma"), "latin1");
  assert.ok(86 < Number(/#define MN_REACH\s+([\d.]+)/.exec(sma)[1]), "he stands within the command's reach");
});

test("a sentry goes to a place the enemy is often seen near and that has none", () => {
  const w = (o = {}) => { const a = { kind: D.ST_LK_BASE, seen: 9, dist: 500, guns: 0, foes: 0, idle: true, based: true, ...o };
    return D.St_SentryWorth(a.kind, a.seen, a.dist, a.guns, a.foes, a.idle, a.based); };
  assert.equal(w({ seen: D.ST_LAY_SEEN_LEAST - 1 }), -1);
  assert.equal(w({ guns: 1 }), -1);
  assert.equal(w({ foes: 1 }), -1);
  assert.equal(w({ dist: D.ST_LAY_FAR + 1 }), -1);
  assert.ok(w({ seen: 12 }) > w({ seen: 3 }));
  // before anybody has come: a held zone, then a bridge, then one for the base
  const zone = w({ kind: D.ST_LK_ZONE, seen: 0 }), bridge = w({ kind: D.ST_LK_BRIDGE, seen: 0 }), base = w({ seen: 0, based: false });
  assert.ok(zone > bridge && bridge > base && base > 0);
  // an Anti-Tank Gun of the side's cannot shoot at men: after a held zone, before a bridge
  const gun = w({ kind: D.ST_LK_GUN, seen: 0 });
  assert.ok(zone > gun && gun > bridge && w({ kind: D.ST_LK_GUN, seen: 0, dist: D.ST_LAY_FAR_ZONE }) > 0 && w({ kind: D.ST_LK_GUN, seen: 0, guns: 1 }) === -1);
  // the enemy seen anywhere beats all of those, however far
  assert.ok(w({ kind: D.ST_LK_BRIDGE, seen: 3, dist: D.ST_LAY_FAR_BRIDGE }) >= D.ST_PACK_BETTER && D.ST_PACK_BETTER > zone);
  // nothing in reach is worth less than nothing; with an order he goes no farther than for a building
  assert.ok(w({ kind: D.ST_LK_ZONE, seen: 0, dist: D.ST_LAY_FAR_ZONE }) > 0 && w({ kind: D.ST_LK_BRIDGE, seen: 0, dist: D.ST_LAY_FAR_BRIDGE }) > 0);
  assert.equal(w({ kind: D.ST_LK_ZONE, dist: D.ST_LAY_FAR + 1, idle: false }), -1);
  assert.equal(w({ kind: D.ST_LK_BRIDGE, dist: D.ST_LAY_FAR + 1, idle: false }), -1);
});

test("a sentry's way has time enough, and an end", () => {
  assert.equal(D.St_LaySecs(0), D.ST_LAY_SECS);
  assert.equal(D.St_LaySecs(99999), D.ST_LAY_SECS_MOST);
  assert.ok(D.St_LaySecs(D.ST_LAY_FAR_BRIDGE) * 100 > D.ST_LAY_FAR_BRIDGE);
});

test("a sentry is packed up when its zone is lost or the enemy comes elsewhere, never under fire or when it is too damaged", () => {
  const p = (o = {}) => { const a = { secs: 300, seen: 0, foes: 0, left: 100, lost: false, need: true, better: D.ST_PACK_BETTER, ...o };
    return D.St_SentryPacks(a.secs, a.seen, a.foes, a.left, a.lost, a.need, a.better); };
  assert.ok(p());
  assert.ok(p({ lost: true, need: false, better: -1, seen: 4 }));
  assert.ok(!p({ seen: 1 }));
  assert.ok(!p({ need: false }));
  assert.ok(!p({ better: 600 }));
  for (const lost of [false, true]) {
    assert.ok(!p({ lost, foes: 1 }));
    assert.ok(!p({ lost, left: D.ST_PACK_LEFT - 1 }));
    assert.ok(!p({ lost, secs: D.ST_PACK_AFTER - 1 }));
  }
});

test("a doorway is no place for a sentry, a corner or a wide passage is", () => {
  assert.ok(D.St_LayTight(48, 48) && D.St_LayTight(20, 120));
  assert.ok(!D.St_LayTight(20, 140) && !D.St_LayTight(110, 110) && !D.St_LayTight(140, 140));
});

test("the plugin reads the tracks' bits the game library publishes", () => {
  const veh = fs.readFileSync(path.join(ROOT, "reTS", "dlls", "h9_vehicle.cpp"), "latin1"), sma = fs.readFileSync(path.join(ROOT, "src", "st_duty.sma"), "latin1");
  assert.match(veh, /pev->vuser2\.y = .*\(m_iTracks & 3\) \* 64\)/);
  assert.match(sma, /#define DU_TRACKS\s+\(64 \| 128\)/);
  assert.match(sma, /track = \(floatround\(v\[1\]\) & DU_TRACKS\) != 0/);
});

const F = D.ST_RG_FULL, L = D.ST_RG_LOW, E = D.ST_RG_EMPTY;

test("rounds: one gun with enough is enough, all empty is empty, blades alone need none", () => {
  assert.equal(D.St_GunLow(0, 120), E);
  assert.equal(D.St_GunLow(24, 120), L);
  assert.equal(D.St_GunLow(25, 120), F);
  assert.equal(D.St_RoundsLeft(2, 0, 1, true), F, "the pistol is full");
  assert.equal(D.St_RoundsLeft(2, 1, 1, true), L);
  assert.equal(D.St_RoundsLeft(2, 2, 0, true), L);
  assert.equal(D.St_RoundsLeft(2, 0, 2, true), E);
  assert.equal(D.St_RoundsLeft(0, 0, 0, true), E, "he lost his guns");
  assert.equal(D.St_RoundsLeft(0, 0, 0, false), F, "he never had one");
});

test("not everybody at once: a sixth of the bots, at least one, at most six, never a whole side of two or more", () => {
  assert.deepEqual([1, 5, 6, 12, 20, 36, 64].map((n) => D.St_RearmMost(n)), [1, 1, 1, 2, 3, 6, 6]);
  for (let n = 2; n <= 128; n++) assert.ok(D.St_RearmMost(n) < n);
});

const arm = (rounds, o = {}) => { const a = { busy: false, person: false, seated: false, fights: false, foes: 0, order: 0, away: 0, mates: 1, ...o };
  return D.St_RearmTake(rounds, a.busy, a.person, a.seated, a.fights, a.foes, a.order, a.away, a.mates); };

test("who goes for rounds: a player's order, a vehicle and another duty always win", () => {
  assert.equal(arm(F), D.ST_DT_LOADED);
  for (const r of [L, E]) {
    assert.equal(arm(r), D.ST_DT_OK);
    assert.equal(arm(r, { person: true }), D.ST_DT_PERSON);
    assert.equal(arm(r, { busy: true }), D.ST_DT_BUSY);
    assert.equal(arm(r, { seated: true }), D.ST_DT_VEHICLE);
    assert.equal(arm(r, { order: order("BOARD") }), D.ST_DT_VEHICLE);
  }
});

test("nearly empty he stays in a fight, an attack and on a lonely guard; with nothing left he goes", () => {
  const cases = [{ fights: true }, { foes: 1 }, { order: order("ATTACK"), away: 500 }, { order: order("HOLD"), mates: 0 }];
  for (const c of cases) {
    assert.notEqual(arm(L, c), D.ST_DT_OK, JSON.stringify(c));
    assert.equal(arm(E, c), D.ST_DT_OK, JSON.stringify(c));
  }
});

test("the nearest Armory within reach, none the enemy stands round", () => {
  assert.equal(D.St_RearmWorth(D.ST_REARM_FAR + 1, 0), -1);
  assert.equal(D.St_RearmWorth(100, D.ST_REARM_FOES), -1);
  assert.ok(D.St_RearmWorth(100, 0) < D.St_RearmWorth(900, 0));
});

test("the way for rounds ends: he has them, the Armory is gone, the enemy is there, his time is over", () => {
  const e = (o = {}) => { const a = { there: true, full: false, foes: 0, at: false, secs: 1, ...o }; return D.St_RearmEnd(a.there, a.full, a.foes, a.at, a.secs); };
  assert.equal(e(), D.ST_DE_GOES_ON);
  assert.equal(e({ full: true, there: false }), D.ST_DE_DONE);
  assert.equal(e({ there: false }), D.ST_DE_GONE);
  assert.equal(e({ foes: D.ST_REARM_FOES }), D.ST_DE_DANGER);
  assert.equal(e({ secs: D.ST_REARM_SECS }), D.ST_DE_TIME);
  assert.equal(e({ at: true, secs: D.ST_REARM_WAIT }), D.ST_DE_TIME);
  assert.equal(e({ at: true, secs: D.ST_REARM_WAIT - 1 }), D.ST_DE_GOES_ON);
});

const satWorth = (o = {}) => { const a = { dist: 500, dz: 0, foes: 0, towers: 0, sent: 0, vehicle: true, crewed: true, frame: false, idle: true, ...o };
  return D.St_SatchelWorth(a.dist, a.dz, a.foes, a.towers, a.sent, a.vehicle, a.crewed, a.frame, a.idle); };

test("what a satchel is carried to: near, not guarded, not under a tower, nobody else on his way", () => {
  assert.ok(satWorth() >= 0);
  for (const o of [{ foes: D.ST_SAT_FOES }, { towers: 1 }, { sent: 1 }, { dz: D.ST_DUTY_HIGH + 1 }, { dz: -D.ST_DUTY_HIGH - 1 }, { dist: D.ST_SAT_FAR_IDLE + 1 }])
    assert.equal(satWorth(o), -1, JSON.stringify(o));
  assert.equal(satWorth({ dist: D.ST_SAT_FAR + 1, idle: false }), -1, "an order keeps him nearer");
  assert.ok(satWorth({ dist: D.ST_SAT_FAR + 1 }) >= 0);
  assert.ok(satWorth() < satWorth({ crewed: false }), "a crewed vehicle before an empty one");
  assert.ok(satWorth({ crewed: false }) < satWorth({ vehicle: false, crewed: false }), "a vehicle before a building");
  assert.ok(satWorth({ vehicle: false }) < satWorth({ vehicle: false, frame: true }), "a building before a frame");
  assert.ok(satWorth() < satWorth({ foes: 1 }));
});

test("the way with a satchel ends: it is gone, he has none, danger, his time is over", () => {
  const e = (o = {}) => { const a = { there: true, carried: 1, left: 100, foes: 0, at: false, secs: 1, ...o }; return D.St_SatchelOut(a.there, a.carried, a.left, a.foes, a.at, a.secs); };
  assert.equal(e(), D.ST_DE_GOES_ON);
  assert.equal(e({ there: false }), D.ST_DE_GONE);
  assert.equal(e({ carried: 0 }), D.ST_DE_EMPTY);
  assert.equal(e({ left: D.ST_SAT_HURT - 1 }), D.ST_DE_DANGER);
  assert.equal(e({ foes: D.ST_SAT_FOES }), D.ST_DE_DANGER);
  assert.equal(e({ secs: D.ST_SAT_SECS }), D.ST_DE_TIME);
  assert.equal(e({ at: true, secs: D.ST_SAT_WAIT }), D.ST_DE_TIME, "his own people do not leave: he gives it up");
});

test("he sets it off from a safe distance with nobody of his side near it, else the fuse does; he keeps away until it is gone", () => {
  assert.ok(D.St_SatchelFires(D.ST_SAT_SAFE, 0, 2));
  assert.ok(!D.St_SatchelFires(D.ST_SAT_SAFE - 1, 0, 9));
  assert.ok(!D.St_SatchelFires(D.ST_SAT_SAFE, 1, 9));
  assert.ok(!D.St_SatchelFires(D.ST_SAT_SAFE, 0, 1));
  assert.equal(D.St_SatchelBack(true, 0), D.ST_DE_DONE);
  assert.equal(D.St_SatchelBack(false, D.ST_SAT_RUN - 1), D.ST_DE_GOES_ON);
  assert.equal(D.St_SatchelBack(false, D.ST_SAT_RUN), D.ST_DE_TIME);
});

test("the numbers fit st_antiveh's own: the blast, the fuse, the reach", () => {
  const sma = fs.readFileSync(path.join(ROOT, "src", "st_antiveh.sma"), "latin1");
  assert.ok(D.ST_SAT_SAFE >= 2 * Number(/#define AV_BLAST\s+([\d.]+)/.exec(sma)[1]));
  assert.ok(D.ST_SAT_RUN > Number(/"st_satchel_fuse",\s*"(\d+)"/.exec(sma)[1]));
  assert.match(sma, /register_native\("st_av_satchels"/);
  assert.match(sma, /CreateMultiForward\("st_satchel_placed", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL\)/);
});

test("he waits at the Armory longer than it takes to serve him again", () => {
  const sma = fs.readFileSync(path.join(ROOT, "src", "st_loadout.sma"), "latin1");
  assert.ok(D.ST_REARM_WAIT > Number(/"st_loadout_resupply",\s+"(\d+)"/.exec(sma)[1]));
  assert.match(sma, /CreateMultiForward\("st_rearmed"/);
});
