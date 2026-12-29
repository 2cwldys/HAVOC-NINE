// STRATEGY's plain rules without a game: include\st_rules.inc itself, turned into JavaScript, run against the cases below.
//
//   node --test tools/strategy/st_rules.test.mjs
//
// The include is read from src\include (the repository) or, failing that, from the game's scripting\include, so the test runs on the
// file ts_strategy.amxx is compiled from. st_rules.inc says what it may hold for this to work (integers and bools, no division, no
// strings): a stock it cannot turn fails the first test rather than passing a wrong rule.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const INC = [
  path.join(ROOT, "src", "include", "st_rules.inc"),
  path.join(ROOT, "H9XASH", "ts", "addons", "amxmodx", "scripting", "include", "st_rules.inc"),
].find((p) => fs.existsSync(p));

/** Pawn (the subset st_rules.inc keeps to) into JavaScript: the defines become constants, the stocks functions. */
export function toJs(src) {
  let t = src.replace(/\r\n/g, "\n").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");
  t = t.replace(/^#if defined .*$|^\s*#endinput.*$|^#endif.*$/gm, "");
  t = t.replace(/^#define _\w+_included\s*$/gm, "");
  t = t.replace(/^#define (\w+)\s+(-?\d+)(.*)$/gm, "const $1 = $2;$3");
  t = t.replace(/^stock (?:bool:)?(\w+)\(([^)]*)\)/gm, (m, name, args) =>
    "function " + name + "(" + args.split(",").map((a) => a.trim().replace(/^const\s+/, "").replace(/^bool:/, "").replace(/\[\]$/, "")).filter(Boolean).join(", ") + ")");
  t = t.replace(/\bnew bool:/g, "let ").replace(/\bnew /g, "let ");
  if (/\bstock\b|\b(bool|Float):|#\s*\w/.test(t)) throw new Error("st_rules.inc holds something this test cannot turn into JavaScript");
  const names = [...t.matchAll(/^(?:function|const) (\w+)/gm)].map((m) => m[1]);
  // eslint-disable-next-line no-new-func
  return new Function(t + "\nreturn {" + names.join(", ") + "};")();
}

const R = toJs(fs.readFileSync(INC, "latin1"));

test("the include turns into JavaScript, every rule there", () => {
  for (const f of ["St_Majority", "St_Before", "St_VotePick", "St_MutinyMayStart", "St_MutinyResult", "St_WinMask", "St_HoldStep",
    "St_Wins", "St_WinDecide", "St_TimeWinner", "St_RefineryPays", "St_PoolAfter", "St_CanSpend", "St_TicketsStart",
    "St_CanRespawn", "St_SpawnUsable", "St_RespawnOpen", "St_RespawnPrice", "St_GoalsMet", "St_GoalsCount", "St_ZoneBit", "St_CanTake", "St_ZoneTakeable", "St_NodeState", "St_MarkSlot", "St_LobbySideOk", "St_LobbyWait", "St_LobbyLeft", "St_EndHold"]) {
    assert.equal(typeof R[f], "function", f);
  }
  assert.equal(R.ST_WIN_ALLBITS, R.ST_WIN_NODES | R.ST_WIN_TRUCK | R.ST_WIN_ZONES | R.ST_WIN_BUILDINGS | R.ST_WIN_WIPE);
  assert.equal(R.ST_WIN_GOALS, R.ST_WIN_NODES | R.ST_WIN_TRUCK | R.ST_WIN_ZONES | R.ST_WIN_BUILDINGS);
  assert.equal(R.ST_WIN_TIME & R.ST_WIN_ALLBITS, 0, "the time limit is a reason, not a condition");
});

test("a majority is more than the share, never of nobody", () => {
  assert.equal(R.St_Majority(2, 4, 50), false, "half is not more than half");
  assert.equal(R.St_Majority(3, 4, 50), true);
  assert.equal(R.St_Majority(1, 1, 50), true);
  assert.equal(R.St_Majority(0, 0, 50), false);
  assert.equal(R.St_Majority(4, 4, 0), false, "a share of 0 never ends a vote early");
});

test("the commander vote (STRATEGY.txt 2.2)", () => {
  // three volunteers, in the order 2, 3, 1; six humans
  const vol = [2, 3, 1], line = [1, 2, 3];
  assert.equal(R.St_VotePick([4, 1, 1], vol, line, 3, 6, 50, false), 0, "4 of 6 is a majority before the time is up");
  assert.equal(R.St_VotePick([3, 2, 1], vol, line, 3, 6, 50, false), -1, "3 of 6 is not: still open");
  assert.equal(R.St_VotePick([3, 2, 1], vol, line, 3, 6, 50, true), 0, "time up: the most votes");
  assert.equal(R.St_VotePick([2, 2, 2], vol, line, 3, 6, 50, true), 2, "a tie goes to the one who volunteered first");
  assert.equal(R.St_VotePick([0, 0, 0], vol, line, 3, 6, 50, true), 2, "volunteers but no votes: the earliest volunteer");
  // the draft: every human, nobody volunteered
  assert.equal(R.St_VotePick([0, 0, 0], [0, 0, 0], [5, 3, 9], 3, 3, 50, true), -1, "a draft with no votes: the chair stays empty");
  assert.equal(R.St_VotePick([1, 1, 0], [0, 0, 0], [5, 3, 9], 3, 3, 50, true), 1, "a tie in the draft: the earlier in line");
  assert.equal(R.St_VotePick([], [], [], 0, 4, 50, true), -1, "no candidate at all");
});

test("when a mutiny may start (3.6)", () => {
  // on, term, grace, side_left, player_left, humans, min_humans
  assert.equal(R.St_MutinyMayStart(true, 200, 120, 0, 0, 4, 2), R.ST_MUTINY_OK);
  assert.equal(R.St_MutinyMayStart(false, 200, 120, 0, 0, 4, 2), R.ST_MUTINY_OFF);
  assert.equal(R.St_MutinyMayStart(true, 60, 120, 0, 0, 4, 2), R.ST_MUTINY_GRACE);
  assert.equal(R.St_MutinyMayStart(true, 200, 120, 30, 0, 4, 2), R.ST_MUTINY_SIDE);
  assert.equal(R.St_MutinyMayStart(true, 200, 120, 0, 5, 4, 2), R.ST_MUTINY_PLAYER);
  assert.equal(R.St_MutinyMayStart(true, 200, 120, 0, 0, 1, 2), R.ST_MUTINY_FEW, "the commander alone");
});

test("the mutiny vote: more than the share of the humans without the commander", () => {
  assert.equal(R.St_MutinyResult(4, 0, 6, 50, false), 1, "the sheet's example: 4 of 6 passes");
  assert.equal(R.St_MutinyResult(3, 0, 6, 50, false), 0, "3 of 6: still open");
  assert.equal(R.St_MutinyResult(3, 0, 6, 50, true), -1, "3 of 6 at the time: fails, the silent count against it");
  assert.equal(R.St_MutinyResult(1, 0, 1, 50, false), 1, "the sheet's example: 1 human besides the commander, his Yes passes");
  assert.equal(R.St_MutinyResult(2, 3, 6, 50, false), -1, "3 No of 6: it can no longer pass");
  assert.equal(R.St_MutinyResult(0, 0, 0, 50, false), -1, "nobody to vote");
});

test("the goals and the wipe a side meets (13.1)", () => {
  const ALL = R.ST_WIN_ALLBITS;
  // flags, nodes_held, nodes_total, truck_placed, truck_alive, zones_held, zones_total, bld_placed, bld_alive, foe_tickets, foe_alive
  const base = [ALL, 0, 10, true, true, 0, 9, 4, 3, 50, 5];
  const at = (patch) => { const a = base.slice(); for (const [i, v] of Object.entries(patch)) a[i] = v; return R.St_WinMask(...a); };
  assert.equal(at({}), 0, "nothing met");
  assert.equal(at({ 1: 10 }), R.ST_WIN_NODES);
  assert.equal(at({ 4: false }), R.ST_WIN_TRUCK);
  assert.equal(at({ 3: false, 4: false }), 0, "a truck never placed is not destroyed");
  assert.equal(at({ 5: 9 }), R.ST_WIN_ZONES);
  assert.equal(at({ 8: 0 }), R.ST_WIN_BUILDINGS);
  assert.equal(at({ 7: 0, 8: 0 }), 0, "nothing ever built is not destroyed");
  assert.equal(at({ 9: 0, 10: 0 }), R.ST_WIN_WIPE, "no tickets, nobody alive");
  assert.equal(at({ 9: 0 }), 0, "no tickets but someone alive");
  assert.equal(at({ 2: 0, 1: 0, 6: 0 }), 0, "a map without nodes or zones meets neither");
  assert.equal(at({ 0: R.ST_WIN_TRUCK, 1: 10, 4: false }), R.ST_WIN_TRUCK, "only the switched-on ones count");
});

test("a side wins only with EVERY goal switched on, all held together st_win_hold seconds", () => {
  const G = R.ST_WIN_GOALS, ALL = R.ST_WIN_ALLBITS;
  assert.equal(R.St_GoalsMet(R.ST_WIN_TRUCK, ALL), false, "the truck alone is not enough");
  assert.equal(R.St_GoalsMet(G, ALL), true);
  assert.equal(R.St_GoalsMet(G & ~R.ST_WIN_BUILDINGS, ALL), false, "a building still stands");
  assert.equal(R.St_GoalsMet(G & ~R.ST_WIN_ZONES, ALL & ~R.ST_WIN_ZONES), true, "st_win_zones 0: the zones are skipped");
  assert.equal(R.St_GoalsMet(0, R.ST_WIN_WIPE), false, "no goal switched on: never");
  let h = 0;
  for (let s = 0; s < 59; s++) h = R.St_HoldStep(h, R.St_GoalsMet(G, ALL));
  assert.equal(R.St_Wins(G, ALL, h, 60), 0, "59 of 60 seconds");
  h = R.St_HoldStep(h, true);
  assert.equal(R.St_Wins(G, ALL, h, 60), G, "60 seconds: total victory");
  assert.equal(R.St_HoldStep(42, R.St_GoalsMet(G & ~R.ST_WIN_ZONES, ALL)), 0, "a goal slips: the hold starts again");
  assert.equal(R.St_Wins(R.ST_WIN_TRUCK, R.ST_WIN_TRUCK, 1, 0), R.ST_WIN_TRUCK, "only the truck on, hold 0: at once");
  assert.equal(R.St_Wins(R.ST_WIN_WIPE, ALL, 0, 60), R.ST_WIN_WIPE, "the wipe wins on its own");
  assert.equal(R.St_Wins(R.ST_WIN_WIPE, G, 0, 60), 0, "st_win_wipe 0 (or not the tickets mode)");
  assert.equal(R.St_GoalsCount(R.ST_WIN_TRUCK | R.ST_WIN_ZONES | R.ST_WIN_WIPE, ALL), 2, "the wipe is no goal");
  assert.equal(R.St_GoalsCount(G, R.ST_WIN_TRUCK), 1, "only the goals switched on count");
  assert.equal(R.St_WinDecide(G, 0), 1);
  assert.equal(R.St_WinDecide(0, R.ST_WIN_WIPE), 2);
  assert.equal(R.St_WinDecide(0, 0), 0);
  assert.equal(R.St_WinDecide(G, G), -1, "both in the same second: a draw");
});

test("the time limit's winner: goals met, zones, paying refineries, value standing (13.2)", () => {
  assert.equal(R.St_TimeWinner(2, 1, 0, 9, 0, 9, 0, 9), 1);
  assert.equal(R.St_TimeWinner(1, 1, 3, 4, 9, 0, 9, 0), 2);
  assert.equal(R.St_TimeWinner(1, 1, 4, 4, 5, 3, 0, 9), 1);
  assert.equal(R.St_TimeWinner(1, 1, 4, 4, 5, 5, 1200, 3400), 2);
  assert.equal(R.St_TimeWinner(1, 1, 4, 4, 5, 5, 3400, 3400), 0, "all equal: a draw");
});

test("zones are taken only along their links (12.2)", () => {
  assert.equal(R.St_ZoneBit(1), 1);
  assert.equal(R.St_ZoneBit(4), 8);
  const linksOfE = R.St_ZoneBit(2) | R.St_ZoneBit(4) | R.St_ZoneBit(6) | R.St_ZoneBit(8);
  assert.equal(R.St_CanTake(linksOfE, R.St_ZoneBit(1)), false, "holding only the base, not linked to E");
  assert.equal(R.St_CanTake(linksOfE, R.St_ZoneBit(1) | R.St_ZoneBit(4)), true, "holding D, linked to E");
  assert.equal(R.St_CanTake(linksOfE, 0), false, "holding nothing");
  assert.equal(R.St_CanTake(R.St_ZoneBit(32), R.St_ZoneBit(32)), true, "the 32nd zone's bit works too");
});

test("a refinery pays only while its zone is its side's or neutral and nobody else is taking it (4.2)", () => {
  assert.equal(R.St_RefineryPays(1, 1, 0), true);
  assert.equal(R.St_RefineryPays(1, 0, 0), true, "neutral");
  assert.equal(R.St_RefineryPays(1, 2, 0), false, "the enemy holds it");
  assert.equal(R.St_RefineryPays(1, 1, 2), false, "the enemy is taking it");
  assert.equal(R.St_RefineryPays(1, 0, 1), true, "its own side is taking it");
});

test("the pools: bounds, tickets at the countdown, only the commander spends, above the reserve", () => {
  assert.equal(R.St_PoolAfter(100, -250, 0), 0, "never below 0");
  assert.equal(R.St_PoolAfter(19900, 300, 20000), 20000, "st_credit_cap");
  assert.equal(R.St_PoolAfter(900, 300, 0), 1200, "0 is no ceiling");
  assert.equal(R.St_TicketsStart(300, 5, 32, 2000), 460, "the sheet's example: 32 a side gives 460");
  assert.equal(R.St_TicketsStart(300, 5, 400, 2000), 2000, "st_tickets_cap");
  assert.equal(R.St_CanSpend(1500, 200, true, 150), true);
  assert.equal(R.St_CanSpend(1500, 200, false, 150), false, "not the commander, or an empty chair");
  assert.equal(R.St_CanSpend(300, 200, true, 150), false, "it would leave less than st_respawn_reserve");
  assert.equal(R.St_CanSpend(350, 200, true, 150), true, "exactly the reserve left");
  assert.equal(R.St_CanSpend(100, 200, true, -5), false, "not enough, a negative reserve read as 0");
  assert.equal(R.St_CanSpend(100, 0, true, 0), false, "nothing to spend");
  assert.equal(R.St_CanSpend(100, -50, true, 0), false, "a negative spend is no refund");
});

test("respawning: only with a barracks; radios and APCs only while one stands (11.0)", () => {
  assert.equal(R.St_CanRespawn(0, false), false);
  assert.equal(R.St_CanRespawn(1, false), true);
  assert.equal(R.St_CanRespawn(0, true), true, "st_base_respawn before play");
  assert.equal(R.St_SpawnUsable(R.ST_SPAWN_BARRACKS, true, 1), true);
  assert.equal(R.St_SpawnUsable(R.ST_SPAWN_BARRACKS, false, 0), false, "an unfinished barracks");
  assert.equal(R.St_SpawnUsable(R.ST_SPAWN_RADIO, true, 0), false, "a radio with no barracks");
  assert.equal(R.St_SpawnUsable(R.ST_SPAWN_RADIO, true, 2), true);
  assert.equal(R.St_SpawnUsable(R.ST_SPAWN_APC, false, 2), false, "an APC not deployed");
});

test("men come back at a zone of their own that is quiet: held a while, nobody taking it, no enemy near, no base (st_zone_spawns)", () => {
  const z = (o = {}) => { const a = { own: true, base: false, held: R.ST_ZSP_HELD, taken: false, foe: -1, ...o }; return !!R.St_ZoneSpawn(a.own, a.base, a.held, a.taken, a.foe); };
  assert.equal(z(), true);
  assert.equal(z({ foe: R.ST_ZSP_FOE }), true);
  for (const o of [{ own: false }, { base: true }, { held: R.ST_ZSP_HELD - 1 }, { taken: true }, { foe: R.ST_ZSP_FOE - 1 }]) assert.equal(z(o), false, JSON.stringify(o));
});

test("why a held zone takes nobody now, for the cards and the Spawn tab (St_ZoneSpawnWhy)", () => {
  const w = (o = {}) => { const a = { own: true, base: false, held: R.ST_ZSP_HELD, taken: false, foe: -1, ...o }; return R.St_ZoneSpawnWhy(a.own, a.base, a.held, a.taken, a.foe); };
  assert.equal(w(), R.ST_ZSW_OPEN);
  assert.equal(w({ own: false }), R.ST_ZSW_NOT);
  assert.equal(w({ base: true }), R.ST_ZSW_NOT, "a base is never one");
  assert.equal(w({ taken: true, foe: 10, held: 0 }), R.ST_ZSW_TAKEN, "being taken is said first");
  assert.equal(w({ foe: R.ST_ZSP_FOE - 1, held: 0 }), R.ST_ZSW_FOE);
  assert.equal(w({ held: R.ST_ZSP_HELD - 1 }), R.ST_ZSW_FRESH);
  assert.ok(R.ST_SPAWN_ZONES > 64 && R.ST_SPAWN_ZONES + 32 < 256, "a zone's handle is past every spawn point's and fits a byte");
});

test("respawns cost credits by default (11.4); tickets and free are the other modes", () => {
  const C = R.ST_RESPAWN_CREDITS, T = R.ST_RESPAWN_TICKETS, F = R.ST_RESPAWN_FREE;
  assert.equal(R.St_RespawnPrice(C, 10, 1), 10, "most classes");
  assert.equal(R.St_RespawnPrice(C, 10, 2), 20, "the Heavy and the Officer");
  assert.equal(R.St_RespawnPrice(C, 0, 2), 0, "st_respawn_cost 0: free");
  assert.equal(R.St_RespawnPrice(T, 10, 2), 0, "tickets: no credits");
  assert.equal(R.St_RespawnPrice(F, 10, 2), 0);
  assert.equal(R.St_RespawnOpen(C, true, 100, 10), true);
  assert.equal(R.St_RespawnOpen(C, true, 9, 10), false, "an empty pool respawns nobody");
  assert.equal(R.St_RespawnOpen(C, true, 0, 0), true, "a price of 0 is free");
  assert.equal(R.St_RespawnOpen(C, false, 1000, 10), false, "no barracks, whatever the pool");
  assert.equal(R.St_RespawnOpen(T, true, 0, 10), true, "tickets: the credits do not matter");
  assert.equal(R.St_RespawnOpen(F, true, 0, 10), true);
  assert.equal(R.St_RespawnOpen(F, false, 0, 0), false, "free still needs a barracks");
});

test("a neutral zone cannot be taken while its defenders live (12.5)", () => {
  const links = R.St_ZoneBit(1), held = R.St_ZoneBit(1);
  assert.equal(R.St_ZoneTakeable(links, held, 0, 3), false, "neutral, 3 defenders inside");
  assert.equal(R.St_ZoneTakeable(links, held, 0, 0), true, "neutral, cleared");
  assert.equal(R.St_ZoneTakeable(links, held, 2, 3), true, "held by the enemy: defenders do not count");
  assert.equal(R.St_ZoneTakeable(links, 0, 0, 0), false, "cleared, but not along a link");
});

test("a node's state for the radar: standing, a frame, cut off", () => {
  assert.equal(R.St_NodeState(0, 0, false), 0, "free");
  assert.equal(R.St_NodeState(1, 0, true), 0, "a finished refinery that pays");
  assert.equal(R.St_NodeState(0, 2, false), 1, "a frame of side 2");
  assert.equal(R.St_NodeState(1, 0, false), 2, "a finished refinery cut off");
  assert.equal(R.St_NodeState(2, 1, true), 0, "finished wins over a stale frame");
});

test("a new mark's slot: the same kind near it, else the first empty, else the oldest (15.5)", () => {
  const n = R.ST_MARK_SLOTS;
  assert.equal(n, 8);
  const kinds = new Array(n).fill(0), order = new Array(n).fill(0);
  for (let i = 0; i < n; i++) {
    const s = R.St_MarkSlot(kinds, order, n, R.ST_MARK_ATTACK, -1);
    assert.equal(s, i, "the first empty slot");
    kinds[s] = R.ST_MARK_ATTACK;
    order[s] = 10 + i;
  }
  order[5] = 3;
  assert.equal(R.St_MarkSlot(kinds, order, n, R.ST_MARK_MOVE, -1), 5, "full: the oldest");
  assert.equal(R.St_MarkSlot(kinds, order, n, R.ST_MARK_ATTACK, 2), 2, "one of its kind near: it moves");
  kinds[6] = R.ST_MARK_DEFEND;
  assert.equal(R.St_MarkSlot(kinds, order, n, R.ST_MARK_ATTACK, 6), 5, "near but of another kind: not merged");
  kinds[3] = 0;
  assert.equal(R.St_MarkSlot(kinds, order, n, R.ST_MARK_RALLY, -1), 3, "an empty slot before the oldest");
  assert.equal(R.St_MarkSlot(kinds, order, n, R.ST_MARK_ATTACK, 99), 3, "a slot out of range is not trusted");
  assert.equal(R.St_MarkSlot(kinds, order, 0, 1, -1), -1);
  assert.equal(R.St_MarkSlot(kinds, order, n, R.ST_MARK_NONE, -1), -1);
  assert.equal(R.ST_MARK_RALLY, R.ST_MARK_KINDS);
});

test("the lobby is short once every human here has a side", () => {
  assert.equal(R.St_LobbyLeft(84, 20, 1, 0), 20, "the only human has picked");
  assert.equal(R.St_LobbyLeft(84, 20, 3, 1), 84, "one still picks or comes in");
  assert.equal(R.St_LobbyLeft(84, 20, 0, 0), 84, "nobody on a side");
  assert.equal(R.St_LobbyLeft(12, 20, 1, 0), 12, "never longer than it was");
  assert.equal(R.St_LobbyLeft(84, 0, 1, 0), 84, "st_lobby_soon 0");
});

test("the lobby ends when its time is up and each side has its players, bots filling (2.1)", () => {
  // min 1: a human, or a bot of tsm_bots, on each side; never an empty side, even at min 0
  assert.equal(R.St_LobbySideOk(1, 0, 1), true);
  assert.equal(R.St_LobbySideOk(0, 3, 1), true, "bots fill the side");
  assert.equal(R.St_LobbySideOk(0, 0, 0), false, "min 0 still wants one player");
  assert.equal(R.St_LobbySideOk(2, 1, 4), false, "three of four");
  assert.equal(R.St_LobbySideOk(2, 2, 4), true);
  // the time first
  assert.equal(R.St_LobbyWait(30, 5, 0, 5, 0, 1), R.ST_LOBBY_TIME, "full sides still wait for the clock");
  assert.equal(R.St_LobbyWait(0, 1, 4, 0, 5, 1), R.ST_LOBBY_GO, "one human and bots on both sides");
  assert.equal(R.St_LobbyWait(-3, 1, 0, 1, 0, 1), R.ST_LOBBY_GO, "a clock past its end");
  // then a human somewhere: bots alone never start a match by themselves
  assert.equal(R.St_LobbyWait(0, 0, 8, 0, 8, 1), R.ST_LOBBY_HUMAN);
  // then each side
  assert.equal(R.St_LobbyWait(0, 1, 0, 0, 0, 1), R.ST_LOBBY_SIDE2, "an empty side 2 waits");
  assert.equal(R.St_LobbyWait(0, 0, 0, 1, 0, 1), R.ST_LOBBY_SIDE1, "an empty side 1 waits");
  assert.equal(R.St_LobbyWait(0, 1, 1, 3, 0, 3), R.ST_LOBBY_SIDE1, "min 3: side 1 has two");
  assert.equal(R.ST_LOBBY_GO, 0);
});

test("a decided match is held st_end_time seconds, within 0 and ST_END_MOST (2.5)", () => {
  assert.equal(R.St_EndHold(15), 15);
  assert.equal(R.St_EndHold(0), 0, "0: handed back at once, as before");
  assert.equal(R.St_EndHold(-5), 0);
  assert.equal(R.St_EndHold(100000), R.ST_END_MOST);
});

test("sentries and transporter pads are no part of the BUILDINGS goal, a mast and a tower are (13.1)", () => {
  assert.equal(R.St_WinKind(11), false);
  assert.equal(R.St_WinKind(12), false);
  for (const k of [1, 2, 3, 4, 5, 6, 7, 8, 9, 10]) assert.equal(R.St_WinKind(k), true, `kind ${k}`);
});
